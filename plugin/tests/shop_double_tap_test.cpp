// A double tap in the Poké Mart and on the classic selling card. The first tap opens "How many?" or the price;
// the second one, quick after it, must not take the amount or say Yes. Screens/ShopScreen.cpp runs whole, the test plays the game.
#include <cstdio>
#include <string>
#include <vector>

#include <3ds.h>
#include <CTRPluginFramework.hpp>

#include "Buttons.hpp"
#include "Cursor.hpp"
#include "Panel.hpp"
#include "Settings.hpp"
#include "UI/Device.hpp"
#include "UI/Record.hpp"
#include "UI/ScreenBuffer.hpp"
#include "UI/Theme.hpp"

namespace CTRPluginFramework
{
    enum Key : u32 { A = KEY_A, B = KEY_B, X = KEY_X, Y = KEY_Y, L = KEY_L, R = KEY_R, DPadUp = KEY_DUP, DPadDown = KEY_DDOWN, DPadLeft = KEY_DLEFT, DPadRight = KEY_DRIGHT };
}

static std::vector<u8> s_pixels(400 * 240 * 3, 0), s_buffer(OneScreen::UI::ScreenBuffer::Bytes, 0);
static bool s_finger = false;
static float s_fx = 0.f, s_fy = 0.f;
static u32 s_hiddenBy = 0;                      // who keeps the touch from the game
static OneScreen::PanelMode s_mode = OneScreen::PanelMode::Off;
static std::vector<u32> s_pressed;              // keys for the game

namespace OneScreen
{
    bool InputModalBlocks(void) { return false; }
    PanelMode GetPanelMode(void) { return s_mode; }
    void CursorHideTouch(u32 owner, bool hide) { s_hiddenBy = hide ? s_hiddenBy | owner : s_hiddenBy & ~owner; }
    bool CaptureRealTouch(u32 &, u32 &) { return s_finger; }
    void TouchToLayer(u32, u32, float &x, float &y) { x = s_fx; y = s_fy; }
    void ButtonsPress(u32 keys, u32) { s_pressed.push_back(keys); }
    UI::Surface SurfaceFromScreen(const CTRPluginFramework::Screen &) { return UI::Surface{ s_pixels.data(), 3, 400 * 3, UI::PixelFormat::BGR8, 400, 240 }; }
    u8 *UI::ScreenBuffer::Borrow(const char *, bool &fresh) { fresh = false; return s_buffer.data(); }
    void UI::ScreenBuffer::GiveBack(const char *) {}
}

static int s_failures = 0, s_checks = 0;
static std::string s_where;
#define CHECK(c) do { s_checks++; if (!(c)) { if (s_failures < 20) std::printf("FAIL %s:%d: %s (%s)\n", __FILE__, __LINE__, #c, s_where.c_str()); s_failures++; } } while (0)

static constexpr u32 Touching = OneScreen::UI::Record::HostDraws | OneScreen::UI::Record::HostSlices | OneScreen::UI::Record::HostTouchSpansPicture;
static void HostFlags(u32 flags) { OneScreen::UI::Record::BlockForTest().hostFlags = flags; }
static void Look(int look, int motion)          // 0 Current, 1 Alola Edge, 2 Honeycomb
{
    using namespace OneScreen;
    Settings st = GetSettings();
    st.uiStyle = look == 0 ? UiStyle::Current : look == 1 ? UiStyle::AlolaEdge : UiStyle::Honeycomb;
    st.menuMotion = (u8)motion; st.reducedMotion = motion != 0;
    SetSettings(st);
    s_where = "look " + std::to_string(look) + ", motion " + std::to_string(motion);
}

#include "Screens/Bag.hpp"
#include "Screens/Boxes.hpp"
#include "Screens/Dialogue.hpp"
#include "Widescreen.hpp"

#include "../Sources/Screens/ShopScreen.cpp"

static OneScreen::ShopText s_game;
static bool s_there = true, s_asking = false;
static bool s_selling = false;
static std::string s_sellAmount;
static std::vector<std::string> s_sellChoices;
namespace OneScreen
{
    bool BagSellCounterActive(void) { return s_selling; }
    bool SellCounterText(std::string &q, std::string &a, std::string &t) { q = "How many?"; a = s_sellAmount; t = "300"; return !s_sellAmount.empty(); }
    bool SellMessage(std::string &a, std::string &) { a = "I can pay 300."; return s_selling && s_sellAmount.empty(); }
    bool FieldChoices(std::vector<std::string> &labels, int &cursor) { labels = s_sellChoices; cursor = 0; return !labels.empty(); }
    bool FieldChoiceNow(std::vector<std::string> &, int &, bool &, bool &, bool &) { return s_asking; }
    bool FieldChoiceDrawn(void) { return s_asking; }
    bool DialogueDrawn(void) { return false; }
    bool ShopScreenText(ShopText &out) { out = s_game; return s_there; }
    void SetShopHidden(bool) {}
    void PressAnswer(AnswerTap::Press p) { if (p == AnswerTap::Press::A) ButtonsPress(KEY_A, 3); }
}
using namespace OneScreen;

static void Frame(void) { s_stubMs += 17; ShopUpdate(SceneField); ShopOnScreen(CTRPluginFramework::Screen()); }
static void Play(int n) { for (int i = 0; i < n; i++) Frame(); }

// The game behind it: `late` frames after an A on an item it asks "How many?"; the next A takes the amount.
struct Counter { int takes = 0, opened = 0, adds = 0; };
static Counter Buy(float x, float y, int taps, int gap, int late)
{
    s_there = true; s_asking = false; s_game.amount.clear(); s_game.total.clear();
    Play(60);
    s_pressed.clear();
    s_fx = x; s_fy = y;
    Counter c;
    size_t seen = 0;
    int in = -1;
    const auto frame = [&](bool finger) {
        s_finger = finger;
        Frame();
        for (; seen < s_pressed.size(); seen++)
        {
            const bool counter = !s_game.amount.empty();
            if (s_pressed[seen] == KEY_A) { if (counter) c.takes++; else if (in < 0) { in = late; c.opened++; } }
            else if (counter) c.adds++;
        }
        if (in > 0 && --in == 0) { s_game.amount = "x001"; s_game.total = "300"; }
    };
    for (int t = 0; t < taps; t++) for (int i = 0; i < 3 + gap; i++) frame(i < 3);
    for (int i = 0; i < 60; i++) frame(false);
    return c;
}
static void DoubleTaps(void)
{
    for (int look = 0; look < 3; look++)
    {
        Look(look, 2);
        s_game = ShopText();
        for (int i = 0; i < 7; i++) { s_game.names[i] = "Potion " + std::to_string(i); s_game.prices[i] = "300"; s_game.rowY[i] = 100.f - 20.f * (float)i; }
        s_game.money = "12,345"; s_game.inBag = "3";
        int opened = 0;
        for (int row = 0; row < 7; row++)
        {
            s_game.cursorY = s_game.rowY[row];
            for (int x = 170; x < 392; x += 24)
                for (int y = 4; y < 236; y += 6)
                {
                    if (Buy((float)x, (float)y, 1, 30, 6).opened == 0) continue;
                    opened++;
                    for (int gap : { 3, 6, 11, 17 }) for (int late : { 4, 8, 14 })
                    {
                        const Counter c = Buy((float)x, (float)y, 2, gap, late);
                        CHECK(c.opened == 1 && c.takes == 0 && c.adds == 0);
                    }
                }
        }
        CHECK(opened >= 7);
        // In its own time the counter takes a tap.
        int takes = 0;
        for (int x = 4; x < 400; x += 12) for (int y = 4; y < 236; y += 8)
        {
            s_game.amount = "x002"; s_game.total = "600"; Play(40);
            s_pressed.clear(); s_fx = (float)x; s_fy = (float)y; s_finger = true; Play(3); s_finger = false; Play(30);
            takes += s_pressed == std::vector<u32>{ KEY_A };
        }
        CHECK(takes > 0);
        s_game.amount.clear();
    }
    // The classic selling card: "How many?", then the price with Yes and No.
    Look(0, 2);
    s_there = false; s_selling = true;
    int sold = 0, sure = 0;
    for (int x = 14; x < 388; x += 6) for (int y = 10; y < 232; y += 6)
        for (int gap : { 3, 6, 11, 17 })
        {
            const auto sell = [&] { s_stubMs += 17; SellUpdate(SceneBag); };
            s_sellAmount = "x003"; s_sellChoices.clear(); s_finger = false;
            for (int i = 0; i < 40; i++) sell();
            // The amount has just been taken with the button A, as a finger comes down on the card.
            s_sellAmount.clear(); s_sellChoices = { "Yes", "No" };
            for (int i = 0; i < gap; i++) sell();
            s_pressed.clear(); s_fx = (float)x; s_fy = (float)y;
            for (int i = 0; i < 40; i++) { s_finger = i < 3; sell(); }
            CHECK(s_pressed.empty());
            for (int i = 0; i < 40; i++) { s_finger = i < 3; sell(); }
            sold += !s_pressed.empty(); sure++;
        }
    CHECK(sold > 0 && sold < sure);
    s_selling = false; s_sellChoices.clear(); s_finger = false;
    SellUpdate(SceneBag); Play(30);
}

int main()
{
    UI::Record::Init();
    HostFlags(Touching);
    s_stubBusy = false;
    s_stubMs = 100000;
    DoubleTaps();
    std::printf("shop_double_tap_test: %d checks, %d failed\n", s_checks, s_failures);
    return s_failures != 0;
}
