#include "Screens/ShopStyled.hpp"

#include "Screens/ChoiceStyled.hpp"
#include "Screens/MenuParts.hpp"
#include "UI/Slices.hpp"

namespace OneScreen
{
namespace Screens
{
    using namespace MenuParts;

    // 1080p mockup px.
    struct ShopSkin { float panelW, x, w, bagX, moneyW, bagW, arrowX, cardX, textW; };
    static constexpr ShopSkin EdgeShop = { 900.f, 1088.f, 776.f, 1537.f, 435.f, 327.f, 1454.f, 1076.f, 712.f };
    static constexpr ShopSkin HoneyShop = { 832.f, 1092.f, 728.f, 1514.f, 408.f, 306.f, 1434.f, 1080.f, 664.f };
    static constexpr float PanelX = 1040.f, PanelY = 35.f, PanelH = 730.f, InfoY = 59.f, InfoH = 56.f;
    static constexpr float RowY = 131.f, RowStep = 84.f, RowMid = 36.f, CardY = 790.f, CardMid = 916.f, CardRoom = 208.f;
    static constexpr float AmountX = 429.f, AmountY = 565.f, AmountW = 360.f, AmountH = 200.f, AmountMid = 609.f;
    static constexpr float InTime = 0.22f, FadeTime = 0.15f, MoveTime = 0.12f;
    static constexpr int Rows = 7;

    static const ShopSkin &SkinOf(bool honey) { return honey ? HoneyShop : EdgeShop; }
    static void Own(const Pen &pen, bool honey, const char *name, float x, float y, float alpha = 1.f)
    {
        char full[48];
        std::snprintf(full, sizeof(full), "%s%s", honey ? "hc_" : "", name);
        pen.Slice(full, x, y, alpha);
    }
    static float Part(float t, float length) { return std::max(0.f, std::min(1.f, t / length)); }
    static float Out(float t) { return 1.f - std::pow(1.f - t, 3.f); }

    bool ShopAmountUp(const ShopView &v) { return !v.amount.empty() && !v.asking; }
    bool ShopCardUp(const ShopView &v) { return !v.description.empty() && !v.talking; }

    bool ShopPageMoving(const ShopView &v, const ShopClock &c)
    {
        return c.page < InTime + 0.02f || (ShopCardUp(v) && c.card < FadeTime + 0.02f) || (c.from >= 0 && c.moved < MoveTime + 0.02f);
    }
    bool ShopAmountMoving(const ShopView &v, const ShopClock &c) { return ShopAmountUp(v) && c.amount < FadeTime + 0.02f; }

    static void Row(const Pen &pen, const Tone &k, float w, const std::string &name, const std::string &price, float sel, bool waiting)
    {
        const bool gold = sel >= 0.5f;
        const Color c = gold ? k.ink : White;
        if (sel < 1.f) Own(pen, k.honey, "bl_row", 0.f, 0.f);
        if (sel > 0.f) Own(pen, k.honey, waiting ? "bl_row_gold" : "bl_row_gold_sel", 0.f, 0.f, sel);
        const float priceW = Mid(pen, price, w - 92.f, RowMid, Bare(O2(30.f), gold), c, k.ink, 220.f, 20.f, DZ::Align::Right);
        Mid(pen, name, 44.f, RowMid, Bare(O2(32.f), gold), c, k.ink, std::min(w - 260.f, w - 92.f - priceW - 20.f - 44.f), 20.f);
        if (!price.empty()) Own(pen.At(w - 80.f, 20.f).Scaled(0.8f, 0.f, 0.f), k.honey, "bl_talk_coin", 0.f, 0.f);
    }

    void DrawShopPage(UI::Canvas &canvas, const ShopView &v, bool honey, const ShopClock &c)
    {
        if (!UI::Slices::On(canvas)) return;
        DZ::Begin(canvas);
        const Tone &k = honey ? HoneyTone : EdgeTone;
        const ShopSkin &s = SkinOf(honey);
        const Pen side = Pen(canvas).At(-DZ::PictureLeft(), 0.f);
        const float in = Out(Part(c.page, InTime));
        const Pen solid = side.At(c.reduced ? 0.f : 60.f * (1.f - in), 0.f), pen = solid.Faded(in);
        ListPanel(pen, 9, PanelX, PanelY, s.panelW, honey);

        const Font coins{ 32.f, 1000, false, 2.6f, 3.f, 0.f };
        InfoRow(pen, k, s.x, InfoY, s.moneyW, InfoH);
        // Not faded: the money window goes in the frame the page comes, and the money is always there to read.
        Own(solid, honey, "bl_talk_coin", s.x + 18.f, InfoY + 8.f);
        Mid(solid, v.money, s.x + 72.f, 87.f, coins, White, k.ink, s.moneyW - 96.f, 20.f);
        InfoRow(pen, k, s.bagX, InfoY, s.bagW, InfoH);
        const float bag = Mid(pen, v.inBag, s.bagX + s.bagW - 24.f, 87.f, O2(28.f), White, k.ink, 100.f, 18.f, DZ::Align::Right);
        Label(pen, k, TR("shop.in_bag", "IN BAG", "Shop, over the list: how many of this item the Bag has, capitals. Max 13"), s.bagX + 24.f, 88.f,
              std::min(160.f, s.bagW - 48.f - bag - 12.f));

        const bool waiting = v.asking || !v.amount.empty();
        const float moved = c.from >= 0 && c.from != v.cursor ? Out(Part(c.moved, MoveTime)) : 1.f;
        for (int i = 0; i < Rows && i < (int)v.names.size(); i++)
            Row((waiting && i != v.cursor ? pen.Faded(0.45f) : pen).At(s.x, RowY + RowStep * i), k, s.w, v.names[i],
                i < (int)v.prices.size() ? v.prices[i] : std::string(), i == v.cursor ? moved : i == c.from ? 1.f - moved : 0.f, waiting);
        if (v.above) Own(pen, honey, "bl_talk_prev", s.arrowX, 15.f);
        if (v.below) Own(pen, honey, "bl_talk_next", s.arrowX, 745.f);

        if (!ShopCardUp(v)) return;
        const Pen card = side.Faded(Part(c.card, FadeTime));
        Own(card, honey, "bl_card", s.cardX, CardY);
        std::string text = v.description;
        for (char &ch : text) if (ch == '\n' || ch == '\r') ch = ' ';
        const Flow f = Wrap(Font{ 32.f, 800, false, 2.2f, 2.f, 0.f }, text, s.textW, 6, 1.32f, 10.f, CardRoom);
        Put(card, f, s.cardX + 44.f, CardMid - f.Height() / 2.f, White, k.ink);
    }

    void DrawShopAmount(UI::Canvas &canvas, const ShopView &v, bool honey, const ShopClock &c)
    {
        if (!ShopAmountUp(v) || !UI::Slices::On(canvas)) return;
        DZ::Begin(canvas);
        const Color ink = honey ? HoneyTone.ink : EdgeTone.ink;
        const Pen pen = Pen(canvas).Faded(Part(c.amount, FadeTime));
        Own(pen, honey, "b_amount", AmountX, AmountY);
        pen.Arrow(true, AmountMid, 582.f + 0.44f * 36.f, 36.f, Gold);
        pen.Arrow(false, AmountMid, 727.f + 0.44f * 36.f, 36.f, Gold);
        {
            const Font big = O3(58.f, false), small = O3(38.f, false);
            const float sign = P::TextWidth("\xC3\x97", small), x = AmountMid - (sign + 6.f + P::TextWidth(v.amount, big)) / 2.f, base = 641.f + 0.329f * 58.f;
            pen.Text("\xC3\x97", x, base, small, White, ink, DZ::Anchor::Baseline);
            pen.Text(v.amount, x + sign + 6.f, base, big, White, ink, DZ::Anchor::Baseline);
        }
        if (v.total.empty()) return;
        const Font f = P::Fit(O2(32.f), v.total, 270.f, 20.f);
        const float x = AmountMid - (42.f + P::TextWidth(v.total, f)) / 2.f;
        Own(pen.At(x, 695.f - 16.f).Scaled(0.8f, 0.f, 0.f), honey, "bl_talk_coin", 0.f, 0.f);
        pen.Text(v.total, x + 42.f, 695.f, f, White, ink, DZ::Anchor::Mid);
    }

    static float BackX(void) { return DZ::PictureLeft() + 48.f; }
    static std::string BackLabel(void) { return TR("prompt.back", "Back", "Button hint beside B: go back. Max 10"); }
    void DrawShopBack(UI::Canvas &canvas)
    {
        if (!UI::Slices::On(canvas)) return;
        DZ::Begin(canvas);
        Pen(canvas).Chip(BackX(), 54.f, UI::Theme::Button::B, BackLabel());
    }
    UI::Rect ShopBackBox(void) { return DZ::LayerRect(BackX() - 4.f, 50.f, P::ChipWidth(BackLabel()) + 8.f, 54.f); }

    UI::Rect ShopPageBox(void) { return DZ::LayerRect(1020.f - DZ::PictureLeft(), 0.f, 940.f, 1080.f); }
    UI::Rect ShopAmountBox(void) { return DZ::LayerRect(410.f, 550.f, 400.f, 235.f); }

    ShopTap ShopTapAt(const ShopView &v, bool honey, float x, float y, int &row)
    {
        row = -1;
        const ShopSkin &s = SkinOf(honey);
        x = x * 4.5f + 60.f;
        y *= 4.5f;
        if (ShopAmountUp(v))
        {
            if (x < AmountX || x >= AmountX + AmountW || y < AmountY || y >= AmountY + AmountH) return ShopTap::None;
            return y < AmountY + 52.f ? ShopTap::Up : y >= AmountY + AmountH - 50.f ? ShopTap::Down : ShopTap::Ok;
        }
        x += DZ::PictureLeft();
        if (x < PanelX || x >= PanelX + s.panelW || y < PanelY - 20.f || y >= PanelY + PanelH + 20.f || v.cursor < 0) return ShopTap::None;
        const int n = std::min(Rows, (int)v.names.size());
        // The arrows and just beside the rows. The money, and the empty panel under a short list, are only to look at.
        if (y < InfoY) return v.above ? ShopTap::Up : ShopTap::None;
        if (y < InfoY + InfoH) return ShopTap::None;
        if (y < RowY) return v.above || v.cursor > 0 ? ShopTap::Up : ShopTap::None;
        const float end = RowY + RowStep * n - 12.f;
        if (y >= end) return v.below || (v.cursor < n - 1 && y < end + 60.f) ? ShopTap::Down : ShopTap::None;
        if (x < s.x || x >= s.x + s.w) return ShopTap::None;
        row = std::min(n - 1, (int)((y - RowY) / RowStep));
        return ShopTap::Row;
    }
}
}
