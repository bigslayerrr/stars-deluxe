// How Screens/OnlineBattle.cpp shows its pages in the three looks, and what a tap on them does. The file is built
// whole and driven with its own `online preview`: a frame of the plugin, a frame drawn, a finger.
#include <cstdio>
#include <string>
#include <vector>

#include "PartyData.hpp"
namespace OneScreen { bool FestivalPlazaDetected(u32, const std::string &) { return false; } }
#include "online_battle_host.hpp"
#include "../Sources/Screens/OnlineBattle.cpp"
#include "UI/Slices.hpp"

static std::vector<u8> s_pixels(400 * 240 * 3, 0);
namespace OneScreen
{
    PartyState ReadParty(u32) { return PartyState(); }
    BattleState ReadBattle(u32) { return BattleState(); }
    std::string OnlineTradeStatus(void) { return std::string(); }
    std::string SpeciesName(u16) { return std::string(); }
    std::string MsgLine(u32, u32, u32, u32) { return std::string(); }     // SpeciesData.cpp's NatureName
    bool PaneWatchText(unsigned, unsigned, std::string &, float *) { return false; }
    void SetPaneWatch(unsigned, const PaneKey *, unsigned) {}
    bool RegulationSelectRead(RegulationView &) { return false; }
    bool PickScreenRead(PickView &) { return false; }
    bool FieldChoices(std::vector<std::string> &, int &) { return false; }
    bool ButtonChoices(std::vector<std::string> &, int &) { return false; }
    bool TeamSelectQuestion(std::string &, std::string &) { return false; }
    UI::Surface SurfaceFromScreen(const CTRPluginFramework::Screen &) { return UI::Surface{ s_pixels.data(), 3, 400 * 3, UI::PixelFormat::BGR8, 400, 240 }; }
    namespace UI { void RequestAssets(void) {} }
}
using namespace OneScreen;

static int s_failures = 0, s_checks = 0;
#define CHECK(c) do { s_checks++; if (!(c)) { std::printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #c); s_failures++; } } while (0)

static void Look(UiStyle style, int motion = 0)
{
    Settings st = GetSettings();
    st.uiStyle = style; st.menuMotion = (u8)motion; st.reducedMotion = motion != 0;
    SetSettings(st);
}
static void Plugin(void) { OnlineBattleUpdate("FieldRo", 0, false, nullptr, 0); }
// Draws; whether anything new was drawn.
static std::string Raw(void)
{
    std::string all;
    for (const UI::Record::Slot &s : UI::Record::BlockForTest().slot) if (s.used != 0) all.append((const char *)s.data, s.used);
    return all;
}
static void Draw(void) { OnlineBattleOnScreen(CTRPluginFramework::Screen()); }
static void Frame(u32 ms = 17) { s_stubMs += ms; Plugin(); Draw(); }
static void Show(const std::string &what) { std::string out; CHECK(OnlineBattleTradeCommand("online preview " + what, out)); Frame(); Frame(); }
static bool Draws(const std::string &slice) { return Raw().find(slice) != std::string::npos; }

// A finger down and up on the hint for `b`, `after` ms from now.
static bool Tap(T::Button b, u32 after)
{
    s_stubMs += after;
    Plugin(); Draw();
    for (const T::PromptHit &h : s_hints)
        if (h.button == b)
        {
            s_fingerX = (float)h.r.x + (float)h.r.w / 2.f; s_fingerY = (float)h.r.y + (float)h.r.h / 2.f;
            s_finger = true; Frame(); Frame();
            const bool once = s_pressed.size() <= 1;
            s_finger = false; Frame(); Frame();
            return once;
        }
    return false;
}
static constexpr u32 Owner = 1u << 20;

int main()
{
    UI::Record::Init();
    const u32 flags = UI::Record::HostDraws | UI::Record::HostSlices | UI::Record::HostTouchSpansPicture;
    UI::Record::BlockForTest().hostFlags = flags;
    s_stubBusy = false;
    s_stubMs = 100000;

    // The current look: as it was, and it takes no taps.
    Look(UiStyle::Current);
    Show("rules");
    CHECK(!Raw().empty() && !Draws("o_dock") && s_hints.empty() && !OnlineBattleTakesTaps() && s_hiddenBy == 0);
    s_finger = true; Frame(1000); s_finger = false; Frame();
    CHECK(s_pressed.empty());

    // Another look while it is up: at once, and back.
    Look(UiStyle::AlolaEdge); Frame();
    CHECK(Draws("o_dock") && !Draws("hc_o_dock"));
    Look(UiStyle::Honeycomb); Frame();
    CHECK(Draws("hc_o_dock"));
    Look(UiStyle::Current); Frame();
    CHECK(!Draws("o_dock"));
    Look(UiStyle::AlolaEdge); Frame();

    const struct { const char *name, *slice; std::vector<T::Button> hints; } pages[] = {
        { "rules", "o_dock", { T::Button::A, T::Button::B, T::Button::Y } }, { "team", "t_entry_gold", { T::Button::A, T::Button::B, T::Button::Start } },
        { "ready", "o_vs", {} }, { "again", "o_card_again", { T::Button::A, T::Button::B } }, { "cancel", "o_ask_stop", { T::Button::A, T::Button::B } } };
    for (int motion = 0; motion < 3; motion++)
        for (int honey = 0; honey < 2; honey++)
        {
            Look(honey ? UiStyle::Honeycomb : UiStyle::AlolaEdge, motion);
            for (const auto &p : pages)
            {
                Show("off");
                CHECK(s_hints.empty() && !OnlineBattleShown() && !OnlineBattleTakesTaps() && (s_hiddenBy & Owner) == 0);
                Show(p.name);
                // Drawn until it stands, then no more. Motion Off: there at once.
                std::string last = Raw();
                int moved = 0;
                for (int i = 0; i < 120; i++) { Frame(); const std::string now = Raw(); moved += now != last ? i + 1 : 0; last = now; }
                CHECK(motion == 2 ? moved == 0 : moved > 0);
                CHECK(Draws(p.slice) && OnlineBattleTakesTaps() == !p.hints.empty() && ((s_hiddenBy & Owner) != 0) == !p.hints.empty());
                for (T::Button b : p.hints)
                {
                    s_pressed.clear();
                    s_confirmTaps = 0;
                    CHECK(Tap(b, 1000));
                    const u32 key = b == T::Button::A ? (u32)Key::A : b == T::Button::B ? (u32)Key::B : (u32)Key::Y;
                    if (b == T::Button::Start) CHECK(s_pressed.empty() && s_confirmTaps == 1);
                    else CHECK(s_pressed == std::vector<u32>{ key } && s_confirmTaps == 0);
                }
            }
        }

    // Confirm: not while the finger is down (the game would see it held), and its own tap isn't hidden from the game.
    Show("off"); Show("team");
    s_confirmTaps = 0;
    s_stubMs += 1000; Plugin(); Draw();
    for (const T::PromptHit &h : s_hints) if (h.button == T::Button::Start) { s_fingerX = (float)h.r.x + 4.f; s_fingerY = (float)h.r.y + 4.f; }
    s_finger = true;
    for (int i = 0; i < 60; i++) { Frame(); CHECK(s_confirmTaps == 0 && (s_hiddenBy & Owner) != 0); }
    s_finger = false;
    int open = 0;
    for (int i = 0; i < 60; i++) { Frame(); open += (s_hiddenBy & Owner) == 0; }
    CHECK(s_confirmTaps == 1 && open >= 18 && open <= 22 && (s_hiddenBy & Owner) != 0);
    // The page went away before the finger did: nothing.
    s_finger = true; Frame();
    Show("off");
    s_finger = false; Frame(); Frame();
    CHECK(s_confirmTaps == 1);

    // The second tap of a double tap never answers the question that came up under it.
    Show("again");
    s_pressed.clear();
    s_stubMs += 1000; Plugin(); Draw();
    Show("cancel");
    CHECK(Tap(T::Button::A, 120) && s_pressed.empty());
    CHECK(Tap(T::Button::A, 600) && s_pressed.size() == 1);

    // Not with the panel up, under the Plaza's own card, or where the finger isn't on the picture.
    s_pressed.clear();
    s_panel = PanelMode::Panel;
    Tap(T::Button::A, 1000);
    CHECK(s_pressed.empty() && !OnlineBattleTakesTaps() && (s_hiddenBy & Owner) == 0);
    s_panel = PanelMode::Off; s_plazaUp = true;
    Tap(T::Button::A, 1000);
    CHECK(s_pressed.empty() && !OnlineBattleTakesTaps());
    s_plazaUp = false;
    UI::Record::BlockForTest().hostFlags = UI::Record::HostDraws | UI::Record::HostSlices;
    Tap(T::Button::A, 1000);
    CHECK(s_pressed.empty() && !OnlineBattleTakesTaps());
    // An app that doesn't draw our slices keeps the current look.
    UI::Record::BlockForTest().hostFlags = UI::Record::HostDraws | UI::Record::HostTouchSpansPicture;
    Frame();
    CHECK(!Draws("o_card_again") && !OnlineBattleTakesTaps());

    std::printf("online_battle_hook_test: %d checks, %d failed\n", s_checks, s_failures);
    return s_failures != 0;
}
