// The Stars menu (Select) itself, Sources/Screens/StarsMenu.cpp, with a stand-in for the
// pad, the touch and the one key capture (Buttons.cpp, Cursor.cpp).
#include <3ds.h>
#include <cstdio>
#include <string>
#include <map>
#include <vector>

#include "Buttons.hpp"
#include "Cursor.hpp"
#include "InputCapture.hpp"
#include "Lang.hpp"
#include "LinkGuard.hpp"
#include "Screens/Notice.hpp"
#include "Screens/SettingsMenuView.hpp"
#include "Screens/StarsMenu.hpp"
#include "Settings.hpp"
#include "UI/Device.hpp"
#include "UI/Record.hpp"
#include "UI/Theme.hpp"

using namespace OneScreen;
namespace SM = SettingsMenu;

static int s_fail = 0, s_checks = 0;
#define CHECK(c) do { s_checks++; if (!(c)) { s_fail++; std::printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #c); } } while (0)

static u32 s_pressed = 0, s_padHeld = 0;
static bool s_touch = false;
static float s_touchX = 0, s_touchY = 0;
static std::vector<UI::u8> s_pixels(400 * 240 * 3);

namespace OneScreen
{
    u32 s_captureRequest = 0, s_captureLetGo = 0, s_captureHolder = 0;
    // What the pad and the touch hooks last read (Buttons.cpp, Cursor.cpp), and the shipped readers.
#define s_realPressed s_pressed
#define s_realTouching s_touch
    u16 s_realX = 0, s_realY = 0;
    // The pad's reading here is always this frame's.
    static const bool s_menuPadSeen = true;
    static const u32 s_menuPadFrame = 0, s_frameNo = 0;
    static bool MenuPadFresh(bool seen, u32 now, u32 sample) { return seen && now == sample; }
#include "build/capture_real.inc"
    u32 CaptureRealHeld(void) { return s_padHeld; }
#undef s_realPressed
#undef s_realTouching
    // The two lines a battle reads them with (BattleScreen.cpp).
    static u32 BattlePresses(void)
    {
        const bool inBattle = true, teachScene = false;
#include "build/battle_pressed.inc"
        return pressed;
    }
    static bool BattleTouching(void)
    {
        u32 tx = 0, ty = 0;
#include "build/battle_touching.inc"
        return touching;
    }
    void TouchToLayer(u32, u32, float &x, float &y) { x = s_touchX; y = s_touchY; }
    static u32 s_hiddenBy = 0;      // who keeps the touch from the game
    void CursorHideTouch(u32 owner, bool hide) { s_hiddenBy = hide ? s_hiddenBy | owner : s_hiddenBy & ~owner; }
    static bool s_modal = false, s_modalClosing = false, s_modalScope = false;    // the Stars menu's input modal (Buttons.cpp)
    static u32 s_modalSaved = 0;
#include "build/capture_buttons.inc"
    UI::Surface SurfaceFromScreen(const CTRPluginFramework::Screen &)
    {
        return UI::Surface{ s_pixels.data(), 3, 400 * 3, UI::PixelFormat::BGR8, 400, 240 };
    }
}

static int s_quick = -1, s_changes = 0;
static SM::Row s_row = SM::Row::Count;
static void Quick(int tile) { s_quick = tile; }
static void Changed(SM::Row row, int value)
{
    s_changes++;
    s_row = row;
    Settings s = GetSettings();
    SM::Set(s, row, value);
    SetSettings(s);
}

static CTRPluginFramework::Screen s_screen;
static void Draw(void) { StarsMenuOnScreen(s_screen); }
// One frame: ButtonsUpdate first (the press that closed the menu belongs to the frame before), then the menu.
static void Frame(void) { OneScreen::s_modalClosing = false; StarsMenuFrame(); }
static void Settle(void) { for (int i = 0; i < 90; i++) { Frame(); Draw(); } }   // the entrance over
static void Press(u32 key) { s_pressed = key; Frame(); s_pressed = 0; Frame(); Draw(); }
static void Tap(float x, float y)
{
    Frame();   // frames without a touch before it
    s_touchX = x; s_touchY = y;
    s_touch = true; Frame();
    s_touch = false;
    for (int i = 0; i < 4; i++) Frame();        // it counts once the finger is off
    Draw();
}
static void Close(void) { s_pressed = KEY_SELECT; Frame(); s_pressed = 0; Frame(); s_quick = -1; }
static void TapsOnPicture(bool on)
{
    auto &b = UI::Record::BlockForTest();
    b.hostFlags = on ? b.hostFlags | UI::Record::HostTouchSpansPicture : b.hostFlags & ~(u32)UI::Record::HostTouchSpansPicture;
}

// The chips of the menu drawn as it opens (same look, tab 0) or on `tab`.
static std::vector<UI::Theme::PromptHit> Chips(int tab)
{
    SM::View v;
    v.look = UI::MenuKit::FromSetting((u8)GetSettings().uiStyle);
    v.st.menu = SM::Menu::Stars;
    v.st.tab = tab;
    v.items = SM::Items(SM::Menu::Stars, SM::Tabs(SM::Menu::Stars)[tab], false);
    for (int r = 0; r < SM::RowCount; r++) v.values[r] = SM::Get(GetSettings(), (SM::Row)r);
    SM::EnterTab(v.st, v.items);
    UI::Canvas canvas(SurfaceFromScreen(s_screen), 0, 0, 1.f);
    std::vector<UI::Theme::PromptHit> hits;
    UI::Theme::CapturePrompts(&hits);
    SM::Draw(canvas, v);
    UI::Theme::CapturePrompts(nullptr);
    return hits;
}
static void TapChip(const std::vector<UI::Theme::PromptHit> &chips, UI::Theme::Button button)
{
    for (const auto &h : chips)
        if (h.button == button) { Tap(h.r.x + h.r.w * 0.5f, h.r.y + h.r.h * 0.5f); return; }
    CHECK(!"chip not drawn");
}

// S1 (the closing half): the menu gives the key capture back to the screen that had it.
static void TestCaptureComesBack(void)
{
    InputCaptureBegin(KEY_A | KEY_B | KEY_DUP | KEY_DDOWN, true, false);   // a battle menu
    const u32 battle = InputCaptureRequest();
    StarsMenuOpen();
    Draw();
    // While it is up it holds every key; the battle's own request waits and can still be read.
    CHECK(OneScreen::s_modal && OneScreen::s_captureRequest == ~0u && InputCaptureRequest() == battle);
    Close();
    CHECK(InputCaptureRequest() == battle && OneScreen::s_captureRequest == battle);
    InputCaptureEnd();
    // Nothing had it: nothing has it after.
    StarsMenuOpen();
    Close();
    CHECK(InputCaptureRequest() == 0);
}

// S1 (the other half): what is pressed or tapped in the menu is the menu's alone. The battle reads
// after StarsMenuFrame in the same pass (main.cpp), so the press that closes the menu counts too.
static void TestOthersGetNothing(void)
{
    s_pressed = KEY_A; s_touch = true;
    CHECK(BattlePresses() == KEY_A && BattleTouching());   // no menu: the battle's
    s_pressed = 0; s_touch = false;
    Frame();
    StarsMenuOpen();
    Settle();
    for (u32 key : { (u32)KEY_DDOWN, (u32)KEY_A, (u32)KEY_R, (u32)KEY_L })
    {
        s_pressed = key; s_touch = true;
        Frame();                                  // A on a quick tile closes it: still the menu's press
        CHECK(BattlePresses() == 0);
        CHECK(!BattleTouching());
        s_pressed = 0; s_touch = false;
        Frame();
        s_quick = -1;
        if (!StarsMenuShowing()) StarsMenuOpen();
    }
    for (int i = 0; i < 3 && StarsMenuShowing(); i++)
    {
        s_pressed = KEY_B;
        Frame();
        CHECK(BattlePresses() == 0);                       // the B that closes it
        s_pressed = 0;
        if (StarsMenuShowing()) Frame();
    }
    CHECK(!StarsMenuShowing());
    Frame();
    s_pressed = KEY_A; s_touch = true;
    CHECK(BattlePresses() == KEY_A && BattleTouching());   // the battle's again
    s_pressed = 0; s_touch = false;
    Frame();
}

// S2: the bottom screen of a handheld with two is not this menu.
static void TestSecondScreen(void)
{
    SM::View v;
    v.look = UI::MenuKit::FromSetting((u8)GetSettings().uiStyle);
    v.st.menu = SM::Menu::Stars;
    for (int on = 0; on < 2; on++)
    {
        TapsOnPicture(on != 0);
        for (int tile = 0; tile < SM::QuickCount; tile++)
        {
            StarsMenuOpen();
            Draw();
            s_quick = -1;
            long sx = 0, sy = 0, n = 0;
            for (int y = 0; y < 240; y++)
                for (int x = 0; x < 400; x++)
                {
                    const SM::Hit h = SM::HitTest(v, x, y);
                    if (h.kind == SM::Hit::Tile && h.index == tile) { sx += x; sy += y; n++; }
                }
            CHECK(n > 0);
            Tap((float)sx / n, (float)sy / n);
            if (on && tile == (int)SM::Quick::ResetNow)
            {
                // It drops all since the last save: the first tap only chooses it, a double tap too, and a later one does it.
                CHECK(s_quick == -1 && StarsMenuShowing());
                Tap((float)sx / n, (float)sy / n);
                CHECK(s_quick == -1 && StarsMenuShowing());
                s_stubMs += 600;
                Tap((float)sx / n, (float)sy / n);
            }
            CHECK(s_quick == (on ? tile : -1));
            CHECK(StarsMenuShowing() || on);
            if (StarsMenuShowing()) Close();
        }
    }
}

// Quick Reset Now on the buttons: one A, or a double press, resets nothing; the next A does. Whatever moves the cursor in between, or
// closes the menu, starts over. A finger and the A button count together.
static void TestResetAsks(void)
{
    TapsOnPicture(true);
    const auto chip = [] { TapChip(Chips(0), UI::Theme::Button::A); };
    const auto a = [] { Press(KEY_A); };
    const auto open = [] { StarsMenuOpen(); Settle(); s_quick = -1; Press(KEY_DDOWN); Press(KEY_DRIGHT); s_stubMs += 600; };    // Photo, then the tile beside it
    const int reset = (int)SM::Quick::ResetNow;
    for (int way = 0; way < 4; way++)       // A, the footer's A, one after the other
    {
        const auto one = [&] { if (way & 1) chip(); else a(); };
        const auto two = [&] { if (way & 2) chip(); else a(); };
        open();
        one();
        CHECK(s_quick == -1 && StarsMenuShowing());
        s_stubMs += 200;
        one();
        CHECK(s_quick == -1 && StarsMenuShowing());
        s_stubMs += 600;
        two();
        CHECK(s_quick == reset && !StarsMenuShowing());
    }
    // Mashed: never.
    open();
    for (int i = 0; i < 40; i++) { s_stubMs += 150; a(); }
    CHECK(s_quick == -1 && StarsMenuShowing());
    // Later is fine: what the help card says holds as long as the tile is chosen.
    s_stubMs += 60000;
    a();
    CHECK(s_quick == reset);
    // Another tile or tab, or a new menu, in between.
    open(); a(); s_stubMs += 600;
    Press(KEY_DLEFT); Press(KEY_DRIGHT); a();
    CHECK(s_quick == -1 && StarsMenuShowing());
    s_stubMs += 600;
    Press(KEY_R); Press(KEY_L);
    CHECK(StarsMenuShowing());
    Close();
    open(); a(); Close(); open(); a();
    CHECK(s_quick == -1 && StarsMenuShowing());
    Close();
    // The tile beside it takes one A, as before.
    StarsMenuOpen(); Settle(); s_quick = -1; Press(KEY_DDOWN); a();
    CHECK(s_quick == (int)SM::Quick::Photo);
}

// Bottom Screen: the game's window behind the menu, as often as it is pressed. Where taps are on the picture no window shows under
// the menu (Panel.cpp, panel_command_test): there the menu closes first, and the window comes up after it.
static void TestBottomTile(void)
{
    const int bottom = (int)SM::Quick::Bottom;
    for (bool on : { false, true })
    {
        TapsOnPicture(on);
        StarsMenuOpen(); Settle(); s_quick = -1;
        Press(KEY_DDOWN); Press(KEY_DDOWN);
        s_pressed = KEY_A; Frame(); s_pressed = 0;
        CHECK(StarsMenuShowing() == !on && s_quick == (on ? -1 : bottom));
        Frame();
        CHECK(StarsMenuShowing() == !on && s_quick == bottom);
        if (StarsMenuShowing()) Close();
    }
}

// A finger drags the lists: no value changes, and the rows are where it left them.
static void TestDrag(void)
{
    TapsOnPicture(true);
    const std::vector<SM::Tab> tabs = SM::Tabs(SM::Menu::Stars);
    SM::View v;
    v.look = UI::MenuKit::FromSetting((u8)GetSettings().uiStyle);
    v.st.menu = SM::Menu::Stars;
    const SM::Geometry g = SM::ListGeometry(v.look);
    const float pitch = (float)g.rowH * 240.f / 1080.f;
    // The middle of a row's right value half, or of a tab.
    const auto at = [&](SM::Hit::Kind kind, int index, float &x, float &y) {
        // Every point once for a tab and first row: measuring the words takes its time.
        static std::map<int, std::vector<SM::Hit>> known;
        std::vector<SM::Hit> &hits = known[(int)v.look * 100000 + v.st.tab * 1000 + v.st.first];
        if (hits.empty()) for (int j = 0; j < 240; j += 2) for (int i = 0; i < 400; i += 5) hits.push_back(SM::HitTest(v, i, j));
        long sx = 0, sy = 0, n = 0;
        for (int j = 0; j < 240; j += 2) for (int i = 0; i < 400; i += 5)
        {
            const SM::Hit h = hits[(size_t)(j / 2 * 80 + i / 5)];
            if (h.kind == kind && h.index == index) { sx += i; sy += j; n++; }
        }
        if (n) { x = (float)(sx / n); y = (float)(sy / n); }
        return n > 0;
    };
    for (int tab = 0; tab < (int)tabs.size(); tab++)
        for (int from : { 0, 3, 6 })
            for (int rows : { -30, -2, 0, 1, 5, 30 })
                for (int frames : { 6, 60 })
                {
                    StarsMenuOpen(); Draw();
                    for (int i = 0; i < 4; i++) StarsMenuFrame();
                    v.st = SM::State(); v.st.menu = SM::Menu::Stars;
                    v.items = SM::Items(SM::Menu::Stars, tabs[0], false);
                    float x = 0, y = 0;
                    CHECK(at(SM::Hit::Tab, tab, x, y));
                    if (tab != 0) Tap(x, y);
                    v.st.tab = tab;
                    v.items = SM::Items(SM::Menu::Stars, tabs[tab], false);
                    SM::EnterTab(v.st, v.items);
                    const bool list = tabs[tab] != SM::Tab::Quick && tabs[tab] != SM::Tab::Language;
                    if (list && rows < 0)       // up: from the end of the list
                    {
                        x = 330; y = 200;
                        s_touchX = x;
                        for (int i = 0; i < 40; i++) { s_touch = true; s_touchY = y - 20.f * i; StarsMenuFrame(); }
                        s_touch = false;
                        for (int i = 0; i < 6; i++) StarsMenuFrame();
                        while (SM::ScrollBy(v.st, v.items, 1, g)) {}
                    }
                    s_changes = 0; s_quick = -1;
                    const int first = v.st.first, index = list ? first + from : from;
                    const SM::Hit::Kind kind = list ? SM::Hit::ValueRight : tabs[tab] == SM::Tab::Quick ? SM::Hit::Tile : SM::Hit::Language;
                    if (at(kind, index, x, y))
                    {
                        const float by = -rows * pitch * 1.02f;
                        for (int i = 0; i <= frames; i++) { s_touch = true; s_touchX = x; s_touchY = y + (rows ? by * i / frames : i % 3 - 1); StarsMenuFrame(); }
                        s_touch = false;
                        for (int i = 0; i < 6; i++) StarsMenuFrame();
                        const int did = s_changes + (s_quick >= 0 ? 1 : 0);
                        if (rows != 0) CHECK(did == 0);
                        else if (kind == SM::Hit::Tile || kind == SM::Hit::Language) CHECK(StarsMenuShowing() ? did <= 1 : did == 1);
                        if (list && rows != 0)
                        {
                            for (int i = 0; i < std::abs(rows); i++) SM::ScrollBy(v.st, v.items, rows > 0 ? 1 : -1, g);
                            // Where the picture should have them now: a tap there changes that very row.
                            for (int row = v.st.first; row < v.st.first + 9 && row < (int)v.items.size(); row++)
                                for (SM::Hit::Kind half : { SM::Hit::ValueLeft, SM::Hit::ValueRight })
                                    if (!v.items[row].heading && at(half, row, x, y))
                                    {
                                        s_changes = 0;
                                        Tap(x, y);
                                        if (s_changes) CHECK(s_row == v.items[row].row);
                                    }
                        }
                    }
                    if (StarsMenuShowing()) Close();
                }
}

// P2: the footer's chips are buttons.
static void TestChips(void)
{
    TapsOnPicture(true);
    const int tabs = (int)SM::Tabs(SM::Menu::Stars).size();
    // B Close.
    StarsMenuOpen();
    Settle();
    TapChip(Chips(0), UI::Theme::Button::B);
    CHECK(!StarsMenuShowing());
    if (StarsMenuShowing()) Close();
    // A Use: the tile at the cursor.
    StarsMenuOpen();
    Settle();
    TapChip(Chips(0), UI::Theme::Button::A);
    CHECK(s_quick == 0);
    if (StarsMenuShowing()) Close();
    // The same with the real buttons.
    StarsMenuOpen();
    Settle();
    Press(KEY_R);
    s_changes = 0;
    Press(KEY_DDOWN);
    Press(KEY_A);
    CHECK(s_changes == 1 && s_row == SM::Row::Font);
    Close();
    // L Category: round all the tabs; on Display (tab 1) A Change steps its first row.
    StarsMenuOpen();
    Settle();
    TapChip(Chips(0), UI::Theme::Button::L);
    s_changes = 0;
    const UiStyle before = GetSettings().uiStyle;
    TapChip(Chips(1), UI::Theme::Button::A);
    CHECK(s_changes == 1 && s_row == SM::Row::UiStyle && GetSettings().uiStyle != before);
    Settings s = GetSettings();
    s.uiStyle = before;
    SetSettings(s);
    Press(KEY_R);
    Press(KEY_L);   // drawn in the first look again
    for (int t = 1; t < tabs; t++) TapChip(Chips(t), UI::Theme::Button::L);
    s_quick = -1;
    TapChip(Chips(0), UI::Theme::Button::A);   // back on Quick
    CHECK(s_quick == 0);
    if (StarsMenuShowing()) Close();
}

// The app stops drawing with the menu open: the drawing thread only hides its layer; the plugin thread closes it and gives
// the touch back (closed from the drawing thread, it raced the other screens' changes to the touch mask).
static void TestAppGone(void)
{
    StarsMenuOpen(); Draw(); Frame();
    CHECK(StarsMenuShowing());
    UI::Record::BlockForTest().hostFlags = 0;
    Draw();
    CHECK(StarsMenuShowing());          // not closed from the drawing thread
    Frame();
    CHECK(!StarsMenuShowing() && s_hiddenBy == 0);
    UI::Record::BlockForTest().hostFlags = UI::Record::HostDraws;
}

// The Select press that opens the menu: the plugin menu's key check sees it up to a few frames before the pad's own new
// press does (or after), and it is held for a while. It stays open, the next press closes it, and that one doesn't open it again.
static void TestSelectOnce(void)
{
    for (int lead = -1; lead <= 4; lead++)
        for (int hold : { 1, 3, 7, 40 })
        {
            StarsMenuOpen(true);
            for (int i = 0; i < 60; i++)
            {
                s_padHeld = i >= lead && i < lead + hold ? (u32)KEY_SELECT : 0u;
                s_pressed = i == lead ? (u32)KEY_SELECT : 0u;
                Frame();
            }
            CHECK(StarsMenuShowing());
            s_stubMs += 1000;
            s_padHeld = s_pressed = KEY_SELECT; Frame(); s_pressed = 0;
            CHECK(!StarsMenuShowing());
            s_stubMs += 50; StarsMenuOpen(true);
            CHECK(!StarsMenuShowing());
            s_padHeld = 0; Frame();
            s_stubMs += 200; StarsMenuOpen(true);      // a new press
            CHECK(StarsMenuShowing());
            for (int i = 0; i < 12; i++) Frame();      // its press was never seen down here
            Close();
            CHECK(!StarsMenuShowing());
            s_stubMs += 1000;
        }
}

// Select in Festival Plaza or a link started from it: main.cpp's OnMenuOpening, the shipped lines, opens nothing (the
// photo key neither) and says why at most once a minute. Out of the Plaza it opens the menu again.
namespace CTRPluginFramework
{
    struct Controller { static u32 GetKeysDown(void) { return s_pressed; } };   // CTRPF's own pad read
}
namespace OneScreen
{
    static int s_notices = 0, s_photoAsks = 0, s_pluginMenus = 0;
    static std::string s_noticeText;
    void ShowNotice(const std::string &text, NoticeKind, unsigned) { s_notices++; s_noticeText = text; }
    bool SetupScreenUp(void) { return false; }
    bool PhotoModeCanOpenMenu(void) { return true; }
    void PhotoModeRequest(bool on) { if (on) s_photoAsks++; }
    void PanelPluginMenuOpening(void) { s_pluginMenus++; }
}
namespace MenuOpening
{
    using CTRPluginFramework::Controller;
    // LinkLive from the Festival Plaza watch (Screens/FestivalPlaza.cpp), driven as FestivalPlazaWatchUpdate drives it:
    // a look in the field every 30 passes.
    static OneScreen::LinkGuard::PlazaWatch s_watch;
    static bool LinkLive(void) { return s_watch.active; }
    static void RefreshMenuNames(void) {}
#include "build/menu_opening.inc"
    static void Passes(const char *scene, int n, bool plaza) { for (int i = 0; i < n; i++) if (s_watch.Due(scene)) s_watch.Looked(plaza); }
    // Select (or `keys`) as the menu's hotkey sees it; whether CTRPF's menu may open.
    static bool Select(u32 keys = KEY_SELECT) { s_pressed = keys; const bool open = OnMenuOpening(); s_pressed = 0; return open; }
}

static void TestLink(void)
{
    using namespace MenuOpening;
    const u64 clock = s_stubMs;
    const Settings saved = GetSettings();
    Settings s = saved;
    s.photoKey = KEY_SELECT | KEY_R;
    SetSettings(s);
    const char *why = "The Stars Deluxe menu opens after you leave Festival Plaza";
    s_stubMs = 1000000;
    // The press that opened it is over (it was never seen down here, as in TestSelectOnce), then Select closes it.
    const auto shut = [] { for (int i = 0; i < 12; i++) Frame(); Close(); };

    // Out of the Plaza: Select opens the HD menu, the photo key asks for photo mode.
    Passes("FieldRo", 90, false);
    CHECK(!LinkLive());
    CHECK(!Select() && StarsMenuShowing());
    shut();
    CHECK(!StarsMenuShowing());
    CHECK(!Select(KEY_SELECT | KEY_R) && s_photoAsks == 1 && !StarsMenuShowing());

    // Into the Plaza (the next look): nothing opens, the notice says why.
    Passes("FieldRo", 30, true);
    CHECK(LinkLive());
    CHECK(!Select() && !StarsMenuShowing());
    CHECK(s_notices == 1 && s_noticeText == why);
    s_stubMs += 1000;
    CHECK(!Select() && !StarsMenuShowing() && s_notices == 1);          // Select is the Plaza's Leave key too
    CHECK(!Select(KEY_SELECT | KEY_R) && s_photoAsks == 1 && s_notices == 1);
    // A link battle started there: no field, no looks, still held back; the notice again a minute after the last.
    Passes("Battle", 600, false);
    CHECK(LinkLive());
    s_stubMs = 1000000 + 59999;
    CHECK(!Select() && !StarsMenuShowing() && s_notices == 1);
    s_stubMs = 1000000 + 60000;
    CHECK(!Select() && !StarsMenuShowing() && s_notices == 2 && s_noticeText == why);
    // Without the HD host it is CTRPF's menu, which pauses the game: kept shut too.
    UI::Record::BlockForTest().hostFlags = 0;
    s_stubMs += 60000;
    CHECK(!Select() && s_pluginMenus == 0 && s_notices == 3);
    UI::Record::BlockForTest().hostFlags = UI::Record::HostDraws;

    // Back in the Plaza, then out: one miss keeps it, the second lets the menu open again.
    Passes("FieldRo", 30, true);
    Passes("FieldRo", 30, false);
    CHECK(LinkLive() && !Select() && !StarsMenuShowing());
    Passes("FieldRo", 30, false);
    CHECK(!LinkLive());
    const int notices = s_notices;
    CHECK(!Select() && StarsMenuShowing());
    shut();
    CHECK(!Select(KEY_SELECT | KEY_R) && s_photoAsks == 2 && !StarsMenuShowing());
    UI::Record::BlockForTest().hostFlags = 0;
    CHECK(Select() && s_pluginMenus == 1);
    UI::Record::BlockForTest().hostFlags = UI::Record::HostDraws;
    CHECK(s_notices == notices);

    SetSettings(saved);
    s_stubMs = clock;
}

int main(int argc, char **argv)
{
    UI::Record::BlockForTest().hostFlags = UI::Record::HostDraws;
    SM::g_quick = Quick;
    SM::g_apply = Changed;
    const std::string only = argc > 1 ? argv[1] : "";
    for (UiStyle style : { UiStyle::Current, UiStyle::AlolaEdge, UiStyle::Honeycomb })
    {
        Settings s = GetSettings();
        s.uiStyle = style;
        SetSettings(s);
        if (only.empty() || only == "S1") { TestCaptureComesBack(); TestOthersGetNothing(); }
        if (only.empty() || only == "S2") TestSecondScreen();
        if (only.empty() || only == "P2") TestChips();
        if (only.empty() || only == "RESET") TestResetAsks();
        if (only.empty() || only == "BOTTOM") TestBottomTile();
        if (only.empty() || only == "DRAG") TestDrag();
        if (only.empty() || only == "GONE") TestAppGone();
        if (only.empty() || only == "SELECT") TestSelectOnce();
    }
    if (only.empty() || only == "LINK") TestLink();      // once: the notice's minute is OnMenuOpening's own
    std::printf("stars_menu_test %s: %d checks, %d failed\n", only.c_str(), s_checks, s_fail);
    return s_fail ? 1 : 0;
}
