// The money in the Poke Mart, on the screen exactly once on every frame. Drives the real
// Screens/FieldChoice.cpp (the money window) and Screens/ShopScreen.cpp (the buy page) the way the plugin does: their
// updates on the plugin's thread, their drawing in the OSD callback, one after the other. The game here takes its
// window away and brings it back a few frames beside the page, updates land between the two drawings, and locks are busy.
#include <algorithm>
#include <cstring>
#include <functional>
#include <random>

#include "ActionQueue.hpp"
#include "Buttons.hpp"
#include "Cursor.hpp"
#include "QuickSave.hpp"
#include "Screens/Bag.hpp"
#include "Screens/BattleScreen.hpp"
#include "Screens/Boxes.hpp"
#include "Screens/Dialogue.hpp"
#include "Screens/PartyMenu.hpp"
#include "Screens/ShopStyled.hpp"
#include "Settings.hpp"
#include "UI/Design.hpp"
#include "UI/Device.hpp"
#include "UI/Layer.hpp"
#include "UI/PokeIcons.hpp"
#include "UI/Record.hpp"
#include "UI/ScreenBuffer.hpp"
#include "Widescreen.hpp"

u64 g_hostMs = 5000;
bool (*CTRPluginFramework::Mutex::s_busy)(void) = nullptr;
static int checks = 0, failures = 0;
#define CHECK(cond) do { checks++; if (!(cond)) { failures++; if (failures < 25) std::printf("FAIL %d: %s\n", __LINE__, #cond); } } while (0)

// The game.
struct Game
{
    std::vector<std::string> list;
    int cursor = -1;
    std::string window;         // its money window
    bool page = false, talk = false;
    std::string pageMoney, amount;
    int row = 0;
};
static Game s_game;
static std::string s_code = "en";       // as Lang::Code: the language in use
static bool s_tapped = false;
static float s_tapX = 0.f, s_tapY = 0.f;
static std::vector<u32> s_keys;
static u8 s_pixels[400 * 240 * 3];

namespace OneScreen
{
    bool FieldChoices(std::vector<std::string> &labels, int &cursor) { labels = s_game.list; cursor = s_game.cursor; return !labels.empty(); }
    void FieldChoicesMore(bool &above, bool &below) { above = below = false; }
    bool ShopMoney(std::string &money) { money = s_game.window; return !money.empty(); }
    bool ShopScreenText(ShopText &t)
    {
        if (!s_game.page) return false;
        for (int i = 0; i < 4; i++) { t.names[i] = "Item " + std::to_string(i); t.prices[i] = "$200"; t.rowY[i] = -20.f * i; }
        t.cursorY = -20.f * s_game.row;
        t.money = s_game.pageMoney; t.inBag = "3"; t.description = "What it does.";
        t.amount = s_game.amount; t.total = s_game.amount.empty() ? "" : "$600";
        return true;
    }
    bool ButtonChoices(std::vector<std::string> &, int &) { return false; }
    bool BattleScreenCatchQuestion(void) { return false; }
    bool BoxesMenuUp(void) { return false; }
    bool BoxesStyledShown(void) { return false; }
    bool QuickSaveRunning(void) { return false; }
    bool InputModalBlocks(void) { return false; }        // Buttons.cpp: no modal menu is up
    void SetButtonListHidden(bool) {}
    void SetFieldChoiceHidden(bool) {}
    bool DialogueNow(std::string &, std::string &) { return false; }
    void SetShopHidden(bool) {}
    void ButtonsPress(u32 keys, u32) { s_keys.push_back(keys); }
    bool CaptureRealTouch(u32 &, u32 &) { return s_tapped; }
    void CursorHideTouch(u32, bool) {}
    void TouchToLayer(u32, u32, float &x, float &y) { x = s_tapX; y = s_tapY; }
    bool BagSellCounterActive(void) { return false; }
    bool SellCounterText(std::string &, std::string &, std::string &) { return false; }
    bool SellMessage(std::string &, std::string &) { return false; }
    bool DialogueDrawn(void) { return s_game.talk; }
    namespace Lang
    {
        const char *Get(const char *, const char *english) { return english; }
        std::string Code(void) { return s_code; }   // the shop's amounts are grouped for it (Lang::Regroup)
        std::string Fill(std::string text, std::initializer_list<std::pair<const char *, std::string>>) { return text; }
    }
    namespace UI { namespace Icons
    {
        void Lock(void) {}
        void Unlock(void) {}
        const PokeIcon *Find(u16) { return nullptr; }
        u16 Index(u16, u8, u8, bool) { return 0; }
    } }
    UI::Surface SurfaceFromScreen(const CTRPluginFramework::Screen &)
    {
        return UI::Surface{ s_pixels, 3, 400 * 3, UI::PixelFormat::BGR8, 400, 240 };
    }
}
using namespace OneScreen;

// What the host shows: every text of every layer that is up.
static std::vector<std::string> Texts(void)
{
    std::vector<std::string> out;
    for (const UI::Record::Slot &s : UI::Record::BlockForTest().slot)
        for (u32 at = 0; at + 4 <= s.used;)
        {
            const u8 *d = s.data + at;
            if (d[1] == 0) break;
            if (d[0] == UI::Record::OpText2) out.push_back(std::string((const char *)d + 24, d[3]));
            else if (d[0] == UI::Record::OpText) out.push_back(std::string((const char *)d + 20, d[3]));
            at += d[1] * 4u;
        }
    return out;
}
static int Count(const std::vector<std::string> &texts, const std::string &part)
{
    int n = 0;
    for (const std::string &t : texts) n += t.find(part) != std::string::npos;
    return n;
}
static u32 Presents(void)
{
    u32 n = 0;
    for (const UI::Record::Slot &s : UI::Record::BlockForTest().slot) n += s.seq;
    return n;
}

static std::mt19937 s_random(48);
static int Dice(int n) { return (int)(s_random() % (u32)n); }
static int s_busyShare = 0;
// Busy now and then, at most four times running.
static bool Busy(void)
{
    static int s_row = 0;
    s_row = s_busyShare > 0 && s_row < 4 && Dice(100) < s_busyShare ? s_row + 1 : 0;
    return s_row > 0;
}

static const CTRPluginFramework::Screen Top;
static void Tick(void) { FieldChoiceUpdate(SceneField); ShopUpdate(SceneField); }
// One picture. `between`: the plugin's thread gets a turn between the two drawings, or half of one.
static void Frame(int between)
{
    g_hostMs += 17;
    if (between == 2) FieldChoiceUpdate(SceneField);
    FieldChoiceOnScreen(Top);
    if (between == 1) Tick();
    if (between == 2) ShopUpdate(SceneField);
    ShopOnScreen(Top);
    if (between == 0) Tick();
}

// A visit: Buy / Sell with the window, the page, an amount, Yes / No, back. `gap`: frames between the game's window and
// its page, less than nothing: both at once.
struct Step { Game game; int frames; };
static std::vector<Step> Visit(int gap)
{
    std::vector<Step> steps;
    Game talk;
    talk.window = "$128,450"; talk.talk = true;
    Game menu = talk;
    menu.list = { "Buy", "Sell", "No thanks" }; menu.cursor = 0;
    Game page;
    page.page = true; page.pageMoney = "$128,450";
    Game none;
    Game both = page;
    both.window = "$128,450";
    Game count = page;
    count.amount = "3"; count.talk = true;
    Game ask = count;
    ask.list = { "Yes", "No" }; ask.cursor = 0;
    const auto turn = [&] { if (gap > 0) steps.push_back({ none, gap }); else if (gap < 0) steps.push_back({ both, -gap }); };
    steps.push_back({ talk, 20 });
    steps.push_back({ menu, 20 });
    turn();
    steps.push_back({ page, 25 });
    steps.push_back({ count, 15 });
    steps.push_back({ ask, 15 });
    steps.push_back({ count, 5 });
    steps.push_back({ page, 20 });
    turn();
    steps.push_back({ talk, 20 });
    steps.push_back({ menu, 40 });
    return steps;
}
static void Look(int style)
{
    Settings s = GetSettings();
    s.uiStyle = style == 0 ? UiStyle::Current : style == 1 ? UiStyle::AlolaEdge : UiStyle::Honeycomb;
    SetSettings(s);
}
// Out of the shop, everything down.
static void Leave(void)
{
    s_busyShare = 0;
    s_game = Game();
    for (int i = 0; i < 60; i++) { Tick(); Frame(0); }
    CHECK(Texts().empty());
}

static void MoneyOnce(int style)
{
    Look(style);
    int frames = 0, pages = 0, windows = 0;
    for (int gap = -4; gap <= 8; gap++)
        for (int busy : { 0, 30, 70 })
            for (int turn = 0; turn < 4; turn++)
            {
                Leave();
                bool seen = false;
                s_busyShare = busy;
                for (const Step &step : Visit(gap))
                {
                    s_game = step.game;
                    for (int i = 0; i < step.frames; i++)
                    {
                        Frame(turn == 3 ? Dice(3) : turn);
                        const std::vector<std::string> t = Texts();
                        const int money = Count(t, "128,450");
                        seen = seen || money > 0;
                        if (seen) CHECK(money == 1);
                        CHECK(money <= 1);
                        frames++;
                        pages += Count(t, "Item 0") > 0; windows += money == 1 && Count(t, "Item 0") == 0;
                        // Never the list of before on the page.
                        if (Count(t, "Item 0") > 0) CHECK(Count(t, "No thanks") == 0);
                    }
                    CHECK(seen);
                }
                Leave();
            }
    CHECK(pages > 1000 && windows > 1000);
    std::printf("  look %d: %d frames, %d with the page, %d with the window, the money once on each\n", style, frames, pages, windows);
}

// A purchase: the new amount is on the page, then in the window, and never the old one after it.
static void Spent(int style)
{
    Look(style);
    Leave();
    bool fresh = false;
    for (Step step : Visit(3))
    {
        static int at = 0;
        if (++at > 7 && !step.game.window.empty()) step.game.window = "$127,850";
        if (at > 7 && step.game.page) step.game.pageMoney = "$127,850";
        s_game = step.game;
        for (int i = 0; i < step.frames; i++)
        {
            Frame(Dice(3));
            const std::vector<std::string> t = Texts();
            if (Count(t, "127,850") > 0) fresh = true;
            CHECK(!fresh || (Count(t, "128,450") == 0 && Count(t, "127,850") == 1));
        }
        if (at == (int)Visit(3).size()) at = 0;
    }
    CHECK(fresh);
    Leave();
}

// At rest nothing is recorded again; the page doesn't come in twice after a gap in what is read.
static void AtRest(int style)
{
    Look(style);
    Leave();
    s_game = Game();
    s_game.page = true; s_game.pageMoney = "$128,450";
    for (int i = 0; i < 60; i++) Frame(0);
    u32 at = Presents();
    for (int i = 0; i < 60; i++) Frame(i % 3);
    CHECK(Presents() == at);
    s_game.page = false;
    for (int i = 0; i < 3; i++) Frame(0);
    s_game.page = true;
    for (int i = 0; i < 3; i++) Frame(0);
    at = Presents();
    for (int i = 0; i < 20; i++) Frame(0);
    CHECK(Presents() == at);
    // The description goes for the text box and the amount for Yes / No.
    CHECK(Count(Texts(), "What it does.") == 1);
    s_game.talk = true; s_game.amount = "03";
    for (int i = 0; i < 30; i++) Frame(0);
    CHECK(Count(Texts(), "What it does.") == 0 && Count(Texts(), "600") == 1);
    for (const std::string &t : Texts()) CHECK(t != "03");
    s_game.list = { "Yes", "No" }; s_game.cursor = 0;
    for (int i = 0; i < 30; i++) Frame(0);
    CHECK(Count(Texts(), "600") == 0 && Count(Texts(), "Yes") == 1);
    Leave();
}

// A tap: the game's own keys. (HostTouchSpansPicture; the page as ShopStyled draws it.)
static void Tap(float x, float y)
{
    Tick();
    g_hostMs += 500;            // not in a hurry: the amount box has to stand 400 ms
    s_keys.clear();
    s_tapX = (x - 60.f) / 4.5f; s_tapY = y / 4.5f;
    s_tapped = true;
    Tick();
    s_tapped = false;
    for (int i = 0; i < 60; i++) Tick();
}
static void Taps(int style)
{
    Look(style);
    Leave();
    UI::Record::BlockForTest().hostFlags |= UI::Record::HostTouchSpansPicture;
    s_game.page = true; s_game.pageMoney = "$128,450"; s_game.row = 1;
    for (int i = 0; i < 30; i++) Frame(0);
    const u32 up = CTRPluginFramework::Key::DPadUp, down = CTRPluginFramework::Key::DPadDown, a = CTRPluginFramework::Key::A;
    const auto row = [](int i) { return 131.f + 84.f * i + 36.f; };
    Tap(1300.f, row(3)); CHECK(s_keys == (std::vector<u32>{ down, down }));
    Tap(1300.f, row(0)); CHECK(s_keys == (std::vector<u32>{ up }));
    Tap(1300.f, row(1)); CHECK(s_keys == (std::vector<u32>{ a }));
    Tap(300.f, row(1)); CHECK(s_keys.empty());
    s_game.amount = "3";
    Tick();
    Tap(609.f, 590.f); CHECK(s_keys == (std::vector<u32>{ up }));
    Tap(609.f, 740.f); CHECK(s_keys == (std::vector<u32>{ down }));
    Tap(609.f, 650.f); CHECK(s_keys == (std::vector<u32>{ a }));
    Tap(1300.f, row(3)); CHECK(s_keys.empty());
    // Just answered: the list is still drawn and the amount box isn't, so no tap may reach it, until it is back.
    for (float y : { 590.f, 650.f, 740.f })
    {
        s_game.list = { "Yes", "No" }; s_game.cursor = 1;
        for (int i = 0; i < 40; i++) Frame(0);
        s_game.list.clear();
        for (int i = 0; i < 3; i++) Frame(0);
        CHECK(Count(Texts(), "Yes") == 1 && Count(Texts(), "600") == 0);
        s_keys.clear();
        s_tapX = (609.f - 60.f) / 4.5f; s_tapY = y / 4.5f;
        s_tapped = true;
        Frame(0);
        s_tapped = false;
        for (int i = 0; i < 40; i++) Frame(0);
        CHECK(s_keys.empty() && Count(Texts(), "600") == 1);
        Tap(609.f, y); CHECK(s_keys == (std::vector<u32>{ y < 600.f ? up : y > 700.f ? down : a }));
    }
    UI::Record::BlockForTest().hostFlags &= ~UI::Record::HostTouchSpansPicture;
    Leave();
}

// A tap in pictures: the clock runs on (Tap above holds it).
static void TapLive(float x, float y, int after)
{
    s_keys.clear();
    s_tapX = (x - 60.f) / 4.5f; s_tapY = y / 4.5f;
    s_tapped = true;
    Frame(0);
    s_tapped = false;
    for (int i = 0; i < after; i++) Frame(0);
}
// A double tap on the amount never buys: its Yes / No comes up where the amount box was.
static void DoubleTap(int style)
{
    Look(style);
    Leave();
    UI::Record::BlockForTest().hostFlags |= UI::Record::HostTouchSpansPicture;
    const u32 a = CTRPluginFramework::Key::A;
    for (int late : { 0, 3, 8, 14, 20 })            // pictures between the list coming up and the second tap
        for (float y : { 609.f, 625.f, 645.f, 665.f, 690.f, 710.f })
        {
            s_game = Game();
            s_game.page = true; s_game.pageMoney = "$128,450"; s_game.amount = "3"; s_game.talk = true;
            // A second: the last question's list is drawn a moment longer, and the amount box takes a tap 0.4 s after it does.
            for (int i = 0; i < 60; i++) Frame(0);
            // The tap counts once the finger has been off for ListDrag's LiftFrames (3); then A.
            TapLive(609.f, 650.f, 5);
            CHECK(s_keys == (std::vector<u32>{ a }));
            // The game asks "OK?" with Yes / No; the finger comes down again.
            s_game.list = { "Yes", "No" }; s_game.cursor = 0;
            for (int i = 0; i < late; i++) Frame(0);
            TapLive(609.f, y, 40);
            CHECK(std::find(s_keys.begin(), s_keys.end(), a) == s_keys.end());
        }
    // Once the list has been up a moment, a tap on it answers as before.
    s_game = Game();
    s_game.page = true; s_game.pageMoney = "$128,450"; s_game.amount = "3"; s_game.talk = true;
    s_game.list = { "Yes", "No" }; s_game.cursor = 0;
    for (int i = 0; i < 40; i++) Frame(0);
    TapLive(609.f, 625.f, 40);
    CHECK(s_keys == (std::vector<u32>{ a }));
    UI::Record::BlockForTest().hostFlags &= ~UI::Record::HostTouchSpansPicture;
    Leave();
}

// The page's money as the game writes it in each language (the French one with its narrow spaces, E07F): grouped as
// the player's language does (Lang::Regroup, as the passport and the X menu), the French spaces no longer lost.
static void Grouped(int style)
{
    Look(style);
    const std::string nb = "\xC2\xA0";
    const struct { const char *code, *game; std::string shown; } langs[] = {
        { "en", "$9,999,999", "9,999,999" }, { "de", "9.999.999 $", "9.999.999" }, { "es", "9.999.999 $", "9.999.999" }, { "it", "9.999.999 $", "9.999.999" },
        { "pt-BR", "$9,999,999", "9.999.999" }, { "fr", "9\xEE\x81\xBF" "999\xEE\x81\xBF" "999 $", "9" + nb + "999" + nb + "999" },
        { "fr", "9 999 999 $", "9" + nb + "999" + nb + "999" } };
    for (const auto &l : langs)
    {
        s_code = l.code;
        Leave();
        s_game.page = true; s_game.pageMoney = l.game;
        for (int i = 0; i < 30; i++) Frame(0);
        CHECK(Count(Texts(), l.shown) == 1);
        CHECK(Count(Texts(), "9999999") == 0);
        if (std::string(l.code) != "en") CHECK(Count(Texts(), "9,999,999") == 0);
    }
    s_code = "en";
    Leave();
}

int main(void)
{
    UI::Record::Init();
    UI::Record::BlockForTest().hostFlags = UI::Record::HostDraws | UI::Record::HostSlices;
    UI::ScreenBuffer::Init();
    CTRPluginFramework::Mutex::s_busy = Busy;
    for (int style : { 1, 2 })
    {
        MoneyOnce(style);
        Spent(style);
        AtRest(style);
        Taps(style);
        DoubleTap(style);
        Grouped(style);
    }
    std::printf("shop_money_test: %d checks, %d failed\n", checks, failures);
    return failures ? 1 : 0;
}
