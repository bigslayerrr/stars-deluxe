// The second tap of a double tap never uses, gives, throws or sells anything. The lines that take the touch are
// the shipped ones, cut out of their screens (cut.py), with a small model of the game behind them. Every place of the picture is tapped
// once and then twice in a row, quickly and less quickly: if the first tap opened something, the second one changes nothing in it. And a
// tap of its own a moment later still counts. TURN: the Bag's pocket change, drawn every frame (see there). An argument runs one part:
// BAG SELL TURN PARTY BATTLE KEYS DRIVER WALK LASTSTEP GRACE.
#include "Buttons.hpp"
#include "Screens/AnswerTap.hpp"
#include "Cursor.hpp"
#include "Panel.hpp"
#include "Screens/BagRead.hpp"
#include "Screens/BagStyled.hpp"
#include "Screens/BattleHud.hpp"
#include "Screens/BattleMenu.hpp"
#include "Screens/BattlePanelStyled.hpp"
#include "Screens/BattleSwitchPrompt.hpp"
#include "Screens/DexStyled.hpp"
#include "Screens/PartyMenu.hpp"
#include "Screens/PartyStyled.hpp"
#include "Screens/PromptTaps.hpp"
#include "Settings.hpp"
#include "UI/Design.hpp"
#include "UI/Record.hpp"
#include "UI/ScreenBuffer.hpp"
#include "UI/Theme.hpp"
#include "Widescreen.hpp"
#if __has_include("Screens/ListDrag.hpp")
#define DRAG 1
#include "Screens/ListDrag.hpp"
#endif

#include <3ds.h>
#include <CTRPluginFramework.hpp>
#include <algorithm>
#include <cmath>
#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <deque>
#include <functional>
#include <map>
#include <random>
#include <string>
#include <vector>

namespace CTRPluginFramework
{
    enum Key : u32
    {
        A = KEY_A, B = KEY_B, Select = KEY_SELECT, Start = KEY_START, DPadRight = KEY_DRIGHT, DPadLeft = KEY_DLEFT,
        DPadUp = KEY_DUP, DPadDown = KEY_DDOWN, R = KEY_R, L = KEY_L, X = KEY_X, Y = KEY_Y,
    };
    namespace Utils
    {
        [[maybe_unused]] static std::string Format(const char *f, ...)
        {
            char s[512]; va_list a; va_start(a, f); std::vsnprintf(s, sizeof(s), f, a); va_end(a);
            return s;
        }
    }
}
using namespace OneScreen;
using CTRPluginFramework::Key;
using CTRPluginFramework::Mutex;
namespace Utils = CTRPluginFramework::Utils;
typedef std::vector<std::string> Log;

static int s_checks = 0, s_fail = 0;
static std::string s_what;
static void Check(bool ok, const std::string &what)
{
    s_checks++;
    if (ok) return;
    if (++s_fail <= 12) std::printf("FAIL %s: %s\n", s_what.c_str(), what.c_str());
}

static bool s_touch = false, s_modal = false;
static float s_fx = 0, s_fy = 0;
static std::vector<u32> s_sent;             // what ButtonsPress gave the game
namespace OneScreen
{
    bool CaptureRealTouch(u32 &x, u32 &y) { x = y = 0; return s_touch && !s_modal; }
    void TouchToLayer(u32, u32, float &x, float &y) { x = s_fx; y = s_fy; }
    void CursorHideTouch(u32, bool) {}
    bool InputModalBlocks(void) { return s_modal; }
    void ButtonsPress(u32 keys, u32) { s_sent.push_back(keys); }
    void PressAnswer(AnswerTap::Press p)
    {
        if (p != AnswerTap::Press::None) ButtonsPress(p == AnswerTap::Press::A ? KEY_A : p == AnswerTap::Press::Up ? KEY_DUP : KEY_DDOWN, AnswerTap::PressFrames);
    }
    PanelMode GetPanelMode(void) { return PanelMode::Off; }
    static std::vector<std::string> s_choices;
    bool FieldChoices(std::vector<std::string> &labels, int &cursor) { labels = s_choices; cursor = 0; return !labels.empty(); }
    bool SellCounterText(std::string &, std::string &, std::string &) { return false; }
    bool SellMessage(std::string &, std::string &) { return false; }
    bool BagSellCounterActive(void) { return false; }
    UI::Surface SurfaceFromScreen(const CTRPluginFramework::Screen &) { return UI::Surface(); }
    namespace UI { namespace ScreenBuffer {
        u8 *Borrow(const char *, bool &) { return nullptr; }
        void GiveBack(const char *) {}
    } }
}


static std::string N(int n) { return std::to_string(n); }
struct Pt { float x, y; };
static const int Gaps[] = { 3, 6, 11, 17 };     // frames between the two taps
static constexpr u32 TouchOn = UI::Record::HostDraws | UI::Record::HostTouchSpansPicture | UI::Record::HostSlices;
// `frame` after the finger is put at (x, y) and lifted, `taps` times.
template <class F> static void Taps(F frame, float x, float y, int taps, int gap)
{
    for (int t = 0; t < taps; t++)
    {
        for (int i = 0; i < 4 + gap; i++) { s_touch = i < 4; s_fx = x; s_fy = y; s_stubMs += 17; frame(); }
    }
}
template <class F> static void Rest(F frame, int n) { s_touch = false; for (int i = 0; i < n; i++) { s_stubMs += 17; frame(); } }

// --- the field Bag ---
namespace bag
{
    static const u32 MoveUp = KEY_DUP, MoveDown = KEY_DDOWN, MoveLeft = KEY_DLEFT, MoveRight = KEY_DRIGHT, RepeatDelay = 15, RepeatEvery = 4;
    static u32 s_repeatKey = 0, s_repeatAt = 0, s_frames = 0, s_statusUntil = 0;
    static BagGame s_game;
    static BagView s_view;
    static PartyLook s_look = PartyLook::Current;
    static bool Styled(void) { return s_look != PartyLook::Current; }
    static int ListRows(void) { return Styled() ? BagStyledRows : BagListRows; }
    static int s_cursor = 0, s_top = 0, s_wantTab = -1, s_turnDir = 1, s_menuCursor = 0, s_pickCursor = 0;
    static u32 s_noTabs = 0;                // Bag.cpp: the pockets the game doesn't have
    static bool s_tabByKey = false;
    static std::vector<BagMon> s_party;
    struct Part { bool active = false; u8 command = 0; u16 item = 0; int countBefore = 0, slot = -1, before = 0; };
    typedef Part Flow;
    static Flow s_flow;
    static int s_partyState = 0, s_pickBefore = 0;
    static int s_chosen = 0;            // everything the driver is told to do
    static int s_in = 0;                // frames until the game is there
    static BagMode s_next = BagMode::List;
    // TURN: behind the driver's Tab the game turns its pocket as it does (GameTab, GameFrame); else nothing turns.
    static bool s_turnGame = false, s_tabGoal = false;
    static void GameTab(int to);
    static struct
    {
        bool Busy(void) { return s_in > 0 || s_tabGoal; }
        BagGoal Goal(void) { return s_tabGoal ? BagGoal::Tab : BagGoal::None; }
        void Tab(int to, bool = false) { s_chosen++; if (s_turnGame) GameTab(to); }
        void Open(int, u16) { s_chosen++; s_next = BagMode::Menu; s_in = 8; }
        void Close(void) { s_chosen++; }
        bool ChoiceChanged(void) const { return false; }
        void Choose(int, u8 = 0, u16 = 0) { s_chosen++; s_next = BagMode::Pick; s_in = 8; }
        void Pick(int, u16 = 0) { s_chosen++; s_next = BagMode::List; s_in = 8; }
        void Answer(bool, u16 = 0) { s_chosen++; }
        void Cancel(bool = false) { s_chosen++; }
        bool Walking(void) { return false; }
        bool Opening(void) { return false; }
        bool StopWalk(Log &) { return false; }
    } s_driver;
    static std::string NameOr(u16 id) { return "Item " + N(id); }
    static std::string BagUnreadSay(u8) { return ""; }
    static void SetStatus(const std::string &, const std::string &, bool, u32) {}
    static int CountOf(const BagGame &, u16) { return 1; }
    static void ReadPartyNow(u32) {}
    static int ReadParty(u32) { return 0; }
    static void MenuClosing(void) {}
    static u32 s_keys = 0;              // TURN: the keys pressed this frame
    static u32 CaptureRealHeld(void) { return 0; }
    static u32 CaptureRealPressed(void) { return s_keys; }
    // The pocket change (Bag.cpp's state for BagList.hpp's BagTurn and BagRead.hpp's rows from MyItem): the real ones. Outside
    // TURN s_pockets stays unread, as before Bag.cpp's first ReadBagGame, so no rows are predicted, and the fake driver's Tab
    // never turns the game's tab, nor has a Tab goal: a turn is Lost on its next Update. TURN reads the pockets from a made-up
    // MyItem (GameMemory), as ReadBagGame does, and the game turns its pocket.
    static BagTurn s_turn;
    static u32 s_rowsSeen = 0, s_rowsBad = 0;
    static int s_tabIndex[BagTabCount] = { -1, -1, -1, -1, -1, -1, -1, -1 };
    static bool s_slideIn = false;
    static BagPocketCopy s_copy;
    static BagPockets s_pockets;
    static const u32 MyItemAt = 0x33011930;
    static u8 s_myItem[BagMyItemSize];
    static bool MyItemCopy(u32 address, void *out, u32 size)
    {
        if (size == 0 || size > BagMyItemSize || address < MyItemAt || address - MyItemAt > BagMyItemSize - size) return false;
        std::memcpy(out, s_myItem + (address - MyItemAt), size);
        return true;
    }
    static u32 MyItemRead32(u32 address) { u32 v = 0; MyItemCopy(address, &v, 4); return v; }
    static BagMemory GameMemory(void) { BagMemory m; m.read32 = MyItemRead32; m.copy = MyItemCopy; return m; }
#include "build/bag_taps.inc"
    // TURN: the game's pocket change. The tab tap lands after its action (10 frames); the game's tab byte turns then
    // with its list empty while it builds the new one (30 frames, ~0.5 s), or (s_tabLate) only with the new list, the
    // old one staying meanwhile. The driver's Tab goal is over 6 frames after the game's tab is the one asked for
    // (BagDriver::SettleFrames), and RunDriver then forgets s_wantTab.
    static bool s_tabLate = false;
    static int s_gameTo = -1, s_gameAt = 0, s_goalTab = -1, s_settle = 0;
    static std::vector<BagItem> s_gameList[BagTabCount];    // each pocket as the game lists it
    static Log s_turnLog;
    static void GameShow(int tab)
    {
        s_game.tab = tab;
        s_game.items = s_gameList[tab];
        s_game.listPocket = s_game.items.empty() ? -1 : BagTabPocket(tab);    // as ReadBagGame finds it (BagListPocket)
        s_game.visible = std::min(7, (int)s_game.items.size());
        s_game.cursorRow = 0;
        s_game.scroll = 0;
    }
    static void GameTab(int to) { s_gameTo = to; s_gameAt = 0; s_goalTab = to; s_tabGoal = true; s_settle = 0; }
    static void GameFrame(void)
    {
        if (s_gameTo >= 0)
        {
            s_gameAt++;
            if (s_gameAt == 10 && !s_tabLate) { s_game.tab = s_gameTo; s_game.items.clear(); s_game.listPocket = -1; }
            if (s_gameAt == 40) { GameShow(s_gameTo); s_gameTo = -1; }
        }
        if (s_tabGoal && s_game.tab == s_goalTab && ++s_settle >= 6) { s_tabGoal = false; s_wantTab = -1; }
    }
    static void Frame(void)
    {
        s_frames++;
        Log here;
        Log &log = s_turnGame ? s_turnLog : here;
        if (s_turnGame) GameFrame();
        if (s_in > 0 && --s_in == 0) s_game.mode = s_next;
        // Bag.cpp's BagUpdate: the pocket change's end, before the finger and the keys.
        if (s_turn.Update(s_game, s_driver.Goal() == BagGoal::Tab, s_frames) == BagTurn::Event::In) CheckRows(log);
        s_top = BagListTop(s_top, s_cursor, (int)s_game.items.size(), ListRows());
        WalkStopped(false, log);            // FollowGame's
        s_takesTaps = true;
        const bool card = s_view.card.on || s_view.sell.on;
        FollowFinger(!card, log);
        if (!card) HandleInput(0, log);
        // Bag.cpp's Publish: the pocket shown (rows, cursor, their pocket, the one turned to).
        BagShowPocket(s_turn, s_game, s_cursor, s_top, -1, s_view);
        s_view.mode = s_game.mode; s_view.look = s_look; s_view.tabs = s_game.tabs; s_view.commands = s_game.commands; s_view.party = s_party;
        if (s_turnGame)
        {
            s_view.names.clear();
            for (const BagItem &i : s_view.items) s_view.names.push_back(NameOr(i.id));
            s_view.busy = s_driver.Busy() || s_turn.Active() || s_game.mode == BagMode::Message || s_game.mode == BagMode::Busy;
        }
        CardTaps(card, log);
    }
    static void Start(PartyLook look, BagMode mode)
    {
        s_look = look; s_game = BagGame(); s_view = BagView(); s_game.mode = mode; s_game.tab = 0; s_game.items.assign(20, BagItem());
        s_game.commands = { BagCommand::Use, BagCommand::Give, BagCommand::Cancel };
        s_cursor = s_top = 0; s_flow = Flow(); s_wantTab = -1; s_in = 0;
        s_party.assign(6, BagMon());
        for (BagMon &m : s_party) { m.name = "Rowlet"; m.hp = m.maxHp = 20; }
        Rest(Frame, 60);
        s_chosen = 0;
    }
    static void Run(void)
    {
        UI::Record::BlockForTest().hostFlags = TouchOn;
        int opened = 0;
        for (PartyLook look : { PartyLook::Current, PartyLook::Edge, PartyLook::Honeycomb })
            for (BagMode mode : { BagMode::List, BagMode::Menu, BagMode::Pick })
                for (int y = 2; y < 240; y += 9)
                    for (int x = 4; x < 400; x += 18)
                    {
                        Start(look, mode);
                        Taps(Frame, (float)x, (float)y, 1, 40);
                        const int once = s_chosen;
                        if (s_game.mode == mode || once != 1) continue;
                        opened++;
                        for (int gap : Gaps)
                        {
                            s_what = "Bag, look " + N((int)look) + ", mode " + N((int)mode) + ", at " + N(x) + "," + N(y) + ", gap " + N(gap);
                            Start(look, mode);
                            Taps(Frame, (float)x, (float)y, 2, gap);
                            Rest(Frame, 40);
                            Check(s_chosen == 1, "chosen " + N(s_chosen) + " times");
                        }
                        // In its own time the next one counts.
                        if (mode == BagMode::Pick) continue;
                        s_what = "Bag, look " + N((int)look) + ", mode " + N((int)mode) + ", at " + N(x) + "," + N(y) + ", two taps";
                        int most = 0;
                        for (int v = 2; v < 240 && most < 2; v += 9) for (int u = 4; u < 400 && most < 2; u += 18)
                        {
                            if ((u + v) % 5) continue;
                            Start(look, mode);
                            Taps(Frame, (float)x, (float)y, 1, 45);
                            Taps(Frame, (float)u, (float)v, 1, 20);
                            most = std::max(most, s_chosen);
                        }
                        Check(most == 2, "the next tap counts nowhere");
                    }
        s_what = "Bag";
        Check(opened > 60, "only " + N(opened) + " places open something");
    }
    // How many? A. The price: Yes or No.
    static void Sell(void)
    {
        UI::Record::BlockForTest().hostFlags = TouchOn;
        int asked = 0;
        for (PartyLook look : { PartyLook::Edge, PartyLook::Honeycomb })
            for (int y = 2; y < 240; y += 5)
                for (int x = 4; x < 400; x += 3)
                {
                    bool there = true;
                    for (int late : { 6, 14, 24 }) if (there)
                        for (int gap : Gaps) if (there)
                            for (int taps : { 1, 2 })
                            {
                                s_what = "Sell, look " + N((int)look) + ", at " + N(x) + "," + N(y) + ", the price after " + N(late) + ", gap " + N(gap);
                                Start(look, BagMode::Menu);
                                s_view.sell = BagSellCard(); s_view.sell.on = true; s_view.sell.question = "How many?"; s_view.sell.amount = "3"; s_view.sell.total = "300";
                                s_choices.clear();
                                Rest(Frame, 40);
                                s_sent.clear();
                                int in = -1, yes = 0;
                                size_t seen = 0;
                                const auto frame = [&] {
                                    Frame();
                                    for (; seen < s_sent.size(); seen++)
                                        if (s_sent[seen] & KEY_A) { if (!s_choices.empty()) yes++; else if (in < 0) in = late; }
                                    if (in > 0 && --in == 0)
                                    {
                                        s_view.sell.amount.clear(); s_view.sell.line1 = "I can pay 300.";
                                        s_choices = s_view.sell.choices = { "Yes", "No" };
                                    }
                                };
                                Taps(frame, (float)x, (float)y, taps, gap);
                                Rest(frame, 60);
                                if (taps == 1 && s_choices.empty()) { there = false; break; }
                                if (taps == 1) asked++;
                                Check(yes == 0, "sold without an answer");
                            }
                }
        s_choices.clear();
        s_what = "Sell";
        Check(asked > 0, "A isn't there");
        s_view = BagView();
    }
}

// WALK: B or Back while the real BagDriver walks the game's cursor to a far row (its Open, press by press) stops the walk:
// nothing opens, no key arrives late, the HD cursor is where the game's cursor is, and the next B closes the Bag. Bag.cpp's
// own lines (bag_taps.inc: HandleInput, FollowFinger, StopWalk, WalkStopped) and the order of its BagUpdate, against a game
// whose list of 100 TMs goes round, with presses that land halfway through their 8-frame action (seen on a device).
namespace walk
{
    static const u32 MoveUp = KEY_DUP, MoveDown = KEY_DDOWN, MoveLeft = KEY_DLEFT, MoveRight = KEY_DRIGHT, RepeatDelay = 15, RepeatEvery = 4;
    static u32 s_repeatKey = 0, s_repeatAt = 0, s_frames = 0, s_statusUntil = 0;
    static BagGame s_game;
    static BagView s_view;
    static PartyLook s_look = PartyLook::Current;
    static bool Styled(void) { return s_look != PartyLook::Current; }
    static int ListRows(void) { return Styled() ? BagStyledRows : BagListRows; }
    static int s_cursor = 0, s_top = 0, s_wantTab = -1, s_turnDir = 1, s_menuCursor = 0, s_pickCursor = 0;
    static u32 s_noTabs = 0;
    static bool s_tabByKey = false;
    static std::vector<BagMon> s_party;
    struct Part { bool active = false; u8 command = 0; u16 item = 0; int countBefore = 0, slot = -1, before = 0; };
    typedef Part Flow;
    static Flow s_flow;
    static int s_partyState = 0, s_pickBefore = 0;
    static BagDriver s_driver;              // the real one
    static std::string NameOr(u16 id) { return "Item " + N(id); }
    static std::string BagUnreadSay(u8) { return ""; }
    static void SetStatus(const std::string &, const std::string &, bool, u32) {}
    static int CountOf(const BagGame &, u16) { return 1; }
    static void ReadPartyNow(u32) {}
    static int ReadParty(u32) { return 0; }
    static void MenuClosing(void) {}
    static u32 s_keys = 0, s_held = 0;      // pressed this frame, held
    static u32 CaptureRealHeld(void) { return s_held; }
    static u32 CaptureRealPressed(void) { return s_keys; }
    static BagTurn s_turn;
    static u32 s_rowsSeen = 0, s_rowsBad = 0;
    static int s_tabIndex[BagTabCount] = { -1, -1, -1, -1, -1, -1, -1, -1 };
    static bool s_slideIn = false;
    static BagPocketCopy s_copy;
    static BagPockets s_pockets;
    static BagMemory GameMemory(void) { return BagMemory(); }
#include "build/bag_taps.inc"
    // The game: its list goes round (docs/BAG.md), its cursor stays on row 3 while the list can scroll, a row tap opens
    // the item's menu, Back closes the Bag. The action layer runs each command of the driver for ActionFrames.
    static const int ActionFrames = 8, Items = 100;
    static int s_running = 0;
    static BagCmd s_cmd;
    static int s_opened = 0, s_closed = 0;
    static std::vector<BagCmd> s_sent;      // every command the driver sent, in order
    static Log s_log;
    // LAST STEP / GRACE: the item menu reads with no entries this many frames while it comes up and on its way out (0: at once,
    // as before); s_foreign: what the row opens never gets entries (the shop's how-many counter). The game's B and Cancel in the
    // menu close it; a menu entry other than Cancel is something used.
    static int s_openEmpty = 0, s_closeEmpty = 0, s_openBusy = 0, s_entriesIn = 0, s_listIn = 0, s_menuIn = 0;
    static bool s_foreign = false;
    static int s_bs = 0, s_cancels = 0, s_used = 0;
    // BagUpdate's BagEmptyMenu: the frame the panel took over (the Bag hidden, the driver stopped), 0 not; the first frame of
    // the empty run then.
    static BagEmptyMenu s_emptyMenu;
    static u32 s_handedAt = 0, s_emptySince = 0;
    static const std::vector<u8> Entries = { BagCommand::Use, BagCommand::Give, BagCommand::Cancel };
    // The item menu up after the row tap (after s_openBusy frames of the game busy, if any).
    static void MenuUp(void)
    {
        s_game.mode = BagMode::Menu;
        s_game.commands.clear();
        if (s_foreign) {}
        else if (s_openEmpty == 0) s_game.commands = Entries;
        else s_entriesIn = s_openEmpty;
    }
    static void Closing(void)
    {
        s_game.commands.clear();
        s_entriesIn = 0;
        if (s_closeEmpty == 0) s_game.mode = BagMode::List;
        else s_listIn = s_closeEmpty;
    }
    static void Move(int delta)
    {
        const int n = (int)s_game.items.size(), at = (s_game.Index() + delta + n) % n;
        s_game.scroll = std::max(0, std::min(at - 3, n - s_game.visible));
        s_game.cursorRow = at - s_game.scroll;
    }
    static void Land(const BagCmd &c)
    {
        if (s_game.mode != BagMode::List) return;
        if (c.step == BagStep::PressUp || c.step == BagStep::PressDown) Move(c.step == BagStep::PressUp ? -1 : 1);
        else if (c.step == BagStep::TapRow && c.arg <= s_game.visible)
        {
            s_game.cursorRow = c.arg - 1;
            s_game.item = s_game.items[s_game.Index()].id;
            if (s_openBusy > 0) { s_game.mode = BagMode::Busy; s_menuIn = s_openBusy; }
            else MenuUp();
            s_opened++;
        }
        else if (c.step == BagStep::TapBack) { s_game = BagGame(); s_closed++; }
    }
    static void LandMenu(const BagCmd &c)
    {
        if (s_game.mode != BagMode::Menu || s_listIn > 0) return;
        if (c.step == BagStep::PressB) { s_bs++; Closing(); }
        else if (c.step == BagStep::TapMenu && !s_game.commands.empty())
        {
            if (c.arg == 1) { s_cancels++; Closing(); }
            else s_used++;
        }
    }
    static void GameFrame(void)
    {
        if (s_menuIn > 0 && --s_menuIn == 0) MenuUp();
        if (s_entriesIn > 0 && --s_entriesIn == 0 && s_game.mode == BagMode::Menu) s_game.commands = Entries;
        if (s_listIn > 0 && --s_listIn == 0) s_game.mode = BagMode::List;
    }
    // One frame of Bag.cpp's BagUpdate while the Bag is up (interactive), in its order.
    static void Frame(void)
    {
        s_frames++;
        Log &log = s_log;
        GameFrame();
        if (s_running > 0 && --s_running == ActionFrames / 2) { if (s_game.mode == BagMode::Menu) LandMenu(s_cmd); else Land(s_cmd); }
        if (!s_game.Valid() || s_handedAt != 0) return;
        // BagUpdate's: the item menu read with no entries long enough is the game's own screen. The panel takes over, the Bag
        // hides (the driver stops, a kept B goes), and nothing of ours runs until the game is back in its list (not here).
        const bool emptyRead = s_game.mode == BagMode::Menu && s_game.commands.empty();
        if (!emptyRead) s_emptySince = 0;
        else if (s_emptySince == 0) s_emptySince = s_frames;
        if (s_emptyMenu.Update(emptyRead, s_driver.Goal(), LateBWaiting()))
        {
            s_handedAt = s_frames;
            s_driver.Stop();
            s_lateBUntil = 0;
            return;
        }
        if (s_turn.Update(s_game, s_driver.Goal() == BagGoal::Tab, s_frames) == BagTurn::Event::In) CheckRows(log);
        // FollowGame's last lines: after a stopped walk, then the quiet follow of the HD cursor.
        WalkStopped(s_running > 0, log);
        const int n = (int)s_game.items.size();
        if (!s_driver.Busy() && !s_driver.Following() && s_game.mode == BagMode::List && !s_flow.active && s_walkUntil == 0
            && s_running == 0 && s_game.scroll >= 0 && s_cursor >= 0 && s_cursor < n
            && !(s_cursor >= s_game.scroll && s_cursor < s_game.scroll + s_game.visible && s_cursor - s_game.scroll < 7))
            s_driver.Follow(s_cursor, s_game.items[s_cursor].id);
        // RunDriver.
        const BagCmd cmd = s_driver.Update(s_game, s_running > 0, log);
        if (cmd.step != BagStep::None) { s_cmd = cmd; s_running = ActionFrames; s_sent.push_back(cmd); }
        // The keys while an action runs, the finger, HandleInput.
        if (s_running > 0 && s_driver.Following()) s_pressedDuringFollow |= CaptureRealPressed() & (KEY_A | KEY_B);
        if (s_running > 0 && s_driver.Walking() && (CaptureRealPressed() & KEY_B)) StopWalk(log);
        if (s_running > 0 && s_driver.Opening() && (CaptureRealPressed() & KEY_B)) LateB(log);
        s_takesTaps = true;
        FollowFinger(true, log);
        if (s_running == 0) HandleInput(0, log);
        CardTaps(false, log);
    }
    static void Step(u32 pressed = 0, u32 held = 0) { s_keys = pressed; s_held = held | pressed; s_touch = false; s_stubMs += 17; Frame(); }
    static void Start(void)
    {
        s_game = BagGame(); s_game.mode = BagMode::List; s_game.tab = 3; s_game.tabs = BagTabCount - 1;
        for (int i = 0; i < Items; i++) s_game.items.push_back(BagItem{ (u16)(328 + i), 1, false });
        s_game.visible = 7; s_game.scroll = 0; s_game.cursorRow = 0;
        s_cursor = s_top = 0; s_flow = Flow(); s_driver = BagDriver(); s_running = 0; s_opened = s_closed = 0; s_sent.clear();
        s_entriesIn = s_listIn = s_menuIn = 0; s_bs = s_cancels = s_used = 0; s_handedAt = s_emptySince = 0; s_emptyMenu = BagEmptyMenu();
        s_party.assign(6, BagMon());
        s_walkUntil = 0; s_lateBUntil = 0; s_repeatKey = 0; s_drag.Reset();     // as Bag.cpp when the Bag comes up
        for (int i = 0; i < 40; i++) Step();
    }
    // Down held until the HD cursor is on row `to` (the quiet follow walks behind it), then A: the driver's Open walks the
    // game's cursor the rest of the way, the far way round being longer.
    static void Choose(int to)
    {
        Step(KEY_DDOWN);
        for (int i = 0; i < 3000 && s_cursor != to; i++) Step(0, KEY_DDOWN);
        Step(KEY_A);
        for (int i = 0; i < 40 && !s_driver.Walking(); i++) Step();
    }
    static void Run(void)
    {
        UI::Record::BlockForTest().hostFlags = TouchOn;
        // Without B the walk is far and opens the item chosen: what B must stop.
        s_what = "walk, no B";
        Start();
        Choose(60);
        Check(s_cursor == 60 && s_driver.Walking(), "not walking to row 60 (HD cursor " + N(s_cursor) + ", game " + N(s_game.Index()) + ")");
        const size_t before = s_sent.size();
        for (int i = 0; i < 2000 && s_driver.Busy(); i++) Step();
        int presses = 0;
        for (size_t i = before; i < s_sent.size(); i++) presses += s_sent[i].step == BagStep::PressDown || s_sent[i].step == BagStep::PressUp;
        Check(presses >= 15, "a walk of only " + N(presses) + " presses");
        Check(s_opened == 1 && s_game.mode == BagMode::Menu && s_game.item == 328 + 60, "it didn't open row 60");
        // Where on the screen Back is.
        float bx = -1, by = -1;
        Start();
        for (int y = 2; y < 240 && bx < 0; y += 2)
            for (int x = 2; x < 400 && bx < 0; x += 2)
                if (HitAt((float)x, (float)y).kind == BagHit::PromptB) { bx = (float)x; by = (float)y; }
        s_what = "walk";
        Check(bx >= 0, "no Back on the screen");
        int stopped = 0;
        for (bool tap : { false, true })
            for (int late = 0; late < 60; late += 3)        // frames into the walk, in and between the presses' actions
            {
                s_what = std::string("walk, ") + (tap ? "Back tapped " : "B ") + N(late) + " frames in";
                Start();
                Choose(60);
                for (int i = 0; i < 30 + late; i++) Step();
                if (!s_driver.Walking()) { Check(false, "the walk was over before B"); continue; }
                const size_t sent = s_sent.size();
                const int game = s_game.Index();
                if (tap) Taps([] { s_keys = 0; s_held = 0; Frame(); }, bx, by, 1, 2);
                else Step(KEY_B);
                // A tap counts a few frames after the lift (ListDrag::LiftFrames) and is taken once the press under way is
                // over (HandleInput runs between the presses).
                for (int i = 0; tap && i < ListDrag::LiftFrames + 2 * ActionFrames && s_driver.Busy(); i++) Step();
                Check(!s_driver.Busy(), "still walking after the B");
                stopped += !s_driver.Busy();
                // A press under way (or sent in the same frame) still lands: one row. Nothing after it.
                for (int i = 0; i < 300; i++) Step();
                Check(s_sent.size() <= sent + 1, N((int)(s_sent.size() - sent)) + " commands after the B");
                for (size_t i = sent; i < s_sent.size(); i++) Check(s_sent[i].step != BagStep::TapRow, "a row tapped after the B");
                Check(s_opened == 0 && s_game.mode == BagMode::List && s_closed == 0, "something opened or closed");
                const int went = s_game.Index() - game;
                Check(went >= -1 && went <= 1, "the game's cursor went on: " + N(game) + " -> " + N(s_game.Index()));
                Check(s_cursor == s_game.Index(), "HD cursor " + N(s_cursor) + ", the game's " + N(s_game.Index()));
                Check(!s_driver.Busy() && !s_driver.Following(), "the driver went on: " + s_driver.Status());
                // The next B closes the Bag.
                Step(KEY_B);
                for (int i = 0; i < 60 && s_game.Valid(); i++) Step();
                Check(s_closed == 1 && s_opened == 0, "the next B didn't close the Bag");
            }
        s_what = "walk";
        Check(stopped == 40, "stopped " + N(stopped) + " of 40");
    }

    // Down to row `to`, A, and the walk until Open has tapped the row (BagDriver::Opening).
    static bool ToTap(int to)
    {
        Start();
        Choose(to);
        for (int i = 0; i < 3000 && s_driver.Busy() && !s_driver.Opening(); i++) Step();
        return s_driver.Opening();
    }
    static std::string Seen(void)
    {
        return "opened " + N(s_opened) + ", game B " + N(s_bs) + ", Cancel tapped " + N(s_cancels) + ", used " + N(s_used) + ", game "
               + N((int)s_game.mode) + ", panel at " + N((int)s_handedAt) + ", driver " + s_driver.Status();
    }
    // The item menu closed once (the game's B or its Cancel), nothing used, back in the list on row 60 with nothing of ours
    // after; the next B closes the Bag.
    static void ClosedOnce(size_t sent)
    {
        Check(s_opened == 1 && s_bs + s_cancels == 1 && s_used == 0, Seen());
        Check(s_game.mode == BagMode::List && s_closed == 0 && s_handedAt == 0, Seen());
        Check(s_sent.size() == sent + 1, N((int)(s_sent.size() - sent)) + " commands after the B");
        Check(s_cursor == 60 && s_game.Index() == 60, "HD cursor " + N(s_cursor) + ", the game's " + N(s_game.Index()));
        Check(!s_driver.Busy() && !s_driver.Following() && !LateBWaiting(), "the driver went on: " + s_driver.Status());
        Step(KEY_B);
        for (int i = 0; i < 60 && s_game.Valid(); i++) Step();
        Check(s_closed == 1 && s_bs + s_cancels == 1, "the next B didn't close the Bag: " + Seen());
    }

    // LAST STEP: B in the walk's last step (while the row tap runs and the item menu comes up) was dropped, and the menu opened
    // anyway (device). Kept now: the menu opens, the game's B closes it once, nothing used, no B late anywhere.
    static void LastStep(void)
    {
        UI::Record::BlockForTest().hostFlags = TouchOn;
        s_foreign = false; s_openBusy = 0;
        int kept = 0;
        for (int openEmpty : { 0, 3, 7 })
            for (int closeEmpty : { 0, 6 })
                for (int late = 0; late < 60; late++)
                {
                    s_openEmpty = openEmpty; s_closeEmpty = closeEmpty;
                    s_what = "last step, menu empty " + N(openEmpty) + " / " + N(closeEmpty) + " frames, B " + N(late) + " frames after the row tap";
                    if (!ToTap(60)) { Check(false, "the row wasn't tapped: " + s_driver.Status()); break; }
                    for (int i = 0; i < late && s_driver.Opening(); i++) Step();
                    if (!s_driver.Opening()) break;         // the menu is read: the player's own B from here (GRACE)
                    const size_t sent = s_sent.size();
                    Step(KEY_B);
                    // Kept, unless Open was done in this very frame (before the keys, as in BagUpdate): then it is the player's
                    // B on the open menu.
                    const bool keptNow = LateBWaiting();
                    kept += keptNow;
                    Check(keptNow || !s_driver.Opening(), "the B wasn't kept");
                    for (int i = 0; i < 300; i++) Step();
                    if (keptNow)
                        Check(s_bs == 1 && s_cancels == 0 && s_sent.back().step == BagStep::PressB, "not closed by the game's B: " + Seen());
                    ClosedOnce(sent);
                }
        s_what = "last step";
        Check(kept >= 6 * 10, "B kept in only " + N(kept) + " cases");
        // Not read in time (the game busy 80 frames after the tap): the B is dropped, the menu stays, and nothing is sent; the
        // player's next B closes it.
        s_what = "last step, the menu late";
        s_openEmpty = s_closeEmpty = 0; s_openBusy = 80;
        if (ToTap(60))
        {
            const size_t sent = s_sent.size();
            Step(); Step(KEY_B);
            Check(LateBWaiting(), "the B wasn't kept");
            for (int i = 0; i < 300; i++) Step();
            Check(s_sent.size() == sent && s_bs == 0 && !LateBWaiting(), "the B came late: " + Seen());
            Check(s_game.mode == BagMode::Menu && !s_game.commands.empty() && s_handedAt == 0, Seen());
            Step(KEY_B);
            for (int i = 0; i < 300; i++) Step();
            Check(s_game.mode == BagMode::List && s_bs + s_cancels == 1 && s_used == 0, "the player's B didn't close it: " + Seen());
        }
        else Check(false, "the row wasn't tapped");
        s_openBusy = 0;
    }

    // GRACE: the item menu read with no entries while it comes up or closes is not the game's own screen: the Bag stays and
    // takes the B (A on a TM, B right after it: the panel showed ~4 frames, 6-9 times in 21 on the device). The shop's counter
    // (a menu that never gets entries) still hands over within BagEmptyMenu's grace.
    static void Grace(void)
    {
        UI::Record::BlockForTest().hostFlags = TouchOn;
        s_foreign = false; s_openBusy = 0;
        // Empty 1-4 frames as it comes up, no B: the menu opens, nothing hides.
        for (int openEmpty = 1; openEmpty <= 4; openEmpty++)
        {
            s_what = "grace, empty " + N(openEmpty) + " frames, no B";
            s_openEmpty = openEmpty; s_closeEmpty = 0;
            if (!ToTap(60)) { Check(false, "the row wasn't tapped"); continue; }
            for (int i = 0; i < 200; i++) Step();
            Check(s_game.mode == BagMode::Menu && s_game.commands == Entries && s_handedAt == 0 && s_bs + s_cancels + s_used == 0, Seen());
            // Open, the driver idle: the menu reads empty 1-4 frames (a read between two of its frames). Nothing hides.
            for (int blink = 1; blink <= 4; blink++)
            {
                s_game.commands.clear();
                for (int i = 0; i < blink; i++) Step();
                s_game.commands = Entries;
                for (int i = 0; i < 20; i++) Step();
                Check(s_handedAt == 0 && s_game.mode == BagMode::Menu, "empty " + N(blink) + " frames in the open menu: " + Seen());
            }
        }
        // A, then B in each frame after the row tap, also once Open is done on the still empty menu (the player's B: the
        // driver's Cancel), and the menu empty on its way out. Closed once, the Bag never hidden.
        int asPlayer = 0;
        for (int openEmpty : { 1, 4, 8, 12 })
            for (int closeEmpty : { 0, 4, 8 })
                for (int late = 0; late < 24; late++)
                {
                    s_openEmpty = openEmpty; s_closeEmpty = closeEmpty;
                    s_what = "grace, menu empty " + N(openEmpty) + " / " + N(closeEmpty) + " frames, B " + N(late) + " frames after the row tap";
                    if (!ToTap(60)) { Check(false, "the row wasn't tapped"); break; }
                    for (int i = 0; i < late; i++) Step();
                    if (s_handedAt != 0) { Check(false, "the panel took over before the B: " + Seen()); continue; }
                    asPlayer += !s_driver.Busy() && s_game.commands.empty();
                    const size_t sent = s_sent.size();
                    Step(KEY_B);
                    for (int i = 0; i < 300; i++) Step();
                    ClosedOnce(sent);
                }
        s_what = "grace";
        Check(asPlayer > 0, "B never taken on the empty menu with the driver idle");
        // The shop's counter: the row opens a menu that never gets entries. Over to the panel within the grace, with or without
        // a B as it comes up; that B never reaches the game.
        s_foreign = true;
        for (int late : { -1, 0, 3, 6 })
        {
            s_what = std::string("grace, the game's own screen, ") + (late < 0 ? "no B" : "B " + N(late) + " frames after the tap");
            if (!ToTap(60)) { Check(false, "the row wasn't tapped"); continue; }
            const size_t sent = s_sent.size();
            for (int i = 0; i < 80 && s_handedAt == 0; i++) Step(i == late ? (u32)KEY_B : 0u);
            Check(s_handedAt != 0 && s_emptySince != 0, "never handed over: " + Seen());
            const u32 took = s_handedAt - s_emptySince + 1;
            Check(took >= BagEmptyMenu::Frames && took <= BagEmptyMenu::Frames + BagEmptyMenu::GraceFrames,
                  "handed over after " + N((int)took) + " frames");
            Check(s_sent.size() == sent && s_bs == 0, "a B reached the game: " + Seen());
        }
        s_foreign = false;
    }
}

struct Op { float x = 0, y = 0, w = 0, h = 0; std::string s; };
static std::vector<Op> Drawn(const std::function<void(UI::Canvas &)> &draw, std::vector<UI::Theme::PromptHit> &hits)
{
    using namespace OneScreen::UI;
    std::vector<Op> out;
    Record::Init();
    static std::vector<u8> pixels(400 * 240 * 3, 0);
    static int owner = 0;
    const int slot = Record::Begin(&owner, Rect{ 0, 0, 400, 240 }, 0);
    Canvas canvas(Surface{ pixels.data(), 3, 400 * 3, PixelFormat::BGR8, 400, 240 });
    canvas.SetRecord(slot);
    Theme::CapturePrompts(&hits);
    draw(canvas);
    Theme::CapturePrompts(nullptr);
    const Record::Slot &rs = Record::BlockForTest().slot[slot];
    const auto fx = [](const u8 *p) { return (float)(int16_t)(p[0] | p[1] << 8) / 8.f; };
    float scale = 1.f, px = 0.f, py = 0.f;
    for (u32 at = 0; at + 4 <= rs.used;)
    {
        const u8 *d = rs.data + at;
        const u32 size = (u32)d[1] * 4;
        if (size < 4 || at + size > rs.used) break;
        if (d[0] == Record::OpScale) { scale = (float)(d[2] | d[3] << 8) / 1000.f; px = fx(d + 4); py = fx(d + 6); }
        const bool text2 = d[0] == Record::OpText2;
        if (d[0] == Record::OpText || text2)
        {
            Op o;
            o.x = px + (fx(d + 4) - px) * scale; o.y = py + (fx(d + 6) - py) * scale;
            o.w = fx(d + 8) * scale; o.h = fx(d + 10) * scale;
            o.s.assign((const char *)d + (text2 ? 24 : 20), d[3]);
            out.push_back(o);
        }
        at += size;
    }
    Record::Hide(&owner);
    return out;
}
// --- the field Bag's pocket change (TURN) ---
// Bag.cpp's own lines (SwitchTab, CheckRows, HandleInput, FollowFinger: bag_taps.inc) and its Publish (BagShowPocket), against a
// made-up MyItem and a game that turns its pocket as the device does, its tab byte at the tap or only with its new list. Every
// frame is drawn in its look, at rest (Reduced) and with the motion as StartMotion runs it: the heading, the selected pocket icon,
// the rows (their icons' colour and amounts) and the item card are of one pocket (frame by frame on the device: Berries' rows
// with "Oran Berry / TMs", no amounts and the TM colour; "x1" on the Key Items; "Berries" over a list of TMs).
namespace bag
{
    struct Seen { std::vector<std::pair<std::string, int>> slices; std::vector<std::string> texts; };
    static Seen Look(const std::function<void(UI::Canvas &)> &draw)
    {
        using namespace OneScreen::UI;
        Seen out;
        Record::Init();
        static std::vector<u8> pixels(400 * 240 * 3, 0);
        static int owner = 0;
        const int slot = Record::Begin(&owner, Rect{ 0, 0, 400, 240 }, 0);
        if (slot < 0) { Check(false, "no record slot"); return out; }
        Canvas canvas(Surface{ pixels.data(), 3, 400 * 3, PixelFormat::BGR8, 400, 240 });
        canvas.SetRecord(slot);
        draw(canvas);
        const Record::Slot &rs = Record::BlockForTest().slot[slot];
        for (u32 at = 0; at + 4 <= rs.used;)
        {
            const u8 *d = rs.data + at;
            const u32 size = (u32)d[1] * 4;
            if (size < 4 || at + size > rs.used) break;
            if (d[0] == Record::OpSlice) out.slices.push_back({ std::string((const char *)d + 20, d[3]), (int)d[2] });
            else if (d[0] == Record::OpText) out.texts.push_back(std::string((const char *)d + 20, d[3]));
            else if (d[0] == Record::OpText2) out.texts.push_back(std::string((const char *)d + 24, d[3]));
            at += size;
        }
        Record::Hide(&owner);
        return out;
    }
    static const char *const Slugs[BagTabCount] = { "rotom", "med", "items", "tms", "berry", "key", "free", "z" };
    static std::vector<BagItem> s_content[BagTabCount];     // what MyItem holds of each pocket, in slot order
    static bool Counted(int tab) { return tab != 3 && tab != 5; }      // TMs and Key Items show no amounts
    static bool Holds(int tab, u16 id)
    {
        if (tab < 0 || tab >= BagTabCount) return false;
        for (const BagItem &i : s_content[tab]) if (i.id == id) return true;
        return false;
    }
    static bool Begins(const std::string &s, const std::string &b) { return s.compare(0, b.size(), b) == 0; }
    static bool Ends(const std::string &s, const std::string &e) { return s.size() >= e.size() && s.compare(s.size() - e.size(), e.size(), e) == 0; }
    static bool Digits(const std::string &s, size_t from) { if (s.size() <= from) return false; for (size_t i = from; i < s.size(); i++) if (s[i] < '0' || s[i] > '9') return false; return true; }
    static std::vector<u16> Ids(const std::vector<BagItem> &items) { std::vector<u16> out; for (const BagItem &i : items) out.push_back(i.id); return out; }
    static bool Logged(const std::string &part) { for (const std::string &l : s_turnLog) if (l.find(part) != std::string::npos) return true; return false; }

    static int s_outAt = -1000, s_inAt = -1000;
    static bool s_wasTurning = false;
    static std::vector<u16> s_drawnIds;     // the items drawn in the last frame, at rest

    static void CheckDrawn(const BagClock &clock, bool motion)
    {
        const BagView v = s_view;
        const Seen d = Look([&](UI::Canvas &c) { if (Styled()) DrawBagStyled(c, v, clock); else DrawBag(c, v); });
        const int heading = v.wantTab >= 0 ? v.wantTab : v.tab, rowsOf = v.turning ? v.tab : heading;
        const std::string at = std::string(motion ? "moving" : "at rest") + ", frame " + N((int)s_frames) + ": ";
        if (heading < 0 || heading >= BagTabCount || rowsOf < 0 || rowsOf >= BagTabCount) { Check(false, at + "no pocket"); return; }
        int rows = 0, sel = 0, selOk = 0, tokens = 0, tokensOk = 0, cards = 0, cardTokens = 0, cardTokensOk = 0;
        for (const auto &sl : d.slices)
        {
            const std::string &n = sl.first;      // also the faintest: what is handed over can be seen
            if (Ends(n, "_on_sel")) { sel++; selOk += n.find(std::string("pocket_") + Slugs[heading] + "_on_sel") != std::string::npos; }
            else if (n == "b_row" || n == "hc_b_row") rows++;
            else if (n == "b_card" || n == "hc_b_card") cards++;
            else if (Begins(n, "b_token_") && Ends(n, "_46")) { tokens++; tokensOk += n == std::string("b_token_") + Slugs[rowsOf] + "_46"; }
            else if (Begins(n, "b_token_") && Ends(n, "_120")) { cardTokens++; cardTokensOk += n == std::string("b_token_") + Slugs[rowsOf] + "_120"; }
        }
        const std::string label = BagTabLabel(heading), labelOf = BagTabLabel(rowsOf);
        int times = 0, counts = 0, inBag = 0, labels = 0, labelsOf = 0, names = 0, namesOk = 0;
        std::vector<u16> ids;
        for (size_t i = 0; i < d.texts.size(); i++)
        {
            const std::string &t = d.texts[i];
            if (t == "\xC3\x97") times++;
            if (Begins(t, "In the Bag")) inBag++;
            // A pocket's name may take two lines.
            const auto is = [&](const std::string &name) { return t == name || (i + 1 < d.texts.size() && t + " " + d.texts[i + 1] == name); };
            labels += is(label);
            labelsOf += is(labelOf);
            if ((t[0] == 'x' && Digits(t, 1)) || (Begins(t, "\xC3\x97 ") && Digits(t, 3))) counts++;
            if (Begins(t, "Item "))
            {
                const u16 id = (u16)std::atoi(t.c_str() + 5);
                names++;
                namesOk += Holds(rowsOf, id);
                ids.push_back(id);
            }
        }
        Check(labels >= 1, at + "the heading isn't " + label);
        Check(names == namesOk, at + "rows of another pocket under " + label);
        if (Styled())
        {
            Check(sel == 1 && selOk == 1, at + "the pocket icon lit isn't " + label + "'s");
            Check(tokens == tokensOk && cardTokens == cardTokensOk, at + "item icons in another pocket's colour under " + label);
            if (rows == 0)
                Check(times == 0 && inBag == 0 && cards == 0 && tokens == 0 && names == 0, at + "amounts, icons or a card without rows");
            else
            {
                // Rows of another pocket only while they leave (0.16 s), as their own pocket's.
                Check(!v.turning || (motion && (int)s_frames - s_outAt < 10), at + "the old rows still drawn under " + label);
                Check(times == (Counted(rowsOf) ? rows : 0), at + N(times) + " amounts on " + N(rows) + " rows of " + labelOf);
                if (cards > 0)
                    Check(Counted(rowsOf) ? inBag == 1 : inBag == 0 && labelsOf >= (rowsOf == heading ? 2 : 1), at + "the card's line isn't " + labelOf + "'s");
            }
        }
        else
        {
            if (v.turning) Check(names == 0 && counts == 0, at + "the old rows drawn under " + label);
            else Check(counts == (Counted(rowsOf) ? names : 0), at + N(counts) + " amounts on " + N(names) + " items of " + labelOf);
        }
        if (!motion) s_drawnIds = ids;
    }
    // One frame, then what Bag.cpp's StartMotion starts (out: the old rows were marked as leaving; in: new rows came), and the
    // frame drawn at rest and, in Alola Edge / Honeycomb, moving.
    static void TurnFrame(u32 keys)
    {
        s_keys = keys;
        Frame();
        s_keys = 0;
        if (s_view.turning && !s_wasTurning) s_outAt = (int)s_frames;
        else if (!s_view.turning && (s_wasTurning || s_slideIn)) s_inAt = (int)s_frames;
        s_slideIn = false;
        s_wasTurning = s_view.turning;
        BagClock still;
        still.still = true;
        CheckDrawn(still, false);
        if (!Styled()) return;
        BagClock moving;
        moving.out = (float)((int)s_frames - s_outAt) / 60.f;
        moving.in = (float)((int)s_frames - s_inAt) / 60.f;
        moving.dir = s_turnDir;
        CheckDrawn(moving, true);
    }
    static void Step(u32 keys = 0) { s_touch = false; s_stubMs += 17; TurnFrame(keys); }
    static void Settle(void)
    {
        for (int i = 0; i < 400 && (s_turn.Active() || s_driver.Busy() || s_gameTo >= 0); i++) Step();
        for (int i = 0; i < 20; i++) Step();
    }
    // The Bag on the TMs. `freeSpace`: a Berry's slot has a Free Space position (MyItem can't say how the game lists them).
    static void TurnStart(PartyLook look, bool late, bool freeSpace = false)
    {
        s_content[1] = { BagItem{ 17, 9, false } };
        s_content[3] = { BagItem{ 328, 1, false }, BagItem{ 329, 1, false }, BagItem{ 330, 1, true } };
        s_content[4] = { BagItem{ 155, 14, false }, BagItem{ 158, 3, false }, BagItem{ 149, 5, false } };
        s_content[5] = { BagItem{ 450, 1, false }, BagItem{ 451, 1, false } };
        for (int t = 0; t < BagTabCount; t++) s_gameList[t] = s_content[t];
        // MyItem: each pocket's items one slot apart (empty ones between), a Berry used up in the Berries' first slot (count 0:
        // neither the game nor BagPocketRows lists it). The pocket table as Party.cpp's ReadBag gives it (docs/OFFSETS.md).
        static const u32 offset[(int)Pocket::Count] = { 0xB78, 0x004, 0x9C8, 0xC68, 0x6B0, 0xD74, 0xE00 };
        static const u16 slots[(int)Pocket::Count] = { 60, 427, 108, 67, 198, 35, 11 };
        BagState bag;
        bag.valid = true;
        bag.myItem = MyItemAt;
        for (int p = 0; p < (int)Pocket::Count; p++) { bag.pocket[p] = MyItemAt + offset[p]; bag.capacity[p] = slots[p]; }
        s_pockets = BagPocketsFor(bag, MyItemAt);
        Check(s_pockets.valid, "the made-up pocket table");
        std::memset(s_myItem, 0, sizeof(s_myItem));
        const auto put = [](int tab, u32 index, u32 word) { const u32 at = s_pockets.first[BagTabPocket(tab)] - MyItemAt + index * 4; std::memcpy(s_myItem + at, &word, 4); };
        put(4, 0, 150u | 0u << 10);
        for (int t = 0; t < BagTabCount; t++)
            for (size_t i = 0; i < s_content[t].size(); i++)
            {
                const BagItem &it = s_content[t][i];
                const u32 fs = freeSpace && t == 4 && i == 1 ? 1u : 0u;
                put(t, 1 + 2 * (u32)i, it.id | (u32)it.count << 10 | fs << 20 | (it.isNew ? 1u << 30 : 0u));
            }
        s_turnGame = true; s_tabLate = late; s_tabGoal = false; s_gameTo = -1;
        s_rowsSeen = s_rowsBad = 0; s_turn.Reset(); s_noTabs = 0; s_wantTab = -1; s_slideIn = false; s_turnLog.clear();
        s_look = look; s_game = BagGame(); s_view = BagView(); s_game.mode = BagMode::List; s_game.tabs = BagTabCount - 1;
        GameShow(3);
        s_cursor = s_top = 0; s_flow = Flow(); s_in = 0; s_next = BagMode::List;
        s_party.assign(6, BagMon());
        for (BagMon &m : s_party) { m.name = "Rowlet"; m.hp = m.maxHp = 20; }
        s_outAt = s_inAt = -1000; s_wasTurning = false;
        for (int i = 0; i < 60; i++) Step();
        s_chosen = 0;
    }
    static bool AllOf(const std::vector<u16> &ids, int tab) { for (u16 id : ids) if (!Holds(tab, id)) return false; return !ids.empty(); }
    static Pt RowAt(int index)
    {
        int n = 0;
        float x = 0, y = 0;
        for (int j = 0; j < 240; j += 2)
            for (int i = 0; i < 400; i += 2)
            {
                const BagHit h = Styled() ? BagStyledHitTest(s_view, i, j) : BagHitTest(i, j, BagMode::List, 0, 6, s_game.tabs);
                if (h.kind == BagHit::Row && h.index == index) { x += i; y += j; n++; }
            }
        return n ? Pt{ std::floor(x / n), std::floor(y / n) } : Pt{ -1, -1 };
    }
    static void Turn(void)
    {
        UI::Record::BlockForTest().hostFlags = TouchOn;
        const auto frame = [] { TurnFrame(0); };
        for (PartyLook look : { PartyLook::Current, PartyLook::Edge, PartyLook::Honeycomb })
            for (bool late : { false, true })
            {
                const std::string at = ", look " + N((int)look) + (late ? ", the game's tab late" : ", the game's tab at the tap");
                // (a, b) First visits, decoded from MyItem from the press on: TMs -> Berries, back to the TMs; then the Berries
                // a second time, and on to the Key Items.
                s_what = "TURN TMs -> Berries, first visit" + at;
                TurnStart(look, late);
                Step(KEY_R);
                Check(s_turn.Active() && s_turn.Predicted() && s_view.tab == 4 && s_view.wantTab == 4 && !s_view.turning
                      && Ids(s_view.items) == Ids(s_content[4]), "the Berries' rows aren't shown at the press");
                Check(AllOf(s_drawnIds, 4), "the Berries' rows aren't drawn at the press");
                Settle();
                Check(s_game.tab == 4 && !s_turn.Active() && s_view.tab == 4 && Ids(s_view.items) == Ids(s_content[4]), "not on the Berries' list");
                Check(Logged("pocket berries lists as in MyItem"), "no log line for the Berries' list");
                s_what = "TURN Berries -> TMs, first visit" + at;
                Step(KEY_L);
                Check(s_turn.Predicted() && s_view.tab == 3 && AllOf(s_drawnIds, 3), "the TMs' rows aren't shown at the press");
                Settle();
                s_what = "TURN TMs -> Berries, second visit" + at;
                Step(KEY_R);
                Check(s_turn.Predicted() && s_view.tab == 4 && AllOf(s_drawnIds, 4), "the Berries' rows aren't shown at the press");
                Settle();
                s_what = "TURN Berries -> Key Items" + at;
                Step(KEY_R);
                Check(s_turn.Predicted() && s_view.tab == 5 && AllOf(s_drawnIds, 5), "the Key Items' rows aren't shown at the press");
                Settle();
                Check(s_game.tab == 5 && Ids(s_view.items) == Ids(s_content[5]) && !Logged("otherwise"), "not on the Key Items' list");

                // (c) The game lists the Berries otherwise than MyItem: the rows shown are corrected once its list is in, with a log
                // line, and the Berries aren't shown early again (their old rows leave while they load).
                s_what = "TURN Berries listed otherwise" + at;
                TurnStart(look, late);
                s_gameList[4] = { s_content[4][2], s_content[4][0], s_content[4][1] };
                Step(KEY_R);
                Check(s_turn.Predicted() && Ids(s_view.items) == Ids(s_content[4]), "the Berries' rows from MyItem aren't shown");
                Settle();
                Check(!s_view.turning && s_view.tab == 4 && Ids(s_view.items) == Ids(s_gameList[4]), "not corrected to the game's list");
                Check(Logged("pocket berries lists otherwise than MyItem"), "no log line for the correction");
                Step(KEY_L);
                Settle();
                Step(KEY_R);
                Check(s_turn.Active() && !s_turn.Predicted() && s_view.turning && s_view.wantTab == 4 && s_view.tab == 3 && s_drawnIds.empty(),
                      "shown early again after a mismatch, or the TMs drawn under the Berries");
                Settle();
                Check(!s_view.turning && Ids(s_view.items) == Ids(s_gameList[4]), "not on the game's Berries list");

                // Not decodable (a Berry in the Free Space): the name and icon at once, nothing of the TMs under them, then the
                // game's list.
                s_what = "TURN Berries with one in the Free Space" + at;
                TurnStart(look, late, true);
                Step(KEY_R);
                Check(s_turn.Active() && !s_turn.Predicted() && s_view.turning && s_view.wantTab == 4 && s_drawnIds.empty(), "the TMs drawn under the Berries");
                Settle();
                Check(!s_view.turning && s_view.tab == 4 && Ids(s_view.items) == Ids(s_gameList[4]), "not on the game's Berries list");

                // (d) A, B, X, Y and taps on a row do nothing until the game's list is in (the rows shown aren't the game's yet),
                // also once the driver's Tab goal is over and the game still builds the list; then they count.
                s_what = "TURN keys and taps while the Berries load" + at;
                TurnStart(look, late);
                Step(KEY_R);
                for (int i = 0; i < 60 && (late ? i < 12 : s_driver.Goal() == BagGoal::Tab); i++) Step();
                const int chosen = s_chosen, cursor = s_cursor, shown = s_view.cursor;
                for (u32 k : { (u32)KEY_A, (u32)KEY_B, (u32)KEY_X, (u32)KEY_Y }) Step(k);
                for (int r : { 1, 0 })
                {
                    const Pt p = RowAt(r);
                    Check(p.x >= 0, "row " + N(r) + " isn't there");
                    Taps(frame, p.x, p.y, 1, 1);
                }
                Check(s_turn.Active(), "the list came in before the presses: this proves nothing");
                Check(s_chosen == chosen && s_cursor == cursor && s_view.cursor == shown, "a key or a tap was taken before the game's list was in");
                Settle();
                const Pt p = RowAt(1);
                Taps(frame, p.x, p.y, 1, 20);
                Check(s_cursor == 1, "a tap on a row isn't taken once the list is in");
                Step(KEY_A);
                Check(s_chosen == chosen + 1, "A isn't taken once the list is in");
            }
        s_turnGame = false; s_tabGoal = false; s_gameTo = -1; s_pockets = BagPockets(); s_turn.Reset(); s_wantTab = -1;
        s_what = "TURN";
    }
}

namespace OneScreen
{
    using namespace OneScreen::Screens;
    [[maybe_unused]] static bool s_drawStyled = false;
    [[maybe_unused]] static bool s_platesDirty = false;
#include "build/battle_taps55.inc"
}
namespace fight
{
    using namespace OneScreen::Screens;
    static BattleMenu *menu = nullptr;
    static BattleSnapshot snap;
    static int s_used = 0, s_opened = 0;
    static std::string s_first;             // what was sent last
    static const char *s_lastTap = nullptr;
    static void Frame(u32 keys)
    {
        snap.nowMs += 16;
        const BattleMenuOutput out = menu->Update(snap, keys);
        const char *const does = out.tap != nullptr ? out.tap : out.action;
        if (does != nullptr && s_lastTap == nullptr) { s_used++; s_first = does; }
        s_lastTap = does;
    }
    static std::vector<UI::Theme::PromptHit> s_hits;
    [[maybe_unused]] static std::vector<Op> Draw(void)
    {
        s_hits.clear();
        const std::vector<Op> ops = Drawn([](UI::Canvas &c) { if (!menu->PanelPage()) ScaleBattleLayer(c, menu->Area()); menu->Draw(c, snap); }, s_hits);
        s_battlePrompts = s_hits;
        return ops;
    }
    static int s_pickIn = 0;
    static void Step(void)
    {
        Frame(BattleTapKeys(true, menu->Page(), menu->Layout() == BattleLayout::Bar, menu->DescriptionOpen(), menu->Area(), *menu, snap));
        if (snap.menu == GameMenu::Command && s_used > 0 && s_pickIn == 0) s_pickIn = 10;
        if (snap.menu == GameMenu::Bag && !snap.bagPick && s_used > 0 && s_pickIn == 0) s_pickIn = 10;
        if (s_pickIn > 0 && --s_pickIn == 0)
        {
            if (snap.menu == GameMenu::Command) { snap.menu = s_first == "battle-bag" ? GameMenu::Bag : s_first == "battle-pokemon" ? GameMenu::Pokemon : GameMenu::Command; if (snap.menu != GameMenu::Command) s_opened++; s_used = 0; }
            else { snap.bagPick = true; s_pickIn = -1; s_used = 0; s_opened++; }
        }
    }
    static void Start(UiStyle style, GameMenu at)
    {
        s_touch = false;
        delete menu;
        menu = new BattleMenu();
        menu->SetLayout(BattleLayout::Bar);
        snap = BattleSnapshot();
        s_drawStyled = style != UiStyle::Current;
        snap.inBattle = true; snap.uiStyle = style; snap.nowMs = 1000; snap.menu = at;
        snap.bagItemCount = 8; snap.partyCount = 6;
        for (int i = 0; i < 8; i++) { snap.bagItems[i].id = (u16)(17 + i); snap.bagItems[i].count = 3; snap.bagItems[i].name = "Item " + N(i); }
        for (int i = 0; i < 6; i++) { snap.party[i].name = "Rowlet"; snap.party[i].hp = 20; snap.party[i].maxHp = 20; }
        s_used = 0; s_opened = 0; s_pickIn = 0; s_lastTap = nullptr;
        for (int i = 0; i < 90; i++) { s_stubMs += 17; Step(); }
        s_battlePrompts.clear();
        s_used = 0;
    }
    static std::string State(void) { return "opened " + N(s_opened) + ", used " + N(s_used) + ", popup " + N(menu->PopupOpen()) + ", pick " + N(snap.bagPick); }
    static void Run(void)
    {
        UI::Record::BlockForTest().hostFlags = TouchOn;
        for (UiStyle style : { UiStyle::Current, UiStyle::AlolaEdge, UiStyle::Honeycomb })
            for (GameMenu at : { GameMenu::Command, GameMenu::Bag, GameMenu::Pokemon })
            {
                int opened = 0;
                for (int y = 4; y < 240; y += 9)
                    for (int x = 4; x < 400; x += 18)
                    {
                        Start(style, at);
                        const std::string before = State();
                        Taps(Step, (float)x, (float)y, 1, 40);
                        if (State() == before || (s_opened == 0 && !menu->PopupOpen())) continue;
                        opened++;
                        const std::string once = State();
                        for (int gap : Gaps)
                        {
                            s_what = "battle, look " + N((int)style) + ", from " + N((int)at) + ", at " + N(x) + "," + N(y) + ", gap " + N(gap);
                            Start(style, at);
                            Taps(Step, (float)x, (float)y, 2, gap);
                            Rest(Step, 40);
                            Check(State() == once, State() + " and not " + once);
                        }
                    }
                std::printf("  battle, look %d, from %d: %d places open something\n", (int)style, (int)at, opened);
            }
    }
}

// --- Party > Use item: medicine, berries, TMs ---
namespace party
{
    static Mutex s_viewLock;
    static std::vector<UI::Theme::PromptHit> s_partyPrompts;
    static std::vector<UI::Theme::RowHit> s_partyRows;
    static std::string s_note;
    static PartyView s_drawParty;
    static PartyMenuState s_menu;
    static std::vector<PartyBagItem> s_items[(int)PartyPocket::Count];
    static PartyMonView s_mons[6];
    static PartyAskView s_ask;
    static int s_askCancel = -1;
    static PartyCommand s_cmd;
    [[maybe_unused]] static bool s_tappedB = false;
    static int Count(void) { return 6; }
    static u32 s_held = 0, s_heldWas = 0;       // KEYS
    static u32 CaptureRealHeld(void) { return s_held; }
    static u32 PressedKeys(void) { return s_held & ~s_heldWas; }
#include "build/party_taps.inc"
        (void)sceneManager;
        s_cmd = cmd;
    }
    static int s_used = 0;
    static PartyPage s_drawnPage = PartyPage::Ask;
    static void Draw(void)
    {
        s_partyPrompts.clear(); s_partyRows.clear();
        UI::Theme::CaptureRows(&s_partyRows);
        Drawn([](UI::Canvas &c) {
            PartyClock still; still.still = true;
            if (s_drawParty.look == PartyLook::Current) DrawParty(c, s_drawParty); else DrawPartyStyled(c, s_drawParty, still);
        }, s_partyPrompts);
        UI::Theme::CaptureRows(nullptr);
    }
    static void Step(void)
    {
        Log log;
        s_takesTaps = true;
        s_drawParty.itemCursor = s_menu.ItemCursor(); s_drawParty.page = s_menu.Page(); s_drawParty.items = s_items[(int)s_menu.Pocket()];
        s_drawParty.menuCursor = s_menu.MenuCursor();
        if (s_menu.Page() != s_drawnPage) { s_drawnPage = s_menu.Page(); Draw(); }
        s_cmd = PartyCommand();
        HandleInput(0, log);
        s_heldWas = s_held;
        if (s_cmd.kind != PartyCommand::None) s_used++;
    }
    static void Presses(u32 key, int gap, int times)
    {
        for (int t = 0; t < times; t++) { s_held = key; Rest(Step, 3); s_held = 0; Rest(Step, gap); }
    }
    static void Start(PartyLook look, PartyPage page)
    {
        s_held = s_heldWas = 0;
        s_touch = false;
        PartyMenuInput in; in.count = 6; in.items = &s_items[0]; in.holding = true;
        for (auto &pocket : s_items) pocket.clear();
        for (int i = 0; i < 9; i++) { PartyBagItem it; it.id = (u16)(17 + i); it.count = 2; it.name = "Item " + N(i); s_items[0].push_back(it); }
        s_drawParty = PartyView();
        s_drawParty.look = look; s_drawParty.mons.assign(6, PartyMonView());
        for (int i = 0; i < 6; i++) { PartyMonView &m = s_drawParty.mons[i]; m.valid = true; m.name = "Rowlet"; m.level = 5; m.itemId = 17; m.item = "Item 0"; s_mons[i] = m; }
        s_menu = PartyMenuState();
        s_menu.Reset(6);
        if (page != PartyPage::List) s_menu.Press(PartyKey::A, in);
        s_drawnPage = PartyPage::Ask;
        Rest(Step, 40);
        s_used = 0;
    }
    static std::string State(void) { return "page " + N((int)s_menu.Page()) + ", used " + N(s_used) + ", entry " + N(s_menu.MenuCursor()); }
    static void Run(void)
    {
        UI::Record::BlockForTest().hostFlags = TouchOn;
        for (PartyLook look : { PartyLook::Current, PartyLook::Edge, PartyLook::Honeycomb })
            for (PartyPage page : { PartyPage::List, PartyPage::Menu })
            {
                int opened = 0;
                for (int y = 4; y < 240; y += 9)
                    for (int x = 4; x < 400; x += 18)
                    {
                        Start(look, page);
                        Taps(Step, (float)x, (float)y, 1, 40);
                        if (s_menu.Page() == page || s_menu.Page() == PartyPage::List) continue;
                        opened++;
                        const std::string once = State();
                        for (int gap : Gaps)
                        {
                            s_what = "Party, look " + N((int)look) + ", page " + N((int)page) + ", at " + N(x) + "," + N(y) + ", gap " + N(gap);
                            Start(look, page);
                            Taps(Step, (float)x, (float)y, 2, gap);
                            Rest(Step, 40);
                            Check(State() == once, State() + " and not " + once);
                        }
                    }
                std::printf("  Party, look %d, page %d: %d places open something\n", (int)look, (int)page, opened);
            }
    }
}

// The keys: one A in the Party's items, or in the battle Bag, uses the item; not the A that opened them, pressed again and again.
namespace fight
{
    static u32 s_held = 0, s_heldWas = 0;
    static int s_sentUse = 0;
    static u32 CaptureRealHeld(void) { return s_held; }
    static u32 BagKeys(u32 pressed)
    {
        BattleMenu &s_menu = *menu;
#include "build/battle_bag_keys.inc"
        return menuKeys;
    }
    static void KeyFrame(void)
    {
        const u32 keys = BagKeys(s_held & ~s_heldWas);
        s_heldWas = s_held;
        if (keys & BattleKeys::A) s_sentUse++;
        snap.nowMs += 17;
        menu->Update(snap, keys & ~(u32)BattleKeys::A);     // counted, not sent: the list stays up
    }
}
namespace keys
{
    static void Run(void)
    {
        for (PartyLook look : { PartyLook::Current, PartyLook::Edge, PartyLook::Honeycomb })
            for (int gap : { 1, 3, 6, 11, 17 })
            {
                s_what = "Party keys, look " + N((int)look) + ", gap " + N(gap);
                PartyMenuInput in; in.count = 6; in.items = &party::s_items[0]; in.holding = true;
                party::Start(look, PartyPage::Menu);
                party::Presses(KEY_DDOWN, 3, 1);                // to "Restore"
                party::Presses(KEY_A, gap, 200);
                Check(party::s_menu.Page() == PartyPage::Items && party::s_used == 0, party::State());
                Rest(party::Step, 30);
                party::Presses(KEY_DDOWN, 2, 2);
                Check(party::s_menu.ItemCursor() == 2, "Down twice, quickly: item " + N(party::s_menu.ItemCursor()));
                party::Presses(KEY_B, 2, 1);
                Check(party::s_menu.Page() == PartyPage::Menu, "B at once");
                Rest(party::Step, 30);
                party::Presses(KEY_A, 30, 2);
                Check(party::s_used == 1, "two calm A use the item: " + party::State());
            }
        for (int gap : { 1, 3, 6, 11, 17 })
        {
            s_what = "battle Bag keys, gap " + N(gap);
            fight::Start(UiStyle::Current, GameMenu::Command);
            fight::s_held = fight::s_heldWas = 0;
            const auto press = [&](u32 key, int times, int rest) { for (int t = 0; t < times; t++) { fight::s_held = key; Rest(fight::KeyFrame, 3); fight::s_held = 0; Rest(fight::KeyFrame, rest); } };
            press(KEY_A, 3, gap);
            Check(fight::s_sentUse > 0, "the four buttons take A at any speed");
            fight::snap.menu = GameMenu::Bag;
            fight::KeyFrame();
            fight::s_sentUse = 0;
            press(KEY_A, 200, gap);
            Check(fight::menu->Page() == BattlePage::Bag && fight::s_sentUse == 0, "pressed on and on: " + N(fight::s_sentUse) + " used, page " + N((int)fight::menu->Page()));
            Rest(fight::KeyFrame, 30);
            press(KEY_A, 1, 5);
            Check(fight::s_sentUse == 1, "a calm A uses it");
        }
    }
}

// BagDriver, the taps on the game's own Bag for one choice of the player: the game takes the tap, plays it and asks the same thing again.
namespace driver
{
    static void Run(void)
    {
        const struct { const char *name; BagMode mode; std::vector<u8> commands; BagStep step; } goals[] = {
            { "Pick", BagMode::Pick, {}, BagStep::TapParty },
            { "Choose", BagMode::Menu, { BagCommand::Use, BagCommand::Give, BagCommand::Cancel }, BagStep::TapMenu },
            { "Answer", BagMode::Menu, { BagCommand::Yes, BagCommand::No }, BagStep::TapYes } };
        for (const auto &goal : goals)
            for (int lost : { 0, 1 })                       // taps the game doesn't see first
                for (int action : { 4, 12 })                // how long a tap of ours runs
                    for (int away : { 1, 5, 11, 20, 60 })   // how long the game plays it
                        for (bool message : { false, true })
                        {
                            s_what = std::string("driver, ") + goal.name + ", lost " + N(lost) + ", tap " + N(action) + ", away " + N(away) + (message ? ", a message" : "");
                            BagGame g;
                            g.mode = goal.mode; g.commands = goal.commands; g.item = 17; g.partyCursor = 2; g.tab = 0;
                            BagDriver d;
                            if (goal.step == BagStep::TapParty) d.Pick(2); else if (goal.step == BagStep::TapMenu) d.Choose(0); else d.Answer(true);
                            Log log;
                            int running = 0, gone = 0, taps = 0, taken = 0;
                            for (int f = 0; f < 400; f++)
                            {
                                if (gone > 0 && --gone == 0) { g.mode = goal.mode; g.commands = goal.commands; }
                                if (running > 0 && --running == action / 2 && ++taps > lost)
                                {
                                    taken++;
                                    gone = away;
                                    g.mode = message ? BagMode::Message : BagMode::Busy;
                                    g.commands.clear();
                                }
                                if (d.Update(g, running > 0, log).step == goal.step) running = action;
                            }
                            Check(taken == 1, "the game took it " + N(taken) + " times");
                            Check(!d.Busy() && d.Failure().empty(), "it isn't done: " + d.Failure());
                        }
    }
}

int main(int argc, char **argv)
{
    const struct { const char *name; void (*run)(void); } parts[] = { { "BAG", bag::Run }, { "SELL", bag::Sell }, { "TURN", bag::Turn }, { "PARTY", party::Run }, { "BATTLE", fight::Run }, { "KEYS", keys::Run }, { "DRIVER", driver::Run }, { "WALK", walk::Run }, { "LASTSTEP", walk::LastStep }, { "GRACE", walk::Grace } };
    for (const auto &p : parts)
    {
        if (argc > 1 && std::strcmp(argv[1], p.name) != 0) continue;
        const int checks = s_checks, fail = s_fail;
        s_fail = 0;
        p.run();
        std::printf("items_double_tap_test %s: %d checks, %d failed\n", p.name, s_checks - checks, s_fail);
        s_fail += fail;
    }
    return s_fail != 0;
}
