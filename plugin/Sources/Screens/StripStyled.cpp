#include "Screens/StripStyled.hpp"

#include "Screens/BattlePanelParts.hpp"
#include "Screens/PartyParts.hpp"

namespace OneScreen
{
namespace Screens
{
    using namespace BattlePanelParts;

    static constexpr float StripW = 520.f, OwnH[2] = { 78.f, 80.f }, FoeH = 68.f, RoyalRight = 634.f;   // [Honeycomb]
    static constexpr float OwnY[2][2] = { { 990.f, 960.f }, { 894.f, 864.f } }, FoeY[2][2] = { { 26.f, 30.f }, { 112.f, 116.f } };   // [upper / lower][Honeycomb]
    static constexpr Color LevelWord = Rgb(0xFF, 0xD2, 0x3F), LevelInk = Rgb(0xFF, 0xE6, 0x80);

    static bool IsFoe(Strip s) { return s == Strip::Foe || s == Strip::Foe2; }

    bool StripsMoving(const StripClock &c) { return c.shown < 0.42f; }

    // The gauge with the condition's colour round it, and the white bar HP leaves behind as it drains.
    static void Bar(const Pen &pen, const StripView &v, bool honey, float x, float y, float w)
    {
        const Status st = StatusFor(v.status);
        if (!st.text.empty())
        {
            const float ring = Even(4.f, 1.f);
            pen.Fill(x - ring, y - ring, w + 2.f * ring, 18.f + 2.f * ring, 7.f + ring, st.fill);
        }
        const float all = v.maxHp != 0 ? v.maxHp : 1.f, now = v.maxHp != 0 ? std::min(1.f, v.hp / all) : 0.f, lag = std::min(1.f, v.lagHp / all);
        pen.Gauge(x, y, w, 18.f, now, honey ? P::Look::Honeycomb : P::Look::Edge);
        if (lag > now) pen.Fill(x + 4.f + (w - 8.f) * now, y + 4.f, (w - 8.f) * (lag - now), 10.f, 2.f, Rgb(0xFF, 0xFF, 0xFF, 0xE6));
    }
    // Name, star and level in one line between x and right.
    static void Names(const Pen &pen, const StripView &v, float x, float right, float mid, const Font &name, float least, const Font &level, float word)
    {
        const float star = v.shiny ? 37.f : 0.f;
        pen.Level(v.level, right, mid - level.size / 2.f, level, word, LevelWord, LevelInk, Navy);
        const float w = Mid(pen, v.name, x, mid, name, White, Navy, right - Pen::LevelWidth(v.level, level, word) - 15.f - star - x, least);
        if (v.shiny) pen.Slice("bl_star", x + w + 7.f, mid - 15.f);
    }
    // Condition and Pokerus beside a strip: to the right from `x`, or to the left.
    static void Marks(const Pen &pen, const StripView &v, float x, float mid, bool toLeft)
    {
        const Status st = StatusFor(v.status);
        if (!st.text.empty())
        {
            const float w = StatusWidth(st);
            StatusPill(pen, 1.f, st, toLeft ? x - w : x, mid - 20.f);
            x += toLeft ? -w - 14.f : w + 14.f;
        }
        if (v.pokerus != 0) PartyParts::Pokerus(pen, v.pokerus, toLeft ? x - PartyParts::PokerusWidth(v.pokerus, 28.f) : x, mid - 14.f, 28.f);
    }

    static void Slim(const Pen &pen, const StripView &v, bool honey, bool own, float X, float Y)
    {
        const float H = own ? OwnH[honey] : FoeH, x = X + (honey ? 34.f : own ? 30.f : 46.f), right = X + StripW - (honey ? 26.f : own ? 46.f : 30.f);
        if (own && v.active) pen.Slice(honey ? "hc_bl_strip_own_act" : "bl_strip_own_act", X, Y);
        char slice[24];
        std::snprintf(slice, sizeof(slice), "%sbl_strip_%s", honey ? "hc_" : "", own ? "own" : "foe");
        pen.Slice(slice, X, Y);
        Names(pen, v, x, right, Y + (own ? 27.f : 24.f), Ol(29.f), 18.f, Ol(27.f), 19.f);
        const float bar = Y + (own ? 47.f : 43.f), end = right - (own && !honey ? 8.f : 0.f);
        Bar(pen, v, honey, x, bar, own ? end - 118.f - x : right - x);
        if (own) pen.Count(v.hp, v.maxHp, end, bar + 9.f - 13.f, Ol(26.f), 18.f, Navy, true);
        Marks(pen, v, own ? X + StripW + (honey ? 16.f : 6.f) : X - (honey ? 14.f : 8.f), Y + H / 2.f, !own);
    }

    // It covers the game's own small bar, up to the score medal. That end stays where it is on every picture; the other follows the edge.
    // Edge's top at 908: at 926 the tops of the game's name and level showed above it (about 17 px, picture review).
    static void Royal(const Pen &pen, const StripView &v, bool honey, float left)
    {
        const float X = left + (honey ? 38.f : 0.f), Y = honey ? 922.f : 908.f, W = RoyalRight - X, x = X + (honey ? 46.f : 38.f);
        const float right = RoyalRight - (honey ? 34.f : 28.f), end = right - (honey ? 0.f : 24.f);
        const char *const names[2][2] = { { "bl_strip_royal", "bl_strip_royal_act" }, { "hc_bl_strip_royal", "hc_bl_strip_royal_act" } };
        if (v.active) pen.H3(names[honey][1], X, Y, W, 60.f, 80.f);
        pen.H3(names[honey][0], X, Y, W, 60.f, 80.f);
        Names(pen, v, x, right - (honey ? 0.f : 6.f), Y + 32.f, Font{ 34.f, 1000, false, 3.f, 4.f, 0.f }, 20.f, Font{ 33.f, 1000, false, 3.f, 4.f, 0.f }, 22.f);
        Bar(pen, v, honey, x, Y + 56.f, end - x);
        pen.Count(v.hp, v.maxHp, x, Y + 101.f - 16.5f, Font{ 33.f, 1000, false, 3.f, 4.f, 0.f }, 22.f, Navy, false);
        // Pokerus last, the condition before it.
        float at = right - (honey ? 6.f : 46.f);
        if (v.pokerus != 0)
        {
            at -= PartyParts::PokerusWidth(v.pokerus, 28.f);
            PartyParts::Pokerus(pen, v.pokerus, at, Y + 87.f, 28.f);
            at -= 14.f;
        }
        const Status st = StatusFor(v.status);
        if (!st.text.empty()) StatusPill(pen, 1.f, st, at - StatusWidth(st), Y + 80.f);
    }

    void DrawStrip(UI::Canvas &canvas, Strip which, const StripView &v, bool honey, const StripClock &c)
    {
        const float t = std::max(0.f, std::min(1.f, c.shown / 0.4f)), in = 1.f - std::pow(1.f - t, 3.f);
        if (t <= 0.f) return;
        DZ::Begin(canvas);
        const bool foe = IsFoe(which), upper = which == Strip::Own2 || which == Strip::Foe2;
        const float away = c.reduced ? 0.f : 1.f - in, left = DZ::PictureLeft();
        const Pen pen = Pen(canvas).At(honey ? 0.f : (foe ? 560.f : -660.f) * away, honey ? (foe ? -40.f : 40.f) * away : 0.f).Faded(std::min(1.f, c.reduced ? in : 2.f * in));
        if (which == Strip::Royal) Royal(pen, v, honey, left);
        else if (foe) Slim(pen, v, honey, false, (honey ? 1880.f : 1920.f) - StripW - left, FoeY[upper][honey]);
        else Slim(pen, v, honey, true, left + (honey ? 40.f : 0.f), OwnY[upper][honey]);
    }

    UI::Rect StripBox(Strip which)
    {
        const float left = DZ::PictureLeft();
        switch (which)
        {
        case Strip::Own:  return DZ::LayerRect(left, 940.f, 880.f, 140.f);
        case Strip::Own2: return DZ::LayerRect(left, 844.f, 880.f, 140.f);
        case Strip::Foe:  return DZ::LayerRect(1076.f - left, 8.f, 844.f, 100.f);
        case Strip::Foe2: return DZ::LayerRect(1076.f - left, 94.f, 844.f, 100.f);
        default:          return DZ::LayerRect(left, 878.f, 654.f - left, 202.f);
        }
    }
}
}
