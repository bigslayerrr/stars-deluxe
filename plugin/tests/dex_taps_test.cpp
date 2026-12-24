// The Pokédex by taps. Screens/DexSearch.cpp runs whole in the three looks (form, choices, question);
// of Screens/Pokedex.cpp the lines for taps are cut out and run on what PokedexList.cpp draws in the Current look.
#include "taps_host.hpp"

#include "PartyData.hpp"
#include "Scene.hpp"
#include "Screens/Dialogue.hpp"
#include "Screens/ListDrag.hpp"
#include "Screens/PokedexList.hpp"
#include "UI/Layer.hpp"
#include "Widescreen.hpp"

namespace CTRPluginFramework { namespace Utils { template <class... T> std::string Format(const char *f, T...) { return f; } } }

#include "../Sources/Screens/DexSearch.cpp"

// The game's search.
static const char *const Labels[5] = { "Name", "Type 1", "Type 2", "Color", "Sort" };
static int s_page = 0;          // 0 form, 1 a choice, 2 the question, -1 gone
static int s_at = 0;
static std::vector<std::string> s_picks = { "\xE2\x80\x94", "Red", "Blue", "Green", "White" };

namespace OneScreen
{
    bool DexSearchRows(std::string labels[7], std::string values[7], bool usable[7], int &cursor)
    {
        if (s_page != 0 && s_page != 2) return false;
        for (int i = 0; i < 5; i++) { labels[i + 1] = Labels[i]; values[i + 1] = "?"; usable[i + 1] = true; }
        labels[0] = "??????";
        cursor = s_page == 0 ? s_at + 1 : 5;
        return true;
    }
    bool DexPicker(std::string &title, std::vector<DexPickerRow> &rows, int &cursor)
    {
        if (s_page != 1) return false;
        title = "Color";
        rows.clear();
        rows.push_back({ "", 135.f, 90, true });         // half shown
        for (size_t i = 0; i < s_picks.size(); i++) rows.push_back({ s_picks[i], 93.f - 42.f * (float)i, 255, true });
        cursor = s_at + 1;
        return true;
    }
    float DexPickerSlider(void) { return 106.f; }
    void SetDexSearchHidden(bool) {}
    bool CommandQuestion(std::string &a, std::string &b, std::vector<std::string> &labels, int &cursor)
    {
        if (s_page != 2) return false;
        a = "No Pokemon found."; b = "Search again?"; labels = { "Yes", "No" }; cursor = s_at;
        return true;
    }
    std::string UI::AssetTypeName(u8 type, const std::string &) { return "Type " + std::to_string(type); }
    u32 ButtonsAPresses(void) { return 0; }
    u32 ButtonsXPresses(void) { return 0; }
}
using namespace OneScreen;

namespace Dex
{
    static Mutex s_drawLock;
    static TapSheet s_sheet, s_gridSheet;
    static bool s_takesTaps = false, s_visible = true;
    static u32 s_frames = 0;
    static DexView view;
    static bool show = true;
    static std::vector<std::string> log;
    static bool Styled(const DexView &) { return false; }
#include "build/dex_hit.inc"
    static UI::Layer s_layer, s_hints;
    static void Frame(void)
    {
        s_frames++;
        log.clear();
#include "build/dex_list_taps.inc"
        const UI::Surface fb = SurfaceFromScreen(CTRPluginFramework::Screen());
        const UI::Rect area = PokedexArea(view.screen);
        s_layer.Setup(fb, area, 0, nullptr, 0);
        { UI::Canvas canvas = s_layer.Begin(); const TapSheet::Pen pen(s_sheet); DrawPokedex(canvas, view); }
        s_layer.Present(fb);
        if (view.screen == DexScreen::Grid)
        {
            s_hints.Setup(fb, DexGridHintsArea(), 0, nullptr, 0);
            { UI::Canvas canvas = s_hints.Begin(); const TapSheet::Pen pen(s_gridSheet); DrawDexGridHints(canvas); }
            s_hints.Present(fb);
        }
        else { s_hints.Hide(); s_gridSheet.Clear(); }
    }
}

static int s_max = 5;
static void (*s_frame)(void) = nullptr;
static void SearchFrame(void)
{
    s_stubMs += 17;
    const size_t before = s_pressed.size();
    DexSearchUpdate(SceneDex);
    if (s_pressed.size() > before) s_at = std::max(0, std::min(s_max - 1, s_at + (s_pressed.back() == KEY_DDOWN ? 1 : s_pressed.back() == KEY_DUP ? -1 : 0)));
    DexSearchOnScreen(CTRPluginFramework::Screen());
}
static void ListFrame(void)
{
    s_stubMs += 17;
    const size_t before = s_pressed.size();
    Dex::Frame();
    if (s_pressed.size() == before) return;
    int &at = Dex::view.window.cursor;
    const u32 k = s_pressed.back();
    const int step = Dex::view.screen == DexScreen::Grid ? DexGridColumns : 1;
    at = std::max(0, std::min(Dex::view.window.count - 1, at + (k == KEY_DDOWN ? step : k == KEY_DUP ? -step : k == KEY_DRIGHT ? 1 : k == KEY_DLEFT ? -1 : 0)));
}
static void Play(int n) { for (int i = 0; i < n; i++) s_frame(); }
static void Lift(int rest = 90) { s_pressed.clear(); s_finger = true; Play(3); s_finger = false; Play(rest); }
static bool Drawn(const TapSheet &s, Btn b) { for (const auto &h : s.hints) if (h.button == b) { To(h.r); return true; } return false; }
static bool Drawn(const TapSheet &s, int row) { for (const auto &h : s.rows) if (h.index == row) { To(h.r); return true; } return false; }
static bool OnForm(int look, Btn b, int row)
{
    if (look == 0) return row >= 0 ? Drawn(s_sheet, row) : Drawn(s_sheet, b);
    for (int y = 0; y < 240; y += 2)
        for (int x = 0; x < 359; x += 2)
        {
            const DexTap t = DexFormHitTest(s_form, x, y);
            if (row >= 0 ? t.kind == DexTap::Row && t.index == row : t.kind == DexTap::Key && t.index == (int)DrawnTaps::KeyOf(b)) { s_fx = (float)x + 1.f; s_fy = (float)y + 1.f; return true; }
        }
    return false;
}
static u32 Tap(int look, Btn b) { if (!OnForm(look, b, -1)) return 0xFFFF; Lift(); return s_pressed.size() == 1 ? s_pressed[0] : 0; }

int main()
{
    UI::Record::Init();
    HostFlags(Touching);
    s_stubBusy = false;
    s_stubMs = 100000;
    s_frame = SearchFrame;
    for (int motion = 0; motion < 3; motion++)
        for (int look = 0; look < 3; look++)
        {
            Look(look, motion);
            s_page = 0; s_at = 0; s_max = 5;
            Play(60);
            CHECK(DexSearchTakesTaps() && s_hiddenBy == (1u << 27));
            CHECK(Tap(look, Btn::B) == KEY_B && Tap(look, Btn::X) == KEY_X && Tap(look, Btn::Y) == KEY_Y && Tap(look, Btn::A) == KEY_A);
            for (int row : { 3, 0, 4 })
            {
                CHECK(OnForm(look, Btn::A, row)); Lift(); CHECK(s_at == row && s_pressed.back() != KEY_A);
                CHECK(OnForm(look, Btn::A, row)); Lift(); CHECK(s_pressed == std::vector<u32>{ KEY_A });
            }
            // Its choice comes up under the finger: the second half of a double tap is not for it.
            s_pressed.clear();
            s_finger = true; Play(3); s_finger = false; Play(3);
            s_page = 1; s_at = 0;
            Play(2); s_finger = true; Play(3); s_finger = false; Play(60);
            CHECK(s_pressed == std::vector<u32>{ KEY_A } && s_at == 0);
            CHECK(OnForm(look, Btn::A, 3)); Lift(); CHECK(s_at == 3);
            CHECK(Tap(look, Btn::A) == KEY_A && Tap(look, Btn::B) == KEY_B);
            // The question.
            s_page = 2; s_at = 0; s_max = 2; Play(60);
            CHECK(OnForm(look, Btn::A, 1)); Lift(); CHECK(s_at == 1);
            CHECK(OnForm(look, Btn::A, 1)); Lift(); CHECK(s_pressed == std::vector<u32>{ KEY_A });
            // The panel, a finger that isn't on the picture, and the end.
            s_page = 0; s_max = 5; Play(60);
            s_mode = PanelMode::Panel; Play(2); CHECK(!DexSearchTakesTaps() && Tap(look, Btn::B) == 0 && s_hiddenBy == 0); s_mode = PanelMode::Off;
            HostFlags(UI::Record::HostDraws | UI::Record::HostSlices); Play(2); CHECK(Tap(look, Btn::B) == 0); HostFlags(Touching); Play(60);
            CHECK(Tap(look, Btn::B) == KEY_B);
            s_page = -1; Play(60); CHECK(!DexSearchTakesTaps() && s_hiddenBy == 0);
        }

    // An island's list and the entry page, Current look.
    Look(0, 0);
    s_frame = ListFrame;
    std::vector<DexRow> rows(30);
    for (size_t i = 0; i < rows.size(); i++) { rows[i].number = (u16)(i + 1); rows[i].name = "Pokemon"; rows[i].state = DexState::Caught; }
    using Dex::view;
    view.look = PartyLook::Current;
    view.dex = (DexKind)1;
    view.screen = DexScreen::Grid;
    view.window = MakeDexWindow(rows, 7, DexGridRows);
    Play(60);
    CHECK(Dex::s_takesTaps && s_hiddenBy == 512u);
    CHECK(Drawn(Dex::s_gridSheet, Btn::B)); Lift(); CHECK(s_pressed == std::vector<u32>{ KEY_B });
    CHECK(Drawn(Dex::s_gridSheet, Btn::A)); Lift(); CHECK(s_pressed == std::vector<u32>{ KEY_A });
    CHECK((int)Dex::s_sheet.rows.size() == DexGridRows);
    for (const auto &r : Dex::s_sheet.rows) CHECK(r.r.Bottom() <= DexGridHintsArea().y && PokedexArea(DexScreen::Grid).Bottom() <= DexGridHintsArea().y);
    {
        const int to = view.window.first + (view.window.cursor == view.window.first ? 1 : 0);
        CHECK(Drawn(Dex::s_sheet, to)); Lift(); CHECK(view.window.cursor == to);
        CHECK(Drawn(Dex::s_sheet, to)); Lift(); CHECK(s_pressed == std::vector<u32>{ KEY_A });
    }
    // The entry page comes up under a double tap: nothing. Then its own hints, also with the cards hidden.
    CHECK(Drawn(Dex::s_gridSheet, Btn::A));
    s_pressed.clear(); s_finger = true; Play(3); s_finger = false; Play(3);
    view.screen = DexScreen::Entry; view.window = MakeDexWindow(rows, 7, 1);
    Play(1); Drawn(Dex::s_sheet, Btn::B); s_finger = true; Play(3); s_finger = false; Play(60);
    CHECK(s_pressed == std::vector<u32>{ KEY_A });
    for (const auto &p : { std::make_pair(Btn::A, (u32)KEY_A), std::make_pair(Btn::Y, (u32)KEY_Y), std::make_pair(Btn::R, (u32)KEY_R), std::make_pair(Btn::B, (u32)KEY_B) })
    {
        CHECK(Drawn(Dex::s_sheet, p.first)); Lift(); CHECK(s_pressed == std::vector<u32>{ p.second });
    }
    view.infoHidden = true; Play(5);
    CHECK(Dex::s_sheet.hints.size() == 1 && Drawn(Dex::s_sheet, Btn::R)); Lift(); CHECK(s_pressed == std::vector<u32>{ KEY_R });
    view.infoHidden = false;
    // The Alola list as before.
    view.screen = DexScreen::List; view.dex = (DexKind)0; view.window = MakeDexWindow(rows, 7, DexListRows);
    Play(60);
    s_fx = 260.f; s_fy = (float)(PokedexArea(DexScreen::List).y + 29 + 21 * 2 + 8); Lift(200); CHECK(view.window.cursor == view.window.first + 2);
    Dex::show = false; Play(5); CHECK(!Dex::s_takesTaps && s_hiddenBy == 0);
    std::printf("dex_taps_test: %d checks, %d failed\n", s_checks, s_failures);
    return s_failures != 0;
}
