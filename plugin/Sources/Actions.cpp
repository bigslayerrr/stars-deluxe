#include "Widescreen.hpp"
#include "UI/Record.hpp"
#include "Actions.hpp"

#include <CTRPluginFramework.hpp>
#include <initializer_list>

#include "ActionQueue.hpp"
#include "Battle.hpp"
#include "Box.hpp"
#include "Buttons.hpp"
#include "Cursor.hpp"
#include "Framebuffer.hpp"
#include "InputCapture.hpp"
#include "Scene.hpp"
#include "PartyListProbe.hpp"
#include "PerfGate.hpp"
#include "RefreshPace.hpp"
#include "QuickSave.hpp"
#include "Screens/MoveLearn.hpp"
#include "Screens/Pelago.hpp"
#include "Screens/FestivalPlaza.hpp"
#include "LinkGuard.hpp"
#include "Screens/OnlineFlow.hpp"
#include "ScreenMatch.hpp"
#include "BattlePowerProbe.hpp"
#include "Settings.hpp"

namespace OneScreen
{
    using namespace CTRPluginFramework;

    static_assert(ActionKeyB == (u32)Key::B, "action key B");
    constexpr bool WorldFlagsDisjoint(std::initializer_list<u32> flags)
    {
        u32 seen = 0;
        for (u32 flag : flags)
        {
            if (seen & flag) return false;
            seen |= flag;
        }
        return true;
    }

    static_assert(WorldFlagsDisjoint({
        WorldXMenu, WorldBattleCommand, WorldXMenuPage2, WorldBattleMoves,
        WorldBattleMega, WorldBattleZ, WorldBattleZList, WorldBattleZSlotMask,
        WorldTrainerBattle, WorldPartyList, WorldBoxIdle, WorldBoxModal,
        WorldBoxCarrying, WorldLearnAsk, WorldLearnList, WorldLearnConfirm,
        WorldSaveAsk, WorldSaveDone, WorldSaveIdle, WorldPelagoIsle,
        WorldPelagoAsk, WorldPelagoMessage, WorldPelagoClear, WorldFestivalActive,
        WorldFestivalHub, WorldFestivalQuit, WorldFestivalField, WorldRoyalBattle
    }), "World flags must not overlap");
    static_assert(ActionKeyX == (u32)Key::X, "action key X");

    // The X menu is an overlay inside FieldRo, so the scene doesn't show it;
    // these bottom-screen pixels do. Ultra Sun's background is yellow; Ultra
    // Moon's is light blue (animated, 137..161 / 219..252 / 244..255 measured).
    // The Save bar and its blue Y corner are the same in both. In the field
    // they are Rotom's red frame. Colours from screenshots of the X menu and
    // the field (analysis/private/shots/ui3-*).
    struct PixelProbe
    {
        u16 x, y;
        u8 r, g, b;
    };

    // The Save bar at the bottom right: its notebook icon, and the bar's blue above the word.
    // The word's own row is no good: "Guardar" (Spanish) reaches x 262 where "Save" leaves the
    // bar blue, so in Spanish the menu was never seen (tester, Windows, beta.7: the HD menu went
    // after a moment, the press retry closed the game's menu, the next X showed it in the corner).
    static const PixelProbe XMenuProbe[] =
    {
        { 300, 225, 229, 255, 246 },
        { 240, 213, 72, 204, 253 },
    };
    static const PixelProbe XMenuBackground[] =
    {
        { 10, 120, 249, 233, 134 },
        { 10, 120, 149, 236, 250 },
    };
    static const s32 ProbeTolerance = 40;

    // The page arrow: on page 1 it points right at the top right, on page 2
    // left at the top left (same blue; the other corner is the yellow
    // background). Colours from screenshots of both pages (p2-2 x1, x2).
    static const PixelProbe XMenuPage2Probe = { 16, 12, 119, 187, 255 };

    static volatile bool s_xmenuSeen = false;   // written by the OSD callback
    static volatile BattlePower s_powerSeen = BattlePower::None;
    static volatile u32 s_powerFrame = 0;       // the battle probe's last read
    static volatile u32 s_powerKept = 0;        // ... or the last frame its result stood for (a thinned frame)
    static volatile u32 s_powerCount = 0;       // reads in a row of the same button (3: confirmed)
    static volatile u8 s_zSlotsSeen = 0;
    static BattlePowerPixel s_powerPixels[16];
    static BattlePowerPixel s_burstPixels[12];
    static volatile bool s_burstLoose = false;   // the loose Ultra Burst shape, last frame
    static volatile bool s_burstAllowed = false; // the player's battler is Necrozma (BattleScreen)
    // the chooser's held item and the Moves menu's Z list (BattleScreen),
    // packed so the OSD callback reads one word: bit 0 Mega Stone, bit 1 Necrozma with
    // Ultranecrozium Z, bit 2 list read, bits 8-11 its Z slots.
    static volatile u32 s_powerHint = 0;
    static volatile u32 s_powerScores = 0;   // the tolerant scores, for the probe report
    static u32 PackPowerHint(const BattlePowerHint &h)
    {
        return (h.megaStone ? 1u : 0) | (h.burstReady ? 2u : 0) | (h.zListed ? 4u : 0) | ((u32)(h.zMask & 0x0F) << 8);
    }
    static BattlePowerHint UnpackPowerHint(u32 v)
    {
        BattlePowerHint h;
        h.megaStone = v & 1;
        h.burstReady = v & 2;
        h.zListed = v & 4;
        h.zMask = (u8)((v >> 8) & 0x0F);
        return h;
    }
    static volatile bool s_partyListSeen = false;
    static volatile bool s_page2Seen = false;
    static volatile u32 s_xmenuFrame = 0;       // the X menu probe's last read
    static volatile u32 s_xmenuSame = 0;        // reads in a row with the same answer (up to ThinSettle)
    // Which probes the OSD callback runs ([perf] probe_gate, PerfGate.hpp); set by the plugin
    // thread each frame. All of them until the first update, and whenever the gate is off.
    static volatile u32 s_probeWant = PerfGate::WantAll;
    // The battle screen's word on the game's move list (ActionMoveListUp), and when it was up.
    static u32 s_moveListSaid = 0, s_moveListUp = 0;
    static bool s_moveListKnown = false;
    static bool s_moveListWasUp = false;
    static u32 s_moveListCame = 0;              // it came up (after a gap, or not readable, or another list)
    static u32 s_moveListObject = 0;            // the list up: the game's object and the Pokémon it asks
    static u8 s_moveListChooser = 0;
    static u32 s_powerInput = 0;                // R, a new touch or an action in battle (ActionPowerInput)

    static ActionRunner s_runner;
    static ActionWorld s_world;
    static u32 s_frames = 0;
    static u32 s_startFrame = 0;
    static bool s_capturing = false;
    static u32 s_savedCapture = 0;              // capture request before the action

    static bool Near(u8 a, u8 b)
    {
        const s32 d = (s32)a - (s32)b;
        return d <= ProbeTolerance && d >= -ProbeTolerance;
    }

    static bool Matches(const FbLayout &fb, const PixelProbe &p)
    {
        u8 r, g, b;
        DecodePixel(fb.origin + (s32)p.x * fb.stepX + (s32)p.y * fb.stepY, fb.format, r, g, b);
        return Near(r, p.r) && Near(g, p.g) && Near(b, p.b);
    }

    // Independently sampled even with native screens disabled: action close
    // must use the same guards. Ask briefly holds through missing samples;
    // recognised changes invalidate it immediately.
    static Mutex s_pelagoLock;
    static u32 s_pelagoBottom = 0, s_pelagoTop = 0;
    static bool s_pelagoWatching = false;
    static PelagoBottomProbe s_pelagoBottomProbe;
    static u32 s_pelagoTopCandidate = 0, s_pelagoTopHits = 0;

    // [display] tolerant_checks, copied by the plugin thread (ReadWorld) for
    // the OSD callback's checks; and the framebuffer as a ScreenMatch source.
    static volatile bool s_tolerantChecks = true;
    struct FbSource
    {
        FbLayout fb;
        s32 width;
    };
    static bool ReadFb(const void *ctx, s32 x, s32 y, Sample &out)
    {
        const FbSource &f = *(const FbSource *)ctx;
        if (x < 0 || y < 0 || x >= f.width || y >= (s32)ScreenHeight) return false;
        DecodePixel(f.fb.origin + x * f.fb.stepX + y * f.fb.stepY, f.fb.format, out.r, out.g, out.b);
        return true;
    }

    static void WatchPelago(u32 sceneManager, const std::string &scene)
    {
        const bool pelago = PelagoDetected(sceneManager, scene);
        s_pelagoLock.Lock();
        if (pelago != s_pelagoWatching)
        {
            s_pelagoWatching = pelago;
            s_pelagoBottom = s_pelagoTop = 0;
            s_pelagoBottomProbe = PelagoBottomProbe{};
            s_pelagoTopHits = 0;
        }
        s_pelagoLock.Unlock();
    }

    static void SamplePelago(const Screen &screen)
    {
        if (s_pelagoLock.TryLock()) return; // never block the drawing thread
        if (!s_pelagoWatching)
        {
            s_pelagoBottom = s_pelagoTop = 0;
            s_pelagoBottomProbe = PelagoBottomProbe{};
            s_pelagoTopHits = 0;
            s_pelagoLock.Unlock();
            return;
        }
        static PerfGate::ReadPace s_pace[2];   // a loading screen swaps far more often than it shows (PerfGate.hpp)
        if (!s_pace[screen.IsTop ? 1 : 0].Due(osGetTime(), PerfGate::ReadGap))
        {
            s_pelagoLock.Unlock();
            return;
        }
        // In widescreen the game's top-screen 2D is squeezed about x=200 (Widescreen.cpp), so
        // points measured at 5:3 move toward the centre. Without this the leave question was
        // never recognised at 16:9 and Poké Pelago could not be left.
        const float squeeze = screen.IsTop ? WidescreenSqueeze() : 1.0f;
        // Read through ScreenMatch, tolerant unless [display] tolerant_checks = off.
        const FbSource src = { GetLayout(screen), (s32)(screen.IsTop ? TopWidth : BottomWidth) };
        const Match::Source match = { &src, ReadFb };
        if (screen.IsTop)
        {
            const u32 flags = PelagoMessageAt(match, squeeze, s_tolerantChecks) ? WorldPelagoMessage : 0;
            s_pelagoTopHits = flags == s_pelagoTopCandidate ? (s_pelagoTopHits < 3 ? s_pelagoTopHits + 1 : 3) : 1;
            s_pelagoTopCandidate = flags;
            s_pelagoTop = s_pelagoTopHits >= 3 ? flags : 0;
        }
        else
            s_pelagoBottom = s_pelagoBottomProbe.Update(PelagoBottomFlagsAt(match, s_tolerantChecks));
        s_pelagoLock.Unlock();
    }

    // Festival exit guards have an independent observer, also while the bar
    // is hidden during the action. Never infer exit from FieldRo alone.
    static Mutex s_festivalLock;
    static bool s_festivalWatching = false;
    static u32 s_festivalBottom = 0;
    static FestivalPlazaProbe s_festivalProbe;

    static bool WatchFestival(u32 sceneManager, const std::string &scene)
    {
        const bool active = FestivalPlazaDetected(sceneManager, scene);
        s_festivalLock.Lock();
        if (active != s_festivalWatching)
        {
            s_festivalWatching = active;
            s_festivalBottom = 0;
            s_festivalProbe = FestivalPlazaProbe{};
        }
        s_festivalLock.Unlock();
        return active;
    }
    static void SampleFestival(const Screen &screen)
    {
        if (screen.IsTop || s_festivalLock.TryLock()) return;
        static PerfGate::ReadPace s_pace;   // as for Poké Pelago
        if (s_festivalWatching && s_pace.Due(osGetTime(), PerfGate::ReadGap))
        {
            // Tolerant unless [display] tolerant_checks = off.
            const FbSource src = { GetLayout(screen), (s32)BottomWidth };
            const Match::Source match = { &src, ReadFb };
            s_festivalBottom = s_festivalProbe.Update(DecodeFestivalPlazaAt(match, s_tolerantChecks));
        }
        s_festivalLock.Unlock();
    }

    // Pokémon Refresh's bean tray: four points of its strip between the beans must all show
    // its colours (measured: (161,209,50) at y 20, (189,250,53) at y 50); two frames in a row.
    static Mutex s_refreshLock;
    static PerfGate::RefreshPace s_refresh;
    static u8 s_refreshSeen[2][3] = {};
    void RefreshInputWake(void)
    {
        s_refreshLock.Lock(); s_refresh.Wake(osGetTime()); s_refreshLock.Unlock();
    }
    unsigned RefreshRequest(void)
    {
        s_refreshLock.Lock();
        const unsigned ticket = s_refresh.Request(osGetTime());
        s_refreshLock.Unlock(); return ticket;
    }
    void RefreshCancel(unsigned ticket)
    {
        s_refreshLock.Lock(); s_refresh.Cancel(ticket); s_refreshLock.Unlock();
    }
    int RefreshAnswer(unsigned ticket, unsigned page, unsigned &bits)
    {
        s_refreshLock.Lock();
        const auto t = osGetTime();
        const int ok = s_refresh.Expired(ticket,page,t) ? -1 : s_refresh.Take(ticket,page,t,bits) ? 1 : 0;
        s_refreshLock.Unlock(); return ok;
    }
    static void SampleRefresh(const Screen &screen)
    {
        if (screen.IsTop || s_refreshLock.TryLock()) return;
        unsigned picture = 0;
        const unsigned ticket = s_refresh.Begin(osGetTime(), picture);
        s_refreshLock.Unlock();
        if (!ticket) return;
        const FbLayout fb = GetLayout(screen);
        struct P { u32 x, y; u8 r, g, b; };
        const auto match = [&fb](const P *points, int n) {
            bool all = true;
            for (int i = 0; i < n && all; i++)
            {
                const P &p = points[i];
                u8 r = 0, g = 0, b = 0;
                DecodePixel(fb.origin + p.x * fb.stepX + p.y * fb.stepY, fb.format, r, g, b);
                const auto near = [](u8 a, u8 want) { return a + 24 >= want && a <= want + 24; };
                all = near(r, p.r) && near(g, p.g) && near(b, p.b);
            }
            return all;
        };
        static const P tray[] = { { 98, 20, 161, 209, 50 }, { 222, 20, 161, 209, 50 },
                                  { 264, 20, 161, 209, 50 }, { 98, 50, 189, 250, 53 } };
        // The icons hide after a few seconds; a tap then only brings them back.
        static const P beanCase[] = { { 18, 31, 255, 227, 199 }, { 31, 12, 255, 226, 184 } };
        static const P back[] = { { 22, 216, 139, 212, 255 }, { 6, 228, 97, 195, 255 } };
        static const P change[] = { { 298, 216, 142, 212, 255 }, { 314, 228, 101, 194, 255 } };
        // The "Select the Pokémon you'd like to care for!" picker: its pink status panel.
        // (Measured in the framebuffer itself: screenshots of it come out ~25 greener.)
        static const P picker[] = { { 20, 60, 239, 101, 156 }, { 300, 60, 239, 105, 148 } };
        unsigned bits = match(tray, 4) ? unsigned(PerfGate::Tray) : 0u;
        if (match(beanCase, 2)) bits |= PerfGate::Case;
        if (match(back, 2)) bits |= PerfGate::Back;
        if (match(change, 2)) bits |= PerfGate::Change;
        if (match(picker, 2)) bits |= PerfGate::Picker;
        u8 seen[2][3] = {};
        for (int i = 0; i < 2; i++)
            DecodePixel(fb.origin + picker[i].x * fb.stepX + picker[i].y * fb.stepY, fb.format,
                        seen[i][0], seen[i][1], seen[i][2]);
        if (s_refreshLock.TryLock()) return; // never wait in the screen callback
        if (s_refresh.Finish(ticket, picture, bits, osGetTime()))
            for (int i=0; i<2; ++i) for (int c=0; c<3; ++c) s_refreshSeen[i][c]=seen[i][c];
        s_refreshLock.Unlock();
    }

    static unsigned RefreshDisplayBits(void)
    {
        s_refreshLock.Lock(); const unsigned bits = s_refresh.bits; s_refreshLock.Unlock(); return bits;
    }
    bool RefreshBeanTrayOpen(void) { return (RefreshDisplayBits() & PerfGate::Tray) != 0; }
    bool RefreshPickerUp(void) { return (RefreshDisplayBits() & PerfGate::Picker) != 0; }
    bool RefreshIconShown(int icon)
    {
        return RefreshDisplayBits() & (icon == 1 ? PerfGate::Back : icon == 2 ? PerfGate::Change : (PerfGate::Case | PerfGate::Tray));
    }
    std::string RefreshDebug(void)
    {
        s_refreshLock.Lock();
        const std::string s = Utils::Format("picker px %u,%u,%u / %u,%u,%u", s_refreshSeen[0][0], s_refreshSeen[0][1], s_refreshSeen[0][2],
                                            s_refreshSeen[1][0], s_refreshSeen[1][1], s_refreshSeen[1][2]);
        s_refreshLock.Unlock(); return s;
    }

    // --- Stars Deluxe: Ultra Warp Ride autopilot (test tool; "warp auto on|off|status") ---------
    // Each top-screen frame of the ride: bright spots in the upper part of the screen are grouped
    // on a 4 px grid and labelled by the colour of the glow around them (white = an Ultra Beast
    // hole, or green / red / yellow / blue). With a white one in view the stick steers toward it;
    // otherwise away from the nearest coloured hole. Solgaleo is found by its glow lower down.
    static volatile bool s_warpAuto = false, s_warpWatching = false;
    static volatile u32 s_warpFrames = 0, s_warpWhiteFrames = 0, s_warpSteers = 0;
    static volatile s32 s_warpLastX = -1, s_warpSolX = -1;
    static char s_warpLast[96] = {};
    // Frames in which a big (>= 20 cells) hole of each kind was in view: white, green, red,
    // yellow/orange, blue; and the largest seen. "warp auto log" counts without steering.
    static volatile u32 s_warpBig[6] = {}, s_warpBigMax[6] = {};
    static volatile bool s_warpSteer = true;

    static void SampleWarpRide(const Screen &screen)
    {
        if (!screen.IsTop || !s_warpWatching || !s_warpAuto)
            return;
        const FbLayout fb = GetLayout(screen);
        static const int Step = 4, Cols = TopWidth / Step, Rows = ScreenHeight / Step, Split = 30;   // y < 120: ahead
        static u8 cls[Rows][Cols];      // 0 dark, 1 bright, 2 green, 3 red, 4 yellow/orange, 5 blue
        int solN = 0, solX = 0;
        for (int r = 0; r < Rows; r++)
            for (int c = 0; c < Cols; c++)
            {
                u8 R = 0, G = 0, B = 0;
                DecodePixel(fb.origin + (c * Step) * fb.stepX + (r * Step) * fb.stepY, fb.format, R, G, B);
                const int mx = R > G ? (R > B ? R : B) : (G > B ? G : B), mn = R < G ? (R < B ? R : B) : (G < B ? G : B);
                u8 k = 0;
                if (mn > 205) k = 1;
                else if (mx > 110 && mx - mn > 60)
                {
                    if (G >= R && G >= B && G - (R > B ? R : B) > 40) k = 2;
                    else if (R >= G && R >= B && R > 160 && G < R - 70 && B < R - 40) k = 3;
                    else if (R > 170 && G > 140 && B < G - 60) k = 4;
                    else if (B >= R && B >= G && B - R > 70 && G > 90) k = 5;
                }
                cls[r][c] = k;
                if (k == 1 && r >= Split) { solN++; solX += c * Step; }
            }
        s_warpFrames = s_warpFrames + 1;
        const int sol = solN > 2 ? solX / solN : TopWidth / 2;
        s_warpSolX = sol;
        // Components of bright cells ahead.
        static u8 seen[Rows][Cols];
        for (int r = 0; r < Split; r++) for (int c = 0; c < Cols; c++) seen[r][c] = 0;
        int bestWhite = -1, bestWhiteN = 0, nearOther = -1, nearOtherN = 0;
        // Orange rings (energy): warm cells ahead, their centre of mass.
        int warmN = 0, warmX = 0;
        for (int r = 0; r < Split; r++)
            for (int c = 0; c < Cols; c++)
                if (cls[r][c] == 4) { warmN++; warmX += c * Step; }
        static int stack[Rows * Cols];
        bool seenKind[5] = {};
        for (int r = 0; r < Split; r++)
            for (int c = 0; c < Cols; c++)
            {
                if (seen[r][c] || cls[r][c] != 1) continue;
                int sp = 0, n = 0, sx = 0, r0 = r, r1 = r, c0 = c, c1 = c;
                stack[sp++] = r * Cols + c; seen[r][c] = 1;
                while (sp > 0)
                {
                    const int j = stack[--sp], jr = j / Cols, jc = j % Cols;
                    n++; sx += jc;
                    r0 = jr < r0 ? jr : r0; r1 = jr > r1 ? jr : r1; c0 = jc < c0 ? jc : c0; c1 = jc > c1 ? jc : c1;
                    const int nb[4][2] = { { 1, 0 }, { -1, 0 }, { 0, 1 }, { 0, -1 } };
                    for (const auto &d : nb)
                    {
                        const int nr = jr + d[0], nc = jc + d[1];
                        if (nr < 0 || nc < 0 || nr >= Split || nc >= Cols || seen[nr][nc] || cls[nr][nc] != 1) continue;
                        seen[nr][nc] = 1; stack[sp++] = nr * Cols + nc;
                    }
                }
                if (n < 2) continue;
                // The glow: cells within the box grown by its own size.
                const int gr = (r1 - r0) + 2, gc = (c1 - c0) + 2;
                int votes[6] = {}, ring = 0;
                for (int rr = r0 - gr; rr <= r1 + gr; rr++)
                    for (int cc = c0 - gc; cc <= c1 + gc; cc++)
                    {
                        if (rr < 0 || cc < 0 || rr >= Rows || cc >= Cols) continue;
                        if (rr >= r0 && rr <= r1 && cc >= c0 && cc <= c1) continue;
                        ring++;
                        votes[cls[rr][cc]]++;
                    }
                int best = 2;
                for (int k = 3; k <= 5; k++) if (votes[k] > votes[best]) best = k;
                // A white (Ultra Beast) hole: a big bright core with no coloured glow around it.
                const bool white = ring > 0 && votes[best] * 100 / ring < 8 && n >= 10;
                const int cx = (sx / n) * Step;
                if (n >= 20)
                {
                    const int k = white ? 0 : (best == 2 ? 1 : best == 3 ? 2 : best == 4 ? 3 : 4);
                    seenKind[k] = true;
                    if ((u32)n > s_warpBigMax[k]) s_warpBigMax[k] = n;
                }
                if (white && n > bestWhiteN) { bestWhite = cx; bestWhiteN = n; }
                if (!white && best != 4 && n > nearOtherN) { nearOther = cx; nearOtherN = n; }
            }
        for (int k = 0; k < 5; k++) if (seenKind[k]) s_warpBig[k] = s_warpBig[k] + 1;
        if (!s_warpSteer)
            return;
        s32 stick = 0;
        if (bestWhite >= 0)
        {
            s_warpWhiteFrames = s_warpWhiteFrames + 1;
            stick = (bestWhite - sol) * 4;
            snprintf(s_warpLast, sizeof(s_warpLast), "white at x %d (%d cells), Solgaleo %d", bestWhite, bestWhiteN, sol);
        }
        else if (nearOther >= 0 && nearOtherN >= 3 && nearOther > sol - 90 && nearOther < sol + 90)
            stick = nearOther >= sol ? -150 : 150;          // dodge a coloured hole
        else if (warmN >= 4)
            stick = (warmX / warmN - sol) * 3;               // fly through the orange rings
        stick = stick > 150 ? 150 : (stick < -150 ? -150 : stick);
        if (stick != 0)
        {
            ButtonsStick(stick, 0, 3);
            s_warpSteers = s_warpSteers + 1;
            s_warpLastX = stick;
        }
    }

    void WarpRideScene(bool inRide)
    {
        s_warpWatching = inRide;
    }

    std::string WarpAutoCommand(const std::string &arg)
    {
        if (arg == "on" || arg == "off" || arg == "log")
        {
            s_warpAuto = arg != "off";
            s_warpSteer = arg == "on";
            s_warpFrames = s_warpWhiteFrames = s_warpSteers = 0;
            for (int k = 0; k < 6; k++) s_warpBig[k] = s_warpBigMax[k] = 0;
        }
        return Utils::Format("warp: big holes (frames/max cells) white %lu/%lu green %lu/%lu red %lu/%lu yellow %lu/%lu blue %lu/%lu | ",
                             s_warpBig[0], s_warpBigMax[0], s_warpBig[1], s_warpBigMax[1], s_warpBig[2], s_warpBigMax[2],
                             s_warpBig[3], s_warpBigMax[3], s_warpBig[4], s_warpBigMax[4])
             + Utils::Format("auto %s%s, %s, frames %lu, white seen %lu, steers %lu, last stick %ld, Solgaleo x %ld | %s",
                             s_warpAuto ? "on" : "off", s_warpSteer ? "" : " (log only)", s_warpWatching ? "in the ride" : "not in the ride",
                             s_warpFrames, s_warpWhiteFrames, s_warpSteers, s_warpLastX, s_warpSolX, s_warpLast);
    }

    static bool ActionsOnScreen(const Screen &screen)
    {
        SampleRefresh(screen);
        SampleWarpRide(screen);
        SamplePelago(screen);
        SampleFestival(screen);
        if (screen.IsTop)
            return false;
        // Each read below makes the emulator download the bottom screen from the GPU and wait for
        // it, every frame (docs/PERF.md). With [perf] probe_gate only the probes the scene uses run;
        // a probe whose gate is closed reads as not seen. One thinned this frame (PerfGate::ThinEvery:
        // its gate open, its read skipped) keeps its last result.
        const u32 want = s_probeWant;
        if (!(want & (PerfGate::WantXMenu | PerfGate::ThinXMenu)))
        {
            s_xmenuSeen = s_page2Seen = false;
            s_xmenuSame = 0;
        }
        if (!(want & PerfGate::WantParty))
            s_partyListSeen = false;
        if (want & PerfGate::ThinBattle)
        {
            s_powerKept = s_frames;   // the last read stands for this frame (ActionProbeFlags' age)
            PerfGate::CountBattleThinned();
        }
        if ((want & PerfGate::WantAll) == 0)
            return false;
        const FbLayout fb = GetLayout(screen);
        static PerfGate::ReadPace s_pace;   // while a map loads the game swaps far more often than it shows
        if ((want & PerfGate::WantXMenu) && s_pace.Due(osGetTime(), PerfGate::ReadGap))
        {
            bool all = true;
            for (const PixelProbe &p : XMenuProbe)
                all = all && Matches(fb, p);
            bool background = false;
            for (const PixelProbe &p : XMenuBackground)
                background = background || Matches(fb, p);
            all = all && background;
            const u32 same = s_xmenuSame;
            s_xmenuSame = same > 0 && all == s_xmenuSeen ? (same < PerfGate::ThinSettle ? same + 1 : same) : 1;
            s_xmenuSeen = all;
            s_page2Seen = all && Matches(fb, XMenuPage2Probe);
            s_xmenuFrame = s_frames;
            PerfGate::CountXMenuRead();
        }
        static PerfGate::ReadPace s_partyPace;
        if ((want & PerfGate::WantParty) && s_partyPace.Due(osGetTime(), PerfGate::ReadGap))
        {
            const FbSource src = { fb, (s32)BottomWidth };
            s_partyListSeen = PartyListAt({ &src, ReadFb }, s_tolerantChecks);
        }
        if (!(want & PerfGate::WantBattle))
            return false;   // closed: the battle results go stale (ActionProbeFlags: older than 2 frames reads none)
        // one read for the power button, Z rows from the game's Z list when it
        // is there, tolerant pixel checks unless [display] tolerant_checks = off (BattlePowerProbe).
        static BattlePower candidate = BattlePower::None;
        // Not run for a while (battle_gate): what it saw then is no head start now.
        if (s_frames - s_powerKept > PerfGate::MovesLinger)
        {
            candidate = BattlePower::None;
            s_powerCount = 0;
        }
        const FbSource fbSrc = { fb, (s32)BottomWidth };
        const Match::Source fbMatch = { &fbSrc, ReadFb };
        const BattlePowerRead read = ReadBattlePower(fbMatch, UnpackPowerHint(s_powerHint), s_tolerantChecks,
                                                     candidate, s_burstAllowed);
        PerfGate::CountBattleRead();
        // The Z button's shine can take a few frames down to 2 of 8 points: a Z seen clearly
        // (6+) in the last 30 frames still counts, so the HD Z-Power chip does not flicker.
        // Settled (1 read in PerfGate::BattleGap): as many reads as 30 frames have at 1 in 3 (PowerHold).
        const u32 hold = PerfGate::PowerHold((want & PerfGate::SettledBattle) != 0);
        static u32 zClear = 0;
        if (read.zStrong) zClear = s_frames;
        BattlePower probed = read.power;
        // The loose shape (BattleRules.hpp) only while Necrozma is the player's battler.
        // Like Z: the button's shine and sparkles can miss a frame, so Burst seen in the last 30 frames
        // still counts (a tap on a missed frame said "Power button not confirmed").
        static u32 burstClear = 0;
        if (probed == BattlePower::Burst)
            burstClear = s_frames;
        const BattlePower power = probed == BattlePower::None && candidate == BattlePower::Z && s_frames - zClear < hold
                                  ? BattlePower::Z
                                  : probed == BattlePower::None && candidate == BattlePower::Burst && s_frames - burstClear < hold
                                  ? BattlePower::Burst : probed;
        for (unsigned i = 0; i < 16; ++i) s_powerPixels[i] = read.pixels[i];
        for (unsigned i = 0; i < 12; ++i) s_burstPixels[i] = read.burst[i];
        s_burstLoose = ProbeBattleBurstLoose(read.burst);
        s_powerScores = read.megaScore | (read.zScore << 8) | (read.burstScore << 16) | (read.zRowsFromState ? 1u << 24 : 0);
        // Counted in reads, not frames: until it is through the gate reads every frame (PerfGate::BattleUrgent).
        // A settled read that disagrees starts it over: every frame again until 3 reads agree.
        const u32 count = power == candidate ? (s_powerCount < 3 ? s_powerCount + 1 : 3) : 1;
        s_powerCount = count;
        candidate = power;
        s_powerSeen = count >= 3 ? power : BattlePower::None;
        s_zSlotsSeen = read.zRows;
        s_powerFrame = s_frames;
        s_powerKept = s_frames;
        return false;
    }

    void StartActions(void)
    {
        UI::Record::Init();
        FestivalPlazaSamplePoints();
        OSD::Run(ActionsOnScreen);
    }

    // The scene every frame: SceneModule keeps its answer for the frame pass and CroModuleOf
    // remembers modules (Scene.cpp), so this is a few checked reads, and a step waiting for a
    // scene (every X menu entry: "wait-for <scene>") no longer ends up to 4 frames late.
    // The battle and move-learn reads stay on every 5th frame (the probe is per frame).
    static void ReadWorld(u32 sceneManager, bool now)
    {
        s_world.scene = SceneModule(sceneManager);
        s_tolerantChecks = GetSettings().tolerantChecks;
        if (now || QuickSaveRunning() || s_frames % 5 == 0)
        {
            s_world.flags &= ~(WorldBattleCommand | WorldBattleMoves | WorldLearnAsk | WorldLearnList | WorldLearnConfirm
                               | WorldTrainerBattle | WorldRoyalBattle);
            const BattleState battle = s_world.scene == SceneBattle ? ReadBattle(sceneManager) : BattleState();
            const BattleMenu menu = battle.menu;
            // A link battle's Run is the game's forfeit question (BattleMenu.cpp RunAllowed).
            if (!BattleCanRun(battle.kind) && !OnlineSessionActive()) s_world.flags |= WorldTrainerBattle;
            if (!BattleHasBag(battle.kind, battle.battleType)) s_world.flags |= WorldRoyalBattle;
            if (menu == BattleMenu::Command)
                s_world.flags |= WorldBattleCommand;
            if (menu == BattleMenu::Moves)
                s_world.flags |= WorldBattleMoves;
            if (s_world.scene == SceneBattle || s_world.scene == "WazaOshie")
                s_world.flags |= MoveLearnWorldFlags(sceneManager);
        }
        const bool festival = WatchFestival(sceneManager, s_world.scene);
        s_festivalLock.Lock();
        // The quit view also from the text read (OnlineFlow), for Select's leave action where the
        // pixel check misses.
        const u32 bottom = festival && OnlineFlowPlazaQuitAsked() ? (u32)WorldFestivalQuit : s_festivalBottom;
        s_world.flags = (s_world.flags & ~WorldFestivalMask)
            | (festival ? WorldFestivalActive | bottom : 0);
        s_festivalLock.Unlock();
        if (!festival && s_world.scene == SceneField && FieldState(sceneManager) == 0)
            s_world.flags |= WorldFestivalField;
        WatchPelago(sceneManager, s_world.scene);
        s_pelagoLock.Lock();
        s_world.flags = (s_world.flags & ~WorldPelagoMask) | (s_pelagoWatching ? s_pelagoBottom | s_pelagoTop : 0);
        s_pelagoLock.Unlock();
        s_world.flags = (s_world.flags & ~(WorldXMenu | WorldXMenuPage2 | WorldPartyList | WorldBattleMega | WorldBattleZ | WorldBattleZList | WorldBattleZSlotMask)) | ActionProbeFlags();
        const u32 save = WorldSaveAsk | WorldSaveDone | WorldSaveIdle;
        s_world.flags = (s_world.flags & ~save) | QuickSaveWorldFlags(sceneManager);
        const u32 box = WorldBoxIdle | WorldBoxModal | WorldBoxCarrying;
        s_world.flags = (s_world.flags & ~box) | (s_world.scene == SceneBox ? BoxWorldFlags(sceneManager) : 0);
    }

    std::string PowerProbeReport(void)   // test: what the Mega / Z button probe reads
    {
        std::string out = Utils::Format("powerprobe: seen %u, z score %u, frame age %lu |",
                                        (unsigned)s_powerSeen, BattleZScore(s_powerPixels), s_frames - s_powerFrame);
        for (unsigned i = 0; i < 16; ++i)
            out += Utils::Format(" %u,%u,%u", s_powerPixels[i].r, s_powerPixels[i].g, s_powerPixels[i].b);
        out += Utils::Format(" | burst%s%s", s_burstLoose ? " (shape ok)" : "", s_burstAllowed ? " (necrozma)" : "");
        const u32 scores = s_powerScores, hint = s_powerHint;
        out += Utils::Format(" | tolerant %s: mega %lu/8, z %lu/8, burst %lu/12, z rows %s | hint%s%s%s %lX",
                             s_tolerantChecks ? "on" : "off", scores & 0xFF, (scores >> 8) & 0xFF, (scores >> 16) & 0xFF,
                             (scores >> 24) & 1 ? "from the game's list" : "from pixels",
                             (hint & 1) ? " mega-stone" : "", (hint & 2) ? " burst-ready" : "",
                             (hint & 4) ? " z-listed" : "", (hint >> 8) & 0x0F);
        for (unsigned i = 0; i < 12; ++i)
            out += Utils::Format(" %u,%u,%u", s_burstPixels[i].r, s_burstPixels[i].g, s_burstPixels[i].b);
        return out;
    }

    void ActionSetBurstAllowed(bool necrozma)   // the loose Ultra Burst probe counts only then
    {
        s_burstAllowed = necrozma;
    }

    void ActionSetPowerHint(const BattlePowerHint &hint)
    {
        s_powerHint = PackPowerHint(hint);
    }

    // This pass' word is out already (UpdateProbeWant): the probe reads now, not from the next pass.
    static void PowerProbeNow(void)
    {
        s_probeWant = (s_probeWant & ~(PerfGate::ThinBattle | PerfGate::SettledBattle)) | PerfGate::WantBattle;
    }

    void ActionMoveListUp(bool up, bool known, u32 list, u8 chooser)
    {
        s_moveListKnown = true;
        s_moveListSaid = s_frames;
        // Doubles: the second Pokémon's list after the first's (another object, or the game asking the other one),
        // also if the command menu between them was not read.
        const bool other = up && known && s_moveListWasUp && (list != s_moveListObject || chooser != s_moveListChooser);
        const bool came = up && (!s_moveListWasUp || !known || other);
        s_moveListWasUp = up;
        s_moveListObject = up && known ? list : 0;
        s_moveListChooser = up && known ? chooser : 0;
        if (!up) return;
        s_moveListUp = s_frames;
        if (came)
            s_moveListCame = s_frames;
        if (came || !(s_probeWant & (PerfGate::WantBattle | PerfGate::ThinBattle)))
            PowerProbeNow();
    }

    void ActionPowerInput(void)
    {
        s_powerInput = s_frames;
        PowerProbeNow();
    }

    // A thinned frame refreshes s_powerKept; a closed gate does not, so the results expire 2 frames later.
    bool ActionPowerIsBurst(void)   // the Mega flag is Ultra Burst's button
    {
        return s_frames - s_powerKept <= 2 && s_powerSeen == BattlePower::Burst;
    }

    u32 ActionProbeFlags(void)
    {
        const bool fresh = s_frames - s_powerKept <= 2;
        const BattlePower power = fresh ? s_powerSeen : BattlePower::None;
        const u8 slots = fresh ? s_zSlotsSeen : 0;
        return (s_xmenuSeen ? WorldXMenu : 0) | (s_page2Seen ? WorldXMenuPage2 : 0)
               | (s_partyListSeen ? WorldPartyList : 0)
               | (power == BattlePower::Mega || power == BattlePower::Burst ? WorldBattleMega
                  : power == BattlePower::Z ? WorldBattleZ : 0)
               | (slots ? WorldBattleZList | ((u32)slots << 12) : 0);
    }

    static std::string DescribeWorld(const ActionWorld &world)
    {
        return Utils::Format("scene %s%s%s%s%s%s", world.scene.empty() ? "(none)" : world.scene.c_str(),
                             (world.flags & WorldXMenu) ? ", x menu" : "",
                             (world.flags & WorldXMenuPage2) ? " page 2" : "",
                             (world.flags & WorldBattleCommand) ? ", battle command" : "",
                             (world.flags & WorldBattleMoves) ? ", battle moves" : "",
                             (world.flags & WorldBoxIdle) ? ", box idle"
                             : (world.flags & WorldBoxModal) ? ", box modal"
                             : (world.flags & WorldBoxCarrying) ? ", box carrying" : "")
               + ((world.flags & WorldPartyList) ? ", party list" : "")
               + ((world.flags & WorldPelagoIsle) ? ", pelago isle" : (world.flags & WorldPelagoAsk) ? ", pelago ask"
                  : (world.flags & WorldPelagoClear) ? ", pelago dimmed goodbye" : "")
               + ((world.flags & WorldPelagoMessage) ? ", pelago top message" : "")
               + ((world.flags & WorldLearnAsk) ? ", learn ask" : (world.flags & WorldLearnList) ? ", learn list"
                  : (world.flags & WorldLearnConfirm) ? ", learn confirm" : "");
    }

    static void BeginCapture(void)
    {
        s_savedCapture = InputCaptureRequest();
        InputCaptureBegin(~0u, true, true);
        s_capturing = true;
    }

    static void EndCapture(void)
    {
        ButtonsActionSet(0);
        CursorActionTouch(false, 0, 0);
        const u32 saved = s_savedCapture;
        if (saved == 0)
            InputCaptureEnd();
        else
            InputCaptureBegin(saved, (saved & CaptureStickBits) != 0, (saved & CaptureTouchBit) != 0);
        s_capturing = false;
    }

    // [perf] probe_gate: which bottom-screen probes ActionsOnScreen runs this frame. The scene is
    // cached per frame (Scene.cpp); the field state is read only in the field.
    static void UpdateProbeWant(u32 sceneManager)
    {
        static u32 s_activeFrame = 0, s_xPresses = 0, s_xFrame = 0, s_fieldFrame = 0;
        static PerfGate::FieldEntry s_entry;
        PerfGate::ProbeInputs in;
        in.gate = (PerfGate::Get() & PerfGate::ProbeGate) != 0;
        if (!in.gate)
        {
            s_probeWant = PerfGate::WantAll;
            return;
        }
        const std::string scene = SceneModule(sceneManager);
        in.scene = scene == SceneField ? PerfGate::ProbeScene::Field
                   : scene == SceneParty ? PerfGate::ProbeScene::Party
                   : scene == SceneBattle ? PerfGate::ProbeScene::Battle : PerfGate::ProbeScene::Other;
        in.busy = s_runner.Running() || QuickSaveRunning();
        in.xmenuSeen = s_xmenuSeen;
        const u32 presses = ButtonsXPresses();
        if (presses != s_xPresses) { s_xPresses = presses; s_xFrame = s_frames; }
        in.framesSinceXPress = s_frames - s_xFrame;
        if (in.scene == PerfGate::ProbeScene::Field)
            in.fieldState = FieldState(sceneManager);
        if (s_entry.Step(in.scene, !scene.empty(), in.fieldState, s_xmenuSeen))
            s_fieldFrame = s_frames;
        in.framesInField = s_frames - s_fieldFrame;
        in.noMenuBefore = s_entry.noMenu;
        in.framesSinceXMenuRead = s_frames - s_xmenuFrame;
        in.xmenuSettled = s_xmenuSame >= PerfGate::ThinSettle;
        // Said every second pass in battle; silent for more than 4 (the native battle menus are off): probe as before.
        in.battleGate = (PerfGate::Get() & PerfGate::BattleGate) != 0 && s_moveListKnown && s_frames - s_moveListSaid <= 4;
        in.framesSinceMoves = s_frames - s_moveListUp;
        in.framesSinceMovesCame = s_frames - s_moveListCame;
        if (in.scene == PerfGate::ProbeScene::Battle && in.busy)
            s_powerInput = s_frames;   // a step tapping the game's button (or a move): it may change
        in.framesSincePowerInput = s_frames - s_powerInput;
        in.framesSincePowerRead = s_frames - s_powerFrame;
        in.powerSettled = s_powerCount >= 3;
        in.battleGap = PerfGate::BattleGap();
        if (PerfGate::FieldActive(in))
            s_activeFrame = s_frames;
        in.framesSinceActive = s_frames - s_activeFrame;
        s_probeWant = PerfGate::ProbeWant(in);
    }

    // Refresh, and its switch-Pokémon picker (a scene of its own). Every pass, not only while an
    // action runs: the action that opens Refresh ends in there, and its probe went on in every frame
    // after leaving, until the next action (Thor, no speed limit: the field at 320 instead of 540).
    static void WatchRefresh(const std::string &scene)
    {
        s_refreshLock.Lock();
        s_refresh.Scene(scene == "Kawaigari" ? 1u : scene == "ParurePokeList" ? 2u : 0u, osGetTime());
        s_refreshLock.Unlock();
    }

    void ActionsUpdate(u32 sceneManager, std::vector<std::string> &log)
    {
        s_frames++;
        UpdateProbeWant(sceneManager);
        WatchRefresh(SceneModule(sceneManager));
        if (!s_runner.Running())
        {
            if (s_frames % 15 == 0)
            {
                const auto scene = SceneModule(sceneManager);
                WatchPelago(sceneManager, scene);
                WatchFestival(sceneManager, scene);
            }
            if (s_capturing)
                EndCapture();
            return;
        }

        const ActionWorld before = s_world;
        ReadWorld(sceneManager, false);
        if (s_world.scene != before.scene || s_world.flags != before.flags)
            log.push_back("action: sees " + DescribeWorld(s_world)
                          + Utils::Format(" (frame %lu)", s_frames - s_startFrame));
        const ActionOutput out = s_runner.Update(s_world, log);
        if (!s_runner.Running())
        {
            EndCapture();
            return;
        }
        ButtonsActionSet(out.keys);
        CursorActionTouch(out.touching, out.x, out.y);
    }

    void ActionsCatchUp(u32 sceneManager, std::vector<std::string> &log)
    {
        // Started after this frame's ActionsUpdate, and not updated since.
        if (s_runner.Running() && s_startFrame == s_frames) ActionsUpdate(sceneManager, log);
    }

    bool ActionCommand(const std::string &args, u32 sceneManager, std::vector<std::string> &log)
    {
        if (args == "status")
        {
            ReadWorld(sceneManager, true);
            log.push_back(s_runner.Status() + "; sees " + DescribeWorld(s_world));
        }
        else if (args == "cancel")
        {
            s_runner.Cancel(log);
            if (s_capturing)
                EndCapture();
        }
        else if (args == "list")
        {
            std::string line = "action: list";
            for (const ActionDef &def : Actions())
                line += std::string(" | ") + def.name + ": " + def.summary;
            log.push_back(line);
        }
        else if (const ActionDef *def = FindAction(args))
            ActionStart(*def, sceneManager, log);
        else
            return false;
        return true;
    }

    bool ActionStart(const ActionDef &def, u32 sceneManager, std::vector<std::string> &log)
    {
        if (QuickSaveRunning() && &def != &QuickSaveAction() && &def != &QuickSaveFromMenuAction())
        {
            log.push_back("action: refused: quick save is running");
            return false;
        }
        ReadWorld(sceneManager, true);
        const ActionDef &selected = std::string(def.name) == "close" && s_world.scene == PelagoScene
                                    ? PelagoLeaveAction(true) : def;
        if (!s_runner.Start(selected, s_world, log))
            return false;
        s_startFrame = s_frames;
        if (!s_capturing)
            BeginCapture();
        return true;
    }

    bool ActionSucceeded(void) { return s_runner.Succeeded(); }

    bool ActionRunning(void)
    {
        return s_runner.Running();
    }
}
