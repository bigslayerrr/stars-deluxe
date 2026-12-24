// Host test: the D / E battle pages, one part per finding.
// Run with the part's name (M2, M3, M5, M6, M7, M8, SIZE, ICONS, DOUBLE, CFONT, WORDS; B1, B2, B3 are for the host
// side's own fixes), or with none for every part but those three.
//
// The menu, its drawing and the tap routing are the shipped ones: BattleTapKeys and the scaling
// are cut out of BattleScreen.cpp (cut.py). What is drawn is read back from the recorded list, at
// the place the host shows it, and tapped there.
#include "Buttons.hpp"
#include "Lang.hpp"
#include "Panel.hpp"
#include "Screens/BattleHud.hpp"
#include "UI/Design.hpp"
#include "Screens/BattleSwitchPrompt.hpp"
#include "Screens/BattleMenu.hpp"
#include "Settings.hpp"
#include "UI/IconService.hpp"
#include "UI/Record.hpp"
#include "UI/Theme.hpp"
#if __has_include("Screens/ListDrag.hpp")
#include "Screens/ListDrag.hpp"      // battle_tap.inc has it
#include "Screens/PromptTaps.hpp"
#endif

#include <CTRPluginFramework.hpp>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <map>
#include <string>
#include <vector>

using namespace OneScreen;
using namespace OneScreen::Screens;
namespace SD = OneScreen::UI::StyleD;

static int s_checks = 0, s_fail = 0;
#define CHECK(c) do { s_checks++; if (!(c)) { s_fail++; std::printf("FAIL %s:%d: %s [%s]\n", __FILE__, __LINE__, #c, s_what.c_str()); } } while (0)
static std::string s_what;

// --- Our own words (Lang.hpp): English, or a pseudo language whose texts are the English in capitals
// ({placeholders} kept), so a word of ours that doesn't go through TR() is the one left in lower case ------

static bool s_capitals = false;
static std::map<std::string, std::string> s_words;      // a translation's own lines, by key (CFONT)

namespace OneScreen
{
namespace Lang
{
    const char *Get(const char *key, const char *english)
    {
        const auto word = s_words.find(key);
        if (word != s_words.end()) return word->second.c_str();
        if (!s_capitals) return english;
        static std::map<std::string, std::string> shown;     // the pointers stay valid, as the plugin's
        auto it = shown.find(english);
        if (it == shown.end())
        {
            std::string text = english;
            bool placeholder = false;
            for (char &c : text)
            {
                if (c == '{') placeholder = true;
                else if (c == '}') placeholder = false;
                else if (!placeholder && c >= 'a' && c <= 'z') c = (char)(c - 'a' + 'A');
            }
            it = shown.emplace(english, text).first;
        }
        return it->second.c_str();
    }
    void Update(void) {}
    void SetOverride(const std::string &) {}
    std::string Code(void) { return s_capitals ? "x-capitals" : "en"; }
    std::string GameCode(void) { return "en"; }
    std::string Status(void) { return std::string("lang: ") + Code() + " (host test)"; }
    std::string Fill(std::string text, std::initializer_list<std::pair<const char *, std::string>> values)
    {
        for (const auto &v : values)
        {
            const std::string token = std::string("{") + v.first + "}";
            for (size_t at = text.find(token); at != std::string::npos; at = text.find(token, at + v.second.size()))
                text.replace(at, token.size(), v.second);
        }
        return text;
    }
}
}

// --- The device's side: a finger, the panel, an icon that is always there ---------------------------

static bool s_touch = false;
static float s_fx = 0, s_fy = 0;
static std::vector<int> s_iconAlpha;
static UI::PokeIcon s_icon;

namespace OneScreen
{
    bool CaptureRealTouch(u32 &x, u32 &y) { x = y = 0; return s_touch; }
    void TouchToLayer(u32, u32, float &x, float &y) { x = s_fx; y = s_fy; }
    void CursorHideTouch(u32, bool) {}
    void ButtonsPress(u32, u32) {}
    bool InputModalBlocks(void) { return false; }
    PanelMode GetPanelMode(void) { return PanelMode::Off; }
    namespace UI
    {
        namespace Icons
        {
            u16 Index(u16, u8, u8, bool, std::vector<std::string> &) { return 1; }
            u16 Index(u16, u8, u8, bool) { return 1; }
            bool Load(const u16 *, u32, std::vector<std::string> &) { return false; }
            bool LoadAndCheck(const u16 *, bool *ready, u32 n, std::vector<std::string> &) { for (u32 i = 0; i < n; i++) ready[i] = true; return false; }
            void Lock(void) {}
            void Unlock(void) {}
            const PokeIcon *Find(u16) { return &s_icon; }
            void Reserve(u32) {}
            Stats GetStats(void) { return Stats{ DefaultIcons, 0, 0, 0, 0, 0 }; }
        }
        void DrawPokeIcon(Canvas &, const PokeIcon &, s32, s32, u8) {}
        void DrawPokeIconIn(Canvas &, const PokeIcon &, const Rect &, u8 alpha) { s_iconAlpha.push_back(alpha); }
    }
    namespace Key { enum : u32 { A = 1, B = 2 }; }
    using CTRPluginFramework::Mutex;
    static bool s_drawStyled = false;
#include "build/battle_tap.inc"
}

// --- The recorded list, where the host shows it ------------------------------------------------------

struct Op { UI::u8 op = 0; float x = 0, y = 0, w = 0, h = 0; UI::u32 colour = 0; int alpha = 0; std::string s; int font = 0; };
static std::vector<UI::Theme::PromptHit> s_drawnPrompts;

template <typename Draw> static std::vector<Op> List(Draw draw)
{
    using namespace OneScreen::UI;
    std::vector<Op> out;
    Record::Block &block = Record::BlockForTest();
    Record::Init();
    static std::vector<u8> pixels(400 * 240 * 3, 0);
    static int owner = 0;
    const int slot = Record::Begin(&owner, Rect{ 0, 0, 400, 240 }, 0);
    Canvas canvas(Surface{ pixels.data(), 3, 400 * 3, PixelFormat::BGR8, 400, 240 });
    canvas.SetRecord(slot);
    s_drawnPrompts.clear();
    Theme::CapturePrompts(&s_drawnPrompts);
    draw(canvas);
    Theme::CapturePrompts(nullptr);
    const Record::Slot &rs = block.slot[slot];
    const auto fx = [](const u8 *p) { return (float)(int16_t)(p[0] | p[1] << 8) / 8.f; };
    float scale = 1.f, px = 0.f, py = 0.f;
    for (u32 at = 0; at + 4 <= rs.used;)
    {
        const u8 *d = rs.data + at;
        const u32 size = (u32)d[1] * 4;
        if (size < 4 || at + size > rs.used) break;
        Op o;
        o.op = d[0];
        if (o.op == Record::OpScale) { scale = (float)(d[2] | d[3] << 8) / 1000.f; px = fx(d + 4); py = fx(d + 6); }
        if (o.op == Record::OpText || o.op == Record::OpSlice || o.op == Record::OpText2)
        {
            o.x = fx(d + 4); o.y = fx(d + 6); o.w = fx(d + 8); o.h = fx(d + 10);
            o.s.assign((const char *)d + (o.op == Record::OpText2 ? 24 : 20), d[3]);
            if (o.op == Record::OpSlice) o.alpha = d[2];
            else { std::memcpy(&o.colour, d + 12, 4); o.alpha = (int)(o.colour >> 24); }
            if (o.op == Record::OpText) o.font = d[2];     // Record::Font: system or game, fit, align
            o.x = px + (o.x - px) * scale; o.y = py + (o.y - py) * scale; o.w *= scale; o.h *= scale;
        }
        out.push_back(o);
        at += size;
    }
    Record::Hide(&owner);
    return out;
}

static const Op *Find(const std::vector<Op> &ops, const std::string &s, bool prefix = false)
{
    for (const Op &o : ops)
        if (!o.s.empty() && (prefix ? o.s.compare(0, s.size(), s) == 0 : o.s == s)) return &o;
    return nullptr;
}

// --- A battle ------------------------------------------------------------------------------------------

struct Game
{
    BattleMenu menu;
    BattleSnapshot snap;
    std::vector<std::string> sent;

    explicit Game(UiStyle style, BattleKind kind = BattleKind::Wild, BattleLayout layout = BattleLayout::Bar)
    {
        UI::Record::BlockForTest().hostFlags = UI::Record::HostDraws | UI::Record::HostTouchSpansPicture | UI::Record::HostSlices;
        menu.SetLayout(layout);
        s_drawStyled = style != UiStyle::Current;
        s_touch = false;
        snap.inBattle = true;
        snap.menu = GameMenu::Command;
        snap.kind = kind;
        snap.activeName = "Torracat";
        snap.uiStyle = style;
        snap.nowMs = 1000;
        const u16 move[4] = { 10, 424, 24, 122 };
        const u8 pp[4] = { 35, 15, 30, 30 }, type[4] = { 0, 9, 1, 7 }, effect[4] = { 1, 1, 2, 0 };
        snap.moveCount = BuildMoveRows(snap.moves, move, pp, pp, type, effect, 4);
        const char *names[4] = { "Scratch", "Fire Fang", "Double Kick", "Lick" };
        for (u8 i = 0; i < 4; i++) { snap.moves[i].name = names[i]; snap.moves[i].category = 1; }
        Run(80);
    }
    void Frame(u32 keys)
    {
        snap.nowMs += 16;
        const BattleMenuOutput out = menu.Update(snap, keys);
        if (out.action != nullptr) sent.push_back(out.action);
    }
    void Run(int n) { for (int i = 0; i < n; i++) Frame(0); }
    void Moves(void) { snap.menu = GameMenu::Moves; Run(80); }
    void Target(void)
    {
        Moves();
        snap.menu = GameMenu::Target;
        const char *names[4] = { "Rockruff", "Pikipek", "Torracat", "Rowlet" };
        for (u8 i = 0; i < 4; i++) { TargetSlot &t = snap.targets[i]; t.name = names[i]; t.live = true; t.foe = i < 2; t.self = i == 2; }
        Run(80);
    }
    std::vector<Op> Draw(void)
    {
        const UI::Rect area = menu.Area();
        const std::vector<Op> ops = List([&](UI::Canvas &c) { ScaleBattleLayer(c, area); menu.Draw(c, snap); });
        s_battlePrompts = s_drawnPrompts;
        return ops;
    }
    // A tap at (x, y) of the picture, as BattleScreenUpdate passes it on.
    u32 Tap(float x, float y)
    {
        const auto step = [&](bool down) {
            s_touch = down;
            s_fx = x; s_fy = y;
            const u32 k = BattleTapKeys(true, menu.Page(), menu.Layout() == BattleLayout::Bar, menu.DescriptionOpen(), menu.Area(), menu, snap);
            Frame(k);
            return k;
        };
        u32 k = step(false);
        s_stubMs += 500;            // not in a hurry: a page has to stand 400 ms
        k |= step(false);
        k |= step(true);
        k |= step(false);
        return k;
    }
    u32 TapOn(const Op *o) { return o == nullptr ? 0 : Tap(o->x + o->w / 2.f, o->y + o->h / 2.f); }
};

static const UiStyle Looks[2] = { UiStyle::AlolaEdge, UiStyle::Honeycomb };
static const char *Name(UiStyle s) { return s == UiStyle::AlolaEdge ? "D" : s == UiStyle::Honeycomb ? "E" : "Current"; }
static void Size(BattleSize size) { Settings s = GetSettings(); s.battleSize = size; SetSettings(s); }

// M2. The d-pad goes to the hexagon that lies that way.
static void M2(void)
{
    const u8 F = (u8)BattleCommand::Fight, B = (u8)BattleCommand::Bag, P = (u8)BattleCommand::Pokemon, R = (u8)BattleCommand::Run;
    const float cx[4] = { 1640.f, 1444.5f, 1444.5f, 1640.f }, cy[4] = { 772.f, 884.9f, 659.2f, 997.7f };   // BattleHud.cpp CommandAtLaid
    const u32 keys[4] = { BattleKeys::DUp, BattleKeys::DDown, BattleKeys::DLeft, BattleKeys::DRight };
    const float dx[4] = { 0, 0, -1, 1 }, dy[4] = { -1, 1, 0, 0 };
    for (BattleKind kind : { BattleKind::Wild, BattleKind::Royal })
        for (u8 from : { F, B, P, R })
        {
            if (kind == BattleKind::Royal && from == B) continue;
            for (int k = 0; k < 4; k++)
            {
                Game g(UiStyle::Honeycomb, kind);
                // There first, by whichever way it works.
                for (int i = 0; i < 8 && g.menu.Cursor() != from; i++)
                    g.Frame(from == P ? BattleKeys::DUp : from == R ? (i % 2 ? BattleKeys::DLeft : BattleKeys::DDown) : i % 2 ? BattleKeys::DLeft : BattleKeys::DDown);
                s_what = std::string(kind == BattleKind::Royal ? "Royal " : "") + "from " + std::to_string(from) + " key " + std::to_string(k);
                CHECK(g.menu.Cursor() == from);
                g.Frame(keys[k]);
                const u8 to = g.menu.Cursor();
                // It stays, or goes to something that lies that way.
                CHECK(to == from || (cx[to] - cx[from]) * dx[k] + (cy[to] - cy[from]) * dy[k] > 50.f);
                CHECK(kind != BattleKind::Royal || to != B);
            }
        }
    // The one next to FIGHT in each direction, and every command within two presses of it.
    s_what = "neighbours";
    const u32 to[3] = { BattleKeys::DUp, BattleKeys::DDown, BattleKeys::DLeft };
    const u8 want[3] = { P, R, B };
    for (int i = 0; i < 3; i++) { Game g(UiStyle::Honeycomb); g.Frame(to[i]); CHECK(g.menu.Cursor() == want[i]); }
    // Alola Edge keeps its own map (BAG below FIGHT, RUN at its lower left).
    s_what = "D";
    { Game g(UiStyle::AlolaEdge); g.Frame(BattleKeys::DDown); CHECK(g.menu.Cursor() == B); g.Frame(BattleKeys::DLeft); CHECK(g.menu.Cursor() == R); }
}

// M3. What does nothing in this battle is drawn faint; what works is not.
static void M3(void)
{
    static const char *const slices[2][4] = { { "cmd_fight_330x232", "cmd_bag_244x130", "cmd_pokemon_244x130", "cmd_run_282x96" },
                                              { "hc_hex_fight_300", "hc_hex_bag_184", "hc_hex_pokemon_184", "hc_hex_run_184" } };
    struct Case { BattleKind kind; int choosing; bool bag, run; const char *what; };
    const Case cases[] = { { BattleKind::Wild, 0, true, true, "wild" }, { BattleKind::Trainer, 0, true, false, "trainer" },
                           { BattleKind::Royal, 0, false, false, "royal" }, { BattleKind::Trainer, 1, true, true, "trainer, second Pokemon (Back)" } };
    for (int l = 0; l < 2; l++)
        for (const Case &c : cases)
        {
            Game g(Looks[l], c.kind);
            g.snap.choosing = (u8)c.choosing;
            g.Run(80);
            const std::vector<Op> ops = g.Draw();
            s_what = std::string(Name(Looks[l])) + " " + c.what;
            const bool on[4] = { true, c.bag, true, c.run };
            for (int i = 0; i < 4; i++)
            {
                const Op *o = Find(ops, slices[l][i]);
                CHECK(o != nullptr);
                if (o != nullptr) CHECK(on[i] ? o->alpha == 255 : o->alpha > 90 && o->alpha < 180);
            }
        }
}

// M5. A tap on a target works in every battle layout.
static void M5(void)
{
    for (UiStyle look : Looks)
        for (BattleLayout layout : { BattleLayout::Bar, BattleLayout::Rail, BattleLayout::Classic })
            for (int t = 0; t < 2; t++)
            {
                Game g(look, BattleKind::Trainer, layout);
                g.Target();
                s_what = std::string(Name(look)) + " layout " + std::to_string((int)layout) + " foe " + std::to_string(t);
                CHECK(g.menu.Page() == BattlePage::Target);
                const std::vector<Op> ops = g.Draw();
                const Op *o = Find(ops, t == 0 ? "Rockruff" : "Pikipek");
                CHECK(o != nullptr);
                float x, y;
                Hud::TargetHexAt(t, x, y);
                // The foe's own hexagon, at the place it is drawn.
                std::vector<const Op *> hexes;
                for (const Op &h : ops) if (h.s == (look == UiStyle::AlolaEdge ? "target_foe_380x128" : "hc_target_foe_184")) hexes.push_back(&h);
                CHECK(hexes.size() == 2);
                if (hexes.size() == 2) CHECK((g.TapOn(hexes[t]) & BattleKeys::A) != 0 && g.menu.Cursor() == t);
            }
}

// SPREAD. A move that hits several lights every one of them, and its flag doesn't ask "on which?" (Earthquake lit the one
// foe under the cursor, and hit the partner too).
static void Spread(void)
{
    struct { u8 target; const char *lit; bool asks; } const cases[] = {
        { TargetAllAdjacent, "Rockruff Pikipek Rowlet", false }, { TargetAllFoes, "Rockruff Pikipek", false },
        { TargetAdjacent, "Rockruff", true }, { TargetSelf, "Torracat", false } };
    for (UiStyle look : Looks)
        for (const auto &c : cases)
        {
            Game g(look, BattleKind::Trainer);
            for (u8 i = 0; i < 4; i++) g.snap.moves[i].target = c.target;
            g.Moves();
            g.Frame(BattleKeys::A);
            g.Target();
            s_what = std::string(Name(look)) + ", target kind " + std::to_string(c.target);
            const std::vector<Op> ops = g.Draw();
            std::string lit, last;
            bool gold = false;
            for (const Op &o : ops)
            {
                if (o.s.find("target_") != std::string::npos) gold = o.s.size() > 4 && o.s.compare(o.s.size() - 4, 4, "_sel") == 0;
                for (const char *n : { "Rockruff", "Pikipek", "Torracat", "Rowlet" })
                    if (o.s == n && last != n) { last = n; if (gold) lit += (lit.empty() ? "" : " ") + last; }
            }
            CHECK(lit == c.lit);
            if (lit != c.lit) std::printf("  lit: %s\n", lit.c_str());
            const std::vector<Op> flag = List([&](UI::Canvas &canvas) { g.menu.DrawFlag(canvas, g.snap); });
            std::string words;
            for (const Op &o : flag) if (o.op != UI::Record::OpSlice) words += o.s;
            CHECK((words.find("which") != std::string::npos) == c.asks && words.find("Scratch") != std::string::npos);
        }
}

// M6. The hint chips can be tapped where they are seen.
static void M6(void)
{
    for (UiStyle look : Looks)
        for (BattleSize size : { BattleSize::Medium, BattleSize::Small, BattleSize::ExtraSmall })
        {
            Size(size);
            const std::string at = std::string(Name(look)) + " size " + std::to_string((int)size);
            const auto chip = [&](Game &g, const char *label, u32 key) {
                s_what = at + " " + label;
                const std::vector<Op> ops = g.Draw();
                const Op *o = Find(ops, label);
                CHECK(o != nullptr);
                if (o == nullptr) return;
                // A text op's box can start at its anchor: the letters' left end, and a point 6 px on.
                const u32 k = g.Tap(o->x + 6.f, o->op == UI::Record::OpText2 ? o->y - 1.5f : o->y + o->h / 2.f);
                CHECK((k & key) == key);
            };
            { Game g(look); g.Moves(); chip(g, "Back", BattleKeys::B); }
            { Game g(look); g.Moves(); chip(g, "Move info", BattleKeys::L); }
            { Game g(look, BattleKind::Trainer); g.Target(); chip(g, "Back", BattleKeys::B); }
            { Game g(look, BattleKind::Trainer); g.Target(); chip(g, "Target", BattleKeys::A); }
            // The plates under the chips still take their own taps.
            {
                Game g(look);
                g.Moves();
                const std::vector<Op> ops = g.Draw();
                for (int i = 0; i < 4; i++)
                {
                    s_what = at + " move " + std::to_string(i);
                    static const char *const d[4] = { "move_normal_416x76", "move_fire_416x76", "move_fighting_416x76", "move_ghost_416x76" };
                    static const char *const e[4] = { "hc_bar_normal_486x84", "hc_bar_fire_486x84", "hc_bar_fighting_486x84", "hc_bar_ghost_486x84" };
                    Game h(look);
                    h.Moves();
                    h.Draw();
                    CHECK((h.TapOn(Find(ops, look == UiStyle::AlolaEdge ? d[i] : e[i])) & BattleKeys::A) != 0 && h.menu.Cursor() == i);
                }
            }
        }
    Size(BattleSize::Medium);
}

// M7. The PP numbers in Current's colours.
static void M7(void)
{
    const u8 pp[4] = { 35, 7, 5, 0 }, maxPp[4] = { 35, 15, 30, 30 };
    for (UiStyle look : Looks)
    {
        Game g(look);
        for (u8 i = 0; i < 4; i++) { g.snap.moves[i].pp = pp[i]; g.snap.moves[i].maxPp = maxPp[i]; }
        g.Moves();
        const std::vector<Op> ops = g.Draw();
        for (int i = 0; i < 4; i++)
        {
            const std::string text = std::to_string(pp[i]) + "/" + std::to_string(maxPp[i]);
            s_what = std::string(Name(look)) + " " + text;
            const Op *o = Find(ops, text);
            CHECK(o != nullptr);
            // The same colour as a run drawn with the shared function.
            UI::Theme::TextStyle st;
            // At 0 the approved grey plate has its own (battle-additions Part 2: #FF8A7A).
            st.color = pp[i] == 0 ? UI::Rgb(0xFF, 0x8A, 0x7A) : UI::Theme::PpTextColor(pp[i], maxPp[i]);
            const std::vector<Op> want = List([&](UI::Canvas &c) { UI::Theme::DrawText(c, text, UI::Rect{ 0, 0, 100, 20 }, st); });
            const Op *w = Find(want, text);
            CHECK(w != nullptr);
            if (o != nullptr && w != nullptr) CHECK((o->colour & 0xFFFFFF) == (w->colour & 0xFFFFFF));
        }
    }
}

// M8. A status move says nothing about effectiveness; a damaging one does.
static void M8(void)
{
    for (UiStyle look : Looks)
        for (u8 effect = 0; effect < 4; effect++)
        {
            static const char *const words[4] = { "No effect", "Effective", "Super effective", "Not very effective" };
            Game g(look);
            for (u8 i = 0; i < 4; i++) { g.snap.moves[i].category = i == 2 ? 0 : 1; g.snap.moves[i].effect = effect; }
            g.Moves();
            int shown = 0;
            for (const Op &o : g.Draw()) shown += o.s == words[effect];
            s_what = std::string(Name(look)) + " " + words[effect];
            CHECK(shown == 3);
        }
}

// SIZE. With a smaller Battle Size the tap goes to what is drawn there, on every page.
static void SizeTaps(void)
{
    for (UiStyle look : Looks)
        for (BattleSize size : { BattleSize::Medium, BattleSize::Small, BattleSize::ExtraSmall })
        {
            Size(size);
            for (int t = 0; t < 2; t++)
            {
                Game g(look, BattleKind::Trainer);
                g.Target();
                const std::vector<Op> ops = g.Draw();
                std::vector<const Op *> hexes;
                for (const Op &h : ops) if (h.s == (look == UiStyle::AlolaEdge ? "target_foe_380x128" : "hc_target_foe_184")) hexes.push_back(&h);
                s_what = std::string(Name(look)) + " size " + std::to_string((int)size) + " foe " + std::to_string(t);
                CHECK(hexes.size() == 2);
                if (hexes.size() != 2) continue;
                // Just inside its left and right corners, half-way up: 7 px off misses them.
                for (float in : { 0.08f, 0.92f })
                {
                    Game h(look, BattleKind::Trainer);
                    h.Target();
                    h.Draw();
                    s_battlePrompts.clear();
                    const Op *o = hexes[t];
                    CHECK((h.Tap(o->x + o->w * in, o->y + o->h / 2.f) & BattleKeys::A) != 0 && h.menu.Cursor() == t);
                }
            }
        }
    Size(BattleSize::Medium);
}

// ICONS. An icon is as faint as what it sits on.
static void Icons(void)
{
    UI::Record::BlockForTest().hostFlags = UI::Record::HostDraws | UI::Record::HostSlices;
    for (SD::Look look : { SD::Look::D, SD::Look::E })
        for (float a : { 0.2f, 0.4f, 0.7f, 1.f })
        {
            s_what = std::string(look == SD::Look::D ? "D " : "E ") + std::to_string(a);
            s_iconAlpha.clear();
            std::vector<SD::Run> line[2] = { { SD::Run{ "Hau is about to send in Pikipek.", false } }, {} };
            Hud::Flag f = Hud::LayoutFlag(line, 1, look);
            f.icon = 1;
            List([&](UI::Canvas &c) { Hud::DrawFlag(c, f, look, 0.f, a); });
            CHECK(s_iconAlpha.size() == 1);
            for (int v : s_iconAlpha) CHECK(std::abs(v - (int)std::lround(255.f * a)) <= 1);
            if (look == SD::Look::D) continue;   // D's plates have no icon
            s_iconAlpha.clear();
            Hud::HpPlate p;
            p.name = "Pikipek"; p.level = 5; p.hp = 10; p.maxHp = 20; p.icon = 1;
            List([&](UI::Canvas &c) { Hud::DrawFoePlate(c, p, look, nullptr, 0, a); });
            CHECK(s_iconAlpha.size() == 1);
            for (int v : s_iconAlpha) CHECK(std::abs(v - (int)std::lround(255.f * a)) <= 1);
        }
}

// DOUBLE. A second tap while the first is on its way changes nothing.
static void DoubleTap(void)
{
    static const char *const d[2] = { "move_normal_416x76", "move_fighting_416x76" }, *const e[2] = { "hc_bar_normal_486x84", "hc_bar_fighting_486x84" };
    for (UiStyle look : Looks)
        for (int gap = 0; gap < 12; gap++)
        {
            Game g(look);
            g.snap.menu = GameMenu::Moves;
            g.Run(2);   // the page is up, the game's list has not settled
            Game rest(look);
            rest.Moves();
            const std::vector<Op> ops = rest.Draw();
            g.Draw();
            s_battlePrompts.clear();
            g.TapOn(Find(ops, look == UiStyle::AlolaEdge ? d[0] : e[0]));
            g.Run(gap);
            g.TapOn(Find(ops, look == UiStyle::AlolaEdge ? d[1] : e[1]));
            s_what = std::string(Name(look)) + " gap " + std::to_string(gap);
            CHECK(g.menu.Cursor() == 0);        // the plate lit up is the one that was sent
            g.Run(60);
            CHECK(g.sent.size() == 1 && g.sent[0] == "battle-move1");
        }
}

// --- For the host side's own fixes ----------------------------------------------------------------------

// B1. With Mega, Z or Ultra Burst available the page is Current's: so are its keys and taps.
static void B1(void)
{
    const u32 keys[4] = { BattleKeys::DUp, BattleKeys::DRight, BattleKeys::DDown, BattleKeys::DLeft };
    static const char *const act[4] = { "battle-move1", "battle-move2", "battle-move3", "battle-move4" };
    for (UiStyle look : { UiStyle::Current, UiStyle::AlolaEdge, UiStyle::Honeycomb })
        for (BattlePower power : { BattlePower::Mega, BattlePower::Z, BattlePower::Burst })
            for (int i = 0; i < 4; i++)
            {
                s_what = std::string(Name(look)) + " power " + std::to_string((int)power) + " move " + std::to_string(i + 1);
                Game g(look);
                g.snap.power = power;
                g.Moves();
                CHECK(!g.menu.StyledPage());
                g.Frame(keys[i]);
                CHECK(g.menu.Cursor() == i);
                // A tap on its pill, a little out from the middle of the diamond.
                Game t(look);
                t.snap.power = power;
                t.Moves();
                t.Draw();
                s_battlePrompts.clear();
                s32 hx, hy;
                BattleChoiceHub(true, hx, hy);
                const float ox[4] = { 0, 40, 0, -40 }, oy[4] = { -30, 0, 30, 0 };
                t.Tap(hx + ox[i], hy + oy[i]);
                for (int f = 0; f < 60; f++)
                    t.Frame(BattleTapKeys(true, t.menu.Page(), true, false, t.menu.Area(), t.menu, t.snap));
                CHECK(t.sent.size() == 1 && t.sent[0] == act[i]);
            }
}

static size_t Parts(Game &g) { return g.Draw().size(); }

// B2. "Back" on the second Pokemon: the first one's command menu is all there.
static void B2(void)
{
    for (UiStyle look : { UiStyle::Current, UiStyle::AlolaEdge, UiStyle::Honeycomb })
    {
        Game g(look, BattleKind::Trainer);
        const size_t whole = Parts(g);
        g.snap.choosing = 1;
        g.Run(80);
        for (int i = 0; i < 8 && g.menu.Cursor() != (u8)BattleCommand::Run; i++) g.Frame(i % 2 ? BattleKeys::DLeft : BattleKeys::DDown);
        s_what = Name(look);
        CHECK(g.menu.Cursor() == (u8)BattleCommand::Run);
        g.Frame(BattleKeys::A);
        g.Run(3);
        CHECK(g.sent.size() == 1);
        g.snap.choosing = 0;
        g.Run(120);
        CHECK(Parts(g) == whole);
    }
}

// B3. A press that leads nowhere: the page is all there, and takes the next press.
static void B3(void)
{
    for (UiStyle look : { UiStyle::Current, UiStyle::AlolaEdge, UiStyle::Honeycomb })
    {
        {   // A while the last action is still running
            Game g(look);
            const size_t whole = Parts(g);
            g.snap.actionRunning = true;
            g.Frame(BattleKeys::A);
            g.snap.actionRunning = false;
            g.Run(120);
            s_what = std::string(Name(look)) + " while an action runs";
            CHECK(Parts(g) == whole);
        }
        {   // a move with no PP left
            Game g(look);
            g.snap.moves[0].pp = 0;
            g.Moves();
            const size_t whole = Parts(g);
            g.Frame(BattleKeys::A);
            g.Run(120);
            s_what = std::string(Name(look)) + " no PP";
            CHECK(g.sent.empty());
            const size_t now = Parts(g);
            CHECK(look == UiStyle::Current ? now > 10 : now >= whole);
        }
        {   // the game does not answer Fight
            Game g(look);
            const size_t whole = Parts(g);
            g.Frame(BattleKeys::A);
            g.Run(700);
            s_what = std::string(Name(look)) + " no answer";
            CHECK(!g.menu.Pending());
            const size_t now = Parts(g);
            CHECK(look == UiStyle::Current ? now > 10 : now >= whole);
        }
        {   // Run from a trainer
            Game g(look, BattleKind::Trainer);
            const size_t whole = Parts(g);
            for (int i = 0; i < 8 && g.menu.Cursor() != (u8)BattleCommand::Run; i++) g.Frame(i % 2 ? BattleKeys::DLeft : BattleKeys::DDown);
            g.Frame(BattleKeys::A);
            g.Run(120);
            s_what = std::string(Name(look)) + " Run from a trainer";
            const size_t now = Parts(g);
            CHECK(g.sent.empty());
            CHECK(look == UiStyle::Current ? now > 10 : now >= whole);
        }
    }
}

// WORDS. Classic: every word of ours on the battle pages goes through TR() (Lang.hpp), as on the D / E pages, the
// power button's label too. In the pseudo language all of them are capitals and so are the battle's names: two
// lower-case letters in a row are English left in the code ("Back", "Mega Evolve", "No items here"...).
static bool LowerCase(const std::string &s)
{
    for (size_t i = 0; i + 1 < s.size(); i++)
        if (s[i] >= 'a' && s[i] <= 'z' && s[i + 1] >= 'a' && s[i + 1] <= 'z') return true;
    return false;
}

static void ClassicWords(void)
{
    s_capitals = true;
    const auto check = [](const std::vector<Op> &ops, const std::string &what) {
        int texts = 0;
        for (const Op &o : ops)
        {
            if (o.op != UI::Record::OpText && o.op != UI::Record::OpText2) continue;
            texts++;
            s_what = what + ": \"" + o.s + "\"";
            CHECK(!LowerCase(o.s));
        }
        s_what = what;
        CHECK(texts > 0);
    };
    // The battle's own names, as the game has them, in capitals.
    const auto capitals = [](Game &g) {
        g.snap.activeName = "TORRACAT";
        const char *names[4] = { "SCRATCH", "FIRE FANG", "DOUBLE KICK", "LICK" };
        for (u8 i = 0; i < 4; i++) g.snap.moves[i].name = names[i];
    };
    for (BattleLayout layout : { BattleLayout::Classic, BattleLayout::Bar, BattleLayout::Rail })
    {
        const std::string where = layout == BattleLayout::Classic ? "Classic" : layout == BattleLayout::Bar ? "Bar" : "Rail";
        {   // the commands, with the shiny and Hidden Ability marks
            Game g(UiStyle::Current, BattleKind::Wild, layout);
            capitals(g);
            g.snap.activeShiny = true;
            g.snap.foeHiddenAbility = true;
            g.Run(2);
            check(g.Draw(), where + " commands");
        }
        {   // the moves with a Mega Evolution on offer, then on (R), then the move's card (L)
            Game g(UiStyle::Current, BattleKind::Wild, layout);
            capitals(g);
            g.snap.power = BattlePower::Mega;
            g.Moves();
            check(g.Draw(), where + " moves");
            g.Frame(BattleKeys::R);
            g.Run(2);
            check(g.Draw(), where + " moves, Mega Evolution on");
            g.Frame(BattleKeys::L);
            g.Run(2);
            s_what = where + " move card";
            CHECK(g.menu.DescriptionOpen());
            check(g.Draw(), where + " move card");
        }
        {   // the targets; the last one's name couldn't be read
            Game g(UiStyle::Current, BattleKind::Trainer, layout);
            capitals(g);
            g.Target();
            const char *names[4] = { "ROCKRUFF", "PIKIPEK", "TORRACAT", "" };
            for (u8 i = 0; i < 4; i++) g.snap.targets[i].name = names[i];
            g.Run(2);
            check(g.Draw(), where + " targets");
        }
        {   // "Use next Pokemon?"
            Game g(UiStyle::Current, BattleKind::Wild, layout);
            capitals(g);
            g.snap.menu = GameMenu::Question;
            g.snap.question = QuestionNextPokemon;
            g.Run(80);
            check(g.Draw(), where + " question");
        }
        {   // the Bag, its pocket empty
            Game g(UiStyle::Current, BattleKind::Wild, layout);
            capitals(g);
            g.snap.menu = GameMenu::Bag;
            g.Run(80);
            check(g.Draw(), where + " Bag");
        }
        {   // after a catch
            Game g(UiStyle::Current, BattleKind::Wild, layout);
            capitals(g);
            g.snap.afterCatch = true;
            g.Run(80);
            check(g.Draw(), where + " caught");
        }
    }
    // Alola Edge and Honeycomb: the power button's label.
    for (UiStyle look : Looks)
    {
        Game g(look);
        capitals(g);
        g.snap.power = BattlePower::Mega;
        g.Moves();
        check(g.Draw(), std::string(Name(look)) + " moves, Mega Evolution on offer");
    }
    s_capitals = false;
}

// CFONT. Classic: a name too wide for its box stays whole, in the HD text the host shrinks into the box. It went to
// the 5x7 pixel font, which has no umlauts, accents or kana ("Doppelfl?gel...", "?????"). Plain ASCII that is too
// wide keeps the pixel font, as before. The foe window too: a translated line with an accent is not drawn in the
// pixel font ("T?: Atk+1").
static void ClassicFont(void)
{
    const int FontFit = UI::Record::FontFit;
    const std::string german = "Doppelfl\xC3\xBCgelschlagwirbel";     // wider than every Classic move box
    const std::string japanese = "\xE3\x83\x94\xE3\x82\xAB\xE3\x83\x81\xE3\x83\xA5\xE3\x82\xA6"
                                 "\xE3\x83\x94\xE3\x82\xAB\xE3\x83\x81\xE3\x83\xA5\xE3\x82\xA6";   // a traded-in nickname
    // ASCII, too wide too: also for the pixel font (6 px a letter; the Classic / Rail name boxes are under 180 px)
    const std::string english = "Sinister Arrow Raid Spirit Shackle Blast";
    const auto whole = [](const std::vector<Op> &ops, const std::string &name) {
        int drawn = 0;
        for (const Op &o : ops)
        {
            if (o.op != UI::Record::OpText) continue;
            // Never cut short, never a stand-in for a letter.
            CHECK(o.s.find('?') == std::string::npos);
            CHECK(o.s == name || o.s.compare(0, 6, name.substr(0, 6)) != 0);
            if (o.s == name) { drawn++; CHECK((o.font & FontFit) != 0); }
        }
        CHECK(drawn == 1);
    };
    for (BattleLayout layout : { BattleLayout::Classic, BattleLayout::Rail })
    {
        const std::string where = layout == BattleLayout::Classic ? "Classic" : "Rail";
        {
            Game g(UiStyle::Current, BattleKind::Wild, layout);
            g.snap.moves[0].name = german;
            g.snap.moves[1].name = english;
            g.Moves();
            s_what = where + " moves";
            CHECK(g.menu.Page() == BattlePage::Moves);
            const std::vector<Op> ops = g.Draw();
            whole(ops, german);
            const Op *e = Find(ops, "Sinister", true);
            CHECK(e != nullptr && (e->font & FontFit) == 0 && e->s.size() > 3 && e->s.compare(e->s.size() - 3, 3, "...") == 0);
        }
        {
            Game g(UiStyle::Current, BattleKind::Trainer, layout);
            g.Target();
            g.snap.targets[0].name = japanese;
            g.Run(2);
            s_what = where + " targets";
            CHECK(g.menu.Page() == BattlePage::Target);
            whole(g.Draw(), japanese);
        }
    }
    // The Bar's HD target block (72 px cells).
    Game g(UiStyle::Current, BattleKind::Trainer, BattleLayout::Bar);
    g.Target();
    g.snap.targets[0].name = japanese;
    g.Run(2);
    s_what = "Bar targets";
    whole(g.Draw(), japanese);
    // The foe window, Spanish: "Tú: {stages}" goes through CompactText (the game's font, fitted), the plain
    // ASCII types stay in the pixel font.
    s_words["battle.info.you"] = "T\xC3\xBA: {stages}";
    for (BattleLayout layout : { BattleLayout::Classic, BattleLayout::Bar, BattleLayout::Rail })
    {
        BattleSnapshot snap;
        snap.foeInfo.name = "Hypno";
        snap.foeInfo.types[0] = 9; snap.foeInfo.types[1] = 9;     // Fire
        snap.playerInfo.stages[0] = 7;                             // Atk+1
        s_what = std::string(layout == BattleLayout::Classic ? "Classic" : layout == BattleLayout::Bar ? "Bar" : "Rail") + " foe window";
        const std::vector<Op> ops = List([&](UI::Canvas &c) { DrawBattleInfo(c, snap, layout); });
        whole(ops, "T\xC3\xBA: Atk+1");
        const Op *types = Find(ops, "Fire");
        CHECK(types != nullptr && (types->font & FontFit) == 0);
    }
    s_words.clear();
}

int main(int argc, char **argv)
{
    Settings s = GetSettings();
    s.battleSize = BattleSize::Medium;
    SetSettings(s);
    struct Part { const char *name; void (*run)(void); bool ours; };
    const Part parts[] = { { "M2", M2, true }, { "M3", M3, true }, { "M5", M5, true }, { "SPREAD", Spread, true }, { "M6", M6, true }, { "M7", M7, true }, { "M8", M8, true },
                           { "SIZE", SizeTaps, true }, { "ICONS", Icons, true }, { "DOUBLE", DoubleTap, true },
                           { "CFONT", ClassicFont, true }, { "WORDS", ClassicWords, true },
                           { "B1", B1, false }, { "B2", B2, false }, { "B3", B3, false } };
    int bad = 0;
    for (const Part &p : parts)
    {
        bool run = argc < 2 && p.ours;
        for (int i = 1; i < argc; i++) run |= std::string(argv[i]) == p.name;
        if (!run) continue;
        s_checks = s_fail = 0;
        p.run();
        bad += s_fail;
        std::printf("battle_styled_test %s: %d checks, %d failed\n", p.name, s_checks, s_fail);
    }
    return bad != 0 ? 1 : 0;
}
