// Host tests for the redesigned Options / Stars menu model: Sources/SettingsMenu.cpp.
// Every row reads and writes the settings it shows, every value round-trips through the ini, the
// highlighted row is always in view, and the buttons do what the footer says.

#include "SettingsMenu.hpp"
#include "SettingsFile.hpp"

#include <algorithm>
#include <cstdio>
#include <set>
#include <string>
#include <vector>

using namespace OneScreen;
using namespace OneScreen::SettingsMenu;

static int s_failures = 0;
static int s_checks = 0;

#define CHECK(cond)                                                             \
    do                                                                          \
    {                                                                           \
        s_checks++;                                                             \
        if (!(cond))                                                            \
        {                                                                       \
            s_failures++;                                                       \
            std::printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond);         \
        }                                                                       \
    } while (0)

static void TestTable(void)
{
    std::set<std::string> ids, keys;
    for (int i = 0; i < RowCount; i++)
    {
        const RowDef &d = Def((Row)i);
        CHECK((int)d.row == i);                       // the table is in Row order
        CHECK(ids.insert(d.id).second);               // one TR key per row
        CHECK(d.count >= 2 && d.count <= 7);
        for (int v = 0; v < d.count; v++) CHECK(d.values[v] != nullptr);
        if (d.flags & FlagGame)
        {
            CHECK(d.key == nullptr);
            CHECK(d.applies == Applies::OnConfirm);
            CHECK(d.gameRow < 5);
        }
        else
        {
            CHECK(d.key != nullptr && d.section != nullptr);
            CHECK(keys.insert(d.key).second);         // one ini key per row
            for (int v = 0; v < d.count; v++) CHECK(d.ini[v] != nullptr);
        }
    }
    // The five game rows, each on its own row of the game's screen.
    std::set<int> gameRows;
    for (int i = 0; i < RowCount; i++)
        if (IsGame((Row)i)) gameRows.insert(Def((Row)i).gameRow);
    CHECK(gameRows.size() == 5);
}

// Every value of every row: Set/Get agree, and writing its ini line then reading the file back
// gives the same value with no warnings.
static void TestRoundTrip(void)
{
    const std::string base = DefaultSettingsText();
    for (int i = 0; i < RowCount; i++)
    {
        const Row row = (Row)i;
        const RowDef &d = Def(row);
        if (d.flags & FlagGame)
        {
            Settings s;
            CHECK(Get(s, row) == -1);
            CHECK(!Set(s, row, 0));
            continue;
        }
        for (int v = 0; v < d.count; v++)
        {
            Settings s;
            CHECK(Set(s, row, v));
            CHECK(Get(s, row) == v);
            IniWrite w[2];
            const int n = IniWrites(row, v, w);
            CHECK(n == (row == Row::Speed ? 2 : 1));
            std::string text = base;
            for (int k = 0; k < n; k++) text = SetIniValue(text, w[k].section, w[k].key, w[k].value);
            std::vector<std::string> warnings;
            const Settings back = ParseSettings(text, warnings);
            CHECK(warnings.empty());
            if (!warnings.empty()) std::printf("  %s = %s: %s\n", d.key, d.ini[v], warnings[0].c_str());
            const int want = v;
            CHECK(Get(back, row) == want);
            if (Get(back, row) != want) std::printf("  %s = %s read back as %d\n", d.key, d.ini[v], Get(back, row));
        }
        Settings s;
        CHECK(!Set(s, row, -1));
        CHECK(!Set(s, row, d.count));
    }
}

// The defaults the menu shows are the ones in the default file (and the approved ones).
static void TestDefaults(void)
{
    std::vector<std::string> warnings;
    const Settings file = ParseSettings(DefaultSettingsText(), warnings);
    CHECK(warnings.empty());
    const Settings code;
    for (int i = 0; i < RowCount; i++)
        if (!IsGame((Row)i))
        {
            CHECK(Get(code, (Row)i) == Get(file, (Row)i));
            if (Get(code, (Row)i) != Get(file, (Row)i)) std::printf("  default differs: %s\n", Def((Row)i).id);
        }
    CHECK(Get(code, Row::Font) == 1);           // Nunito (owner-approved)
    CHECK(Get(code, Row::UiStyle) == 1);        // Alola Edge (testers, 19 Dec)
    CHECK(Get(code, Row::OppParty) == 0);       // Off
    CHECK(Get(code, Row::BattleSize) == 1);     // Small
    CHECK(Get(code, Row::Follower) == 0);       // Off (experimental)
    CHECK(Get(code, Row::Outlines) == 0);
    CHECK(Get(code, Row::Shiny) == 1);          // 1/4096
    CHECK(Get(code, Row::Speed) == 0);
    CHECK(DefaultSettingsText().find("ui_font = nunito") != std::string::npos);
    CHECK(DefaultSettingsText().find("ui_style = d") != std::string::npos);
    CHECK(DefaultSettingsText().find("opponent_party = off") != std::string::npos);
}

static void TestNewKeys(void)
{
    std::vector<std::string> w;
    Settings s = ParseSettings("[display]\nui_style = e\nui_font = original\n[battle]\nopponent_party = on\n", w);
    CHECK(w.empty() && (int)s.uiStyle == 2 && s.gameFont && s.opponentParty);
    w.clear();
    s = ParseSettings("ui_style = D\nui_font = Nunito\n", w);
    CHECK(w.empty() && (int)s.uiStyle == 1 && !s.gameFont);
    w.clear();
    s = ParseSettings("ui_style = purple\nui_font = comic\nopponent_party = maybe\n", w);
    CHECK(w.size() == 3 && (int)s.uiStyle == 1 && !s.gameFont && !s.opponentParty);
    // An old file without the keys keeps the defaults.
    w.clear();
    s = ParseSettings("[display]\noutlines = on\n", w);
    CHECK(w.empty() && (int)s.uiStyle == 1 && !s.gameFont && !s.opponentParty);
    // switch_prompt sits between them on the line.
    CHECK(DescribeSettings(s).find("ui_style alola_edge, switch_prompt off, opponent_party off") != std::string::npos);
}

static void TestSpeedCustom(void)
{
    Settings s;
    s.battleMessages = BattleSpeed::Fast;
    s.battleBars = BattleSpeed::Instant;
    CHECK(Get(s, Row::Speed) == -1);                       // Custom
    CHECK(Step(-1, 3, 1) == 0 && Step(-1, 3, -1) == 2);    // the first press picks an end
    CHECK(Set(s, Row::Speed, 1) && s.battleMessages == BattleSpeed::Fast && s.battleBars == BattleSpeed::Fast);
    s.shinyOdds = 3000;
    CHECK(Get(s, Row::Shiny) == -1);
}

static void TestTabsAndItems(void)
{
    const std::vector<Tab> o = Tabs(Menu::Options), st = Tabs(Menu::Stars);
    CHECK(o.size() == 5 && o[0] == Tab::Display && o[4] == Tab::Experimental);
    CHECK(st.size() == 6 && st[0] == Tab::Quick && st[1] == Tab::Display);
    // Every row once in Options (with the Android row), the game's rows never in the Stars menu.
    std::vector<int> seenOptions(RowCount, 0), seenStars(RowCount, 0);
    for (Tab t : o)
        for (const Item &it : Items(Menu::Options, t, true))
            if (!it.heading) seenOptions[(int)it.row]++;
    for (Tab t : st)
        for (const Item &it : Items(Menu::Stars, t, true))
            if (!it.heading) seenStars[(int)it.row]++;
    for (int i = 0; i < RowCount; i++)
    {
        bool held = false;
        CHECK(seenOptions[i] == (held ? 0 : 1));
        CHECK(seenStars[i] == (held || IsGame((Row)i) ? 0 : 1));
    }
    // Screen Shape only where the host follows it.
    bool shape = false;
    for (const Item &it : Items(Menu::Options, Tab::Display, false)) shape |= !it.heading && it.row == Row::Shape;
    CHECK(!shape);
    // Headings never end a list or stand back to back.
    for (Menu m : { Menu::Options, Menu::Stars })
        for (Tab t : Tabs(m))
        {
            const std::vector<Item> items = Items(m, t, true);
            for (size_t i = 0; i < items.size(); i++)
                if (items[i].heading) CHECK(i + 1 < items.size() && !items[i + 1].heading);
        }
    CHECK(Items(Menu::Stars, Tab::Quick, true).empty() && Items(Menu::Options, Tab::Language, true).empty());
    CHECK(std::string(TabId(Tab::Experimental)) == "experimental");
}

static int IndexOf(const std::vector<Item> &items, Row row)
{
    for (int i = 0; i < (int)items.size(); i++)
        if (!items[i].heading && items[i].row == row) return i;
    return -1;
}

// The row the help card shows is in view and highlighted.
static void TestScroll(void)
{
    const Geometry g;
    for (Menu m : { Menu::Options, Menu::Stars })
    {
        const std::vector<Item> items = Items(m, Tab::Gameplay, true);
        const int at = IndexOf(items, Row::LookOnix);
        CHECK(at > 0 && items[at - 1].heading);
        // Opening on Crystal Onix: it is drawn, and its SHINY LOOKS heading right above it.
        const int first = ScrollTo(items, at, g);
        CHECK(first == at - 1);
        CHECK(at < first + Fits(items, first, g));
        // From the top of the list, a jump to it scrolls it into view.
        const int f2 = Scroll(items, 0, at, g);
        CHECK(f2 <= at && at < f2 + Fits(items, f2, g));
        // Walking down the whole list and back up, the cursor is always in view.
        State st;
        st.menu = m;
        st.tab = m == Menu::Stars ? 3 : 2;
        EnterTab(st, items);
        int values[RowCount];
        for (int i = 0; i < RowCount; i++) values[i] = 0;
        int headings = 0;
        for (const Item &it : items) headings += it.heading ? 1 : 0;
        const int rows = (int)items.size() - headings;
        for (int step = 0; step < rows * 2 + 3; step++)
        {
            Press(st, step < rows + 1 ? Key::Down : Key::Up, items, values, g);
            CHECK(!items[st.sel].heading);
            CHECK(st.first <= st.sel && st.sel < st.first + Fits(items, st.first, g));
        }
    }
    // A short list never scrolls.
    const std::vector<Item> exp = Items(Menu::Stars, Tab::Experimental, true);
    CHECK(Fits(exp, 0, g) == (int)exp.size());
    CHECK(Scroll(exp, 0, (int)exp.size() - 1, g) == 0);
    // A heading is only drawn with a row under it.
    Geometry tight;
    tight.area = tight.rowH + tight.headH - 1;
    const std::vector<Item> gp = Items(Menu::Stars, Tab::Gameplay, true);
    const int head = IndexOf(gp, Row::Shiny) - 1;
    CHECK(gp[head].heading && Fits(gp, head, tight) == 0);
}

static void TestPress(void)
{
    const Geometry g;
    Settings s;
    int values[RowCount];
    for (int i = 0; i < RowCount; i++) values[i] = Get(s, (Row)i);
    State st;
    st.menu = Menu::Stars;
    // Quick: a 2 x 3 grid of tiles.
    CHECK(Press(st, Key::Right, {}, values, g).did == Did::Moved && st.sel == 1);
    CHECK(Press(st, Key::Right, {}, values, g).did == Did::Nothing);
    CHECK(Press(st, Key::Down, {}, values, g).did == Did::Moved && st.sel == 3);
    Result r = Press(st, Key::A, {}, values, g);
    CHECK(r.did == Did::Picked && r.value == 3 && QuickId((Quick)r.value) == std::string("reset_now"));   // the screen asks for a second A first: stars_menu_test RESET
    // L at the first tab stays; R moves to Display.
    CHECK(Press(st, Key::L, {}, values, g).did == Did::Nothing && st.tab == 0);
    CHECK(Press(st, Key::R, {}, values, g).did == Did::TabChanged && st.tab == 1);
    std::vector<Item> items = Items(Menu::Stars, Tab::Display, false);
    EnterTab(st, items);
    CHECK(items[st.sel].row == Row::UiStyle && st.first == 0);
    // Right on Battle/UI Style: Current -> Alola Edge; at the end nothing.
    values[(int)Row::UiStyle] = 0;
    r = Press(st, Key::Right, items, values, g);
    CHECK(r.did == Did::Changed && r.row == Row::UiStyle && r.value == 1);
    values[(int)Row::UiStyle] = 2;
    CHECK(Press(st, Key::Right, items, values, g).did == Did::Nothing);
    CHECK(Press(st, Key::Left, items, values, g).value == 1);
    // Up from the first row wraps to the last.
    CHECK(Press(st, Key::Up, items, values, g).did == Did::Moved && st.sel == (int)items.size() - 1);
    // A on a row: the next value, from the last back to the first (the footer's "A Change"); B closes.
    {
        State a = st;
        a.sel = FirstRow(items);
        values[(int)Row::UiStyle] = 1;
        CHECK(Press(a, Key::A, items, values, g).value == 2);
        values[(int)Row::UiStyle] = 2;
        r = Press(a, Key::A, items, values, g);
        CHECK(r.did == Did::Changed && r.row == Row::UiStyle && r.value == 0);
    }
    CHECK(Press(st, Key::B, items, values, g).did == Did::Close);
    // R to the last tab, then no further.
    for (int i = 0; i < 10; i++) Press(st, Key::R, items, values, g);
    CHECK(st.tab == 5);
    // Language: a list of seven, A picks.
    st.tab = 4;
    st.sel = 0;
    CHECK(Press(st, Key::Up, {}, values, g).did == Did::Nothing);
    for (int i = 0; i < 10; i++) Press(st, Key::Down, {}, values, g);
    CHECK(st.sel == LanguageCount - 1);
    r = Press(st, Key::A, {}, values, g);
    CHECK(r.did == Did::Picked && LanguageCode(r.value) == std::string("pt-BR"));
    CHECK(LanguageIndex("") == 0 && LanguageIndex("fr") == 3 && LanguageIndex("ja") == -1);
    // Options: the game's rows change through the screen's value.
    st = State();
    st.menu = Menu::Options;
    st.tab = 2;
    items = Items(Menu::Options, Tab::Gameplay, false);
    EnterTab(st, items);
    CHECK(items[st.sel].row == Row::GameTextSpeed);
    values[(int)Row::GameTextSpeed] = 1;
    r = Press(st, Key::Right, items, values, g);
    CHECK(r.did == Did::Changed && r.row == Row::GameTextSpeed && r.value == 2);
}

int main(void)
{
    TestTable();
    TestRoundTrip();
    TestDefaults();
    TestNewKeys();
    TestSpeedCustom();
    TestTabsAndItems();
    TestScroll();
    TestPress();
    std::printf("settings_menu_test: %d checks, %d failed\n", s_checks, s_failures);
    return s_failures ? 1 : 0;
}
