// The redesigned Options / Stars menus (Screens/SettingsMenuView.cpp) drawn in
// styles D and E from the SettingsMenu model: every tab draws inside the canvas and the HD host's
// list (hires smoke), taps land on what is drawn, and previews are written for review.
#include "Screens/SettingsMenuView.hpp"
#include "Settings.hpp"
#include "hires_screen_smoke.hpp"
#include "UI/Record.hpp"
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include "UI/Design.hpp"
#include "UI/GameAssets.hpp"
#include <string>
#include <vector>
using namespace OneScreen;
using namespace OneScreen::SettingsMenu;
static int failures = 0;
#define CHECK(c) do { if (!(c)) { std::printf("FAIL %d: %s\n", __LINE__, #c); ++failures; } } while (0)

// A row far down the Gameplay list, so the list opens scrolled.
static const Row s_deepRow = Row::LookOnix;

static View Make(Menu menu, Tab tab, UI::MenuKit::Look look, Row select = Row::Count)
{
    View v;
    v.look = look;
    v.st.menu = menu;
    const std::vector<Tab> tabs = Tabs(menu);
    for (int i = 0; i < (int)tabs.size(); i++) if (tabs[i] == tab) v.st.tab = i;
    v.items = Items(menu, tab, false);
    Settings s;
    for (int r = 0; r < (int)Row::Count; r++) v.values[r] = Get(s, (Row)r);
    v.values[(int)Row::GameTextSpeed] = 2; v.values[(int)Row::GameEffects] = 0; v.values[(int)Row::GameBattleStyle] = 0;
    v.values[(int)Row::GameButtonMode] = 0; v.values[(int)Row::GamePartyBox] = 0;
    EnterTab(v.st, v.items);
    if (select != Row::Count)
        for (int i = 0; i < (int)v.items.size(); i++)
            if (!v.items[i].heading && v.items[i].row == select)
            {
                v.st.sel = i;
                v.st.first = Scroll(v.items, v.st.first, i, ListGeometry(look));
            }
    v.saveCombo = "R + Y"; v.pcCombo = "R + X"; v.photoCombo = "L + Y";
    return v;
}

static void Preview(const char *dir, const std::string &file, const View &v)
{
    auto draw = [&](UI::Canvas &c) { Draw(c, v); };
    const int width = 1000, height = 600;
    std::vector<UI::u8> pixels((size_t)width * height * 3, 0);
    for (size_t i = 0; i < pixels.size(); i += 3) { pixels[i] = 0x50; pixels[i + 1] = 0x80; pixels[i + 2] = 0x40; }
    UI::Surface surface{ pixels.data(), 3, width * 3, UI::PixelFormat::BGR8, width, height };
    UI::Canvas canvas(surface, 0, 0, 2.5f);
    draw(canvas);
    CHECK(HiResScreenSmoke::Run(UI::Rect{ 0, 0, UI::ScreenW, UI::ScreenH }, 0, draw));
    if (!dir) return;
    {
        // The HD layer as drawn (RGBA8 staging at HiResScale, transparent where nothing drew): over green.
        using HiResScreenSmoke::staging; const int w = HiResScreenSmoke::width, h = HiResScreenSmoke::height, st = HiResScreenSmoke::stride;
        const std::string hd = std::string(dir) + "/hd-" + file;
        FILE *g = std::fopen(hd.c_str(), "wb");
        if (g)
        {
            std::fprintf(g, "P6\n%d %d\n255\n", w, h);
            for (int y = 0; y < h; y++)
                for (int x = 0; x < w; x++)
                {
                    const UI::u8 *p = staging.data() + 64 + (size_t)y * st + x * 4;
                    const int a = p[3], bg[3] = { 0x40, 0x80, 0x50 };
                    UI::u8 rgb[3];
                    for (int c = 0; c < 3; c++) rgb[c] = (UI::u8)((p[c] * a + bg[c] * (255 - a)) / 255);
                    std::fwrite(rgb, 1, 3, g);
                }
            std::fclose(g);
        }
    }
    const std::string path = std::string(dir) + "/" + file;
    FILE *f = std::fopen(path.c_str(), "wb");
    CHECK(f); if (!f) return;
    std::fprintf(f, "P6\n%d %d\n255\n", width, height);
    for (size_t i = 0; i < pixels.size(); i += 3) { const UI::u8 rgb[] = { pixels[i + 2], pixels[i + 1], pixels[i] }; std::fwrite(rgb, 1, 3, f); }
    std::fclose(f);
}

static void Strings()
{
    for (int r = 0; r < (int)Row::Count; r++)
    {
        const RowDef &d = Def((Row)r);
        CHECK(!RowLabel((Row)r).empty());
        CHECK(!RowHelp((Row)r).empty());
        for (int i = 0; i < d.count; i++)
        {
            const std::string t = ValueText((Row)r, i);
            CHECK(!t.empty() && t != d.values[i]);   // every value word has its text
            if (t.empty() || t == d.values[i]) std::printf("  value %s/%s\n", d.id, d.values[i]);
        }
    }
    CHECK(ValueText(Row::Speed, -1) == "Custom");
    // The look before Alola Edge is called Classic on screen; what the ini holds stays `current`.
    for (int i = 0; i < Def(Row::UiStyle).count; i++)
        if (std::string(Def(Row::UiStyle).values[i]) == "current") CHECK(ValueText(Row::UiStyle, i) == "Classic");
    CHECK(ValueText(Row::Shiny, 0).rfind("1/", 0) == 0);
}

static void Taps()
{
    using UI::MenuKit::Look;
    for (Look look : { Look::D, Look::E })
    {
        // Gameplay, scrolled down: a tap on the row hits that entry, its value box the arrows.
        View v = Make(Menu::Options, Tab::Gameplay, look, s_deepRow);
        bool entry = false, left = false, right = false;
        for (int y = 0; y < 240; y++)
            for (int x = 0; x < 400; x++)
            {
                const Hit h = HitTest(v, x, y);
                if (h.kind == Hit::Entry && h.index == v.st.sel) entry = true;
                if (h.kind == Hit::ValueLeft && h.index == v.st.sel) left = true;
                if (h.kind == Hit::ValueRight && h.index == v.st.sel) right = true;
                if (h.kind == Hit::Entry || h.kind == Hit::ValueLeft || h.kind == Hit::ValueRight)
                {
                    CHECK(h.index >= v.st.first && h.index < (int)v.items.size() && !v.items[h.index].heading);
                }
            }
        CHECK(entry && left && right);
        // Every tab is tappable.
        std::vector<bool> tabs(Tabs(Menu::Stars).size(), false);
        View s = Make(Menu::Stars, Tab::Quick, look);
        for (int y = 0; y < 240; y++)
            for (int x = 0; x < 400; x++)
            {
                const Hit h = HitTest(s, x, y);
                if (h.kind == Hit::Tab) { CHECK(h.index >= 0 && h.index < (int)tabs.size()); if (h.index >= 0 && h.index < (int)tabs.size()) tabs[h.index] = true; }
            }
        for (bool t : tabs) CHECK(t);
        // Quick tiles 0..5 and the languages.
        std::vector<bool> tiles(QuickCount, false);
        for (int y = 0; y < 240; y++)
            for (int x = 0; x < 400; x++)
            {
                const Hit h = HitTest(s, x, y);
                if (h.kind == Hit::Tile) tiles[h.index] = true;
            }
        for (bool t : tiles) CHECK(t);
        View l = Make(Menu::Stars, Tab::Language, look);
        std::vector<bool> langs(LanguageCount, false);
        for (int y = 0; y < 240; y++)
            for (int x = 0; x < 400; x++)
            {
                const Hit h = HitTest(l, x, y);
                if (h.kind == Hit::Language) langs[h.index] = true;
            }
        for (bool t : langs) CHECK(t);
    }
}

// The game's question (Options, on leaving) in Chinese or Japanese has no spaces: MenuKit::WrapLines breaks
// between its characters (UI/LineBreak.hpp), never before 。, each line inside the width, the ellipsis
// cut there too. Latin: the very lines of before.
static void CjkWrap()
{
    namespace K = UI::MenuKit;
    const K::TextStyle body = K::TxBody(UI::Rgb(0xFF, 0xFF, 0xFF));
    for (const std::string &cjk : { std::string("哈乌打算派出火斑喵。要替换宝可梦吗？"), std::string("通信中です。しばらくお待ちください。") })
    {
        const float w = K::TextW(cjk.substr(0, 7 * 3), body) + 0.01f;   // 7 characters
        const std::vector<std::string> lines = K::WrapLines(cjk, w, body, 0);
        CHECK(lines.size() >= 2);
        std::string all;
        for (const std::string &l : lines)
        {
            CHECK(K::TextW(l, body) <= w && l.compare(0, 3, "。") != 0);
            all += l;
        }
        CHECK(all == cjk);   // nothing added, nothing lost
        const std::vector<std::string> two = K::WrapLines(cjk, w, body, 2);
        CHECK(two.size() == 2 && two[1].size() > 3 && K::TextW(two[1], body) <= w);
    }
    // The loop as it was, word for word.
    const auto old = [&](const std::string &text, float w, int maxLines) {
        std::vector<std::string> lines;
        std::string line;
        size_t i = 0;
        while (i <= text.size())
        {
            size_t j = text.find(' ', i);
            if (j == std::string::npos) j = text.size();
            const std::string word = text.substr(i, j - i);
            const std::string tryLine = line.empty() ? word : line + " " + word;
            if (!line.empty() && K::TextW(tryLine, body) > w)
            {
                lines.push_back(line);
                line = word;
            }
            else
                line = tryLine;
            i = j + 1;
        }
        if (!line.empty()) lines.push_back(line);
        if (maxLines > 0 && (int)lines.size() > maxLines)
        {
            lines.resize(maxLines);
            std::string &last = lines.back();
            while (!last.empty() && K::TextW(last + "…", body) > w)
            {
                const size_t sp = last.find_last_of(' ');
                last = sp == std::string::npos ? std::string() : last.substr(0, sp);
            }
            last += "…";
        }
        return lines;
    };
    for (const char *latin : { "Would you like to make these changes?", "Pokémon  Évolution… «Très bien» (ok) “quoted” ♂ ♀ — Lv. 100",
                               " leading and trailing ", "Donaudampfschifffahrt", "" })
        for (float w : { 20.f, 60.f, 120.f, 400.f })
            for (int most : { 0, 1, 2 })
                CHECK(K::WrapLines(latin, w, body, most) == old(latin, w, most));
}

// Menu Motion. Off cuts straight to the settled menu, Reduced has no travel, Full plays the
// entrance and the cursor bloom; Animating() ends once both have settled.
static void Motion()
{
    namespace K = UI::MenuKit;
    CHECK(K::CursorBloom(2, 0.f) == 1.f && K::HeaderBloom(2, 0.f) == 1.f);
    CHECK(K::CursorBloom(0, 0.f) == 0.f && K::CursorBloom(0, 0.4f) == 1.f);
    CHECK(K::CursorBloom(1, 0.1f) > 0.f && K::CursorBloom(1, 0.2f) == 1.f);
    CHECK(K::HeaderBloom(0, 0.29f) == 0.f && K::HeaderBloom(0, 0.85f) == 1.f);
    for (unsigned char m : { 1, 2 }) CHECK(K::Travel(m, 0.f, 0.05f, 0.5f, false) == 0.f);
    CHECK(K::Travel(0, 0.f, 0.05f, 0.5f, false) == 1.f && K::Travel(0, 0.6f, 0.05f, 0.5f, false) == 0.f);
    CHECK(K::Travel(0, 0.6f, 0.17f, 0.5f, true) < 0.f);   // outBackSoft overshoots before it settles
    View v = Make(Menu::Options, Tab::Display, K::Look::D);
    v.openS = 0.f; v.cursorS = 0.f;
    CHECK(Animating(v));
    v.motion = 2; CHECK(!Animating(v));
    v.motion = 0; v.openS = 1.f; v.cursorS = 0.5f; CHECK(!Animating(v));
}

// What the HD host gets of a page.
static std::vector<UI::u8> ListOf(const View &v)
{
    static int owner;
    std::vector<UI::u8> px(400 * 240 * 3), out;
    UI::Surface surf{ px.data(), 3, 400 * 3, UI::PixelFormat::BGR8, 400, 240 };
    const int slot = UI::Record::Begin(&owner, UI::Rect{ 0, 0, 400, 240 }, 0);
    CHECK(slot >= 0);
    if (slot < 0) return out;
    UI::Canvas c(surf, 0, 0, 1.0f);
    c.SetRecord(slot);
    Draw(c, v);
    const auto &sl = UI::Record::BlockForTest().slot[slot];
    out.assign(sl.data, sl.data + sl.used);
    UI::Record::Hide(&owner);
    return out;
}

// While only the cursor's bloom moves, all of the page before it is the same list, byte for byte: the desktop app keeps
// that part's picture (Windows, 24 Dec: the whole page was painted again 27 times after every step of the cursor).
// Honeycomb has nothing that moves: the same list, which the app doesn't paint again.
static void CursorLast(void)
{
    using UI::MenuKit::Look;
    const auto hostFlags = UI::Record::BlockForTest().hostFlags;
    UI::Record::BlockForTest().hostFlags = UI::Record::HostDraws | UI::Record::HostSlices;
    for (Look look : { Look::D, Look::E })
        for (Menu menu : { Menu::Stars, Menu::Options })
            for (Tab tab : Tabs(menu))
            {
                View v = Make(menu, tab, look);
                const std::vector<UI::u8> still = ListOf(v);
                v.cursorS = 0.2f;
                const std::vector<UI::u8> moving = ListOf(v);
                if (look == Look::E) { CHECK(moving == still); continue; }
                size_t same = 0;
                while (same < still.size() && same < moving.size() && still[same] == moving[same]) same++;
                CHECK(moving != still);
                CHECK(same * 10 >= still.size() * 8);
                // A step of the cursor: the dock, the header, the tabs and the card's frame come before the first change.
                View next = v;
                next.cursorS = 10.f;
                next.st.sel++;
                while (next.st.sel < (int)next.items.size() && next.items[next.st.sel].heading) next.st.sel++;
                const std::vector<UI::u8> step = ListOf(next);
                same = 0;
                while (same < still.size() && same < step.size() && still[same] == step[same]) same++;
                CHECK(step != still);
                CHECK(same * 3 >= still.size());
            }
    UI::Record::BlockForTest().hostFlags = hostFlags;
}

// The HD host gets each screen as one 32 KB slot of commands (UI/Record.hpp). Edge Bloom
// first needed 40-64 KB, so on device everything after the selected tile was lost. Every tab, in
// both looks, mid-entrance and settled, keeps 4 KB free (longer translations, the cursor bloom).
static void SlotBudget(void)
{
    using UI::MenuKit::Look;
    const auto hostFlags = UI::Record::BlockForTest().hostFlags;
    UI::Record::BlockForTest().hostFlags = UI::Record::HostDraws | UI::Record::HostSlices;
    std::vector<UI::u8> px(400 * 240 * 3);
    UI::Surface surf{ px.data(), 3, 400 * 3, UI::PixelFormat::BGR8, 400, 240 };
    static int owner;
    for (Look look : { Look::D, Look::E })
        for (Menu menu : { Menu::Stars, Menu::Options })
            for (Tab tab : Tabs(menu))
                for (float t : { 0.25f, 5.f })
                    for (bool confirm : { false, true })
                {
                    if (confirm && menu != Menu::Options) continue;   // the game's question: Options only
                    View v = Make(menu, tab, look);
                    v.openS = t; v.cursorS = t;
                    v.confirm = confirm;
                    const int slot = UI::Record::Begin(&owner, UI::Rect{ 0, 0, 400, 240 }, 0);
                    CHECK(slot >= 0);
                    if (slot < 0) return;
                    UI::Canvas c(surf, 0, 0, 1.0f);
                    c.SetRecord(slot);
                    Draw(c, v);
                    const auto &sl = UI::Record::BlockForTest().slot[slot];
                    const bool ok = !(sl.flags & UI::Record::SlotOverflow) && sl.used + 4096u <= UI::Record::SlotBytes - UI::Record::SlotHeader;
                    if (!ok || getenv("SLOT_VERBOSE")) std::printf("  slot budget: look %d menu %d tab %d t %.2f%s: %u bytes%s\n", (int)look, (int)menu, (int)tab, t,
                                         confirm ? " confirm" : "", (unsigned)sl.used, (sl.flags & UI::Record::SlotOverflow) ? " OVERFLOW" : "");
                    CHECK(ok);
                    UI::Record::Hide(&owner);
                }
    UI::Record::BlockForTest().hostFlags = hostFlags;
}

// Every part of the menu fits in both fonts (owner, 19 Dec): every tab,
// with each row, tile and language selected, and the Options dialog, in all four combinations (Alola
// Edge / Honeycomb x Nunito / the game's font). Nothing is squeezed, taller than its box, crossing a
// badge, pill, chip or another text, straddling a row or card edge, or off the picture. The game's
// font comes from a local copy of the game's files (STARS_GAME_FONT, never in the repo); without it
// only the Nunito half runs, and says so.
static UI::GameFont s_gameFont;
static const UI::GameFont *GameFontSource(void) { return &s_gameFont; }

static bool LoadGameFont(void)
{
    const char *env = std::getenv("STARS_GAME_FONT");
    const std::string path = env ? env : "";
    FILE *f = std::fopen(path.c_str(), "rb");
    if (!f) return false;
    std::vector<UI::u8> file;
    UI::u8 buf[65536];
    size_t n;
    while ((n = std::fread(buf, 1, sizeof buf, f)) > 0) file.insert(file.end(), buf, buf + n);
    std::fclose(f);
    static std::vector<UI::u8> keep;
    keep = file;
    std::string error;
    const bool ok = s_gameFont.Load([](UI::u32 at, void *dst, UI::u32 len) {
        if ((size_t)at + len > keep.size()) return false;
        std::memcpy(dst, &keep[at], len);
        return true;
    }, (UI::u32)keep.size(), error);
    if (!ok) std::printf("  layout: the game font at %s did not load (%s)\n", path.c_str(), error.c_str());
    return ok && s_gameFont.Ready();
}

static int layoutFails = 0;
static void LayoutCase(const char *name, const View &v)
{
    namespace K = UI::MenuKit;
    std::vector<UI::u8> px(400 * 240 * 3);
    UI::Surface surf{ px.data(), 3, 400 * 3, UI::PixelFormat::BGR8, 400, 240 };
    UI::Canvas c(surf, 0, 0, 1.0f);
    K::LayoutLog(true);
    Draw(c, v);
    const std::vector<K::LoggedText> texts = K::LoggedTexts();
    const std::vector<K::LoggedBox> boxes = K::LoggedBoxes();
    K::LayoutLog(false);
    int fails = 0;
    auto fail = [&](const std::string &what) {
        if (fails++ < 6 && std::getenv("LAYOUT_VERBOSE")) std::printf("  layout %s: %s\n", name, what.c_str());
        if (std::getenv("LAYOUT_ALL")) std::printf("L|%s|%s\n", name, what.c_str());
    };
    auto solid = [](const char *w) {
        static const char *const s[] = { "badge", "pill", "toggle", "pips", "combo", "button", "chip", "hint", "value", "tab" };
        for (const char *x : s) if (std::strcmp(w, x) == 0) return true;
        return false;
    };
    auto meets = [](float ax, float ay, float aw, float ah, float bx, float by, float bw, float bh, float slack) {
        return ax < bx + bw - slack && bx < ax + aw - slack && ay < by + bh - slack && by < ay + ah - slack;
    };
    auto inside = [](float ax, float ay, float aw, float ah, float bx, float by, float bw, float bh, float slack) {
        return ax >= bx - slack && ay >= by - slack && ax + aw <= bx + bw + slack && ay + ah <= by + bh + slack;
    };
    for (size_t i = 0; i < texts.size(); i++)
    {
        const K::LoggedText &t = texts[i];
        char buf[256];
        if (t.natural > t.w + 0.3f)
        {
            std::snprintf(buf, sizeof buf, "'%s' is %.1f px wide in a %.1f px box (squeezed %.0f %%)", t.text.c_str(), t.natural, t.w, 100.f * (1.f - t.w / t.natural));
            fail(buf);
        }
        if (t.inkH > t.h + 0.6f)
        {
            std::snprintf(buf, sizeof buf, "'%s' is %.1f px tall in a %.1f px box", t.text.c_str(), t.inkH, t.h);
            fail(buf);
        }
        if (t.inkX < -13.3f || t.inkX + t.inkW > 413.3f || t.inkY < 0.f || t.inkY + t.inkH > 240.f)
        {
            std::snprintf(buf, sizeof buf, "'%s' runs off the picture", t.text.c_str());
            fail(buf);
        }
        if (t.container >= 0 && t.container < (int)boxes.size())
        {
            const K::LoggedBox &b = boxes[t.container];
            if (!inside(t.inkX, t.inkY, t.inkW, t.inkH, b.x, b.y, b.w, b.h, 0.6f))
            {
                std::snprintf(buf, sizeof buf, "'%s' spills out of its %s", t.text.c_str(), b.what);
                fail(buf);
            }
        }
        for (const K::LoggedBox &b : boxes)
        {
            if (b.id == t.container) continue;
            // A part inside another (the button badge in its chip) holds its own text.
            if (t.container >= 0 && t.container < (int)boxes.size())
            {
                const K::LoggedBox &own = boxes[t.container];
                if (inside(own.x, own.y, own.w, own.h, b.x, b.y, b.w, b.h, 0.6f)) continue;
            }
            const bool hit = meets(t.inkX, t.inkY, t.inkW, t.inkH, b.x, b.y, b.w, b.h, 0.3f);
            if (!hit) continue;
            if (solid(b.what) || !inside(t.inkX, t.inkY, t.inkW, t.inkH, b.x, b.y, b.w, b.h, 0.3f))
            {
                std::snprintf(buf, sizeof buf, "'%s' runs into a %s", t.text.c_str(), b.what);
                fail(buf);
            }
        }
        for (size_t j = i + 1; j < texts.size(); j++)
        {
            const K::LoggedText &u = texts[j];
            if (meets(t.inkX, t.inkY, t.inkW, t.inkH, u.inkX, u.inkY, u.inkW, u.inkH, 0.3f))
            {
                std::snprintf(buf, sizeof buf, "'%s' overlaps '%s'", t.text.c_str(), u.text.c_str());
                fail(buf);
            }
        }
    }
    for (size_t i = 0; i < boxes.size(); i++)
        for (size_t j = i + 1; j < boxes.size(); j++)
        {
            const K::LoggedBox &a = boxes[i], &b = boxes[j];
            if (solid(a.what) && solid(b.what) && meets(a.x, a.y, a.w, a.h, b.x, b.y, b.w, b.h, 0.3f)
                && !inside(a.x, a.y, a.w, a.h, b.x, b.y, b.w, b.h, 0.6f) && !inside(b.x, b.y, b.w, b.h, a.x, a.y, a.w, a.h, 0.6f))
            {
                char buf[160];
                std::snprintf(buf, sizeof buf, "a %s overlaps a %s at (%.0f, %.0f)", a.what, b.what, a.x, a.y);
                fail(buf);
            }
        }
    if (fails > 6 && std::getenv("LAYOUT_VERBOSE")) std::printf("  layout %s: ... %d more\n", name, fails - 6);
    if (texts.empty()) { std::printf("  layout %s: nothing logged\n", name); fails++; }
    layoutFails += fails;
}

static void Layout(void)
{
    using UI::MenuKit::Look;
    const bool haveGame = LoadGameFont();
    if (!haveGame) std::printf("  layout: no game font file (STARS_GAME_FONT): the game-font combinations were skipped\n");
    UI::Design::SetGameFontSource(GameFontSource);
    int cases = 0;
    for (int font = 0; font < (haveGame ? 2 : 1); font++)
    {
        UI::Design::SetGameFont(font == 1);
        CHECK(UI::Design::GameFontActive() == (font == 1));
        for (Look look : { Look::D, Look::E })
            for (Menu menu : { Menu::Stars, Menu::Options })
                for (Tab tab : Tabs(menu))
                {
                    View base = Make(menu, tab, look);
                    const int count = tab == Tab::Quick ? QuickCount : tab == Tab::Language ? LanguageCount : (int)base.items.size();
                    for (int i = 0; i < count; i++)
                    {
                        View v = base;
                        if (tab == Tab::Quick || tab == Tab::Language) v.st.sel = i;
                        else
                        {
                            if (v.items[i].heading) continue;
                            v.st.sel = i;
                            v.st.first = Scroll(v.items, v.st.first, i, ListGeometry(look));
                        }
                        char name[96];
                        std::snprintf(name, sizeof name, "%s/%s/%s/tab %d/sel %d", look == Look::D ? "edge" : "honeycomb", font ? "game font" : "nunito",
                                      menu == Menu::Stars ? "stars" : "options", (int)tab, i);
                        LayoutCase(name, v);
                        cases++;
                    }
                }
        for (Look look : { Look::D, Look::E })
            for (int choice = 0; choice < 2; choice++)
            {
                View v = Make(Menu::Options, Tab::Gameplay, look);
                v.confirm = true; v.confirmChoice = choice;
                LayoutCase(look == Look::D ? "edge/confirm" : "honeycomb/confirm", v);
                cases++;
            }
    }
    UI::Design::SetGameFont(false);
    UI::Design::SetGameFontSource(nullptr);
    std::printf("  layout: %d screens checked, %d problems\n", cases, layoutFails);
    CHECK(layoutFails == 0);
}

// An app from before OpText2 (0.1.0-beta.39 and older) under this plugin: every word of both menus comes as that app's own text
// command, at its place. The app is played here as its drawText does it: with the game's font (a glyph unit is the height by the
// line feed * 1.05, narrowed to 80 % at most, the run in the middle of its width) and, before that font is there, with its own.
static void OldApp(void)
{
    using UI::MenuKit::Look;
    namespace K = UI::MenuKit;
    namespace Rec = UI::Record;
    const auto was = Rec::BlockForTest().hostFlags;
    std::vector<UI::u8> px(400 * 240 * 3);
    UI::Surface surf{ px.data(), 3, 400 * 3, UI::PixelFormat::BGR8, 400, 240 };
    static int owner;
    int words = 0;
    const auto draw = [&](const View &v, std::vector<std::pair<std::string, std::vector<float>>> &plain, int &other) {
        const int slot = Rec::Begin(&owner, UI::Rect{ 0, 0, 400, 240 }, 0);
        CHECK(slot >= 0);
        UI::Canvas c(surf, 0, 0, 1.0f);
        c.SetRecord(slot);
        K::LayoutLog(true);
        Draw(c, v);
        const auto &sl = Rec::BlockForTest().slot[slot];
        CHECK((sl.flags & Rec::SlotOverflow) == 0);
        other = 0;
        for (UI::u32 at = 0; at + 4 <= sl.used; at += (UI::u32)sl.data[at + 1] * 4)
        {
            const UI::u8 *p = sl.data + at;
            if (p[1] == 0) { CHECK(false); break; }
            if (p[0] == Rec::OpText2) other++;
            if (p[0] != Rec::OpText) continue;
            std::vector<float> box;
            for (int i = 0; i < 4; i++) { short n; std::memcpy(&n, p + 4 + 2 * i, 2); box.push_back(n / 8.f); }
            box.push_back((float)p[2]);
            plain.push_back({ std::string((const char *)p + 20, p[3]), box });
        }
        Rec::Hide(&owner);
    };
    const bool haveGame = s_gameFont.Ready();
    for (int font = 0; font < (haveGame ? 3 : 1); font++)       // no game font yet; there, Font: Nunito; there, Font: Original
    {
        UI::Design::SetGameFontSource(font == 0 ? nullptr : GameFontSource);
        UI::Design::SetGameFont(font == 2);
        for (Look look : { Look::D, Look::E })
            for (Menu menu : { Menu::Stars, Menu::Options })
                for (Tab tab : Tabs(menu))
                {
                    const View v = Make(menu, tab, look);
                    std::vector<std::pair<std::string, std::vector<float>>> plain;
                    int other = 0;
                    Rec::BlockForTest().hostFlags = Rec::HostDraws;
                    draw(v, plain, other);
                    const std::vector<K::LoggedText> texts = K::LoggedTexts();
                    K::LayoutLog(false);
                    CHECK(other == 0 && texts.size() > 10 && plain.size() == texts.size());
                    for (size_t i = 0; i < texts.size() && i < plain.size(); i++)
                    {
                        const K::LoggedText &t = texts[i];
                        const std::vector<float> &b = plain[i].second;
                        const float x = b[0], y = b[1], w = b[2], h = b[3];
                        float left = x, right = x + w, capTop = y + 0.11f * h, base = y + 0.83f * h;
                        if (font != 0)
                        {
                            const UI::FfntInfo &f = s_gameFont.Info();
                            const float s = h / f.lineFeed * 1.05f;
                            float natural = 0.f;
                            for (size_t k = 0; k < t.text.size();)
                            {
                                UI::u32 cp = (UI::u8)t.text[k++];
                                int more = cp >= 0xE0 ? 2 : cp >= 0xC0 ? 1 : 0;
                                if (more) cp &= more == 2 ? 0x0F : 0x1F;
                                while (more-- > 0) cp = cp << 6 | ((UI::u8)t.text[k++] & 0x3F);
                                UI::s32 l = 0, g = 0, a = 0;
                                s_gameFont.Widths(s_gameFont.IndexOf(cp), l, g, a);
                                natural += a * s;
                            }
                            const float k = std::min(1.15f, std::max(0.8f, w / natural));
                            left = x + (w - natural * k) / 2.f; right = left + natural * k;
                            const float cell = y + (h - f.cellH * s) / 2.f;
                            base = cell + f.baseline * s; capTop = base - 11.f * s;
                        }
                        const float mid = t.y + t.h / 2.f;
                        const bool ok = plain[i].first == t.text && ((int)b[4] & 0x4F) == 0
                                        && left >= t.x - 0.4f && right <= t.x + t.w + 0.4f
                                        && (capTop + base) / 2.f > mid - 1.2f && (capTop + base) / 2.f < mid + 1.2f
                                        && base - capTop > 0.6f * t.em * std::min(1.f, t.w / t.natural) * 0.8f && base - capTop < 0.9f * t.em;
                        if (!ok) std::printf("  old app, font %d: '%s' at %.1f..%.1f, capitals %.1f..%.1f, its box %.1f..%.1f, middle %.1f, size %.1f\n", font,
                                             t.text.c_str(), left, right, capTop, base, t.x, t.x + t.w, mid, t.em);
                        CHECK(ok);
                        words++;
                    }
                    // The app of today still gets the mockups' text, and only that.
                    plain.clear();
                    Rec::BlockForTest().hostFlags = Rec::HostDraws | Rec::HostSlices;
                    draw(v, plain, other);
                    K::LayoutLog(false);
                    CHECK(other == (int)texts.size() && plain.empty());
                }
    }
    UI::Design::SetGameFont(false);
    UI::Design::SetGameFontSource(nullptr);
    Rec::BlockForTest().hostFlags = was;
    std::printf("  old app: %d words in their places\n", words);
}

int main(int argc, char **argv)
{
    using UI::MenuKit::Look;
    const char *dir = argc > 1 ? argv[1] : nullptr;
    Strings();
    CjkWrap();
    Taps();
    Motion();
    CursorLast();
    SlotBudget();
    Layout();
    OldApp();
    for (Look look : { Look::D, Look::E })
    {
        const std::string k = look == Look::D ? "d" : "e";
        Preview(dir, "settings-" + k + "-options-display.ppm", Make(Menu::Options, Tab::Display, look, Row::UiStyle));
        Preview(dir, "settings-" + k + "-options-display-font.ppm", Make(Menu::Options, Tab::Display, look, Row::Font));
        Preview(dir, "settings-" + k + "-options-battle.ppm", Make(Menu::Options, Tab::Battle, look, Row::BattleSize));
        Preview(dir, "settings-" + k + "-options-battle-game.ppm", Make(Menu::Options, Tab::Battle, look, Row::GameBattleStyle));
        Preview(dir, "settings-" + k + "-options-gameplay.ppm", Make(Menu::Options, Tab::Gameplay, look, s_deepRow));
        Preview(dir, "settings-" + k + "-options-gameplay-end.ppm", Make(Menu::Options, Tab::Gameplay, look, Row::LookSlowpoke));
        Preview(dir, "settings-" + k + "-options-experimental.ppm", Make(Menu::Options, Tab::Experimental, look));
        View c = Make(Menu::Options, Tab::Display, look); c.confirm = true;
        Preview(dir, "settings-" + k + "-options-confirm.ppm", c);
        Preview(dir, "settings-" + k + "-stars-quick.ppm", Make(Menu::Stars, Tab::Quick, look));
        View q = Make(Menu::Stars, Tab::Quick, look); q.st.sel = (int)Quick::Bottom;
        Preview(dir, "settings-" + k + "-stars-quick-bottom.ppm", q);
        Preview(dir, "settings-" + k + "-stars-gameplay.ppm", Make(Menu::Stars, Tab::Gameplay, look, s_deepRow));
        Preview(dir, "settings-" + k + "-stars-language.ppm", Make(Menu::Stars, Tab::Language, look));
        // Mid-entrance and mid-bloom frames still draw inside the canvas and the host's list.
        View o = Make(Menu::Stars, Tab::Display, look, Row::Font); o.openS = 0.3f; o.cursorS = 0.15f;
        Preview(dir, "settings-" + k + "-stars-open-mid.ppm", o);
    }
    std::printf("settings_view_test: %s (%d failures)\n", failures ? "FAILED" : "passed", failures);
    return failures ? 1 : 0;
}
