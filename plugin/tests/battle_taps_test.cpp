// Host test: pages of the battle menu that a finger could not answer.
//   HELPER  the D / E helper's A and B chips over the game's own screens
//   WINDOW  "Use next Pokemon?" in its window (Current look, or a host without slices)
// The menu and its drawing are the shipped ones; BattleTapKeys and the scaling are cut out of BattleScreen.cpp
// (cut.py). What is drawn is read back from the recorded list, where the host shows it, and tapped there.
#include "Panel.hpp"
#include "Screens/BattleMenu.hpp"
#include "Settings.hpp"
#include "UI/Record.hpp"
#include "UI/Theme.hpp"
#include "Screens/PromptTaps.hpp"
#if __has_include("Screens/GameHelperStyled.hpp")
#define STYLED 1
#include "Screens/BattleHud.hpp"
#include "Screens/BattleSwitchPrompt.hpp"
#include "UI/Design.hpp"
#endif

#include <CTRPluginFramework.hpp>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

using namespace OneScreen;
using namespace OneScreen::Screens;

static int s_checks = 0, s_fail = 0;
static std::string s_what;
static void Check(bool ok, const std::string &what)
{
    s_checks++;
    if (ok) return;
    if (++s_fail <= 20) std::printf("FAIL %s: %s\n", s_what.c_str(), what.c_str());
}

static bool s_touch = false, s_hidden = false;
static float s_fx = 0, s_fy = 0;
static std::vector<u32> s_sent;     // buttons pressed for the game
namespace OneScreen
{
    bool CaptureRealTouch(u32 &x, u32 &y) { x = y = 0; return s_touch; }
    void TouchToLayer(u32, u32, float &x, float &y) { x = s_fx; y = s_fy; }
    void CursorHideTouch(u32, bool hide) { s_hidden = hide; }
    void ButtonsPress(u32 keys, u32) { s_sent.push_back(keys); }
    PanelMode GetPanelMode(void) { return PanelMode::Panel; }
    namespace Key { enum : u32 { A = 1, B = 2 }; }
    using CTRPluginFramework::Mutex;
    [[maybe_unused]] static bool s_drawStyled = false;
    [[maybe_unused]] static bool s_platesDirty = false;
#include "build/battle_taps55.inc"
}

struct Op { float x = 0, y = 0, w = 0, h = 0; std::string s; };
static std::vector<Op> Draw(BattleMenu &menu, const BattleSnapshot &snap)
{
    using namespace OneScreen::UI;
    std::vector<Op> out;
    Record::Init();
    static std::vector<u8> pixels(400 * 240 * 3, 0);
    static int owner = 0;
    const int slot = Record::Begin(&owner, Rect{ 0, 0, 400, 240 }, 0);
    Canvas canvas(Surface{ pixels.data(), 3, 400 * 3, PixelFormat::BGR8, 400, 240 });
    canvas.SetRecord(slot);
    std::vector<Theme::PromptHit> hits;
    Theme::CapturePrompts(&hits);
#ifdef STYLED
    if (!menu.HelperPage())
#endif
        ScaleBattleLayer(canvas, menu.Area());
    menu.Draw(canvas, snap);
    Theme::CapturePrompts(nullptr);
    s_battlePrompts = hits;
    const Record::Slot &rs = Record::BlockForTest().slot[slot];
    const auto fx = [](const u8 *p) { return (float)(int16_t)(p[0] | p[1] << 8) / 8.f; };
    float scale = 1.f, px = 0.f, py = 0.f;
    for (u32 at = 0; at + 4 <= rs.used;)
    {
        const u8 *d = rs.data + at;
        const u32 size = (u32)d[1] * 4;
        if (size < 4 || at + size > rs.used) break;
        if (d[0] == Record::OpScale) { scale = (float)(d[2] | d[3] << 8) / 1000.f; px = fx(d + 4); py = fx(d + 6); }
#ifdef STYLED
        const bool slice = d[0] == Record::OpSlice, text2 = d[0] == Record::OpText2;
#else
        const bool slice = false, text2 = false;
#endif
        if (d[0] == Record::OpText || slice || text2)
        {
            Op o;
            o.x = px + (fx(d + 4) - px) * scale; o.y = py + (fx(d + 6) - py) * scale;
            o.w = fx(d + 8) * scale; o.h = fx(d + 10) * scale;
            o.s.assign((const char *)d + (text2 ? 24 : 20), d[3]);
            out.push_back(o);
        }
        at += size;
    }
    Record::Hide(&owner);
    return out;
}
static const Op *Find(const std::vector<Op> &ops, const std::string &s)
{
    for (const Op &o : ops) if (o.s == s) return &o;
    return nullptr;
}

struct Game
{
    BattleMenu menu;
    BattleSnapshot snap;
    std::vector<std::string> taps;
    void Frame(u32 keys)
    {
#ifdef STYLED
        snap.nowMs += 16;
#endif
        const BattleMenuOutput out = menu.Update(snap, keys);
        if (out.tap != nullptr) taps.push_back(out.tap);
    }
    void Wait(int n) { for (int i = 0; i < n; i++) Frame(0); }
    void Step(bool down)
    {
        s_touch = down;
        Frame(BattleTapKeys(true, menu.Page(), menu.Layout() == BattleLayout::Bar, menu.DescriptionOpen(), menu.Area(), menu, snap));
    }
    void Tap(float x, float y) { s_fx = x; s_fy = y; Step(false); s_stubMs += 500; Step(false); Step(true); Step(true); Step(false); }     // not in a hurry: a page has to stand 400 ms
    void Tap(const Op &o) { Tap(o.x + o.w / 2.f, o.y + o.h / 2.f); }
};
static const BattleSize Sizes[3] = { BattleSize::Medium, BattleSize::Small, BattleSize::ExtraSmall };
static void Size(BattleSize size) { Settings s = GetSettings(); s.battleSize = size; SetSettings(s); }

static void Window(void)
{
#ifdef STYLED
    const int looks = 3;        // Current; Edge and Honeycomb on a host without slices
#else
    const int looks = 1;
#endif
    UI::Record::BlockForTest().hostFlags = UI::Record::HostDraws | UI::Record::HostTouchSpansPicture;
    for (int look = 0; look < looks; look++)
        for (BattleLayout layout : { BattleLayout::Classic, BattleLayout::Bar, BattleLayout::Rail })
            for (BattleSize size : Sizes)
                for (int at = 0; at < 2; at++)
                    for (int target = 0; target < 5; target++)
                    {
                        s_what = "window, look " + std::to_string(look) + ", layout " + std::to_string((int)layout) + ", size " + std::to_string((int)size)
                                 + ", cursor " + std::to_string(at) + ", target " + std::to_string(target);
                        Size(size);
                        Game g;
                        g.menu.SetLayout(layout);
                        g.snap.inBattle = true;
                        g.snap.menu = GameMenu::Question;
                        g.snap.question = QuestionNextPokemon;
#ifdef STYLED
                        g.snap.nowMs = 1000;
                        g.snap.uiStyle = look == 0 ? UiStyle::Current : look == 1 ? UiStyle::AlolaEdge : UiStyle::Honeycomb;
                        s_drawStyled = look != 0;
#endif
                        for (int i = 0; i < 400 && g.menu.Page() != BattlePage::Question; i++) g.Frame(0);
                        g.Wait(10);
                        if (at == 1) g.Frame(BattleKeys::Down);
                        g.Wait(20);
                        const std::vector<Op> ops = Draw(g.menu, g.snap);
                        const Op *next = Find(ops, "Use Next Pok\xC3\xA9mon"), *run = Find(ops, "Run"), *choose = Find(ops, "Choose");
                        if (next == nullptr) next = Find(ops, "Use Next...");      // too long for the test's font there
                        Check(next != nullptr && run != nullptr && choose != nullptr, "the window is drawn");
                        if (next == nullptr || run == nullptr || choose == nullptr) continue;
                        g.Step(false);
                        Check(s_hidden && g.taps.empty(), "the game sees no tap");
                        const Op *const on[] = { next, run, choose };
                        if (target < 3) g.Tap(*on[target]);
                        else if (target == 3) g.Tap(40.f, 200.f);                               // beside it
                        else { g.Tap(*next); g.Tap(*run); }                                     // a double tap: the first one counts
                        g.Wait(4);
                        const std::string want = target == 3 ? "" : (target == 2 ? at == 0 : target != 1) ? "battle_ask.first" : "battle_ask.second";
                        Check((g.taps.empty() ? std::string() : g.taps[0]) == want && g.taps.size() <= 1,
                              "it answers " + (g.taps.empty() ? std::string("nothing") : g.taps[0]) + ", not " + (want.empty() ? "nothing" : want));
                    }
}

#ifdef STYLED
static void Helper(void)
{
    for (UiStyle style : { UiStyle::AlolaEdge, UiStyle::Honeycomb })
        for (BattleLayout layout : { BattleLayout::Classic, BattleLayout::Bar, BattleLayout::Rail })
            for (BattleSize size : Sizes)
                for (int kind = 0; kind < 3; kind++)        // its question in words, one we can't read, a screen of its own
                {
                    s_what = std::string("helper, ") + (style == UiStyle::AlolaEdge ? "Edge" : "Honeycomb") + ", layout " + std::to_string((int)layout)
                             + ", size " + std::to_string((int)size) + ", kind " + std::to_string(kind);
                    UI::Record::BlockForTest().hostFlags = UI::Record::HostDraws | UI::Record::HostTouchSpansPicture | UI::Record::HostSlices;
                    Size(size);
                    s_drawStyled = true;
                    Game g;
                    g.menu.SetLayout(layout);
                    g.snap.inBattle = true;
                    g.snap.uiStyle = style;
                    g.snap.nowMs = 1000;
                    g.snap.menu = GameMenu::Command;
                    g.Wait(80);
                    g.snap.menu = kind == 0 ? GameMenu::Question : kind == 1 ? GameMenu::Other : GameMenu::Target;
                    if (kind == 0) g.snap.promptText = "Will you switch your Pok\xC3\xA9mon?";
                    for (int i = 0; i < 400 && !(g.menu.HelperPage() && g.menu.Visible()); i++) g.Frame(0);
                    g.Wait(60);
                    const std::vector<Op> ops = Draw(g.menu, g.snap);
                    Check(g.menu.HelperPage(), "the helper is up");
                    const struct { const char *face, *words; u32 key; } on[] = { { "button_A_32", "Choose", Key::A }, { "button_B_32", "Back", Key::B } };
                    for (const auto &b : on)
                    {
                        const Op *face = Find(ops, b.face), *words = Find(ops, b.words);
                        if (kind == 0 && b.key == Key::B) { Check(face == nullptr, "no B there"); continue; }
                        Check(face != nullptr && words != nullptr, std::string(b.words) + " is drawn");
                        if (face == nullptr || words == nullptr) continue;
                        for (const Op *o : { face, words })
                            for (int twice = 0; twice < 2; twice++)
                            {
                                s_sent.clear();
                                // The words: their box is as wide as the room they have, so near their start.
                                const float x = o == face ? o->x + o->w / 2.f : o->x + 4.f, y = o->y + o->h / 2.f;
                                g.Tap(x, y);
                                if (twice) g.Tap(x, y);
                                g.Wait(1);
                                Check(s_sent.size() == 1 && s_sent[0] == b.key, std::string("a tap on ") + (o == face ? "the face of " : "") + b.words
                                      + (twice ? ", twice" : "") + " sends one key, got " + std::to_string(s_sent.size()));
                                for (int i = 0; i < 30; i++) g.Step(false);
                            }
                    }
                    s_sent.clear();
                    g.Tap(60.f, 200.f);
                    Check(s_sent.empty(), "a tap beside it sends nothing");
                }
}
#endif

int main(int argc, char **argv)
{
    const struct { const char *name; void (*run)(void); } parts[] = {
#ifdef STYLED
        { "HELPER", Helper },
#endif
        { "WINDOW", Window } };
    for (const auto &p : parts)
    {
        if (argc > 1 && std::strcmp(argv[1], p.name) != 0) continue;
        const int c = s_checks, f = s_fail;
        p.run();
        std::printf("%-6s %d checks, %d failed\n", p.name, s_checks - c, s_fail - f);
    }
    std::printf("battle_taps_test: %d checks, %d failed\n", s_checks, s_fail);
    return s_fail ? 1 : 0;
}
