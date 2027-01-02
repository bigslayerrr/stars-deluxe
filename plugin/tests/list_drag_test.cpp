// Host test: lists of ours under a finger. The lines that take the touch are the shipped
// ones: ShopScreen.cpp whole, the others cut out of their screens (cut.py). The game behind them is a small model
// that holds the cursor where the real one does, goes round at the ends and answers a press some frames later.
// Every list goes through the same gestures. An argument runs one part: RULE BATTLE BAG DEX SHOP PARTY.
#include "Buttons.hpp"
#include "Cursor.hpp"
#include "Panel.hpp"
#include "Screens/BagRead.hpp"
#include "Screens/BagStyled.hpp"
#include "Screens/BattleHud.hpp"
#include "Screens/BattleMenu.hpp"
#include "Screens/BattlePanelStyled.hpp"
#include "Screens/BattleSwitchPrompt.hpp"
#include "Screens/DexStyled.hpp"
#include "Screens/Dialogue.hpp"
#include "Screens/PartyMenu.hpp"
#include "Screens/PartyStyled.hpp"
#include "Screens/PromptTaps.hpp"
#include "Settings.hpp"
#include "UI/Design.hpp"
#include "UI/Record.hpp"
#include "UI/ScreenBuffer.hpp"
#include "UI/Theme.hpp"
#include "Widescreen.hpp"
#if __has_include("Screens/ListDrag.hpp")
#define DRAG 1
#include "Screens/ListDrag.hpp"
#endif

#include <3ds.h>
#include <CTRPluginFramework.hpp>
#include <algorithm>
#include <cmath>
#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <deque>
#include <functional>
#include <map>
#include <random>
#include <string>
#include <vector>

namespace CTRPluginFramework
{
    enum Key : u32
    {
        A = KEY_A, B = KEY_B, Select = KEY_SELECT, Start = KEY_START, DPadRight = KEY_DRIGHT, DPadLeft = KEY_DLEFT,
        DPadUp = KEY_DUP, DPadDown = KEY_DDOWN, R = KEY_R, L = KEY_L, X = KEY_X, Y = KEY_Y,
    };
    namespace Utils
    {
        [[maybe_unused]] static std::string Format(const char *f, ...)
        {
            char s[512]; va_list a; va_start(a, f); std::vsnprintf(s, sizeof(s), f, a); va_end(a);
            return s;
        }
    }
}
using namespace OneScreen;
using CTRPluginFramework::Key;
using CTRPluginFramework::Mutex;
namespace Utils = CTRPluginFramework::Utils;
typedef std::vector<std::string> Log;

static int s_checks = 0, s_fail = 0;
static std::string s_what;
static void Check(bool ok, const std::string &what)
{
    s_checks++;
    if (ok) return;
    if (++s_fail <= 12) std::printf("FAIL %s: %s\n", s_what.c_str(), what.c_str());
}

static bool s_touch = false, s_modal = false;
static float s_fx = 0, s_fy = 0;
static std::vector<u32> s_sent;             // what ButtonsPress gave the game
namespace OneScreen
{
    bool CaptureRealTouch(u32 &x, u32 &y) { x = y = 0; return s_touch && !s_modal; }
    void TouchToLayer(u32, u32, float &x, float &y) { x = s_fx; y = s_fy; }
    void CursorHideTouch(u32, bool) {}
    bool InputModalBlocks(void) { return s_modal; }
    void ButtonsPress(u32 keys, u32) { s_sent.push_back(keys); }
    PanelMode GetPanelMode(void) { return PanelMode::Off; }
    static ShopText s_shop;
    static bool s_shopOn = false;
    bool ShopScreenText(ShopText &t) { t = s_shop; return s_shopOn; }
    void SetShopHidden(bool) {}
    bool FieldChoices(std::vector<std::string> &labels, int &) { labels.clear(); return false; }
    // ShopScreen.cpp's field question (FieldChoice.cpp): none is up in these lists.
    bool FieldChoiceNow(std::vector<std::string> &labels, int &, bool &, bool &, bool &) { labels.clear(); return false; }
    bool FieldChoiceDrawn(void) { return false; }
    bool DialogueDrawn(void) { return false; }
    void PressAnswer(AnswerTap::Press p)
    {
        if (p != AnswerTap::Press::None) ButtonsPress(p == AnswerTap::Press::A ? KEY_A : p == AnswerTap::Press::Up ? KEY_DUP : KEY_DDOWN, AnswerTap::PressFrames);
    }
    bool SellCounterText(std::string &, std::string &, std::string &) { return false; }
    bool SellMessage(std::string &, std::string &) { return false; }
    bool BagSellCounterActive(void) { return false; }
    UI::Surface SurfaceFromScreen(const CTRPluginFramework::Screen &) { return UI::Surface(); }
    namespace UI { namespace ScreenBuffer {
        u8 *Borrow(const char *, bool &) { return nullptr; }
        void GiveBack(const char *) {}
    } }
}

// --- a list, whatever screen it is on ---

struct Pt { float x, y; };
struct List
{
    int rows = 0;
    float pitch = 0;
    bool game = false;                          // the game holds the cursor: it takes its time
    bool twice = false;                         // after a drag the chosen row wants a tap of its own first
    std::function<void(int, int)> start;        // a list of `count`, its cursor there
    std::function<void(void)> pass;             // one frame
    std::function<int(void)> first, cursor, count, chosen;
    std::function<Pt(int)> at;                  // the middle of a row in sight
    Pt button = { -1, -1 };
    std::function<void(void)> change, close;    // another list under the finger; the screen goes
    int wrapped = 0;                            // the game's list went round an end

    void Frame(bool touch, float x = -1, float y = -1) { s_touch = touch; if (touch) { s_fx = x; s_fy = y; } s_stubMs += 17; pass(); }
    void Rest(int n) { for (int i = 0; i < n; i++) Frame(false); }
    // Until it stands still.
    int Settle(void)
    {
        int still = 0, frames = 0;
        for (int f = first(), c = cursor(); still < 60 && frames < 4000; frames++)
        {
            Frame(false);
            if (f == first() && c == cursor()) still++;
            else { still = 0; f = first(); c = cursor(); }
        }
        return frames - still;
    }
    void Tap(Pt p, int frames = 4) { for (int i = 0; i < frames; i++) Frame(true, p.x, p.y); Rest(8); }
};

static std::mt19937 s_random(56);
static int Random(int lo, int hi) { return std::uniform_int_distribution<int>(lo, hi)(s_random); }
static std::string N(int n) { return std::to_string(n); }

static void Gestures(List &l, const std::string &name)
{
    const int counts[] = { 1, 2, l.rows - 1, l.rows, l.rows + 1, l.rows + 4, 30, 60 };
    for (int count : counts)
    {
        if (count < 1) continue;
        const int max = std::max(0, count - l.rows);
        for (int from : { 0, count / 2, count - 1 })
        {
            const std::string where = name + ", " + N(count) + " long, cursor " + N(from);
            const auto fresh = [&] { l.start(count, from); l.Rest(30); l.wrapped = 0; };
            fresh();
            const int shown = std::min(l.rows, count);
            for (int row = 0; row < shown; row++)
            {
                // A tap, with a finger that shakes. On another row it goes there, on the chosen one it is A.
                for (int shake = 0; shake < 3; shake++)
                {
                    s_what = where + ", tap on row " + N(row) + (shake ? ", shaking" : "");
                    fresh();
                    const int target = l.first() + row, was = l.cursor(), chosen = l.chosen();
                    const Pt p = l.at(row);
                    for (int i = 0; i < (shake == 2 ? 40 : 5); i++)
                        l.Frame(true, p.x + (shake && i ? Random(-3, 3) : 0), p.y + (shake && i ? Random(-3, 3) : 0));
                    l.Settle();
                    Check(l.cursor() == target, "the cursor is on " + N(l.cursor()) + ", not " + N(target));
                    Check(l.chosen() - chosen == (target == was ? 1 : 0), "chosen " + N(l.chosen() - chosen) + " times");
                    Check(l.wrapped == 0, "it went round");
                }
                // Drags from this row, slow, quick and a flick, up and down, a little and a lot.
                for (float by : { -9.f, -20.f, -3.f * l.pitch, -6.f * l.pitch, 9.f, 20.f, 3.f * l.pitch, 6.f * l.pitch })
                    for (int frames : { 4, 14, 90 })
                    {
                        if (frames == 90 && count > 30) continue;
                        s_what = where + ", drag from row " + N(row) + " by " + N((int)by) + " in " + N(frames);
                        fresh();
                        const int first = l.first(), chosen = l.chosen();
                        const Pt p = l.at(row);
                        for (int i = 0; i <= frames; i++) l.Frame(true, p.x + i % 2, p.y + by * i / frames);
                        l.Settle();
                        Check(l.chosen() == chosen, "it chose");
                        const int step = (int)std::floor(std::fabs(by) / l.pitch + 0.25f), want = std::max(0, std::min(max, first + (by < 0 ? step : -step)));
                        // (A jump of more than 80 px in a frame is another finger.)
                        if (std::fabs(by) / frames < 80.f) Check(l.first() == want, "row " + N(l.first()) + " is first, not " + N(want));
                        Check(l.cursor() >= l.first() && l.cursor() < l.first() + shown, "the cursor is out of sight");
                        Check(l.wrapped == 0, "it went round");
                        if (l.twice && l.cursor() != from)
                        {
                            const Pt q = l.at(l.cursor() - l.first());
                            const int c = l.cursor();
                            l.Tap(q); l.Settle();
                            Check(l.chosen() == chosen && l.cursor() == c, "the first tap after a drag chose");
                            l.Tap(l.at(l.cursor() - l.first())); l.Settle();
                            Check(l.chosen() == chosen + 1, "the second one didn't");
                        }
                    }
                // Out and back again, lost for a frame or two on the way, and a second finger.
                for (int kind = 0; kind < 3; kind++)
                {
                    const char *const kinds[] = { "out and back", "touch lost", "two fingers" };
                    s_what = where + ", " + kinds[kind] + " from row " + N(row);
                    fresh();
                    const int chosen = l.chosen();
                    const Pt p = l.at(row), q = l.at(Random(0, shown - 1));
                    for (int i = 0; i <= 24; i++)
                    {
                        const float y = kind == 0 ? p.y - 30.f * std::sin(i * 3.14159f / 24) : p.y - 2.f * i;
                        if (kind == 1 && i > 8 && i % 6 < 2) l.Frame(false);
                        else if (kind == 2 && i % 5 == 4) l.Frame(true, q.x + 40.f, q.y);
                        else l.Frame(true, p.x, y);
                    }
                    l.Settle();
                    Check(l.chosen() == chosen, "it chose");
                    Check(l.wrapped == 0, "it went round");
                }
            }
            // The list changes, or the screen goes and comes, under the finger.
            for (int kind = 0; kind < 4; kind++)
            {
                s_what = where + (kind % 2 ? ", closed" : ", changed") + (kind < 2 ? " under a drag" : " under a tap");
                fresh();
                const int chosen = l.chosen(), row = std::max(0, std::min(shown - 1, l.cursor() - l.first()));
                const Pt p = l.at(row);
                for (int i = 0; i < 6; i++) l.Frame(true, p.x, p.y - (kind < 2 ? 4.f * i : 0.f));
                if (kind % 2) l.close(); else l.change();
                for (int i = 0; i < 6; i++) l.Frame(true, p.x, p.y - (kind < 2 ? 24.f : 0.f));
                if (kind % 2) { l.start(count, from); }
                const int now = l.chosen(), at = l.cursor();
                for (int i = 0; i < 6; i++) l.Frame(true, p.x, p.y - (kind < 2 ? 24.f : 0.f));
                l.Settle();
                Check(l.chosen() - now + (kind % 2 ? 0 : now - chosen) == 0 && l.cursor() == at, "it chose, or moved");
            }
            if (l.button.x >= 0)
            {
                s_what = where + ", a drag from a button";
                fresh();
                const int first = l.first(), cursor = l.cursor(), chosen = l.chosen();
                const size_t sent = s_sent.size();
                for (int i = 0; i < 20; i++) l.Frame(true, l.button.x, l.button.y - 5.f * i);
                l.Settle();
                Check(l.first() == first && l.cursor() == cursor && l.chosen() == chosen && s_sent.size() == sent, "it did something");
            }
        }
    }
    // Anything at all: a touch that went further than a finger shakes never chooses.
    for (int round = 0; round < 400; round++)
    {
        s_what = name + ", random " + N(round);
        const int count = Random(1, 40);
        l.start(count, Random(0, count - 1)); l.Rest(6); l.wrapped = 0;
        const int chosen = l.chosen();
        for (int touch = 0; touch < 4; touch++)
        {
            const Pt p = l.at(Random(0, std::min(l.rows, count) - 1));
            float y = p.y, x = p.x;
            for (int i = 0, n = Random(4, 30), v = Random(-12, 12); i < n; i++)
            {
                l.Frame(true, x, i == n / 2 ? p.y + (v < 0 ? -10.f : 10.f) : y);
                y = std::max(2.f, std::min(237.f, y + v + Random(-2, 2)));
            }
            l.Rest(Random(4, 30));
        }
        l.Settle();
        Check(l.chosen() == chosen, "it chose");
        Check(l.wrapped == 0, "it went round");
    }
}

// The game's own list: Up and Down go round, and a press shows `Late` frames after it.
struct GameList
{
    static constexpr int Late = 5;
    int count = 0, cursor = 0, *wrapped = nullptr;
    std::deque<std::pair<int, u32>> keys;
    size_t seen = 0;
    int opened = 0;
    void Start(int n, int at) { count = n; cursor = at; keys.clear(); seen = s_sent.size(); }
    void Step(void)
    {
        for (; seen < s_sent.size(); seen++) keys.push_back({ Late, s_sent[seen] });
        for (auto &k : keys) k.first--;
        while (!keys.empty() && keys.front().first <= 0)
        {
            const u32 k = keys.front().second;
            keys.pop_front();
            if (k & KEY_A) opened++;
            const int by = k & (KEY_DDOWN | KEY_DRIGHT) ? 1 : k & (KEY_DUP | KEY_DLEFT) ? -1 : 0;
            if (count > 0 && (cursor + by < 0 || cursor + by >= count)) ++*wrapped;
            if (count > 0) cursor = (cursor + by + count) % count;
        }
    }
};

// --- the rule itself ---
#ifdef DRAG
static void Rule(void)
{
    s_what = "the rule";
    for (int round = 0; round < 200000; round++)
    {
        ListDrag d;
        const float pitch = (float)Random(12, 30), x0 = (float)Random(0, 399), y0 = (float)Random(20, 220);
        const int frames = Random(1, 40), spread = Random(0, 12);
        float far = 0, y = y0;
        int rows = 0, taps = 0, gap = 0;
        bool jumped = false;
        for (int i = 0; i < frames; i++)
        {
            const float was = y, x = i ? x0 + Random(-spread, spread) : x0;
            y = i ? std::max(0.f, std::min(239.f, y + Random(-spread, spread))) : y0;
            far = std::max(far, std::max(std::fabs(x - x0), std::fabs(y - y0)));
            jumped |= std::fabs(y - was) > ListDrag::Jump;
            const ListDrag::Touch t = d.Step(true, true, x, y, 1, 1);
            if (t.began) d.Rows(pitch);
            if (t.began != (i == 0)) { Check(false, "it began twice"); break; }
            rows += t.rows; taps += t.tap;
            // Lost for a frame or two.
            if (i > 0 && Random(0, 9) == 0) for (gap = Random(1, 2); gap > 0; gap--) taps += d.Step(true, false, 0, 0, 1, 1).tap;
        }
        for (int i = 0; i < 6; i++) { const ListDrag::Touch t = d.Step(true, false, 0, 0, 1, 1); taps += t.tap; if (t.tap && (t.x != x0 || t.y != y0)) Check(false, "the tap is elsewhere"); }
        const bool still = far <= ListDrag::Slop;
        Check(taps == (still ? 1 : 0), "taps " + N(taps));
        Check(!still || rows == 0, "a tap scrolled");
        Check(still || jumped || std::fabs((y0 - y) - rows * pitch) <= 0.75f * pitch + 0.01f, "the rows are not where the finger is");
    }
    // A list that follows its cursor: the nearest cursor for every first row.
    for (int rows : { 3, 5, 6, 8, 10 })
        for (int before : { (rows - 1) / 2, rows / 2 })
            for (int count = 1; count < 40; count++)
                for (int cursor = 0; cursor < count; cursor++)
                    for (int top = -3; top < count + 3; top++)
                    {
                        const auto first = [&](int c) { return std::max(0, std::min(c - before, count - rows)); };
                        const int want = std::max(0, std::min(top, count - rows)), got = DragCursor(cursor, top, count, rows, before);
                        int best = 1000;
                        for (int c = 0; c < count; c++) if (first(c) == want) best = std::min(best, std::abs(c - cursor));
                        if (!(got >= 0 && got < count && first(got) == want && std::abs(got - cursor) == best)) Check(false, "DragCursor");
                    }
    s_checks++;
}
#else
static void Rule(void) {}
#endif

// --- the shop: the game's seven rows ---
#include "../Sources/Screens/ShopScreen.cpp"
static void Shop_(void)
{
    static GameList game;
    static List l;
    l.rows = 7; l.pitch = 19; l.game = true;
    game.wrapped = &l.wrapped;
    UI::Record::BlockForTest().hostFlags = UI::Record::HostDraws | UI::Record::HostTouchSpansPicture;
    const auto first = [] { return std::max(0, std::min(game.cursor - 3, game.count - 7)); };
    const auto show = [first] {
        s_shop = ShopText();
        const int top = first();
        for (int i = 0; i < 7 && top + i < game.count; i++) { s_shop.names[i] = "Item " + N(top + i); s_shop.prices[i] = "100"; s_shop.rowY[i] = -20.f * i; }
        s_shop.cursorY = -20.f * (game.cursor - top);
        s_shop.bar = game.count > 7;
        s_shop.barH = 144;
        s_shop.sliderY = game.count > 7 ? 69.f - 96.f * top / (game.count - 7) : 69.f;
        s_shop.description = "What it does";
    };
    l.start = [show](int n, int at) { game.Start(n, at); s_shopOn = true; show(); };
    l.pass = [show] { game.Step(); show(); ShopUpdate(SceneField); };
    l.first = first; l.cursor = [] { return game.cursor; }; l.count = [] { return game.count; }; l.chosen = [] { return game.opened; };
    l.at = [](int row) { return Pt{ 260.f, (float)ListArea.y + HeaderH + 4 + row * RowPitch + 9.f }; };
    l.change = [] { s_shop.amount = "1"; };
    l.change = [show] { game.Start(3, 0); show(); };
    l.close = [] { s_shopOn = false; };
    Gestures(l, "shop");
    // How far behind the finger the game is.
    for (int by : { 1, 3, 7, 15 })
    {
        l.start(60, 20); l.Rest(20);
        int frames = 0;
        const Pt p = l.at(6);
        for (int i = 0; i <= 15; i++) l.Frame(true, p.x, p.y - by * 19.f * i / 15.f);
        for (int f = l.first(); frames < 900 && l.first() < 17 + by; frames++) { l.Frame(false); (void)f; }
        std::printf("  shop: %d rows in a quarter of a second, the list is there %.2f s after the finger\n", by, frames / 60.f);
    }
    s_shopOn = false; l.Rest(30);
}

// --- the Pokedex ---
namespace dex
{
    static bool s_takesTaps = false, s_visible = false;
    static u32 s_frames = 0;
    static bool Styled(const DexView &v) { return v.look != PartyLook::Current; }
    static DexView view;
    static bool show = true;
    [[maybe_unused]] static DexTap DrawnHit(int, int) { return DexTap(); }        // the Current look's island grid and entry page: dex_taps_test
    static void Taps(void)
    {
        s_frames++;
        s_stubMs += 17;
        Log log;
#include "build/dex_taps.inc"
        s_visible = show;
    }
    static void Run(void)
    {
        static GameList game;
        UI::Record::BlockForTest().hostFlags = UI::Record::HostDraws | UI::Record::HostTouchSpansPicture | UI::Record::HostSlices;
        for (PartyLook look : { PartyLook::Current, PartyLook::Edge, PartyLook::Honeycomb })
            for (DexScreen screen : { DexScreen::List, DexScreen::Grid })
            {
                if (screen == DexScreen::Grid && look == PartyLook::Current) continue;      // no taps there in this look
                static List l;
                l = List();
                l.rows = screen == DexScreen::Grid ? DexGridRows : look == PartyLook::Current ? DexListRows : DexStyledRows;
                l.pitch = look == PartyLook::Current ? 21.f : 70.f * 240.f / 1080.f;
                l.game = true;
                game.wrapped = &l.wrapped;
                const auto show_ = [] {
                    std::vector<DexRow> rows((size_t)game.count);
                    view.window = MakeDexWindow(rows, game.cursor, l.rows);
                };
                l.start = [=](int n, int at) { game.Start(n, at); view = DexView(); view.look = look; view.screen = screen; show = true; show_(); };
                // The grid's columns are for its own test: here the game's Left and Right go along the row.
                l.pass = [=] { game.Step(); show_(); Taps(); };
                l.first = [] { return view.window.first; }; l.cursor = [] { return game.cursor; }; l.count = [] { return game.count; };
                l.chosen = [] { return game.opened; };
                static std::map<int, Pt> places;        // a row's place doesn't change
                places.clear();
                l.at = [=](int row) {
                    if (places.count(row)) return places[row];
                    int n = 0; float x = 0, y = 0;
                    for (int j = 0; j < 240; j++) for (int i = 0; i < 400; i += 4)
                    {
                        const DexTap t = look == PartyLook::Current ? PokedexHitTest(view, i, j) : DexStyledHitTest(view, i, j);
                        if (t.kind == DexTap::Row && t.index == view.window.first + row) { x += i; y += j; n++; }
                    }
                    if (n) places[row] = Pt{ std::floor(x / n), std::floor(y / n) };
                    return n ? places[row] : Pt{ -1, -1 };
                };
                l.change = [=] { game.Start(3, 0); show_(); };
                l.close = [] { show = false; };
                l.start(20, 0); l.Rest(30);
                for (int j = 0; j < 240 && l.button.x < 0; j++) for (int i = 0; i < 400; i += 4)
                {
                    const DexTap t = look == PartyLook::Current ? PokedexHitTest(view, i, j) : DexStyledHitTest(view, i, j);
                    if (t.kind != DexTap::None && t.kind != DexTap::Row) { l.button = Pt{ (float)i + 4, (float)j + 4 }; break; }
                }
                Check(l.button.x >= 0, "no button found");
                if (screen == DexScreen::Grid) continue;
                Gestures(l, "Pokedex list, look " + N((int)look));
                if (look == PartyLook::Honeycomb) continue;
                for (int by : { 1, 3, 8, 15 })
                {
                    l.start(400, 200); l.Rest(20);
                    const int from = l.first();
                    int frames = 0;
                    const Pt p = l.at(l.rows - 1);
                    for (int i = 0; i <= 15; i++) l.Frame(true, p.x, p.y - by * l.pitch * i / 15.f);
                    for (; frames < 900 && l.first() < from + by; frames++) l.Frame(false);
                    std::printf("  Pokedex: %d rows in a quarter of a second, the list is there %.2f s after the finger\n", by, frames / 60.f);
                }
            }
    }
}

// --- the field Bag ---
namespace bag
{
    static const u32 MoveUp = KEY_DUP, MoveDown = KEY_DDOWN, MoveLeft = KEY_DLEFT, MoveRight = KEY_DRIGHT, RepeatDelay = 15, RepeatEvery = 4;
    static u32 s_repeatKey = 0, s_repeatAt = 0, s_frames = 0, s_statusUntil = 0;
    static BagGame s_game;
    static BagView s_view;
    static PartyLook s_look = PartyLook::Current;
    static bool Styled(void) { return s_look != PartyLook::Current; }
    static int ListRows(void) { return Styled() ? BagStyledRows : BagListRows; }
    static int s_cursor = 0, s_top = 0, s_wantTab = -1, s_turnDir = 1, s_menuCursor = 0, s_pickCursor = 0;
    static u32 s_noTabs = 0;                // Bag.cpp: the pockets the game doesn't have
    static bool s_tabByKey = false;
    static std::vector<BagMon> s_party;
    struct Part { bool active = false; u8 command = 0; u16 item = 0; int countBefore = 0, slot = -1, before = 0; };
    typedef Part Flow;
    static Flow s_flow;
    static int s_partyState = 0, s_pickBefore = 0;
    static int s_chosen = 0;            // everything the driver is told to do
    static bool s_busy = false;
    static struct
    {
        bool Busy(void) { return s_busy; }
        BagGoal Goal(void) { return BagGoal::None; }
        void Tab(int, bool = false) { s_chosen++; }
        void Open(int, u16) { s_chosen++; }
        void Close(void) { s_chosen++; }
        void Choose(int, u8 = 0, u16 = 0) { s_chosen++; }
        bool ChoiceChanged(void) const { return false; }
        void Pick(int, u16 = 0) { s_chosen++; }
        void Answer(bool, u16 = 0) { s_chosen++; }
        void Cancel(bool = false) { s_chosen++; }
        bool Walking(void) { return false; }
        bool Opening(void) { return false; }
        bool StopWalk(Log &) { return false; }
    } s_driver;
    static std::string NameOr(u16 id) { return "Item " + N(id); }
    static std::string BagUnreadSay(u8) { return ""; }
    static void SetStatus(const std::string &, const std::string &, bool, u32) {}
    static int CountOf(const BagGame &, u16) { return 1; }
    static void ReadPartyNow(u32) {}
    static int ReadParty(u32) { return 0; }
    static void MenuClosing(void) {}
    static u32 CaptureRealHeld(void) { return 0; }
    static u32 CaptureRealPressed(void) { return 0; }
    // The pocket change (Bag.cpp's state for BagList.hpp's BagTurn and BagRead.hpp's rows from MyItem): the real ones. No
    // MyItem here: GameMemory reads nothing and s_pockets stays unread, as before Bag.cpp's first ReadBagGame, so no rows are
    // predicted. The fake driver's Tab never turns the game's tab, nor has a Tab goal: a turn is Lost on its next Update.
    static BagTurn s_turn;
    static u32 s_rowsSeen = 0, s_rowsBad = 0;
    static int s_tabIndex[BagTabCount] = { -1, -1, -1, -1, -1, -1, -1, -1 };
    static bool s_slideIn = false;
    static BagPocketCopy s_copy;
    static BagPockets s_pockets;
    static BagMemory GameMemory(void) { return BagMemory(); }
#include "build/bag_taps.inc"
    static bool s_shown = true, s_action = false;
    static void Frame(void)
    {
        s_frames++;
        Log log;
        // Bag.cpp's order (BagUpdate): the list, the finger, the keys, the drawing.
        // Bag.cpp's BagUpdate: the pocket change's end, before the finger and the keys.
        if (s_turn.Update(s_game, s_driver.Goal() == BagGoal::Tab, s_frames) == BagTurn::Event::In) CheckRows(log);
        if (s_cursor >= (int)s_game.items.size()) s_cursor = s_game.items.empty() ? 0 : (int)s_game.items.size() - 1;
        s_top = BagListTop(s_top, s_cursor, (int)s_game.items.size(), ListRows());
        WalkStopped(s_action, log);         // FollowGame's
        s_takesTaps = s_shown;
#ifdef DRAG
        FollowFinger(s_shown, log);
#endif
        if (s_shown && !s_action) HandleInput(0, log);
        s_view.mode = s_game.mode; s_view.look = s_look; s_view.items = s_game.items; s_view.cursor = s_cursor; s_view.top = s_top;
        s_view.tab = s_game.tab; s_view.tabs = s_game.tabs;
        CardTaps(false, log);
    }
    static void Run(void)
    {
        UI::Record::BlockForTest().hostFlags = UI::Record::HostDraws | UI::Record::HostTouchSpansPicture | UI::Record::HostSlices;
        for (int mode = 0; mode < 2; mode++)            // the game's own list scrolled after ours all the time, or not
            for (PartyLook look : { PartyLook::Current, PartyLook::Edge, PartyLook::Honeycomb })
            {
                static List l;
                l = List();
                l.rows = look == PartyLook::Current ? BagListRows : BagStyledRows;
                l.pitch = look == PartyLook::Current ? (float)UI::Theme::RowPitch : 84.f * 240.f / 1080.f;
                static int at_ = 0;
                l.start = [=](int n, int at) {
                    s_look = look; s_shown = true; s_game = BagGame(); s_game.mode = BagMode::List; s_game.tab = 0; s_game.items.assign((size_t)n, BagItem());
                    s_cursor = at; s_top = 0; s_flow = Flow(); s_wantTab = -1;
                };
                l.pass = [=] { s_action = mode == 1 && ++at_ % 50 > 8; Frame(); };
                l.first = [] { return s_top; }; l.cursor = [] { return s_cursor; }; l.count = [] { return (int)s_game.items.size(); }; l.chosen = [] { return s_chosen; };
                const auto hit = [=](int i, int j) { return look == PartyLook::Current ? BagHitTest(i, j, BagMode::List, 0, 6, s_game.tabs) : BagStyledHitTest(s_view, i, j); };
                static std::map<int, Pt> places;        // a row's place doesn't change
                places.clear();
                l.at = [=](int row) {
                    if (places.count(row)) return places[row];
                    int n = 0; float x = 0, y = 0;
                    for (int j = 0; j < 240; j++) for (int i = 0; i < 400; i += 4)
                    {
                        const BagHit t = hit(i, j);
                        if (t.kind == BagHit::Row && t.index == row) { x += i; y += j; n++; }
                    }
                    if (n) places[row] = Pt{ std::floor(x / n), std::floor(y / n) };
                    return n ? places[row] : Pt{ -1, -1 };
                };
                l.change = [] { s_game.tab = 1; s_game.items.resize(3); };
                l.close = [] { s_shown = false; };
                l.start(20, 0); l.Rest(4);
                for (int j = 239; j >= 0 && l.button.x < 0; j--) for (int i = 0; i < 400; i += 4)
                    if (hit(i, j).kind == BagHit::PromptA) { l.button = Pt{ (float)i + 4, (float)j - 4 }; break; }
                Check(l.button.x >= 0, "no button found");
                Gestures(l, std::string("Bag") + (mode ? ", the game's list on the way" : "") + ", look " + N((int)look));
                // The item's menu (Use, Give, Toss): from its rows a drag chooses nothing either.
                for (int i = 0; i < 3; i++)
                    for (int by : { 0, 20 })
                    {
                        s_what = "Bag, item menu, entry " + N(i) + ", look " + N((int)look);
                        l.start(20, 0); s_game.mode = BagMode::Menu; s_game.commands = { BagCommand::Use, BagCommand::Give, BagCommand::Cancel };
                        s_view.commands = s_game.commands;
                        l.Rest(60);
                        int n = 0; float x = 0, y = 0;
                        for (int v = 0; v < 240; v++) for (int u = 0; u < 400; u += 4)
                        {
                            const BagHit t = look == PartyLook::Current ? BagHitTest(u, v, BagMode::Menu, 3, 6, s_game.tabs) : BagStyledHitTest(s_view, u, v);
                            if (t.kind == BagHit::Menu && t.index == i) { x += u; y += v; n++; }
                        }
                        Check(n > 0, "it isn't there");
                        const int chosen = s_chosen;
                        for (int f = 0; f <= 10 && n > 0; f++) l.Frame(true, x / n, y / n - by * f / 10.f);
                        l.Rest(60);
                        Check(s_chosen - chosen == (by ? 0 : 1), "chosen " + N(s_chosen - chosen) + " times");
                    }
            }
    }
}

// --- the battle Bag ---
struct Op { float x = 0, y = 0, w = 0, h = 0; std::string s; };
static std::vector<Op> Drawn(const std::function<void(UI::Canvas &)> &draw, std::vector<UI::Theme::PromptHit> &hits)
{
    using namespace OneScreen::UI;
    std::vector<Op> out;
    Record::Init();
    static std::vector<u8> pixels(400 * 240 * 3, 0);
    static int owner = 0;
    const int slot = Record::Begin(&owner, Rect{ 0, 0, 400, 240 }, 0);
    Canvas canvas(Surface{ pixels.data(), 3, 400 * 3, PixelFormat::BGR8, 400, 240 });
    canvas.SetRecord(slot);
    Theme::CapturePrompts(&hits);
    draw(canvas);
    Theme::CapturePrompts(nullptr);
    const Record::Slot &rs = Record::BlockForTest().slot[slot];
    const auto fx = [](const u8 *p) { return (float)(int16_t)(p[0] | p[1] << 8) / 8.f; };
    float scale = 1.f, px = 0.f, py = 0.f;
    for (u32 at = 0; at + 4 <= rs.used;)
    {
        const u8 *d = rs.data + at;
        const u32 size = (u32)d[1] * 4;
        if (size < 4 || at + size > rs.used) break;
        if (d[0] == Record::OpScale) { scale = (float)(d[2] | d[3] << 8) / 1000.f; px = fx(d + 4); py = fx(d + 6); }
        const bool text2 = d[0] == Record::OpText2;
        if (d[0] == Record::OpText || text2)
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
static Pt On(const std::vector<Op> &ops, const std::string &text)
{
    for (const Op &o : ops) if (o.s == text) return Pt{ o.x + 6.f, o.y + o.h / 2.f };
    return Pt{ -1, -1 };
}

namespace OneScreen
{
    using namespace OneScreen::Screens;
    [[maybe_unused]] static bool s_drawStyled = false;
    [[maybe_unused]] static bool s_platesDirty = false;
#include "build/battle_taps55.inc"
}
namespace fight
{
    using namespace OneScreen::Screens;
    static BattleMenu *menu = nullptr;
    static BattleSnapshot snap;
    static int s_used = 0;
    static bool s_open = true;
    static const char *s_lastTap = nullptr;
    static void Frame(u32 keys)
    {
        snap.nowMs += 16;
        const BattleMenuOutput out = menu->Update(snap, keys);
        if (out.tap != nullptr && s_lastTap == nullptr) s_used++;
        s_lastTap = out.tap;
    }
    static std::vector<UI::Theme::PromptHit> s_hits;
    static std::vector<Op> Draw(void)
    {
        s_hits.clear();
        const std::vector<Op> ops = Drawn([](UI::Canvas &c) { if (!menu->PanelPage()) ScaleBattleLayer(c, menu->Area()); menu->Draw(c, snap); }, s_hits);
        s_battlePrompts = s_hits;
        return ops;
    }
    static void Run(void)
    {
        UI::Record::BlockForTest().hostFlags = UI::Record::HostDraws | UI::Record::HostTouchSpansPicture | UI::Record::HostSlices;
        for (UiStyle style : { UiStyle::Current, UiStyle::AlolaEdge, UiStyle::Honeycomb })
            for (BattleSize size : { BattleSize::Medium, BattleSize::Small, BattleSize::ExtraSmall })
            {
                Settings set = GetSettings(); set.battleSize = size; SetSettings(set);
                s_drawStyled = style != UiStyle::Current;
                static List l;
                l = List();
                l.twice = true;
                l.start = [=](int n, int at) {
                    delete menu;
                    menu = new BattleMenu();
                    menu->SetLayout(BattleLayout::Bar);
                    snap = BattleSnapshot();
                    snap.inBattle = true; snap.uiStyle = style; snap.nowMs = 1000; snap.menu = GameMenu::Bag;
                    snap.bagItemCount = (u8)n;
                    for (int i = 0; i < n; i++) { snap.bagItems[i].id = (u16)(17 + i); snap.bagItems[i].count = 3; snap.bagItems[i].name = "Item " + N(i); }
                    s_open = true; s_lastTap = nullptr;
                    for (int i = 0; i < 200 && menu->Page() != BattlePage::Bag; i++) Frame(0);
                    for (int i = 0; i < 70; i++) Frame(0);
                    for (int i = 0; i < at; i++) { Frame(BattleKeys::Down); Frame(0); }
                    s_used = 0;
                };
                l.pass = [] { Frame(BattleTapKeys(s_open, menu->Page(), menu->Layout() == BattleLayout::Bar, false, menu->Area(), *menu, snap)); };
                l.first = [] { return (int)menu->BagTop(); }; l.cursor = [] { return (int)menu->BagCursor(); }; l.count = [] { return (int)snap.bagItemCount; };
                l.chosen = [] { return s_used > 0 ? 1 : 0; };        // one use taps several of the game's buttons
                l.at = [](int row) { return On(Draw(), "Item " + N(menu->BagTop() + row)); };
                l.change = [] { snap.bagPocket = 1; snap.bagItemCount = 3; };
                l.close = [] { s_open = false; };
                l.start(20, 0); l.Rest(30);
                l.rows = menu->ShownBagRows();
                const Pt a = l.at(0), b = l.at(1);
                l.pitch = b.y - a.y;
                if (style != UiStyle::Current) l.pitch = 84.f * 240.f / 1080.f * (l.pitch / (84.f * 240.f / 1080.f) > 0.9f ? 1.f : std::round(l.pitch / (84.f * 240.f / 1080.f) * 100.f) / 100.f);
                Check(a.y > 0 && b.y > a.y, "the rows are drawn");
                for (const UI::Theme::PromptHit &h : s_hits)
                    if (h.button == UI::Theme::Button::A && style != UiStyle::Current) l.button = Pt{ h.r.x + h.r.w / 2.f, h.r.y + h.r.h / 2.f };
                Gestures(l, "battle Bag, look " + N((int)style) + ", size " + N((int)size));
            }
    }
}

// --- Party > Use item: medicine, berries, TMs ---
namespace party
{
    static Mutex s_viewLock;
    static std::vector<UI::Theme::PromptHit> s_partyPrompts;
    static PartyView s_drawParty;
    static PartyMenuState s_menu;
    static std::vector<PartyBagItem> s_items[(int)PartyPocket::Count];
    static PartyMonView s_mons[6];
    static PartyAskView s_ask;
    static int s_askCancel = -1;
    static PartyCommand s_cmd;
    [[maybe_unused]] static bool s_tappedB = false;
    static std::string s_note;                                   // PartyScreen.cpp's, declared before the cut
    static std::vector<UI::Theme::RowHit> s_partyRows;
    static int Count(void) { return 6; }
    static u32 CaptureRealHeld(void) { return 0; }
    static u32 PressedKeys(void) { return 0; }
#include "build/party_taps.inc"
        (void)sceneManager;
        s_cmd = cmd;
    }
    static bool s_open = true;
    static int s_used = 0;
    static void Run(void)
    {
        UI::Record::BlockForTest().hostFlags = UI::Record::HostDraws | UI::Record::HostTouchSpansPicture | UI::Record::HostSlices;
        for (PartyLook look : { PartyLook::Current, PartyLook::Edge, PartyLook::Honeycomb })
        {
            static List l;
            l = List();
            l.rows = look == PartyLook::Current ? 5 : 6;
            l.pitch = look == PartyLook::Current ? (float)UI::Theme::RowPitch : 20.f;
            l.twice = true;
            const auto draw = [=] {
                s_drawParty = PartyView();
                s_drawParty.look = look; s_drawParty.page = s_menu.Page(); s_drawParty.pocket = s_menu.Pocket();
                s_drawParty.mons.assign(6, PartyMonView());
                for (PartyMonView &m : s_drawParty.mons) { m.valid = true; m.name = "Rowlet"; m.level = 5; }
                s_drawParty.items = s_items[(int)s_menu.Pocket()]; s_drawParty.itemCursor = s_menu.ItemCursor();
                s_partyPrompts.clear();
                return Drawn([](UI::Canvas &c) {
                    PartyClock still; still.still = true;
                    // The item list's rows, as PartyScreen.cpp's draw keeps them for its taps (s_partyRows).
                    std::vector<UI::Theme::RowHit> rows;
                    UI::Theme::CaptureRows(&rows);
                    if (s_drawParty.look == PartyLook::Current) DrawParty(c, s_drawParty); else DrawPartyStyled(c, s_drawParty, still);
                    UI::Theme::CaptureRows(nullptr);
                    s_partyRows = rows;
                }, s_partyPrompts);
            };
            l.start = [=](int n, int at) {
                PartyMenuInput in; in.count = 6; in.items = &s_items[0];
                for (auto &pocket : s_items) pocket.clear();
                for (int i = 0; i < n; i++) { PartyBagItem it; it.id = (u16)(17 + i); it.count = 2; it.name = "Item " + N(i); s_items[0].push_back(it); }
                s_menu = PartyMenuState();
                s_menu.Reset(6);
                s_menu.Press(PartyKey::A, in);
                s_menu.Press(PartyKey::Down, in);
                s_menu.Press(PartyKey::A, in);
                if (s_menu.Page() != PartyPage::Items) Check(false, "the item list isn't up");
                for (int i = 0; i < at; i++) s_menu.Press(PartyKey::Down, in);
                s_open = true;
                draw();
            };
            l.pass = [=] {
                Log log;
                s_takesTaps = s_open;
                s_drawParty.itemCursor = s_menu.ItemCursor(); s_drawParty.page = s_menu.Page();
                s_drawParty.items = s_items[(int)s_menu.Pocket()];
                s_cmd = PartyCommand();
                HandleInput(0, log);
                if (s_cmd.kind != PartyCommand::None) s_used++;
            };
            l.cursor = [] { return s_menu.ItemCursor(); }; l.count = [] { return (int)s_items[0].size(); }; l.chosen = [] { return s_used; };
            l.first = [] { return std::max(0, std::min(s_menu.ItemCursor() - l.rows / 2, (int)s_items[0].size() - l.rows)); };
            l.at = [=](int row) { return On(draw(), "Item " + N(l.first() + row)); };
            l.change = [] { s_items[0].resize(3); };
            l.close = [] { s_open = false; };
            l.start(20, 0);
            for (const UI::Theme::PromptHit &h : s_partyPrompts) if (h.button == UI::Theme::Button::A) l.button = Pt{ h.r.x + h.r.w / 2.f, h.r.y + h.r.h / 2.f };
            Check(l.button.x >= 0, "no button found");
            Gestures(l, "Party's items, look " + N((int)look));
        }
    }
}

int main(int argc, char **argv)
{
    const struct { const char *name; void (*run)(void); } parts[] = {
        { "RULE", Rule }, { "BATTLE", fight::Run }, { "BAG", bag::Run }, { "DEX", dex::Run }, { "SHOP", Shop_ }, { "PARTY", party::Run },
    };
    for (const auto &p : parts)
    {
        if (argc > 1 && std::strcmp(argv[1], p.name) != 0) continue;
        const int checks = s_checks, fail = s_fail;
        s_fail = 0;
        p.run();
        const int now = s_fail;
        s_fail += fail;
        std::printf("list_drag_test %s: %d checks, %d failed\n", p.name, s_checks - checks, now);
    }
    return s_fail != 0;
}
