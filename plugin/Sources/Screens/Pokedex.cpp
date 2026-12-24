#include "Screens/BattleScreen.hpp"
#include "Widescreen.hpp"
#include "Screens/Dialogue.hpp"
#include "UI/Record.hpp"
#include "Screens/Pokedex.hpp"

#include <cstring>
#include <new>

#include <CTRPluginFramework.hpp>

#include "AutoPanel.hpp"
#include "Buttons.hpp"
#include "Cursor.hpp"
#include "Panel.hpp"
#include "Party.hpp"
#include "Scene.hpp"
#include "Screens/DexStyled.hpp"
#include "Screens/DrawnTaps.hpp"
#include "SpeciesData.hpp"
#include "Screens/PokedexList.hpp"
#include "Screens/ListDrag.hpp"
#include "Screens/PressLead.hpp"
#include "UI/Assets.hpp"
#include "UI/Design.hpp"
#include "UI/Device.hpp"
#include "UI/Layer.hpp"
#include "UI/ScreenBuffer.hpp"
#include "UI/StyleD.hpp"
#include "UI/Theme.hpp"

namespace OneScreen
{
    using namespace CTRPluginFramework;

    // USUM v1.2. Found and checked as described in docs/RE7-pokedex.md.
    static const char *ZukanModule = "Zukan";
    static const u32 ManagerFrame     = 0x08;       // scene manager +8: the Zukan app's current frame
    static const u32 FrameContents    = 0xA4;       // frame -> the app's shared data
    static const u32 FrameTopCursor   = 0x134;      // top level: u32 row (0-4 dexes, 5 Evaluation)
    static const u32 FrameTopState    = 0x19D;      // top level: u8, 7 = menu up
    static const u32 VtContents       = 0x34C14;    // Zukan module offset of the data's vtable
    static const u32 ContentsDex      = 0x11;       // u8: dex being shown (DexKind)
    static const u32 ContentsCount    = 0xA0;       // u16: records (403)
    static const u32 ContentsRecords  = 0xA4;       // -> records, RecordSize each
    static const u32 ContentsAlolaRows = 0xAC;      // u32: rows of the Alola list (to the highest seen; a search's results)
    static const u32 ContentsListOrder = 0xB0;      // -> u16 record indexes, ContentsAlolaRows of them: the list
                                                    //    as the game shows it (a search filters and sorts it, 7 Dec)
    static const u32 ContentsCursor   = 0xB4;       // u32: index in the current list / grid
    static const u32 RecordSize = 0x1F0;            // u16 species, u16 number[5]
    static const u32 MaxRecords = 807;

    // Save data (docs/RE3-party-bag.md for the roots).
    static const u32 GameManagerGlobal = 0x6A59C4;
    static const u32 ManagerGameData = 0x24, GameDataSaveData = 0x04;
    static const u32 VtSaveData = 0x64F4A0;
    static const u32 SaveZukan = 0x23DC;            // Savedata::ZukanData
    static const u32 VtZukanData = 0x64F550, ZukanMagic = 0x2F120F17;
    static const u32 SaveEventFlags = 0x15D8 + 0x7D4;   // EventWork +0x7D4: flag bits (flags < 0x1340)
    static const u32 FlagIslandDex = 0x101F;        // + island - 1: that island's Pokédex is open
    static const u32 FlagEvaluation = 0xFE7;        // the Evaluation row is there
    // The game's form table (read by 0x4C7664 / 0x4C7FD0 through 0x4C8068).
    static const u32 FormTable = 0x5D63DC;
    static const int FormTableCount = 0x7B;

    // Frames the native screen must have nothing to show before the panel
    // hold ends (a list opening or closing passes through other states).
    static const u32 ReleaseFrames = 20;
    // On entering the Pokédex, how long to hold the panel off before its
    // first screen shows (the app fills its records first).
    static const u32 ArriveFrames = 90;

    // --- Shared with the OSD callback (game thread) ---
    static Mutex s_drawLock;
    static DexView s_drawView;
    static volatile bool s_visible = false;
    static bool s_dirty = false;
    static const char *const Owner = "pokedex"; // UI::ScreenBuffer
    static UI::Layer s_layer;
    static UI::Rect s_layerArea = {};
    // Alola Edge and Hau'oli Honeycomb: when things happened, osGetTime (0: long ago).
    static u64 s_enterAt = 0, s_cursorAt = 0, s_infoAt = 0;
    static int s_cursorFrom = -1;

    // --- Plugin thread ---
    static bool s_enabled = true;
    static bool s_forcedOff = false;    // we hold the panel off (AutoPanel manual override)
    static bool s_yield = false;        // the player turned the panel on: hidden until the Pokédex closes
    static u32  s_frames = 0;
    static u32  s_holdUntil = 0;        // frame the panel hold ends, unless something shows

    // What was read from the game.
    struct DexData
    {
        bool valid = false;
        u32 contents = 0;
        std::vector<DexRecord> records;
        u32 alolaRows = 0;
        bool whole = false;     // the Alola list is all of it by number, not a search's results
        u32 listKey = 0;                    // ListKey() when loaded: a search changes it
        bool cached = false;                // records from the cache: the game's aren't filled yet
        std::vector<DexRow> rows[DexKinds];
        DexCounts counts[DexKinds];
        bool open[DexKinds] = {};
        bool evaluation = false;
    };
    static DexData s_data;
    static std::vector<std::string> s_names;    // species name cache (seen ones), by species

    static bool s_takesTaps = false;    // the HD list hit-tests taps now
    static DexView s_view;              // what is shown now
    static bool s_infoHidden = false;   // entry page: info cards hidden with R
    static std::string s_viewKey;       // its log line; a change is logged and redrawn
    static std::string s_lastWhy;

    static u8 Read8(u32 address)
    {
        u8 v = 0;
        Process::Read8(address, v);
        return v;
    }

    static u16 Read16(u32 address)
    {
        u16 v = 0;
        Process::Read16(address, v);
        return v;
    }

    static u32 Read32(u32 address)
    {
        u32 v = 0;
        Process::Read32(address, v);
        return v;
    }

    static bool Readable(u32 address, u32 size)
    {
        return address != 0 && Process::CheckAddress(address, MEMPERM_READ)
               && Process::CheckAddress(address + size - 1, MEMPERM_READ);
    }

    // --- OSD callback ---

    // Under s_drawLock: what the Current look's islands' lists and entry page drew, for taps.
    static TapSheet s_sheet, s_gridSheet;
    static UI::Layer s_gridHints;

    static bool Styled(const DexView &v) { return v.look != PartyLook::Current; }
    static float Since(u64 ms, u64 now) { return ms != 0 && now >= ms ? (float)(now - ms) / 1000.f : 100.f; }
    // The two looks take the whole picture. Under s_drawLock, as the two below.
    // The list leaves the game's model free: 359 wide, because the apps darken the game's picture behind
    // a layer from 360 on (its drawing goes past the box anyway, OpWide). The first page has its own background.
    static UI::Rect LayerArea(const DexView &v)
    {
        return Styled(v) ? UI::Rect{ 0, 0, v.screen == DexScreen::Top ? 400 : 359, 240 } : PokedexArea(v.screen);
    }
    static DexClock StyledClock(u64 now)
    {
        DexClock c;
        c.rest = MenuRestNow();
        c.still = UI::StyleD::CurrentMotion() != UI::Entrance::Motion::Full;
        c.shown = Since(s_enterAt, now);
        c.cursor = Pressed(Since(s_cursorAt, now));
        c.from = s_cursorFrom;
        c.info = Since(s_infoAt, now);
        return c;
    }
    // What changed from `o` to `v` starts its motion.
    static void StartMotion(const DexView &o, const DexView &v, bool wasUp)
    {
        if (!Styled(v)) return;
        const u64 now = osGetTime();
        if (!wasUp || !Styled(o) || o.screen != v.screen || o.dex != v.dex)
        {
            s_enterAt = now;
            s_cursorAt = s_infoAt = 0;
            s_cursorFrom = -1;
            return;
        }
        if (o.infoHidden != v.infoHidden) s_infoAt = now;
        const bool top = v.screen == DexScreen::Top;
        const int from = top ? o.topCursor : o.window.cursor, to = top ? v.topCursor : v.window.cursor;
        if (from == to || v.screen == DexScreen::Entry) return;
        // A list that moves on under the cursor changes at once.
        const bool stands = top || (o.window.first == v.window.first && o.window.count == v.window.count);
        s_cursorFrom = stands ? from : -1;
        s_cursorAt = stands ? now : 0;
    }

    static void ShowGridHints(const UI::Surface &fb)    // under s_drawLock
    {
        static bool s_font = false;
        if (Styled(s_drawView) || s_drawView.screen != DexScreen::Grid || !UI::Record::HostActive() || !UI::Record::HostTapsOnPicture())
        {
            s_gridHints.Hide();
            s_gridSheet.Clear();
            return;
        }
        bool fresh = s_dirty || s_gridSheet.hints.empty() || s_font != UI::Theme::UsingGameFont();
        s_font = UI::Theme::UsingGameFont();
        if (!s_gridHints.Matches(fb))
        {
            s_gridHints.Setup(fb, DexGridHintsArea(), 0, nullptr, 0);
            fresh = true;
        }
        if (fresh)
        {
            UI::Canvas canvas = s_gridHints.Begin();
            const TapSheet::Pen pen(s_gridSheet);
            if (canvas.Recording()) DrawDexGridHints(canvas);
        }
        s_gridHints.Present(fb);
    }

    static bool PokedexOnScreen(const Screen &screen)
    {
        if (!screen.IsTop)
            return false;
        if (!s_visible)
        {
            s_layer.Hide();
            s_gridHints.Hide();
            s_gridSheet.Clear();        // its "B Back / A Open" could be tapped when the Pokédex came back, before the first drawing
            UI::ScreenBuffer::GiveBack(Owner);
            return false;
        }
        bool fresh = false;
        u8 *pixels = UI::ScreenBuffer::Borrow(Owner, fresh);
        if (pixels == nullptr)
        {
            s_layer.Hide();
            s_gridHints.Hide();
            return false;
        }
        if (fresh)
            s_layerArea = UI::Rect{};   // set up again before anything is presented
        UiInitFont();
        const UI::Surface fb = SurfaceFromScreen(screen);
        // Never wait for the plugin thread here (this is the game's frame):
        // while it hands over a new view, the old one is shown. (TryLock
        // returns true on failure.)
        if (!s_drawLock.TryLock())
        {
            const UI::Rect area = LayerArea(s_drawView);
            if (!s_layer.Matches(fb) || area.x != s_layerArea.x || area.y != s_layerArea.y
                || area.w != s_layerArea.w || area.h != s_layerArea.h)
            {
                s_layerArea = s_layer.SetupHiRes(fb, area, Styled(s_drawView) ? 0 : PokedexRadius, UI::MenuSlot, pixels, UI::ScreenBuffer::Bytes) ? area : UI::Rect{};
                s_dirty = true;
            }
            // The two looks draw every frame while something moves, and once more at rest.
            static bool s_moving = false;
            const DexClock clock = Styled(s_drawView) ? StyledClock(osGetTime()) : DexClock();
            const bool moving = DexStyledMoving(s_drawView, clock);
            s_dirty = s_dirty || moving || s_moving;
            ShowGridHints(fb);
            if (s_dirty && s_layerArea.w > 0)
            {
                UI::Canvas canvas = s_layer.Begin();
                const TapSheet::Pen pen(s_sheet);
                if (Styled(s_drawView)) DrawDexStyled(canvas, s_drawView, clock);
                else DrawPokedex(canvas, s_drawView);
                s_moving = moving;
                s_dirty = false;
            }
            s_drawLock.Unlock();
        }
        return s_layerArea.w > 0 && s_layer.Present(fb);
    }

    void StartPokedex(void)
    {
        OSD::Run(PokedexOnScreen);
    }

    // --- Reading the game ---

    static u32 SaveData(void)
    {
        const u32 manager = Read32(GameManagerGlobal);
        const u32 data = Readable(manager, ManagerGameData + 4) ? Read32(manager + ManagerGameData) : 0;
        const u32 save = Readable(data, 8) ? Read32(data + GameDataSaveData) : 0;
        return Readable(save, SaveZukan + DexZukanBytes) && Read32(save) == VtSaveData ? save : 0;
    }

    static bool EventFlag(u32 save, u32 flag)
    {
        return (Read8(save + SaveEventFlags + (flag >> 3)) >> (flag & 7)) & 1;
    }

    static const std::string &CachedName(u16 species)
    {
        if (s_names.size() <= MaxRecords)
            s_names.assign(MaxRecords + 1, std::string());
        std::string &name = s_names[species <= MaxRecords ? species : 0];
        if (name.empty() && species != 0 && species <= MaxRecords)
            name = SpeciesName(species);
        return name;
    }

    // The list's length and its first entries: changes when a search filters or sorts it.
    static u32 ListKey(u32 contents)
    {
        const u32 rows = Read32(contents + ContentsAlolaRows), order = Read32(contents + ContentsListOrder);
        u32 key = rows * 2654435761u;
        if (order != 0 && Readable(order, 16))
            for (u32 i = 0; i < 8 && i < rows; i++)
                key = key * 31 + Read16(order + 2 * i);
        return key;
    }

    // The dex order (species and regional numbers) is the same game data on every visit, but the
    // app fills it in only ~3 s after it opens, behind its Rotom animation (Thor, 13 Dec: the HD
    // Pokedex came up 4.4 s after A). It is kept from the last visit, and on the SD card for the
    // first visit after a boot, so the HD screen can come up as soon as the app is there.
    static const char *const DexCachePath = "/usum-dexorder.bin";
    static std::vector<DexRecord> s_recordCache;
    static u32 s_alolaRowsCache = 0;
    static bool s_cacheFileTried = false;

    static bool RecordsCheckOut(const std::vector<DexRecord> &records)
    {
        if (records.empty() || records.size() > MaxRecords)
            return false;
        for (u32 i = 0; i < records.size(); i++)
            if (records[i].species == 0 || records[i].species > MaxRecords || records[i].number[0] != i + 1)
                return false;
        return true;
    }

    static void LoadRecordCache(void)
    {
        if (s_cacheFileTried || !s_recordCache.empty())
            return;
        s_cacheFileTried = true;
        File file;
        if (File::Open(file, DexCachePath, File::READ) != File::SUCCESS)
            return;
        u32 head[2] = {};   // count, Alola rows
        std::vector<DexRecord> records;
        if (file.Read(head, sizeof(head)) == 0 && head[0] > 0 && head[0] <= MaxRecords)
        {
            records.resize(head[0]);
            if (file.Read(records.data(), records.size() * sizeof(DexRecord)) != 0)
                records.clear();
        }
        file.Close();
        if (RecordsCheckOut(records) && head[1] > 0 && head[1] <= records.size())
        {
            s_recordCache = records;
            s_alolaRowsCache = head[1];
        }
    }

    u16 PokedexNumberOf(u16 species, bool &alola)
    {
        LoadRecordCache();
        // Every record is an Alola one (RecordsCheckOut); the row count is only how far the list goes.
        for (size_t i = 0; i < s_recordCache.size(); i++)
            if (s_recordCache[i].species == species)
            {
                alola = true;
                return s_recordCache[i].number[0];
            }
        alola = false;
        return species;
    }

    static void StoreRecordCache(const DexData &data)
    {
        // A search's result count is not how long the list is at the next visit.
        const u32 rows = data.whole || s_alolaRowsCache == 0 ? data.alolaRows : s_alolaRowsCache;
        const bool same = s_recordCache.size() == data.records.size() && s_alolaRowsCache == rows
            && std::memcmp(s_recordCache.data(), data.records.data(), data.records.size() * sizeof(DexRecord)) == 0;
        if (same)
            return;
        s_recordCache = data.records;
        s_alolaRowsCache = rows;
        File file;
        if (File::Open(file, DexCachePath, File::WRITE | File::CREATE | File::TRUNCATE) != File::SUCCESS)
            return;
        const u32 head[2] = { (u32)data.records.size(), rows };
        file.Write(head, sizeof(head));
        file.Write(data.records.data(), data.records.size() * sizeof(DexRecord));
        file.Close();
    }

    // The app's records and the save's flags; false (and why) if anything
    // doesn't check out.
    static bool LoadData(u32 contents, DexData &out, std::string &why)
    {
        out = DexData();
        const u32 count = Read16(contents + ContentsCount);
        const u32 records = Read32(contents + ContentsRecords);
        bool ready = count != 0 && count <= MaxRecords && Readable(records, count * RecordSize);
        if (ready)
        {
            out.records.resize(count);
            for (u32 i = 0; i < count; i++)
            {
                const u16 *r = (const u16 *)(records + i * RecordSize);
                DexRecord &rec = out.records[i];
                rec.species = r[0];
                for (int d = 0; d < DexKinds; d++)
                    rec.number[d] = r[1 + d];
                // The app fills its records over the first frames after it opens.
                if (rec.species == 0)
                {
                    why = "records not ready";
                    ready = false;
                    break;
                }
                if (rec.species > MaxRecords || rec.number[0] != i + 1)
                {
                    why = Utils::Format("record %lu doesn't check out (species %u, Alola %u)", i, rec.species,
                                        rec.number[0]);
                    return false;
                }
            }
        }
        else
            why = Utils::Format("records %08lX x%lu not readable", records, count);
        if (ready)
        {
            out.alolaRows = Read32(contents + ContentsAlolaRows);
            if (out.alolaRows == 0 || out.alolaRows > count)
                out.alolaRows = count;
        }
        else
        {
            LoadRecordCache();
            if (s_recordCache.empty())
                return false;
            out.records = s_recordCache;
            out.alolaRows = s_alolaRowsCache;
            out.cached = true;
        }

        const u32 save = SaveData();
        const u32 zukan = save ? save + SaveZukan : 0;
        if (zukan == 0 || Read32(zukan) != VtZukanData || Read32(zukan + 4) != ZukanMagic
            || !Readable(FormTable, FormTableCount * 4))
        {
            why = "save dex flags not found";
            return false;
        }
        u8 flags[DexZukanBytes];
        std::memcpy(flags, (const void *)zukan, sizeof(flags));
        DexFormEntry forms[FormTableCount];
        std::memcpy(forms, (const void *)FormTable, sizeof(forms));
        if (forms[0].species == 0 || forms[0].forms < 2)
        {
            why = "form table doesn't check out";
            return false;
        }

        for (int d = 0; d < DexKinds; d++)
        {
            std::vector<DexRow> &rows = out.rows[d];
            rows = DexRows(out.records, (DexKind)d, d == 0 ? out.alolaRows : 0);
            // The Alola list in the game's own order: after a search, only the results, sorted
            // as asked (by number, A-Z, weight, height). Before, the HD list kept every entry by
            // number while the game showed the results (7 Dec).
            const u32 order = d == 0 && !out.cached ? Read32(contents + ContentsListOrder) : 0;
            if (order != 0 && Readable(order, out.alolaRows * 2))
            {
                std::vector<DexRow> listed;
                out.whole = true;
                for (u32 i = 0; i < out.alolaRows; i++)
                {
                    const u16 index = Read16(order + 2 * i);
                    if (index >= out.records.size())
                    {
                        listed.clear();
                        break;
                    }
                    if (index != i) out.whole = false;
                    DexRow row;
                    row.number = out.records[index].number[0];
                    row.species = out.records[index].species;
                    listed.push_back(row);
                }
                if (!listed.empty())
                    rows = listed;
            }
            for (DexRow &row : rows)
            {
                row.state = DexStateOf(flags, row.species, forms, FormTableCount);
                if (row.state != DexState::Unseen)
                {
                    row.name = CachedName(row.species);
                    if (row.state == DexState::Caught && GetSettings().uiStyle != UiStyle::Current)
                        row.form = DexFormOf(flags, row.species, forms, FormTableCount);
                }
            }
            // Counts over the whole dex, not only the rows listed.
            std::vector<DexRow> all = d == 0 ? DexRows(out.records, DexKind::Alola, 0) : rows;
            for (DexRow &row : all)
                row.state = DexStateOf(flags, row.species, forms, FormTableCount);
            out.counts[d] = DexCount(all);
            out.open[d] = d == 0 || EventFlag(save, FlagIslandDex + d - 1);
        }
        out.evaluation = EventFlag(save, FlagEvaluation);
        out.contents = contents;
        out.listKey = ListKey(contents);
        out.valid = true;
        if (!out.cached)
            StoreRecordCache(out);
        return true;
    }

    static std::string DataSummary(const DexData &data)
    {
        std::string out = Utils::Format("pokedex: data %u records, %s %u caught %u seen (%u rows)",
                                        (unsigned)data.records.size(), DexId(DexKind::Alola), data.counts[0].caught,
                                        data.counts[0].seen, (unsigned)data.rows[0].size());
        for (int d = 1; d < DexKinds; d++)
            out += Utils::Format(", %s %s %u/%u", DexId((DexKind)d), data.open[d] ? "open" : "locked",
                                 data.counts[d].caught, data.counts[d].seen);
        return out + (data.evaluation ? ", evaluation" : "");
    }

    // The Zukan app's frame and data. Screen None (and why) if it isn't up.
    struct DexFrame
    {
        DexScreen screen = DexScreen::None;
        u32 frame = 0, contents = 0, module = 0;
    };

    static DexFrame ReadFrame(u32 sceneManager, std::string &why)
    {
        DexFrame f;
        const u32 manager = Read32(sceneManager);
        f.frame = Readable(manager, ManagerFrame + 4) ? Read32(manager + ManagerFrame) : 0;
        const u32 vtable = Readable(f.frame, FrameTopState + 1) ? Read32(f.frame) : 0;
        static u32 s_vtable = 0, s_module = 0;
        if (vtable != s_vtable)
        {
            const u32 module = vtable ? CroModuleOf(vtable) : 0;
            s_module = module && CroModuleName(module) == ZukanModule ? module : 0;
            s_vtable = vtable;
        }
        f.module = s_module;
        if (f.module == 0)
        {
            why = "no Zukan frame";
            return f;
        }
        f.contents = Read32(f.frame + FrameContents);
        if (!Readable(f.contents, ContentsCursor + 4) || Read32(f.contents) != f.module + VtContents)
        {
            why = "frame data doesn't check out";
            f.contents = 0;
            return f;
        }
        f.screen = DexScreenFromVtable(vtable - f.module);
        return f;
    }

    // --- The view ---

    // Builds the view for what is up now; false (and why) if there is
    // nothing to show.
    static bool BuildView(const DexFrame &f, DexView &view, std::string &key, std::string &why)
    {
        view = DexView();
        view.screen = f.screen;
        for (int d = 0; d < DexKinds; d++)
        {
            view.open[d] = s_data.open[d];
            view.counts[d] = s_data.counts[d];
        }
        view.evaluation = s_data.evaluation;
        view.look = DexLookFor(GetSettings().uiStyle, UI::Record::HostActive() && UI::Record::HostDrawsSlices());
        if (Styled(view)) view.drawn = UI::Design::FontEpoch() * 31u + (UI::GetGameAssets() != nullptr ? 7u : 0u) + (u32)UI::StyleD::CurrentMotion();

        if (f.screen == DexScreen::Top)
        {
            const u8 state = Read8(f.frame + FrameTopState);
            // Before 7 the app plays its opening (the Rotom face, ~2.4 s on the Thor, 13 Dec): the
            // HD menu is shown through it instead of the blown-up low-res animation. It takes keys
            // only from 7 on, as before. After 7 it is closing: hidden, as before.
            const bool opening = state >= 1 && state < DexTopMenuState;
            if (state != DexTopMenuState && !opening)
            {
                why = Utils::Format("top level busy (state %u)", state);
                return false;
            }
            view.topCursor = (int)Read32(f.frame + FrameTopCursor);
            if (opening && (view.topCursor < 0 || view.topCursor >= DexTopRows))
                view.topCursor = 0;
            if (view.topCursor < 0 || view.topCursor >= DexTopRows)
            {
                why = Utils::Format("top cursor %d", view.topCursor);
                return false;
            }
            key = Utils::Format("pokedex: top cursor %s", view.topCursor == DexTopEvaluation
                                ? "evaluation" : DexId((DexKind)view.topCursor));
            return true;
        }
        if (f.screen != DexScreen::List && f.screen != DexScreen::Grid && f.screen != DexScreen::Entry)
        {
            why = Utils::Format("%s screen", DexScreenName(f.screen));
            return false;
        }

        const u8 dex = Read8(f.contents + ContentsDex);
        if (dex >= DexKinds || (f.screen == DexScreen::List && dex != 0) || (f.screen == DexScreen::Grid && dex == 0))
        {
            why = Utils::Format("dex %u in a %s", dex, DexScreenName(f.screen));
            return false;
        }
        view.dex = (DexKind)dex;
        const std::vector<DexRow> &rows = s_data.rows[dex];
        const int cursor = (int)Read32(f.contents + ContentsCursor);
        if (rows.empty() || cursor < 0 || cursor >= (int)rows.size())
        {
            why = Utils::Format("cursor %d of %u rows", cursor, (unsigned)rows.size());
            return false;
        }
        const int visible = f.screen == DexScreen::List ? (Styled(view) ? DexStyledRows : DexListRows) : f.screen == DexScreen::Grid ? DexGridRows : 1;
        view.window = MakeDexWindow(rows, cursor, visible);
        if (Styled(view))
            for (DexRow &row : view.window.rows)
                if (row.state == DexState::Caught) SpeciesTypes(row.species, row.form, row.types);
        key = Utils::Format("pokedex: %s %s %d/%u %s", DexScreenName(f.screen), DexId(view.dex), cursor,
                            (unsigned)rows.size(), DescribeDexRow(rows[cursor]).c_str());
        return true;
    }

    static void Publish(bool visible)
    {
        s_drawLock.Lock();
        if (visible)
        {
            StartMotion(s_drawView, s_view, s_visible);
            s_drawView = s_view;
            s_dirty = true;
        }
        s_visible = visible;
        s_drawLock.Unlock();
    }

    // --- Panel ---

    static void HoldPanel(bool hold, std::vector<std::string> &log)
    {
        if (hold && s_forcedOff && GetPanelMode() != PanelMode::Off)
        {
            // Turned on while we hold it off: the player's doing (L+R).
            s_yield = true;
            hold = false;
            log.push_back("pokedex: panel turned on by hand, native Pokedex hidden until it closes");
        }
        if (hold)
        {
            if (GetPanelMode() != PanelMode::Off)
            {
                SetPanelMode(PanelMode::Off);
                log.push_back("pokedex: native Pokedex up -> " + PanelStatus());
            }
            AutoPanelManualOverride();
            s_forcedOff = true;
        }
        else if (s_forcedOff)
        {
            // Clears the override: AutoPanel picks the mode for what is up.
            s_forcedOff = false;
            AutoPanelSetEnabled(AutoPanelEnabled());
        }
    }

    static DexTap DrawnHit(int x, int y)
    {
        DexTap t;
        s_drawLock.Lock();
        TapSheet all = s_sheet;
        all.Add(s_gridSheet);
        s_drawLock.Unlock();
        UI::Theme::Button b;
        const int row = UI::Theme::HitRow(all.rows, x, y);
        if (UI::Theme::HitPrompt(all.hints, x, y, b)) { t.kind = DexTap::Key; t.index = (int)DrawnTaps::KeyOf(b); }
        else if (row >= 0) { t.kind = DexTap::Row; t.index = row; }
        return t;
    }

    void PokedexUpdate(u32 sceneManager, const std::string &scene, std::vector<std::string> &log)
    {
        // Transitions (empty scene) don't count as leaving.
        static bool s_inDex = false;
        const bool inDex = scene == ZukanModule || (scene.empty() && s_inDex);
        SetDexQrHidden(inDex && UI::Record::HostActive());
        if (!inDex)
        {
            if (s_inDex)
                log.push_back("pokedex: closed");
            s_yield = false;
            if (s_data.valid)
                s_data = DexData();
        }
        s_frames++;
        if (inDex && !s_inDex)
            s_holdUntil = s_frames + ArriveFrames;
        s_inDex = inDex;

        std::string why;
        DexFrame f;
        if (!s_enabled)
            why = "off";
        else if (!inDex)
            why = "not in the Pokedex";
        else if (s_yield)
            why = "panel on by hand";
        else
            f = ReadFrame(sceneManager, why);

        // Records and flags: once per visit, and again whenever the screen
        // changes (a catch or a new sighting is registered between visits).
        static DexScreen s_lastScreen = DexScreen::None;
        if (f.contents != 0 && (!s_data.valid || s_data.cached || s_data.contents != f.contents || f.screen != s_lastScreen
                                || s_data.listKey != ListKey(f.contents)))
        {
            DexData data;
            const std::string before = s_data.valid ? DataSummary(s_data) : "";
            if (LoadData(f.contents, data, why))
            {
                s_data = data;
                const std::string summary = DataSummary(s_data);
                if (summary != before)
                    log.push_back(summary);
            }
            else
            {
                s_data = DexData();
                f.contents = 0;
            }
        }
        s_lastScreen = f.screen;

        DexView view;
        std::string key;
        const bool show = f.contents != 0 && s_data.valid && BuildView(f, view, key, why);
        // Entry page: R hides / shows the info cards (big models: Lunala, Guzzlord). The game
        // changes the entry's language with R (a Pokemon registered in more than one), so while our
        // page is up it doesn't get it. Back on when the page goes.
        {
            static bool s_rWas = false;
            const bool entry = show && view.screen == DexScreen::Entry;
            ButtonsSetPageKey(entry ? (u32)Key::R : 0);
            const bool r = ((CaptureRealHeld() | ButtonsGameHeld()) & (u32)Key::R) != 0;
            if (entry)
            {
                if (r && !s_rWas)
                {
                    s_infoHidden = !s_infoHidden;
                    log.push_back(std::string("pokedex: info ") + (s_infoHidden ? "hidden" : "shown"));
                }
            }
            else
                s_infoHidden = false;
            s_rWas = r;
            view.infoHidden = s_infoHidden;
            if (entry && s_infoHidden)
                key += "|hidden";
        }

        // The search form is drawn in HD too (Screens/DexSearch.cpp): no bottom-screen window.
        if ((show || DexSearchShown()) && s_holdUntil < s_frames + ReleaseFrames)
            s_holdUntil = s_frames + ReleaseFrames;
        // After a catch the questions (nickname, where to send it) are on the bottom screen;
        // when the host can show that in HD the battle screen asks for the panel, so do not
        // hold it off here.
        const bool catchQuestions = UI::Record::HostActive() && BattleScreenAfterCatch();
        HoldPanel(s_enabled && inDex && !s_yield && s_frames < s_holdUntil && !catchQuestions, log);

        // Taps (phones, Mac; testers found the lists dead): a tap on a row walks the game's cursor
        // there, a tap on the chosen row opens it (A); B Back / A Open press their buttons.
        {
            static ListDrag s_drag;
            static int s_target = -1, s_dragTop = -1;       // s_dragTop: a drag's walk, and the first row it is after
            static u32 s_nextPress = 0, s_presses = 0, s_walked = 0;
            static TapGuard s_guard;
            const bool styled = Styled(view);
            const bool take = show && UI::Record::HostTapsOnPicture() && GetPanelMode() == PanelMode::Off;
            s_takesTaps = take;
            CursorHideTouch(512, take);
            u32 tx = 0, ty = 0;
            const bool touching = CaptureRealTouch(tx, ty);
            float fx = 0.f, fy = 0.f;
            TouchToLayer(tx, ty, fx, fy);
            if (!s_visible)
                s_drag.Reset();
            const int cur = view.screen == DexScreen::Top ? view.topCursor : view.window.cursor;
            const u32 which = (u32)view.screen | (u32)view.dex << 4 | (u32)view.window.count << 8;
            const ListDrag::Touch finger = s_drag.Step(take && !InputModalBlocks(), touching, fx, fy, which, (u32)cur);
            const bool other = which != s_walked;       // a walk ends with its list
            s_walked = which;
            if (!take || other)
                s_target = s_dragTop = -1;
            if (!take) s_guard.Forget();
            // The second half of a double tap is not for the page that has just come up.
            const bool settled = take && s_guard.Settled((u32)view.screen << 8 | (view.screen == DexScreen::Top ? 0u : (u32)view.dex), (u32)osGetTime());
            const auto hit = [&](float x, float y) {
                return styled ? DexStyledHitTest(view, (int)x, (int)y)
                       : view.screen == DexScreen::Grid || view.screen == DexScreen::Entry ? DrawnHit((int)x, (int)y) : PokedexHitTest(view, (int)x, (int)y);
            };
            const bool list = view.screen == DexScreen::List || view.screen == DexScreen::Grid;
            if (finger.began)
            {
                const DexTap::Kind on = list ? hit(fx, fy).kind : DexTap::Key;
                if (on == DexTap::None || on == DexTap::Row) s_drag.Rows(DexRowPitch(styled));
                // The list still moves after the last drag: this touch stops it.
                if (s_dragTop >= 0 && s_target >= 0) { s_target = -1; s_drag.NoTap(); }
                s_dragTop = -1;
            }
            if (finger.rows != 0 && list)
            {
                // The game has the cursor and our list stands around it: the walk below takes it to where the
                // rows are as far as the finger went.
                const int rows = view.screen == DexScreen::Grid ? DexGridRows : styled ? DexStyledRows : DexListRows;
                const int from = s_dragTop >= 0 ? s_dragTop : view.window.first;
                const int to = std::max(0, std::min(from + finger.rows, view.window.count - rows));
                if (to == from) s_drag.AtEnd();
                else
                {
                    s_dragTop = to;
                    s_target = DragCursor(cur, to, view.window.count, rows, (rows - 1) / 2);
                    s_presses = 0;
                }
            }
            if (settled && finger.tap)
            {
                const DexTap t = hit(finger.x, finger.y);
                if (t.kind != DexTap::None) s_target = -1, s_presses = 0;
                if (t.kind == DexTap::Key) ButtonsPress((u32)t.index, 3);
                else if (t.kind == DexTap::PromptA) ButtonsPress(Key::A, 3);
                else if (t.kind == DexTap::PromptB) ButtonsPress(Key::B, 3);
                else if (t.kind == DexTap::Row)
                {
                    if (t.index != cur) s_target = t.index;
                    else if (finger.sure) ButtonsPress(Key::A, 3);
                }
                if (t.kind != DexTap::None)
                    log.push_back(Utils::Format("pokedex: tap kind %d row %d (cursor %d)", (int)t.kind, t.index, cur));
            }
            if (take && s_target >= 0 && s_frames >= s_nextPress)
            {
                // Gives up if the game's cursor doesn't get there.
                if (cur == s_target || ++s_presses > 24)
                    s_target = -1;
                else
                {
                    ButtonsPress(view.screen == DexScreen::Grid ? DexGridStep(cur, s_target) : cur < s_target ? (u32)Key::DPadDown : (u32)Key::DPadUp, 3);
                    s_nextPress = s_frames + 8;
                }
            }
        }


        if (show)
        {
            if (!s_visible || key != s_viewKey || view.look != s_view.look || view.drawn != s_view.drawn)
            {
                if (!s_visible)
                {
                    // The game's font and icons (normally loaded at the first
                    // field already).
                    UI::RequestAssets();
                    log.push_back(Utils::Format("pokedex: shown %s", DexScreenName(view.screen)));
                    log.push_back(UI::ScreenBuffer::HeapLog("pokedex shown"));
                }
                log.push_back(key);
                s_view = view;
                s_viewKey = key;
                Publish(true);
            }
            // Redraw once the game's font has loaded (UI::Theme draws with
            // it from then on).
            static bool s_gameFont = false;
            if (UI::Theme::UsingGameFont() != s_gameFont)
            {
                s_gameFont = !s_gameFont;
                Publish(true);
            }
            s_lastWhy.clear();
        }
        else
        {
            if (s_visible)
            {
                Publish(false);
                s_viewKey.clear();
                log.push_back(UI::ScreenBuffer::HeapLog("pokedex hidden"));


            }
            if (inDex && why != s_lastWhy)
                log.push_back("pokedex: hidden (" + why + ")");

            s_lastWhy = inDex ? why : "";
        }
    }

    bool PokedexCommand(const std::string &args, u32 sceneManager, std::vector<std::string> &log)
    {
        if (args == "where")
        {
            std::string why;
            const DexFrame f = ReadFrame(sceneManager, why);
            log.push_back(Utils::Format("pokedex: frame %08lX contents %08lX module %08lX screen %s %s",
                                        (unsigned long)f.frame, (unsigned long)f.contents, (unsigned long)f.module,
                                        DexScreenName(f.screen), why.c_str()));
        }
        else if (args == "on" || args == "off")
        {
            s_enabled = args == "on";
            log.push_back(PokedexStatus());
        }
        else if (args == "status")
            log.push_back(PokedexStatus());
        else if (args == "rows")
        {
            if (!s_data.valid)
                log.push_back("pokedex: no data (not in the Pokedex?)");
            else
                for (int d = 0; d < DexKinds; d++)
                {
                    std::string line = Utils::Format("pokedex: %s %u rows:", DexId((DexKind)d),
                                                     (unsigned)s_data.rows[d].size());
                    for (const DexRow &row : s_data.rows[d])
                        if (row.state != DexState::Unseen)
                            line += " " + DescribeDexRow(row) + ",";
                    log.push_back(line);
                }
        }
        else
            return false;
        return true;
    }

    bool PokedexEnabled(void)
    {
        return s_enabled;
    }

    bool PokedexTakesTaps(void) { return s_takesTaps || DexSearchTakesTaps(); }
    bool PokedexEntryShown(void) { return s_visible && s_view.screen == DexScreen::Entry; }
    bool PokedexInfoHidden(void) { return s_infoHidden; }

    std::string PokedexStatus(void)
    {
        return Utils::Format("pokedex: %s, %s%s%s%s", s_enabled ? "on" : "off",
                             s_visible ? ("shown " + std::string(DexScreenName(s_view.screen))).c_str() : "hidden",
                             s_data.valid ? ", data loaded" : "", s_yield ? ", panel on by hand" : "",
                             s_forcedOff ? ", holding panel off" : "");
    }
}
