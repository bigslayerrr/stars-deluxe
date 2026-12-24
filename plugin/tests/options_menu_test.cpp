// X menu > Options with the tabbed menu (SD_SETTINGS_MENU=1, as shipped), driven the way
// SubScreens.cpp drives it: Key, Tap and PendingKey, on pictures of the game's own list.
#include <cstdio>
#include <string>
#include <vector>

#include "Screens/Options.hpp"
#include "Screens/SettingsMenuView.hpp"
#include "Settings.hpp"

using namespace OneScreen;
namespace SM = SettingsMenu;

static int s_fail = 0, s_checks = 0;
#define CHECK(c) do { s_checks++; if (!(c)) { s_fail++; std::printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #c); } } while (0)

static const Sample Strip = { 205, 253, 255 }, Arrow = { 118, 118, 118 }, Red = { 238, 0, 0 }, Dark = { 37, 30, 23 }, Pill = { 230, 250, 250 };

// The game's list as OptionsSamplePoints reads it (8 points a row, then the question's 14).
static std::vector<Sample> List(int row, const int values[OptionRows])
{
    std::vector<Sample> s(OptionsSamplePoints().size(), Strip);
    s[row * 8 + 1] = Red;
    for (int r = 0; r < OptionRows; r++)
    {
        // An arrow shows on a side the value can go to.
        const int count = OptionRowAt(r).count;
        if (values[r] > 0) s[r * 8 + 4] = s[r * 8 + 5] = Arrow;
        if (values[r] < count - 1) s[r * 8 + 6] = s[r * 8 + 7] = Arrow;
    }
    return s;
}
static std::vector<Sample> Question(int choice, const int values[OptionRows])
{
    std::vector<Sample> s = List(4, values);
    Sample *d = s.data() + OptionRows * 8;
    d[0] = d[1] = Dark; d[2] = d[3] = Pill;
    for (int i = 0; i < 10; i++) d[4 + i] = Dark;
    d[4 + choice * 5 + 2] = Red;
    return s;
}
static void Feed(OptionsScreen &o, const std::vector<Sample> &s, std::vector<std::string> &log)
{
    for (int i = 0; i < 12; i++) o.Sampled(s.data(), log);
}

static int s_language = -1, s_languageCalls = 0;
static void SetLanguage(int index)
{
    s_language = index;
    s_languageCalls++;
    Settings s = GetSettings();
    std::snprintf(s.language, sizeof(s.language), "%s", SM::LanguageCode(index));
    SetSettings(s);
}

static const SM::Hit::Kind HitAnswer = (SM::Hit::Kind)(SM::Hit::Language + 1);   // Hit::Answer
static const int Values[OptionRows] = { 1, 0, 0, 0, 0 };

// The canvas centre of the first point HitTest answers with `want`.
static bool Find(SM::Hit::Kind want, int index, bool confirm, int tab, int &x, int &y)
{
    SM::View v;
    v.look = UI::MenuKit::FromSetting((u8)GetSettings().uiStyle);
    v.st.menu = SM::Menu::Options;
    v.st.tab = tab;
    v.items = SM::Items(SM::Menu::Options, SM::Tabs(SM::Menu::Options)[tab], false);
    v.confirm = confirm;
    long sx = 0, sy = 0, n = 0;
    for (int j = 0; j < 240; j++)
        for (int i = 0; i < 400; i++)
        {
            const SM::Hit h = SM::HitTest(v, i, j);
            if (h.kind == want && h.index == index) { sx += i; sy += j; n++; }
        }
    if (n == 0) return false;
    x = (int)(sx / n); y = (int)(sy / n);
    return true;
}

static int LanguageTab(void)
{
    const std::vector<SM::Tab> tabs = SM::Tabs(SM::Menu::Options);
    for (int i = 0; i < (int)tabs.size(); i++) if (tabs[i] == SM::Tab::Language) return i;
    return -1;
}

static void Open(OptionsScreen &o, std::vector<std::string> &log)
{
    o.Begin(log);
    Feed(o, List(0, Values), log);
    CHECK(o.Ready());
}

// The buttons a tap can press on the drawn screen, in order.
static std::string Chips(OptionsScreen &o)
{
    std::vector<UI::u8> px(400 * 240 * 3);
    UI::Surface surface{ px.data(), 3, 400 * 3, UI::PixelFormat::BGR8, 400, 240 };
    UI::Canvas canvas(surface, 0, 0, 1.f);
    std::vector<UI::Theme::PromptHit> hits;
    UI::Theme::CapturePrompts(&hits);
    o.Draw(canvas);
    UI::Theme::CapturePrompts(nullptr);
    std::string out;
    for (const UI::Theme::PromptHit &h : hits) out += UI::Theme::ButtonName(h.button, GlyphFamily::ThreeDS);
    return out;
}

// The key SubScreens hands the screen this frame: the lines cut from Sources/Screens/SubScreens.cpp
// (tests/cut.py), with taps going to the picture or not.
static u32 s_pressedKey = 0;
static u32 SubScreenKey(NativeScreen *ns, bool s_takesTaps, std::vector<std::string> &)
{
    struct { void Lock(void) {} void Unlock(void) {} } s_lock;
    u32 s_pendingKey = 0;
    const u32 tapKey = 0;
    (void)s_takesTaps;
    auto NextKey = [] { return s_pressedKey; };
#include "build/subscreen_key.inc"
    return key;
}

// The taps as SubScreens.cpp reads them (cut the same way): one frame with a finger at (x, y), or none.
#if __has_include("Screens/ListDrag.hpp")
#include "Screens/ListDrag.hpp"
#endif
namespace taps
{
    enum class Key : u32 { A = 1, B = 2, X = 1024, Y = 2048, L = 512, R = 256, Start = 8, Select = 4 };
    enum class PanelMode { Off };
    namespace UI { using namespace OneScreen::UI; struct Record { static bool HostTapsOnPicture(void) { return true; } }; }
    static struct { void Lock(void) {} void Unlock(void) {} } s_lock;
    static bool s_takesTaps = false, s_hasPrompts = false, s_touch = false, s_shown = true;
    static int s_active = 0, s_promptFor = 0;
    static float s_x = 0, s_y = 0;
    static std::vector<OneScreen::UI::Theme::PromptHit> s_promptHits;
    static PanelMode GetPanelMode(void) { return PanelMode::Off; }
    static u32 s_hiddenBy = 0;          // who keeps the touch from the game
    static void CursorHideTouch(u32 owner, bool hide) { s_hiddenBy = hide ? s_hiddenBy | owner : s_hiddenBy & ~owner; }
    static bool CaptureRealTouch(u32 &x, u32 &y) { x = y = 0; return s_touch; }
    static void TouchToLayer(u32, u32, float &x, float &y) { x = s_x; y = s_y; }
    static bool ActionRunning(void) { return false; }
    [[maybe_unused]] static bool InputModalBlocks(void) { return false; }
    static void ButtonsPress(u32, u32) {}
#if __has_include("Screens/ListDrag.hpp")
    static ListDrag s_drag;
#endif
    static u32 Frame(NativeScreen *ns, bool touch, float x, float y)
    {
        s_touch = touch;
        if (touch) { s_x = x; s_y = y; }
        const bool shown = s_shown;
        std::vector<std::string> log;
#include "build/subscreen_taps.inc"
        return tapKey;
    }

    // Leaving, as SubScreens.cpp does it (cut the same way).
    namespace Utils { static std::string Format(const char *, unsigned long) { return ""; } }
    namespace Heap { struct ScreenBuffer { static std::string HeapLog(const char *) { return ""; } }; }
    static OptionsScreen s_screen;
    static NativeScreen *s_screens[1] = { &s_screen };
    static int s_drawing = -1, s_sampling = -1;
    static bool s_running = false, s_yield = false;
    static u32 s_pendingKey = 0;
    static bool ReadSaveWord(u32 &) { return false; }
    static void SetPassportPhoto(bool) {}
#define UI Heap
#include "build/subscreen_leave.inc"
#undef UI
}

// Any of the six screens left with its page still up, by B or by a tap: the scene is another one in the next frame, and none of the
// lines that keep the touch from the game run again until another of them opens. The game must have its touch screen back.
static void TestLeave(void)
{
    std::vector<std::string> log;
    taps::s_screen.Begin(log);
    Feed(taps::s_screen, List(0, Values), log);
    taps::s_active = 0; taps::s_shown = true;
    for (int i = 0; i < 5; i++) taps::Frame(&taps::s_screen, false, 0, 0);
    CHECK(taps::s_takesTaps && taps::s_hiddenBy == 64);
    taps::Leave(log);
    CHECK(taps::s_active == -1 && !taps::s_takesTaps && taps::s_hiddenBy == 0);
    taps::s_active = 0; taps::s_shown = true;       // as the other tests expect it
}

// A finger drags the list, and no value changes; a tap on the same places still changes one.
static int s_applied = 0;
[[maybe_unused]] static int s_long = 0;
static void Applied(SM::Row, int) { s_applied++; }
static void TestDrag(void)
{
    SM::g_apply = Applied;
    for (int tab = 0; tab < 3; tab++)
    {
        int tx, ty;
        CHECK(Find(SM::Hit::Tab, tab, false, 0, tx, ty));
        for (int y = 60; y < 215; y += 11)
            for (float by : { -120.f, -40.f, -12.f, 0.f, 12.f, 60.f })
            {
                OptionsScreen o;
                std::vector<std::string> log;
                o.Begin(log);
                Feed(o, List(0, Values), log);
                for (int i = 0; i < 6; i++) taps::Frame(&o, false, 0, 0);
                for (int i = 0; i < 10; i++) taps::Frame(&o, i < 4, (float)tx, (float)ty);
#if __has_include("Screens/ListDrag.hpp")
                const bool goes = o.Drag(1);        // longer than the page
                if (goes) o.Drag(-1);
#endif
                s_applied = 0;
                u32 keys = 0;
                for (int i = 0; i <= 12; i++) keys |= taps::Frame(&o, true, 330.f, (float)y + by * i / 12);
                for (int i = 0; i < 6; i++) keys |= taps::Frame(&o, false, 0, 0);
                for (int i = 0; i < 20; i++) keys |= o.PendingKey();
                if (by != 0.f) CHECK(s_applied == 0 && keys == 0);
#if __has_include("Screens/ListDrag.hpp")
                if (y > 80) { CHECK(o.Drag(-1) == (goes && by < -35.f)); s_long += goes; }     // away from its top, or not
#endif
            }
    }
    SM::g_apply = nullptr;
}

// O1: the Language tab picks a language with A and by tap, and Options stays open.
static void TestLanguage(void)
{
    SM::g_language = SetLanguage;
    OptionsScreen o;
    std::vector<std::string> log;
    Open(o, log);
    const int tab = LanguageTab();
    for (int i = 0; i < tab; i++) o.Key(ScreenKey::R, log);
    s_languageCalls = 0;
    o.Key(ScreenKey::Down, log);
    o.Key(ScreenKey::Down, log);
    const u32 before = o.DrawKey();
    const ActionDef *def = o.Key(ScreenKey::A, log);
    CHECK(def == nullptr);            // nothing pressed in the game
    CHECK(!o.Confirming());           // still open
    CHECK(s_languageCalls == 1 && s_language == 2);
    CHECK(o.DrawKey() != before);     // redrawn: the tick moved
    int x = 0, y = 0;
    CHECK(Find(SM::Hit::Language, 5, false, tab, x, y));
    CHECK(o.Tap(x, y, log) == 0);
    CHECK(s_languageCalls == 2 && s_language == 5);
    // The other tabs: A is still the game's Confirm.
    o.Key(ScreenKey::L, log);
    def = o.Key(ScreenKey::A, log);
    CHECK(def != nullptr && o.Confirming());
    SM::g_language = nullptr;
    Settings s = GetSettings();
    s.language[0] = 0;
    SetSettings(s);
}

// O2: Right on one of the game's rows, away from the game's cursor: the press leaves a walk that
// PendingKey carries out, with taps on the picture and without (a handheld with a second screen).
static void TestWalk(bool taps)
{
    OptionsScreen o;
    std::vector<std::string> log;
    Open(o, log);   // the game's cursor on Text Speed
    int tab = -1, sel = -1;
    const std::vector<SM::Tab> tabs = SM::Tabs(SM::Menu::Options);
    for (int t = 0; t < (int)tabs.size() && tab < 0; t++)
    {
        const std::vector<SM::Item> items = SM::Items(SM::Menu::Options, tabs[t], false);
        for (int i = 0; i < (int)items.size(); i++)
            if (!items[i].heading && items[i].row == SM::Row::GamePartyBox) { tab = t; sel = i; }
    }
    CHECK(tab >= 0);
    for (int i = 0; i < tab; i++) o.Key(ScreenKey::R, log);
    for (int i = 0; i < sel; i++) if (!SM::Items(SM::Menu::Options, tabs[tab], false)[i].heading) o.Key(ScreenKey::Down, log);
    CHECK(o.Key(ScreenKey::Right, log) == nullptr);
    int row = 0, downs = 0;
    u32 key = 0;
    for (int guard = 0; guard < 10; guard++)
    {
        key = SubScreenKey(&o, taps, log);
        const ActionDef *def = key != 0 ? o.Key(key, log) : nullptr;     // to the game, not to our own menu (it only ran down that)
        CHECK(key == 0 || (def != nullptr && std::string(def->name) == (key == ScreenKey::Down ? "options-down" : "options-right")));
        o.ActionDone(log);
        if (key != ScreenKey::Down) break;
        downs++; row++;
        Feed(o, List(row, Values), log);
    }
    CHECK(downs == 4 && key == ScreenKey::Right);
}

// P1: "Make these changes?": Yes and No answer a tap, the menu under it doesn't, and only the
// question's own chip is a button.
static void TestQuestion(void)
{
    for (int start = 0; start < 2; start++)
        for (int answer = 0; answer < 2; answer++)
        {
            OptionsScreen o;
            std::vector<std::string> log;
            Open(o, log);
            Feed(o, Question(start, Values), log);
            CHECK(o.Shown().dialog && o.TakesTaps());
            int x = 0, y = 0;
            CHECK(!Find(SM::Hit::Tab, 1, true, 0, x, y) && !Find(SM::Hit::Entry, 1, true, 0, x, y));
            CHECK(Find(HitAnswer, answer, true, 0, x, y));
            CHECK(o.Tap(x, y, log) == 0);
            u32 key = o.PendingKey();
            if (start != answer)
            {
                CHECK(key == (answer ? ScreenKey::Down : ScreenKey::Up));
                Feed(o, Question(answer, Values), log);
                key = o.PendingKey();
            }
            CHECK(key == ScreenKey::A);
            CHECK(o.Key(key, log) != nullptr && o.Confirming());
            CHECK(o.PendingKey() == 0);
        }
    OptionsScreen o;
    std::vector<std::string> log;
    Open(o, log);
    CHECK(Chips(o) == "ALB");
    Feed(o, Question(0, Values), log);
    CHECK(Chips(o) == "A");
}

int main(void)
{
    for (UiStyle style : { UiStyle::Current, UiStyle::AlolaEdge, UiStyle::Honeycomb })
    {
        Settings s = GetSettings();
        s.uiStyle = style;
        SetSettings(s);
        TestLanguage();
        TestWalk(true);
        TestWalk(false);
        TestQuestion();
        TestDrag();
        TestLeave();
    }
#if __has_include("Screens/ListDrag.hpp")
    CHECK(s_long > 0);
#endif
    std::printf("options_menu_test: %d checks, %d failed\n", s_checks, s_fail);
    return s_fail ? 1 : 0;
}
