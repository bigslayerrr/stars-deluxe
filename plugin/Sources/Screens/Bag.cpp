#include "TaskStack.hpp"
#include "Screens/Bag.hpp"
#include "Screens/BagStyled.hpp"
#include "Screens/BagRead.hpp"
#include "Screens/ListDrag.hpp"
#include "Screens/PromptTaps.hpp"
#include "Screens/AnswerTap.hpp"
#include "Screens/Dialogue.hpp"
#include "Lang.hpp"
#include "SpeciesData.hpp"
#include "Screens/PartyMenu.hpp"
#include "Cursor.hpp"

#include <atomic>
#include <cstdlib>
#include <cstring>
#include <map>
#include <new>

#include <3ds.h>
#include <CTRPluginFramework.hpp>
#include <algorithm>
#include <set>

#include "Actions.hpp"
#include "LinkCable.hpp"
#include "AutoPanel.hpp"
#include "Buttons.hpp"
#include "Framebuffer.hpp"
#include "Panel.hpp"
#include "UI/IconService.hpp"
#include "Widescreen.hpp"
#include "UI/Record.hpp"
#include "Party.hpp"
#include "Scene.hpp"
#include "Screens/PartyScreen.hpp"
#include "Screens/PressLead.hpp"
#include "Settings.hpp"
#include "UI/Assets.hpp"
#include "UI/Device.hpp"
#include "UI/Layer.hpp"
#include "UI/ScreenBuffer.hpp"
#include "UI/StyleD.hpp"

namespace OneScreen
{
    using namespace CTRPluginFramework;

    // --- The game's field Bag (USUM v1.2; found and checked as described in
    // docs/BAG.md) ---

    // Scene object (main image), top of the scene manager's stack.
    static const u32 VtBagScene = 0x6488C8;
    static const u32 SceneList = 0x88, SceneFrame = 0x90;
    static const u32 SceneListOn = 0x2D;        // byte: the item list has the input (0 under a menu or another list)
    // Item list window: rows shown, cursor row, first row (float, animates).
    static const u32 ListVisible = 0x14, ListCursor = 0x18, ListScroll = 0x1C;
    // Bag frame (Bag CRO): the open pocket as pointers to MyItem slots, mode bytes, param.
    static const u32 VtBagFrame = 0x16F9C;
    static const u32 FrameItems = 0x24, FrameItemCount = 0x28, FrameParam = 0x2C, FrameFlags = 0x4C, FrameMode = 0x54;
    // Bag param: MyItem, the item the menu is about, tab, party column, menu.
    static const u32 ParamMyItem = 0x24, ParamItem = 0x4C, ParamTab = 0x54, ParamPartyList = 0x64;
    static const u32 ParamMenu = 0x80, ParamCommands = 0x84, ParamState = 0xEC;
    static const u32 VtMyItem = 0x64F3C4;   // its size and Z-Crystals pocket: Screens/BagRead.hpp
    // Party column (Bag CRO): cursor; menu (main image): entry count.
    static const u32 VtPartyList = 0x16D98, PartyListCursor = 0x1C6;
    static const u32 VtMenu = 0x6487C0, MenuCount = 0x158;
    static const u32 MaxItems = BagMaxItems, MaxCommands = 8;

    static u32 Read32(u32 address)
    {
        u32 v = 0;
        Process::Read32(address, v);
        return v;
    }

    static u8 Read8(u32 address)
    {
        u8 v = 0;
        Process::Read8(address, v);
        return v;
    }

    // One check of a range (both ends: 2 system calls) and one copy, for ReadBagPocket. Only for
    // ranges of at most a page (MyItem 0xE2C bytes, the pointer array 1720), which then lie on at
    // most two pages, both checked. Plugin thread only, as ReadBagGame.
    static bool CopyGame(u32 address, void *out, u32 size)
    {
        if (size == 0 || size > 0x1000 || address == 0 || !Process::CheckAddress(address, MEMPERM_READ)
            || !Process::CheckAddress(address + size - 1, MEMPERM_READ))
            return false;
        std::memcpy(out, reinterpret_cast<const void *>((uintptr_t)address), size);
        return true;
    }

    static BagMemory GameMemory(void)
    {
        BagMemory mem;
        mem.read32 = Read32;
        mem.copy = CopyGame;
        return mem;
    }

    // The Bag CRO's load address, for the module-relative vtables.
    static u32 BagModule(u32 vtable)
    {
        static u32 s_vtable = 0, s_module = 0;
        if (vtable != s_vtable)
        {
            s_vtable = vtable;
            const u32 module = CroModuleOf(vtable);
            s_module = CroModuleName(module) == "Bag" ? module : 0;
        }
        return s_module;
    }

    // The copies ReadBagGame decodes the pocket from; SwitchTab's BagPocketRows uses its slot room too
    // (plugin thread only, one after the other). 5.3 KB: not on the plugin thread's stack.
    static BagPocketCopy s_copy;
    // Where each pocket lies in the Bag's MyItem (Party.cpp's ReadBag, BagRead.hpp BagPocketsFor),
    // read again only when the Bag's MyItem isn't the one it was read for.
    static BagPockets s_pockets;
    static u32 s_pocketsFor = 0;

    BagGame ReadBagGame(u32 sceneManager)
    {
        BagGame g;
        const u32 manager = Read32(sceneManager);
        const u32 scene = manager ? Read32(manager) : 0;
        if (scene == 0 || Read32(scene) != VtBagScene)
            return g;
        const u32 frame = Read32(scene + SceneFrame);
        const u32 frameVt = frame ? Read32(frame) : 0;
        const u32 module = frameVt ? BagModule(frameVt) : 0;
        if (module == 0 || frameVt != module + VtBagFrame)
            return g;
        const u32 param = Read32(frame + FrameParam);
        const u32 myItem = param ? Read32(param + ParamMyItem) : 0;
        if (myItem == 0 || Read32(myItem) != VtMyItem)
            return g;

        // Mode: frame +0x54 byte 0 = a menu or message is up, byte 1 = the
        // party pick; frame +0x4C byte 3 is 0 while a message waits. The
        // param's state byte is 0 only in the list (2 / 3 while a Use / Give
        // runs, also during the HP bar animation, when +0x54 is all 0).
        const u32 flags = Read32(frame + FrameFlags), mode = Read32(frame + FrameMode);
        const bool up = (mode & 0xFF) != 0, pick = ((mode >> 8) & 0xFF) != 0, input = (flags >> 24) != 0;
        if (pick)
            g.mode = BagMode::Pick;
        else if (up)
            g.mode = input ? BagMode::Menu : BagMode::Message;
        else if ((mode & 0xFFFF) == 0 && Read8(param + ParamState) == 0)
            g.mode = BagMode::List;
        else
            g.mode = BagMode::Busy;
        g.over = g.mode == BagMode::List && Read8(scene + SceneListOn) == 0;

        g.tab = Read8(param + ParamTab);
        if (g.tab >= BagTabCount)
            g.tab = -1;
        g.item = (u16)Read32(param + ParamItem);

        // The open pocket and the Z-Crystals pocket (whose tab the game adds only when it holds
        // something): MyItem and the pointer array copied once each (Screens/BagRead.hpp), not one
        // system call per word (up to ~900 a frame with a full pocket).
        const u32 items = Read32(frame + FrameItems);
        u32 count = Read32(frame + FrameItemCount);
        if (count > MaxItems)
            count = 0;
        bool zCrystals = false;
        u32 lowest = 0, highest = 0;
        ReadBagPocket(myItem, items, count, g.tab != BagTabZCrystals, GameMemory(), s_copy, zCrystals, g.items, &lowest, &highest);
        g.tabs = g.tab == BagTabZCrystals || zCrystals ? BagTabCount : BagTabCount - 1;
        // Stars Deluxe: which pocket the list is (BagTurn tells the new pocket's list from the game
        // still building it). ReadBag is ~10 reads: once per MyItem (again each frame while it fails).
        if (s_pocketsFor != myItem || !s_pockets.valid)
        {
            s_pocketsFor = myItem;
            s_pockets = BagPocketsFor(ReadBag(), myItem);
        }
        g.listPocket = BagListPocket(lowest, highest, g.items.size(), s_pockets);

        const u32 list = Read32(scene + SceneList);
        if (list != 0)
        {
            g.visible = (int)Read32(list + ListVisible);
            g.cursorRow = (int)Read32(list + ListCursor);
            float scroll = 0;
            const u32 bits = Read32(list + ListScroll);
            std::memcpy(&scroll, &bits, sizeof(scroll));
            const int whole = (int)(scroll + 0.5f);
            const float off = scroll - (float)whole;
            g.scroll = off > -0.001f && off < 0.001f && whole >= 0 ? whole : -1;
            if (g.visible < 0 || g.visible > 7 || g.cursorRow < 0 || g.cursorRow > 7)
                g.scroll = -1;
        }

        const u32 partyList = Read32(param + ParamPartyList);
        if (partyList != 0 && Read32(partyList) == module + VtPartyList)
        {
            const int c = Read8(partyList + PartyListCursor);
            g.partyCursor = c < 6 ? c : -1;
        }

        const u32 menu = Read32(param + ParamMenu);
        if (g.mode == BagMode::Menu && menu != 0 && Read32(menu) == VtMenu)
        {
            u16 n = 0;
            Process::Read16(menu + MenuCount, n);
            for (u32 i = 0; i < n && i < MaxCommands; i++)
                g.commands.push_back(Read8(param + ParamCommands + i));
            if (!BagMenuReal(g.commands)) g.commands.clear();
        }
        return g;
    }

    // --- Shared with the OSD callback (game thread) ---
    // Handover without a lock: the plugin thread writes s_view only while
    // the callback has drawn the latest version, then bumps s_viewVersion;
    // the callback reads s_view only while the versions differ. Alola Edge and Honeycomb also draw
    // while something moves, so both sides hold s_viewLock around s_view (the callback only tries).
    static Mutex s_viewLock;
    static BagView       s_view;
    static volatile u32  s_viewVersion = 0; // bumped whenever s_view changes
    static volatile u32  s_drawnVersion = 0;
    static volatile bool s_shown = false;

    // --- Plugin thread ---
    static const u32 MoveUp    = Key::DPadUp | Key::CPadUp;
    static const u32 MoveDown  = Key::DPadDown | Key::CPadDown;
    static const u32 MoveLeft  = Key::DPadLeft | Key::CPadLeft;
    static const u32 MoveRight = Key::DPadRight | Key::CPadRight;
    // Everything the game's Bag reacts to except Select (the plugin menu):
    // its X (sort) and Y (move) would open screens the native Bag doesn't know.
    static const u32 CaptureKeys = Key::A | Key::B | Key::X | Key::Y | Key::L | Key::R | Key::Start
                                 | Key::DPadUp | Key::DPadDown | Key::DPadLeft | Key::DPadRight;
    static const u32 RepeatDelay = 15, RepeatEvery = 4;
    // After the X menu taps Bag, hold the panel off this long for the Bag to show.
    static const u32 ExpectFrames = 240;
    static const u32 PartyEvery = 30;
    static const u32 StatusFrames = 300;

    static bool s_enabled = true;
    static bool s_forcedOff = false;
    static bool s_yield = false;
    static u32  s_yieldCycles = 0;          // PanelCycles() when the player turned the panel on (L+R)
    static bool s_capturing = false;
    static u32  s_frames = 0;
    static u32  s_expectUntil = 0;
    static u32  s_coverUntil = 0;           // back from a handed-over screen: cover until then
    static bool s_covered = false;          // the HD Bag is up as a cover, not yet entered
    static const u32 CoverFrames = 45;
    static std::string s_prevScene;
    static u32  s_repeatKey = 0, s_repeatAt = 0;
    static BagDriver s_driver;
    static BagGame   s_game;
    static BagMode   s_prevMode = BagMode::None;
    static int  s_prevTab = -1;
    static int  s_cursor = 0, s_top = 0;
    static int  s_wantTab = -1;
    static u32  s_noTabs = 0;               // pockets the game doesn't have (yet), one bit each: found out by trying, per opening
    static bool s_tabByKey = false;
    // Stars Deluxe: the pocket change under way (BagList.hpp BagTurn): what shows until the game has
    // listed the new pocket, and a Left / Right held meanwhile.
    static BagTurn s_turn;
    // Tabs whose game list came out as BagPocketRows says (logged once), and those where it didn't (not
    // shown early again: the old rows leave instead). For the plugin's run: how the game lists a pocket
    // doesn't change.
    static u32  s_rowsSeen = 0, s_rowsBad = 0;
    // Where the game had its cursor in each pocket (it keeps one per pocket), this opening; -1 unknown.
    static int  s_tabIndex[BagTabCount] = { -1, -1, -1, -1, -1, -1, -1, -1 };
    static bool s_slideIn = false;          // predicted rows went up: their list slides in
    static int  s_menuCursor = 0;
    static u32  s_menuSignature = 0;
    static int  s_pickCursor = 0;
    static u32  s_partyAt = 0;
    static std::vector<BagMon> s_party;
    static PartyState s_partyState;
    static std::string s_status;
    static u32  s_statusUntil = 0;
    static std::map<u16, std::string> s_names;

    // A choice from the item menu in progress (Use, Give, Free Space,
    // On / Off), for the result line.
    struct Flow
    {
        bool active = false;
        u8 command = 0;
        u16 item = 0;
        int countBefore = 0;
        int slot = -1;
        PartyState before;
    };
    static Flow s_flow;
    // The game left the Bag screen during a flow (a TM's move-forget screen,
    // an evolution): that scene, until the Bag is back.
    static std::string s_handedTo;
    // Stepped aside during a flow (a screen the plugin doesn't read): the
    // panel shows until the game is back in its list.
    static bool s_aside = false;
    // A Rare Candy's level-up shown as an HD card (see BagLevelCard): from the moment the
    // Pokémon's level goes up until the game is back in its list (or leaves the Bag).
    static bool s_levelCard = false;
    static BagLevelCard s_card;
    // The party as it was when the Pokémon was picked (read fresh at the A press: the
    // periodic read can already hold the new level), what each level-up card counts from.
    // Several candies in a row each count from their own pick.
    static PartyState s_pickBefore;
    static bool s_sellCounter = false;   // aside for the sell counter, drawn in HD
    static u32  s_busyFrames = 0;

    // Alola Edge / Honeycomb (Screens/BagStyled.hpp).
    static PartyLook s_look = PartyLook::Current;
    static bool Styled(void) { return s_look != PartyLook::Current; }
    static int  ListRows(void) { return Styled() ? BagStyledRows : BagListRows; }
    static std::string s_say;           // the status line's words there
    static bool s_sayOk = false;
    static int  s_turnDir = 1;          // the last pocket change: 1 to the right
    // Their motion, osGetTime; 0: not running. Under s_viewLock.
    struct Times { u64 enter = 0, cursor = 0, menu = 0, pick = 0, out = 0, in = 0, asked = 0, hp = 0, say = 0, card = 0; };
    static Times s_times;
    static int  s_cursorFrom = -1, s_menuFrom = -1, s_pickFrom = -1, s_hpFrom[6] = {}, s_dirShown = 1;

    // --- Pocket icons and descriptions (loaded once, in a Task) ---

    // Current text language (0-9, 2 = English), as in Screens/Map.cpp.
    static const u32 LanguageByte = 0x671A10;
    static BagAssets *s_assets = nullptr;       // set once loaded, never freed or changed
    static std::atomic<int> s_assetsState(0);   // 0 not started, 1 loading, 2 done, 3 logged
    static std::vector<std::string> s_assetsLog;
    static Task *s_assetsTask = nullptr;
    static u32 s_assetsMs = 0;
    static Handle s_romfs = 0;                  // the RomFS, open for descriptions
    static std::map<u16, std::string> s_descriptions;

    static void LoadAssetsWork(void)
    {
        const u64 start = svcGetSystemTick();
        u8 lang = 0xFF;
        Process::Read8(LanguageByte, lang);
        static const u32 lowPath[3] = { 0, 0, 0 };
        const FS_Path archive = { PATH_EMPTY, 1, "" };
        const FS_Path file = { PATH_BINARY, sizeof(lowPath), lowPath };
        Handle handle = 0;
        const Result res = FSUSER_OpenFileDirectly(&handle, ARCHIVE_ROMFS, archive, file, FS_OPEN_READ, 0);
        BagAssets *assets = R_SUCCEEDED(res) ? new (std::nothrow) BagAssets() : nullptr;
        if (R_FAILED(res))
            s_assetsLog.push_back(Utils::Format("bag assets: can't open the RomFS (0x%08lX), drawn icons", (u32)res));
        else if (assets == nullptr)
            s_assetsLog.push_back("bag assets: no memory, drawn icons");
        else
        {
            const RomfsRead read = [handle](uint64_t offset, void *dst, u32 size) {
                u32 got = 0;
                return R_SUCCEEDED(FSFILE_Read(handle, &got, offset, dst, size)) && got == size;
            };
            LoadBagAssets(read, lang, *assets, s_assetsLog);
        }
        // Kept open for the descriptions, read one at a time when shown.
        if (assets != nullptr && assets->descriptionsSize != 0)
            s_romfs = handle;
        else if (R_SUCCEEDED(res))
            FSFILE_Close(handle);
        s_assetsMs = (u32)((svcGetSystemTick() - start) / CPU_TICKS_PER_MSEC);
        s_assets = assets;
        __sync_synchronize();   // complete before the plugin thread sees it
        s_assetsState.store(2, std::memory_order_release);
        return;
    }

    static volatile u32 s_assetsStack = 0;
    static s32 LoadAssetsTask(void *)
    {
        s_assetsStack = RunOnOwnStack(LoadAssetsWork, 0x6000);
        if (s_assetsStack == 0)
        {
            s_assetsLog.push_back("bag assets: no memory for the loader's stack, drawn icons");
            s_assetsState.store(2, std::memory_order_release);
        }
        return 0;
    }

    // The load needs about 120 KB while it runs (the RomFS tables, the
    // archive's header, the icons). The plugin is built without exceptions,
    // so running out of heap in it would abort the plugin: it only starts
    // with this much free (probed, then given back).
    static const size_t AssetsHeadroom = 192 * 1024;

    // Starts the load the first time the Bag shows, if there is room
    // and room to spare; writes its log once done.
    static void AssetsUpdate(bool shown, std::vector<std::string> &log)
    {
        const int state = s_assetsState.load(std::memory_order_acquire);
        if (state == 0 && shown)
        {
            u8 *probe = new (std::nothrow) u8[AssetsHeadroom];
            if (probe == nullptr)
            {
                log.push_back("bag assets: not loaded, less than 192 KB of heap free; drawn icons, no descriptions");
                s_assetsState.store(3);
                return;
            }
            delete[] probe;
            s_assetsTask = new (std::nothrow) Task(LoadAssetsTask, nullptr, -1);
            if (s_assetsTask == nullptr)
            {
                log.push_back("bag assets: no memory for the load task, drawn icons");
                s_assetsState.store(3);
                return;
            }
            s_assetsState.store(1);
            s_assetsTask->Start();
        }
        else if (state == 2)
        {
            for (const std::string &line : s_assetsLog)
                log.push_back(line);
            s_assetsLog = std::vector<std::string>();
            log.push_back(Utils::Format("bag assets: loaded in %lu ms, %lu bytes of stack", s_assetsMs, s_assetsStack));
            s_assetsState.store(3);
        }
    }

    static const BagAssets *Assets(void)
    {
        return s_assetsState.load(std::memory_order_acquire) >= 2 ? s_assets : nullptr;
    }

    // An item's description, read from the RomFS the first time (a few
    // hundred bytes) and kept.
    static const std::string &Description(u16 item)
    {
        auto it = s_descriptions.find(item);
        if (it != s_descriptions.end())
            return it->second;
        if (item == LinkCableItem)
            return s_descriptions.emplace(item, BagJoinLines(LinkCableDescription())).first->second;     // its \n are the game box's
        const BagAssets *assets = Assets();
        std::string text;
        if (assets != nullptr && s_romfs != 0)
        {
            const Handle handle = s_romfs;
            const RomfsRead read = [handle](uint64_t offset, void *dst, u32 size) {
                u32 got = 0;
                return R_SUCCEEDED(FSFILE_Read(handle, &got, offset, dst, size)) && got == size;
            };
            text = BagReadDescription(read, *assets, item);
        }
        return s_descriptions.emplace(item, text).first->second;
    }

    // Item icons, decoded one per frame as rows come into view and kept (up to IconKeep;
    // an icon in the shown list is never dropped). Read from the RomFS: one read per icon.
    static std::map<u16, UI::Image> s_icons;     // by icon index
    static std::vector<u16> s_iconOrder;         // oldest first
    static std::set<u16> s_iconFailed;
    static const size_t IconKeep = 32;
    static std::vector<std::pair<u64, std::map<u16, UI::Image>::node_type>> s_iconsGone;    // dropped, freed after IconGoneMs
    static const u64 IconGoneMs = 2000;

    static u16 IconIndex(u16 item)
    {
        u32 entry = 0;
        if (item == 0 || item > 959 || !Process::Read32(ItemIconTable + (item - 1) * 4, entry))
            return 0xFFFF;
        const u16 icon = (u16)(entry & 0xFFFF);
        return icon < ItemIconCount ? icon : (u16)0xFFFF;
    }

    static const UI::Image *IconFor(u16 item)
    {
        if (item == LinkCableItem)
            return &LinkCableImage();
        const u16 icon = IconIndex(item);
        auto it = s_icons.find(icon);
        return it != s_icons.end() ? &it->second : nullptr;
    }

    // Loads the first icon the visible rows (`ids`) lack; true if one came in.
    static bool LoadOneIconIds(const u16 *ids, int count)
    {
        const BagAssets *assets = Assets();
        if (assets == nullptr || s_romfs == 0 || assets->iconAt.empty())
            return false;
        while (!s_iconsGone.empty() && osGetTime() - s_iconsGone.front().first > IconGoneMs)
            s_iconsGone.erase(s_iconsGone.begin());
        std::set<u16> shown;
        u16 want = 0xFFFF;
        for (int i = 0; i < count; i++)
        {
            const u16 icon = IconIndex(ids[i]);
            if (icon == 0xFFFF) continue;
            shown.insert(icon);
            if (want == 0xFFFF && !s_icons.count(icon) && !s_iconFailed.count(icon))
                want = icon;
        }
        if (want == 0xFFFF || want >= assets->iconAt.size())
            return false;
        std::vector<u8> raw(assets->iconSize[want]), data;
        u32 got = 0;
        UI::Image image;
        std::string error;
        const bool ok = !raw.empty() && raw.size() < 64 * 1024
                        && R_SUCCEEDED(FSFILE_Read(s_romfs, &got, assets->iconAt[want], raw.data(), (u32)raw.size()))
                        && got == raw.size()
                        && (raw[0] == 0x11 ? UI::Lz11Decompress(raw.data(), raw.size(), data) : (data = raw, true))
                        && UI::DecodeFlim(data.data(), data.size(), image, error);
        if (!ok)
        {
            s_iconFailed.insert(want);
            return false;
        }
        // Make room: drop the oldest icon that is not on screen.
        while (s_iconOrder.size() >= IconKeep)
        {
            auto old = std::find_if(s_iconOrder.begin(), s_iconOrder.end(), [&](u16 i) { return !shown.count(i); });
            if (old == s_iconOrder.end()) break;
            // Not freed yet: the view on screen may still point at it, and the app reads its pixels later.
            s_iconsGone.push_back({ osGetTime(), s_icons.extract(*old) });
            s_iconOrder.erase(old);
        }
        s_icons[want] = std::move(image);
        s_iconOrder.push_back(want);
        return true;
    }

    static bool LoadOneIcon(const std::vector<BagItem> &items, int top, int rows)
    {
        u16 ids[16];
        int n = 0;
        for (int i = top; i < top + rows && i < (int)items.size() && n < 16; i++)
            ids[n++] = items[i].id;
        return LoadOneIconIds(ids, n);
    }

    static const std::string &Name(u16 item)
    {
        auto it = s_names.find(item);
        if (it != s_names.end())
            return it->second;
        // Not kept while the game's names aren't loaded: it showed as "#123" for the whole session.
        static const std::string none;
        const std::string name = ItemName(item);
        return name.empty() ? none : s_names.emplace(item, name).first->second;
    }

    static std::string NameOr(u16 item)
    {
        const std::string &name = Name(item);
        return name.empty() ? Utils::Format("#%u", item) : name;
    }

    static std::string MonName(const Pk7 &mon)
    {
        char buf[64];
        Utf16ToUtf8(mon.nickname, 13, buf, sizeof(buf));
        return buf;
    }

    static void ReadPartyNow(u32 sceneManager)
    {
        s_partyState = ReadParty(sceneManager);
        s_partyAt = s_frames;
        s_party.clear();
        if (!s_partyState.valid)
            return;
        for (u32 i = 0; i < s_partyState.count && i < 6; i++)
        {
            const Pk7 &mon = s_partyState.slots[i].mon;
            BagMon m;
            if (mon.form != Pk7Form::Invalid)
            {
                m.name = MonName(mon);
                m.level = mon.level;
                m.hp = mon.hp;
                m.maxHp = mon.maxHp;
                m.status = mon.status;
                m.pokerus = mon.pokerus;
                ApplyMarksTest(m.status, m.pokerus);
                m.egg = mon.isEgg;
                m.gender = mon.gender;
                if (!mon.isEgg) SpeciesTypes(mon.species, mon.altForm, m.types);
                m.icon = UI::Icons::Index(mon.species, mon.altForm, mon.gender < 2 ? mon.gender : 0, mon.isEgg);
                if (mon.heldItem != 0)
                    m.held = NameOr(mon.heldItem);
            }
            else
                m.name = "?";
            s_party.push_back(m);
        }
    }

    static int CountOf(const BagGame &g, u16 item)
    {
        for (const BagItem &i : g.items)
            if (i.id == item)
                return i.count;
        return 0;
    }

    // `say`: the same for Alola Edge / Honeycomb, in the player's language; `ok`: it worked.
    static void SetStatus(const std::string &text, const std::string &say, bool ok, u32 frames = StatusFrames)
    {
        s_status = text;
        s_say = say;
        s_sayOk = ok;
        s_statusUntil = s_frames + frames;
    }

    static const char *FlowName(u8 command)
    {
        switch (command)
        {
        case BagCommand::Use:            return "use";
        case BagCommand::Give:           return "give";
        case BagCommand::FreeSpace:      return "free-space";
        case BagCommand::ReturnToPocket: return "return";
        case BagCommand::On:             return "on";
        case BagCommand::Off:            return "off";
        }
        return "other";
    }

    static std::string MoveNameOr(u16 move)
    {
        return UI::AssetMoveName(move, Utils::Format("move %u", move));
    }

    static BagResult BaseResult(int countAfter)
    {
        BagResult r;
        r.command = s_flow.command;
        r.kind = BagItemKindOf(s_flow.item);
        r.item = NameOr(s_flow.item);
        r.countBefore = s_flow.countBefore;
        r.countAfter = countAfter;
        return r;
    }

    static u32 s_settleUntil = 0;       // after another screen: no result before this frame

    // The flow got back to the list (or to the party pick, after "It won't
    // have any effect"): say what changed.
    static void FinishFlow(u32 sceneManager, std::vector<std::string> &log)
    {
        if (!s_flow.active)
            return;
        s_flow.active = false;
        ReadPartyNow(sceneManager);
        const int countAfter = CountOf(s_game, s_flow.item);
        const std::string item = NameOr(s_flow.item);
        const int slot = s_flow.slot;
        if (slot < 0 || slot >= (int)s_partyState.count || slot >= (int)s_flow.before.count)
        {
            log.push_back(Utils::Format("bag: result %s %s(%u): count %d -> %d, no Pokémon chosen",
                                        FlowName(s_flow.command), item.c_str(), s_flow.item, s_flow.countBefore,
                                        countAfter));
            const std::string text = BagResultText(BaseResult(countAfter));
            bool ok = false;
            const std::string say = BagResultSay(BaseResult(countAfter), ok);
            if (!text.empty())
                SetStatus(text, say, ok);
            return;
        }
        const Pk7 &a = s_flow.before.slots[slot].mon, &b = s_partyState.slots[slot].mon;
        BagResult r = BaseResult(countAfter);
        r.picked = true;
        // An Egg is "Egg", as in the Party and the Summary: an Egg can carry its Pokémon's name, which the
        // message must not tell. The log keeps the name the game has.
        const std::string nickname = MonName(b);
        r.mon = b.isEgg ? std::string(TR("mon.egg", "Egg", "Name shown for an Egg. Max 10")) : nickname;
        r.hpBefore = a.hp;
        r.hpAfter = b.hp;
        r.maxHp = b.maxHp;
        r.levelBefore = a.level;
        r.levelAfter = b.level;
        r.speciesBefore = a.species;
        r.speciesAfter = b.species;
        if (a.species != b.species)
            r.speciesName = SpeciesName(b.species);
        std::string movesA, movesB;
        for (int m = 0; m < 4; m++)
        {
            r.ppBefore += a.pp[m];
            r.ppAfter += b.pp[m];
            movesA += Utils::Format("%s%u", m ? "," : "", a.moves[m]);
            movesB += Utils::Format("%s%u", m ? "," : "", b.moves[m]);
            bool known = b.moves[m] == 0;
            for (int k = 0; k < 4 && !known; k++)
                known = a.moves[k] == b.moves[m];
            if (!known)
                r.learned.push_back(MoveNameOr(b.moves[m]));
        }
        r.heldBefore = a.heldItem ? NameOr(a.heldItem) : "";
        r.heldAfter = b.heldItem ? NameOr(b.heldItem) : "";
        r.holdsItem = b.heldItem == s_flow.item;
        log.push_back(Utils::Format("bag: result %s %s(%u) on slot %d %s: count %d -> %d, hp %u/%u -> %u/%u, held %s -> %s, "
                                    "level %u -> %u, moves %s -> %s, pp %d -> %d",
                                    FlowName(s_flow.command), item.c_str(), s_flow.item, slot + 1, nickname.c_str(),
                                    s_flow.countBefore, countAfter, a.hp, a.maxHp, b.hp, b.maxHp,
                                    r.heldBefore.empty() ? "-" : r.heldBefore.c_str(),
                                    r.heldAfter.empty() ? "-" : r.heldAfter.c_str(), a.level, b.level, movesA.c_str(),
                                    movesB.c_str(), r.ppBefore, r.ppAfter));
        bool ok = false;
        const std::string say = BagResultSay(r, ok);
        SetStatus(BagResultText(r), say, ok);
    }

    // --- OSD callback ---

    static UI::Layer s_layer;
    static const char *const Owner = "bag";    // of the shared screen buffer

    static float Since(u64 ms, u64 now) { return ms != 0 && now >= ms ? (float)(now - ms) / 1000.f : 100.f; }
    static BagClock StyledClock(u64 now)
    {
        BagClock c;
        c.rest = MenuRestNow();
        c.still = UI::StyleD::CurrentMotion() != UI::Entrance::Motion::Full;
        c.shown = Since(s_times.enter, now);
        c.cursor.t = Pressed(Since(s_times.cursor, now));
        c.cursor.from = s_cursorFrom;
        c.menu.t = Pressed(Since(s_times.menu, now));
        c.menu.from = s_menuFrom;
        c.pick.t = Pressed(Since(s_times.pick, now));
        c.pick.from = s_pickFrom;
        c.out = Since(s_times.out, now);
        c.in = Since(s_times.in, now);
        c.dir = s_dirShown;
        c.asked = Pressed(Since(s_times.asked, now));
        c.hp = Since(s_times.hp, now);
        std::copy(s_hpFrom, s_hpFrom + 6, c.hpFrom);
        c.say = Since(s_times.say, now);
        c.card = Since(s_times.card, now);
        return c;
    }

    static bool BagOnScreen(const Screen &screen)
    {
        if (!screen.IsTop)
            return false;
        if (!s_shown)
        {
            s_layer.Hide();
            UI::ScreenBuffer::GiveBack(Owner);
            return false;
        }
        bool fresh = false;
        u8 *const pixels = UI::ScreenBuffer::Borrow(Owner, fresh);
        if (pixels == nullptr)
        {
            s_layer.Hide();
            return false;   // another screen still has it: next frame
        }
        UiInitFont();
        const UI::Surface fb = SurfaceFromScreen(screen);
        const u32 version = s_viewVersion;
        bool redraw = version != s_drawnVersion;
        if (fresh || !s_layer.Matches(fb))
        {
            if (!s_layer.SetupHiRes(fb, BagArea, BagRadius, UI::MenuSlot, pixels, UI::ScreenBuffer::Bytes))
                return false;
            redraw = true;
        }
        static bool s_moving = false;       // the last drawing wasn't at rest
        // No `redraw` lost: the versions still differ, or `fresh` is kept, until it could be drawn.
        static bool s_missed = false;
        redraw = redraw || s_missed;
        s_missed = redraw;
        if (s_viewLock.TryLock() == 0)
        {
            const bool styled = s_view.look != PartyLook::Current;
            const BagClock clock = styled ? StyledClock(osGetTime()) : BagClock();
            const bool moving = styled && BagStyledMoving(s_view.look, clock);
            if (redraw || moving || (styled && s_moving))
            {
                __sync_synchronize();
                UI::Canvas canvas = s_layer.Begin();
                if (styled) DrawBagStyled(canvas, s_view, clock);
                else DrawBag(canvas, s_view);
                __sync_synchronize();
                s_drawnVersion = version;
                s_moving = moving;
                s_missed = false;
            }
            s_viewLock.Unlock();
        }
        return s_layer.Present(fb);
    }

    void StartBag(void)
    {
        OSD::Run(BagOnScreen);
    }

    // --- Plugin thread ---

    static bool SameMons(const std::vector<BagMon> &a, const std::vector<BagMon> &b)
    {
        if (a.size() != b.size())
            return false;
        for (size_t i = 0; i < a.size(); i++)
            if (a[i].name != b[i].name || a[i].level != b[i].level || a[i].hp != b[i].hp || a[i].maxHp != b[i].maxHp
                || a[i].held != b[i].held || a[i].egg != b[i].egg || a[i].iconReady != b[i].iconReady || a[i].able != b[i].able
                || a[i].showLevel != b[i].showLevel || a[i].status != b[i].status || a[i].icon != b[i].icon
                || a[i].gender != b[i].gender || a[i].types[0] != b[i].types[0])
                return false;
        return true;
    }

    static bool SameItems(const std::vector<BagItem> &a, const std::vector<BagItem> &b)
    {
        if (a.size() != b.size())
            return false;
        for (size_t i = 0; i < a.size(); i++)
            if (a[i].id != b[i].id || a[i].count != b[i].count || a[i].isNew != b[i].isNew || a[i].icon != b[i].icon)
                return false;
        return true;
    }

    // The item menu closing (Cancel, B): the game's menu reads as a column of stale "Use" rows for a
    // moment on its way out (tester video, phone, alpha.8). The list shows meanwhile, until the
    // game is back on it (a second at most).
    static u32 s_menuClosingUntil = 0;
    static void MenuClosing(void) { s_menuClosingUntil = s_frames + 60; }

    // --- Alola Edge / Honeycomb: what only they show ---

    // Amounts and money without signs or leading zeros, grouped as every other number of ours
    // (Lang::Thousands): "x012" -> "12", "$1,800" -> "1,800", French "9 990 000" -> "9 990 000".
    static std::string Digits(const std::string &text)
    {
        std::string digits;
        for (char c : text)
            if (c >= '0' && c <= '9') digits += c;
        while (digits.size() > 1 && digits[0] == '0') digits.erase(0, 1);
        return Lang::Regroup(digits);
    }

    static BagAsk PickAsk(void)
    {
        if (s_flow.active && s_flow.command == BagCommand::Give) return BagAsk::Give;
        return BagItemKindOf(s_flow.active ? s_flow.item : s_game.item) == BagItemKind::Tm ? BagAsk::Teach : BagAsk::Use;
    }

    static void StyledFields(BagView &v)
    {
        const BagView &o = s_view;
        v.look = s_look;
        // From the choice until the game is back: the party keeps the cursor while the item works.
        const bool between = s_game.mode == BagMode::Busy || s_game.mode == BagMode::Message || s_levelCard;
        if (v.mode == BagMode::Menu && !s_sellCounter && !s_levelCard)
            v.ask = !s_game.YesNo() ? BagAsk::Do : s_flow.active && s_flow.command == BagCommand::Give ? BagAsk::Switch : BagAsk::YesNo;
        else if (v.mode == BagMode::Pick || (s_flow.active && s_flow.slot >= 0 && between))
            v.ask = PickAsk();
        v.working = s_flow.active && between;
        if (v.ask == o.ask && v.mode != BagMode::Pick && v.working && o.party.size() == v.party.size())
            for (size_t i = 0; i < v.party.size(); i++)
            {
                v.party[i].able = o.party[i].able;
                v.party[i].showLevel = o.party[i].showLevel;
            }
        if (s_frames < s_statusUntil)
        {
            v.say = s_say;
            v.sayOk = s_sayOk;
        }
        if (s_sellCounter)
        {
            v.sell.on = true;
            if (SellCounterText(v.sell.question, v.sell.amount, v.sell.total))
            {
                v.sell.amount = Digits(v.sell.amount);
                v.sell.total = Digits(v.sell.total);
            }
            else
            {
                v.sell.question.clear(); v.sell.amount.clear(); v.sell.total.clear();
                SellMessage(v.sell.line1, v.sell.line2);
                FieldChoices(v.sell.choices, v.sell.cursor);
                // Between two of the game's messages: the last one stays.
                if (v.sell.line1.empty() && v.sell.choices.empty() && o.sell.on) v.sell = o.sell;
            }
        }
        v.drawn = UI::Design::FontEpoch() * 31u + (UI::GetGameAssets() != nullptr ? 7u : 0u) + (u32)UI::StyleD::CurrentMotion();
    }

    // What changed from `o` to `v` starts its motion. Under s_viewLock.
    static void StartMotion(const BagView &o, const BagView &v)
    {
        if (v.look == PartyLook::Current) return;
        const u64 now = osGetTime();
        const auto picks = [](const BagView &b) { return b.ask == BagAsk::Use || b.ask == BagAsk::Give || b.ask == BagAsk::Teach; };
        const auto asks = [](const BagView &b) { return b.mode == BagMode::Menu && !b.commands.empty(); };
        if (v.turning && !o.turning)
        {
            s_times.out = now;
            s_times.in = 0;
            s_dirShown = s_turnDir;
        }
        else if (!v.turning && (o.turning || s_slideIn))
        {
            s_times.in = now;
            s_times.out = 0;
            s_dirShown = s_turnDir;
        }
        // A cursor glides only within the same list.
        if (v.turning || o.turning || o.tab != v.tab || o.items.size() != v.items.size()) s_times.cursor = 0;
        else if (o.cursor != v.cursor) { s_times.cursor = now; s_cursorFrom = o.cursor; }
        if (asks(v) && (!asks(o) || o.commands != v.commands)) { s_times.asked = now; s_times.menu = 0; }
        else if (asks(v) && o.menuCursor != v.menuCursor) { s_times.menu = now; s_menuFrom = o.menuCursor; }
        if (!picks(v) || !picks(o)) s_times.pick = 0;
        else if (o.partyCursor != v.partyCursor) { s_times.pick = now; s_pickFrom = o.partyCursor; }
        bool same = o.party.size() == v.party.size(), hp = false;
        for (size_t i = 0; same && i < v.party.size() && i < 6; i++)
        {
            same = o.party[i].name == v.party[i].name && o.party[i].maxHp == v.party[i].maxHp;
            hp = hp || o.party[i].hp != v.party[i].hp;
        }
        if (!same) s_times.hp = 0;
        else if (hp)
        {
            s_times.hp = now;
            for (size_t i = 0; i < v.party.size() && i < 6; i++) s_hpFrom[i] = o.party[i].hp;
        }
        if (v.say != o.say) s_times.say = v.say.empty() ? 0 : now;
        if ((v.card.on && !o.card.on) || (v.sell.on && !o.sell.on)) s_times.card = now;
    }

    static BagExtra s_extra;                // decided again each time the Bag comes up
    static void Publish(void)
    {
        BagView v;
        v.mode = s_game.mode;
        if (s_game.mode != BagMode::Menu || s_frames >= s_menuClosingUntil)
            s_menuClosingUntil = 0;
        else if (!s_game.YesNo())
            v.mode = BagMode::List;
        v.tabs = s_game.tabs;
        // A pocket change: its tab at once, and rows (BagTurn) until the game has listed it. The rows'
        // pocket is the one they are of, not the game's tab: that turns some time after the press, and
        // the new rows showed with the old pocket's amounts, colour and card line (frame by frame on
        // the device: "Oran Berry / TMs", no amounts) or the other way round ("x1" on Key Items).
        const bool turning = s_turn.Active();
        BagShowPocket(s_turn, s_game, s_cursor, s_top, s_prevTab, v);
        for (const BagItem &i : v.items)
            v.names.push_back(Name(i.id));
        // Icons for the rows on screen (one more loaded each frame until they are all in).
        LoadOneIcon(v.items, v.top, ListRows());
        for (int i = v.top; i < v.top + ListRows() && i < (int)v.items.size(); i++)
            v.items[i].icon = IconFor(v.items[i].id);
        v.commands = s_game.commands;
        v.menuCursor = s_menuCursor;
        if (s_game.YesNo())
            v.menuTitle = s_flow.active && s_flow.command == BagCommand::Give ? TR("bag.ask.switch", "Would you like to switch the two items?", "Bag question, Yes / No: the Pokémon already holds something. Max 46")
                                                                             : Lang::Fill(TR("bag.ask.yes_no", "{item}: Yes or No?", "Bag question whose text is on the game's own screen; {item} an item. Max 34"), { { "item", NameOr(s_game.item) } });
        else if (v.mode == BagMode::Menu)
            v.menuTitle = Lang::Fill(TR("bag.ask.what_with", "What do you want to do with the {item}?", "Question over the item menu; {item} an item. Max 50"), { { "item", NameOr(s_game.item) } });
        if (v.mode == BagMode::Pick)
            v.pickQuestion = s_flow.active && s_flow.command == BagCommand::Give
                             ? TR("bag.pick.give", "Which Pokémon do you want to give it to?", "Bag question while a Pokémon is picked. Max 50") : BagPickQuestion(s_game.item);
        v.assets = Assets();
        if (v.assets != nullptr && !v.turning && v.cursor >= 0 && v.cursor < (int)v.items.size())
            v.description = Description(v.items[v.cursor].id);
        v.party = s_party;
        // Picking: the game's Able / Unable per Pokémon (only for items it checks).
        if (v.mode == BagMode::Pick)
            for (size_t i = 0; i < v.party.size() && i < 6; i++)
            {
                BagAbleLabel((int)i, v.party[i].able, Styled());
                v.party[i].showLevel = v.party[i].able.empty() && BagItemKindOf(s_game.item) == BagItemKind::RareCandy;
            }
        {
            u16 wanted[6] = {};
            bool ready[6] = {};
            for (size_t i = 0; i < v.party.size() && i < 6; i++) wanted[i] = v.party[i].icon;
            std::vector<std::string> ignored;
            UI::Icons::LoadAndCheck(wanted, ready, 6, ignored);
            for (size_t i = 0; i < v.party.size() && i < 6; i++) v.party[i].iconReady = ready[i];
        }
        v.partyCursor = s_pickCursor;
        v.busy = s_driver.Busy() || turning || s_game.mode == BagMode::Message || s_game.mode == BagMode::Busy;
        {
            // A walk to a far row that takes longer than about 0.5 s: the chosen row pulses (a quarter second each half)
            // until it opens or B stops it, so the wait shows where it goes.
            static const u32 WalkShowFrames = 30, PulseFrames = 15;
            static u32 s_walkFrom = 0;
            if (!s_driver.Walking())
                s_walkFrom = 0;
            else if (s_walkFrom == 0)
                s_walkFrom = s_frames;
            const u32 walked = s_walkFrom != 0 ? s_frames - s_walkFrom : 0;
            v.walkPulse = walked >= WalkShowFrames && (walked - WalkShowFrames) / PulseFrames % 2 == 0;
        }
        if (s_levelCard)
            v.card = s_card;
        if (s_frames < s_statusUntil)
            v.status = Lang::Code() == "en" || s_say.empty() ? s_status : s_say;     // s_status is the English one, with more in it
        else if (s_driver.Busy())
            v.status = "...";
        if (Styled())
            StyledFields(v);
        v.extra = Styled() && s_extra.Look(v.tab, v.tab >= 0 && v.items.empty(), (u32)(svcGetSystemTick() >> 4));

        const BagView &o = s_view;
        const bool same = o.mode == v.mode && o.tab == v.tab && o.tabs == v.tabs && o.wantTab == v.wantTab && SameItems(o.items, v.items)
                          && o.names == v.names && o.cursor == v.cursor && o.top == v.top && o.commands == v.commands
                          && o.menuCursor == v.menuCursor && o.menuTitle == v.menuTitle && o.pickQuestion == v.pickQuestion
                          && o.description == v.description && o.assets == v.assets && SameMons(o.party, v.party)
                          && o.partyCursor == v.partyCursor && o.status == v.status && o.busy == v.busy && o.walkPulse == v.walkPulse
                          && o.card == v.card && o.look == v.look && o.ask == v.ask && o.turning == v.turning
                          && o.working == v.working && o.say == v.say && o.sayOk == v.sayOk && o.sell == v.sell && o.extra == v.extra && o.drawn == v.drawn;
        // Not while the callback may still be drawing the last one: try
        // again next frame.
        if (same || s_drawnVersion != s_viewVersion)
            return;
        s_viewLock.Lock();
        StartMotion(s_view, v);
        s_slideIn = false;
        s_view = v;
        s_viewLock.Unlock();
        s_viewVersion = s_viewVersion + 1;
    }

    static u32 RepeatDir(u32 held, u32 pressed)
    {
        const u32 dirs[] = { MoveUp, MoveDown, MoveLeft, MoveRight };
        u32 dir = 0;
        for (u32 d : dirs)
            if (pressed & d)
                dir = d;
        if (dir != 0)
        {
            s_repeatKey = dir;
            s_repeatAt = s_frames + RepeatDelay;
        }
        else if (s_repeatKey != 0 && (held & s_repeatKey) && s_frames >= s_repeatAt)
        {
            dir = s_repeatKey;
            s_repeatAt = s_frames + RepeatEvery;
        }
        else if (!(held & s_repeatKey))
            s_repeatKey = 0;
        return dir;
    }

    static void MoveCursor(int delta, std::vector<std::string> &log)
    {
        const int count = (int)s_game.items.size();
        if (count == 0)
            return;
        s_cursor = BagMoveCursor(s_cursor, delta, count);
        s_top = BagListTop(s_top, s_cursor, count, ListRows());
        log.push_back(Utils::Format("bag: cursor %d %s", s_cursor, NameOr(s_game.items[s_cursor].id).c_str()));
    }

    static void SwitchTab(int delta, std::vector<std::string> &log)
    {
        const int from = s_wantTab >= 0 ? s_wantTab : s_game.tab;
        const int tabs = s_game.tabs > 0 ? s_game.tabs : BagTabCount - 1;
        int to = ((from + delta) % tabs + tabs) % tabs;
        // L and R step over a pocket the game doesn't have: Rotom Powers early in the story, where L on the first pocket
        // did nothing (found by our test robot, 23 Dec).
        if (delta == 1 || delta == -1)
            for (int i = 0; i < tabs && (s_noTabs >> to & 1) != 0; i++) to = ((to + delta) % tabs + tabs) % tabs;
        if (to == from) return;
        s_tabByKey = delta == 1 || delta == -1;
        s_wantTab = to;
        s_turnDir = delta < 0 ? -1 : 1;
        s_driver.Tab(to);
        // The game's list is empty while it builds the new one (~0.4 s): until then the new pocket's
        // rows from MyItem, also on its first visit (on the device every pocket listed as in MyItem the
        // first time); corrected if the game's list comes out otherwise (CheckRows), and then not shown
        // early again. Else (the Free Space, a slot in it, no MyItem) the rows shown now, which leave
        // (BagView::turning) while the new pocket's name and icon show at once.
        if (s_turn.Active())
            s_turn.Begin(to, BagTabPocket(to), s_turn.Rows(), s_turn.RowsTab(), s_turn.Cursor(), s_turn.Top(), s_frames);
        else
            s_turn.Begin(to, BagTabPocket(to), s_game.items, s_game.tab, s_cursor, s_top, s_frames);
        std::vector<BagItem> rows;
        if (!(s_rowsBad >> to & 1) && BagPocketRows(to, s_pockets, GameMemory(), s_copy.slots, rows))
        {
            s_turn.Predict(rows, s_tabIndex[to], ListRows());
            s_slideIn = true;
        }
        log.push_back(std::string("bag: pocket -> ") + BagTabAt(to).name + (s_turn.Predicted() ? Utils::Format(" (%u rows from MyItem)", (unsigned)rows.size()) : ""));
    }

    // The game's list for the new pocket is in (BagTurn::In; the HD Bag shows it from this frame on): did
    // it come out as the rows SwitchTab showed from MyItem (BagPocketRows, as then: MyItem doesn't change
    // during a pocket change)? Only a list with items says anything (an empty one may still be building).
    static void CheckRows(std::vector<std::string> &log)
    {
        const int tab = s_game.tab;
        if (tab < 0 || tab >= BagTabCount || s_game.items.empty() || (s_rowsBad >> tab & 1))
            return;
        std::vector<BagItem> rows;
        if (!BagPocketRows(tab, s_pockets, GameMemory(), s_copy.slots, rows))
            return;
        if (BagSameRowItems(rows, s_game.items))
        {
            if (!(s_rowsSeen >> tab & 1))
                log.push_back(std::string("bag: pocket ") + BagTabAt(tab).name + " lists as in MyItem");
            s_rowsSeen |= 1u << tab;
        }
        else
        {
            s_rowsBad |= 1u << tab;
            s_slideIn = true;       // the right rows come in, so the change is seen
            log.push_back(Utils::Format("bag: pocket %s lists otherwise than MyItem (game %u items, MyItem %u): the rows from MyItem "
                                        "corrected to the game's; from now on its old rows leave while it loads",
                                        BagTabAt(tab).name, (unsigned)s_game.items.size(), (unsigned)rows.size()));
        }
    }

    static void ChooseEntry(u32 sceneManager, std::vector<std::string> &log)
    {
        if (s_menuCursor < 0 || s_menuCursor >= (int)s_game.commands.size())
            return;
        const u8 command = s_game.commands[s_menuCursor];
        if (!BagEntryEnabled(s_game.commands, s_menuCursor))
        {
            SetStatus(std::string(BagCommandLabel(command)) + ": use the bottom screen (L+R)", BagUnreadSay(command), false, 180);
            log.push_back(std::string("bag: ") + BagCommandLabel(command) + " is not native");
            return;
        }
        if (command != BagCommand::Cancel)
        {
            s_flow = Flow();
            s_flow.active = true;
            s_flow.command = command;
            s_flow.item = s_game.item;
            s_flow.countBefore = CountOf(s_game, s_game.item);
            ReadPartyNow(sceneManager);
            s_flow.before = s_partyState;
        }
        else
        {
            s_flow.active = false;
            MenuClosing();
        }
        log.push_back(Utils::Format("bag: choose %s (%s, %s)", BagCommandLabel(command), NameOr(s_game.item).c_str(),
                                    BagItemKindName(BagItemKindOf(s_game.item))));
        s_driver.Choose(s_menuCursor);
    }

    // A or B pressed while a follow step ran (the action layer has the keys then, so HandleInput
    // doesn't run): kept and acted on once it ends. They were lost, so A after scrolling far down a
    // pocket opened nothing on the Thor (its steps run longer than the Mac's).
    static u32 s_pressedDuringFollow = 0;

    // Stars Deluxe: B or Back while the driver walks the game's cursor to a far row (Open, BagDriver::Walking) stops the
    // walk there. On the device a row at the far end of a pocket of 100 TMs took 25 s, B did nothing meanwhile and the item
    // menu opened anyway. Now nothing opens, the HD cursor goes to where the game's cursor is, and the B is used
    // up: the next one closes the Bag. A press under way still lands; WalkStopped then follows the game's cursor until it
    // has settled.
    static const u32 WalkSettleFrames = 12;
    static int s_walkIndex = -1;            // the game's cursor last taken
    static u32 s_walkUntil = 0;             // until then the HD cursor takes the game's; 0 not after a stopped walk
    static bool StopWalk(std::vector<std::string> &log)
    {
        if (!s_driver.StopWalk(log))
            return false;
        const int n = (int)s_game.items.size(), at = s_game.Index();
        if (at >= 0 && at < n)
            s_cursor = at;
        s_top = BagListTop(s_top, s_cursor, n, ListRows());
        s_walkIndex = s_cursor;
        s_walkUntil = s_frames + WalkSettleFrames;
        return true;
    }
    // Once a frame (FollowGame): after a stopped walk, the game's cursor where the last press took it.
    static void WalkStopped(bool actionRunning, std::vector<std::string> &log)
    {
        if (s_walkUntil == 0)
            return;
        if (actionRunning)
            s_walkUntil = s_frames + WalkSettleFrames;
        const int n = (int)s_game.items.size(), at = s_game.Index();
        if (s_game.mode == BagMode::List && at >= 0 && at < n && at != s_walkIndex)
        {
            s_walkIndex = s_cursor = at;
            s_top = BagListTop(s_top, s_cursor, n, ListRows());
            log.push_back(Utils::Format("bag: cursor %d, where the stopped walk left the game's", s_cursor));
        }
        if (s_frames >= s_walkUntil)
            s_walkUntil = 0;
    }

    // Stars Deluxe: B while Open's row tap runs and the item menu comes up (BagDriver::Opening, the last ~10 frames of a walk)
    // was lost, and the menu opened anyway. It is kept: once the menu is read, the game's B closes it again (one press,
    // BagDriver::Cancel once), nothing else happens and the HD cursor stays on the row. Dropped if the menu isn't read within
    // LateBFrames or the game shows anything else, so it never lands late on another screen.
    static const u32 LateBFrames = 60;
    static u32 s_lateBUntil = 0;            // kept until then; 0 none
    static bool LateBWaiting(void) { return s_lateBUntil != 0 && s_frames < s_lateBUntil; }
    static void LateB(std::vector<std::string> &log)
    {
        if (s_lateBUntil != 0)
            return;
        s_lateBUntil = s_frames + LateBFrames;
        log.push_back("bag: B while the item menu opens, kept: the menu closes again once it is read");
    }
    // HandleInput with the driver idle: true while the kept B waits for the menu's entries (nothing else is taken meanwhile)
    // and when it is sent.
    static bool LateBStep(std::vector<std::string> &log)
    {
        if (s_lateBUntil == 0)
            return false;
        const bool elsewhere = (s_game.mode != BagMode::Menu && s_game.mode != BagMode::Busy) || s_game.YesNo();
        if (!LateBWaiting() || elsewhere)
        {
            s_lateBUntil = 0;
            log.push_back(std::string("bag: the B kept for the item menu dropped: ") + (elsewhere ? "no item menu" : "it didn't come in time"));
            return false;
        }
        if (s_game.mode != BagMode::Menu || s_game.commands.empty())
            return true;
        s_lateBUntil = 0;
        log.push_back("bag: the kept B closes the item menu");
        s_flow.active = false;
        MenuClosing();
        s_driver.Cancel(true);
        return true;
    }

    // Taps on the HD Bag (phones, Mac; host flag 8). The list: a tap picks the row, a tap on the
    // row already picked opens it (as A); the pocket tab's halves turn the pocket (as L / R).
    // The item menu and the party plates (using an item): a tap chooses (as A). Touch is hidden
    // from the game while in the Bag (its own Bag is under ours).
    static bool s_takesTaps = false;
    bool BagTakesTaps(void) { return s_takesTaps; }
    static BagHit HitAt(float fx, float fy)
    {
        if (Styled())
            // Only what the drawing shows and the game waits for.
            return s_view.look == s_look && (s_view.mode == s_game.mode || s_view.card.on || s_view.sell.on)
                   ? BagStyledHitTest(s_view, (int)fx, (int)fy) : BagHit();
        return BagHitTest((int)fx, (int)fy, s_game.mode, (int)s_game.commands.size(),
                          s_party.empty() ? 6 : (int)s_party.size(), s_game.tabs > 0 ? s_game.tabs : BagTabCount - 1);
    }
    // A finger on the Bag: its tap counts when it is lifted, a drag scrolls the list and chooses nothing
    // (ListDrag.hpp). Read every frame, also while the action layer scrolls the game's list after ours.
    static ListDrag s_drag;
    static BagHit s_tap;                    // for HandleInput
    // The second tap of a double tap is not for what the first one opened: Use, twice, was Use and then the Pokémon that came up
    // under the finger, and the Potion was gone.
    static TapGuard s_guard;
    static bool s_late = false;             // the finger that is down landed too soon for this
    static u32 s_askedDown = 0;             // what was asked when it landed: if the game asks something else before it is lifted, the
                                            // tap was for the old question (Use, and the second tap lifted on the Yes that came up)
    static void FollowFinger(bool take, std::vector<std::string> &log)
    {
        u32 tx = 0, ty = 0;
        const bool touching = CaptureRealTouch(tx, ty);
        float fx, fy;
        TouchToLayer(tx, ty, fx, fy);
        const u32 list = (u32)s_game.mode | (u32)(s_game.tab + 1) << 4 | (u32)(s_wantTab + 1) << 8 | (u32)s_game.items.size() << 12;
        const ListDrag::Touch t = s_drag.Step(take && s_takesTaps && !InputModalBlocks(), touching, fx, fy, list, (u32)s_cursor | (u32)s_top << 16);
        u32 asked = (u32)s_game.mode + 1;
        if (s_game.mode == BagMode::Menu)
            for (u8 c : s_game.commands) asked = asked * 31 + c + 1;
        if (!take)
        {
            s_tap = BagHit();
            s_guard.Forget();
        }
        const bool settled = take && s_guard.Settled(asked, (u32)osGetTime());
        if (t.began)
        {
            s_tap = BagHit();
            s_late = !settled;
            s_askedDown = asked;
            const BagHit::Kind on = s_game.mode == BagMode::List ? HitAt(fx, fy).kind : BagHit::Menu;
            if (on == BagHit::None || on == BagHit::Row) s_drag.Rows(Styled() ? BagStyledPitch() : (float)UI::Theme::RowPitch);
        }
        if (t.rows != 0 && (s_driver.Busy() || s_turn.Active() || !DragList(s_top, s_cursor, t.rows, (int)s_game.items.size(), ListRows())))
            s_drag.AtEnd();
        if (!t.tap || s_late || asked != s_askedDown || (s_driver.Busy() && !s_driver.Walking()) || s_turn.Active())
            return;
        s_tap = HitAt(t.x, t.y);
        if (s_driver.Walking() && s_tap.kind != BagHit::PromptB)
            s_tap = BagHit();       // only Back, to stop the walk (HandleInput)
        if (s_tap.kind == BagHit::None)
            return;
        log.push_back(Utils::Format("bag: tap kind %d index %d", (int)s_tap.kind, s_tap.index));
        if (!t.sure && s_tap.kind != BagHit::Row && s_tap.kind != BagHit::PromptB) s_tap = BagHit();
        if (s_tap.kind != BagHit::Row)
            return;
        // The row under the finger now: the list can move before HandleInput's turn.
        const int idx = s_top + s_tap.index;
        s_tap = BagHit();
        if (idx >= (int)s_game.items.size()) return;
        if (idx != s_cursor) MoveCursor(idx - s_cursor, log);
        else if (t.sure) s_tap.kind = BagHit::PromptA;
    }

    // The level-up and sell cards: the game has the buttons, so a tap becomes its keys. An answer
    // moves the game's cursor there first and is confirmed only once it stands on it (AnswerTap).
    static void CardTaps(bool card, std::vector<std::string> &log)
    {
        static AnswerTap s_answer;
        static std::string s_asked;         // the question the tap was for
        static u32 s_wait = 0;
        static bool s_was = false;
        u32 tx = 0, ty = 0;
        const bool touching = CaptureRealTouch(tx, ty), began = touching && !s_was && s_takesTaps;
        s_was = touching;
        float fx, fy;
        TouchToLayer(tx, ty, fx, fy);
        const BagHit hit = card && began ? HitAt(fx, fy) : BagHit();
        static TapGuard s_cardGuard;        // the A that takes the amount must not say Yes to the price
        if (!card) { s_answer.Cancel(); s_wait = 0; s_cardGuard.Forget(); return; }
        u32 step = s_view.card.on ? 1 : s_view.sell.amount.empty() ? 2 : 3;
        for (const std::string &l : s_view.card.on ? s_view.card.choices : s_view.sell.choices) step = TapGuard::Of(l, step);
        const bool settled = s_cardGuard.Settled(step, (u32)osGetTime());
        if (s_answer.Active())
        {
            std::vector<std::string> labels;
            int cursor = -1;
            std::string asked;
            if (FieldChoices(labels, cursor))
                for (const std::string &l : labels) asked += l + "\n";
            PressAnswer(s_answer.Step(!asked.empty() && asked == s_asked, cursor, (int)labels.size()));
            return;
        }
        if (s_wait > 0) { s_wait--; return; }
        if (hit.kind == BagHit::None || !settled)
            return;
        log.push_back(Utils::Format("bag: card tap kind %d index %d", (int)hit.kind, hit.index));
        if (hit.kind == BagHit::PromptA) ButtonsPress(Key::A, 3);
        else if (hit.kind == BagHit::PromptB) ButtonsPress(Key::B, 3);
        else if (hit.kind == BagHit::More) ButtonsPress(Key::DPadUp, 3);
        else if (hit.kind == BagHit::Less) ButtonsPress(Key::DPadDown, 3);
        else if (hit.kind == BagHit::Choice)
        {
            const std::vector<std::string> &labels = s_view.card.on ? s_view.card.choices : s_view.sell.choices;
            s_asked.clear();
            for (const std::string &l : labels) s_asked += l + "\n";
            s_answer.Start(hit.index, true);
            return;
        }
        // A and B once, until the game has answered. The amount may go on.
        s_wait = hit.kind == BagHit::PromptA || hit.kind == BagHit::PromptB ? 30 : 6;
    }

    static void HandleInput(u32 sceneManager, std::vector<std::string> &log)
    {
        const u32 held = CaptureRealHeld();
        u32 pressed = CaptureRealPressed() | s_pressedDuringFollow;
        const BagHit hit = s_tap;
        s_tap = BagHit();
        if (hit.kind != BagHit::None && !s_driver.Busy() && !s_turn.Active())
        {
            if (hit.kind == BagHit::TabLeft) pressed |= Key::L;
            else if (hit.kind == BagHit::TabRight) pressed |= Key::R;
            else if (hit.kind == BagHit::PromptA) pressed |= Key::A;
            else if (hit.kind == BagHit::PromptB) pressed |= Key::B;
            else if (hit.kind == BagHit::Pocket && s_game.mode == BagMode::List)
            {
                const int from = s_wantTab >= 0 ? s_wantTab : s_game.tab;
                if (hit.index != from)
                    SwitchTab(hit.index - from, log);
            }
            else if (hit.kind == BagHit::Menu)
            {
                s_menuCursor = hit.index;
                pressed |= Key::A;
            }
            else if (hit.kind == BagHit::Plate)
            {
                s_pickCursor = hit.index;
                pressed |= Key::A;
            }
        }
        if (s_pressedDuringFollow != 0)
            log.push_back(Utils::Format("bag: %s pressed during a follow step, acted on now",
                                        (s_pressedDuringFollow & Key::A) ? "A" : "B"));
        s_pressedDuringFollow = 0;
        const u32 dir = RepeatDir(held, pressed);
        // Stars Deluxe: Left / Right (L / R) while a pocket loads, from the press until the game lists
        // the new pocket (BagTurn), was lost: the driver was busy, then the game's list still empty.
        // One is held and sent once the game is ready, if within about a second. Nothing else is
        // taken meanwhile (the rows shown may not be the game's yet).
        const int turnKey = dir == MoveLeft || (pressed & Key::L) ? -1 : dir == MoveRight || (pressed & Key::R) ? 1 : 0;
        if (s_turn.Active() || s_driver.Goal() == BagGoal::Tab)
        {
            if (turnKey != 0 && s_turn.Hold(turnKey, s_frames))
                log.push_back(std::string("bag: ") + (turnKey < 0 ? "left" : "right") + " held until the pocket is in");
            return;
        }
        const int again = s_turn.Release(!s_driver.Busy() && s_game.mode == BagMode::List, s_frames);
        if (again != 0)
        {
            log.push_back(std::string("bag: held ") + (again < 0 ? "left" : "right") + " sent");
            SwitchTab(again, log);
            if (turnKey != 0) s_turn.Hold(turnKey, s_frames);
            return;
        }
        if (s_driver.Walking())
        {
            if ((pressed & Key::B) || hit.kind == BagHit::PromptB)
                StopWalk(log);
            return;
        }
        if (s_driver.Opening())
        {
            if (pressed & Key::B)
                LateB(log);
            return;
        }
        if (s_driver.Busy() || LateBStep(log))
            return;
        if (pressed != 0 && s_frames < s_statusUntil)
            s_statusUntil = 0;

        switch (s_game.mode)
        {
        case BagMode::List:
            if (dir == MoveUp)
                MoveCursor(-1, log);
            else if (dir == MoveDown)
                MoveCursor(1, log);
            else if (dir == MoveLeft || (pressed & Key::L))
                SwitchTab(-1, log);
            else if (dir == MoveRight || (pressed & Key::R))
                SwitchTab(1, log);
            else if ((pressed & Key::A) && s_cursor < (int)s_game.items.size())
            {
                log.push_back(Utils::Format("bag: open %d %s", s_cursor, NameOr(s_game.items[s_cursor].id).c_str()));
                s_driver.Open(s_cursor, s_game.items[s_cursor].id);
            }
            else if (pressed & Key::B)
            {
                log.push_back("bag: close");
                s_driver.Close();
            }
            break;

        case BagMode::Menu:
        {
            const int n = (int)s_game.commands.size();
            if (n > 0 && (dir == MoveUp || dir == MoveDown))
            {
                s_menuCursor = (s_menuCursor + (dir == MoveUp ? n - 1 : 1)) % n;
                log.push_back(std::string("bag: menu cursor ") + BagCommandLabel(s_game.commands[s_menuCursor]));
            }
            else if (pressed & Key::A)
            {
                if (s_game.YesNo())
                {
                    log.push_back(std::string("bag: answer ") + (s_menuCursor == 0 ? "yes" : "no"));
                    s_driver.Answer(s_menuCursor == 0);
                }
                else
                    ChooseEntry(sceneManager, log);
            }
            else if (pressed & Key::B)
            {
                if (s_game.YesNo())
                {
                    log.push_back("bag: answer no");
                    s_driver.Answer(false);
                }
                else
                {
                    log.push_back("bag: back to the list");
                    s_flow.active = false;
                    MenuClosing();
                    s_driver.Cancel();
                }
            }
            break;
        }

        case BagMode::Pick:
        {
            const int n = s_party.empty() ? 6 : (int)s_party.size();
            if (dir == MoveUp || dir == MoveDown)
            {
                s_pickCursor = (s_pickCursor + (dir == MoveUp ? n - 1 : 1)) % n;
                log.push_back(Utils::Format("bag: pick cursor %d %s", s_pickCursor + 1,
                                            s_pickCursor < (int)s_party.size() ? s_party[s_pickCursor].name.c_str() : "?"));
            }
            else if (pressed & Key::A)
            {
                const std::string mon = s_pickCursor < (int)s_party.size() ? s_party[s_pickCursor].name : "?";
                log.push_back(Utils::Format("bag: pick slot %d %s", s_pickCursor + 1, mon.c_str()));
                s_flow.slot = s_pickCursor;
                s_pickBefore = ReadParty(sceneManager);
                s_driver.Pick(s_pickCursor);
            }
            else if (pressed & Key::B)
            {
                log.push_back("bag: back to the list");
                s_flow.active = false;
                s_driver.Cancel();
            }
            break;
        }

        default:
            break;
        }
    }

    // Follow what the game shows: new pocket, menu, pick, message.
    static void FollowGame(u32 sceneManager, std::vector<std::string> &log)
    {
        const BagGame &g = s_game;
        // A pocket change: BagTurn has the rows and cursor until the game has listed the new pocket
        // (its list is empty meanwhile: the cursor was taken from that, and the pocket's own lost).
        const bool turning = s_turn.Active();
        if (!turning && g.tab != s_prevTab && g.tab >= 0 && g.mode == BagMode::List && g.scroll >= 0)
        {
            s_prevTab = g.tab;
            s_cursor = g.Index() >= 0 && g.Index() < (int)g.items.size() ? g.Index() : 0;
            s_top = BagListTop(0, s_cursor, (int)g.items.size(), ListRows());
            log.push_back(Utils::Format("bag: pocket %s, %u items, game cursor %d", BagTabAt(g.tab).name,
                                        (unsigned)g.items.size(), g.Index()));
        }
        if (!turning)
        {
            // The game keeps a cursor per pocket: where a predicted pocket's cursor starts (SwitchTab).
            if (g.tab >= 0 && g.tab < BagTabCount && g.tab == s_prevTab && g.mode == BagMode::List && g.Index() >= 0)
                s_tabIndex[g.tab] = g.Index();
            // The list can shrink under the cursor (an item used up).
            if (s_cursor >= (int)g.items.size())
                s_cursor = g.items.empty() ? 0 : (int)g.items.size() - 1;
            s_top = BagListTop(s_top, s_cursor, (int)g.items.size(), ListRows());
        }

        if (g.mode == BagMode::Menu)
        {
            u32 sig = 0x811C9DC5u;
            for (u8 c : g.commands)
                sig = (sig ^ c) * 16777619u;
            sig ^= g.item;
            if (sig != s_menuSignature)
            {
                s_menuSignature = sig;
                s_menuCursor = 0;
                std::string entries;
                for (u8 c : g.commands)
                    entries += std::string(entries.empty() ? "" : ", ") + BagCommandLabel(c);
                log.push_back(Utils::Format("bag: %s %s: %s", g.YesNo() ? "question" : "menu",
                                            NameOr(g.item).c_str(), entries.c_str()));
            }
        }
        else
            s_menuSignature = 0;

        if (g.mode != s_prevMode)
        {
            static const char *const modes[] = { "none", "list", "menu", "pick", "message", "busy" };
            if (g.mode != BagMode::Busy && g.mode != BagMode::Menu)
                log.push_back(std::string("bag: game ") + modes[(int)g.mode]);
            if (g.mode == BagMode::Pick)
            {
                // Back at the pick after a Pokémon was chosen: that one is
                // done, the player may choose another.
                if (s_flow.active && s_flow.slot >= 0)
                {
                    const Flow again = s_flow;
                    FinishFlow(sceneManager, log);
                    s_flow = again;
                    s_flow.slot = -1;
                    s_flow.countBefore = CountOf(g, g.item);
                    s_flow.before = s_partyState;
                }
                ReadPartyNow(sceneManager);
                s_pickCursor = g.partyCursor >= 0 && g.partyCursor < (int)s_party.size() ? g.partyCursor : 0;
            }
            if (g.mode == BagMode::List)
                ReadPartyNow(sceneManager);
            s_prevMode = g.mode;
        }

        // Messages: A through them (the result is read from the game after).
        if (!s_driver.Busy() && g.mode == BagMode::Message)
            s_driver.Advance();
        // Back from the move-learning screen the list shows for a moment before "... forgot ... and
        // learned ...", and the move is only written with that: the result said "did not learn the
        // move" for a learned one (Thor, 21 Dec). So the list has to stay there.
        if (g.mode == BagMode::Message)
            s_settleUntil = 0;
        if (!s_driver.Busy() && g.mode == BagMode::List && s_flow.active && s_frames >= s_settleUntil)
            FinishFlow(sceneManager, log);
        WalkStopped(ActionRunning(), log);
        // Stars Deluxe: keep the game's list scrolled to the HD cursor while the player browses,
        // so A opens the item menu at once (it took 7+ presses, ~1.5-3 s, from far down a pocket).
        if (!turning && !s_driver.Busy() && !s_driver.Following() && g.mode == BagMode::List && !s_flow.active && s_walkUntil == 0
            && !ActionRunning() && g.scroll >= 0 && s_cursor >= 0 && s_cursor < (int)g.items.size()
            && !(s_cursor >= g.scroll && s_cursor < g.scroll + g.visible && s_cursor - g.scroll < 7))
            s_driver.Follow(s_cursor, g.items[s_cursor].id);
    }

    static void RunDriver(u32 sceneManager, std::vector<std::string> &log)
    {
        const bool wasBusy = s_driver.Busy();
        const bool wasTab = s_driver.Goal() == BagGoal::Tab;
        const BagCmd cmd = s_driver.Update(s_game, ActionRunning(), log);
        if (cmd.step != BagStep::None)
        {
            const ActionDef *def = BagAction(cmd);
            if (def == nullptr)
                s_driver.Refused("no action for that step", log);
            else if (!ActionStart(*def, sceneManager, log))
                s_driver.Refused(std::string(def->name) + " refused", log);
        }
        if (wasBusy && !s_driver.Busy())
        {
            // Only a pocket the game never turned to. One that didn't turn in time or while something else ran is there, and L
            // and R stepped over it until the Bag was opened again.
            if (wasTab && s_driver.NoSuchTab() && s_wantTab >= 0 && s_game.mode == BagMode::List)
            {
                s_noTabs |= 1u << s_wantTab;
                log.push_back(std::string("bag: no pocket ") + BagTabAt(s_wantTab).name + " here");
                if (s_tabByKey) SwitchTab(s_turnDir, log);
                if (s_driver.Busy()) return;
            }
            else if (!s_driver.Failure().empty())
            {
                SetStatus("Didn't work (" + s_driver.Failure() + "): use the bottom screen (L+R)", BagFailedSay(), false);
                s_flow.active = false;
            }
            s_wantTab = -1;
        }
    }

    void BagExpectOpen(void)
    {
        s_expectUntil = s_frames + ExpectFrames;
    }

    // The game's TM table (u16 move per TM, TM01 first) in its code (v1.2: 0x5BD98A, found by
    // its first entries: Work Up, Dragon Claw, Psyshock, Calm Mind, Roar). Read once.
    static void LoadTmMoves(std::vector<std::string> &log)
    {
        static bool s_done = false;
        if (s_done) return;
        s_done = true;
        static const u32 TmTable = 0x5BD98A;
        u16 moves[100] = {};
        for (int i = 0; i < 100; i++)
            if (!Process::Read16(TmTable + i * 2, moves[i]))
                return;
        if (moves[0] != 526 || moves[1] != 337 || moves[4] != 46)
        {
            log.push_back("bag: TM table not found; TM rows show no move");
            return;
        }
        UI::SetTmMoves(moves, 100);
        log.push_back("bag: TM table read");
    }

    const UI::Image *BagItemIcon(u16 item)
    {
        return IconFor(item);
    }

    const std::string &BagItemDescription(u16 item)
    {
        // Not before the assets are in: an empty text read then would be kept.
        static const std::string none;
        if (Assets() == nullptr || s_romfs == 0)
            return none;
        return Description(item);
    }

    void BagWantIcons(const u16 *items, int count)
    {
        // The Bag's assets (the RomFS kept open, the icons' index) load the first time
        // anything asks; their log lines are written when the Bag next updates.
        if (s_assetsState.load(std::memory_order_acquire) == 0)
        {
            std::vector<std::string> later;
            AssetsUpdate(true, later);
        }
        LoadOneIconIds(items, count);
    }

    void BagUpdate(u32 sceneManager, const std::string &scene, std::vector<std::string> &log)
    {
        s_frames++;
        LoadTmMoves(log);
        s_look = BagLookFor(GetSettings().uiStyle, UI::Record::HostActive() && UI::Record::HostDrawsSlices());
        // The Party screen's Use item drives the Bag (Restore) itself.
        const bool inBag = scene == SceneBag && !PartyScreenUsingBag();
        s_game = inBag ? ReadBagGame(sceneManager) : BagGame();
        const bool expecting = s_frames < s_expectUntil && !inBag;
        if (inBag)
            s_expectUntil = 0;
        if (!inBag && !expecting)
            s_yield = false;

        // A flow can take the game to another screen (a TM's move-forget
        // screen, an evolution) and back into the Bag; keep it meanwhile.
        // Back in the field, the Bag is closed and the flow is over.
        if (!inBag && !scene.empty() && s_flow.active)
        {
            if (scene == SceneField || scene == SceneBag)
            {
                log.push_back("bag: the Bag closed during " + NameOr(s_flow.item));
                s_flow.active = false;
                s_handedTo.clear();
            }
            else if (s_handedTo.empty())
            {
                s_handedTo = scene;
                log.push_back("bag: handed over to " + scene + " (" + NameOr(s_flow.item) + ")");
            }
        }
        if (!inBag)
            s_aside = false;

        // A screen inside the Bag that the plugin doesn't read: step aside.
        s_busyFrames = inBag && s_game.mode == BagMode::Busy ? s_busyFrames + 1 : 0;
        // Stars Deluxe: a menu with no entries is the game's own screen (selling at a shop: its how-many counter is on the touch
        // screen), so the game's screen takes over; not while the item menu comes up, closes or was just chosen from (BagEmptyMenu).
        static BagEmptyMenu s_emptyMenu;
        const bool emptyRead = inBag && s_game.mode == BagMode::Menu && s_game.commands.empty();
        const bool emptyMenu = s_emptyMenu.Update(emptyRead, s_driver.Goal(), LateBWaiting()) || (s_aside && emptyRead);
        // A Rare Candy: the card comes up as soon as the level goes up (the game then shows its
        // message and stats, Busy, which would otherwise keep the stale list up for 6 s).
        // The game's item menu back (Use / Give ...: commands listed) also ends it: after a
        // candy the game can return there instead of the list, and the card stayed up over it
        // (the next press went to the menu under the card).
        const bool itemMenu = s_game.mode == BagMode::Menu && !s_game.commands.empty();
        if (s_levelCard && (!inBag || !UI::Record::HostActive() || s_game.mode == BagMode::List
                            || s_game.mode == BagMode::Pick || itemMenu || !s_flow.active))
        {
            s_levelCard = false;
            s_card = BagLevelCard();
            log.push_back("bag: level-up card closed");
        }
        if (inBag && s_flow.active && s_flow.slot >= 0 && UI::Record::HostActive()
            && BagItemKindOf(s_flow.item) == BagItemKind::RareCandy
            && (s_game.mode == BagMode::Busy || s_game.mode == BagMode::Message
                || (s_game.mode == BagMode::Menu && s_game.commands.empty()) || s_levelCard)
            && !itemMenu && s_frames % 3 == 0)
        {
            const PartyState now = ReadParty(sceneManager);
            const int slot = s_flow.slot;
            if (now.valid && slot < (int)now.count && slot < (int)s_flow.before.count)
            {
                const Pk7 &b = now.slots[slot].mon;
                const Pk7 &a = s_pickBefore.valid && slot < (int)s_pickBefore.count ? s_pickBefore.slots[slot].mon
                                                                                     : s_flow.before.slots[slot].mon;
                if (b.form != Pk7Form::Invalid && a.form != Pk7Form::Invalid && b.calcValid && b.level > a.level)
                {
                    BagLevelCard card;
                    card.on = true;
                    card.name = MonName(b);
                    card.levelBefore = a.level;
                    card.levelAfter = b.level;
                    std::copy(a.stats, a.stats + 6, card.before);
                    std::copy(b.stats, b.stats + 6, card.after);
                    SellMessage(card.line1, card.line2);
                    FieldChoices(card.choices, card.cursor);
                    if (!s_levelCard)
                        log.push_back(Utils::Format("bag: level-up card: %s Lv. %u -> %u", card.name.c_str(),
                                                    (unsigned)a.level, (unsigned)b.level));
                    else
                        card.presses = s_card.presses;
                    s_levelCard = true;
                    s_card = card;
                }
            }
        }
        // A presses while the card is up (the game has the buttons; they are only counted).
        {
            static bool s_aWas = false;
            const bool aNow = (ButtonsGameHeld() & (u32)Key::A) != 0;
            if (s_levelCard && aNow && !s_aWas)
                s_card.presses++;
            if (!s_levelCard)
                s_card.presses = 0;
            s_aWas = aNow;
        }
        // The sell flow (counter, price question, receipt) latches from the counter until the
        // game is back in its list.
        if (s_sellCounter && (!inBag || !UI::Record::HostActive() || s_game.mode == BagMode::List
                              || s_game.mode == BagMode::Pick))
            s_sellCounter = false;
        // With one of an item there is nothing to count: the game asks its price at once. No flow of
        // ours asks here, so this Yes / No is the shop's, and the card says the game's own words.
        std::string price, rest;
        if (!s_sellCounter && !s_levelCard && s_enabled && !s_yield && inBag && UI::Record::HostActive() && s_game.Valid()
            && s_game.mode == BagMode::Menu && s_game.YesNo() && !s_flow.active && SellMessage(price, rest))
        {
            s_sellCounter = true;
            log.push_back("bag: the shop asks without a counter: " + price);
        }
        const bool aside = s_enabled && !s_yield && inBag && s_game.Valid()
                           && (emptyMenu || s_sellCounter || s_levelCard
                               || BagFollowGame(s_game.mode, s_busyFrames, s_flow.active, s_aside) == BagFollow::Aside);
        // The sell counter with the host drawing: an HD card shows it (ShopScreen.cpp) and the
        // game keeps the buttons (its d-pad changes the amount), so no panel.
        // It stays on through the price question (Yes / No) and the receipt message that follow.
        std::string sellQ, sellN, sellT;
        if (aside && UI::Record::HostActive() && SellCounterText(sellQ, sellN, sellT))
            s_sellCounter = true;
        if (aside != s_aside)
        {
            s_aside = aside;
            if (aside && s_levelCard)
            {
                s_driver.Stop();
                log.push_back("bag: level-up shown in HD; the game takes the buttons");
            }
            else if (aside && s_sellCounter)
            {
                s_driver.Stop();
                log.push_back("bag: sell counter, shown in HD; the game takes the buttons");
            }
            else if (aside)
            {
                s_driver.Stop();
                SetPanelMode(PanelMode::Panel);
                log.push_back("bag: the game shows a screen the native Bag doesn't read (" + NameOr(s_flow.item)
                              + "), the panel takes over -> " + PanelStatus());
            }
            else
                log.push_back(std::string("bag: back from the bottom screen, game ") + (s_game.mode == BagMode::Pick ? "pick" : "list"));
        }

        // The panel: off while the native Bag is (about to be) up. A panel
        // turned on while we hold it off is the player's doing (L+R): step
        // aside. Not on a scene change: AutoPanel then clears its override
        // and picks the scene's mode itself (the panel, for the Bag).
        const bool sceneChanged = scene != s_prevScene;
        s_prevScene = scene;
        // Back into the Bag from a screen it handed over to (a TM's move-forget screen, an
        // evolution): the Bag scene is up some frames before its data reads. The HD Bag stays as
        // it was and the panel stays off meanwhile; the game's stretched original Bag flashed up.
        // The handed-to screen closes into a few frames with no scene before the Bag's scene is
        // back; the panel's default (full) showed the game's own orange Bag there (~0.4 s, seen
        // frame by frame on the Thor after "Don't learn", 28 Nov). That gap is covered too.
        const bool gap = scene.empty() && s_flow.active && !s_handedTo.empty();
        if (sceneChanged && (inBag || gap) && s_flow.active && !s_handedTo.empty())
            s_coverUntil = s_frames + CoverFrames;
        const bool covering = ((inBag && !s_game.Valid()) || gap) && s_frames < s_coverUntil;
        // L+R again while the native Bag is up by hand: back to the HD Bag at once (it stayed on
        // the game's Bag until the Bag closed, and the panel went on to the large view; tester,
        // Windows beta.10: "L+R again doesn't bring it back").
        if (s_yield && inBag && s_game.Valid() && PanelCycles() != s_yieldCycles)
        {
            s_yield = false;
            if (GetPanelMode() != PanelMode::Off)
                SetPanelMode(PanelMode::Off);
            log.push_back("bag: L+R again, the HD Bag is back -> " + PanelStatus());
        }
        bool holdOff = s_enabled && !s_yield && (!s_aside || s_sellCounter || s_levelCard)
                       && ((inBag && s_game.Valid()) || expecting || covering);
        if (holdOff && s_forcedOff && !sceneChanged && GetPanelMode() != PanelMode::Off)
        {
            s_yield = true;
            s_yieldCycles = PanelCycles();
            holdOff = false;
            s_driver.Stop();
            log.push_back("bag: panel turned on by hand, native Bag hidden until the Bag closes");
        }
        if (holdOff)
        {
            if (GetPanelMode() != PanelMode::Off)
            {
                SetPanelMode(PanelMode::Off);
                log.push_back("bag: native Bag up -> " + PanelStatus());
            }
            AutoPanelManualOverride();
            s_forcedOff = true;
        }
        else if (s_forcedOff)
        {
            s_forcedOff = false;
            if (inBag && !s_game.Valid())
                AutoPanelScreenClosed();
            else
                AutoPanelSetEnabled(AutoPanelEnabled());
        }

        // The level-up card sits over the HD Bag, which stays drawn (as it was) but neither
        // follows the game nor takes input meanwhile.
        // Selling in Alola Edge / Honeycomb: its card is drawn over their Bag too (else ShopScreen.cpp's).
        const bool sellCard = Styled() && s_sellCounter;
        const bool shown = s_enabled && !s_yield && (!s_aside || s_levelCard || sellCard) && ((inBag && (s_game.Valid() || covering)) || (gap && covering));
        const bool interactive = shown && !s_levelCard && !sellCard && s_game.Valid();
        if (shown && (!s_shown || s_covered) && s_game.Valid())
        {
            s_covered = false;
            UI::RequestAssets();    // the game's font and cursor (usually loaded at the first field already)
            s_noTabs = 0;
            s_prevTab = -1;
            s_prevMode = BagMode::None;
            s_wantTab = -1;
            s_turn.Reset();
            for (int &i : s_tabIndex) i = -1;
            // Back from another screen or the panel: the flow goes on.
            if (!s_flow.active)
                s_statusUntil = 0;
            else if (!s_handedTo.empty())
            {
                s_settleUntil = s_frames + 45;
                log.push_back("bag: back from " + s_handedTo);
            }
            {
                // It comes in, except when a flow only comes back from the game's own screen.
                s_viewLock.Lock();
                s_times = Times();
                s_times.enter = s_flow.active ? 0 : osGetTime();
                s_viewLock.Unlock();
            }
            s_handedTo.clear();
            s_walkUntil = 0;
            s_lateBUntil = 0;
            s_extra = BagExtra();
            s_repeatKey = 0;
            s_drag.Reset();
            ReadPartyNow(sceneManager);
            log.push_back(Utils::Format("bag: shown (pocket %s, %u items)", s_game.tab >= 0 ? BagTabAt(s_game.tab).name : "?",
                                        (unsigned)s_game.items.size()));
            log.push_back(UI::ScreenBuffer::HeapLog("bag shown"));
        }
        else if (!shown && s_shown)
        {
            s_driver.Stop();
            s_turn.Reset();
            s_lateBUntil = 0;
            log.push_back("bag: hidden");
            log.push_back(UI::ScreenBuffer::HeapLog("bag hidden"));
        }
        if (covering && !s_game.Valid())
        {
            if (!s_shown) s_covered = true;   // entered "shown" properly once the Bag reads
            s_shown = true;     // the last drawn Bag stays up until the game's Bag reads
        }
        else
            s_shown = shown;
        AssetsUpdate(shown, log);

        if (interactive)
        {
            if (s_frames - s_partyAt >= PartyEvery && !s_driver.Busy())
                ReadPartyNow(sceneManager);
            // A pocket change: over once the game has listed the new pocket (then FollowGame takes
            // its cursor as before).
            const BagTurn::Event turn = s_turn.Update(s_game, s_driver.Goal() == BagGoal::Tab, s_frames);
            if (turn == BagTurn::Event::In)
            {
                log.push_back(Utils::Format("bag: pocket %s listed, %u items", BagTabAt(s_game.tab).name, (unsigned)s_game.items.size()));
                CheckRows(log);
            }
            else if (turn == BagTurn::Event::Lost)
                log.push_back("bag: pocket change given up, showing the game's list");
            FollowGame(sceneManager, log);
            RunDriver(sceneManager, log);
        }
        else if (s_turn.Active() || s_turn.Holding())
            s_turn.Reset();

        // The Link Cable's Clamperl question stands over the Bag with a capture of its own, and its
        // end ends the capture: the Bag takes no key meanwhile, nor the press that answered it, and
        // begins its own again after.
        static bool s_asked = false;
        const bool asking = LinkCableAsking(), answered = s_asked && !asking;
        s_asked = asking;
        if (asking || answered)
            s_capturing = false;
        // Input: ours while the Bag shows; the action layer captures
        // everything while it runs and gives ours back afterwards.
        if (interactive && !asking && !answered && ActionRunning() && s_driver.Following())
            s_pressedDuringFollow |= CaptureRealPressed() & (Key::A | Key::B);
        // B while a press of a walk runs: the walk stops (StopWalk; HandleInput does it between the presses).
        if (interactive && !asking && !answered && ActionRunning() && s_driver.Walking() && (CaptureRealPressed() & Key::B))
            StopWalk(log);
        // B while the row tap runs: kept for the item menu (LateB; HandleInput takes it while the menu comes up).
        if (interactive && !asking && !answered && ActionRunning() && s_driver.Opening() && (CaptureRealPressed() & Key::B))
            LateB(log);
        // Left / Right while the tab tap runs (the action layer has the keys): held as in HandleInput.
        if (interactive && !asking && !answered && ActionRunning() && (s_turn.Active() || s_driver.Goal() == BagGoal::Tab))
        {
            const u32 p = CaptureRealPressed();
            const int d = (p & (MoveLeft | Key::L)) ? -1 : (p & (MoveRight | Key::R)) ? 1 : 0;
            if (d != 0 && s_turn.Hold(d, s_frames))
                log.push_back(std::string("bag: ") + (d < 0 ? "left" : "right") + " held until the pocket is in");
        }
        s_takesTaps = interactive && !asking && UI::Record::HostTapsOnPicture();
        CursorHideTouch(32, shown && UI::Record::HostTapsOnPicture());
        FollowFinger(interactive && !asking && !answered, log);
        if (asking || answered) {}
        else if (interactive && !ActionRunning())
        {
            if (!s_capturing)
            {
                InputCaptureBegin(CaptureKeys, true, false);
                s_capturing = true;
            }
            HandleInput(sceneManager, log);
        }
        else if (s_capturing && !interactive && !ActionRunning())
        {
            InputCaptureEnd();
            s_capturing = false;
        }

        if (shown && s_game.Valid())
            Publish();

        const bool cardTaps = Styled() && shown && !interactive && s_game.Valid() && UI::Record::HostTapsOnPicture();
        if (cardTaps)
            s_takesTaps = true;
        CardTaps(cardTaps, log);
    }

    // The sell card is ShopScreen.cpp's to draw.
    bool BagSellCounterActive(void) { return s_sellCounter && !(Styled() && s_shown); }

    bool BagCommandLine(const std::string &args, u32 sceneManager, std::vector<std::string> &log)
    {
        if (args == "on" || args == "off")
        {
            s_enabled = args == "on";
            log.push_back(BagStatus());
        }
        else if (args == "status")
            log.push_back(BagStatus());
        else if (args == "read")
        {
            const BagGame g = ReadBagGame(sceneManager);
            static const char *const modes[] = { "none", "list", "menu", "pick", "message", "busy" };
            std::string out = Utils::Format("bagui: mode %s tab %d items %u visible %d row %d scroll %d index %d item %u party %d commands",
                                            modes[(int)g.mode], g.tab, (unsigned)g.items.size(), g.visible, g.cursorRow,
                                            g.scroll, g.Index(), g.item, g.partyCursor);
            for (u8 c : g.commands)
                out += Utils::Format(" %02X", c);
            for (size_t i = 0; i < g.items.size() && i < 12; i++)
                out += Utils::Format("%s%s x%u", i == 0 ? "\n  " : ", ", NameOr(g.items[i].id).c_str(), g.items[i].count);
            log.push_back(out);
        }
        else if (args.compare(0, 7, "select ") == 0)
        {
            const int index = std::atoi(args.c_str() + 7);
            if (!s_shown || s_driver.Busy() || s_game.mode != BagMode::List)
                log.push_back("bagui: select refused: the native Bag isn't waiting in its list");
            else if (index < 0 || index >= (int)s_game.items.size())
                log.push_back(Utils::Format("bagui: no item %d (%u in this pocket)", index, (unsigned)s_game.items.size()));
            else
            {
                s_cursor = index;
                s_top = BagListTop(s_top, s_cursor, (int)s_game.items.size());
                log.push_back(Utils::Format("bag: cursor %d %s", s_cursor, NameOr(s_game.items[s_cursor].id).c_str()));
                Publish();
            }
        }
        else
            return false;
        return true;
    }

    std::string BagStatus(void)
    {
        static const char *const modes[] = { "none", "list", "menu", "pick", "message", "busy" };
        const BagAssets *assets = Assets();
        return Utils::Format("bagui: %s, %s, game %s, pocket %s, cursor %d, driver %s%s%s%s%s%s%s, icons %d, descriptions read %u, screen buffer %s, ",
                             s_enabled ? "on" : "off", s_shown ? "shown" : "hidden", modes[(int)s_game.mode],
                             s_game.tab >= 0 ? BagTabAt(s_game.tab).name : "-", s_cursor, s_driver.Status().c_str(),
                             s_yield ? ", panel on by hand" : "", s_aside ? ", stepped aside" : "",
                             s_handedTo.empty() ? "" : (", handed over to " + s_handedTo).c_str(),
                             s_flow.active ? (std::string(", ") + FlowName(s_flow.command) + " " + NameOr(s_flow.item)).c_str() : "",
                             s_forcedOff ? ", holding panel off" : "", s_capturing ? ", input captured" : "",
                             assets != nullptr ? assets->PocketCount() : 0,
                             (unsigned)s_descriptions.size(),
                             UI::ScreenBuffer::Holder() != nullptr ? UI::ScreenBuffer::Holder() : "free")
               + UI::ScreenBuffer::HeapStatus();
    }
}
