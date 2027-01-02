// The clothing shops by taps. Screens/KisekaeScreen.cpp runs whole; the test plays the game (its list,
// tabs, questions and what a key does to them) and the finger.
#include "taps_host.hpp"

#include "AutoPanel.hpp"
#include "Screens/Dialogue.hpp"
#include "Widescreen.hpp"

#include "../Sources/Screens/KisekaeScreen.cpp"

static OneScreen::KisekaeText s_game;
static std::vector<std::string> s_choices;
static std::string s_line;
static int s_choice = 0;
static bool s_there = true;

namespace OneScreen
{
    void SetKisekaeCapture(bool) {}
    bool KisekaeScreenText(KisekaeText &out) { out = s_game; return s_there; }
    bool SellMessage(std::string &a, std::string &b) { a = s_line; b.clear(); return !a.empty(); }
    bool FieldChoices(std::vector<std::string> &labels, int &cursor) { labels = s_choices; cursor = s_choices.empty() ? -1 : s_choice; return !labels.empty(); }
    void SetHiddenPanes(const char *const *, unsigned, unsigned) {}
    void AutoPanelSetKisekae(bool) {}
}
using namespace OneScreen;


// The game answers a direction key at once and nothing else; the test decides what A and B do.
static void Frame(void)
{
    s_stubMs += 17;
    const size_t before = s_pressed.size();
    KisekaeUpdate(SceneKisekae);
    if (s_pressed.size() > before)
    {
        const u32 key = s_pressed.back();
        const int step = key == KEY_DDOWN || key == KEY_DRIGHT ? 1 : key == KEY_DUP || key == KEY_DLEFT ? -1 : 0;
        if (!s_choices.empty()) s_choice = std::max(0, std::min((int)s_choices.size() - 1, s_choice + (key & (KEY_DDOWN | KEY_DUP) ? step : 0)));
        else if (key & (KEY_DDOWN | KEY_DUP)) s_game.cursor = std::max(0, std::min((int)s_game.rows.size() - 1, s_game.cursor + step));
        else if (key & (KEY_DLEFT | KEY_DRIGHT)) s_game.tab = std::max(0, std::min(s_game.tabs - 1, s_game.tab + step));
    }
    KisekaeOnScreen(CTRPluginFramework::Screen());
}
static void Play(int n) { for (int i = 0; i < n; i++) Frame(); }
static TapSheet All(void) { TapSheet all; for (TapSheet &s : s_sheets) all.Add(s); return all; }
static bool Hint(Btn b) { for (const auto &h : All().hints) if (h.button == b) { To(h.r); return true; } return false; }
static bool Row(int index) { for (const auto &h : All().rows) if (h.index == index) { To(h.r); return true; } return false; }
static void Lift(int rest = 40) { s_finger = true; Play(4); s_finger = false; Play(rest); }
static u32 Tap(Btn b) { s_pressed.clear(); if (!Hint(b)) return 0xFFFF; Lift(); return s_pressed.size() == 1 ? s_pressed[0] : 0; }

static KisekaeRow Piece(const std::string &name, const std::string &price) { KisekaeRow r; r.name = name; r.colour = "Black"; r.price = price; return r; }
static void Shop(void)
{
    s_game = KisekaeText();
    for (int i = 0; i < 5; i++) s_game.rows.push_back(Piece("Shirt " + std::to_string(i), "1,980"));
    s_game.cursor = 1; s_game.tab = 1; s_game.tabs = 8; s_game.message = "How about a nice shirt?";
    s_choices.clear(); s_line.clear(); s_choice = 0; s_there = true;
}
static void Fitting(void)
{
    Shop();
    for (KisekaeRow &r : s_game.rows) r.price.clear();
    s_game.message.clear(); s_game.buttonY = "Mirror"; s_game.buttonX = "Reset";
}

int main()
{
    UI::Record::Init();
    HostFlags(Touching);
    s_stubBusy = false;
    s_stubMs = 100000;
    for (int motion = 0; motion < 3; motion++)
        for (int look = 0; look < 3; look++)
        {
            Look(look, motion);
            Shop(); Play(90);
            CHECK(KisekaeTakesTaps() && s_hiddenBy == TouchOwner);
            CHECK(Tap(Btn::B) == KEY_B);                              // the way out
            CHECK(Tap(Btn::A) == KEY_A);
            // A row walks the game's cursor there; the one it is on is A.
            for (int row : { 4, 0, 3 })
            {
                s_pressed.clear();
                CHECK(Row(row)); Lift(90);
                CHECK(s_game.cursor == row);
                for (u32 k : s_pressed) CHECK(k == KEY_DDOWN || k == KEY_DUP);
                s_pressed.clear();
                CHECK(Row(row)); Lift();
                CHECK(s_pressed == std::vector<u32>{ KEY_A });
            }
            // Tabs.
            for (int tab : { 2, 1, 0 })
            {
                CHECK(Row(TapsTab + tab)); Lift(60);
                CHECK(s_game.tab == tab && s_game.cursor == 3);
            }
            Play(60);
            // A double tap on B is one B, and nothing in the question that comes up under it.
            s_pressed.clear();
            CHECK(Hint(Btn::A));
            s_finger = true; Play(3); s_finger = false; Play(3);
            s_line = "That will be 1980. OK?"; s_choices = { "Yes", "No" };
            Play(2); s_finger = true; Play(3); s_finger = false; Play(60);
            CHECK(s_pressed == std::vector<u32>{ KEY_A });
            // One tap answers.
            for (int row : { 1, 0 })
            {
                s_pressed.clear();
                CHECK(Row(row)); Lift(60);
                CHECK(s_choice == row && s_pressed.back() == KEY_A && s_pressed.size() == 2);
            }
            CHECK(!Row(TapsTab + 1) && !Row(4));                    // the list behind it takes nothing
            // The game asks and its words can't be read: no question is drawn, and a tap on the list is no answer. A and B by the
            // finger still are, so nobody is stuck; the keys go to the game by themselves.
            for (int unread = 0; unread < 2; unread++)
            {
                Shop(); Play(90);
                s_line = unread ? "That will be 1980. OK?" : ""; s_choices = { "Yes", "No" }; Play(60);
                if (unread) { s_line.clear(); Play(1); }            // read, then not on the frame of the tap
                s_pressed.clear();
                for (int row = 0; row < 7; row++) CHECK(!Row(row));
                for (int tab = 0; tab < 8; tab++) CHECK(!Row(TapsTab + tab));
                for (float y = 4.f; y < 206.f; y += 10.f) { s_fx = 320.f; s_fy = y; Lift(20); }
                CHECK(s_pressed.empty() && s_choice == 0);
                CHECK(Tap(Btn::B) == KEY_B);
                Play(60);
                CHECK(Tap(Btn::A) == KEY_A);
                // Its words are there again: the answers take taps.
                s_line = "That will be 1980. OK?"; Play(60);
                s_pressed.clear();
                CHECK(Row(1)); Lift(60);
                CHECK(s_choice == 1 && s_pressed == (std::vector<u32>{ KEY_DDOWN, KEY_A }));
                // Over, and the list is one again.
                s_line.clear(); s_choices.clear(); Play(60);
                s_pressed.clear();
                CHECK(Row(3)); Lift(90);
                CHECK(s_game.cursor == 3);
                // The scene goes with such a question up: nothing is pressed any more, and the touch is the game's.
                s_choices = { "Yes", "No" }; Play(60); s_pressed.clear();
                for (int i = 0; i < 60; i++) { s_stubMs += 17; KisekaeUpdate("FieldRo"); }
                CHECK(s_pressed.empty() && !KisekaeTakesTaps() && s_hiddenBy == 0);
            }

            // The fitting room: Y, X, the way out. A tab, then the mirror's own page.
            Fitting(); Play(90);
            CHECK(Tap(Btn::B) == KEY_B);
            // The longest list the game shows: every row and tab still there for a finger.
            for (int i = 5; i < 7; i++) s_game.rows.push_back(Piece("Shirt " + std::to_string(i), ""));
            Play(90);
            { int rows = 0, tabs = 0; for (int i = 0; i < 7; i++) rows += Row(i); for (int i = 0; i < 8; i++) tabs += Row(TapsTab + i); CHECK(rows >= 5 && tabs >= (look == 0 ? 2 : 7)); if (motion == 0) std::printf("  look %d: %d rows, %d tabs\n", look, rows, tabs); }
            CHECK(Tap(Btn::Y) == KEY_Y && Tap(Btn::X) == KEY_X);
            s_game.rows.clear(); s_game.cursor = -1; s_game.help = { "Turn:", "Circle Pad", "Zoom:", "Up and down" };
            Play(90);
            CHECK(Tap(Btn::B) == KEY_B && All().rows.empty());
            s_game.help.clear(); s_game.empty = "No socks available."; s_game.buttonY.clear(); s_game.buttonX.clear();
            Play(90);
            CHECK(Tap(Btn::B) == KEY_B);                              // an empty category
            CHECK(Row(TapsTab)); Lift(60);
            CHECK(s_game.tab == 0);

            // A held finger is one tap; the panel over the picture, or a finger that isn't on it, is none.
            Shop(); Play(90);
            s_pressed.clear();
            CHECK(Hint(Btn::B)); s_finger = true; Play(300); s_finger = false; Play(5);
            CHECK(s_pressed.size() == 1);
            s_mode = PanelMode::Full; Play(20);
            CHECK(!KisekaeTakesTaps() && s_hiddenBy == 0 && Tap(Btn::B) == 0);
            s_mode = PanelMode::Off;
            HostFlags(UI::Record::HostDraws | UI::Record::HostSlices); Play(20);
            CHECK(!KisekaeTakesTaps() && Tap(Btn::B) == 0);
            HostFlags(Touching); Play(60);
            CHECK(Tap(Btn::B) == KEY_B);
            // Left with the list still up, as B does in the game: the scene goes in one frame, and nobody else gives the touch back.
            Shop(); Play(90);
            CHECK(KisekaeTakesTaps() && s_hiddenBy == TouchOwner);
            for (int i = 0; i < 60; i++) { s_stubMs += 17; KisekaeUpdate(i < 10 ? "" : "FieldRo"); }
            CHECK(!KisekaeTakesTaps() && s_hiddenBy == 0);
            // Gone: nothing left to tap, and the game has its touch screen back.
            s_there = false; Play(60);
            CHECK(All().hints.empty() && !KisekaeTakesTaps() && s_hiddenBy == 0);
        }
    std::printf("clothes_taps_test: %d checks, %d failed\n", s_checks, s_failures);
    return s_failures != 0;
}
