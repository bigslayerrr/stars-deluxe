// Host test for the link battle screens' drawing (Screens/OnlineBattle.cpp, online D): each
// `online preview` screen is recorded as the host gets it and its slices and text are checked
// against the mockups' 1080p positions (the design files' BUILD-SPEC.md §5, index.html).
// OnlineBattle.cpp is built here whole, with libctrpf stood in by tests/stubs and the game
// reads it calls answered "nothing there".

#include <cmath>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

#include "PartyData.hpp"
#include "online_notice_samples.hpp"

namespace OneScreen
{
    // Declared for the 3DS only (Screens/FestivalPlaza.hpp).
    bool FestivalPlazaDetected(u32, const std::string &) { return false; }
}

#include "online_battle_host.hpp"
#include "../Sources/Screens/OnlineBattle.cpp"

// --- What the rest of the plugin would provide ---
namespace OneScreen
{
    PartyState ReadParty(u32) { return PartyState(); }
    BattleState ReadBattle(u32) { return BattleState(); }   // the link series reads it (CountLeft)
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
    UI::Surface SurfaceFromScreen(const CTRPluginFramework::Screen &) { return UI::Surface(); }
    namespace UI { void RequestAssets(void) {} }
}

using namespace OneScreen;

static int s_failures = 0;
#define CHECK(cond) \
    do { if (!(cond)) { std::printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); s_failures++; } } while (0)

struct Op
{
    int op;
    float x, y, w, h;   // design px (assets: the PNG's rect; text: x and baseline, box w, size)
    u8 alpha;
    u32 colour;
    std::string text;   // asset name or text
};

static float Fx(const u8 *p) { int16_t v; std::memcpy(&v, p, 2); return v / 8.f; }
static float DesignX(float sx) { return (sx + UI::Design::Left) * UI::Design::Scale; }
static float DesignY(float sy) { return sy * UI::Design::Scale; }

static std::vector<Op> s_ops;
static std::vector<T::PromptHit> s_hits;
static bool s_overflow = false;
static int s_bytes = 0;

static int s_owner;      // one layer for every screen: always slot 0

template <typename F>
static void RecordScreen(F draw)
{
    UI::Record::Init();
    const int slot = UI::Record::Begin(&s_owner, UI::Rect{ 0, 0, 400, 120 }, 0);
    std::vector<u8> pixels(400 * 240 * 4, 0);
    UI::Canvas canvas(UI::Surface{ pixels.data(), 4, 400 * 4, UI::PixelFormat::RGBA8, 400, 240 });
    canvas.SetRecord(slot);
    UI::Design::Begin(canvas);
    s_hits.clear();
    T::CapturePrompts(&s_hits);
    draw(canvas);
    T::CapturePrompts(nullptr);
    const UI::Record::Slot &s = UI::Record::BlockForTest().slot[slot];
    s_overflow = (s.flags & UI::Record::SlotOverflow) != 0;
    s_bytes = s.used;
    s_ops.clear();
    for (int i = 0; i < s.used && s.data[i + 1] != 0; i += s.data[i + 1] * 4)
    {
        const u8 *p = s.data + i;
        Op o{ p[0], 0, 0, 0, 0, 0, 0, std::string() };
        if (o.op == UI::Record::OpAsset)
        {
            o.x = DesignX(Fx(p + 4)); o.y = DesignY(Fx(p + 6)); o.w = Fx(p + 8) * UI::Design::Scale; o.h = Fx(p + 10) * UI::Design::Scale;
            o.alpha = p[15];
            o.text.assign((const char *)p + 20, p[3]);
        }
        else if (o.op == UI::Record::OpText2)
        {
            o.x = DesignX(Fx(p + 4)); o.y = DesignY(Fx(p + 6)); o.w = Fx(p + 8) * UI::Design::Scale; o.h = Fx(p + 10) * UI::Design::Scale;
            std::memcpy(&o.colour, p + 12, 4);
            o.alpha = p[15];
            o.text.assign((const char *)p + 24, p[3]);
        }
        s_ops.push_back(o);
    }
}

static const Op *Find(int op, const std::string &text, int nth = 0)
{
    for (const Op &o : s_ops)
        if (o.op == op && o.text == text && nth-- == 0) return &o;
    return nullptr;
}
static int Count(int op, const std::string &text)
{
    int n = 0;
    for (const Op &o : s_ops) n += o.op == op && o.text == text;
    return n;
}
static bool Near(float a, float b) { return std::fabs(a - b) <= 0.6f; }   // one Fx step (1/8 screen px)

// The slice drawn with its shape's top-left at (x, y) (§1: the PNG goes at + (ox, oy)).
static bool SliceAt(const char *id, float x, float y, int nth = 0, u8 alpha = 255)
{
    const UI::Design::Slice *s = UI::Design::FindSlice(id);
    const Op *o = Find(UI::Record::OpAsset, id, nth);
    if (s == nullptr || o == nullptr)
    {
        std::printf("  missing slice %s #%d\n", id, nth);
        return false;
    }
    const bool ok = Near(o->x, x + s->ox) && Near(o->y, y + s->oy) && Near(o->h, (float)s->pngH) && o->alpha == alpha;
    if (!ok) std::printf("  %s #%d at (%.1f, %.1f) alpha %d, want (%.1f, %.1f) alpha %d\n", id, nth, o->x - s->ox, o->y - s->oy, o->alpha, x, y, alpha);
    return ok;
}

// Text whose left edge (or centre / right edge, as drawn) is `x`, with its top (line height 1)
// at `top` for size `size`.
static bool TextAt(const std::string &text, float x, float top, float size, int nth = 0)
{
    const Op *o = Find(UI::Record::OpText2, text, nth);
    if (o == nullptr)
    {
        std::printf("  missing text '%s'\n", text.c_str());
        return false;
    }
    const bool ok = Near(o->x, x) && Near(o->y, top + 0.829f * size) && Near(o->h, size);
    if (!ok) std::printf("  '%s' at x %.1f baseline %.1f size %.1f, want x %.1f baseline %.1f size %.1f\n", text.c_str(), o->x, o->y, o->h, x, top + 0.829f * size, size);
    return ok;
}

// Nothing Nunito can't draw (✓ → ★ ♂ ♀ are shapes or slices), the list fits its slot.
static void CheckList(const char *screen)
{
    static const char *const missing[] = { "\xE2\x9C\x93", "\xE2\x86\x92", "\xE2\x98\x85", "\xE2\x99\x82", "\xE2\x99\x80" };
    for (const Op &o : s_ops)
        if (o.op == UI::Record::OpText2)
            for (const char *m : missing)
                if (o.text.find(m) != std::string::npos)
                {
                    std::printf("FAIL %s: '%s' has a glyph Nunito lacks\n", screen, o.text.c_str());
                    s_failures++;
                }
    CHECK(!s_overflow);
    CHECK(s_bytes < 24 * 1024);
    for (const Op &o : s_ops)
        if (o.op == UI::Record::OpAsset && UI::Design::FindSlice(o.text.c_str()) == nullptr)
        {
            std::printf("FAIL %s: unknown slice %s\n", screen, o.text.c_str());
            s_failures++;
        }
}

static bool HasHit(T::Button b)
{
    for (const T::PromptHit &h : s_hits)
        if (h.button == b) return true;
    return false;
}

static void Preview(const char *what)
{
    s_preview = what;
    UpdatePreview();
}

// "with Kai" at the dock's top right on 04 / 05 (DockPill): the text starts 16 px into the pill.
static bool DockPillAt(const std::string &text)
{
    const float w = std::min(D::TextWidth(text, D::SubBack(22.f)), 480.f);
    if (!TextAt(text, RGX + RGW - w - 16.f, 120.f - 11.f, 22)) return false;
    // nothing of it at the header's old spot, where the dock covered it ("with Conno")
    const Op *o = Find(UI::Record::OpText2, text, 0);
    return o != nullptr && o->x > RX;
}

static void TestRules(void)
{
    Preview("rules");
    RecordScreen([](UI::Canvas &c) { DrawOnlineRules(c, s_rulesDraw); });
    CheckList("04 rules");
    CHECK(SliceAt("header_red_520x72", 48, 48));
    CHECK(TextAt("Link Battle", 94, 84 - 17, 34));
    CHECK(DockPillAt("with Kai"));
    CHECK(SliceAt("partner_640x130", 48, 158));
    CHECK(SliceAt("avatar_ff4a5a_84", 98, 181));
    CHECK(TextAt("Kai", 204, 188, 38));
    // .hd keeps line-height normal: baseline 1.011 S under its top.
    CHECK(TextAt("WHO DECIDES THE RULES?", 62, 328 + (1.011f - 0.829f) * 20, 20));
    CHECK(SliceAt("choice_gold_640x80", 48, 364));
    CHECK(SliceAt("choice_grey_640x80", 48, 460));
    CHECK(SliceAt("tick_done_36", 644, 386));
    CHECK(TextAt("Decide myself", 88, 404 - 15, 30));
    CHECK(SliceAt("dock_link_1184x984", 736, 48));
    // The type was picked in the Plaza menu: the tabs only show it, no L / R (gate 18 Dec).
    CHECK(!SliceAt("button_L_32", 792, 104));
    CHECK(!SliceAt("button_R_32", 1348, 104));
    CHECK(SliceAt("tab_230x64_sel", 848, 85));
    CHECK(SliceAt("tab_230x64", 1094, 88, 0, 89));
    CHECK(SliceAt("format_470x104_sel", 784, 198));
    CHECK(SliceAt("format_470x104", 784, 322));
    CHECK(SliceAt("format_470x104", 784, 446, 1));
    CHECK(TextAt("SINGLE BATTLE", 827, 220, 19));
    CHECK(TextAt("Normal Rules", 827, 246, 34));
    CHECK(TextAt("SINGLE BATTLE", 1290, 204, 20, 3));
    CHECK(TextAt("Normal Rules", 1290, 234, 40, 1));
    CHECK(TextAt("No. of Pok\xC3\xA9mon", 1310, 298 + 28 - 10, 20));
    CHECK(TextAt("Same items", 1310, 298 + 4 * 66 + 28 - 10, 20));
    CHECK(TextAt("YOUR TEAM UNDER THESE RULES", 784, 708 + (1.011f - 0.829f) * 20, 20));
    CHECK(Count(UI::Record::OpAsset, "tick_done_28") == 6);
    CHECK(SliceAt("disc_grass_78", 829, 752));
    CHECK(SliceAt("tick_done_28", 912, 752));
    CHECK(SliceAt("disc_normal_78", 784 + 5 * 184 + 45, 752));
    CHECK(TextAt("Lv. 20 ", 811.7f, 842, 20));
    CHECK(SliceAt("button_A_32", 792, 949));
    CHECK(TextAt("Choose", 834, 965 - 11, 22));
    CHECK(SliceAt("button_B_32", 952, 949));
    CHECK(HasHit(T::Button::A) && HasHit(T::Button::B) && !HasHit(T::Button::L) && !HasHit(T::Button::R));

    // The game's Confirm / Info / Back after A: a modal, the cursor's plate gold.
    s_rulesDraw.choices = { "Confirm", "Info", "Back" };
    s_rulesDraw.choice = 1;
    RecordScreen([](UI::Canvas &c) { DrawOnlineRules(c, s_rulesDraw); });
    CheckList("04 rules, choices");
    CHECK(Count(UI::Record::OpAsset, "yesno_320x72_sel") == 1 && Count(UI::Record::OpAsset, "yesno_320x72") == 2);
    CHECK(Find(UI::Record::OpAsset, "card_steps3_920x426") != nullptr);
}

static void TestTeam(void)
{
    Preview("team");
    RecordScreen([](UI::Canvas &c) { DrawOnlineTeam(c, s_teamDraw); });
    CheckList("05 team");
    CHECK(DockPillAt("with Kai"));
    CHECK(SliceAt("card_rules_640x250", 48, 158));
    CHECK(TextAt("THE RULES", 88, 202, 20));
    CHECK(TextAt("Single Battle \xC2\xB7 Normal Rules", 88, 234, 40));
    CHECK(TextAt("Lv. 50", 104, 308 + 17 - 0.5f * 19, 19));
    CHECK(SliceAt("partner_640x130", 48, 438));
    CHECK(SliceAt("partner_640x130", 48, 596, 1));
    CHECK(SliceAt("avatar_2e7bff_84", 98, 619));
    CHECK(TextAt("3 of 6 chosen", 206, 676, 20));
    CHECK(TextAt("CHOOSE WHO TAKES PART \xC2\xB7 IN ORDER", 784, 98, 20));
    // Tiles in the game's columns: 0-2 left, 3-5 right; picked 0, 1, 3; the cursor on 3.
    CHECK(SliceAt("team_grass_530x150", 784, 148));
    CHECK(SliceAt("team_fire_530x150", 784, 322));
    CHECK(SliceAt("team_water_530x150_dim", 784, 496, 0, 158));
    CHECK(SliceAt("team_bug_530x150_sel", 1342, 148));
    CHECK(SliceAt("disc_grass_120", 823, 163));
    CHECK(TextAt("Hoxogun", 955, 182, 30));
    CHECK(TextAt("Lv.", 957, 224 + 0.829f * 22 - 0.829f * 22 * 0.83f, 22 * 0.83f));
    CHECK(Find(UI::Record::OpText2, "1st") != nullptr && Find(UI::Record::OpText2, "3rd") != nullptr);
    CHECK(SliceAt("confirm_360x90", 1512, 686));
    CHECK(TextAt("3", 784, 712, 26));
    CHECK(Find(UI::Record::OpText2, "\xC2\xB7 3 to 6 allowed") != nullptr);
    CHECK(HasHit(T::Button::A) && HasHit(T::Button::B));

    // The cursor on a tile that isn't picked keeps a halo.
    s_teamDraw.v.cursor = 2;
    RecordScreen([](UI::Canvas &c) { DrawOnlineTeam(c, s_teamDraw); });
    CHECK(SliceAt("team_water_530x150_sel", 784, 496, 0, 158));
    CHECK(SliceAt("team_water_530x150_dim", 784, 496));
}

static void TestReady(void)
{
    Preview("ready");
    RecordScreen([](UI::Canvas &c) { DrawOnlineReady(c, s_readyDraw); });
    CheckList("06 ready");
    CHECK(TextAt("Single Battle \xC2\xB7 Normal Rules", 612, 84 - 11, 22));
    CHECK(SliceAt("ready_me_760x170", 48, 742));
    CHECK(SliceAt("ready_kai_760x170", 1112, 742));
    CHECK(SliceAt("avatar_2e7bff_110", 108, 772));
    CHECK(SliceAt("avatar_ff4a5a_110", 1702, 772));   // index.html: W - 170
    CHECK(TextAt("Elio", 244, 788, 58));
    CHECK(TextAt("Kai", 1676 - 460, 788, 58));   // right-aligned: the box ends at 1676
    CHECK(Count(UI::Record::OpAsset, "ball_34") == 6);
    CHECK(SliceAt("ball_34", 246, 854));
    CHECK(SliceAt("ball_34", 1676 - 118, 854, 3));
    CHECK(SliceAt("vs_160x140", 880, 757));
    CHECK(Count(UI::Record::OpAsset, "tick_done_30") == 2);
    CHECK(Find(UI::Record::OpText2, "Elio is ready") != nullptr && Find(UI::Record::OpText2, "Lv. 50 \xC2\xB7 3 Pok\xC3\xA9mon each") != nullptr);
}

// The Current look's card for the trade's notice (DrawOnlineNativeCard), as long and in as many lines as in the game's longest
// language and in Japanese: every word on the card, no line wider than the card's text (none squeezed), none below the card.
static void TestNotice(void)
{
    const auto bare = [](const std::string &s) { std::string o; for (char c : s) if (c != ' ') o += c; return o; };
    for (const NoticeSamples::Sample &sample : NoticeSamples::All())
    {
        OnlineNativeCardView v;
        v.body = NoticeSamples::Body(sample);
        v.okChip = true;
        v.mode = OnlineMode::Trade;
        RecordScreen([&](UI::Canvas &c) { DrawOnlineNativeCard(c, v); });
        CheckList("native notice");
        CHECK(SliceAt("card_steps3_920x426", 500, 297));
        std::string said;
        int lines = 0;
        for (const Op &o : s_ops)
        {
            if (o.op != UI::Record::OpText2 || o.text == "OK") continue;
            said += o.text;
            lines++;
            const float natural = D::TextWidth(o.text, O2(Plain(o.h)));
            if (!(o.x >= 548.f - 0.6f && natural <= 824.f + 0.5f && o.y + 0.25f * o.h <= 297.f + 426.f))
            {
                std::printf("FAIL notice %s: '%s' x %.1f width %.1f (824) baseline %.1f\n", sample.name, o.text.c_str(), o.x, natural, o.y);
                s_failures++;
            }
        }
        CHECK(lines >= 2 && lines <= 7 && bare(said) == bare(v.body));
    }
}

static void TestAgain(void)
{
    Preview("again");
    RecordScreen([](UI::Canvas &c) { DrawOnlineAgain(c, s_againDraw); });
    CheckList("14 again");
    CHECK(SliceAt("card_again_1000x560", 460, 220));
    CHECK(SliceAt("iconbase_dark_96", 508, 264));
    CHECK(TextAt("Would you like to keep playing?", 632, 286, 40));
    // The preview carries the mockup's link series, "you won 3–1", after the sub line.
    CHECK(TextAt("Link Battle with Kai \xC2\xB7 you won 3\xE2\x80\x93" "1", 634, 336, 22));
    CHECK(SliceAt("again_904x104_sel", 508, 396));
    CHECK(SliceAt("again_904x104", 508, 522));
    CHECK(TextAt("Play with the same rules", 569, 417.5f, 32));
    CHECK(TextAt("Play with different rules", 569, 543.5f, 32));
    CHECK(SliceAt("tick_busy_34", 528, 683));
    CHECK(TextAt("Kai is choosing too", 574, 700 - 12, 24));
    CHECK(HasHit(T::Button::A) && HasHit(T::Button::B));

    Preview("cant");
    RecordScreen([](UI::Canvas &c) { DrawOnlineAgain(c, s_againDraw); });
    CheckList("15 cant");
    CHECK(SliceAt("again_904x104_off", 508, 396, 0, 191));
    CHECK(SliceAt("again_904x104_sel", 508, 522));
    CHECK(Find(UI::Record::OpText2, "Can\xE2\x80\x99t participate") != nullptr);

    Preview("cancel");
    RecordScreen([](UI::Canvas &c) { DrawOnlineAgain(c, s_againDraw); });
    CheckList("16 cancel");
    CHECK(SliceAt("card_again_1000x560", 460, 220, 0, 56));
    CHECK(SliceAt("card_cancel_760x330", 580, 335));
    CHECK(SliceAt("yesno_320x72_sel", 628, 557));
    CHECK(SliceAt("yesno_320x72", 972, 557));
    CHECK(TextAt("Would you like to cancel the battle?", 960 - 332, 397, 38));   // centred on 960 in a 664 box
    // Only the card's own chips take taps (the dimmed card's don't): A OK and B Back.
    CHECK(s_hits.size() == 2);
}

// A box Pokemon's level from EXP (trade cards, owner 19 Dec): each growth rate's level-100 total
// and the step at a boundary.
static void TestLevels()
{
    const u32 at100[6] = { 1000000, 600000, 1640000, 1059860, 800000, 1250000 };
    for (u8 g = 0; g < 6; g++)
    {
        CHECK(LevelForExp(g, at100[g]) == 100);
        CHECK(LevelForExp(g, at100[g] - 1) == 99);
        CHECK(LevelForExp(g, 0) == 1);
    }
    CHECK(LevelForExp(0, 125) == 5 && LevelForExp(0, 124) == 4);   // Medium Fast: n^3
    CHECK(LevelForExp(3, 179) == 6 && LevelForExp(3, 178) == 5);   // Medium Slow (Popplio) Lv.6 at 179
    CHECK(LevelForExp(6, 1000) == 0);

    // The Party card's EXP bar: what is left to the next level, and the part done.
    u32 left = 1;
    float frac = -1.f;
    for (u8 g = 0; g < 6; g++)
        for (int level = 1; level < 100; level++)
        {
            ExpProgress(g, level, 0, left, frac);
            const u32 whole = left;                 // nothing done: the level's whole span
            CHECK(whole > 0 && frac == 0.f);
            // At the end of the span the next level has been reached: the level function agrees.
            u32 end = 0;
            while (LevelForExp(g, end) <= level) end += end < 1000 ? 1 : 97;
            ExpProgress(g, level, end, left, frac);
            CHECK(left == 0 && frac == 1.f);
        }
    ExpProgress(0, 5, 170, left, frac);       // Medium Fast: 125 to 216
    CHECK(left == 46 && frac > 0.49f && frac < 0.50f);
    ExpProgress(3, 1, 3, left, frac);         // Medium Slow, level 1: from 0, not from its -54
    CHECK(left == 6 && frac > 0.33f && frac < 0.34f);
    ExpProgress(0, 100, 1000000, left, frac);
    CHECK(left == 0 && frac == 1.f);
    ExpProgress(0xFF, 20, 9000, left, frac);  // the table can't be read: no text, an empty bar
    CHECK(left == 0 && frac == 0.f);
}

int main()
{
    TestLevels();
    TestRules();
    TestTeam();
    TestReady();
    TestAgain();
    TestNotice();
    if (s_failures == 0) std::printf("online_battle_draw_test: all passed\n");
    return s_failures == 0 ? 0 : 1;
}
