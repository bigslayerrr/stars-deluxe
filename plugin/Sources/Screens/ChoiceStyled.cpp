#include "Screens/ChoiceStyled.hpp"

#include "Screens/MenuParts.hpp"
#include "UI/Slices.hpp"

namespace OneScreen
{
namespace Screens
{
    using namespace MenuParts;

    // 1080p mockup px: a row 66 high every 76, 28 above the first and below the last; the panel's foot over the text box.
    static constexpr float RowH = 66.f, Pitch = 76.f, Side = 30.f, Top = 28.f, Foot = 765.f, ShopRight = 789.f;
    static constexpr Color Dark = Rgb(0x3A, 0x24, 0x00);

    struct ChoiceLayout { int count = 0, tall = 1; float x = 0.f, y = 0.f, w = 0.f, rowW = 0.f, k = 1.f; };

    static ChoiceLayout LayoutOf(const ChoiceView &v, bool honey)
    {
        ChoiceLayout l;
        l.count = (int)v.labels.size();
        float text = 0.f;
        for (const std::string &s : v.labels) text = std::max(text, P::TextWidth(s, O2(36.f, true)));
        // Steps of 60: Edge's stripes then meet where the panel's two halves do (Panel).
        l.rowW = std::max(300.f, std::min(v.shop ? 600.f : 900.f, std::ceil((text + 104.f) / 60.f) * 60.f));
        l.w = l.rowW + 2.f * Side;
        // More rows than fit: all of them smaller, as today.
        l.tall = std::max(1, std::min(l.count, v.shop ? 7 : 9));
        l.k = l.count > l.tall ? (float)l.tall / l.count : 1.f;
        l.x = v.shop ? ShopRight - l.w : honey ? 1882.f - l.w : 1928.f - l.w;
        l.y = Foot - (l.tall * Pitch + 46.f);
        return l;
    }

    // The panel is one picture per height. Honeycomb's keeps its ends and stretches between them; Edge's is the left
    // part and the right end of the 960 px wide one, so its stripes keep their slant.
    void ListPanel(const Pen &pen, int tall, float x, float y, float w, bool honey)
    {
        char name[32];
        std::snprintf(name, sizeof(name), "%sbl_talk_list_%d", honey ? "hc_" : "", tall);
        if (honey) { pen.H3(name, x, y, w, 40.f, 40.f); return; }
        const float end = 60.f;
        pen.Part(name, x, y, 0.f, w - end);
        pen.Part(name, x + w - 960.f, y, 960.f - end, 960.f);
    }

    static float Out(float t) { t = std::max(0.f, std::min(1.f, t)); return 1.f - std::pow(1.f - t, 3.f); }
    static constexpr float InTime = 0.22f, Step = 0.06f, MoveTime = 0.12f;

    bool ChoicesMoving(const ChoiceView &v, const ChoiceClock &c)
    {
        return c.shown < InTime + Step * (float)v.labels.size() + 0.02f || (c.from >= 0 && c.moved < MoveTime + 0.02f);
    }

    void DrawChoices(UI::Canvas &canvas, const ChoiceView &v, bool honey, const ChoiceClock &c)
    {
        if (v.labels.empty() || !UI::Slices::On(canvas)) return;
        DZ::Begin(canvas);
        const Tone &k = honey ? HoneyTone : EdgeTone;
        const ChoiceLayout l = LayoutOf(v, honey);
        const float in = Out(c.shown / InTime), way = v.shop ? -1.f : 1.f;
        const Pen pen = Pen(canvas).At((v.shop ? 0.f : -DZ::PictureLeft()) + (c.reduced ? 0.f : 60.f * way * (1.f - in)), 0.f).Faded(in);
        ListPanel(pen, l.tall, l.x, l.y, l.w, honey);
        const std::string row = honey ? "hc_bl_talk_row" : "bl_talk_row", gold = row + "_sel";
        const float w = l.rowW / l.k, cap = 40.f;
        const float moved = c.from >= 0 && c.from != v.cursor ? Out(c.moved / MoveTime) : 1.f;
        for (int i = 0; i < l.count; i++)
        {
            const float q = Out((c.shown - Step * (float)i) / InTime);
            if (q <= 0.f) continue;
            const Pen at = pen.At(l.x + Side + (c.reduced ? 0.f : 36.f * way * (1.f - q)), l.y + Top + (float)i * Pitch * l.k).Scaled(l.k, 0.f, 0.f).Faded(q);
            const float sel = i == v.cursor ? moved : i == c.from ? 1.f - moved : 0.f;
            if (sel < 1.f) at.H3(row.c_str(), 0.f, 0.f, w, cap, cap);
            if (sel > 0.f) at.H3(gold.c_str(), 0.f, 0.f, w, cap, cap, sel);
            const bool lit = sel >= 0.5f;
            Mid(at, v.labels[i], 50.f, RowH / 2.f, Bare(O2(36.f, true), lit), lit ? Dark : White, k.ink, w - 92.f, 20.f);
        }
        const float cx = l.x + l.w / 2.f - 22.f;
        if (v.above) pen.Slice(honey ? "hc_bl_talk_prev" : "bl_talk_prev", cx, l.y - 20.f);
        if (v.below) pen.Slice(honey ? "hc_bl_talk_next" : "bl_talk_next", cx, Foot - 20.f);
    }

    ChoiceRows ChoiceRowsFor(const ChoiceView &v, bool honey)
    {
        const ChoiceLayout l = LayoutOf(v, honey);
        const float x = l.x + Side - (v.shop ? 0.f : DZ::PictureLeft());
        return ChoiceRows{ (x - 60.f) / 4.5f, (l.y + Top) / 4.5f, l.rowW / 4.5f, Pitch * l.k / 4.5f };
    }

    UI::Rect ChoiceBox(bool shop)
    {
        return shop ? DZ::LayerRect(110.f, 150.f, 700.f, 640.f) : DZ::LayerRect(880.f - DZ::PictureLeft(), 0.f, 1040.f, 800.f);
    }

    void DrawMoneyWindow(UI::Canvas &canvas, const std::string &money, bool honey)
    {
        if (money.empty() || !UI::Slices::On(canvas)) return;
        DZ::Begin(canvas);
        const Font f{ 38.f, 1000, false, 2.6f, 3.f, 0.f };
        const float w = std::round(P::TextWidth(money, f) + 118.f), h = 72.f, x = honey ? 1880.f - w : 1890.f - w, y = 40.f;
        const Pen pen = Pen(canvas).At(-DZ::PictureLeft(), 0.f);
        // Edge's runs off the picture's side.
        pen.H3(honey ? "hc_bl_talk_money" : "bl_talk_money", x, y, honey ? w : w + 60.f, 50.f, 45.f);
        pen.Slice(honey ? "hc_bl_talk_coin" : "bl_talk_coin", x + 36.f, y + h / 2.f - 20.f);
        pen.Text(money, x + 86.f, y + h / 2.f, f, White, honey ? HoneyTone.ink : EdgeTone.ink, DZ::Anchor::Mid);
    }

    UI::Rect MoneyWindowBox(void) { return DZ::LayerRect(1320.f - DZ::PictureLeft(), 20.f, 600.f, 110.f); }
}
}
