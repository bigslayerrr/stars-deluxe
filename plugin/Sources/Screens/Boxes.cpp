#include "Screens/Boxes.hpp"
#include "MenuInputPolicy.hpp"
#include "Lang.hpp"

#include <cstring>

#include <3ds.h>
#include <CTRPluginFramework.hpp>

#include "Actions.hpp"
#include "AutoPanel.hpp"
#include "Box.hpp"
#include "Buttons.hpp"
#include "Cursor.hpp"
#include "Framebuffer.hpp"
#include "Panel.hpp"
#include "Party.hpp"
#include "PerfGate.hpp"
#include "Screens/BoxesGrid.hpp"
#include "Screens/BoxesStyled.hpp"
#include "Widescreen.hpp"
#include "Screens/PromptTaps.hpp"
#include "Screens/SubScreens.hpp"
#include "Screens/Dialogue.hpp"
#include "SpeciesData.hpp"
#include "Screens/OnlineTrade.hpp"
#include "Screens/PressLead.hpp"
#include "UI/Assets.hpp"
#include "UI/Design.hpp"
#include "UI/Device.hpp"
#include "UI/GameAssets.hpp"
#include "UI/Layer.hpp"
#include "UI/PokeIcons.hpp"
#include "UI/ScreenBuffer.hpp"
#include "UI/Record.hpp"
#include "UI/StyleD.hpp"
#include "UI/Theme.hpp"
#include "Widescreen.hpp"

namespace OneScreen
{
    using namespace CTRPluginFramework;

    static_assert(BoxesKeyA == (u32)Key::A && BoxesKeyL == (u32)Key::L && BoxesKeyR == (u32)Key::R
                  && BoxesKeyX == (u32)Key::X && BoxesKeyY == (u32)Key::Y, "box keys");

    // Keys the native screen takes from the game while it waits for input.
    // The D-pad and B stay with the game: its cursor is the one shown, and B
    // puts a held Pokémon back or leaves the PC. X is taken only so the game
    // doesn't switch to another mode under the native screen.
    static const u32 CaptureKeys = Key::A | Key::L | Key::R | Key::X | Key::Y;
    // Slots are read again this often, and whenever the box or mode changes.
    static const u32 RefreshFrames = 30;
    // After the Box scene starts, hold the panel off this long while its
    // screen isn't readable yet, so it doesn't flash on.
    static const u32 EnterFrames = 90;
    // The listener reads as none of the known ones for a few frames between
    // modes (e.g. ~8 after a drop); only hide after this many.
    static const u32 UnknownFrames = 20;

    // --- Shared with the OSD callback (game thread) ---
    static Mutex          s_lock;
    static BoxesView      s_shared;             // under s_lock
    static volatile u32   s_sharedVersion = 0;
    static volatile bool  s_shown = false;
    static volatile bool  s_details = false;
    static const char *const Owner = "boxes";   // UI::ScreenBuffer
    // The badge (details page) lives at the buffer's tail, the box window at
    // its head; the two never overlap.
    static const size_t   BadgeBytes = BoxesBadgeArea.w * BoxesBadgeArea.h * 4;
    static const size_t   PixelBytes = UI::ScreenBuffer::Bytes - BadgeBytes;

    // --- Plugin thread ---
    static bool s_enabled = true;
    static bool s_forcedOff = false;    // we hold the panel off (AutoPanel manual override)
    static bool s_yield = false;        // the player turned the panel on: hidden until the PC closes
    static bool s_capturing = false;
    static bool s_ourAction = false;    // an action of ours is running
    static u32  s_frames = 0, s_enteredAt = 0, s_refreshedAt = 0, s_detailsAt = 0;
    // The HD box picker (A on "Box List"): counted box by box while it is open.
    static int  s_countNext = 32;
    static int  s_jumpFrom = -1;
    static u32  s_jumpAt = 0;
    static bool s_jumpKeys = false;     // B is captured for a jump (NavCapture)
    static u32  s_pickRepeatAt = 0, s_pickRepeatKey = 0;
    static const u32 PickKeys = Key::DPadUp | Key::DPadDown | Key::DPadLeft | Key::DPadRight
                                | Key::CPadUp | Key::CPadDown | Key::CPadLeft | Key::CPadRight | Key::B;
    static u32  s_unknown = 0;          // frames in a row the mode was unknown
    // D-pad moves the HD layout makes differently from the game's (BoxNavFor): the keys taken
    // at the current cursor, a held key's repeat, the move under way and its one-key press.
    static u32  s_navMask = 0;          // BoxNav bits in the capture now
    static u32  s_navRepeatDir = 0, s_navRepeatAt = 0;
    static u32  s_navTarget = ~0u, s_navAt = 0;
    static u32  s_navPressFrames = 0;
    static u32  s_navHeldPrev = 0, s_navQueued = 0, s_navFrom = 0;
    static bool s_navNative = false;    // the move under way is the game's own (any step counts)
    static std::string s_prevScene;
    static const u32 TraceSize = 96;
    static std::string s_trace[TraceSize];
    static u32 s_traceCount = 0;
    static BoxView s_game;              // latest read
    static BoxesView s_view;            // what we show
    static bool s_dirty = false;
    static bool s_haveView = false;
    static bool s_gameFont = false;     // the game font was loaded at the last publish
    static u32  s_lrKey = 0;            // L or R pressed, acted on when released
    static bool s_lrSpoiled = false;    // ... unless the other one joined in (L+R: panel)

    // --- Box icons (docs/BOXES.md, "Icons") ---
    // Loaded on the plugin thread a few per frame while the screen shows,
    // freed when it hides. The OSD callback draws from the cache under
    // s_iconLock; the plugin thread takes it only to add an icon or clear.
    static const u32 IconsPerFrame = 3;
    // A redraw costs ~50 ms of the game thread (emulated): while icons come
    // in, redraw when a batch is complete or at most this often.
    static const u32 IconRedrawFrames = 8;
    static const u32 WantedIcons = BoxSlots + BoxPartySlots + 1;    // box, party, the held one
    static Mutex               s_iconLock;
    static UI::PokeIconCache   s_icons;
    static UI::PokeIconArchive s_iconArchive;
    static UI::PokeIconTable   s_iconTable;
    static Handle              s_romfs = 0;
    static bool                s_iconsOpen = false;
    static bool                s_iconsSettled = true;   // every wanted icon is in (or failed), logged
    static u32                 s_iconsStart = 0;        // frame the current batch started
    static u32                 s_iconsDecoded = 0;
    static u32                 s_iconsShownAt = 0;      // frame of the last redraw for new icons
    static bool                s_iconsPending = false;  // decoded, not drawn yet
    static u64                 s_iconTicks = 0, s_iconTicksMax = 0;  // decode time: total, worst frame
    static u32                 s_pickerClosedAt = 0;    // frame; the cache shrinks again a little later
    static volatile u32        s_drawTicksMax = 0;      // OSD: slowest redraw since the last log
    static volatile u32        s_drawTicksLast = 0;     // OSD: the last redraw
    static bool                s_iconsEnabled = true;   // `boxes icons on|off`

    // --- OSD callback ---

    static UI::Layer s_layer, s_badge;
    static u32 s_drawnVersion = ~0u;
    static bool s_badgeDrawn = false;
    static BoxesView s_drawView;

    static bool BoxesGridOnScreen(const Screen &screen);

    // --- Alola Edge and Hau'oli Honeycomb (Screens/BoxesStyled.hpp) ---
    // When things happened, osGetTime (0: long ago). Under s_lock.
    struct Times { u64 enter = 0, cursor = 0, entry = 0, list = 0, out = 0, in = 0, lift = 0, card = 0, wall = 0; };
    static Times s_times;
    static int  s_cursorFrom = -1, s_entryFrom = -1, s_listFrom = -1, s_wallFrom = -1, s_dirShown = 1;
    // Plugin thread:
    static bool s_entered = false;      // the PC came up with this view
    static bool s_slide = false;        // this turn of the box slides (not a held key's, not the list's)
    static u32  s_navColumn = 0;        // the box column the cursor was last in
    static u32  s_navBack = BoxCursorParty + BoxPartySlots - 1;     // where it left for the Box List
    static BoxListDrag s_listDrag;
    static bool Styled(const BoxesView &v) { return v.look != PartyLook::Current; }

    static float Since(u64 ms, u64 now) { return ms != 0 && now >= ms ? (float)(now - ms) / 1000.f : 100.f; }
    static BoxesClock StyledClock(u64 now)
    {
        BoxesClock c;
        c.rest = MenuRestNow();
        c.still = UI::StyleD::CurrentMotion() != UI::Entrance::Motion::Full;
        c.shown = Since(s_times.enter, now);
        c.cursor.t = Pressed(Since(s_times.cursor, now));
        c.cursor.from = s_cursorFrom;
        c.entry.t = Pressed(Since(s_times.entry, now));
        c.entry.from = s_entryFrom;
        c.list.t = Pressed(Since(s_times.list, now));
        c.list.from = s_listFrom;
        c.wall.t = Since(s_times.wall, now);
        c.wall.from = s_wallFrom;
        c.out = Since(s_times.out, now);
        c.in = Since(s_times.in, now);
        c.dir = s_dirShown;
        c.lift = Since(s_times.lift, now);
        c.card = Since(s_times.card, now);
        return c;
    }

    // What changed from `o` to `v` starts its motion. Under s_lock.
    static void StartMotion(const BoxesView &o, const BoxesView &v)
    {
        if (!Styled(v)) return;
        const u64 now = osGetTime();
        if (s_entered)
        {
            s_times = Times();
            s_times.enter = now;
            s_entered = false;
            return;
        }
        if (v.turning != 0 && o.turning == 0)
        {
            s_times.out = s_slide ? now : 0;
            s_times.in = 0;
            s_dirShown = v.turning;
        }
        else if (v.turning == 0 && o.turning != 0)
        {
            s_times.in = s_slide ? now : 0;
            s_times.out = 0;
            s_dirShown = o.turning;
        }
        // (Also when the wallpaper is changed in the game's menu.)
        if (o.wall != v.wall) { s_times.wall = now; s_wallFrom = o.wall; }
        if (o.cursor != v.cursor) { s_times.cursor = now; s_cursorFrom = (int)o.cursor; }
        if (!v.picker || !o.picker) s_times.list = 0;
        else if (o.pickCursor != v.pickCursor) { s_times.list = now; s_listFrom = o.pickCursor; }
        if (v.mode == BoxMode::Carrying && o.mode != BoxMode::Carrying) s_times.lift = now;
        const BoxCard &a = o.card, &b = v.card;
        if (b.kind != BoxCard::None && (a.kind != b.kind || a.text != b.text || a.entries.size() != b.entries.size()))
        {
            s_times.card = now;
            s_times.entry = 0;
        }
        else if (a.cursor != b.cursor) { s_times.entry = now; s_entryFrom = a.cursor; }
    }

    // The PC's Battle Team tab has no HD page (the grid would show the party): the game draws the
    // team on the bottom screen and the picked Pokemon's summary on the top. The tab is told by its
    // header bar, purple there (blue on the boxes, yellow on items), read off the game's bottom
    // screen; the HD boxes then step aside and the game's screen goes in the corner panel rather
    // than the large window, which covered the summary.
    static volatile bool s_sampleBottom = false;
    static volatile u32 s_teamSeen = 0;     // bottom frames in a row with the purple bar
    static bool s_team = false;
    static const u32 TeamFrames = 6;
    static bool IsTeamPurple(u8 r, u8 g, u8 b) { return b > g + 40 && r > g + 5; }
    static void SampleTeamHeader(const Screen &screen)
    {
        static const s16 points[2][2] = { { 4, 4 }, { 150, 3 } };
        const FbLayout fb = GetLayout(screen);
        bool purple = true;
        for (const auto &p : points)
        {
            u8 r = 0, g = 0, b = 0;
            DecodePixel(fb.origin + p[0] * fb.stepX + p[1] * fb.stepY, fb.format, r, g, b);
            purple = purple && IsTeamPurple(r, g, b);
        }
        s_teamSeen = purple ? s_teamSeen + 1 : 0;
    }

    // The Marking card goes after the grid so it is presented later: on top.
    static bool BoxesOnScreen(const Screen &screen)
    {
        static PerfGate::ReadPace s_pace;   // a loading screen swaps far more often than it shows
        if (!screen.IsTop && s_sampleBottom && s_pace.Due(osGetTime(), PerfGate::ReadGap))
            SampleTeamHeader(screen);
        const bool drew = BoxesGridOnScreen(screen);
        PcMarkingOnScreen(screen);
        return drew;
    }

    static bool BoxesGridOnScreen(const Screen &screen)
    {
        if (!screen.IsTop)
            return false;
        // While the host draws, the details page is the HD card (BoxDetails.cpp), which has
        // the buffer and its own Y prompt; a link trade's box is the online trade box (mockup
        // 07, Screens/OnlineTrade.cpp, its own host-only layer).
        if (!s_shown || (UI::Record::HostActive() && (s_details || OnlineTradeBoxActive())))
        {
            s_layer.Hide();
            s_badge.Hide();
            UI::ScreenBuffer::GiveBack(Owner);
            return false;
        }
        bool fresh = false;
        u8 *pixels = UI::ScreenBuffer::Borrow(Owner, fresh);
        if (pixels == nullptr)
        {
            s_layer.Hide();
            s_badge.Hide();
            return false;
        }
        UiInitFont();
        const UI::Surface fb = SurfaceFromScreen(screen);
        if (fresh)
        {
            s_badge.Hide();
            s_layer.Hide();
            s_badge = UI::Layer();
            s_layer = UI::Layer();
        }
        // Details draws only the badge; the normal view draws only the menu.
        // Accumulate each present without short-circuiting GPU work.
        bool drew = false;
        if (s_details)
        {
            s_layer.Hide();
            if (!s_badge.Matches(fb))
            {
                if (!s_badge.SetupHiRes(fb, BoxesBadgeArea, 8, UI::BadgeSlot, pixels + PixelBytes, BadgeBytes))
                    return false;
                s_badgeDrawn = false;
            }
            if (!s_badgeDrawn)
            {
                UI::Canvas canvas = s_badge.Begin();
                DrawBoxesBadge(canvas);
                s_badgeDrawn = true;
            }
            drew |= s_badge.Present(fb);
            return drew;
        }

        s_badge.Hide();
        bool redraw = s_sharedVersion != s_drawnVersion;
        // The two looks take the whole picture, and draw every frame while something moves.
        static bool s_styled = false, s_moving = false;
        s_lock.Lock();
        const bool styled = Styled(s_shared);
        const BoxesClock clock = styled ? StyledClock(osGetTime()) : BoxesClock();
        s_lock.Unlock();
        const bool moving = styled && BoxesStyledMoving(PartyLook::Edge, clock);
        redraw = redraw || moving || (styled && s_moving);
        if (!s_layer.Matches(fb) || styled != s_styled)
        {
            // The badge's part of the buffer too: nothing but the host draws these looks, and it
            // has the details page itself.
            if (!(styled ? s_layer.SetupHiRes(fb, UI::Rect{ 0, 0, 400, 240 }, 0, UI::MenuSlot, pixels, UI::ScreenBuffer::Bytes)
                         : s_layer.SetupHiRes(fb, BoxesArea, BoxesRadius, UI::MenuSlot, pixels, PixelBytes)))
                return false;
            s_styled = styled;
            redraw = true;
        }
        if (redraw)
        {
            s_lock.Lock();
            s_drawView = s_shared;
            s_drawnVersion = s_sharedVersion;
            s_lock.Unlock();
            UI::Canvas canvas = s_layer.Begin();
            const u64 start = svcGetSystemTick();
            s_iconLock.Lock();
            if (Styled(s_drawView)) DrawBoxesStyled(canvas, s_drawView, clock, &s_icons);
            else DrawBoxes(canvas, s_drawView, &s_icons);
            s_iconLock.Unlock();
            const u32 ticks = (u32)(svcGetSystemTick() - start);
            if (ticks > s_drawTicksMax)
                s_drawTicksMax = ticks;
            s_drawTicksLast = ticks;
            s_moving = moving;
        }
        drew |= s_layer.Present(fb);
        return drew;
    }

    void StartBoxes(void)
    {
        OSD::Run(BoxesOnScreen);
    }

    // --- Plugin thread ---

    static void Publish(void)
    {
        if (!s_dirty)
            return;
        s_dirty = false;
        s_lock.Lock();
        StartMotion(s_shared, s_view);
        s_shared = s_view;
        s_sharedVersion = s_sharedVersion + 1;
        s_lock.Unlock();
    }

    static const std::string &LabelAt(u32 cursor)
    {
        static const std::string none;
        if (cursor < BoxSlots)
            return s_view.slots[cursor];
        if (cursor < BoxSlots + BoxPartySlots)
            return s_view.party[cursor - BoxSlots];
        return none;
    }

    static u16 IconAt(u32 cursor)
    {
        if (cursor < BoxSlots)
            return s_view.slotIcons[cursor];
        if (cursor < BoxSlots + BoxPartySlots)
            return s_view.partyIcons[cursor - BoxSlots];
        return 0;
    }

    static u8 BallAt(u32 cursor)
    {
        if (cursor < BoxSlots)
            return s_view.slotBalls[cursor];
        if (cursor < BoxSlots + BoxPartySlots)
            return s_view.partyBalls[cursor - BoxSlots];
        return 0;
    }

    static bool ReadGame(u32 address, void *dst, u32 size)
    {
        if (size == 0 || !Process::CheckAddress(address, MEMPERM_READ)
            || !Process::CheckAddress(address + size - 1, MEMPERM_READ))
            return false;
        std::memcpy(dst, (const void *)address, size);
        return true;
    }

    static double Ms(u64 ticks)
    {
        return (double)ticks / CPU_TICKS_PER_MSEC;
    }

    // The game's icon table, the RomFS and the icon archive, once per show.
    static void OpenIcons(std::vector<std::string> &log)
    {
        if (!s_iconsEnabled || s_iconsOpen)
            return;
        const u64 start = svcGetSystemTick();
        std::string error;
        if (!UI::FindPokeIconTable(ReadGame, s_iconTable, error))
        {
            log.push_back("boxes: icons not loaded (" + error + "), names only");
            return;
        }
        static const u32 lowPath[3] = { 0, 0, 0 };
        const FS_Path archive = { PATH_EMPTY, 1, "" };
        const FS_Path file = { PATH_BINARY, sizeof(lowPath), lowPath };
        const Result res = FSUSER_OpenFileDirectly(&s_romfs, ARCHIVE_ROMFS, archive, file, FS_OPEN_READ, 0);
        if (R_FAILED(res))
        {
            s_romfs = 0;
            log.push_back(Utils::Format("boxes: icons not loaded (can't open the RomFS, 0x%08lX), names only", (u32)res));
            return;
        }
        const Handle handle = s_romfs;
        const RomfsRead read = [handle](uint64_t offset, void *dst, u32 size) {
            u32 got = 0;
            return R_SUCCEEDED(FSFILE_Read(handle, &got, offset, dst, size)) && got == size;
        };
        if (!s_iconArchive.Open(read, error))
        {
            FSFILE_Close(s_romfs);
            s_romfs = 0;
            log.push_back("boxes: icons not loaded (a/0/6/2: " + error + "), names only");
            return;
        }
        s_iconsOpen = true;
        log.push_back(Utils::Format("boxes: icons: a/0/6/2, %lu entries, table 0x%08lX, egg %lu, opened in %.1f ms (%u KB)",
                                    s_iconArchive.Count(), s_iconTable.table, s_iconTable.egg,
                                    Ms(svcGetSystemTick() - start), (unsigned)(s_iconArchive.Bytes() / 1024)));
    }

    static void CloseIcons(void)
    {
        s_iconLock.Lock();
        s_icons.Clear();
        s_icons.SetCapacity(UI::PokeIconCache::DefaultCapacity);
        s_iconLock.Unlock();
        s_iconArchive.Close();
        if (s_romfs != 0)
            FSFILE_Close(s_romfs);
        s_romfs = 0;
        s_iconsOpen = false;
        s_iconsSettled = true;
        s_iconsPending = false;
    }

    static u16 IconFor(const Pk7 &mon)
    {
        if (!s_iconsOpen || mon.form == Pk7Form::Invalid || mon.species == 0)
            return 0;
        const u32 index = UI::PokeIconIndex(ReadGame, s_iconTable, mon.species, mon.altForm, mon.gender, mon.isEgg);
        return index < s_iconArchive.Count() && index <= 0xFFFF ? (u16)index : 0;
    }

    // A few of the icons on screen that aren't decoded yet; a redraw when
    // any came in, log lines once all of them are in.
    static void LoadIcons(std::vector<std::string> &log)
    {
        if (!s_iconsOpen)
            return;
        u32 wanted[WantedIcons + BoxSlots];
        const u32 count = WantedIcons + (Styled(s_view) && s_view.picker ? BoxSlots : 0);
        for (u32 i = 0; i < BoxSlots; i++)      // the box looked at in the Box List
            wanted[WantedIcons + i] = s_view.pickIcons[i] != 0 ? s_view.pickIcons[i] : UI::PokeIconNone;
        for (u32 i = 0; i < BoxSlots; i++)
            wanted[i] = s_view.slotIcons[i] != 0 ? s_view.slotIcons[i] : UI::PokeIconNone;
        for (u32 i = 0; i < BoxPartySlots; i++)
            wanted[BoxSlots + i] = s_view.partyIcons[i] != 0 ? s_view.partyIcons[i] : UI::PokeIconNone;
        wanted[WantedIcons - 1] = s_view.heldIcon != 0 ? s_view.heldIcon : UI::PokeIconNone;

        static UI::PokeIcon scratch;
        const u64 start = svcGetSystemTick();
        u32 done = 0;
        for (; done < IconsPerFrame; done++)
        {
            const u32 index = s_icons.Next(wanted, count);
            if (index == UI::PokeIconNone)
                break;
            if (s_iconsSettled)
            {
                s_iconsSettled = false;
                s_iconsStart = s_frames;
                s_iconsDecoded = 0;
                s_iconTicks = s_iconTicksMax = 0;
            }
            std::string error;
            bool ok = s_iconArchive.Load(index, scratch, error);
            if (ok)
            {
                s_iconLock.Lock();
                ok = s_icons.Store(scratch);
                s_iconLock.Unlock();
                if (!ok)
                    error = "no room in the cache";
            }
            if (!ok)
            {
                s_icons.Fail(index);
                log.push_back(Utils::Format("boxes: icon %lu not loaded (%s)", index, error.c_str()));
            }
            else
                s_iconsDecoded++;
        }
        if (done == 0)
        {
            if (s_iconsPending)
            {
                s_iconsPending = false;
                s_iconsShownAt = s_frames;
                s_dirty = true;
            }
            if (!s_iconsSettled)
            {
                s_iconsSettled = true;
                log.push_back(Utils::Format("boxes: icons: %lu decoded over %lu frames, %.1f ms (worst frame %.1f ms), "
                                            "cache %lu (%u KB), slowest redraw %.1f ms",
                                            s_iconsDecoded, s_frames - s_iconsStart, Ms(s_iconTicks),
                                            Ms(s_iconTicksMax), s_icons.Size(), (unsigned)(s_icons.Bytes() / 1024),
                                            Ms(s_drawTicksMax)));
                log.push_back(UI::ScreenBuffer::HeapLog("boxes icons in"));
                s_drawTicksMax = 0;
            }
            return;
        }
        const u64 ticks = svcGetSystemTick() - start;
        s_iconTicks += ticks;
        if (ticks > s_iconTicksMax)
            s_iconTicksMax = ticks;
        s_iconsPending = true;
        if (s_frames - s_iconsShownAt >= IconRedrawFrames)
        {
            s_iconsPending = false;
            s_iconsShownAt = s_frames;
            s_dirty = true;
        }
    }

    // What the two looks show of a Pokemon.
    static BoxMon FactsOf(const Pk7 &mon)
    {
        BoxMon m;
        if (mon.species == 0 || mon.form == Pk7Form::Invalid)
            return m;
        m.known = true;
        m.egg = mon.isEgg;
        m.icon = IconFor(mon);
        m.name = BoxMonLabel(mon);
        if (mon.isEgg)
            return m;
        char ot[3 * 13 + 1];
        Utf16ToUtf8(mon.otName, 13, ot, sizeof(ot));
        m.trainer = ot;
        m.species = mon.species;
        m.level = mon.level != 0 ? mon.level : SpeciesLevel(mon.species, mon.altForm, mon.exp);
        m.gender = mon.gender;
        m.shiny = mon.shiny;
        m.ball = mon.ball;
        SpeciesTypes(mon.species, mon.altForm, m.types);
        m.nature = NatureName(mon.nature);
        NatureStats(mon.nature, m.natureUp, m.natureDown);
        m.ability = UI::AssetAbilityName(mon.ability);
        if (mon.heldItem != 0)
            m.item = ItemName(mon.heldItem);
        for (int i = 0; i < 6; i++)
            if (mon.ivs[i] == 31) m.best |= (u8)(1 << i);
        return m;
    }
    static u8 FirstType(const Pk7 &mon)
    {
        u8 types[2] = { 0, 0 };
        if (mon.species == 0 || mon.form == Pk7Form::Invalid) return BoxTypeNone;
        if (mon.isEgg) return BoxTypeEgg;
        return SpeciesTypes(mon.species, mon.altForm, types) ? types[0] : (u8)0;
    }
    // The one at the cursor, for the left column and the details page.
    static void ReadCursorMon(void)
    {
        if (!Styled(s_view)) return;
        const u32 at = s_game.cursor;
        const BoxMon mon = at < BoxSlots ? FactsOf(ReadBoxMon(ReadBoxStorage(), s_game.tray, at))
                           : at < BoxSlots + BoxPartySlots && s_game.partyValid ? FactsOf(ReadParam(s_game.party[at - BoxSlots])) : BoxMon();
        if (mon != s_view.at)
        {
            s_view.at = mon;
            s_dirty = true;
        }
    }
    bool BoxesCursorMon(BoxMon &out)
    {
        out = s_view.at;
        return s_shown && Styled(s_view) && out.known;
    }

    // Reads the box on screen and the screen's party.
    static void Refresh(void)
    {
        // Polling the game is cheap compared with a 960x570 redraw/upload.
        // Publish only when a displayed field actually changes.
        const auto update = [](auto &old, const auto &value) {
            if (old != value)
            {
                old = value;
                s_dirty = true;
            }
        };
        const BoxStorage storage = ReadBoxStorage();
        update(s_view.tray, s_game.tray);
        update(s_view.unlocked, storage.valid ? storage.unlocked : 1u);
        update(s_view.boxName, BoxName(storage, s_game.tray));
        if (Styled(s_view)) update(s_view.wall, BoxWallpaper(storage, s_game.tray));
        for (u32 i = 0; i < BoxSlots; i++)
        {
            const Pk7 mon = ReadBoxMon(storage, s_game.tray, i);
            update(s_view.slots[i], BoxMonLabel(mon));
            update(s_view.slotBalls[i], mon.isEgg ? (u8)0 : mon.ball);   // the game shows no ball for an egg
            update(s_view.slotShiny[i], mon.shiny && !mon.isEgg && mon.form != Pk7Form::Invalid);
            update(s_view.slotIcons[i], IconFor(mon));
            if (Styled(s_view))
            {
                update(s_view.slotTypes[i], FirstType(mon));
                update(s_view.slotItem[i], mon.heldItem != 0 && !mon.isEgg && mon.species != 0 && mon.form != Pk7Form::Invalid);
            }
        }
        for (u32 i = 0; i < BoxPartySlots; i++)
        {
            const Pk7 mon = s_game.partyValid ? ReadParam(s_game.party[i]) : Pk7();
            update(s_view.party[i], s_game.partyValid ? BoxMonLabel(mon) : "");
            update(s_view.partyBalls[i], mon.isEgg ? (u8)0 : mon.ball);
            update(s_view.partyShiny[i], mon.shiny && !mon.isEgg && mon.form != Pk7Form::Invalid);
            update(s_view.partyIcons[i], s_game.partyValid ? IconFor(mon) : (u16)0);
            if (Styled(s_view))
                update(s_view.partyTypes[i], FirstType(mon));
        }
        ReadCursorMon();
        s_refreshedAt = s_frames;
    }

    static std::string Where(u32 cursor)
    {
        const std::string &label = LabelAt(cursor);
        switch (BoxCursorKindOf(cursor))
        {
        case BoxCursorKind::Slot:    return Utils::Format("slot %lu (%s)", cursor, label.empty() ? "empty" : label.c_str());
        case BoxCursorKind::Party:   return Utils::Format("party %lu (%s)", cursor - BoxSlots + 1, label.empty() ? "empty" : label.c_str());
        case BoxCursorKind::Name:    return "box name";
        case BoxCursorKind::BoxList: return "box list";
        default:                     return Utils::Format("%lu", cursor);
        }
    }

    // The Pokemon at `cursor` is the one carried from here on.
    static void HoldAt(u32 cursor)
    {
        s_view.held = LabelAt(cursor);
        s_view.heldBall = BallAt(cursor);
        s_view.heldIcon = IconAt(cursor);
        s_view.heldTray = (int)s_game.tray;
        s_view.heldIndex = (int)cursor;
        s_view.moving = s_view.at;
    }

    static void Run(BoxesCommand command, u32 sceneManager, std::vector<std::string> &log)
    {
        const u32 cursor = s_game.cursor;
        const ActionDef *def = nullptr;
        std::string busy;
        switch (command)
        {
        case BoxesCommand::Details:
            // An empty slot has no details: the game stays on its boxes, and the HD page would
            // have hidden the grid over nothing (a blank screen with no way back).
            // The same for an empty place in the party, the box's name and the Box List button.
            if (!s_details && LabelAt(cursor).empty())
            {
                log.push_back("boxes: details refused, no Pokemon there");
                return;
            }
            s_details = !s_details;
            s_detailsAt = s_frames;
            log.push_back(std::string("boxes: details ") + (s_details ? "on" : "off"));
            return;
        case BoxesCommand::Menu:
            def = &BoxesMenuAction(cursor, s_game.pickUp);    // the menu needs the red arrow
            busy = Lang::Fill(TR("pc.busy.menu", "Options for {mon}...", "PC, while the game's menu opens; {mon} a Pokémon. Max 36"), { { "mon", LabelAt(cursor) } });
            log.push_back("boxes: menu " + Where(cursor));
            break;
        case BoxesCommand::Pick:
            def = &BoxesPickAction(cursor, s_game.pickUp);    // blue: the slot's tap alone; green: made red first
            busy = Lang::Fill(TR("pc.busy.pick", "Picking up {mon}...", "PC, while the game does it; {mon} a Pokémon. Max 36"), { { "mon", LabelAt(cursor) } });
            log.push_back("boxes: pick " + Where(cursor));
            break;
        case BoxesCommand::Drop:
            def = &BoxesDropAction(cursor);
            busy = Lang::Fill(TR("pc.busy.drop", "Putting {mon} down...", "PC, while the game does it; {mon} a Pokémon. Max 36"), { { "mon", s_view.held.empty() ? std::string(TR("pc.a_mon", "a Pokémon", "PC, in the place of the held Pokémon's name, in “Moving ...” and “Putting ... down”. Max 14")) : s_view.held } });
            log.push_back("boxes: drop at " + Where(cursor));
            break;
        case BoxesCommand::PrevBox:
        case BoxesCommand::NextBox:
            def = &BoxesTurnAction(command == BoxesCommand::NextBox);
            busy = TR("pc.busy.turn", "Turning the box...", "PC footer while the next box comes. Max 36");
            log.push_back(std::string("boxes: ") + (command == BoxesCommand::NextBox ? "next" : "previous") + " box");
            break;
        default:
            log.push_back("boxes: nothing to do at " + Where(cursor) + " (" + BoxModeName(s_game.mode) + ")");
            return;
        }
        if (!ActionStart(*def, sceneManager, log))
            return;
        if (command == BoxesCommand::Pick)
        {
            HoldAt(cursor);
        }
        if (Styled(s_view))
        {
            const bool drop = command == BoxesCommand::Drop;
            s_view.turning = command == BoxesCommand::PrevBox ? -1 : command == BoxesCommand::NextBox ? 1 : 0;
            s_view.say = s_view.turning != 0 ? std::string()
                         : BoxBusySay(drop ? BoxBusy::Drop : command == BoxesCommand::Pick ? BoxBusy::Pick : BoxBusy::Menu,
                                      drop ? s_view.held : LabelAt(cursor));
        }
        s_ourAction = true;
        s_view.busy = busy;
        s_dirty = true;
    }

    static void ClosePicker(std::vector<std::string> &log, const char *why)
    {
        s_view.picker = false;
        s_pickerClosedAt = s_frames;
        s_dirty = true;
        InputCaptureEnd();
        InputCaptureBegin(CaptureKeys, false, false);
        s_navMask = 0;
        s_jumpKeys = false;
        log.push_back(std::string("boxes: picker closed (") + why + ")");
    }

    // The two looks' Box List: the row in view and what is in the box under the cursor.
    static void PickerLooks(void)
    {
        if (!Styled(s_view)) return;
        s_view.pickTop = BoxListTop(s_view.pickTop, s_view.pickCursor, (int)s_view.unlocked);
        const BoxStorage storage = ReadBoxStorage();
        for (u32 i = 0; i < BoxSlots; i++)
            s_view.pickIcons[i] = storage.valid ? IconFor(ReadBoxMon(storage, (u32)s_view.pickCursor, i)) : (u16)0;
        if (s_icons.Capacity() < BoxListIcons)
        {
            s_iconLock.Lock();
            s_icons.SetCapacity(BoxListIcons);
            s_iconLock.Unlock();
        }
    }

    static void OpenPicker(std::vector<std::string> &log)
    {
        const BoxStorage storage = ReadBoxStorage();
        if (!storage.valid)
            return;
        s_view.picker = true;
        s_view.pickCursor = (int)s_game.tray;
        for (u32 t = 0; t < 32; t++)
        {
            s_view.counts[t] = -1;
            s_view.walls[t] = BoxWallpaper(storage, t);
            s_view.boxNames[t] = t < storage.unlocked ? BoxName(storage, t) : std::string();
        }
        s_countNext = 0;
        s_listDrag = BoxListDrag();
        s_listDrag.wait = true;         // the tap that opened it isn't one on a tile, nor a drag
        PickerLooks();
        s_dirty = true;
        InputCaptureEnd();
        InputCaptureBegin(CaptureKeys | PickKeys, true, false);
        s_navMask = 0;
        s_navTarget = ~0u;
        log.push_back(Utils::Format("boxes: picker open (%lu boxes)", storage.unlocked));
    }

    // While the picker is open: count a couple of boxes per frame (960 decodes in all).
    static void CountBoxes(void)
    {
        if (!s_view.picker || s_countNext >= 32)
            return;
        const BoxStorage storage = ReadBoxStorage();
        for (int k = 0; k < 2 && s_countNext < 32; k++, s_countNext++)
        {
            if ((u32)s_countNext >= storage.unlocked)
                continue;
            int c = 0;
            for (u32 slot = 0; slot < BoxSlots; slot++)
                if (ReadBoxMon(storage, (u32)s_countNext, slot).species != 0)
                    c++;
            s_view.counts[s_countNext] = c;
            s_dirty = true;
        }
    }

    static void PickerInput(u32 held, u32 pressed, std::vector<std::string> &log)
    {
        // Commit or cancel the row that was already visible; never move and choose in the same sample.
        if (pressed & Key::B) { ClosePicker(log, "back"); return; }
        if (pressed & Key::A)
        {
            s_view.jumpTo = s_view.pickCursor;
            s_jumpFrom = -1;
            log.push_back(Utils::Format("boxes: go to box %d", s_view.jumpTo + 1));
            ClosePicker(log, "chosen");
            return;
        }
        const int n = (int)std::min<u32>(std::max<u32>(s_view.unlocked, 1), 32);
        static const u32 up = Key::DPadUp | Key::CPadUp, down = Key::DPadDown | Key::CPadDown,
                         left = Key::DPadLeft | Key::CPadLeft, right = Key::DPadRight | Key::CPadRight;
        u32 dir = 0;
        for (u32 d : { up, down, left, right })
            if (pressed & d) dir = d;
        if (dir) { s_pickRepeatKey = dir; s_pickRepeatAt = s_frames + 18; }
        else if (s_pickRepeatKey && (held & s_pickRepeatKey) && s_frames >= s_pickRepeatAt)
        { dir = s_pickRepeatKey; s_pickRepeatAt = s_frames + 5; }
        int c = s_view.pickCursor;
        if (dir == left) c = (c + n - 1) % n;
        else if (dir == right) c = (c + 1) % n;
        // Up and down stop at the list's ends.
        const int columns = Styled(s_view) ? BoxListColumns : 8;
        if (dir == up) c = c - columns >= 0 ? c - columns : c;
        else if (dir == down) c = c + columns < n ? c + columns : c;
        if (c != s_view.pickCursor) { s_view.pickCursor = c; PickerLooks(); s_dirty = true; }
    }

    static u32 NavKeys(u32 dirs)
    {
        u32 keys = 0;
        if (dirs & BoxNavUp)    keys |= Key::DPadUp | Key::CPadUp;
        if (dirs & BoxNavDown)  keys |= Key::DPadDown | Key::CPadDown;
        if (dirs & BoxNavLeft)  keys |= Key::DPadLeft | Key::CPadLeft;
        if (dirs & BoxNavRight) keys |= Key::DPadRight | Key::CPadRight;
        return keys;
    }

    static const char *NavName(u32 dir)
    {
        return dir == BoxNavUp ? "up" : dir == BoxNavDown ? "down" : dir == BoxNavLeft ? "left" : "right";
    }

    // The directions held now, D-pad and circle pad together (the pad as its stronger axis).
    static MenuStickGate s_boxStick;
    static u32 NavHeldDirs(u32 held, bool entering = false)
    {
        s32 x = 0, y = 0;
        CaptureRealStick(x, y);
        if (entering) s_boxStick.Begin(x, y);
        const u32 dpad = held & (Key::DPadUp | Key::DPadDown | Key::DPadLeft | Key::DPadRight);
        const int stick = s_boxStick.Step(x, y, dpad != 0);
        if (dpad)
        {
            // Opposing pairs cancel; use the same axis priority as BoxNavPick.
            if (bool(dpad & Key::DPadUp) != bool(dpad & Key::DPadDown))
                return dpad & Key::DPadUp ? BoxNavUp : BoxNavDown;
            if (bool(dpad & Key::DPadLeft) != bool(dpad & Key::DPadRight))
                return dpad & Key::DPadLeft ? BoxNavLeft : BoxNavRight;
            return 0;
        }
        return stick == 1 ? (u32)BoxNavUp : stick == 2 ? (u32)BoxNavDown
             : stick == 3 ? (u32)BoxNavLeft : stick == 4 ? (u32)BoxNavRight : 0u;
    }

    // A press the game didn't take: its cursor is still where it was put for it, beside the one shown. Back to the shown one, or
    // the two never meet again and every key waits for them (only B still did something, and left the PC).
    static u32 s_navPut = ~0u;          // where we put the game's cursor for the move under way
    static void NavPut(u32 now, u32 from)
    {
        if (from == now) return;
        Process::Write32(s_game.realCursor, from);
        s_navPut = from;
    }
    static void NavSettle(void)
    {
        u32 now = 0;
        if (s_navPut == ~0u || s_game.realCursor == 0 || !Process::Read32(s_game.realCursor, now)) return;
        if (now == s_navPut && now != s_game.cursor)
            Process::Write32(s_game.realCursor, s_game.cursor);
        s_navPut = ~0u;
    }

    // Every direction is ours while the box view waits on the player: the D-pad and the circle
    // pad both. Left to the game, the pad made the game's own moves (Box List up onto slot 29,
    // past the party) and a held key stopped where the HD layout's moves begin or end. Kept
    // while a move is under way so the key isn't handed back mid-move.
    // On the way to a box chosen in the picker B is ours too: it stops there, and reached the game
    // as well (which closes the PC or puts a held Pokémon back).
    static void NavCapture(void)
    {
        const bool jump = s_view.jumpTo >= 0;
        u32 want = 0;
        if (s_navTarget != ~0u)
            want = s_navMask;
        else if (!s_view.picker && s_view.jumpTo < 0 && s_view.busy.empty() && s_game.realCursor != 0)
            want = BoxNavUp | BoxNavDown | BoxNavLeft | BoxNavRight;
        if ((want == s_navMask && jump == s_jumpKeys) || s_view.picker)
            return;
        s_navMask = want;
        s_jumpKeys = jump;
        InputCaptureBegin(CaptureKeys | NavKeys(want) | (jump ? (u32)Key::B : 0u), want != 0, false);
    }

    // A direction: one D-pad press for the game's cursor. Where the HD layout moves differently
    // (BoxNavFor) the cursor is first put next to the target, so the press steps onto it (the
    // game's own move, sound and all). Held, it repeats (18 frames, then every 6), across the
    // box/party edge too. True while a move is under way (the other keys wait for it).
    static bool NavInput(u32 held, u32 sceneManager, std::vector<std::string> &log)
    {
        const u32 dirs = NavHeldDirs(held);
        const u32 fresh = dirs & ~s_navHeldPrev;
        s_navHeldPrev = dirs;
        if (s_navMask == 0)
            return false;
        if (fresh)
            s_navQueued = BoxNavPick(fresh);
        if (s_navTarget != ~0u || s_navPressFrames > 0)
        {
            const bool arrived = s_navNative ? s_game.cursor != s_navFrom : s_game.cursor == s_navTarget;
            if (s_navPressFrames > 0 || (!arrived && s_frames - s_navAt < 20))
                return true;
            s_navTarget = ~0u;
        }
        NavSettle();
        u32 dir = 0;
        if (s_navQueued)
        {
            dir = s_navQueued;
            s_navQueued = 0;
            s_navRepeatDir = dir;
            s_navRepeatAt = s_frames + 18;
        }
        else if (s_navRepeatDir & dirs)
        {
            if (s_frames >= s_navRepeatAt)
            {
                dir = s_navRepeatDir;
                s_navRepeatAt = s_frames + 6;
            }
        }
        else if (dirs)
        {
            s_navRepeatDir = BoxNavPick(dirs);  // the key held on after a diagonal's other let go
            s_navRepeatAt = s_frames + 18;
        }
        else
            s_navRepeatDir = 0;
        if (dir == 0)
            return false;
        u32 now = 0;
        if (s_game.realCursor == 0 || !Process::Read32(s_game.realCursor, now))
            return true;
        if (now != s_game.cursor)
        {
            s_navQueued = dir;      // the game's cursor is moving: try again next frame
            return true;
        }
        const BoxNavMove move = Styled(s_view) ? BoxNavForStyled(s_game.cursor, dir, s_navColumn, s_navBack) : BoxNavFor(s_game.cursor, dir);
        if (move.none)
            return false;
        if (move.turn != 0)
        {
            static u32 s_lastTurn = 0;      // a held key's turns follow each other without the slide
            s_slide = s_frames - s_lastTurn > 90 || (fresh & dir) != 0;
            s_lastTurn = s_frames;
            Run(BoxesCommandFor(move.turn > 0 ? BoxesKeyR : BoxesKeyL, s_game.mode, s_game.cursor, false), sceneManager, log);
            return true;
        }
        static const u32 DPad = Key::DPadUp | Key::DPadDown | Key::DPadLeft | Key::DPadRight;
        if (move.remap)
        {
            NavPut(now, move.from);
            ButtonsActionSet(NavKeys(move.dir) & DPad);
            s_navTarget = move.target;
            s_navNative = false;
            log.push_back(std::string("boxes: ") + NavName(dir) + " -> " + Where(move.target));
        }
        else
        {
            ButtonsActionSet(NavKeys(dir) & DPad);
            s_navTarget = s_game.cursor;
            s_navFrom = s_game.cursor;
            s_navNative = true;
        }
        s_navPressFrames = 2;
        s_navAt = s_frames;
        return true;
    }

    // Taps on the HD box (phones, Mac; host flag 8): a tap on a slot or party slot walks the
    // game's cursor there, a tap on the cursor's own slot is A; the arrows turn the box, the
    // name and the Box List open the picker, the footer's prompts press their keys. In the
    // picker a tile goes to its box, outside it is Back. Touch is hidden from the game meanwhile
    // (its own screen under ours lines up with nothing).
    static bool s_takesTaps = false;
    static bool s_tapped = false;       // a tap began this frame, wherever it is
    bool BoxesTakesTaps(void) { return s_takesTaps; }

    static BoxCard s_card;              // what the game has up over the boxes, in every look
    static bool s_cardHeld = false;     // its list is only kept in the picture: the game's own can't be read now, and may be gone
    static std::string s_listText;      // the line over the list when it was last read
    // The Current look: FieldChoice draws the list, PcMarking the marks.
    static BoxesHit CurrentCardHit(int x, int y)
    {
        BoxesHit h;
        int row = -1;
        if (s_card.kind == BoxCard::Marking) row = PcMarkingHitTest(x, y);
        else if (s_card.kind == BoxCard::Menu || s_card.kind == BoxCard::Ask)
        {
            const int part = FieldChoiceHitTest(x, y, row);
            if (part != 0) h.kind = part < 0 ? BoxesHit::Less : BoxesHit::More;
        }
        if (row >= 0) { h.kind = BoxesHit::Entry; h.index = row; }
        return h;
    }

    static BoxesHit TappedHit(void)
    {
        static bool s_was = false;
        u32 tx = 0, ty = 0;
        const bool touching = CaptureRealTouch(tx, ty);
        const bool began = touching && !s_was;
        s_was = touching;
        s_tapped = began;
        // The second tap of a double tap on the last answer of the game's menu, or on a tile of the Box List, lands on the boxes that
        // are back: it would walk the cursor off or pick up the Pokémon there.
        static TapGuard s_guard;
        if (s_card.kind != BoxCard::None || s_view.picker || !s_takesTaps) s_guard.Forget();
        const bool settled = s_card.kind != BoxCard::None || s_guard.Settled(0, (u32)osGetTime());
        // A link trade's box is drawn by OnlineTrade.cpp, which has its own taps. Ours aren't in the picture then: its Cancel lies
        // over our Box List, which opened unseen and took the buttons. (The touch stays hidden from the game all the same.)
        if (OnlineTradeBoxActive()) return BoxesHit();
        if (Styled(s_view) && s_view.picker && s_takesTaps)
        {
            // Its list follows the finger; a tap is one that didn't move, at its end.
            float px = 0.f, py = 0.f;
            if (touching)
                TouchToLayer(tx, ty, px, py);
            int rows = -1;
            const bool tapped = s_listDrag.Step(touching, (int)px, (int)py, s_view.pickTop, (int)s_view.unlocked, rows);
            if (rows >= 0)
            {
                s_view.pickTop = rows;
                s_dirty = true;
            }
            return tapped ? BoxesStyledHitTest(s_view, s_listDrag.x, s_listDrag.y) : BoxesHit();
        }
        if (!began || !settled || !s_takesTaps)
            return BoxesHit();
        float fx, fy;
        TouchToLayer(tx, ty, fx, fy);
        if (!Styled(s_view) && s_card.kind != BoxCard::None) return CurrentCardHit((int)fx, (int)fy);
        return Styled(s_view) ? BoxesStyledHitTest(s_view, (int)fx, (int)fy) : BoxesHitTest(s_view, (int)fx, (int)fy);
    }

    // The keys a tap stands for (A, X, Y); the rest it does itself. True if it did something.
    static bool TapInput(const BoxesHit &hit, u32 &pressed, u32 sceneManager, std::vector<std::string> &log)
    {
        if (hit.kind == BoxesHit::None)
            return false;
        log.push_back(Utils::Format("boxes: tap kind %d index %d", (int)hit.kind, hit.index));
        const bool free = s_view.busy.empty() && s_navTarget == ~0u && s_navPressFrames == 0 && !ActionRunning();
        if (!free)
            return true;
        const u32 cursor = s_game.cursor;
        switch (hit.kind)
        {
        case BoxesHit::Cell:
        {
            const u32 target = (u32)hit.index;
            if (target == cursor)
            {
                pressed |= Key::A;
                return false;
            }
            const BoxNavMove move = BoxNavTo(target);
            u32 now = 0;
            if (s_game.realCursor == 0 || !Process::Read32(s_game.realCursor, now) || now != cursor)
                return true;
            NavPut(now, move.from);
            ButtonsActionSet(NavKeys(move.dir) & (Key::DPadUp | Key::DPadDown | Key::DPadLeft | Key::DPadRight));
            s_navPressFrames = 2;
            s_navTarget = move.target;
            s_navNative = false;
            s_navAt = s_frames;
            log.push_back("boxes: tap -> " + Where(target));
            return true;
        }
        case BoxesHit::Name:
        case BoxesHit::BoxList:
            if (!s_details) OpenPicker(log);
            return true;
        case BoxesHit::PrevBox:
        case BoxesHit::NextBox:
            s_slide = true;
            Run(BoxesCommandFor(hit.kind == BoxesHit::NextBox ? BoxesKeyR : BoxesKeyL, s_game.mode, cursor, false),
                sceneManager, log);
            return true;
        case BoxesHit::Key:
            if (hit.index == (int)BoxesKeyL || hit.index == (int)BoxesKeyR)
            {
                Run(BoxesCommandFor((u32)hit.index, s_game.mode, cursor, false), sceneManager, log);
                return true;
            }
            if (hit.index == (int)BoxesKeyB)
            {
                ButtonsActionSet(Key::B);       // the game's own B: exit, or put the Pokemon back
                s_navPressFrames = 2;
                return true;
            }
            pressed |= (u32)hit.index;
            return false;
        default:
            return false;
        }
    }

    // The game's list, question, message and Marking over the boxes. Alola Edge and Honeycomb draw them with the box.
    static BoxCard CardNow(void)
    {
        BoxCard c;
        s_cardHeld = false;
        if (!BoxesMenuUp()) return c;
        if (PcMarkingNow(c.marks, c.cursor))
        {
            c.kind = BoxCard::Marking;
            return c;
        }
        std::string line2;
        DialogueNow(c.text, line2);
        if (!line2.empty())
            c.text += (c.text.empty() ? "" : " ") + line2;
        bool held = false;
        const bool list = FieldChoiceNow(c.entries, c.cursor, c.above, c.below, held);
        // A message the game waits on keeps no list: the last one read is an old one then.
        if (list && !(held && s_game.listenerVt == BoxCroMessage))
        {
            c.kind = c.entries.size() <= 2 ? BoxCard::Ask : BoxCard::Menu;
            s_cardHeld = held;
            if (!held) s_listText = c.text;
        }
        else
        {
            c.entries.clear();
            c.cursor = -1;
            c.above = c.below = false;
            c.kind = c.text.empty() ? BoxCard::None : BoxCard::Message;
        }
        return c;
    }

    // What the card asks, for the guards below.
    static u32 CardAsks(const BoxCard &c)
    {
        u32 asked = TapGuard::Of(c.text, (u32)c.kind);
        if (c.entries.size() <= 3) for (const std::string &e : c.entries) asked = TapGuard::Of(e, asked);     // a long list scrolls
        return asked;
    }
    static const u32 CardAnsweredFrames = 60, CardStaleFrames = 90;
    static bool s_cardOwn = false;      // CardInput sent an A this frame
    static bool s_cardSeen = false;     // a list was up since the boxes had the buttons
    static bool s_cardRelease = false;  // "Release" was picked and its question can't be read yet: no A before that, a finger's or the button's

    // Taps on such a card: the game has the buttons, so a tap becomes its keys. An entry is reached
    // a press at a time, looking where the game's cursor is after each.
    // A tap is for the question the finger landed on, never for the next one. The game doesn't lay its list out every frame, so the
    // last one read stays in the picture, also for a moment after it was answered ("Release", before "Release Pikachu?" is there):
    // after an A or B, a finger's or the button's, and under another line of text, that list takes no taps.
    static void CardInput(const BoxesHit &hit, bool tapped, std::vector<std::string> &log)
    {
        static int s_goal = -1, s_steps = 0;
        static bool s_confirm = false;
        static u32 s_goalFor = 0;           // the question that tap was on, and its entry
        static std::string s_goalEntry;
        static u32 s_wait = 0, s_stale = 0;
        static u32 s_answered = 0, s_answeredFor = 0;       // counts down from the last A or B; the question it went to
        static TapGuard s_guard;
        static const u32 DPad = Key::DPadUp | Key::DPadDown | Key::DPadLeft | Key::DPadRight;
        static const u32 AnsweredFrames = CardAnsweredFrames, SameListFrames = 30, StaleFrames = CardStaleFrames;
        const BoxCard &c = s_card;
        if (c.kind == BoxCard::None || !s_takesTaps) { s_goal = -1; s_wait = s_answered = s_stale = 0; s_guard.Forget(); return; }
        // The second half of a double tap answers nothing that has just come up.
        const u32 asked = CardAsks(c);
        const bool settled = s_guard.Settled(asked, (u32)osGetTime());
        const bool marking = c.kind == BoxCard::Marking, stale = s_cardHeld && c.text != s_listText;
        s_stale = stale ? s_stale + 1 : 0;
        if (CaptureRealPressed() & (KeysOfA(GameLIsA()) | (u32)Key::B)) { s_goal = -1; s_answered = AnsweredFrames; s_answeredFor = asked; }
        else if (s_answered > 0) s_answered--;
        if (asked != s_answeredFor && !s_cardHeld) s_answered = 0;      // the next question is there
        if (s_wait > 0) { s_wait--; return; }
        // The A goes in behind our capture, as B in the boxes: the player's own stays out of the game all the while.
        const auto press = [](u32 keys)
        {
            if (keys == (u32)Key::A) { ButtonsActionSet(Key::A); s_navPressFrames = 3; s_cardOwn = true; }
            else ButtonsPress(keys, 3);
            s_wait = 8;
        };
        // One mark after the other may be quick; the same list read again half a second later didn't take the A.
        const auto answer = [&](u32 key) { press(key); if (!marking) { s_answered = AnsweredFrames; s_answeredFor = asked; } };
        const auto entryAt = [&](int i) { return i >= 0 && i < (int)c.entries.size() ? c.entries[(size_t)i] : std::string(); };
        if (s_goal >= 0)
        {
            if (asked != s_goalFor || stale)
                s_goal = -1;
            else if (c.cursor == s_goal)
            {
                if (s_confirm && entryAt(s_goal) == s_goalEntry) answer(Key::A);
                s_goal = -1;
            }
            else if (c.cursor < 0 || (!marking && s_goal >= (int)c.entries.size()) || ++s_steps > 10)
                s_goal = -1;        // not known where the game's cursor is: nothing is confirmed blindly
            else
                press(NavKeys(marking ? BoxMarkStep(c.cursor, s_goal) : s_goal > c.cursor ? BoxNavDown : BoxNavUp) & DPad);
            return;
        }
        if (!tapped || !settled || s_answered > (s_cardHeld ? 0u : AnsweredFrames - SameListFrames)) return;
        log.push_back(Utils::Format("boxes: card tap kind %d index %d", (int)hit.kind, hit.index));
        const bool hintA = hit.kind == BoxesHit::Key && hit.index == (int)BoxesKeyA;
        if (s_cardRelease && (s_cardHeld || c.entries.empty()) && s_game.listenerVt != BoxCroMessage
            && !(hit.kind == BoxesHit::Key && hit.index == (int)BoxesKeyB)) return;
        if (stale)
        {
            // A line with no list of its own for this long only waits to be read.
            if (s_stale > StaleFrames) answer(Key::A);
        }
        else if (c.kind == BoxCard::Message) answer(Key::A);
        else if (hit.kind == BoxesHit::Entry || hintA)
        {
            // As the field's list: a short question picks at once, a longer list moves there first
            // and picks on a second tap.
            s_goal = hintA ? c.cursor : hit.index;
            s_goalFor = asked;
            s_goalEntry = entryAt(s_goal);
            s_steps = 0;
            s_confirm = marking || c.entries.size() <= 3 || s_goal == c.cursor;
        }
        else if (hit.kind == BoxesHit::Key) answer((u32)hit.index);
        else if (hit.kind == BoxesHit::Less) press(Key::DPadUp);
        else if (hit.kind == BoxesHit::More) press(Key::DPadDown);
    }

    // The player's own A on such a card goes straight to the game, and the second of two quick ones on "Release" was the "Yes" of a
    // question not in the picture yet. So the game gets no A in the first 0.4 s of a question, nor while the picture still has the list
    // that was just answered (as for the taps above). A message is only read on and a longer list is a menu: their A counts at once.
    // B counts at once everywhere.
    // From the A on a list to whatever it brings up nothing can be read for a while: no A then either. After "Release" that lasts until
    // its question is read, or the menu again; B and the D-pad are the game's all the time, so nobody is stuck.
    static u32 CardKeeps(void)
    {
        static const u32 SameListFrames = 30, DropFrames = 20;
        static KeyHold s_hold;
        static u32 s_answered = 0, s_stale = 0;
        static u32 s_sentFor = 0, s_same = 0, s_drop = 0;   // the list an A went to, and how long it has been read again since
        static bool s_sent = false;
        static bool s_let = false;      // the A down now counted: it goes on to its end, the game may read it a frame late
        const bool own = s_cardOwn;
        s_cardOwn = false;
        const BoxCard &c = s_card;
        const bool list = c.kind == BoxCard::Menu || c.kind == BoxCard::Ask, live = list && !s_cardHeld;
        if (list) s_cardSeen = true;
        if (!s_shown || c.kind == BoxCard::Marking || (!list && s_game.listenerVt == BoxCroMessage)) s_cardSeen = false;
        if (!s_cardSeen) { s_answered = s_stale = s_drop = 0; s_let = s_sent = s_cardRelease = false; return 0; }
        const u32 asked = CardAsks(c);
        s_same = live && asked == s_sentFor ? s_same + 1 : 0;
        if (live && (asked != s_sentFor || s_same >= SameListFrames)) s_sent = s_cardRelease = false;
        s_drop = list ? 0 : s_drop + 1;
        const u32 aKeys = KeysOfA(GameLIsA()), pressed = CaptureRealPressed();
        const bool a = ((pressed | CaptureRealHeld()) & aKeys) != 0, keep = list && s_hold.Keep(asked, a, (u32)osGetTime()) && c.kind == BoxCard::Ask;
        s_stale = s_cardHeld && c.text != s_listText ? s_stale + 1 : 0;
        const bool old = s_cardHeld && ((s_stale > 0 && s_stale <= CardStaleFrames) || s_answered > 0);
        if (!s_cardHeld) s_answered = 0;
        else if (s_answered > 0) s_answered--;
        const bool hold = keep || old || s_cardRelease || (live && s_sent) || (!list && s_drop <= DropFrames);
        if (!a || ((pressed & aKeys) != 0 && hold)) s_let = false;
        else if (pressed & aKeys) s_let = true;
        const bool sent = own || ((pressed & aKeys) && !hold);
        if ((pressed & (u32)Key::B) || sent) s_answered = CardAnsweredFrames;
        if (sent && list)
        {
            s_sent = true;
            s_sentFor = asked;
            s_same = 0;
            // The slot menu's last but one, before "Cancel", in every language.
            s_cardRelease = c.entries.size() >= 5 && !c.below && c.cursor == (int)c.entries.size() - 2;
        }
        return (hold || (sent && list)) && !s_let ? aKeys : 0;
    }
    static u32 s_cardKeys = 0;          // the capture they make
    static void CardCapture(u32 keys)
    {
        if (keys == s_cardKeys) return;
        s_cardKeys = keys;
        if (keys != 0) InputCaptureBegin(keys, false, false);
        else InputCaptureEnd();
    }

    static void HandleInput(u32 sceneManager, std::vector<std::string> &log)
    {
        const u32 held = CaptureRealHeld();
        u32 pressed = CaptureRealPressed();
        const u32 cursor = s_game.cursor;
        const bool occupied = !LabelAt(cursor).empty();
        const BoxesHit hit = TappedHit();
        if (s_view.picker || s_view.jumpTo >= 0 || !s_view.busy.empty())
            s_navHeldPrev = NavHeldDirs(held);  // a key held from here on isn't a new press later
        if (s_view.picker)
        {
            if (pressed == 0 && hit.kind == BoxesHit::PickTile)
            {
                s_view.pickCursor = hit.index;
                pressed |= Key::A;
                PickerLooks();
            }
            else if (pressed == 0 && hit.kind == BoxesHit::Key)
                pressed |= (u32)hit.index;
            PickerInput(held, pressed, log);
            return;
        }
        // Turning towards the box chosen in the picker, one box at a time, the short way round.
        if (s_view.jumpTo >= 0)
        {
            const int n = (int)std::max<u32>(s_view.unlocked, 1);
            if ((int)s_game.tray == s_view.jumpTo || s_view.jumpTo >= n)
            {
                s_view.jumpTo = -1;
                s_dirty = true;
            }
            else if (s_view.busy.empty())
            {
                const int fwd = (s_view.jumpTo - (int)s_game.tray + n) % n;
                const bool next = fwd <= n - fwd;
                // Only once the last flip has shown (the tray moved): a tap during the page turn
                // would be lost.
                if (s_jumpFrom != (int)s_game.tray || s_frames - s_jumpAt > 60)
                {
                    s_jumpFrom = (int)s_game.tray;
                    s_jumpAt = s_frames;
                    ActionStart(BoxesJumpAction(next), sceneManager, log);
                }
            }
            if (Styled(s_view) && hit.kind == BoxesHit::Key && hit.index == (int)BoxesKeyB)
                pressed |= Key::B;
            if ((pressed & Key::B) && s_view.jumpTo >= 0) { s_view.jumpTo = -1; s_dirty = true; }
            return;
        }
        if (TapInput(hit, pressed, sceneManager, log))
            return;
        if (s_view.busy.empty() && NavInput(held, sceneManager, log))
            return;
        // On the Details page the boxes and their menus aren't drawn: the game's menu with "Release" opened there unseen. Y goes
        // back first; the cursor and the boxes still turn (the page follows them).
        if (s_details) pressed &= ~(u32)(Key::A | Key::X);
        // A on the box name: the game's own box menu (jump, wallpaper, name). A is ours here, so
        // it is handed to the game as one press.
        if ((pressed & Key::A) && cursor == BoxCursorName && s_game.mode == BoxMode::Idle && s_view.busy.empty()
            && s_navPressFrames == 0)
        {
            ButtonsActionSet(Key::A);
            s_navPressFrames = 2;
            log.push_back("boxes: box name -> the game's box menu");
            return;
        }
        if ((pressed & Key::A) && cursor == BoxCursorBoxList
            && (s_game.mode == BoxMode::Idle || s_game.mode == BoxMode::Carrying))
        {
            OpenPicker(log);
            return;
        }

        // L / R act when released, so L+R (the panel key) doesn't turn the box. Held alone,
        // they keep turning boxes (after ~0.4 s, each turn once the last one is done), so a box
        // far away is a short hold instead of a press per box (32 boxes).
        const u32 lr = Key::L | Key::R;
        static u32 s_lrFrames = 0;
        static bool s_lrRepeated = false;
        if (s_lrKey == 0 && (pressed & lr) != 0)
        {
            s_lrKey = (pressed & Key::L) ? (u32)Key::L : (u32)Key::R;
            s_lrSpoiled = (held & lr) == lr;
            s_lrFrames = 0;
            s_lrRepeated = false;
        }
        else if (s_lrKey != 0)
        {
            if ((held & lr) == lr)
                s_lrSpoiled = true;
            if (!(held & s_lrKey))
            {
                s_slide = true;
                if (!s_lrSpoiled && !s_lrRepeated)
                    Run(BoxesCommandFor(s_lrKey, s_game.mode, cursor, occupied), sceneManager, log);
                s_lrKey = 0;
                return;
            }
            if (!s_lrSpoiled && ++s_lrFrames >= 12 && !ActionRunning() && s_view.busy.empty())
            {
                s_slide = false;
                Run(BoxesCommandFor(s_lrKey, s_game.mode, cursor, occupied), sceneManager, log);
                s_lrRepeated = true;
            }
            return;
        }

        if (pressed & Key::Y)
            Run(BoxesCommand::Details, sceneManager, log);
        else if (pressed & Key::X)
            Run(BoxesCommandFor(BoxesKeyX, s_game.mode, cursor, occupied), sceneManager, log);
        else if (pressed & Key::A)
            Run(BoxesCommandFor(BoxesKeyA, s_game.mode, cursor, occupied), sceneManager, log);
    }

    void BoxesUpdate(u32 sceneManager, const std::string &scene, std::vector<std::string> &log)
    {
        s_frames++;
        // A nav move's key: held two frames, then let go (only ours: no action runs meanwhile).
        if (s_navPressFrames > 0 && --s_navPressFrames == 0 && !ActionRunning())
            ButtonsActionSet(0);
        const bool inBox = scene == SceneBox;
        if (inBox && s_prevScene != SceneBox)
            s_enteredAt = s_frames;
        s_prevScene = scene;
        if (!inBox)
        {
            s_yield = false;
            s_details = false;
            s_teamSeen = 0;
            s_view.jumpTo = -1;     // left on the way to a box: it went on at the next opening
        }
        s_sampleBottom = inBox;
        const bool team = inBox && s_teamSeen >= TeamFrames;
        if (team != s_team)
        {
            s_team = team;
            AutoPanelSetSmallPage(team);
            log.push_back(team ? "boxes: Battle Team tab, the game's screen goes in the corner panel"
                               : "boxes: Battle Team tab left");
        }

        // The details page is the game's: if it never shows (or has closed), drop the HD flag
        // rather than keep the grid hidden over nothing.
        if (s_details && s_frames - s_detailsAt > 90)
        {
            BoxDetails probe;
            if (!BoxDetailsText(probe))
            {
                s_details = false;
                log.push_back("boxes: details page not up, back to the boxes");
            }
        }

        const BoxView before = s_game;
        s_game = inBox ? ReadBoxView(sceneManager) : BoxView();
        s_unknown = s_game.valid && s_game.mode == BoxMode::Unknown ? s_unknown + 1 : 0;
        // Stars Deluxe: the Marking window (slot menu > Marking) is drawn as an HD card over the
        // boxes (PcMarking.cpp): the boxes stay, as for the game's other questions.
        u8 marks[6];
        int markCursor = -1;
        if (inBox && UI::Record::HostActive() && s_game.valid && BoxMarking(marks, markCursor))
        {
            s_game.mode = BoxMode::Modal;
            s_unknown = 0;
        }
        // The box menu (A on the box name: Switch Box / Wallpaper / Name) and its theme list run
        // with no listener; while the game's list is up they are drawn in HD over the boxes like
        // the slot menu. The wallpaper picker itself (no list) stays the game's, in the window.
        std::vector<std::string> boxMenu;
        int boxMenuCursor = -1;
        if (inBox && UI::Record::HostActive() && s_game.valid && s_game.mode == BoxMode::Unknown
            && s_game.cursor == BoxCursorName && FieldChoices(boxMenu, boxMenuCursor) && !boxMenu.empty())
        {
            s_game.mode = BoxMode::Modal;
            s_unknown = 0;
        }
        const bool known = !s_team && s_game.valid && (s_game.mode != BoxMode::Unknown || (s_shown && s_unknown < UnknownFrames));

        // The panel: off while the native screen is (about to be) up. A panel
        // turned on while we hold it off is the player's doing: step aside.
        bool holdOff = s_enabled && !s_yield && inBox && (known || s_frames - s_enteredAt < EnterFrames);
        if (holdOff && s_forcedOff && GetPanelMode() != PanelMode::Off)
        {
            s_yield = true;
            holdOff = false;
            log.push_back("boxes: panel turned on by hand, native boxes hidden until the PC closes");
        }
        if (holdOff)
        {
            if (GetPanelMode() != PanelMode::Off)
            {
                SetPanelMode(PanelMode::Off);
                log.push_back("boxes: native boxes up -> " + PanelStatus());
            }
            AutoPanelManualOverride();
            s_forcedOff = true;
        }
        else if (s_forcedOff)
        {
            s_forcedOff = false;
            if (inBox && !s_game.valid)
                AutoPanelScreenClosed();
            else
                AutoPanelSetEnabled(AutoPanelEnabled());
        }

        if (s_ourAction && !ActionRunning())
        {
            s_ourAction = false;
            s_view.busy.clear();
            s_view.say.clear();
            s_dirty = true;
        }

        // The look, and what else a change of draws again (the font, the game's pictures, Menu Motion).
        const PartyLook look = BoxesLookFor(GetSettings().uiStyle, UI::Record::HostActive() && UI::Record::HostDrawsSlices());
        const u32 drawn = look == PartyLook::Current ? 0u
                          : UI::Design::FontEpoch() * 31u + (UI::GetGameAssets() != nullptr ? 7u : 0u) + (u32)UI::StyleD::CurrentMotion();
        if (look != s_view.look || drawn != s_view.drawn)
        {
            s_view.look = look;
            s_view.drawn = drawn;
            s_haveView = false;         // read again, with what this look shows
            s_view.card = BoxCard();
            s_view.turning = 0;
            s_dirty = true;
        }

        const bool shown = s_enabled && !s_yield && known;
        if (shown && !s_shown)
        {
            s_lrKey = 0;
            s_haveView = false;
            s_entered = true;
            s_dirty = true;
            // The game's font and icons (normally loaded at the first field
            // already); the screen redraws with them once they are in.
            UI::RequestAssets();
            OpenIcons(log);
        }
        if (shown)
        {
            if (!s_haveView || s_game.tray != s_view.tray || s_game.mode != before.mode
                || s_frames - s_refreshedAt >= RefreshFrames)
            {
                if (s_haveView && s_game.tray != s_view.tray)
                    log.push_back(Utils::Format("boxes: box %lu", s_game.tray + 1));
                Refresh();
            }
            if (!s_shown)
            {
                log.push_back(Utils::Format("boxes: shown (box %lu \"%s\", %s, cursor %s)", s_game.tray + 1,
                                            s_view.boxName.c_str(), BoxModeName(s_game.mode),
                                            Where(s_game.cursor).c_str()));
                log.push_back(UI::ScreenBuffer::HeapLog("boxes shown"));
            }
            else
            {
                if (s_game.mode != before.mode)
                    log.push_back(std::string("boxes: mode ") + BoxModeName(s_game.mode));
                if (s_game.cursor != before.cursor)
                    log.push_back("boxes: cursor " + Where(s_game.cursor));
            }
            if (Styled(s_view) && s_haveView && s_game.cursor != before.cursor)
                ReadCursorMon();
            s_haveView = true;
            LoadIcons(log);
            // The Box List's extra icons go once no picture on the way still shows them.
            if (!s_view.picker && s_icons.Capacity() > UI::PokeIconCache::DefaultCapacity && s_frames - s_pickerClosedAt > 30)
            {
                s_iconLock.Lock();
                s_icons.SetCapacity(UI::PokeIconCache::DefaultCapacity);
                s_iconLock.Unlock();
            }
        }
        else if (s_shown)
        {
            CloseIcons();
            log.push_back(std::string("boxes: hidden") + (s_yield ? " (panel on by hand)" : ""));
            log.push_back(UI::ScreenBuffer::HeapLog("boxes hidden"));
        }

        s_shown = shown;

        // Held: set when our pick starts; gone once nothing is held (dropped,
        // put back with B, or the pick didn't take). Not while the game turns the box: it answers
        // nothing we know for some frames then, and still holds the Pokémon.
        if ((s_game.mode == BoxMode::Idle || !shown) && !s_ourAction && s_view.heldIndex >= 0)
        {
            s_view.held.clear();
            s_view.heldBall = 0;
            s_view.heldIcon = 0;
            s_view.heldTray = s_view.heldIndex = -1;
            s_view.moving = BoxMon();
        }
        // Picked up with the game's own menu ("Move"): the one the cursor is on.
        if (Styled(s_view) && shown && s_game.mode == BoxMode::Carrying && before.mode != BoxMode::Carrying && !s_ourAction
            && s_view.heldIndex < 0 && !LabelAt(s_game.cursor).empty())
        {
            HoldAt(s_game.cursor);
            s_dirty = true;
        }
        if (s_view.details != (bool)s_details)
        {
            s_view.details = s_details;
            s_dirty = true;
        }
        s_card = CardNow();
        // The rest of what the two looks show.
        if (Styled(s_view))
        {
            if (s_game.cursor < BoxSlots) s_navColumn = s_game.cursor % BoxColumns;
            if (s_game.cursor < BoxSlots + BoxPartySlots) s_navBack = s_game.cursor;
            const auto update = [](auto &old, const auto &value) { if (old != value) { old = value; s_dirty = true; } };
            update(s_view.waiting, s_game.mode == BoxMode::Unknown && s_unknown > 10);
            update(s_view.card, s_card);
            if (s_view.turning != 0 && !s_ourAction) { s_view.turning = 0; s_dirty = true; }
        }
        if (s_view.cursor != s_game.cursor || s_view.mode != s_game.mode)
        {
            // For the box tests (boxes trace): each move with its frame and the game's mode.
            if (s_traceCount < TraceSize)
                s_trace[s_traceCount++] = Utils::Format("%lu:%lu%c", s_frames, s_game.cursor,
                    s_game.mode == BoxMode::Carrying ? 'c' : s_game.mode == BoxMode::Idle ? 'i' : 'm');
            s_view.cursor = s_game.cursor;
            s_view.mode = s_game.mode;
            s_dirty = true;
        }

        // Input: ours while the game waits on its box view (not while its
        // slot menu or a message is up: those take A and B). The action
        // layer captures everything while it runs and gives our capture back
        // afterwards, so ours only ends once it is done.
        const bool owning = shown && (s_game.mode == BoxMode::Idle || s_game.mode == BoxMode::Carrying);
        s_takesTaps = (owning || s_card.kind != BoxCard::None) && UI::Record::HostTapsOnPicture() && GetPanelMode() == PanelMode::Off;
        CursorHideTouch(1024, s_takesTaps);
        if (owning && !ActionRunning())
        {
            s_cardKeys = 0;             // ours takes its place
            s_cardSeen = s_cardRelease = false;
            if (!s_capturing)
            {
                InputCaptureBegin(CaptureKeys, false, false);
                s_capturing = true;
                s_navMask = 0;
                s_jumpKeys = false;
                s_navTarget = ~0u;
                s_navQueued = 0;
                s_navHeldPrev = NavHeldDirs(CaptureRealHeld(), true);
            }
            HandleInput(sceneManager, log);
            NavCapture();
        }
        else if (!owning)
        {
            const BoxesHit hit = TappedHit();
            CardInput(hit, s_tapped, log);
        }
        if (s_capturing && !owning && !ActionRunning())
        {
            InputCaptureEnd();
            s_capturing = false;
            s_lrKey = 0;
            s_navMask = 0;
            s_navTarget = ~0u;
        }
        if (!owning && !ActionRunning()) CardCapture(CardKeeps());

        CountBoxes();
        if (s_view.picker && (!owning || !inBox))
        {
            s_view.picker = false;
            s_pickerClosedAt = s_frames;
            s_dirty = true;
        }

        // Redraw once the game's font and icons have loaded (UI::Theme draws
        // with them from then on).
        if (UI::Theme::UsingGameFont() != s_gameFont)
        {
            s_gameFont = !s_gameFont;
            s_dirty = true;
        }
        Publish();
        void BoxesDebugTick(void);
        BoxesDebugTick();
    }

    bool BoxesDetailsShown(void) { return s_details; }
    bool BoxesStyledShown(void) { return s_shown && Styled(s_view) && !OnlineTradeBoxActive(); }
    // Not in a link trade's box: the online trade box draws the game's question itself, and the
    // HD talk window and choice box doubled it (gate 18 Dec).
    bool BoxesMenuUp(void) { return s_shown && s_game.valid && s_game.mode == BoxMode::Modal && !ActionRunning() && !OnlineTradeBoxActive(); }

    bool BoxesRunCommand(const std::string &args, u32 sceneManager, std::vector<std::string> &log)
    {
        BoxesCommand command = BoxesCommand::None;
        if (args == "on" || args == "off")
        {
            s_enabled = args == "on";
            log.push_back(BoxesStatus());
            return true;
        }
        if (args == "icons on" || args == "icons off")
        {
            s_iconsEnabled = args == "icons on";
            if (!s_iconsEnabled)
                CloseIcons();
            else if (s_shown)
                OpenIcons(log);
            if (s_shown)
                Refresh();
            Publish();
            log.push_back(BoxesStatus());
            return true;
        }
        if (args == "status")
        {
            log.push_back(BoxesStatus());
            return true;
        }
        if (args == "trace")
        {
            std::string out = Utils::Format("boxes trace (frame %lu):", s_frames);
            for (u32 i = 0; i < s_traceCount; i++)
                out += " " + s_trace[i];
            s_traceCount = 0;
            log.push_back(out);
            return true;
        }
        if (args == "details")
            command = BoxesCommand::Details;
        else if (args == "pick" || args == "drop")
        {
            const u32 cursor = s_game.cursor;
            command = BoxesCommandFor(BoxesKeyA, s_game.mode, cursor, !LabelAt(cursor).empty());
            if (command != (args == "pick" ? BoxesCommand::Pick : BoxesCommand::Drop))
                command = BoxesCommand::None;
        }
        else if (args == "prev")
            command = BoxesCommandFor(BoxesKeyL, s_game.mode, s_game.cursor, false);
        else if (args == "next")
            command = BoxesCommandFor(BoxesKeyR, s_game.mode, s_game.cursor, false);
        else
            return false;

        if (!s_shown || ActionRunning())
            log.push_back("boxes: " + args + " refused: the native boxes aren't waiting for input");
        else
        {
            Run(command, sceneManager, log);
            Publish();
        }
        return true;
    }

    bool BoxesMenuUp(void);
    static u32 s_menuFlips = 0, s_menuDownFrames = 0, s_modeFlips = 0;
    static bool s_menuWas = false;
    static BoxMode s_modeWas = BoxMode::Unknown;
    void BoxesDebugTick(void)
    {
        const bool up = BoxesMenuUp();
        if (up != s_menuWas) { s_menuFlips++; s_menuWas = up; }
        if (!up) s_menuDownFrames++;
        if (s_game.mode != s_modeWas) { s_modeFlips++; s_modeWas = s_game.mode; }
    }

    // The game's own cursor (the frame's) beside the draw side's copy, for the box tests.
    static std::string RealCursorText(void)
    {
        u32 real = 0;
        if (s_game.realCursor == 0 || !Process::Read32(s_game.realCursor, real))
            return ", real cursor unknown";
        return Utils::Format(", real cursor %lu at %08lX, nav %s, listener %lX", real, s_game.realCursor,
                             s_navTarget != ~0u ? Where(s_navTarget).c_str() : "-", s_game.listenerVt);
    }

    std::string BoxesStatus(void)
    {
        std::string FieldChoiceDebug(void);
        return Utils::Format("boxes: menu flips %lu, down frames %lu, mode flips %lu, shown %d valid %d running %d | ",
                             s_menuFlips, s_menuDownFrames, s_modeFlips, (int)s_shown, (int)s_game.valid, (int)ActionRunning())
            + FieldChoiceDebug() + " | "
            + Utils::Format("%s, %s%s, box %lu, mode %s, cursor %s%s%s%s%s, icons %s (%lu cached, %u KB), "
                             "last redraw %.1f ms", s_enabled ? "on" : "off",
                             s_shown ? "shown" : "hidden", s_details ? " (details)" : "", s_game.tray + 1,
                             BoxModeName(s_game.mode), Where(s_game.cursor).c_str(),
                             s_view.held.empty() ? "" : (", holding " + s_view.held).c_str(),
                             s_yield ? ", panel on by hand" : "", s_forcedOff ? ", holding panel off" : "",
                             s_capturing ? ", input captured" : "", !s_iconsEnabled ? "off" : s_iconsOpen ? "on" : "not loaded",
                             s_icons.Size(), (unsigned)(s_icons.Bytes() / 1024), Ms(s_drawTicksLast))
            + Utils::Format(", team bar %lu%s", (unsigned long)s_teamSeen, s_team ? " (battle team, corner panel)" : "")
            + RealCursorText() + (s_view.picker ? Utils::Format(", picker on box %d", s_view.pickCursor + 1) : "");
    }
}
