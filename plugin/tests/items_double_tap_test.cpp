// The second tap of a double tap never uses, gives or throws anything. The lines that take the touch are the
// shipped ones, cut out of their screens (cut.py), with a small model of the game behind them. Every place of the picture is tapped once
// and then twice in a row, quickly and less quickly: if the first tap opened something, the second one changes nothing in it. And a tap
// of its own a moment later still counts. An argument runs one part: BAG PARTY BATTLE DRIVER.
#include "Buttons.hpp"
#include "Cursor.hpp"
#include "Panel.hpp"
#include "Screens/BagList.hpp"
#include "Screens/BattleMenu.hpp"
#include "Screens/PartyMenu.hpp"
#include "Screens/PromptTaps.hpp"
#include "Settings.hpp"
#include "UI/Record.hpp"
#include "UI/Theme.hpp"

#include <3ds.h>
#include <CTRPluginFramework.hpp>
#include <algorithm>
#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <functional>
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

static bool s_touch = false;
static float s_fx = 0, s_fy = 0;
namespace OneScreen
{
    bool CaptureRealTouch(u32 &x, u32 &y) { x = y = 0; return s_touch; }
    void TouchToLayer(u32, u32, float &x, float &y) { x = s_fx; y = s_fy; }
    void CursorHideTouch(u32, bool) {}
    void ButtonsPress(u32, u32) {}
    PanelMode GetPanelMode(void) { return PanelMode::Off; }
}

static std::string N(int n) { return std::to_string(n); }
static const int Gaps[] = { 3, 6, 11, 17 };     // frames between the two taps
static constexpr u32 TouchOn = UI::Record::HostDraws | UI::Record::HostTouchSpansPicture;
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
    static int s_cursor = 0, s_top = 0, s_wantTab = -1, s_menuCursor = 0, s_pickCursor = 0;
    static std::vector<BagMon> s_party;
    struct Flow { bool active = false; u8 command = 0; u16 item = 0; int countBefore = 0, slot = -1, before = 0; };
    static Flow s_flow;
    [[maybe_unused]] static int s_partyState = 0, s_pickBefore = 0;     // only written: the party as it was
    static int s_chosen = 0;            // everything the driver is told to do
    static int s_in = 0;                // frames until the game is there
    static BagMode s_next = BagMode::List;
    static struct
    {
        bool Busy(void) { return s_in > 0; }
        void Tab(int) { s_chosen++; }
        void Open(int, u16) { s_chosen++; s_next = BagMode::Menu; s_in = 8; }
        void Close(void) { s_chosen++; }
        void Choose(int) { s_chosen++; s_next = BagMode::Pick; s_in = 8; }
        void Pick(int) { s_chosen++; s_next = BagMode::List; s_in = 8; }
        void Answer(bool) { s_chosen++; }
        void Cancel(void) { s_chosen++; }
    } s_driver;
    static std::string NameOr(u16 id) { return "Item " + N(id); }
    static void SetStatus(const std::string &, u32 = 0) {}
    static int CountOf(const BagGame &, u16) { return 1; }
    static int ReadParty(u32) { return 0; }
    static void ReadPartyNow(u32 sceneManager) { s_partyState = ReadParty(sceneManager); }
    static void MenuClosing(void) {}
    static u32 CaptureRealHeld(void) { return 0; }
    static u32 CaptureRealPressed(void) { return 0; }
#include "build/bag_taps.inc"
    static void Frame(void)
    {
        s_frames++;
        Log log;
        if (s_in > 0 && --s_in == 0) s_game.mode = s_next;
        s_top = BagListTop(s_top, s_cursor, (int)s_game.items.size());
        s_takesTaps = true;
        HandleInput(0, log);
    }
    static void Start(BagMode mode)
    {
        s_game = BagGame(); s_game.mode = mode; s_game.tab = 0; s_game.items.assign(20, BagItem());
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
        for (BagMode mode : { BagMode::List, BagMode::Menu, BagMode::Pick })
            for (int y = 2; y < 240; y += 9)
                for (int x = 4; x < 400; x += 18)
                {
                    Start(mode);
                    Taps(Frame, (float)x, (float)y, 1, 40);
                    const int once = s_chosen;
                    if (s_game.mode == mode || once != 1) continue;
                    opened++;
                    for (int gap : Gaps)
                    {
                        s_what = "Bag, mode " + N((int)mode) + ", at " + N(x) + "," + N(y) + ", gap " + N(gap);
                        Start(mode);
                        Taps(Frame, (float)x, (float)y, 2, gap);
                        Rest(Frame, 40);
                        Check(s_chosen == 1, "chosen " + N(s_chosen) + " times");
                    }
                    // In its own time the next one counts.
                    if (mode == BagMode::Pick) continue;
                    s_what = "Bag, mode " + N((int)mode) + ", at " + N(x) + "," + N(y) + ", two taps";
                    int most = 0;
                    for (int v = 2; v < 240 && most < 2; v += 9) for (int u = 4; u < 400 && most < 2; u += 18)
                    {
                        if ((u + v) % 5) continue;
                        Start(mode);
                        Taps(Frame, (float)x, (float)y, 1, 45);
                        Taps(Frame, (float)u, (float)v, 1, 20);
                        most = std::max(most, s_chosen);
                    }
                    Check(most == 2, "the next tap counts nowhere");
                }
        s_what = "Bag";
        Check(opened > 20, "only " + N(opened) + " places open something");
    }
}

// The prompts a page draws, as the screen keeps them for its taps.
static void DrawnPrompts(const std::function<void(UI::Canvas &)> &draw, std::vector<UI::Theme::PromptHit> &hits)
{
    using namespace OneScreen::UI;
    Record::Init();
    static std::vector<u8> pixels(400 * 240 * 3, 0);
    static int owner = 0;
    const int slot = Record::Begin(&owner, Rect{ 0, 0, 400, 240 }, 0);
    Canvas canvas(Surface{ pixels.data(), 3, 400 * 3, PixelFormat::BGR8, 400, 240 });
    canvas.SetRecord(slot);
    Theme::CapturePrompts(&hits);
    draw(canvas);
    Theme::CapturePrompts(nullptr);
    Record::Hide(&owner);
}

namespace OneScreen
{
    using namespace OneScreen::Screens;
#include "build/battle_taps55.inc"
}
// --- the battle: commands, its Bag, its party ---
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
        const BattleMenuOutput out = menu->Update(snap, keys);
        const char *const does = out.tap != nullptr ? out.tap : out.action;
        if (does != nullptr && s_lastTap == nullptr) { s_used++; s_first = does; }
        s_lastTap = does;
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
    static void Start(GameMenu at)
    {
        (void)&ScaleBattleLayer;                // the shipped screen scales its drawing with it; nothing is drawn here
        s_touch = false;
        delete menu;
        menu = new BattleMenu();
        menu->SetLayout(BattleLayout::Bar);
        snap = BattleSnapshot();
        snap.inBattle = true; snap.menu = at;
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
        PartySetDock(true);         // as the battle's drawing sets it with the host drawing and the bar layout
        for (GameMenu at : { GameMenu::Command, GameMenu::Bag, GameMenu::Pokemon })
        {
            int opened = 0;
            for (int y = 4; y < 240; y += 9)
                for (int x = 4; x < 400; x += 18)
                {
                    Start(at);
                    const std::string before = State();
                    Taps(Step, (float)x, (float)y, 1, 40);
                    if (State() == before || (s_opened == 0 && !menu->PopupOpen())) continue;
                    opened++;
                    const std::string once = State();
                    for (int gap : Gaps)
                    {
                        s_what = "battle, from " + N((int)at) + ", at " + N(x) + "," + N(y) + ", gap " + N(gap);
                        Start(at);
                        Taps(Step, (float)x, (float)y, 2, gap);
                        Rest(Step, 40);
                        Check(State() == once, State() + " and not " + once);
                    }
                }
            std::printf("  battle, from %d: %d places open something\n", (int)at, opened);
        }
        delete menu;
        menu = nullptr;
    }
}

// --- Party > Use item / Give item ---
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
    static int Count(void) { return 6; }
    static u32 PressedKeys(void) { return 0; }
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
        DrawnPrompts([](UI::Canvas &c) { DrawParty(c, s_drawParty); }, s_partyPrompts);
        UI::Theme::CaptureRows(nullptr);
    }
    static void Step(void)
    {
        Log log;
        s_takesTaps = true;
        s_drawParty.cursor = s_menu.Cursor(); s_drawParty.itemCursor = s_menu.ItemCursor(); s_drawParty.page = s_menu.Page();
        s_drawParty.pocket = s_menu.Pocket(); s_drawParty.giving = s_menu.Giving(); s_drawParty.items = s_items[(int)s_menu.Pocket()];
        s_drawParty.menuCursor = s_menu.MenuCursor();
        if (s_menu.Page() != s_drawnPage) { s_drawnPage = s_menu.Page(); Draw(); }
        s_cmd = PartyCommand();
        HandleInput(0, log);
        if (s_cmd.kind != PartyCommand::None) s_used++;
    }
    static void Start(PartyPage page)
    {
        s_touch = false;
        PartyMenuInput in; in.count = 6; in.items = &s_items[0]; in.holding = true;
        for (auto &pocket : s_items) pocket.clear();
        for (int i = 0; i < 9; i++) { PartyBagItem it; it.id = (u16)(17 + i); it.count = 2; it.name = "Item " + N(i); s_items[0].push_back(it); }
        s_drawParty = PartyView();
        s_drawParty.mons.assign(6, PartyMonView());
        for (int i = 0; i < 6; i++) { PartyMonView &m = s_drawParty.mons[i]; m.valid = true; m.name = "Rowlet"; m.level = 5; m.hp = m.maxHp = 20; m.itemId = 17; m.item = "Item 0"; s_mons[i] = m; }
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
        PartySetDock(true);         // as PartyScreen sets it with the host drawing
        for (PartyPage page : { PartyPage::List, PartyPage::Menu })
        {
            int opened = 0;
            for (int y = 4; y < 240; y += 9)
                for (int x = 4; x < 400; x += 18)
                {
                    Start(page);
                    Taps(Step, (float)x, (float)y, 1, 40);
                    if (s_menu.Page() == page || s_menu.Page() == PartyPage::List) continue;
                    opened++;
                    const std::string once = State();
                    for (int gap : Gaps)
                    {
                        s_what = "Party, page " + N((int)page) + ", at " + N(x) + "," + N(y) + ", gap " + N(gap);
                        Start(page);
                        Taps(Step, (float)x, (float)y, 2, gap);
                        Rest(Step, 40);
                        Check(State() == once, State() + " and not " + once);
                    }
                }
            std::printf("  Party, page %d: %d places open something\n", (int)page, opened);
            s_what = "Party, page " + N((int)page);
            Check(opened > 0, "nothing opens");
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
    const struct { const char *name; void (*run)(void); } parts[] = { { "BAG", bag::Run }, { "PARTY", party::Run }, { "BATTLE", fight::Run }, { "DRIVER", driver::Run } };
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
