// Host test: pages of the battle menu that a finger could not answer.
//   HELPER  the D / E helper's A and B chips over the game's own screens
//   EARLY, PLACES  the move that goes is the one drawn as chosen, or tapped (see there)
//   PLATES  Classic look: a tap goes to the plate it lands on, as drawn (see there)
//   WINDOW  "Use next Pokemon?" in its window (Current look, or a host without slices)
//   DOUBLE  Classic look: a second tap while the first one's choice is carried out chooses nothing, and one on a Bag
//           pocket arrow is kept, as a d-pad press is (see there)
// The menu and its drawing are the shipped ones; BattleTapKeys and the scaling are cut out of BattleScreen.cpp
// (cut.py). What is drawn is read back from the recorded list, where the host shows it, and tapped there.
#include "Panel.hpp"
#include "Screens/BattleMenu.hpp"
#include "Screens/PartyMenu.hpp"
#include "Settings.hpp"
#include "UI/Record.hpp"
#include "UI/Theme.hpp"
#if __has_include("Screens/ListDrag.hpp")
#include "Screens/ListDrag.hpp"
#include "Screens/PromptTaps.hpp"
#endif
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
static OneScreen::PanelMode s_panel = OneScreen::PanelMode::Off;
static float s_fx = 0, s_fy = 0;
static std::vector<u32> s_sent;     // buttons pressed for the game
static bool s_rawTouch = false;     // PLATES: the finger in 3DS touch px (s_touchX / s_touchY) through the real TouchToLayer
static u32 s_touchX = 0, s_touchY = 0;
namespace OneScreen
{
    // The shipped mapping and the squeeze it reads; the picture's aspect as Widescreen.cpp SetWidescreenAspect sets it.
    namespace RealTouch
    {
        static volatile float s_aspect = 0.0f;
#include "build/widescreen_squeeze.inc"
#include "build/touch_to_layer.inc"
    }
    bool CaptureRealTouch(u32 &x, u32 &y) { x = s_touchX; y = s_touchY; return s_touch; }
    void TouchToLayer(u32 tx, u32 ty, float &x, float &y)
    {
        if (s_rawTouch) RealTouch::TouchToLayer(tx, ty, x, y);
        else { x = s_fx; y = s_fy; }
    }
    void CursorHideTouch(u32, bool hide) { s_hidden = hide; }
    bool InputModalBlocks(void) { return false; }
    void ButtonsPress(u32 keys, u32) { s_sent.push_back(keys); }
    PanelMode GetPanelMode(void) { return s_panel; }
    namespace Key { enum : u32 { A = 1, B = 2 }; }
    using CTRPluginFramework::Mutex;
    [[maybe_unused]] static bool s_drawStyled = false;
    [[maybe_unused]] static bool s_platesDirty = false;
#include "build/battle_taps55.inc"
}

struct Op { float x = 0, y = 0, w = 0, h = 0; std::string s; };
// `pills`: the first gradient after each group tag (the plates' DrawAlolaPill), its group's id in `s`.
static std::vector<Op> Draw(BattleMenu &menu, const BattleSnapshot &snap, std::vector<Op> *pills = nullptr)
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
    int group = -1;
    for (u32 at = 0; at + 4 <= rs.used;)
    {
        const u8 *d = rs.data + at;
        const u32 size = (u32)d[1] * 4;
        if (size < 4 || at + size > rs.used) break;
        if (d[0] == Record::OpScale) { scale = (float)(d[2] | d[3] << 8) / 1000.f; px = fx(d + 4); py = fx(d + 6); }
        if (d[0] == Record::OpTag && size >= 8 && d[6] == Record::TagGroup) group = d[2] | d[3] << 8;
        if (d[0] == Record::OpGradient && pills != nullptr && group > 0)
        {
            Op o;
            o.x = px + (fx(d + 4) - px) * scale; o.y = py + (fx(d + 6) - py) * scale;
            o.w = fx(d + 8) * scale; o.h = fx(d + 10) * scale;
            o.s = std::to_string(group);
            pills->push_back(o);
            group = -1;
        }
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

// DOUBLE  Classic look (Current, bar): a tap on a target, a Pokemon or "Which Pokemon?" starts its goal, and the goal taps
//         the game for the one chosen. A second tap on another one while that goes chose nothing for the game but moved
//         the highlight there: the HD said foe R and the move hit foe L. Now it changes nothing, like the keys (Update waits
//         while Busy) and the Edge / Honeycomb taps. Each case once alone (what the first tap does) and once with the
//         second tap: the game gets the same, and the highlight stays on it.
static void DoubleTaps(void)
{
    UI::Record::BlockForTest().hostFlags = UI::Record::HostDraws | UI::Record::HostTouchSpansPicture;
    Size(BattleSize::Medium);
    const auto press = [](Game &g, float x, float y) { s_fx = x; s_fy = y; g.Step(true); };
    const auto lift = [](Game &g, int n) { for (int i = 0; i < n; i++) g.Step(false); };
    const auto mid = [](const UI::Rect &r, float &x, float &y) { x = r.x + r.w / 2.f; y = r.y + r.h / 2.f; };
    const auto start = [](Game &g, GameMenu at) {
        g.menu.SetLayout(BattleLayout::Bar);
        g.snap.inBattle = true;
#ifdef STYLED
        g.snap.uiStyle = UiStyle::Current;
        g.snap.nowMs = 1000;
        s_drawStyled = false;
#endif
        g.snap.menu = at;
        g.snap.partyCount = 3;
        const char *const names[3] = { "Mon A", "Mon B", "Mon C" };
        for (int i = 0; i < 3; i++) { g.snap.party[i].name = names[i]; g.snap.party[i].hp = 30; g.snap.party[i].maxHp = 50; }
    };
    for (int twice = 0; twice < 2; twice++)
    {
        const std::string again = twice ? ", then another 2 frames later" : ", alone";
        {
            s_what = "double, target: foe R" + again;
            Game g;
            start(g, GameMenu::Target);
            g.snap.targets[0] = { "Foe L", true, true, false };
            g.snap.targets[1] = { "Foe R", true, true, false };
            g.Wait(30);
            Check(g.menu.Page() == BattlePage::Target, "the target page is up");
            const std::vector<Op> ops = Draw(g.menu, g.snap);
            const Op *left = Find(ops, "Foe L"), *right = Find(ops, "Foe R");
            Check(left != nullptr && right != nullptr, "both foes are drawn");
            if (left == nullptr || right == nullptr) continue;
            lift(g, 4); s_stubMs += 500;                // the page has stood its 0.4 s
            press(g, right->x + right->w / 2.f, right->y + right->h / 2.f);
            Check(g.menu.Busy() && g.menu.Cursor() == 1, "the first tap chooses foe R");
            lift(g, 2);
            if (twice) { press(g, left->x + left->w / 2.f, left->y + left->h / 2.f); lift(g, 1); }
            Check(g.menu.Cursor() == 1, "the highlight stays on foe R, got " + std::to_string(g.menu.Cursor()));
            for (int i = 0; i < 40 && g.taps.empty(); i++) lift(g, 1);
            Check(!g.taps.empty() && g.taps[0] == TargetButton(1), "the game is given foe R, got " + (g.taps.empty() ? std::string("nothing") : g.taps[0]));
        }
        {
            s_what = "double, Pokemon list: Mon C" + again;
            Game g;
            start(g, GameMenu::Pokemon);
            g.Wait(30);
            Check(g.menu.Page() == BattlePage::Party, "the Pokemon list is up");
            Draw(g.menu, g.snap);                       // the docked list (Classic's), as drawn
            Check(PartyDocked(), "the list is docked");
            float x, y;
            lift(g, 4); s_stubMs += 500;
            mid(PartyCardRect(2), x, y);
            press(g, x, y); lift(g, 1);
            Check(g.menu.PopupOpen() && g.menu.Cursor() == 2, "a tap on Mon C opens Switch / Cancel");
            const std::vector<Op> popup = Draw(g.menu, g.snap);
            const Op *sw = nullptr;
            for (const Op &o : popup) if (o.s == "Switch") sw = &o;     // the popup's, drawn last
            Check(sw != nullptr, "Switch is drawn");
            if (sw == nullptr) continue;
            const Op on = *sw;
            lift(g, 1); s_stubMs += 500;                // the popup's own 0.4 s
            press(g, on.x + on.w / 2.f, on.y + on.h / 2.f); lift(g, 1);
            Check(g.menu.Busy() && !g.menu.PopupOpen() && g.menu.Cursor() == 2, "Switch sends Mon C");
            // The list without its popup has stood its 0.4 s too: the switch (slot, page, Switch) is longer than that.
            lift(g, 2); s_stubMs += 500;
            Check(g.menu.Busy(), "the switch still goes");
            if (twice) { mid(PartyCardRect(1), x, y); press(g, x, y); lift(g, 1); }
            Check(g.menu.Cursor() == 2 && !g.menu.PopupOpen(), "the highlight stays on Mon C, got " + std::to_string(g.menu.Cursor()));
            Check(!g.taps.empty() && g.taps[0] == "party.slot3", "the game is given Mon C, got " + (g.taps.empty() ? std::string("nothing") : g.taps[0]));
            bool other = false;
            for (const std::string &t : g.taps) other = other || t != "party.slot3";
            Check(!other, "and nothing else");
        }
        {
            s_what = "double, Which Pokemon?: Potion on Mon C" + again;
            Game g;
            start(g, GameMenu::Bag);
            g.snap.bagPick = true;
            g.snap.bagPickCursor = 0;
            g.snap.bagItemCount = 1;
            g.snap.bagItems[0].id = 17;                 // Potion
            g.snap.bagItems[0].count = 3;
            g.snap.bagItems[0].name = "Potion";
            g.snap.bagPageIndex = 0;
            g.Wait(30);
            Check(g.menu.Page() == BattlePage::Bag, "the Bag is up");
            const std::vector<Op> ops = Draw(g.menu, g.snap);
            const Op *b = Find(ops, "Mon B"), *c = Find(ops, "Mon C");
            Check(b != nullptr && c != nullptr, "the Pokemon are drawn");
            if (b == nullptr || c == nullptr) continue;
            lift(g, 4); s_stubMs += 500;
            press(g, c->x + c->w / 2.f, c->y + c->h / 2.f); lift(g, 3);     // the list's tap comes with the lift
            Check(g.menu.Busy() && g.menu.PickCursor() == 2, "the first tap uses it on Mon C");
            lift(g, 2);
            if (twice) { press(g, b->x + b->w / 2.f, b->y + b->h / 2.f); lift(g, 3); }
            Check(g.menu.PickCursor() == 2, "the highlight stays on Mon C, got " + std::to_string(g.menu.PickCursor()));
            Check(!g.taps.empty() && g.taps[0] == "bag_party.slot3", "the game is given Mon C, got " + (g.taps.empty() ? std::string("nothing") : g.taps[0]));
            bool other = false;
            for (const std::string &t : g.taps) other = other || t != "bag_party.slot3";
            Check(!other, "and nothing else");
        }
        {
            // The pocket arrows are not a choice: a second tap on one while the first pocket opens is kept, as the d-pad's
            // Right is (UpdateBag's m_bagHeldPress), and moves one more pocket. Dropped, two quick taps moved one pocket.
            s_what = "double, Bag pocket arrow: right" + again;
            Game g;
            start(g, GameMenu::Bag);
            g.snap.bagPocket = 0;
            g.Wait(30);
            Check(g.menu.Page() == BattlePage::Bag, "the Bag is up");
            Draw(g.menu, g.snap);
            // The right third of the header, off its R prompt (that one is a prompt hit, R): Medium, so layer = menu px.
            const float ax = 345.f, ay = 40.f;
            {
                UI::Theme::Button button;
                Check(!UI::Theme::HitPrompt(s_battlePrompts, (s32)ax, (s32)ay, button), "the spot is the header, not its R prompt");
            }
            // The game: a pocket's tap opens that pocket.
            size_t seen = 0;
            const auto game = [&]() {
                for (; seen < g.taps.size(); seen++)
                    for (u8 p = 0; p < BattlePocketCount; p++)
                        if (g.taps[seen] == BattlePocketButton(p)) g.snap.bagPocket = p;
            };
            const auto liftPlay = [&](int n) { for (int i = 0; i < n; i++) { g.Step(false); game(); } };
            liftPlay(4); s_stubMs += 500;
            press(g, ax, ay); game(); liftPlay(3);     // the list's tap comes with the lift
            Check(g.menu.Busy() && g.menu.WantPocket() == 1, "the first tap opens the next pocket");
            liftPlay(2);
            if (twice)
            {
                Check(g.menu.Busy(), "the first pocket still opens");
                press(g, ax, ay); game(); liftPlay(3);
            }
            for (int i = 0; i < 300 && (g.menu.Busy() || g.snap.bagPocket != (twice ? 2 : 1)); i++) liftPlay(1);
            Check(g.snap.bagPocket == (twice ? 2 : 1) && !g.menu.Busy(),
                  std::string("the game ends on pocket ") + (twice ? "2" : "1") + ", got " + std::to_string(g.snap.bagPocket));
        }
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
                    // The corner panel is up with the game's own page: the tap is on that panel, so the game gets it and we press nothing.
                    Check(s_hidden, "no panel: the game sees no tap");
                    s_panel = PanelMode::Panel;
                    for (int i = 0; i < 30; i++) g.Step(false);
                    Check(!s_hidden, "corner panel on the game's own page: the game gets the tap");
                    g.Tap(60.f, 200.f);
                    Check(!s_hidden && s_sent.empty(), "and we press nothing");
                    s_panel = PanelMode::Off;
                    for (int i = 0; i < 30; i++) g.Step(false);
                }
}
#endif

#ifdef STYLED
// EARLY   Fight's move list is drawn before the game's own is up (0.9 s on the Thor). Whatever is pressed or tapped
//         and whenever: the move that goes is the one drawn as chosen when A went down (the one tapped), or none.
// PLACES  Current look: a tap where no move and no Bag is drawn does nothing, nor the second tap of a double tap on FIGHT.
static const u16 MovesA[4] = { 10, 424, 24, 122 }, MovesB[4] = { 33, 45, 52, 98 };
static u32 s_seed = 1;
static int Rand(int n) { s_seed = s_seed * 1103515245u + 12345u; return (int)((s_seed >> 16) % (u32)n); }

struct Fight
{
    BattleMenu menu;
    BattleSnapshot now, snap;           // the game, and what the plugin read of it (every second frame)
    int lag = 18, slide = 30;           // Fight's tap to no menu, to the game's list
    int runOn = 6;                      // the action still runs this long after the game's command menu went
    BattlePower offer = BattlePower::None;
    int offerAfter = 20;                // the list up to its button seen
    bool flash = false;                 // doubles: without a menu the first Pokemon's moves are read
    bool each = false;                  // read every frame
    int blinkAt = 0, blink = 0;         // the game's list goes for so many frames, that long after it came
    int frame = 0, run = 0, goneAt = -1, listAt = -1, backAt = -1, zAt = -1, listFrames = 0;
    u8 gameRow = 0;
    std::vector<std::string> sent;      // moves that went, "mega+", "z+" before one whose button was tapped
    std::vector<std::string> actions;   // every action the menu started, in order
    std::string power;
    u16 mine[4];
    static void Rows(BattleSnapshot &s, const u16 moves[4], int count, unsigned empty)
    {
        const u8 type[4] = { 0, 9, 1, 7 }, effect[4] = { 1, 1, 2, 0 };
        u16 ids[4] = {};
        u8 pp[4] = {}, most[4] = { 35, 15, 30, 30 };
        for (int i = 0; i < 4; i++) { ids[i] = i < count ? moves[i] : 0; pp[i] = (empty >> i) & 1 ? 0 : most[i]; }
        s.moveCount = BuildMoveRows(s.moves, ids, pp, most, type, effect, 4);
        for (int i = 0; i < s.moveCount; i++) { s.moves[i].name = "Move " + std::to_string(ids[i]); s.moves[i].category = 1; s.moves[i].target = 0; }
    }
    int count = 4; unsigned empty = 0;
    Fight(UiStyle style, BattleLayout layout = BattleLayout::Bar, bool fast = false, const u16 *moves = MovesA, int n = 4, unsigned none = 0)
    {
        count = n; empty = none;
        for (int i = 0; i < 4; i++) mine[i] = moves[i];
        now.inBattle = true; now.kind = BattleKind::Wild; now.battleType = 0; now.uiStyle = style; now.nowMs = 1000; now.fastInput = fast;
        now.partyCount = 1; now.party[0].hp = now.party[0].maxHp = 50;
        Rows(now, mine, count, empty);
        now.menu = GameMenu::Command;
        s_drawStyled = style != UiStyle::Current;
        menu.SetLayout(layout);
        snap = now;
    }
    bool List(void) const { return menu.Visible() && menu.ViewPage() == BattlePage::Moves; }
    u16 Drawn(void) const { return List() && menu.Cursor() < snap.moveCount ? snap.moves[menu.Cursor()].move : 0; }
    void Frame(u32 keys, bool touch = false)
    {
        frame++;
        now.nowMs += 16; s_stubMs += 16;
        if (frame == goneAt) { now.menu = GameMenu::None; if (flash) Rows(now, MovesB, 4, 0); }
        if (frame == listAt) { now.menu = GameMenu::Moves; now.gameCursor = gameRow; listFrames = 0; Rows(now, mine, count, empty); }
        if (now.menu == GameMenu::Moves && blink > 0 && listFrames == blinkAt && run == 0 && goneAt < frame)
        {
            now.menu = GameMenu::None; listAt = frame + blink; blink = 0;
        }
        if (frame == backAt) { now.menu = GameMenu::Command; }
        if (frame == zAt) now.zSlots = 0xF;
        now.power = now.menu == GameMenu::Moves && ++listFrames > offerAfter ? offer : BattlePower::None;
        if (run > 0 && --run == 0) now.powerStepSucceeded = true;
        if (each || frame % 2 == 0) snap = now;
        snap.nowMs = now.nowMs;
        snap.actionRunning = run > 0;
        snap.powerStepSucceeded = now.powerStepSucceeded;
        if (touch) keys |= BattleTapKeys(true, menu.Page(), menu.Layout() == BattleLayout::Bar, menu.DescriptionOpen(), menu.Area(), menu, snap);
        const BattleMenuOutput out = menu.Update(snap, keys);
        if (out.tap != nullptr)
        {
            const bool z = std::string(out.tap) == "battle_moves.z_power";
            power = z ? "z+" : "mega+"; run = 18; now.powerStepSucceeded = false;
            if (z) zAt = frame + 30;
        }
        if (out.action != nullptr) actions.push_back(out.action);
        if (out.action == nullptr || run > 0) return;
        const std::string a = out.action;
        if (a == "battle-fight") { goneAt = frame + lag; listAt = goneAt + slide; run = lag + runOn; }
        else if (a == "battle-moves-back") { run = 20; backAt = frame + 15; }
        else if (a.find("battle-") == 0 && a.find("move") != std::string::npos)
        {
            const int row = a.back() - '1';
            if (now.menu != GameMenu::Moves) return;        // the action asks for the list itself (its needs), and gives up
            Check(row >= 0 && row < now.moveCount, a + " goes to a list with that row");
            sent.push_back(power + std::to_string(now.moves[row].move));
            run = 20; goneAt = frame + 10; power.clear(); now.zSlots = 0;
        }
    }
    void Wait(int n, bool touch = false) { for (int i = 0; i < n; i++) Frame(0, touch); }
    void Tap(float x, float y) { s_fx = x; s_fy = y; s_touch = true; Frame(0, true); Frame(0, true); s_touch = false; Frame(0, true); }
    std::string Sent(void) const { std::string all; for (const std::string &s : sent) all += (all.empty() ? "" : " ") + s; return all; }
    void Turn(void) { sent.clear(); now.menu = GameMenu::None; goneAt = listAt = -1; Wait(120); now.menu = GameMenu::Command; Wait(60); }
    void Over(void)
    {
        const BattleSnapshot keep = now;
        now = BattleSnapshot(); now.nowMs = keep.nowMs; now.uiStyle = keep.uiStyle; now.menu = GameMenu::None; goneAt = listAt = -1; Wait(60);
        const u32 ms = now.nowMs; now = keep; now.nowMs = ms; now.menu = GameMenu::Command; sent.clear(); Wait(60);
    }
};
static const UiStyle Looks[3] = { UiStyle::AlolaEdge, UiStyle::Honeycomb, UiStyle::Current };
static const float Pills[4][2] = { { 320, 172 }, { 360, 198 }, { 320, 224 }, { 280, 198 } };      // up, right, down, left

static void Expect(const Fight &f, const std::string &want, const std::string &what)
{
    Check(f.Sent() == want, what + ": sent \"" + f.Sent() + "\", not \"" + want + "\"");
}

static void Early(void)
{
    UI::Record::BlockForTest().hostFlags = UI::Record::HostDraws | UI::Record::HostTouchSpansPicture | UI::Record::HostSlices;
    Size(BattleSize::Medium);
    for (UiStyle look : Looks)
        for (int fast = 0; fast < 2; fast++)
            for (int fps : { 60, 30, 20 })
                for (int ms : { 50, 130, 250, 500, 900, 1500 })
                {
                    // The same presses by the clock; the game's menus take the same time too.
                    const auto frames = [&](int t) { return std::max(1, t * fps / 1000); };
                    s_what = std::string("early, ") + UiStyleName(look) + (fast ? ", fast_input, " : ", ") + std::to_string(fps) + " fps, "
                             + std::to_string(ms) + " ms";
                    const auto fresh = [&](BattlePower offer = BattlePower::None, unsigned empty = 0) {
                        Fight f(look, BattleLayout::Bar, fast != 0, MovesA, 4, empty);
                        f.lag = frames(300); f.slide = frames(500); f.offer = offer; f.offerAfter = frames(330);
                        f.Wait(60);
                        return f;
                    };
                    const u32 second = look == UiStyle::Current ? BattleKeys::DRight : BattleKeys::DDown;
                    const int gap = frames(ms);
                    {
                        Fight f = fresh();
                        f.Frame(BattleKeys::A); f.Wait(gap); f.Frame(second); f.Wait(gap); f.Frame(BattleKeys::A); f.Wait(200);
                        Expect(f, "424", "Fight, to the second move, A");
                        // The next turn it opens there, in the next battle on the first again: as drawn either way.
                        f.Turn();
                        f.Frame(BattleKeys::A); f.Wait(gap);
                        Check(f.Drawn() == 424, "next turn it is drawn on the move used last");
                        f.Frame(BattleKeys::A); f.Wait(200);
                        Expect(f, "424", "next turn, A, A");
                        f.Turn(); f.gameRow = 1;
                        f.Over(); f.gameRow = 0;
                        f.Frame(BattleKeys::A); f.Wait(gap);
                        Check(f.Drawn() == 10, "next battle it is drawn on the first");
                        f.Frame(BattleKeys::A); f.Wait(200);
                        Expect(f, "10", "next battle, A, A");
                    }
                    {
                        Fight f = fresh(); f.gameRow = 2;       // the game's list opens somewhere else: ours stays where it was drawn
                        f.Frame(BattleKeys::A); f.Wait(gap);
                        const u16 drawn = f.Drawn();
                        f.Frame(BattleKeys::A); f.Wait(200);
                        Expect(f, std::to_string(drawn), "the game's cursor is on another move");
                    }
                    {
                        Fight f = fresh();
                        f.Frame(BattleKeys::A); f.Wait(gap); f.Frame(BattleKeys::A); f.Frame(BattleKeys::B); f.Wait(200);
                        Check(f.sent.empty() || ms >= 900, "A, B at once takes it back while the list is only drawn");
                        if (f.sent.empty())
                        {
                            Check(f.menu.Page() == BattlePage::Command, "and goes back to the commands");
                            f.Frame(BattleKeys::A); f.Wait(gap); f.Frame(second); f.Wait(2); f.Frame(BattleKeys::A); f.Wait(200);
                            Expect(f, "424", "Fight again after B");
                        }
                    }
                    if (ms <= 130)      // all of it before the game's list is up: B goes back, whatever is pressed after it
                        for (u32 then : { second, (u32)BattleKeys::R, 0u })
                        {
                            Fight f = fresh();
                            f.Frame(BattleKeys::A); f.Wait(gap); f.Frame(BattleKeys::B); f.Wait(gap);
                            if (then != 0) { f.Frame(then); f.Wait(gap); }
                            f.Frame(BattleKeys::A); f.Wait(200);
                            Expect(f, "", "Fight, B, another key, A");
                            Check(f.menu.Page() == BattlePage::Command, "and it is back at the commands");
                        }
                    {
                        Fight f = fresh(BattlePower::None, 1u << 1);        // the second has no PP left
                        f.Frame(BattleKeys::A); f.Wait(gap); f.Frame(second); f.Wait(gap); f.Frame(BattleKeys::A); f.Wait(200);
                        Expect(f, "", "a move without PP");
                        Check(f.menu.Note().find("no PP") != std::string::npos && f.Drawn() == 424, "says why, and stays on it");
                    }
                    for (BattlePower offer : { BattlePower::Mega, BattlePower::Burst, BattlePower::Z })
                    {
                        const std::string with = offer == BattlePower::Z ? "z+" : "mega+";
                        Fight f = fresh(offer);
                        f.Frame(BattleKeys::A); f.Wait(gap); f.Frame(BattleKeys::R); f.Wait(gap); f.Frame(second); f.Wait(gap); f.Frame(BattleKeys::A);
                        f.Wait(300);
                        Expect(f, with + "424", "R, second move, A");
                        Fight g = fresh(offer);
                        g.Frame(BattleKeys::A); g.Wait(gap); g.Frame(second); g.Wait(gap); g.Frame(BattleKeys::R); g.Wait(gap); g.Frame(BattleKeys::R);
                        g.Wait(gap); g.Frame(BattleKeys::A); g.Wait(300);
                        if (ms <= 130) Expect(g, "424", "R twice is off again");
                    }
                    if (ms <= 250)
                    {
                        Fight f = fresh();      // nothing to turn on: not without a word
                        f.Frame(BattleKeys::A); f.Wait(gap); f.Frame(BattleKeys::R); f.Wait(1); f.Frame(BattleKeys::A); f.Wait(200);
                        Expect(f, "", "R with no button, A");
                        Check(!f.menu.Note().empty() && f.menu.PowerSelected() == BattlePower::None, "says the button isn't there");
                        f.Frame(BattleKeys::A); f.Wait(60);
                        Expect(f, "10", "and the next A goes");
                        Fight r = fresh();
                        r.Frame(BattleKeys::A); r.Wait(gap); r.Frame(BattleKeys::R); r.Wait(200);
                        Check(r.menu.Note().empty(), "R alone with no button says nothing");
                    }
                    {
                        Fight f = fresh(); f.flash = true;      // doubles: for a moment another Pokemon's moves are drawn
                        f.Frame(BattleKeys::A); f.Wait(gap);
                        const u16 drawn = f.Drawn();
                        f.Frame(BattleKeys::A); f.Wait(200);
                        Check(f.sent.empty() || f.Sent() == std::to_string(drawn), "another's moves drawn: sent " + f.Sent() + ", drawn " + std::to_string(drawn));
                    }
                    if (look == UiStyle::Current)
                        for (int d = 0; d < 4; d++)
                        {
                            Fight f = fresh();
                            f.Frame(BattleKeys::A, true); f.Wait(gap, true); f.Tap(Pills[d][0], Pills[d][1]); f.Wait(200, true);
                            Expect(f, std::to_string(MovesA[d]), "Fight, a tap on move " + std::to_string(d + 1));
                        }
                }
    // Anything, in any order. The keys alone: the move sent is the last one an A was pressed on.
    for (int n = 0; n < 9000; n++)
    {
        s_seed = (u32)n * 7919u + 17u;
        const UiStyle look = Looks[n % 3];
        const BattleLayout layout = Rand(4) == 0 ? (Rand(2) ? BattleLayout::Classic : BattleLayout::Rail) : BattleLayout::Bar;
        const bool touch = look == UiStyle::Current && layout == BattleLayout::Bar && Rand(2);
        Fight f(look, layout, Rand(3) == 0, MovesA, 1 + Rand(4), Rand(3) == 0 ? (unsigned)Rand(16) : 0u);
        s_what = "any keys, " + std::to_string(n) + ", " + UiStyleName(look);
        f.each = Rand(2) != 0;
        f.lag = 4 + Rand(20); f.slide = Rand(40); f.runOn = Rand(20); f.gameRow = (u8)Rand(f.count); f.flash = Rand(4) == 0;
        f.offer = Rand(2) ? BattlePower::None : Rand(2) ? BattlePower::Mega : BattlePower::Z; f.offerAfter = Rand(40);
        if (Rand(3) == 0) { f.blinkAt = 1 + Rand(20); f.blink = 1 + Rand(50); }
        f.Wait(1 + Rand(60), touch);
        std::vector<u16> could;         // the moves an A or a tap was for since the last Fight
        bool chip = false;              // Mega / Z was drawn as on at that A
        int next = 1, finger = 0;
        const int hurry = 2 + Rand(30);
        for (int i = 0; i < 700 && f.sent.empty(); i++)
        {
            u32 keys = 0;
            if (--next <= 0)
            {
                next = 1 + Rand(hurry);
                const u32 all[] = { BattleKeys::A, BattleKeys::A, BattleKeys::A, BattleKeys::DDown, BattleKeys::DUp, BattleKeys::DLeft,
                                    BattleKeys::DRight, BattleKeys::B, BattleKeys::R, BattleKeys::L };
                keys = all[Rand(10)];
                if (Rand(12) == 0) keys |= all[Rand(10)];
                if (touch && Rand(3) == 0 && finger == 0)
                {
                    keys = 0; finger = 3;
                    const int d = Rand(4);
                    s_fx = Pills[d][0]; s_fy = Pills[d][1];
                    if (f.List() && d < f.snap.moveCount) could.push_back(f.snap.moves[d].move);
                }
            }
            s_touch = finger > 0 && --finger > 0;
            if (!f.List()) { if (f.menu.Page() == BattlePage::Command) could.clear(); }     // hidden: the list may come back with its choice
            else if (keys & BattleKeys::A)
            {
                if (!touch) could.clear();
                could.push_back(f.Drawn());
                chip = f.menu.PowerSelected() != BattlePower::None;
            }
            f.Frame(keys, touch);
        }
        s_touch = false;
        for (int i = 0; i < 4; i++) f.Frame(0, touch);
        if (f.sent.empty()) continue;
        bool ok = false;
        const std::string id = f.sent[0].substr(f.sent[0].find('+') == std::string::npos ? 0 : f.sent[0].find('+') + 1);
        std::string pressed;
        for (u16 c : could) { ok = ok || std::to_string(c) == id; pressed += " " + std::to_string(c); }
        Check(ok, "sent " + f.sent[0] + ", A was on" + pressed);
        if (!touch && chip) Check(f.sent[0] != id, "Mega or Z was drawn as on, and " + f.sent[0] + " went");
    }
}

static void Places(void)
{
    UI::Record::BlockForTest().hostFlags = UI::Record::HostDraws | UI::Record::HostTouchSpansPicture | UI::Record::HostSlices;
    for (BattleSize size : { BattleSize::Medium, BattleSize::Small })
        for (int count = 1; count <= 4; count++)
            for (int at = 0; at < count; at++)
                for (int d = 0; d < 4; d++)
                {
                    s_what = "places, " + std::to_string(count) + " moves, on " + std::to_string(at + 1) + ", a tap at " + std::to_string(d + 1);
                    Size(size);
                    Fight f(UiStyle::Current, BattleLayout::Bar, false, MovesA, count);
                    f.gameRow = (u8)at; f.now.gameCursor = (u8)at; f.now.menu = GameMenu::Moves;
                    f.Wait(60, true);
                    const UI::Rect area = f.menu.Area();
                    const float px = ScalePivotX(area, false), py = area.y + area.h / 2 < 120 ? (float)area.y : (float)area.Bottom();
                    f.Tap(px + (Pills[d][0] - px) * BattleScale(), py + (Pills[d][1] - py) * BattleScale());
                    f.Wait(60, true);
                    Expect(f, d < count ? std::to_string(MovesA[d]) : "", "it");
                }
    Size(BattleSize::Medium);
    for (int kind = 0; kind < 2; kind++)
    {
        s_what = "places, no Bag";
        Fight f(UiStyle::Current);
        f.now.kind = kind ? BattleKind::Royal : BattleKind::Trainer; f.now.battleType = 2;
        f.Wait(60, true);
        f.Tap(365, 207); f.Wait(6, true);
        Check(!f.menu.Peeking() && f.menu.Page() == BattlePage::Command, "a tap at the Bag's empty place does not open the moves");
        f.Tap(326, 180); f.Wait(6, true);
        Check(f.menu.Peeking(), "a tap on FIGHT does");
    }
    for (int gap : { 6, 20 })
    {
        // A double tap on FIGHT: its plate's middle is on the second move, drawn (and tapped) before the game's list is up.
        // The plates are held for 0.3 s after a tap that turned the page (16 ms a frame; a tap is 3 frames): the second
        // tap, 9 frames (0.144 s) after the first, is for nothing; one 23 frames (0.368 s) later is a tap on that move.
        s_what = "places, FIGHT then a tap " + std::to_string(gap) + " frames later";
        Fight f(UiStyle::Current);
        f.Wait(60, true);
        const UI::Rect fight = BattleChoicePlate(false, 0);
        const float x = fight.x + fight.w / 2.f, y = fight.y + fight.h / 2.f;
        Check(BattleChoiceAt(true, x, y) == 1, "the middle of FIGHT is on the second move");
        f.Tap(x, y);
        f.Wait(gap, true);
        Check(f.menu.ViewPage() == BattlePage::Moves && !f.actions.empty() && f.actions[0] == "battle-fight", "FIGHT went");
        f.Tap(x, y);
        f.Wait(200, true);
        Expect(f, gap < 10 ? "" : "424", gap < 10 ? "the second tap of a double tap" : "a tap after the double-tap time");
    }
    {
        // The A that follows a tap is for what was tapped: not when the direction didn't get there.
        s_what = "places, a tap while the menu can't take it";
        Fight f(UiStyle::Current);
        f.now.menu = GameMenu::Moves; f.Wait(60, true);
        f.run = 2;
        f.Tap(Pills[1][0], Pills[1][1]); f.Wait(60, true);
        Check(f.sent.empty() || f.Sent() == "424", "sent " + f.Sent());
    }
}

// PLATES  Classic look (Current, bar): the plates are wide, so a tap is for the plate it lands on, by the rectangles they are
//         drawn with, not for the nearest direction from the cross's centre. At every Battle Size, on the commands and on the
//         moves: just inside a plate's ends, edges and corners it is that plate; just outside, in the empty corners between
//         plates, on the centre and on the "L Info" hint it is nothing.
//         Where the plates are drawn is read back from the recording: each plate's pill (the gradient after its group tag),
//         the command names and the move names must lie where the table below has them.
//         The picture shapes (the 3DS's own, 16:9, 21:9, set as Widescreen.cpp SetWidescreenAspect sets them): the same spots
//         as a finger gives them, in 3DS touch px through the real TouchToLayer (Cursor.cpp). A tap is for the plate under
//         the layer point that finger maps to.
// The plates as BattleMenuDraw.cpp draws them (CmdGeo, MoveGeo, PillRect), in layer px before Battle Size's scale: up, right,
// down, left; [0] Medium, Small and Extra Small (those scaled toward the corner), [1] Minimal.
static const UI::Rect MovePlates[2][4] = { { { 284, 160, 72, 24 }, { 322, 186, 72, 24 }, { 284, 212, 72, 24 }, { 246, 186, 72, 24 } },
                                           { { 296, 185, 64, 16 }, { 330, 203, 64, 16 }, { 296, 221, 64, 16 }, { 262, 203, 64, 16 } } };
static const UI::Rect CommandPlates[2][4] = { { { 293, 177, 66, 19 }, { 328, 198, 66, 19 }, { 293, 219, 66, 19 }, { 258, 198, 66, 19 } },
                                              { { 359, 177, 22, 19 }, { 372, 198, 22, 19 }, { 359, 219, 22, 19 }, { 346, 198, 22, 19 } } };
static const char *const CommandSent[4] = { "battle-fight", "battle-bag", "battle-flee", "battle-pokemon" };     // up, right, down, left

static int OnPlate(const UI::Rect (&plate)[4], float x, float y)
{
    for (int d = 0; d < 4; d++)
        if (x >= plate[d].x && x < plate[d].x + plate[d].w && y >= plate[d].y && y < plate[d].y + plate[d].h) return d;
    return -1;
}

static void Plates(void)
{
    UI::Record::BlockForTest().hostFlags = UI::Record::HostDraws | UI::Record::HostTouchSpansPicture | UI::Record::HostSlices;
    static const BattleSize All[4] = { BattleSize::Medium, BattleSize::Small, BattleSize::ExtraSmall, BattleSize::Minimal };
    static const float Shapes[3] = { 0.f, 16.f / 9.f, 21.f / 9.f };        // 0: widescreen off, the 3DS's 5:3
    static const char *const Names[4] = { "up", "right", "down", "left" };
    for (BattleSize size : All)
        for (int moves = 0; moves < 2; moves++)
            for (int power = 0; power < 1 + moves; power++)      // the moves with Mega offered: "L Info" sits left of R
            {
                const std::string where = std::string(moves ? "moves" : "commands") + (power ? " with Mega" : "") + ", "
                                          + BattleSizeName(size);
                s_what = "plates, " + where;
                Size(size);
                const bool minimal = size == BattleSize::Minimal;
                const UI::Rect (&plate)[4] = moves ? MovePlates[minimal] : CommandPlates[minimal];
                for (int d = 0; d < 4; d++)
                {
                    const UI::Rect r = BattleChoicePlate(moves != 0, d);
                    Check(r.x == plate[d].x && r.y == plate[d].y && r.w == plate[d].w && r.h == plate[d].h,
                          "plate " + std::to_string(d) + " is tapped at " + std::to_string(r.x) + "," + std::to_string(r.y) + " "
                          + std::to_string(r.w) + "x" + std::to_string(r.h));
                }
                Fight base(UiStyle::Current);
                if (moves) base.now.menu = GameMenu::Moves;
                if (power) { base.offer = BattlePower::Mega; base.offerAfter = 4; }
                base.Wait(60, true);
                Check(base.menu.Visible() && base.menu.ViewPage() == (moves ? BattlePage::Moves : BattlePage::Command), "the page is up");
                if (power) Check(base.snap.power == BattlePower::Mega, "Mega is offered");
                std::vector<Op> pills;
                const std::vector<Op> ops = Draw(base.menu, base.snap, &pills);      // and its prompts, as the screen keeps them
                const UI::Rect area = base.menu.Area();
                const float px = ScalePivotX(area, false), py = area.y + area.h / 2 < 120 ? (float)area.y : (float)area.Bottom();
                const float k = BattleScale();
                // Each plate's pill as drawn, back in layer px before the scale: group 30 + direction on the commands,
                // 40 + place on the moves (DrawModernCommand, DrawModernMoves).
                for (int d = 0; d < 4; d++)
                {
                    const Op *pill = Find(pills, std::to_string((moves ? 40 : 30) + d));
                    Check(pill != nullptr, std::string("the ") + Names[d] + " plate is drawn");
                    if (pill == nullptr) continue;
                    const float x = px + (pill->x - px) / k, y = py + (pill->y - py) / k, w = pill->w / k, h = pill->h / k;
                    Check(std::fabs(x - plate[d].x) < 0.6f && std::fabs(y - plate[d].y) < 0.6f && std::fabs(w - plate[d].w) < 0.6f
                          && std::fabs(h - plate[d].h) < 0.6f,
                          std::string("the ") + Names[d] + " plate is drawn at " + std::to_string(x) + "," + std::to_string(y) + " "
                          + std::to_string(w) + "x" + std::to_string(h));
                }
                // The command names on their plates (Minimal draws icons only: the pills above), the move names on theirs.
                if (!moves && !minimal)
                {
                    static const int dirOf[4] = { 0, 1, 3, 2 };     // Fight up, Bag right, Pokemon left, Run down
                    for (int c = 0; c < 4; c++)
                    {
                        const std::string name = CommandLabel((BattleCommand)c);
                        const Op *o = Find(ops, name);
                        Check(o != nullptr, name + " is drawn");
                        if (o == nullptr) continue;
                        const float cx = px + (o->x + o->w / 2.f - px) / k, cy = py + (o->y + o->h / 2.f - py) / k;
                        Check(OnPlate(plate, cx, cy) == dirOf[c], name + " is drawn on the " + Names[dirOf[c]] + " plate");
                    }
                }
                if (moves)
                    for (int d = 0; d < 4; d++)
                    {
                        const Op *o = Find(ops, base.snap.moves[d].name);
                        Check(o != nullptr, base.snap.moves[d].name + " is drawn");
                        if (o == nullptr) continue;
                        const float cx = px + (o->x + o->w / 2.f - px) / k, cy = py + (o->y + o->h / 2.f - py) / k;
                        Check(OnPlate(plate, cx, cy) == d, base.snap.moves[d].name + " is drawn on plate " + std::to_string(d));
                    }
                struct Spot { float x, y; std::string what; int want; };      // want: the plate it is meant on, -1 none
                std::vector<Spot> spots;
                for (int d = 0; d < 4; d++)
                {
                    const UI::Rect &r = plate[d];
                    const float l = (float)r.x, t = (float)r.y, rt = (float)(r.x + r.w), b = (float)(r.y + r.h);
                    const float cx = r.x + r.w / 2.f, cy = r.y + r.h / 2.f;
                    const std::string n = std::string(Names[d]) + " plate's ";
                    const Spot in[] = { { l + 1, cy, n + "left end", d }, { rt - 1, cy, n + "right end", d },
                                        { cx, t + 1, n + "top edge", d }, { cx, b - 1, n + "bottom edge", d },
                                        { l + 1, t + 1, n + "top left corner", d }, { rt - 1, t + 1, n + "top right corner", d },
                                        { l + 1, b - 1, n + "bottom left corner", d }, { rt - 1, b - 1, n + "bottom right corner", d } };
                    const Spot out[] = { { l - 1, cy, "left of the " + n + "left end", -1 }, { rt + 1, cy, "right of the " + n + "right end", -1 },
                                         { cx, t - 1, "above the " + n + "top edge", -1 }, { cx, b + 1, "below the " + n + "bottom edge", -1 },
                                         { l - 1, t - 1, "outside the " + n + "top left corner", -1 },
                                         { rt + 1, t - 1, "outside the " + n + "top right corner", -1 },
                                         { l - 1, b + 1, "outside the " + n + "bottom left corner", -1 },
                                         { rt + 1, b + 1, "outside the " + n + "bottom right corner", -1 } };
                    if (!power)
                    {
                        for (const Spot &sp : in) spots.push_back(sp);
                        for (const Spot &sp : out) spots.push_back(sp);
                    }
                }
                // The empty corners between the plates (on the moves the lower left one is the Back button), and the centre.
                const UI::Rect &u = plate[0], &rg = plate[1], &dn = plate[2], &lf = plate[3];
                if (!power)
                {
                    spots.push_back({ (lf.x + u.x) / 2.f, (u.y + lf.y) / 2.f, "the empty corner up left", -1 });
                    spots.push_back({ (u.x + u.w + rg.x + rg.w) / 2.f, (u.y + rg.y) / 2.f, "the empty corner up right", -1 });
                    spots.push_back({ (lf.x + dn.x) / 2.f, (lf.y + lf.h + dn.y + dn.h) / 2.f, "the empty corner down left", -1 });
                    spots.push_back({ (dn.x + dn.w + rg.x + rg.w) / 2.f, (rg.y + rg.h + dn.y + dn.h) / 2.f, "the empty corner down right", -1 });
                    spots.push_back({ (float)(lf.x + lf.w + rg.x) / 2.f, (float)(u.y + u.h + dn.y) / 2.f, "the centre", -1 });
                }
                for (Spot &sp : spots)
                {
                    Check(OnPlate(plate, sp.x, sp.y) == sp.want, sp.what + " is where the test means it (the test's own spot)");
                    sp.x = px + (sp.x - px) * k;        // where it is on the picture
                    sp.y = py + (sp.y - py) * k;
                }
                // "L Info" over the moves: a hint, not a button (drawn right-aligned in its box). Read where it is drawn.
                if (moves)
                {
                    const Op *info = nullptr;
                    for (const Op &o : ops) if (o.s.find("Info") != std::string::npos) info = &o;
                    Check(info != nullptr, "\"L Info\" is drawn");
                    if (info != nullptr)
                        for (float in : { 3.f, 12.f })
                            spots.push_back({ info->x + info->w - in * k, info->y + info->h / 2.f, "\"L Info\", " + std::to_string((int)in) + " px from its end", -1 });
                }
                // The tap at layer point (x, y) went to plate `want` (-1: nothing).
                const auto expect = [&](const Fight &f, int want, const std::string &at) {
                    if (moves)
                        Expect(f, want >= 0 ? std::to_string(MovesA[want]) : "", at);
                    else
                    {
                        const std::string got = f.actions.empty() ? "nothing" : f.actions[0];
                        const std::string should = want >= 0 ? CommandSent[want] : "nothing";
                        Check(got == should, at + " started " + got + ", not " + should);
                    }
                };
                // On the layer itself, to the fraction of a px.
                for (const Spot &sp : spots)
                {
                    Fight f = base;
                    f.Tap(sp.x, sp.y);
                    f.Wait(60, true);
                    const float lx = px + (sp.x - px) / k, ly = py + (sp.y - py) / k;
                    expect(f, OnPlate(plate, lx, ly), "a tap at " + sp.what + " (" + std::to_string((int)lx) + "," + std::to_string((int)ly) + ")");
                }
                // By a finger on each picture shape: whole 3DS touch px through the real TouchToLayer.
                for (float shape : Shapes)
                {
                    RealTouch::s_aspect = shape;
                    UI::Design::SetPictureAspect(shape);
                    s_rawTouch = true;
                    const std::string on = ", picture " + (shape == 0.f ? std::string("5:3") : std::to_string(shape));
                    // A layer point as the mapping gives it, back in layer px before Battle Size's scale.
                    const auto layer = [&](u32 tx, u32 ty, float &mx, float &my) {
                        float lx = 0.f, ly = 0.f;
                        RealTouch::TouchToLayer(tx, ty, lx, ly);
                        mx = px + (lx - px) / k;
                        my = py + (ly - py) / k;
                    };
                    for (const Spot &sp : spots)
                    {
                        // The touch px under the spot (TouchToLayer backwards), rounded either way: one that is still on the
                        // side of the edge the spot is for. Every spot inside a plate has one; one between two plates closer
                        // than a touch px may not.
                        const float squeeze = RealTouch::WidescreenSqueeze();
                        const float fx = ((sp.x - 200.f) / squeeze + 200.f) * 320.f / 400.f, fy = sp.y;
                        u32 tx = (u32)std::lround(fx), ty = (u32)std::lround(fy);
                        bool reached = false;
                        for (int c = 0; c < 4 && !reached; c++)
                        {
                            const u32 cx = (u32)(c & 1 ? std::ceil(fx) : std::floor(fx)), cy = (u32)(c & 2 ? std::ceil(fy) : std::floor(fy));
                            float mx, my;
                            layer(cx, cy, mx, my);
                            if (OnPlate(plate, mx, my) == sp.want) { tx = cx; ty = cy; reached = true; }
                        }
                        Check(reached || sp.want < 0, sp.what + on + ": a finger can tap it");
                        float mx, my;
                        layer(tx, ty, mx, my);
                        Fight f = base;
                        s_touchX = tx; s_touchY = ty;
                        f.Tap(0.f, 0.f);        // s_fx / s_fy go unread: the finger is s_touchX / s_touchY
                        f.Wait(60, true);
                        expect(f, OnPlate(plate, mx, my), "a finger at " + sp.what + on + " (touch " + std::to_string(tx) + "," + std::to_string(ty)
                               + ", layer " + std::to_string((int)mx) + "," + std::to_string((int)my) + ")");
                    }
                    s_rawTouch = false;
                    s_touchX = s_touchY = 0;
                }
                RealTouch::s_aspect = 0.f;
                UI::Design::SetPictureAspect(0.f);
            }
    UI::Design::SetPictureAspect(16.f / 9.f);
    Size(BattleSize::Medium);
}
#endif

// UNDER  The Bag and Pokemon pages and the plates (PlateUnderPage): Bar's pages are docks on the right, so the player's plate
//        (bottom left, BattleScreen's PlateArea 0) stays; Classic's and Rail's are the whole screen, and the player's plate lay
//        over the Bag's hint row (Thor, 25 Dec). Each page as drawn: a plate stays only where the page draws nothing.
static void Under(void)
{
    UI::Record::BlockForTest().hostFlags = UI::Record::HostDraws | UI::Record::HostTouchSpansPicture;
    Size(BattleSize::Medium);
    const UI::Rect own = { 8, 152, 188, 82 };
    for (BattleLayout layout : { BattleLayout::Classic, BattleLayout::Bar, BattleLayout::Rail })
        for (GameMenu at : { GameMenu::Bag, GameMenu::Pokemon })
        {
            s_what = std::string("under, layout ") + std::to_string((int)layout) + (at == GameMenu::Bag ? ", Bag" : ", Pokemon");
            Game g;
            g.menu.SetLayout(layout);
            g.snap.inBattle = true;
#ifdef STYLED
            g.snap.uiStyle = UiStyle::Current;
            g.snap.nowMs = 1000;
            s_drawStyled = false;
#endif
            g.snap.menu = at;
            g.snap.partyCount = 3;
            const char *const names[3] = { "Mon A", "Mon B", "Mon C" };
            for (int i = 0; i < 3; i++) { g.snap.party[i].name = names[i]; g.snap.party[i].hp = 30; g.snap.party[i].maxHp = 50; }
            g.snap.bagItemCount = 1;
            g.snap.bagItems[0].id = 17;
            g.snap.bagItems[0].count = 3;
            g.snap.bagItems[0].name = "Potion";
            g.Wait(30);
            Check(g.menu.Page() == (at == GameMenu::Bag ? BattlePage::Bag : BattlePage::Party), "the page is up");
            int drawn = 0;
            for (const Op &o : Draw(g.menu, g.snap))
            {
                const float x = o.x + o.w / 2.f, y = o.y + o.h / 2.f;
                if (x >= own.x && x < own.x + own.w && y >= own.y && y < own.y + own.h) drawn++;
            }
            Check(PlateUnderPage(0, true, false, layout) == (drawn > 0),
                  "the player's plate " + std::string(PlateUnderPage(0, true, false, layout) ? "goes" : "stays") + ", the page draws " + std::to_string(drawn) + " there");
            Check(PlateUnderPage(0, true, false, layout) == (layout != BattleLayout::Bar), "Bar keeps it, Classic and Rail don't");
            for (int i = 0; i < 4; i++)
            {
                Check(!PlateUnderPage(i, false, false, layout), "no page: every plate stays");
                Check(!PlateUnderPage(i, true, true, layout), "the D / E panel: every plate stays");
            }
            Check(PlateUnderPage(1, true, false, layout) && PlateUnderPage(3, true, false, layout), "the foe's go");
        }
}

int main(int argc, char **argv)
{
    const struct { const char *name; void (*run)(void); } parts[] = {
#ifdef STYLED
        { "HELPER", Helper }, { "EARLY", Early }, { "PLACES", Places }, { "PLATES", Plates },
#endif
        { "WINDOW", Window }, { "DOUBLE", DoubleTaps }, { "UNDER", Under } };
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
