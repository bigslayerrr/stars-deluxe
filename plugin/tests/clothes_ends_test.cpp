// The clothing shops' gold arrows and the fifth row. The game's list is read as Widescreen.cpp reads it (its slots
// and KisekaeScreenText, cut), Screens/KisekaeScreen.cpp runs whole. The test plays the game: five places on its screen, "???" past
// the ends of the list, a slider that stands for the cursor.
#include "taps_host.hpp"

#include <algorithm>
#include <cmath>
#include <cstring>

#include "AutoPanel.hpp"
#include "Screens/Dialogue.hpp"
#include "Widescreen.hpp"

namespace OneScreen
{
    static u32 s_tick = 100;
#include "build/clothes_read.inc"
    bool SellMessage(std::string &, std::string &) { return false; }
    bool FieldChoices(std::vector<std::string> &labels, int &cursor) { labels.clear(); cursor = -1; return false; }
    void SetHiddenPanes(const char *const *, unsigned, unsigned) {}
    void AutoPanelSetKisekae(bool) {}
}

#include "../Sources/Screens/KisekaeScreen.cpp"
using namespace OneScreen;

static constexpr float Middle = 100.f, RowStep = 34.f, BarY = 100.f, BarH = 150.f;
struct Game
{
    int rows = 12, cursor = 0, tab = 0;
    bool fitting = false;
    bool sixth = false;         // the game keeps one more row filled below the ones it shows
    bool late = false;          // ... but doesn't fill it anew for another category
    bool past = true;           // the row past the end is there (it may have faded out)
    std::string was;            // the sixth's words
    int mark = 0, lag = 0;      // the category marked in the row of icons; how many frames it comes after the list
    int Top(void) const { return std::max(-1, std::min(cursor - 2, rows - 4)); }     // the first place: -1 and `rows` are past the ends
};
static Game s_play;
static std::string Name(int tab, int i) { return "Piece " + std::to_string(tab) + "-" + std::to_string(i); }
static void Write(int slot, const std::string &name, const std::string &colour, float y, bool shown, bool inRow)
{
    KiseSlot &k = s_kise[slot];
    k.key = 0x1000 + (u32)slot;
    const std::string price = s_play.fitting ? "" : name[0] == '?' ? "123456789" : "1980";
    const std::string *of[3] = { &name, &colour, &price };
    for (int f = 0; f < 3; f++)
    {
        u16 text[KiseChars] = {};
        for (size_t i = 0; i < of[f]->size() && i + 1 < (size_t)KiseChars; i++) text[i] = (u8)(*of[f])[i];
        KiseRowText(k, f, text, shown, inRow, y, 255);
    }
}
static void Frame(void)
{
    s_stubMs += 17;
    s_tick++;
    Game &g = s_play;
    for (int p = 0; p < 5; p++)
    {
        const int i = g.Top() + p;
        const bool real = i >= 0 && i < g.rows;
        if (!real && !g.past) continue;
        Write(((i % 5) + 5) % 5, real ? Name(g.tab, i) : "??????????", real ? "Black" : "??????????", Middle + RowStep * (float)(2 - p), true, true);
    }
    if (g.sixth && g.Top() + 5 < g.rows)
    {
        if (!g.late || g.was.empty()) g.was = Name(g.tab, g.Top() + 5);
        Write(5, g.was, "Black", Middle - RowStep * 3.f, false, true);
    }
    s_kiseCurY = Middle + RowStep * (float)(2 - (g.cursor - g.Top())) - 11.f;
    s_kiseCurSeen = s_tick;
    static int s_late = 0;
    s_late = g.mark == g.tab ? 0 : s_late + 1;
    if (s_late > g.lag) g.mark = g.tab;
    for (int t = 0; t < 8; t++) { s_kiseTabX[t] = 20.f * (float)t; s_kiseTabY[t] = t == g.mark ? 190.f : 200.f; s_kiseTabSeen[t] = s_tick; }
    s_kiseBarY = BarY; s_kiseBarH = BarH;
    s_kiseSliderY = BarY + BarH / 2.f - BarH * (float)g.cursor / (float)std::max(1, g.rows - 1);
    s_kiseSliderSeen = g.rows > 4 ? s_tick : 0;
    if (g.fitting)
        for (int b = 0; b < 2; b++) { s_kiseBtn[b][0] = 'Y'; s_kiseBtnSeen[b] = s_tick; }
    KisekaeUpdate(SceneKisekae);
    KisekaeOnScreen(CTRPluginFramework::Screen());
}
static void Play(int n) { for (int i = 0; i < n; i++) Frame(); }
static void Leave(void) { s_tick += 10; KisekaeUpdate(""); s_play = Game(); std::memset(s_kise, 0, sizeof(s_kise)); s_kiseBtnSeen[0] = s_kiseBtnSeen[1] = 0; }

// What the panel shows: the number of its first and last row, and its arrows.
struct Shown { int first = -1, last = -1; bool up = false, down = false; };
static Shown Panel(void)
{
    Shown s;
    if (s_now.rows.empty()) return s;
    const int n = (int)s_now.rows.size(), from = n > 5 ? std::max(0, std::min(n - 5, s_now.cursor - 2)) : 0, to = std::min(n, from + 5) - 1;
    auto number = [](const KisekaeRow &r) { return std::atoi(r.name.c_str() + r.name.find('-') + 1); };
    s.first = number(s_now.rows[from]); s.last = number(s_now.rows[to]);
    s.up = s_now.above || from > 0; s.down = s_now.below || to < n - 1;
    return s;
}
// An arrow means a row that is not on the panel, and nothing else. `ahead`: the game has not come to this list's end yet, so nobody
// can know that the last row on the panel is the list's last: the arrow down may stand there too long, but is never missing.
static void Right(bool ahead = false)
{
    const Shown s = Panel();
    s_where = "tab " + std::to_string(s_play.tab) + ", row " + std::to_string(s_play.cursor) + " of " + std::to_string(s_play.rows) + ", shown " + std::to_string(s.first) + " to " + std::to_string(s.last);
    CHECK(s_now.on && s_now.cursor >= 0 && s_now.rows[s_now.cursor].name == Name(s_play.tab, s_play.cursor));
    CHECK(s.up == (s.first > 0));
    CHECK(s.down == (s.last < s_play.rows - 1) || (ahead && s.down));
}

int main()
{
    UI::Record::Init();
    HostFlags(Touching);
    s_stubBusy = false;
    s_stubMs = 100000;
    SetKisekaeCapture(true);
    for (int look = 0; look < 3; look++)
        for (int fitting = 0; fitting < 2; fitting++)
            for (int rows : { 2, 4, 5, 6, 8, 12, 40 })
            {
                Look(look, 0);
                Leave();
                s_play.rows = rows; s_play.fitting = fitting != 0;
                // Down the whole list and up again, a row at a time.
                for (int i = 0; i < rows; i++) { s_play.cursor = i; Play(20); Right(i < rows - 1); }
                for (int i = rows - 1; i >= 0; i--) { s_play.cursor = i; Play(20); Right(); }
                for (int i = 0; i < rows; i++) { s_play.cursor = i; Play(20); Right(); }
                // Fast: right again as soon as it stands.
                for (int i = rows - 1; i >= 0; i--) { s_play.cursor = i; Play(2); }
                Play(20); Right();
            }

    // The row past the end fades out: the arrow stays right.
    Leave();
    Play(20); Right();
    s_play.past = false;
    Play(20); Right();

    // Two categories, each with its own ends. The rows and the tab don't change in the same frame.
    for (int lag = 0; lag < 6; lag++)
    {
        Leave();
        s_play.lag = lag;
        for (int round = 0; round < 3; round++)
            for (int tab : { 0, 1 })
            {
                s_play.tab = tab; s_play.cursor = 0;
                for (int i : { 0, 1, 2, 3, 4, 3, 2 }) { s_play.cursor = i; Play(20); Right(); }
            }
    }

    // The shop's pieces and the wardrobe's are not one list: the wardrobe has fewer in the same category.
    Leave();
    for (int i : { 0, 1, 2 }) { s_play.cursor = i; Play(20); Right(); }
    s_play.fitting = true; s_play.rows = 6; s_play.cursor = 0;
    for (int i : { 0, 1, 2, 3, 4, 5 }) { s_play.cursor = i; Play(20); Right(i < 5); }

    // The fifth place at the top of the list: empty if the game has no text for it, filled if it has.
    Leave();
    Play(20);
    CHECK(s_now.rows.size() == 4 && Panel().down);
    Leave();
    s_play.sixth = true;
    Play(20); Right();
    CHECK(s_now.rows.size() == 5 && s_now.rows[4].name == Name(0, 4) && s_now.rows[4].price == "1,980" && s_now.cursor == 0);
    Leave();
    s_play.sixth = true; s_play.rows = 5;
    Play(20); Right(true);
    CHECK(s_now.rows.size() == 5);
    // Left over from the category before: not ours to show.
    Leave();
    s_play.sixth = s_play.late = true;
    Play(20); Right();
    CHECK(s_now.rows.size() == 5);
    s_play.tab = 1;
    Play(20); Right();
    CHECK(s_now.rows.size() == 4);

    std::printf("clothes_ends_test: %d checks, %d failed\n", s_checks, s_failures);
    return s_failures ? 1 : 0;
}
