#include "FieldNpc.hpp"

#include <CTRPluginFramework.hpp>
#include <atomic>
#include <cmath>
#include <cstring>

#include "FieldNpcRules.hpp"
#include "PcAnywhere.hpp"
#include "Screens/Map.hpp"
#include "Settings.hpp"
#include "Where.hpp"
#include "Widescreen.hpp"

namespace OneScreen
{
    using namespace CTRPluginFramework;

    namespace
    {
        // The field camera (docs/WIDESCREEN.md "Camera findings"): vtable 0x64E308, +0xAC fovy,
        // +0xB0 aspect. Its instance is not documented; it is found from the matrix the
        // perspective builder is writing (`out`), as the nearest object at or below it, at most
        // ScanBack bytes, with that vtable and with both fields equal, bit for bit, to the
        // fovy and aspect the builder was given for that `out`.
        const u32 VtCamera = 0x64E308, CamFovy = 0xAC, CamAspect = 0xB0, ScanBack = 0x400;
        // The field's move models (docs/RE4-map.md, Controller.cpp, Fps60.cpp): game manager
        // 0x6A59C4 +0x24 field +0xCC manager (vtable 0x64C628), 35 pointers from +0x0C; [0] is
        // the player; people have vtable 0x64C1E8 and their position at +0x3B0 (as the player).
        const u32 GameManagerPtr = 0x6A59C4, GmField = 0x24, FieldMoveModels = 0xCC;
        const u32 VtMoveModelManager = 0x64C628, ManagerModels = 0x0C, VtPerson = 0x64C1E8, ModelPos = 0x3B0,
                  ModelLinked = 0x0C;
        const float UnitsPerMetre = 171.0f;   // Follower.cpp s_upm (player walk = 1.9 m/s)

        bool Readable(u32 a, u32 n = 4)
        {
            return a >= 0x100000 && a + n < 0x40000000 && Process::CheckAddress(a, MEMPERM_READ)
                && Process::CheckAddress(a + n - 1, MEMPERM_READ);
        }
        u32 Read32(u32 a) { u32 v = 0; if (Readable(a)) std::memcpy(&v, (const void *)a, 4); return v; }
        u32 Bits(float f) { u32 b; std::memcpy(&b, &f, 4); return b; }

        // Hook -> plugin thread: the last top-screen build (for the camera search and the band).
        std::atomic<u32> s_lastOut{0}, s_lastFovyBits{0}, s_lastAspectBits{0};
        std::atomic<float> s_stockTanX{0.0f}, s_drawnTanX{0.0f};
        // Plugin thread -> hook: the camera found, the matrix it builds into, the gate and margin.
        std::atomic<u32> s_camera{0}, s_cameraOut{0};
        std::atomic<bool> s_cullOn{false};
        std::atomic<float> s_margin{FieldNpc::RadiusOn};
        // Counters (hook), read by "npc status".
        std::atomic<u32> s_builds{0}, s_writes{0}, s_restores{0}, s_substituted{0};
        std::atomic<bool> s_holds{false};
        // Plugin thread -> hook: any of npc_radius, npc_fade or the watch is on. Off, the hook
        // only maps a value of ours back (a few compares) and puts the camera's value back.
        std::atomic<bool> s_active{false};
        // Game thread only.
        FieldNpc::Mirror s_mirror;
        u32 s_mirrorCam = 0;

        // Plugin thread only.
        u32 s_searches = 0, s_found = 0, s_lost = 0, s_offFrames = 0, s_frame = 0;
        u32 s_lastSearchOut = 0, s_searchWait = 0;
        bool s_watch = false;
        u32 s_prev[FieldNpc::MoveModelSlots] = {};
        bool s_prevValid = false;
        u32 s_spawns = 0, s_despawns = 0, s_watchLines = 0;
        float s_spawnMin = 0, s_spawnMax = 0, s_spawnSum = 0;
        // Spawn distances, metres: <5, <10, <15, <20, <30, <40, <60, more.
        u32 s_hist[8] = {};
        const float HistEdges[7] = { 5, 10, 15, 20, 30, 40, 60 };
        float s_lastBand = 0;

        bool TopStock(float aspect) { return std::fabs(aspect - FieldNpc::StockAspect) <= FieldNpc::AspectEps; }

        // The camera whose matrix `out` is: see VtCamera above. 0 if none.
        u32 FindCamera(u32 out, u32 fovyBits, u32 aspectBits)
        {
            if ((out & 3) != 0 || out < 0x100000 + ScanBack || out >= 0x40000000)
                return 0;
            const u32 lo = out - ScanBack;
            for (u32 page = lo & ~0xFFFu; page <= ((out + 0x40) & ~0xFFFu); page += 0x1000)
                if (!Process::CheckAddress(page, MEMPERM_READ))
                    return 0;
            for (u32 base = out; base >= lo; base -= 4)
            {
                if (*(const volatile u32 *)base != VtCamera)
                    continue;
                // The 64-byte matrix must not overlap the two fields.
                if (!(out >= base + CamAspect + 4 || out + 0x40 <= base + CamFovy))
                    continue;
                if (!Readable(base + CamFovy, 8))
                    continue;
                if (*(const volatile u32 *)(base + CamFovy) == fovyBits && *(const volatile u32 *)(base + CamAspect) == aspectBits)
                    return base;
            }
            return 0;
        }

        // Device, 19 Dec (Thor, post-game save, Wela Volcano): the builder's `out` is a stack
        // temporary (0FFFF628), so FindCamera never finds the camera next to it. The field's
        // cameras sit early in the linear heap, at the same addresses after a restart:
        // 30006DC0, 30006EE8, 30007010 (stride 0x128), all with fovy 0.6109 and 5:3. Only the
        // first one moves the picture when its +0xB0 is poked, so the lowest match is taken.
        const u32 LowHeap = 0x30000000, LowHeapScan = 0x20000;

        u32 FindCameraLowHeap(u32 fovyBits, u32 aspectBits)
        {
            for (u32 page = LowHeap; page < LowHeap + LowHeapScan; page += 0x1000)
                if (!Process::CheckAddress(page, MEMPERM_READ))
                    return 0;
            for (u32 base = LowHeap; base + CamAspect + 4 <= LowHeap + LowHeapScan; base += 4)
                if (*(const volatile u32 *)base == VtCamera
                    && *(const volatile u32 *)(base + CamFovy) == fovyBits
                    && *(const volatile u32 *)(base + CamAspect) == aspectBits)
                    return base;
            return 0;
        }

        void Unpublish(void)
        {
            s_camera.store(0, std::memory_order_relaxed);
            s_cameraOut.store(0, std::memory_order_relaxed);
        }

        void WatchFrame(std::string &log)
        {
            if ((s_frame & 7) != 0)
                return;
            const u32 gm = Read32(GameManagerPtr), field = gm ? Read32(gm + GmField) : 0;
            const u32 manager = field ? Read32(field + FieldMoveModels) : 0;
            if (manager == 0 || Read32(manager) != VtMoveModelManager || !Readable(manager + ManagerModels, FieldNpc::MoveModelSlots * 4))
            {
                s_prevValid = false;
                return;
            }
            u32 now[FieldNpc::MoveModelSlots];
            std::memcpy(now, (const void *)(manager + ManagerModels), sizeof now);
            // Device, 19 Dec (Thor, Malie): the table's 35 pointers never change; each slot is a
            // fixed object (stride 0x4D8). A slot in use is linked into the active list at +0x0C;
            // a free one has 0 there. So a slot counts as "in" only while that link is set.
            for (u32 i = 1; i < FieldNpc::MoveModelSlots; i++)
                if (now[i] != 0 && Read32(now[i] + ModelLinked) == 0)
                    now[i] = 0;
            const WhereState where = ReadWhere();
            if (s_prevValid && where.valid)
                for (u32 i = 1; i < FieldNpc::MoveModelSlots; i++)
                {
                    if (now[i] == s_prev[i])
                        continue;
                    if (s_prev[i] != 0)
                    {
                        s_despawns++;
                        if (s_watchLines < 60)
                        {
                            s_watchLines++;
                            log += Utils::Format("%snpc: slot %lu gone (%08lX)", log.empty() ? "" : "\n", (unsigned long)i, (unsigned long)s_prev[i]);
                        }
                    }
                    if (now[i] == 0 || Read32(now[i]) != VtPerson || !Readable(now[i] + ModelPos, 12))
                        continue;
                    float p[3];
                    std::memcpy(p, (const void *)(now[i] + ModelPos), sizeof p);
                    if (!std::isfinite(p[0]) || !std::isfinite(p[2]))
                        continue;
                    const float dx = p[0] - where.x, dz = p[2] - where.z;
                    const float d = std::sqrt(dx * dx + dz * dz) / UnitsPerMetre;
                    s_spawns++;
                    s_spawnSum += d;
                    if (s_spawns == 1 || d < s_spawnMin) s_spawnMin = d;
                    if (s_spawns == 1 || d > s_spawnMax) s_spawnMax = d;
                    unsigned b = 0;
                    while (b < 7 && d >= HistEdges[b]) b++;
                    s_hist[b]++;
                    if (s_watchLines < 60)
                    {
                        s_watchLines++;
                        log += Utils::Format("%snpc: slot %lu person %08lX in, %.1f m from you (%.0f %.0f), zone %u",
                                             log.empty() ? "" : "\n", (unsigned long)i, (unsigned long)now[i], (double)d,
                                             (double)p[0], (double)p[2], (unsigned)where.zone);
                    }
                }
            std::memcpy(s_prev, now, sizeof now);
            s_prevValid = true;
        }
    }

    float FieldNpcIncomingAspect(u32 out, float fovy, float aspect)
    {
        // Any value between 5:3 and the widest we ever wrote is ours, for any camera (a camera
        // left holding it, or a blend that started from it): the game's own 5:3 goes on.
        const float in = s_mirror.Incoming(aspect);
        if (in != aspect)
            s_substituted.fetch_add(1, std::memory_order_relaxed);
        if (!s_active.load(std::memory_order_relaxed))
            return in;
        if (TopStock(in))
        {
            s_lastOut.store(out, std::memory_order_relaxed);
            s_lastFovyBits.store(Bits(fovy), std::memory_order_relaxed);
            s_lastAspectBits.store(Bits(aspect), std::memory_order_relaxed);
        }
        return in;
    }

    void FieldNpcAfterBuild(u32 out, float stockFovy, float stockAspect, float drawnFovy, float drawnAspect)
    {
        if (!s_active.load(std::memory_order_relaxed) && !s_mirror.holds)
            return;
        s_builds.fetch_add(1, std::memory_order_relaxed);
        if (!TopStock(stockAspect))
            return;
        const float drawnTanX = FieldNpc::TanX(drawnAspect, drawnFovy);
        s_stockTanX.store(FieldNpc::TanX(stockAspect, stockFovy), std::memory_order_relaxed);
        s_drawnTanX.store(drawnTanX, std::memory_order_relaxed);
        const u32 cam = s_camera.load(std::memory_order_relaxed);
        if (cam == 0 || out != s_cameraOut.load(std::memory_order_relaxed))
            return;
        if (cam != s_mirrorCam)
        {
            s_mirror.holds = false;
            s_mirrorCam = cam;
        }
        // The game is writing this camera's matrix right now, so the camera is alive; its
        // vtable is checked once more anyway.
        if (*(const volatile u32 *)cam != VtCamera)
            return;
        volatile float *field = (volatile float *)(cam + CamAspect);
        float write = 0.0f;
        if (s_mirror.After(s_cullOn.load(std::memory_order_relaxed), stockAspect, stockFovy, drawnTanX,
                           s_margin.load(std::memory_order_relaxed), *field, write))
        {
            *field = write;
            (s_mirror.holds ? s_writes : s_restores).fetch_add(1, std::memory_order_relaxed);
        }
        s_holds.store(s_mirror.holds, std::memory_order_relaxed);
    }

    std::string FieldNpcFrame(u32 sceneManager)
    {
        s_frame++;
        const Settings &settings = GetSettings();
        const bool radius = settings.npcRadius > 0.0f, fade = settings.npcFade > 0;
        std::string log;
        s_active.store(radius || fade || s_watch, std::memory_order_relaxed);
        if (!radius && !fade && !s_watch)
        {
            // Off: the hook puts the game's own value back at the camera's next build; the camera
            // stays published until then (Unpublish below, once nothing is held).
            s_cullOn.store(false, std::memory_order_relaxed);
            SetEdgeFade(0.0f, 0);
            if (s_camera.load(std::memory_order_relaxed) != 0 && !s_holds.load(std::memory_order_relaxed) && ++s_offFrames > 30)
                Unpublish();
            return log;
        }
        const PcWorld world = ReadPcWorld(sceneManager);
        const bool field = world.scene == "FieldRo" && !world.festivalPlaza;

        // npc_fade: the columns drawn but outside the game's own 5:3 view.
        const float band = field ? FieldNpc::EdgeBandPx(s_stockTanX.load(std::memory_order_relaxed),
                                                        s_drawnTanX.load(std::memory_order_relaxed)) : 0.0f;
        s_lastBand = band;
        SetEdgeFade(fade ? band : 0.0f, settings.npcFade);

        // npc_radius: the same gate as field_fov (walking or standing; no menu, script or map).
        const bool on = radius && field && FieldFovAllowed(world, MapIsOpen());
        s_margin.store(radius ? settings.npcRadius : FieldNpc::RadiusOn, std::memory_order_relaxed);
        s_cullOn.store(on, std::memory_order_relaxed);
        s_offFrames = on ? 0 : s_offFrames + 1;
        u32 cam = s_camera.load(std::memory_order_relaxed);
        if (cam != 0 && Read32(cam) != VtCamera)
        {
            Unpublish();
            s_lost++;
            log = Utils::Format("npc: camera %08lX gone", (unsigned long)cam);
            cam = 0;
        }
        // Leaving the field: once the hook has put the game's value back (or after 30 frames).
        if (cam != 0 && !field && (!s_holds.load(std::memory_order_relaxed) || s_offFrames > 30))
        {
            Unpublish();
            cam = 0;
        }
        if (cam == 0 && on)
        {
            const u32 out = s_lastOut.load(std::memory_order_relaxed);
            if (out != s_lastSearchOut || s_searchWait == 0)
            {
                s_searches++;
                s_lastSearchOut = out;
                s_searchWait = 120;   // the same `out` is searched again only every 120 frames
                const u32 fovyBits = s_lastFovyBits.load(std::memory_order_relaxed);
                const u32 aspectBits = s_lastAspectBits.load(std::memory_order_relaxed);
                u32 found = FindCamera(out, fovyBits, aspectBits);
                if (found == 0)
                    found = FindCameraLowHeap(fovyBits, aspectBits);
                if (found != 0)
                {
                    s_found++;
                    s_cameraOut.store(out, std::memory_order_relaxed);
                    s_camera.store(found, std::memory_order_relaxed);
                    log += Utils::Format("%snpc: field camera %08lX (matrix at +%lX), npc_radius %.2f",
                                         log.empty() ? "" : "\n", (unsigned long)found, (unsigned long)(out - found),
                                         (double)settings.npcRadius);
                }
                else if (s_searches <= 3)
                    log += Utils::Format("%snpc: no field camera found near %08lX (npc_radius does nothing yet)",
                                         log.empty() ? "" : "\n", (unsigned long)out);
            }
            else
                s_searchWait--;
        }

        if (s_watch && field)
        {
            std::string w;
            WatchFrame(w);
            if (!w.empty())
                log += (log.empty() ? "" : "\n") + w;
        }
        else if (!field)
            s_prevValid = false;
        return log;
    }

    static std::string Status(void)
    {
        const Settings &s = GetSettings();
        const float stock = s_stockTanX.load(), drawn = s_drawnTanX.load();
        std::string out = Utils::Format(
            "npc: npc_radius %s, npc_fade %s; camera %08lX (%s), builds %lu, aspect writes %lu, restores %lu, "
            "ours put back %lu, searches %lu found %lu lost %lu\n"
            "npc: view tanX stock %.4f drawn %.4f: edge band %.1f px each side; side reach x%.3f",
            FieldNpc::RadiusName(s.npcRadius).c_str(), FieldNpc::FadeName(s.npcFade).c_str(),
            (unsigned long)s_camera.load(), s_cullOn.load() ? (s_holds.load() ? "on, holds" : "on") : "off",
            (unsigned long)s_builds.load(), (unsigned long)s_writes.load(), (unsigned long)s_restores.load(),
            (unsigned long)s_substituted.load(), (unsigned long)s_searches, (unsigned long)s_found, (unsigned long)s_lost,
            (double)stock, (double)drawn, (double)FieldNpc::EdgeBandPx(stock, drawn), (double)FieldNpc::CornerReach(stock, drawn));
        const u32 cam = s_camera.load();
        if (cam != 0 && Readable(cam + CamFovy, 8))
        {
            float f[2];
            std::memcpy(f, (const void *)(cam + CamFovy), sizeof f);
            out += Utils::Format("\nnpc: camera fovy %.4f aspect %.4f", (double)f[0], (double)f[1]);
        }
        out += Utils::Format("\nnpc: watch %s: %lu people in, %lu gone", s_watch ? "on" : "off",
                             (unsigned long)s_spawns, (unsigned long)s_despawns);
        if (s_spawns != 0)
            out += Utils::Format(", in at %.1f..%.1f m (mean %.1f); <5 %lu, <10 %lu, <15 %lu, <20 %lu, <30 %lu, <40 %lu, <60 %lu, more %lu",
                                 (double)s_spawnMin, (double)s_spawnMax, (double)(s_spawnSum / (float)s_spawns),
                                 (unsigned long)s_hist[0], (unsigned long)s_hist[1], (unsigned long)s_hist[2], (unsigned long)s_hist[3],
                                 (unsigned long)s_hist[4], (unsigned long)s_hist[5], (unsigned long)s_hist[6], (unsigned long)s_hist[7]);
        return out;
    }

    std::string FieldNpcCommand(const std::string &args)
    {
        if (args.empty() || args == "status")
            return Status();
        if (args == "watch on" || args == "watch off")
        {
            s_watch = args == "watch on";
            s_prevValid = false;
            s_watchLines = 0;
            return Status();
        }
        if (args == "reset")
        {
            s_spawns = s_despawns = s_watchLines = 0;
            s_spawnMin = s_spawnMax = s_spawnSum = 0;
            for (u32 &h : s_hist) h = 0;
            s_builds = 0; s_writes = 0; s_restores = 0; s_substituted = 0;
            return Status();
        }
        if (args.compare(0, 7, "radius ") == 0 || args.compare(0, 5, "fade ") == 0)
        {
            Settings settings = GetSettings();
            const bool isRadius = args[0] == 'r';
            const bool ok = isRadius ? FieldNpc::ParseNpcRadius(args.substr(7), settings.npcRadius)
                                     : FieldNpc::ParseNpcFade(args.substr(5), settings.npcFade);
            if (!ok)
                return isRadius ? "npc: radius: use off, on or 1.0..1.25" : "npc: fade: use off, on or 1..100";
            SetSettings(settings);
            return Status();
        }
        return "npc: use npc, npc watch on|off, npc reset, npc radius off|on|1.0..1.25, npc fade off|on|1..100";
    }
}
