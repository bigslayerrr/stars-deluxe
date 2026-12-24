// The X menu in Alola Edge and Honeycomb (Screens/XMenuStyled.cpp): seats and moves, every language's
// labels inside their plates in both fonts, the slices it names, and what it draws.
//   xmenu_styled_test ../lang
#include <cstdio>
#include <cstring>
#include <fstream>
#include <map>
#include <set>
#include <sstream>

#include "Lang.hpp"
#include "Screens/XMenuStyled.hpp"
#include "Settings.hpp"
#include "UI/Design.hpp"
#include "UI/Record.hpp"
#include "UI/Slices.hpp"

// Lang from plugin/lang/<code>.json: "key": { "text": "..." }, the escapes those files use.
static std::map<std::string, std::string> s_table;
static std::string s_code = "en";       // as Lang::Code: the code of the table in use
static void LoadLang(const std::string &path, const std::string &code)
{
    s_code = code;
    std::ifstream f(path, std::ios::binary);
    std::stringstream in;
    in << f.rdbuf();
    const std::string t = in.str();
    s_table.clear();
    const auto string = [&](size_t &at) {
        std::string out;
        for (at++; at < t.size() && t[at] != '"'; at++)
            if (t[at] == '\\') { at++; out += t[at] == 'n' ? '\n' : t[at]; }
            else out += t[at];
        at++;
        return out;
    };
    for (size_t at = t.find("\n  \""); at != std::string::npos; at = t.find("\n  \"", at))
    {
        at += 3;
        const std::string key = string(at);
        size_t text = t.find("\"text\": \"", at);
        if (text == std::string::npos) break;
        text += 8;
        s_table[key] = string(text);
        at = text;
    }
}
namespace OneScreen
{
namespace Lang
{
    const char *Get(const char *key, const char *english)
    {
        const auto it = s_table.find(key);
        return it != s_table.end() ? it->second.c_str() : english;
    }
    std::string Fill(std::string text, std::initializer_list<std::pair<const char *, std::string>> values)
    {
        for (const auto &v : values)
        {
            const std::string token = std::string("{") + v.first + "}";
            const size_t at = text.find(token);
            if (at != std::string::npos) text.replace(at, token.size(), v.second);
        }
        return text;
    }
    std::string Code(void) { return s_code; }
    void Update(void) {}
    void SetOverride(const std::string &) {}
    std::string Status(void) { return ""; }
}
}

using namespace OneScreen;
static int s_checks = 0, s_failed = 0;
#define CHECK(c) do { s_checks++; if (!(c)) { s_failed++; std::printf("FAIL xmenu_styled_test.cpp:%d: %s\n", __LINE__, #c); } } while (0)

static int At(const char *n) { return XMenuFind(n); }
static std::string Go(const char *from, int dx, int dy, unsigned enabled = ~0u)
{
    return XMenuEntries()[XMenuMove(At(from), dx, dy, enabled)].name;
}

static void Style(UiStyle s, MenuSize size = MenuSize::Medium)
{
    Settings t = GetSettings();
    t.uiStyle = s;
    t.menuSize = size;
    SetSettings(t);
}

struct Op { std::string slice; float x, y, w, h; };
static std::vector<std::string> s_texts;       // the texts of the last Draw
static bool Drawn(const std::string &text) { for (const std::string &t : s_texts) if (t == text) return true; return false; }
static bool ValidUtf8(const std::string &s)
{
    for (size_t i = 0; i < s.size();)
    {
        const u8 c = (u8)s[i];
        const int more = c < 0x80 ? 0 : (c & 0xE0) == 0xC0 ? 1 : (c & 0xF0) == 0xE0 ? 2 : (c & 0xF8) == 0xF0 ? 3 : -1;
        if (more < 0 || i + 1 + more > s.size()) return false;
        for (int k = 1; k <= more; k++) if (((u8)s[i + k] & 0xC0) != 0x80) return false;
        i += 1 + more;
    }
    return true;
}
static std::vector<Op> Draw(const XMenuView &view, unsigned &used)
{
    s_texts.clear();
    using namespace OneScreen::UI;
    static int owner = 0;
    static std::vector<u8> pixels(400 * 240 * 3, 0);
    std::vector<Op> out;
    const int slot = Record::Begin(&owner, Rect{ 0, 0, 400, 240 }, 0);
    CHECK(slot >= 0);
    if (slot < 0) return out;
    Canvas canvas(Surface{ pixels.data(), 3, 400 * 3, PixelFormat::BGR8, 400, 240 });
    canvas.SetRecord(slot);
    DrawXMenu(canvas, view);
    const Record::Slot &rs = Record::BlockForTest().slot[slot];
    const auto s16 = [](const u8 *p) { return (float)(int16_t)(p[0] | p[1] << 8) / 8.f; };
    used = rs.used;
    for (u32 at = 0; at + 4 <= rs.used;)
    {
        const u8 *d = rs.data + at;
        const u32 size = (u32)d[1] * 4;
        if (size < 4) break;
        if (d[0] == Record::OpSlice)
            out.push_back(Op{ std::string((const char *)d + 20, d[3]), s16(d + 4), s16(d + 6), s16(d + 8), s16(d + 10) });
        if (d[0] == Record::OpText2) s_texts.push_back(std::string((const char *)d + 24, d[3]));
        at += size;
    }
    Record::Hide(&owner);
    return out;
}
static bool Has(const std::vector<Op> &ops, const std::string &n)
{
    for (const Op &o : ops) if (o.slice == n) return true;
    return false;
}

int main(int argc, char **argv)
{
    using namespace OneScreen::UI;
    Record::Init();
    Record::BlockForTest().hostFlags = Record::HostDraws | Record::HostSlices;
    XMenuGameLayout all;
    all.unlocked = 0xFFF;
    all.read = true;
    XMenuSetLayout(all);
    XMenuSetDock(true);
    XMenuInstallStyles();

    // Honeycomb: columns are half a step apart.
    Style(UiStyle::Honeycomb);
    CHECK(XMenuStyledOn());
    CHECK(Go("pokemon", 0, 1) == "bag" && Go("bag", 0, 1) == "bag" && Go("pokemon", 0, -1) == "pokemon");
    CHECK(Go("trainer_passport", 0, 1) == "pokemon_refresh" && Go("pokemon_refresh", 0, 1) == "map");
    CHECK(Go("poke_pelago", 1, 0) == "trainer_passport");           // level: the upper one
    CHECK(Go("pokemon_refresh", 1, 0) == "pokemon");
    CHECK(Go("pokemon", -1, 0) == "pokemon_refresh");               // ... or back where it came from
    CHECK(Go("save", 1, 0) == "save" && Go("poke_pelago", -1, 0) == "poke_pelago");
    CHECK(Go("pokemon", 1, 0, ~(1u << At("options"))) == "festival_plaza");
    // Edge: two columns, six rows.
    Style(UiStyle::AlolaEdge);
    CHECK(Go("pokedex", 1, 0) == "pokemon" && Go("pokemon", 0, 1) == "bag" && Go("battle_video", 0, 1) == "save");
    CHECK(Go("map", 1, 0) == "save" && Go("save", 0, 1) == "save" && Go("festival_plaza", 0, 1) == "map");

    // Every entry reachable from every other one, both looks, also with two locked.
    for (UiStyle st : { UiStyle::AlolaEdge, UiStyle::Honeycomb })
        for (u16 unlocked : { (u16)0xFFF, (u16)0xF77 })
        {
            Style(st);
            all.unlocked = unlocked;
            XMenuSetLayout(all);
            std::set<int> seen = { At("pokemon") };
            for (bool more = true; more;)
            {
                more = false;
                for (int i : std::set<int>(seen))
                    for (const auto &d : { std::pair<int, int>{ 1, 0 }, { -1, 0 }, { 0, 1 }, { 0, -1 } })
                        more |= seen.insert(XMenuMove(i, d.first, d.second, ~0u)).second;
            }
            int visible = 0;
            for (int i = 0; i < (int)XMenuEntries().size(); i++) visible += XMenuVisible(i);
            CHECK((int)seen.size() == visible);
        }
    all.unlocked = 0xFFF;
    XMenuSetLayout(all);

    // Tap boxes: on the screen, inside the menu's area, apart from each other; every size.
    for (UiStyle st : { UiStyle::AlolaEdge, UiStyle::Honeycomb })
        for (MenuSize size : { MenuSize::Medium, MenuSize::Small, MenuSize::Minimal })
        {
            Style(st, size);
            const Rect area = XMenuActiveArea();
            CHECK(area.Right() == 400 && area.w >= 170);     // Menu Size scales the drawing, not the layer
            for (int i = 0; i < (int)XMenuEntries().size(); i++)
            {
                const Rect r = XMenuCellRect(i);
                if (!XMenuVisible(i)) continue;
                CHECK(r.x >= area.x && r.y >= area.y && r.Right() <= area.Right() && r.Bottom() <= area.Bottom() && r.w > 20 && r.h > 10);
                for (int j = i + 1; j < (int)XMenuEntries().size(); j++)
                {
                    const Rect q = XMenuCellRect(j);
                    if (!XMenuVisible(j)) continue;
                    CHECK(r.Right() <= q.x + 1 || q.Right() <= r.x + 1 || r.Bottom() <= q.y + 1 || q.Bottom() <= r.y + 1);
                }
            }
        }

    // The drawing: at rest every part is there, in its place, at every size; early on it moves.
    XMenuView view;
    view.cursor = At("bag");
    view.place = "Heahea City Pok\xC3\xA9mon Center";
    view.hasMoney = true;
    view.money = 9999999;
    unsigned used = 0;
    for (UiStyle st : { UiStyle::AlolaEdge, UiStyle::Honeycomb })
    {
        Style(st);
        const bool honey = st == UiStyle::Honeycomb;
        std::vector<Op> ops = Draw(view, used);
        std::printf("%s: %u bytes, %zu slices\n", honey ? "honeycomb" : "edge", used, ops.size());
        CHECK(used < Record::SlotBytes - 64);
        for (const Op &o : ops) CHECK(Slices::Find(o.slice.c_str()) != nullptr);
        CHECK(Has(ops, honey ? "hc_x_tile_bag_184_sel" : "x_btn_bag_348x84_sel") && !Has(ops, honey ? "hc_x_tile_save_184_sel" : "x_btn_save_348x84_sel"));
        for (int i = 0; i < (int)XMenuEntries().size(); i++)
        {
            const std::string n = XMenuEntries()[i].name;
            CHECK(Has(ops, honey ? "hc_x_tile_" + n + "_184" : "x_btn_" + n + "_348x84") == XMenuVisible(i));
        }
        {
            // Menu Motion Off: the first frame is already the resting one (parts still faded in).
            const auto bytes = [&](float shown) {
                XMenuView v = view;
                v.reduced = true;
                v.shown = shown;
                unsigned n = 0;
                static int owner = 0;
                static std::vector<u8> pixels(400 * 240 * 3, 0);
                const int slot = Record::Begin(&owner, Rect{ 0, 0, 400, 240 }, 0);
                Canvas canvas(Surface{ pixels.data(), 3, 400 * 3, PixelFormat::BGR8, 400, 240 });
                canvas.SetRecord(slot);
                DrawXMenu(canvas, v);
                const Record::Slot &rs = Record::BlockForTest().slot[slot];
                n = rs.used;
                const std::vector<u8> out(rs.data, rs.data + n);
                Record::Hide(&owner);
                return out;
            };
            CHECK(bytes(0.f) == bytes(10.f));
        }
        CHECK(!XMenuStyledMoving(view));
        XMenuView early = view;
        early.shown = 0.2f;
        CHECK(XMenuStyledMoving(early) && Draw(early, used).size() < ops.size());
        // Photo Album and Poke Pelago locked: their seats, empty.
        all.unlocked = 0xF77;
        XMenuSetLayout(all);
        ops = Draw(view, used);
        CHECK(Has(ops, honey ? "hc_x_tile_empty_184" : "x_btn_empty_348x84") && !Has(ops, honey ? "hc_x_tile_photo_album_184" : "x_btn_photo_album_348x84"));
        all.unlocked = 0xFFF;
        XMenuSetLayout(all);
    }

    // Labels: every language's, inside the plate.
    const std::string dir = argc > 1 ? argv[1] : "../lang";
    for (const char *code : { "en", "fr", "de", "es", "it", "pt-BR" })
    {
        LoadLang(dir + "/" + code + ".json", code);
        CHECK(s_table.count("xmenu.name.trainer_passport") == 1);
        for (bool honey : { false, true })
            for (int i = 0; i < (int)XMenuEntries().size(); i++)
            {
                if (!XMenuVisible(i)) continue;
                const XMenuLabel l = XMenuStyledLabel(i, honey);
                CHECK(l.size >= 16.f && !l.line[0].empty() && (l.lines == 2) == !l.line[1].empty());
                if (l.size < 19.f) std::printf("  %s %s %s: size %.0f (%s / %s)\n", code, honey ? "honeycomb" : "edge", XMenuEntries()[i].name, l.size, l.line[0].c_str(), l.line[1].c_str());
            }
    }
    // The money in the header, in both looks: grouped as the player's language does (Lang::Thousands, as the
    // passport and the shop), never "," for all; the sign on its own, where it was.
    {
        const std::string nb = "\xC2\xA0";
        const struct { const char *code; std::string max; } money[] = { { "en", "9,999,999" }, { "de", "9.999.999" }, { "es", "9.999.999" },
                                                                         { "it", "9.999.999" }, { "pt-BR", "9.999.999" }, { "fr", "9" + nb + "999" + nb + "999" } };
        for (const auto &m : money)
        {
            LoadLang(dir + "/" + m.code + ".json", m.code);
            for (UiStyle st : { UiStyle::AlolaEdge, UiStyle::Honeycomb })
            {
                Style(st);
                Draw(view, used);
                CHECK(Drawn(m.max) && Drawn("\xE2\x82\xBD"));
                if (std::strcmp(m.code, "en") != 0) CHECK(!Drawn("9,999,999"));
            }
        }
        LoadLang(dir + "/en.json", "en");
    }
    // A place name with accents, cut at every length (and pushed along a letter at a time): what is drawn is whole
    // UTF-8, the place itself or its start and "...", never half an "\xC3\xA9" before the "..." (FitPlace, 24 Dec).
    {
        const std::string dots = "\xE2\x80\xA6";
        const std::string names[] = { "Centre Pok\xC3\xA9mon de l\xE2\x80\x99H\xC3\xB4tel M\xC3\xA9l\xC3\xA9m\xC3\xA9l\xC3\xA9 \xC3\x89\xC3\xA9\xC3\xA9\xC3\xA8\xC3\xAA\xC3\xAB\xC3\xA9\xC3\xA9\xC3\xA9\xC3\xA9\xC3\xA9\xC3\xA9\xC3\xA9\xC3\xA9",
                                      "Pok\xC3\xA9mon-Center Ula-Ula-Insel Gr\xC3\xBC\xC3\x9F\xC3\xBC\xC3\x9F\xC3\xBC\xC3\x9F\xC3\xBC\xC3\x9F\xC3\xBC\xC3\x9F\xC3\xBC\xC3\x9F\xC3\xBC\xC3\x9F\xC3\xBC\xC3\x9F\xC3\xBC\xC3\x9F" };
        int cut = 0;
        const auto check = [&](const std::string &place) {
            XMenuView v = view;
            v.place = place;
            for (bool money : { true, false })
                for (UiStyle st : { UiStyle::AlolaEdge, UiStyle::Honeycomb })
                {
                    v.hasMoney = money;
                    Style(st);
                    Draw(v, used);
                    int found = 0;
                    for (const std::string &t : s_texts)
                    {
                        CHECK(ValidUtf8(t));
                        const bool cutHere = t.size() > dots.size() && t.compare(t.size() - dots.size(), dots.size(), dots) == 0
                                             && place.compare(0, t.size() - dots.size(), t, 0, t.size() - dots.size()) == 0;
                        found += t == place || cutHere;
                        cut += cutHere;
                    }
                    CHECK(found >= 1);
                }
        };
        for (const std::string &name : names)
        {
            CHECK(ValidUtf8(name));
            for (size_t n = 1; n <= name.size(); n++)
                if (n == name.size() || ((u8)name[n] & 0xC0) != 0x80) check(name.substr(0, n));        // every whole-character length
            for (int k = 1; k <= 12; k++) check(std::string((size_t)k, 'i') + name);                     // the cut a letter further on
        }
        CHECK(cut > 50);        // many of them were cut
    }
    std::printf("xmenu_styled_test: %d checks, %d failed\n", s_checks, s_failed);
    return s_failed != 0;
}
