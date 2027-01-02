// Every question that loses something for good, against a double tap (the owner's team, 23 Dec: in the HD PC a double tap on
// "Release" also answered "Yes", and the Pokémon was gone). As items_double_tap_test.cpp: the lines that take the touch are the
// shipped ones, cut out of their screens (cut.py), with a small model of the game behind them. Every place of the picture is tapped
// once; where that one tap opens the question, the same place is tapped twice in a row, quickly and less quickly, and the second tap
// answers nothing. A tap of its own a moment later still answers. An argument runs one part: ASK COUNTER SELLONE PC LEARN LEARNKEYS.
//
// loss_guard: each loss, the code that takes the tap that answers it, and the test that checks a double tap there.
//   Release a Pokémon, PC, Current      Boxes.cpp CardInput (TapGuard on the card), TappedHit      pc_card_taps_test.cpp
//   Release, Alola Edge / Honeycomb     the same, the hit from BoxesStyled.cpp BoxesStyledHitTest     here: PC
//   Forget a move (move learn, level    MoveLearn.cpp MoveLearnUpdate's taps (a TapGuard on the        move_learn_test.cpp TestDoubleTap (the
//     up, TM, Rare Candy), Current      check, new), MoveLearnMenu::Tap and HintTooSoon               menu alone); here: LEARN, with the taps
//   Forget a move, Edge / Honeycomb     the same; the hit from MoveLearnHitTest or a drawn hint        here: LEARN
//   Sell, Poké Mart's classic card      ShopScreen.cpp SellTaps (TapGuard on the card)                shop_double_tap_test.cpp
//   Sell, the Bag's selling card        Bag.cpp CardTaps (s_cardGuard on the card)                     items_double_tap_test.cpp SELL (How
//     (Edge / Honeycomb)                                                                              many?, then the price); here: SELLONE
//                                                                                                     (one of it: the price at once)
//   Toss, and every Yes / No the Bag    Bag.cpp FollowFinger (s_guard on its mode and entries, the     here: ASK (from its item menu) and
//     asks after its item menu          finger's first tap decides) and HandleInput                    COUNTER (after the game's own counter)
//   Quick Reset, Stars menu             StarsMenu.cpp StarsMenuFrame (a tap chooses the tile, a later  stars_menu_test.cpp
//                                       one on the chosen tile resets; 450 ms)
//   Trade, link trade (both offers,     OnlineTrade.cpp Taps (PromptTaps on the page and the two       online_trade_hook_test.cpp (another offer
//     every look)                       offers; Forget while the game's card is up), AnswerTap         under the tap); here, the second program
//                                                                                                     (loss_double_tap_trade_test.cpp; the page comes
//                                                                                                     up under the card's tap)
// The game's item menu names no toss of its own (BagCommand); a toss, as every question the menu leads to, is the Bag's Yes / No
// (BagGame::YesNo), which ASK and COUNTER play. The Current look's selling card with the price at once is ShopScreen.cpp's: its
// SellTaps forgets the question while the card is down, as CardTaps does (SELLONE), and has no check of its own here.

#include "Buttons.hpp"
#include "Cursor.hpp"
#include "Panel.hpp"
#include "Screens/AnswerTap.hpp"
#include "Screens/BagRead.hpp"
#include "Screens/BagStyled.hpp"
#include "Screens/BoxesGrid.hpp"
#include "Screens/BoxesStyled.hpp"
#include "Screens/Dialogue.hpp"
#include "Screens/ListDrag.hpp"
#include "Screens/MoveLearnMenu.hpp"
#include "Screens/PartyMenu.hpp"
#include "Screens/PromptTaps.hpp"
#include "Settings.hpp"
#include "UI/Design.hpp"
#include "UI/Record.hpp"
#include "UI/ScreenBuffer.hpp"
#include "UI/Theme.hpp"
#include "Widescreen.hpp"

#include <3ds.h>
#include <CTRPluginFramework.hpp>
#include <algorithm>
#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <functional>
#include <map>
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
static std::vector<u32> s_sent;             // the keys a screen gave the game
namespace OneScreen
{
    bool CaptureRealTouch(u32 &x, u32 &y) { x = y = 0; return s_touch; }
    void TouchToLayer(u32, u32, float &x, float &y) { x = s_fx; y = s_fy; }
    void CursorHideTouch(u32, bool) {}
    bool InputModalBlocks(void) { return false; }
    void ButtonsPress(u32 keys, u32) { s_sent.push_back(keys); }
    void PressAnswer(AnswerTap::Press p)
    {
        if (p != AnswerTap::Press::None) ButtonsPress(p == AnswerTap::Press::A ? KEY_A : p == AnswerTap::Press::Up ? KEY_DUP : KEY_DDOWN, AnswerTap::PressFrames);
    }
    PanelMode GetPanelMode(void) { return PanelMode::Off; }
    // The game's field list (the shop's Yes / No under the selling card), and the shop's price line: one of the item, no counter.
    static std::vector<std::string> s_choices;
    static bool s_price = false;
    bool FieldChoices(std::vector<std::string> &labels, int &cursor) { labels = s_choices; cursor = 0; return !labels.empty(); }
    bool SellCounterText(std::string &, std::string &, std::string &) { return false; }
    bool SellMessage(std::string &line1, std::string &line2) { line1 = s_price ? "I can pay 300." : ""; line2.clear(); return s_price; }
    bool BagSellCounterActive(void) { return false; }
    UI::Surface SurfaceFromScreen(const CTRPluginFramework::Screen &) { return UI::Surface(); }
    namespace UI { namespace ScreenBuffer {
        u8 *Borrow(const char *, bool &) { return nullptr; }
        void GiveBack(const char *) {}
    } }
    // The PC: the game's list and line over the boxes, as FieldChoice.cpp and Dialogue.cpp read them. Marking isn't up. The Current
    // look's own list (FieldChoice.cpp draws it, and hit-tests it) is pc_card_taps_test.cpp's: nothing of it is drawn here.
    static std::vector<std::string> s_pcList;
    static std::string s_pcLine;
    static int s_pcAt = 0;
    bool FieldChoiceNow(std::vector<std::string> &labels, int &cursor, bool &above, bool &below, bool &held)
    {
        labels = s_pcList; cursor = s_pcList.empty() ? -1 : s_pcAt; above = below = held = false;
        return !labels.empty();
    }
    bool PcMarkingNow(u8 *, int &cursor) { cursor = -1; return false; }
    int FieldChoiceHitTest(int, int, int &row) { row = -1; return 0; }
    int PcMarkingHitTest(int, int) { return -1; }
    bool DialogueNow(std::string &line1, std::string &line2) { line1 = s_pcLine; line2.clear(); return !line1.empty(); }
    bool BoxesMenuUp(void) { return !s_pcList.empty() || !s_pcLine.empty(); }
}

static std::string N(int n) { return std::to_string(n); }
static const int Gaps[] = { 3, 6, 11, 17 };     // frames between the two taps
static constexpr u32 TouchOn = UI::Record::HostDraws | UI::Record::HostTouchSpansPicture | UI::Record::HostSlices;
// `frame` after the finger is put at (x, y) for 4 frames and lifted for `gap`, `taps` times.
template <class F> static void Taps(F frame, float x, float y, int taps, int gap)
{
    for (int t = 0; t < taps; t++)
    {
        for (int i = 0; i < 4 + gap; i++) { s_touch = i < 4; s_fx = x; s_fy = y; s_stubMs += 17; frame(); }
    }
}
template <class F> static void Rest(F frame, int n) { s_touch = false; for (int i = 0; i < n; i++) { s_stubMs += 17; frame(); } }

// --- The field Bag: its Yes / No after the item menu, and the shop's price ---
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
    // The game behind it: what the driver is told, and what the game shows `s_in` frames later.
    static int s_told = 0, s_yes = 0, s_no = 0;
    static int s_in = 0, s_slow = 6;
    static bool s_shop = false;             // selling at the Poké Mart: an item asks its price at once (one of it)
    static BagMode s_next = BagMode::List;
    static std::vector<u8> s_nextCommands;
    static const std::vector<u8> ItemMenu = { BagCommand::Use, BagCommand::Give, BagCommand::Cancel }, YesNo = { BagCommand::Yes, BagCommand::No };
    static void Then(BagMode mode, const std::vector<u8> &commands) { s_next = mode; s_nextCommands = commands; s_in = std::max(1, s_slow); }
    static struct
    {
        bool Busy(void) { return s_in > 0; }
        BagGoal Goal(void) { return BagGoal::None; }
        void Tab(int, bool = false) { s_told++; }
        void Open(int, u16) { s_told++; Then(BagMode::Menu, s_shop ? YesNo : ItemMenu); }
        void Close(void) { s_told++; }
        // Every entry but Cancel asks (a toss, a Repel that still works, ...).
        bool ChoiceChanged(void) const { return false; }
        void Choose(int i, int = -1, u16 = 0)
        {
            s_told++;
            if (i >= 0 && i < (int)s_game.commands.size() && s_game.commands[i] == BagCommand::Cancel) Then(BagMode::List, {});
            else Then(BagMode::Menu, YesNo);
        }
        void Pick(int, u16 = 0) { s_told++; }
        void Answer(bool yes, u16 = 0) { s_told++; (yes ? s_yes : s_no)++; Then(BagMode::List, {}); }
        void Cancel(bool = false) { s_told++; Then(BagMode::List, {}); }
        bool Walking(void) { return false; }
        bool Opening(void) { return false; }
        bool StopWalk(std::vector<std::string> &) { return false; }
    } s_driver;
    static std::string NameOr(u16 id) { return "Item " + N(id); }
    static std::string BagUnreadSay(u8) { return ""; }
    static void SetStatus(const std::string &, const std::string &, bool, u32) {}
    static int CountOf(const BagGame &, u16) { return 1; }
    static void ReadPartyNow(u32) {}
    static int ReadParty(u32) { return 0; }
    static void MenuClosing(void) {}
    static u32 CaptureRealHeld(void) { return 0; }
    static u32 CaptureRealPressed(void) { return 0; }
    // The pocket change (Bag.cpp's state for BagList.hpp's BagTurn and BagRead.hpp's rows from MyItem): the real ones. No
    // MyItem here: GameMemory reads nothing and s_pockets stays unread, as before Bag.cpp's first ReadBagGame, so no rows are
    // predicted. The fake driver's Tab never turns the game's tab, nor has a Tab goal: a turn is Lost on its next Update.
    static BagTurn s_turn;
    static u32 s_rowsSeen = 0, s_rowsBad = 0;
    static int s_tabIndex[BagTabCount] = { -1, -1, -1, -1, -1, -1, -1, -1 };
    static bool s_slideIn = false;
    static BagPocketCopy s_copy;
    static BagPockets s_pockets;
    static BagMemory GameMemory(void) { return BagMemory(); }
#include "build/bag_taps.inc"
    static bool s_sell = false;             // Bag.cpp's s_sellCounter: the shop's question is up, on its card
    static bool s_fingerWas = false;
    static int s_emptyMenu = 0;             // Bag.cpp's s_emptyMenuFrames
    static size_t s_priceAt = 0;            // the keys given before the price came up
    // A frame of Bag.cpp's BagUpdate, from where it reads the game: what is shown, who takes the taps.
    static void Frame(void)
    {
        s_frames++;
        std::vector<std::string> log;
        if (s_in > 0 && --s_in == 0)
        {
            s_game.mode = s_next; s_game.commands = s_nextCommands;
            if (s_shop && s_game.YesNo()) { s_price = true; s_choices = { "Yes", "No" }; s_priceAt = s_sent.size(); }
        }
        // Bag.cpp's BagUpdate: the pocket change's end, before the finger and the keys.
        if (s_turn.Update(s_game, s_driver.Goal() == BagGoal::Tab, s_frames) == BagTurn::Event::In) CheckRows(log);
        s_top = BagListTop(s_top, s_cursor, (int)s_game.items.size(), ListRows());
        WalkStopped(false, log);            // FollowGame's
        // A menu without entries is the game's own screen (its how-many counter): it takes over after 8 frames.
        s_emptyMenu = s_game.mode == BagMode::Menu && s_game.commands.empty() ? s_emptyMenu + 1 : 0;
        if (s_sell && (s_game.mode == BagMode::List || s_game.mode == BagMode::Pick)) s_sell = false;
        std::string price, rest;
        if (!s_sell && s_game.YesNo() && !s_flow.active && SellMessage(price, rest)) s_sell = true;
        const bool aside = s_emptyMenu >= 8 || s_sell;
        const bool sellCard = Styled() && s_sell;
        const bool shown = !aside || sellCard;
        const bool interactive = shown && !sellCard;
        // The game's own counter has the finger: its OK, and the game asks.
        const bool began = s_touch && !s_fingerWas;
        s_fingerWas = s_touch;
        if (aside && !s_sell && began && s_in == 0) Then(BagMode::Menu, YesNo);
        s_takesTaps = interactive;
        FollowFinger(interactive, log);
        if (interactive) HandleInput(0, log);
        if (shown)
        {
            s_view.mode = s_game.mode; s_view.look = s_look; s_view.items = s_game.items; s_view.cursor = s_cursor; s_view.top = s_top;
            s_view.tab = s_game.tab; s_view.tabs = s_game.tabs; s_view.commands = s_game.commands; s_view.party = s_party; s_view.menuCursor = s_menuCursor;
            s_view.ask = s_game.mode == BagMode::Menu && !s_sell ? (s_game.YesNo() ? BagAsk::YesNo : BagAsk::Do) : BagAsk::None;
            s_view.sell = BagSellCard();
            if (s_sell)
            {
                s_view.sell.on = true;
                SellMessage(s_view.sell.line1, s_view.sell.line2);
                FieldChoices(s_view.sell.choices, s_view.sell.cursor);
            }
        }
        const bool cardTaps = Styled() && shown && !interactive;
        if (cardTaps) s_takesTaps = true;
        CardTaps(cardTaps, log);
    }
    // `mode`: List, or Menu (the item menu); `counter`: the game's own counter is up instead.
    static void Start(PartyLook look, BagMode mode, bool counter, bool shop, int late)
    {
        s_touch = false;
        s_look = look; s_game = BagGame(); s_view = BagView(); s_game.mode = mode; s_game.tab = 0; s_game.items.assign(20, BagItem());
        s_game.commands = mode == BagMode::Menu && !counter ? ItemMenu : std::vector<u8>();
        s_cursor = s_top = s_menuCursor = 0; s_flow = Flow(); s_wantTab = -1; s_in = 0; s_slow = late; s_shop = shop;
        s_sell = s_price = false; s_choices.clear(); s_emptyMenu = 0;
        s_party.assign(6, BagMon());
        for (BagMon &m : s_party) { m.name = "Rowlet"; m.hp = m.maxHp = 20; }
        Rest(Frame, 60);
        s_told = s_yes = s_no = 0;
        s_sent.clear(); s_priceAt = 0;
    }
    static std::string Look(PartyLook look) { return look == PartyLook::Current ? "Current" : look == PartyLook::Edge ? "Alola Edge" : "Honeycomb"; }
    // The item menu's Use or Give (or a toss), and the game asks Yes or No: never answered by the second half of a double tap.
    static void Ask(void)
    {
        UI::Record::BlockForTest().hostFlags = TouchOn;
        for (PartyLook look : { PartyLook::Current, PartyLook::Edge, PartyLook::Honeycomb })
        {
            int opened = 0;
            for (int late : { 1, 6, 14 })
                for (int y = 2; y < 240; y += 9)
                    for (int x = 4; x < 400; x += 18)
                    {
                        Start(look, BagMode::Menu, false, false, late);
                        Taps(Frame, (float)x, (float)y, 1, 40);
                        if (!s_game.YesNo() || s_told != 1) continue;
                        opened++;
                        for (int gap : Gaps)
                        {
                            s_what = "Bag, " + Look(look) + ", asked after " + N(late) + ", at " + N(x) + "," + N(y) + ", gap " + N(gap);
                            Start(look, BagMode::Menu, false, false, late);
                            Taps(Frame, (float)x, (float)y, 2, gap);
                            Rest(Frame, 40);
                            Check(s_game.YesNo() && s_yes + s_no == 0, "answered: yes " + N(s_yes) + ", no " + N(s_no));
                        }
                        if (late != 6) continue;
                        // In its own time an answer counts.
                        s_what = "Bag, " + Look(look) + ", at " + N(x) + "," + N(y) + ", a later tap";
                        int most = 0;
                        for (int v = 2; v < 240 && most == 0; v += 9) for (int u = 4; u < 400 && most == 0; u += 18)
                        {
                            if ((u + v) % 5) continue;
                            Start(look, BagMode::Menu, false, false, late);
                            Taps(Frame, (float)x, (float)y, 1, 45);
                            Taps(Frame, (float)u, (float)v, 1, 20);
                            Rest(Frame, 30);
                            most = s_yes + s_no;
                        }
                        Check(most == 1, "no later tap answers");
                    }
            s_what = "Bag, " + Look(look);
            Check(opened > 0, "no place asks");
        }
    }
    // The game's own counter first (the panel shows it, the finger is the game's): its OK, and the HD Bag's Yes / No is back under
    // the finger.
    static void Counter(void)
    {
        UI::Record::BlockForTest().hostFlags = TouchOn;
        for (PartyLook look : { PartyLook::Current, PartyLook::Edge, PartyLook::Honeycomb })
        {
            int answered = 0;
            for (int late : { 1, 6, 14 })
                for (int y = 4; y < 240; y += 18)
                    for (int x = 6; x < 400; x += 36)
                    {
                        for (int gap : Gaps)
                        {
                            s_what = "Bag, " + Look(look) + ", the game's counter, asked after " + N(late) + ", at " + N(x) + "," + N(y) + ", gap " + N(gap);
                            Start(look, BagMode::Menu, true, false, late);
                            Taps(Frame, (float)x, (float)y, 2, gap);
                            Rest(Frame, 40);
                            Check(s_game.YesNo() && s_yes + s_no == 0, "answered: yes " + N(s_yes) + ", no " + N(s_no));
                        }
                        if (late != 6 || answered > 0) continue;
                        for (int v = 2; v < 240 && answered == 0; v += 9) for (int u = 4; u < 400 && answered == 0; u += 18)
                        {
                            if ((u + v) % 5) continue;
                            Start(look, BagMode::Menu, true, false, late);
                            Taps(Frame, (float)x, (float)y, 1, 45);
                            Taps(Frame, (float)u, (float)v, 1, 20);
                            Rest(Frame, 30);
                            answered = s_yes + s_no;
                        }
                    }
            s_what = "Bag, " + Look(look) + ", the game's counter";
            Check(answered == 1, "no later tap answers");
        }
    }
    // Selling one of an item (Alola Edge, Honeycomb): the tap on the item, and the shop asks its price at once, on the Bag's card.
    static void SellOne(void)
    {
        UI::Record::BlockForTest().hostFlags = TouchOn;
        const auto said = [] { int n = 0; for (size_t i = s_priceAt; i < s_sent.size(); i++) n++; return n; };
        for (PartyLook look : { PartyLook::Edge, PartyLook::Honeycomb })
        {
            int opened = 0, sold = 0;
            for (int late : { 1, 6, 14 })
                for (int y = 2; y < 240; y += 9)
                    for (int x = 4; x < 400; x += 18)
                    {
                        Start(look, BagMode::List, false, true, late);
                        Taps(Frame, (float)x, (float)y, 1, 40);
                        if (!s_sell || !s_view.sell.on || s_told != 1) continue;
                        opened++;
                        for (int gap : Gaps)
                        {
                            s_what = "Bag, " + Look(look) + ", the price after " + N(late) + ", at " + N(x) + "," + N(y) + ", gap " + N(gap);
                            Start(look, BagMode::List, false, true, late);
                            Taps(Frame, (float)x, (float)y, 2, gap);
                            Rest(Frame, 40);
                            Check(s_sell && said() == 0, N(said()) + " keys to the price");
                        }
                        if (late != 6 || sold > 0) continue;
                        for (int v = 2; v < 240 && sold == 0; v += 9) for (int u = 4; u < 400 && sold == 0; u += 18)
                        {
                            if ((u + v) % 5) continue;
                            Start(look, BagMode::List, false, true, late);
                            Taps(Frame, (float)x, (float)y, 1, 45);
                            Taps(Frame, (float)u, (float)v, 1, 30);
                            Rest(Frame, 30);
                            for (size_t i = s_priceAt; i < s_sent.size(); i++) sold += (s_sent[i] & KEY_A) != 0;
                        }
                    }
            s_what = "Bag, " + Look(look) + ", selling one";
            Check(opened > 0, "no place asks the price");
            Check(sold > 0, "no later tap answers");
        }
        s_choices.clear(); s_price = false;
    }
}

// --- The PC, Alola Edge and Honeycomb: "Release" on the slot menu, then "Release Pikachu?" ---
namespace pc
{
    static BoxesView s_view;
    static struct { u32 listenerVt = 0; } s_game;
    static struct { bool Step(bool, int, int, int, int, int &) { return false; } int x = 0, y = 0; } s_listDrag;    // the Box List isn't up
    static bool OnlineTradeBoxActive(void) { return false; }
    static u32 CaptureRealPressed(void) { return 0; }
    static u32 CaptureRealHeld(void) { return 0; }
    static bool GameLIsA(void) { return false; }
    static u32 s_kept = 0;              // what the game doesn't get: never a key of a tap
    static bool s_shown = true, s_behind = false;
    static u32 s_navPressFrames = 0;
    static void ButtonsActionSet(u32 keys) { s_sent.push_back(keys); s_behind = true; }     // its A goes in behind the capture
    static void InputCaptureBegin(u32 keys, bool, bool) { s_kept = keys; }
    static void InputCaptureEnd(void) { s_kept = 0; }
    static bool s_dirty = false;
    static constexpr u32 BoxCroMessage = 7;
    static bool Styled(const BoxesView &v) { return v.look != PartyLook::Current; }
    static u32 NavKeys(u32 dirs)
    {
        return (dirs & BoxNavUp ? (u32)KEY_DUP : 0u) | (dirs & BoxNavDown ? (u32)KEY_DDOWN : 0u) | (dirs & BoxNavLeft ? (u32)KEY_DLEFT : 0u) | (dirs & BoxNavRight ? (u32)KEY_DRIGHT : 0u);
    }
#include "build/pc_card_taps.inc"
    static const std::vector<std::string> Menu = { "Move", "Summary", "Held item", "Marking", "Release", "Cancel" }, Question = { "Yes", "No" };
    static int s_in = 0, s_late = 6, s_onQuestion = 0, s_answers = 0;
    static size_t s_seen = 0;
    // The game: its cursor follows the D-pad; A on Release asks, A on the question answers it; B closes.
    static void Game(void)
    {
        for (; s_seen < s_sent.size(); s_seen++)
        {
            const u32 key = s_sent[s_seen];
            const bool asked = s_pcList == Question;
            if (asked) s_onQuestion++;
            if (key & KEY_A)
            {
                if (asked) s_answers++;
                else if (s_pcList == Menu && s_pcAt == 4) s_in = std::max(1, s_late);
                s_pcList.clear(); s_pcLine.clear();
            }
            else if (key & KEY_B) { s_pcList.clear(); s_pcLine.clear(); }
            else if (!s_pcList.empty())
                s_pcAt = std::max(0, std::min((int)s_pcList.size() - 1, s_pcAt + ((key & KEY_DDOWN) ? 1 : (key & KEY_DUP) ? -1 : 0)));
        }
        if (s_in > 0 && --s_in == 0) { s_pcList = Question; s_pcLine = "Release Pikachu?"; s_pcAt = 0; }
    }
    // A frame of Boxes.cpp's BoxesUpdate while the game's menu is up over the boxes (its mode Modal: not ours to own).
    static void Frame(void)
    {
        std::vector<std::string> log;
        s_card = CardNow();
        if (Styled(s_view) && s_view.card != s_card) { s_view.card = s_card; s_dirty = true; }
        s_takesTaps = s_card.kind != BoxCard::None && UI::Record::HostTapsOnPicture() && GetPanelMode() == PanelMode::Off;
        const BoxesHit hit = TappedHit();
        const size_t sent = s_sent.size();
        s_behind = false;
        CardInput(hit, s_tapped, log);
        CardCapture(CardKeeps());
        if (s_sent.size() > sent && !s_behind) Check((s_sent.back() & s_kept) == 0, "our own press is kept from the game");
        Game();
    }
    static void Start(UiStyle style, int late)
    {
        s_touch = false;
        s_pcList.clear(); s_pcLine.clear(); s_in = 0;
        Rest(Frame, 5);                     // nothing up: what the last one was doing ends
        s_view = BoxesView();
        s_view.look = BoxesLookFor(style, UI::Record::HostActive() && UI::Record::HostDrawsSlices());
        s_view.mode = BoxMode::Modal;
        s_pcList = Menu; s_pcLine = "What would you like to do with Pikachu?"; s_pcAt = 4;     // the cursor on Release
        s_late = late;
        Rest(Frame, 60);
        s_sent.clear(); s_seen = 0; s_onQuestion = s_answers = 0;
    }
    static void Run(void)
    {
        UI::Record::BlockForTest().hostFlags = TouchOn;
        for (UiStyle style : { UiStyle::AlolaEdge, UiStyle::Honeycomb })
        {
            const std::string look = style == UiStyle::Honeycomb ? "Honeycomb" : "Alola Edge";
            int opened = 0, later = 0;
            for (int late : { 1, 6, 14 })
                for (int y = 2; y < 240; y += 9)
                    for (int x = 4; x < 400; x += 18)
                    {
                        Start(style, late);
                        Check(Styled(s_view) && s_card.kind == BoxCard::Menu, "the menu isn't up in this look");
                        Taps(Frame, (float)x, (float)y, 1, 40);
                        if (s_pcList != Question || s_onQuestion != 0) continue;
                        opened++;
                        for (int gap : Gaps)
                        {
                            s_what = "PC, " + look + ", asked after " + N(late) + ", at " + N(x) + "," + N(y) + ", gap " + N(gap);
                            Start(style, late);
                            Taps(Frame, (float)x, (float)y, 2, gap);
                            Rest(Frame, 40);
                            Check(s_pcList == Question && s_onQuestion == 0, N(s_onQuestion) + " keys to the question");
                        }
                        if (late != 6 || later > 0) continue;
                        for (int v = 2; v < 240 && later == 0; v += 9) for (int u = 4; u < 400 && later == 0; u += 18)
                        {
                            if ((u + v) % 5) continue;
                            Start(style, late);
                            Taps(Frame, (float)x, (float)y, 1, 45);
                            Taps(Frame, (float)u, (float)v, 1, 30);
                            Rest(Frame, 30);
                            later = s_answers;
                        }
                    }
            s_what = "PC, " + look;
            Check(opened > 0, "no place asks");
            Check(later > 0, "no later tap answers");
        }
        s_pcList.clear(); s_pcLine.clear();
        Rest(Frame, 5);
    }
}

// --- Move learning: the move to forget, then its check ("Forget Pound and learn Peck?") ---
namespace learn
{
    using namespace OneScreen::Screens;
    static MoveLearnMenu s_menu;
    static LearnSnapshot s_snap;
    static bool s_takesTaps = false;
    static Mutex s_promptLock;
    static std::vector<UI::Theme::PromptHit> s_prompts;
    static u32 s_held = 0, s_heldWas = 0;   // the keys the player holds, and those of the frame before
    static bool s_lIsA = false;
    static u32 CaptureRealHeld(void) { return s_held; }
    static bool GameLIsA(void) { return s_lIsA; }
    // MoveLearnUpdate's taps and keys (MoveLearn.cpp): what the menu gets this frame.
    static u32 TapKeys(bool inBattle, bool running, u32 pressed, std::vector<std::string> &log)
    {
#include "build/learn_taps.inc"
        return learnKeys | tapKeys;
    }
    // MoveLearnOnScreen: the hints of the two looks, as the page is drawn (once for each page: Menu Motion Off).
    static std::vector<UI::Theme::PromptHit> Hints(void)
    {
        static std::map<std::string, std::vector<UI::Theme::PromptHit>> drawn;
        const std::string key = std::to_string((int)GetSettings().uiStyle) + "\n" + s_menu.DrawKey(s_snap);
        const auto known = drawn.find(key);
        if (known != drawn.end()) return known->second;
        std::vector<UI::Theme::PromptHit> hits;
        UI::Record::Init();
        static std::vector<u8> pixels(400 * 240 * 3, 0);
        static int owner = 0;
        const int slot = UI::Record::Begin(&owner, UI::Rect{ 0, 0, 400, 240 }, 0);
        UI::Canvas canvas(UI::Surface{ pixels.data(), 3, 400 * 3, UI::PixelFormat::BGR8, 400, 240 });
        canvas.SetRecord(slot);
        UI::Theme::CapturePrompts(&hits);
        s_menu.Draw(canvas, s_snap);
        UI::Theme::CapturePrompts(nullptr);
        UI::Record::Hide(&owner);
        drawn[key] = hits;
        return hits;
    }
    static int s_actions = 0;               // what was sent to the game: a move forgotten, or the new one given up
    static bool s_acting = false;
    static std::string s_drawn;
    static void Frame(void)
    {
        std::vector<std::string> log;
        const Settings st = GetSettings();
        s_snap.uiStyle = st.uiStyle;
        s_snap.reducedMotion = st.reducedMotion;
        s_snap.nowMs = st.menuMotion == 2 ? 0 : std::max<u32>(1, (u32)osGetTime());
        s_snap.actionRunning = s_acting;
        const u32 tapKeys = TapKeys(true, s_acting, s_held & ~s_heldWas, log);
        s_heldWas = s_held;
        const LearnOutput out = s_menu.Update(s_snap, tapKeys);
        if (out.action != nullptr) { s_actions++; s_acting = true; }
        const std::string key = s_menu.Visible() ? s_menu.DrawKey(s_snap) : std::string();
        if (key != s_drawn)
        {
            s_drawn = key;
            s_promptLock.Lock();
            s_prompts = s_menu.Styled() && s_menu.Visible() ? Hints() : std::vector<UI::Theme::PromptHit>();
            s_promptLock.Unlock();
        }
    }
    static LearnMove Move(u16 id, const char *name, u8 type, u8 category, u8 power, u8 pp)
    {
        LearnMove m;
        m.move = id; m.name = name; m.type = type; m.category = category; m.power = power; m.accuracy = 100; m.pp = m.maxPp = pp;
        return m;
    }
    // The game asks (its question, or its list): Buneary knows four moves and wants a fifth.
    static void Start(UiStyle style, bool field, bool settle = true)
    {
        Settings st = GetSettings();
        st.uiStyle = style; st.menuMotion = 2; st.reducedMotion = true;
        SetSettings(st);
        s_touch = false;
        s_menu = MoveLearnMenu();
        s_snap = LearnSnapshot();
        s_snap.stage = LearnStage::Ask;
        s_snap.field = field;
        s_snap.monName = "Buneary"; s_snap.level = 20;
        s_snap.moves[0] = Move(111, "Defense Curl", 0, 0, 0, 40);
        s_snap.moves[1] = Move(150, "Splash", 0, 0, 0, 40);
        s_snap.moves[2] = Move(1, "Pound", 0, 1, 40, 35);
        s_snap.moves[3] = Move(193, "Foresight", 0, 0, 0, 40);
        s_snap.moveCount = 4;
        s_snap.newMove = Move(608, "Baby-Doll Eyes", 17, 0, 0, 30);
        s_snap.scale = 1.f;
        s_acting = false; s_actions = 0; s_drawn.clear(); s_prompts.clear();
        s_held = s_heldWas = 0;
        if (settle) Rest(Frame, (int)MoveLearnMenu::ShowFrames + 40);
    }
    // `key` for 3 frames, let go for `gap`, `times` times.
    static void Presses(u32 key, int gap, int times)
    {
        for (int t = 0; t < times; t++) { s_held = key; Rest(Frame, 3); s_held = 0; Rest(Frame, gap); }
    }
    // Keys: A pressed quickly from the last message on forgot the first move, 42 frames after the question.
    static void Keys(void)
    {
        UI::Record::BlockForTest().hostFlags = TouchOn;
        for (UiStyle style : { UiStyle::Current, UiStyle::AlolaEdge, UiStyle::Honeycomb })
            for (bool field : { false, true })
                for (u32 key : { (u32)KEY_A, (u32)KEY_L })
                {
                    s_lIsA = key == KEY_L;
                    const std::string look = "keys, look " + N((int)style) + (field ? ", TM" : ", battle") + (key == KEY_L ? ", L = A" : "");
                    for (int gap : { 1, 3, 6, 11, 17 })
                    {
                        s_what = look + ", gap " + N(gap);
                        Start(style, field, false);
                        Presses(key, gap, 200);
                        Check(s_menu.Page() == LearnPage::Choose && s_actions == 0, "pressed on and on: page " + N((int)s_menu.Page()) + ", sent " + N(s_actions));
                        // The same on the check itself.
                        Start(style, field);
                        Presses(key, gap, 200);
                        Check(s_menu.Page() == LearnPage::Confirm && s_actions == 0, "on the check: page " + N((int)s_menu.Page()) + ", sent " + N(s_actions));
                    }
                    s_what = look + ", held";
                    Start(style, field, false);
                    s_held = key; Rest(Frame, 300);
                    Check(s_menu.Page() == LearnPage::Choose && s_actions == 0, "held from the message on");
                    // Calm presses do what they say; directions and B wait for nothing.
                    s_what = look + ", calm";
                    Start(style, field);
                    Presses(KEY_DDOWN, 2, 2);
                    Check(s_menu.Cursor() == 2, "Down twice, quickly");
                    Presses(key, 3, 1);
                    Check(s_menu.Page() == LearnPage::Confirm, "A opens the check");
                    Presses(KEY_B, 3, 1);
                    Check(s_menu.Page() == LearnPage::Choose, "B at once");
                    Rest(Frame, 30);
                    Presses(key, 30, 2);
                    Check(s_actions == 1, "two calm A forget the move: sent " + N(s_actions));
                }
        s_lIsA = false;
    }
    static void Run(void)
    {
        UI::Record::BlockForTest().hostFlags = TouchOn;
        for (UiStyle style : { UiStyle::Current, UiStyle::AlolaEdge, UiStyle::Honeycomb })
            for (bool field : { false, true })
            {
                const std::string look = std::string(style == UiStyle::Current ? "Current" : style == UiStyle::AlolaEdge ? "Alola Edge" : "Honeycomb") + (field ? ", TM" : ", battle");
                int opened = 0, later = 0;
                for (int y = 2; y < 240; y += 8)
                    for (int x = 4; x < 400; x += 16)
                    {
                        Start(style, field);
                        s_what = "move learning, " + look;
                        Check(s_menu.Page() == LearnPage::Choose && s_menu.Styled() == (style != UiStyle::Current), "the list isn't up in this look");
                        Taps(Frame, (float)x, (float)y, 1, 40);
                        if (s_menu.Page() != LearnPage::Confirm || s_actions != 0) continue;
                        opened++;
                        for (int gap : Gaps)
                        {
                            s_what = "move learning, " + look + ", at " + N(x) + "," + N(y) + ", gap " + N(gap);
                            Start(style, field);
                            Taps(Frame, (float)x, (float)y, 2, gap);
                            Rest(Frame, 40);
                            Check(s_menu.Page() == LearnPage::Confirm && s_actions == 0, N(s_actions) + " sent, page " + N((int)s_menu.Page()));
                        }
                        if (later > 0) continue;
                        for (int v = 2; v < 240 && later == 0; v += 8) for (int u = 4; u < 400 && later == 0; u += 16)
                        {
                            if ((u + v) % 5) continue;
                            Start(style, field);
                            Taps(Frame, (float)x, (float)y, 1, 45);
                            Taps(Frame, (float)u, (float)v, 1, 30);
                            Rest(Frame, 30);
                            later = s_actions;
                        }
                    }
                s_what = "move learning, " + look;
                Check(opened > 0, "no place opens the check");
                Check(later == 1, "no later tap answers the check");
                std::printf("  move learning, %s: %d places open the check\n", look.c_str(), opened);
            }
    }
}

int main(int argc, char **argv)
{
    UI::Record::Init();
    s_stubBusy = false;
    s_stubMs = 100000;
    const struct { const char *name; void (*run)(void); } parts[] = {
        { "ASK", bag::Ask }, { "COUNTER", bag::Counter }, { "SELLONE", bag::SellOne }, { "PC", pc::Run }, { "LEARN", learn::Run }, { "LEARNKEYS", learn::Keys } };
    for (const auto &p : parts)
    {
        if (argc > 1 && std::strcmp(argv[1], p.name) != 0) continue;
        const int checks = s_checks, fail = s_fail;
        s_fail = 0;
        p.run();
        std::printf("loss_double_tap_test %s: %d checks, %d failed\n", p.name, s_checks - checks, s_fail);
        s_fail += fail;
    }
    return s_fail != 0;
}
