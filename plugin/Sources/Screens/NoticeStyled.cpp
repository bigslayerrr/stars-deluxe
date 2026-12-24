#include "Screens/NoticeStyled.hpp"

#include "Screens/MenuParts.hpp"

namespace OneScreen
{
namespace Screens
{
    using namespace MenuParts;

    static constexpr float Top = 48.f, Margin = 48.f, Badge = 84.f, Most = 780.f, MostBesideMenu = 560.f;
    static constexpr float NoticeIn = 0.32f, NoticeChange = 0.2f, TickIn = 0.32f, PlaceIn = 0.42f, PlaceAll = 0.6f, Leave = 0.22f;
    static constexpr Color PillText = Rgb(0x1B, 0x2A, 0x4A);

    static float Part(float t, float from, float length) { return std::max(0.f, std::min(1.f, (t - from) / length)); }
    static float Out3(float t) { return 1.f - std::pow(1.f - t, 3.f); }
    static float Gone(float leaving) { return leaving < 0.f ? 0.f : std::pow(Part(leaving, 0.f, Leave), 3.f); }
    // Past 1 and back.
    static float Pop(float t) { return t >= 1.f ? 1.f : 1.f + 2.70158f * std::pow(t - 1.f, 3.f) + 1.70158f * std::pow(t - 1.f, 2.f); }

    // --- The notice ---

    bool NoticeMoving(const NoticeView &v, const NoticeClock &c)
    {
        if (c.leaving >= 0.f) return !NoticeGone(c);
        return c.shown < NoticeIn || (c.changed >= 0.f && c.changed < TickIn) || (v.kind == NoticeKind::Busy && !c.reduced);
    }
    bool NoticeGone(const NoticeClock &c) { return c.leaving >= Leave; }

    static void Named(const Pen &pen, bool honey, const char *name, float x, float y, float w = 0.f, float cap = 0.f)
    {
        char full[40];
        std::snprintf(full, sizeof(full), "%sn_%s", honey ? "hc_" : "", name);
        if (w > 0.f) pen.H3(full, x, y, w, cap, cap);
        else pen.Slice(full, x, y);
    }

    // A sun in the badge: its rays turn while it works.
    static void Sun(const Pen &pen, float cx, float cy, float turn, Color ink)
    {
        pen.Fill(cx - 9.f, cy - 9.f, 18.f, 18.f, 9.f, ink);
        for (int i = 0; i < 8; i++)
        {
            const float a = turn + (float)i * 0.785398f, x = std::cos(a), y = std::sin(a);
            pen.Line(cx + 13.f * x, cy + 13.f * y, cx + 18.5f * x, cy + 18.5f * y, 4.5f, ink);
        }
    }

    static void One(const Pen &pen, const NoticeView &v, float right, float most, bool honey, float turn, float pop)
    {
        const Font f = honey ? Flat(30.f) : Font{ 30.f, 1000, false, 2.6f, 3.f, 0.f };
        const P::Wrapped t = P::FitWrap(f, v.text, most, 30.f, 28.f);
        const bool two = !t.line[1].empty();
        const float h = (honey ? 64.f : 72.f) + (two ? 24.f : 0.f), at = honey ? Badge + 12.f : 22.f + Badge + 12.f;
        const float textW = std::max(P::TextWidth(t.line[0], t.font), two ? P::TextWidth(t.line[1], t.font) : 0.f);
        const float w = std::round(at + textW + (honey ? 34.f : 42.f)), x = right - w, mid = Top + h / 2.f, badge = honey ? x : x + 22.f;
        const Color ink = honey ? HoneyTone.ink : EdgeTone.ink;

        if (honey) Named(pen, true, two ? "plate_88" : "plate_64", x + 42.f, Top, w - 42.f, two ? 50.f : 40.f);
        else
        {
            char name[24];
            std::snprintf(name, sizeof(name), "plate_%s_%d", v.kind == NoticeKind::Busy ? "navy" : v.kind == NoticeKind::Done ? "teal" : "red", two ? 96 : 72);
            Named(pen, false, name, x, Top, w, 40.f);
        }
        const float cx = badge + Badge / 2.f;
        Named(pen, honey, v.kind == NoticeKind::Busy ? "badge_busy" : v.kind == NoticeKind::Done ? "badge_done" : "badge_problem", badge, mid - Badge / 2.f);
        const Pen icon = pen.Scaled(pop, cx, mid);
        if (v.kind == NoticeKind::Busy) Sun(pen, cx, mid, turn, HoneyTone.ink);
        else if (v.kind == NoticeKind::Done) icon.Slice("n_i_done", cx - 24.f, mid - 24.f);
        else Named(icon, honey, "i_problem", cx - 24.f, mid - 24.f);
        const float step = t.font.size * 1.16f;
        for (int i = 0; i < (two ? 2 : 1); i++)
            pen.Text(t.line[i], x + at, two ? mid + step * ((float)i - 0.5f) : mid + 1.f, t.font, honey ? PillText : White, ink, DZ::Anchor::Mid);
    }

    void DrawNotice(UI::Canvas &canvas, const NoticeView &v, const NoticeView *before, bool besideMenu, bool honey, const NoticeClock &c)
    {
        const float in = Out3(Part(c.shown, 0.f, NoticeIn)), out = Gone(c.leaving);
        if (in <= 0.f || out >= 1.f || v.text.empty()) return;
        DZ::Begin(canvas);
        const float right = besideMenu ? (honey ? 1048.f : 1052.f + DZ::Side()) : DZ::PictureRight() - Margin;
        const float most = std::min(besideMenu ? MostBesideMenu : Most, 1920.f - 2.f * DZ::PictureLeft() - 260.f);
        const Pen pen = Pen(canvas).At(c.reduced ? 0.f : 140.f * (1.f - in), c.reduced ? 0.f : -30.f * out).Faded(std::min(1.f, 1.5f * in) * (1.f - out));
        const float change = c.changed < 0.f || before == nullptr ? 1.f : Out3(Part(c.changed, 0.f, NoticeChange));
        const float turn = c.reduced ? 0.f : c.turn * 1.570796f;
        if (change < 1.f) One(pen.Faded(1.f - change), *before, right, most, honey, turn, 1.f);
        if (change > 0.f) One(pen.Faded(change), v, right, most, honey, turn, c.changed < 0.f || c.reduced ? 1.f : Pop(Part(c.changed, 0.02f, 0.3f)));
    }

    // From the picture's top: it leaves upwards.
    UI::Rect NoticeBox(void) { return DZ::LayerRect(DZ::PictureLeft(), 0.f, 1920.f - 2.f * DZ::PictureLeft(), 160.f); }

    // --- The place tag ---

    // Down to `least`; a name wider than any we know of still stays on its plate.
    static Font FitIn(const Font &f, const std::string &text, float room, float least)
    {
        const Font fit = P::Fit(f, text, room, least);
        return P::TextWidth(text, fit) > room ? P::Fit(fit, text, room, 10.f) : fit;
    }

    bool PlaceMoving(const PlaceClock &c) { return c.leaving >= 0.f ? !PlaceGone(c) : c.shown < PlaceAll; }
    bool PlaceGone(const PlaceClock &c) { return c.leaving >= Leave; }

    void DrawPlace(UI::Canvas &canvas, const PlaceView &v, bool honey, const PlaceClock &c)
    {
        const float in = Out3(Part(c.shown, 0.f, PlaceIn)), out = Gone(c.leaving);
        if (in <= 0.f || out >= 1.f || v.line1.empty()) return;
        DZ::Begin(canvas);
        const Tone &k = honey ? HoneyTone : EdgeTone;
        const bool two = !v.line2.empty();
        const float x = DZ::PictureLeft() + Margin, h = honey ? 64.f : 72.f, at = honey ? 70.f : 92.f;
        const Font name = FitIn(honey ? Flat(32.f) : O2(34.f), v.line1, 560.f, 22.f);
        Font low = O2(25.f);
        low.weight = 900;
        low = FitIn(low, v.line2, 540.f, 18.f);
        const float nameW = std::min(560.f, P::TextWidth(v.line1, name)), lowW = two ? std::min(540.f, P::TextWidth(v.line2, low)) : 0.f;
        const float w = std::round(std::max(at + nameW + (honey ? 44.f : 60.f), two ? lowW + (honey ? 136.f : 144.f) : 0.f));
        const Pen pen = Pen(canvas).At(c.reduced ? 0.f : -140.f * (1.f - in) - 60.f * out, 0.f).Faded(std::min(1.f, 1.5f * in) * (1.f - out));
        if (two)
        {
            // It drops out from under the first.
            const float p = Out3(Part(c.shown, 0.2f, 0.3f)), lx = x + (honey ? 40.f : 46.f), ly = Top + h - 10.f;
            const Pen under = pen.At(0.f, c.reduced ? 0.f : -46.f * (1.f - p)).Faded(std::min(1.f, 1.5f * p));
            Named(under, honey, "place_low", lx, ly, std::round(lowW + 64.f), 30.f);
            under.Text(v.line2, lx + 32.f, ly + 34.f, low, honey ? HoneyTone.soft : Rgb(0xE4, 0xF2, 0xFF), k.ink, DZ::Anchor::Mid, DZ::Align::Left, 540.f);
        }
        Named(pen, honey, honey ? "plate_64" : "plate_navy_72", x, Top, w, 40.f);
        Named(pen, honey, "pin", x + (honey ? 18.f : 38.f), Top + h / 2.f - 24.f);
        pen.Text(v.line1, x + at, Top + h / 2.f + 1.f, name, honey ? PillText : White, k.ink, DZ::Anchor::Mid, DZ::Align::Left, 560.f);
        const float cx = x + w - (honey ? 1.f : 4.f), cy = Top + 2.f, bloom = c.reduced ? 1.f : std::max(0.f, Pop(Part(c.shown, 0.25f, 0.34f)));
        Bloom(pen.Scaled(bloom, cx, cy), k, 48, cx, cy, c.reduced ? in : 1.f);
    }

    UI::Rect PlaceBox(void) { return DZ::LayerRect(DZ::PictureLeft(), 12.f, 800.f, 180.f); }
}
}
