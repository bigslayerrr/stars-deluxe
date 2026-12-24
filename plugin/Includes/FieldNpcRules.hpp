#pragma once

// NPC and object pop-in in the widened field view. The pure rules:
// settings parsing, the view-widening math, the camera-aspect mirror (field.npc_radius), the
// screen-edge fade (field.npc_fade), and the heap guard / keep-alive rules for extra ambient
// actors (designed and host-tested; no spawn code is identified yet, so nothing loads actors).
// Plain C++ only (no libctru / CTRPF), so tests/ can build it on the PC.

#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <string>

namespace OneScreen
{
    namespace FieldNpc
    {
        // The top screen's 400x240: the aspect the game's field camera is built with.
        constexpr float StockAspect = 400.0f / 240.0f;
        constexpr float AspectEps = 0.001f;

        // [field] npc_radius: 0 = off (default). "on" = RadiusOn. A number: RadiusMin..RadiusMax.
        constexpr float RadiusOn = 1.10f, RadiusMin = 1.0f, RadiusMax = 1.25f;
        // Hard cap on the aspect written into the game's camera (21:9 x field_fov 1.5 x 1.25 is ~4.7).
        constexpr float CullAspectMax = 4.0f;

        // [field] npc_fade: 0 = off (default). "on" = FadeOn. A number: 1..FadeMax (percent).
        constexpr int FadeOn = 60, FadeMax = 100;
        constexpr int BandMaxPx = 60;      // widest edge band, each side, in the 400-px picture
        constexpr int BandMinPx = 2;       // narrower than this: nothing to hide, no quads
        constexpr int Strips = 4;          // per side
        constexpr int AlphaMax = 160;      // the outermost strip's alpha at npc_fade 100
        constexpr unsigned EdgeQuads = 2 * Strips;

        inline std::string Trimmed(const std::string &s)
        {
            size_t a = 0, b = s.size();
            while (a < b && (s[a] == ' ' || s[a] == '\t' || s[a] == '\r')) a++;
            while (b > a && (s[b - 1] == ' ' || s[b - 1] == '\t' || s[b - 1] == '\r')) b--;
            std::string out = s.substr(a, b - a);
            for (char &c : out) if (c >= 'A' && c <= 'Z') c = (char)(c - 'A' + 'a');
            return out;
        }

        // Invalid input leaves `out` unchanged.
        inline bool ParseNpcRadius(const std::string &value, float &out)
        {
            const std::string v = Trimmed(value);
            if (v == "off" || v == "0") { out = 0.0f; return true; }
            if (v == "on") { out = RadiusOn; return true; }
            if (v.empty()) return false;
            char *end = nullptr;
            const float r = std::strtof(v.c_str(), &end);
            if (end == nullptr || *end != '\0' || !std::isfinite(r) || r < RadiusMin || r > RadiusMax)
                return false;
            out = r;
            return true;
        }

        inline bool ParseNpcFade(const std::string &value, int &out)
        {
            const std::string v = Trimmed(value);
            if (v == "off") { out = 0; return true; }
            if (v == "on") { out = FadeOn; return true; }
            if (v.empty() || v.size() > 3) return false;
            int n = 0;
            for (char c : v)
            {
                if (c < '0' || c > '9') return false;
                n = n * 10 + (c - '0');
            }
            if (n > FadeMax) return false;
            out = n;
            return true;
        }

        inline std::string RadiusName(float r)
        {
            if (!(r > 0.0f)) return "off";
            char b[16];
            std::snprintf(b, sizeof b, "%.2f", (double)r);
            return b;
        }

        inline std::string FadeName(int f)
        {
            return f <= 0 ? std::string("off") : std::to_string(f);
        }

        // --- the view ------------------------------------------------------------------------

        // Half-angle tangents of a perspective: vertical tan(fovy/2), horizontal aspect times that.
        // 0 for anything the builder hook would pass through unchanged (Widescreen.hpp FieldFovY).
        inline float TanX(float aspect, float fovy)
        {
            if (!std::isfinite(aspect) || !std::isfinite(fovy) || aspect <= 0.0f || fovy <= 0.0f || fovy >= 3.14159f)
                return 0.0f;
            return aspect * std::tan(fovy * 0.5f);
        }

        // The horizontal extent of what is drawn, as the aspect the game's own camera (with its
        // own, unscaled fovy) would need to cover it, times `margin`, capped. This is the value
        // the mirror writes into the camera's aspect field. stockAspect for an invalid view.
        inline float CullAspect(float stockFovy, float drawnTanX, float margin)
        {
            const float t = std::tan(stockFovy * 0.5f);
            if (!std::isfinite(t) || t <= 0.0f || !std::isfinite(drawnTanX) || drawnTanX <= 0.0f
                || !std::isfinite(margin) || margin < RadiusMin)
                return StockAspect;
            if (margin > RadiusMax) margin = RadiusMax;
            float a = drawnTanX / t * margin;
            if (!std::isfinite(a) || a < StockAspect) a = StockAspect;
            return a > CullAspectMax ? CullAspectMax : a;
        }

        // An aspect above the game's own 5:3 and no wider than the widest we wrote: ours, also
        // part way through a camera blend that started from our value. Never the bottom 4:3.
        inline bool OurAspect(float aspect, float wroteMax)
        {
            return wroteMax > StockAspect + AspectEps && std::isfinite(aspect)
                && aspect > StockAspect + AspectEps && aspect <= wroteMax + AspectEps;
        }

        // The game camera's aspect field, as one camera sees it through the perspective hook
        // (game thread only). Incoming() runs before the hook's own rewrite, After() after the
        // original builder ran for that camera.
        struct Mirror
        {
            float wroteMax = 0.0f;           // widest aspect written into this camera (0: none yet)
            float stock = StockAspect;       // the game's own value, exactly as it last came in
            bool holds = false;              // the field holds our value now

            void Reset(void) { wroteMax = 0.0f; stock = StockAspect; holds = false; }

            // The aspect the rest of the hook should see: the game's own 5:3 for a value of ours.
            float Incoming(float aspect)
            {
                if (OurAspect(aspect, wroteMax)) return stock;
                if (std::fabs(aspect - StockAspect) <= AspectEps) stock = aspect;
                return aspect;
            }

            // on: the gate and the setting. fieldNow: the camera's aspect field as it reads now.
            // Returns true with `write` set when the field should be written.
            bool After(bool on, float incomingStock, float stockFovy, float drawnTanX, float margin,
                       float fieldNow, float &write)
            {
                if (on && std::fabs(incomingStock - StockAspect) <= AspectEps)
                {
                    const float want = CullAspect(stockFovy, drawnTanX, margin);
                    if (want > StockAspect + AspectEps)
                    {
                        if (want > wroteMax) wroteMax = want;
                        holds = true;
                        if (fieldNow == want) return false;   // already there
                        write = want;
                        return true;
                    }
                }
                // Off, gated off or nothing to widen: put the game's own value back once.
                if (holds && OurAspect(fieldNow, wroteMax))
                {
                    holds = false;
                    write = stock;
                    return true;
                }
                holds = false;
                return false;
            }
        };

        // Columns of the picture, each side, that are drawn but outside the game's own 5:3 view
        // (where a frustum-culled thing appears or vanishes). Screen x is proportional to the
        // tangent of the horizontal angle, so the band is 200 * (1 - stock / drawn). Capped.
        inline float EdgeBandPx(float stockTanX, float drawnTanX)
        {
            if (!(stockTanX > 0.0f) || !(drawnTanX > 0.0f) || !std::isfinite(stockTanX) || !std::isfinite(drawnTanX))
                return 0.0f;
            float band = 200.0f * (1.0f - stockTanX / drawnTanX);
            if (!std::isfinite(band) || band < 0.0f) band = 0.0f;
            return band > (float)BandMaxPx ? (float)BandMaxPx : band;
        }

        struct Strip { int x = 0, w = 0; uint8_t alpha = 0; };

        // Edge-fade strip `index` (0..EdgeQuads-1: left side outer to inner, then the right side
        // outer to inner). Alpha falls off as a smoothstep from the screen edge inward; a strip
        // with w 0 draws nothing.
        inline Strip EdgeStrip(unsigned index, float bandPx, int fade)
        {
            Strip s;
            if (index >= EdgeQuads || fade <= 0 || !(bandPx >= (float)BandMinPx)) return s;
            if (fade > FadeMax) fade = FadeMax;
            const int band = (int)(bandPx + 0.5f) > BandMaxPx ? BandMaxPx : (int)(bandPx + 0.5f);
            const int k = (int)(index % Strips);
            const int x0 = band * k / Strips, x1 = band * (k + 1) / Strips;
            s.w = x1 - x0;
            s.x = index < (unsigned)Strips ? x0 : 400 - x1;
            // Coverage at the strip's middle, 1 at the screen edge, 0 at the band's inner edge.
            const float t = 1.0f - ((float)x0 + (float)s.w * 0.5f) / (float)band;
            const float smooth = t * t * (3.0f - 2.0f * t);
            int a = (int)(smooth * (float)AlphaMax * (float)fade / (float)FadeMax + 0.5f);
            if (a < 0) a = 0;
            if (a > AlphaMax) a = AlphaMax;
            s.alpha = (uint8_t)a;
            return s;
        }

        // How much farther, along the ground, the side edge of the widened view reaches than the
        // game's own at the same forward depth (flat ground, camera pitch ignored): what a
        // distance-based spawn radius would need to grow by to stay ahead of the new edges.
        inline float CornerReach(float stockTanX, float drawnTanX)
        {
            if (!(stockTanX > 0.0f) || !(drawnTanX >= stockTanX)) return 1.0f;
            return std::sqrt(1.0f + drawnTanX * drawnTanX) / std::sqrt(1.0f + stockTanX * stockTanX);
        }

        // The spawn / keep radius multiplier a radius setting asks for: the reach times the
        // margin, never below 1, never above RadiusMax.
        inline float RadiusNeeded(float reach, float margin)
        {
            if (!(margin >= RadiusMin)) return 1.0f;
            float r = reach * margin;
            if (!std::isfinite(r) || r < 1.0f) r = 1.0f;
            return r > RadiusMax ? RadiusMax : r;
        }

        // --- extra ambient actors (for a spawn-radius or keep-alive option) ---------------------

        // The rule pro13 / pro25 settled on for the follower's model: load only with the model's
        // need plus 32 KB in one piece (heap vtable +0x2C, "largest allocatable").
        constexpr uint32_t HeapReserve = 32 * 1024;
        inline bool LoadFits(uint32_t largest, uint32_t need)
        {
            return need <= 0xFFFFFFFFu - HeapReserve && largest >= need + HeapReserve;
        }

        // What one extra field person costs, from what the tree measured: each move model's
        // skeleton lives in its own 0x20000 block (Fps60.cpp, the NPC whole-step rule) and the
        // player's move model object is 0x7C0 bytes (RE4-map.md). Its model / texture / motion
        // resources come on top and are not measured (`resourceBytes`).
        constexpr uint32_t ModelBlockBytes = 0x20000, MoveModelBytes = 0x7C0;
        constexpr unsigned MoveModelSlots = 35;   // the manager's fixed table (Controller.cpp); 0 = the player
        inline uint32_t ExtraActorBytes(uint32_t resourceBytes)
        {
            const uint64_t total = (uint64_t)ModelBlockBytes + MoveModelBytes + resourceBytes;
            return total > 0xFFFFFFFFu ? 0xFFFFFFFFu : (uint32_t)total;
        }

        // Story: an event's or a trial's actor. Scripted: placed by the zone's script (a trainer,
        // a shopkeeper, a quest giver). Ambient: optional townsfolk / objects only.
        enum class Kind : uint8_t { Story, Scripted, Ambient };
        enum class Admit : uint8_t { Load, Defer, Skip };

        struct Budget
        {
            uint32_t largest = 0;     // the heap's largest allocatable block
            uint32_t need = 0;        // ExtraActorBytes(...) for this actor
            unsigned freeSlots = 0;   // empty move-model slots
            unsigned extraNow = 0;    // extra ambient actors we already let in
            unsigned extraCap = 0;    // at most this many extra
        };

        // Story and scripted actors are always the game's own business: never refused, deferred
        // or counted here. An extra ambient one needs a slot, room under the cap, and the heap.
        inline Admit AdmitActor(Kind kind, const Budget &b)
        {
            if (kind != Kind::Ambient) return Admit::Load;
            if (b.freeSlots == 0 || b.extraNow >= b.extraCap) return Admit::Skip;
            if (!LoadFits(b.largest, b.need)) return Admit::Defer;
            return Admit::Load;
        }

        // Keep-alive: an ambient actor already loaded stays until it is keepMul times the spawn
        // radius away (keepMul 1: the game's rule, gone at the spawn radius). Story and scripted
        // actors are never held by us.
        inline bool Keep(Kind kind, float dist, float spawnR, float keepMul)
        {
            if (kind != Kind::Ambient || !(spawnR > 0.0f)) return dist <= spawnR;
            if (!(keepMul >= 1.0f)) keepMul = 1.0f;
            if (keepMul > RadiusMax) keepMul = RadiusMax;
            return dist <= spawnR * keepMul;
        }
    }
}
