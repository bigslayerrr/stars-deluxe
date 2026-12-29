#include "Screens/TitleStyled.hpp"

#include "Screens/MenuParts.hpp"
#include "UI/Entrance.hpp"

namespace OneScreen
{
namespace Screens
{
    using namespace MenuParts;
    using UI::Theme::Button;

    // 1080p mockup px, in the picture's middle at every width.
    static constexpr float CardX = 370.f, CardY = 372.f, CardW = 1180.f, CardH = 300.f;
    static constexpr float EntryH = 84.f, EntryStep = 102.f, Middle = 960.f;
    static constexpr float InTime = 0.25f, Step = 0.06f, MoveTime = 0.12f, Rise = 30.f;
    static constexpr Color Violet = Rgb(0xB9, 0xB0, 0xFF), Lilac = Rgb(0xD9, 0xD2, 0xFF);

    static bool Has(const TitleView &v, int i) { return i == 0 ? !v.player.empty() : !v.entries[i - 1].empty(); }
    static float EntryX(bool honey) { return honey ? 640.f : 648.f; }
    static float EntryW(bool honey) { return honey ? 640.f : 624.f; }
    // Entry 1 or 2: under the card, or higher without one; an entry that isn't there leaves no gap.
    static float EntryY(const TitleView &v, int i)
    {
        return (Has(v, 0) ? 726.f : 560.f) + (i == 2 && Has(v, 1) ? EntryStep : 0.f);
    }
    static float HintY(const TitleView &v) { return Has(v, 0) ? 942.f : 780.f; }

    int TitleChosen(const TitleView &v)
    {
        return v.cursor >= 0 && v.cursor <= 2 && Has(v, v.cursor) ? v.cursor : -1;
    }

    static void Slice(const Pen &pen, bool honey, const char *name, float x, float y, float alpha = 1.f)
    {
        char full[48];
        std::snprintf(full, sizeof(full), "%s%s", honey ? "hc_" : "", name);
        pen.Slice(full, x, y, alpha);
    }

    static void Info(const Pen &pen, const Tone &k, const std::string &label, const std::string &value, float y)
    {
        const float x = 1118.f, w = 384.f, h = 76.f, r = k.honey ? h / 2.f : 12.f, mid = y + h / 2.f;
        pen.Fill(x, y, w, h, r, Rgb(10, 8, 44, 0x80));
        pen.Ring(x, y, w, h, r, 2.f, Rgb(0xFF, 0xFF, 0xFF, 0x1F));
        const float used = Mid(pen, value, 1474.f, mid, Font{ 36.f, 1000, false, 2.6f, 3.f, 0.f }, White, k.ink, 200.f, 20.f, DZ::Align::Right);
        Mid(pen, UI::Theme::Upper(label), 1146.f, mid, Font{ 23.f, 1000, false, 2.2f, 2.f, 1.f }, Violet, k.ink, 280.f - used, 13.f);
    }

    static void Card(const Pen &pen, const Tone &k, const TitleView &v, float sel)
    {
        if (sel < 1.f) Slice(pen, k.honey, "t_card_1180x300", CardX, CardY);
        if (sel > 0.f) Slice(pen, k.honey, "t_card_1180x300_sel", CardX, CardY, sel);
        Slice(pen, k.honey, "f_corner", 1458.f, 314.f);
        Slice(pen, k.honey, "t_view_236", 416.f, 406.f);

        const bool gold = sel >= 0.5f;
        const Font word = P::Fit(O2(32.f, true), v.proceed, 640.f, 20.f);
        const float w = std::round(P::TextWidth(v.proceed, word) + 104.f);
        const char *tag = k.honey ? "hc_bl_talk_row" : "bl_talk_row", *tagSel = k.honey ? "hc_bl_talk_row_sel" : "bl_talk_row_sel";
        if (sel < 1.f) pen.H3(tag, 676.f, 340.f, w, 40.f, 40.f);
        if (sel > 0.f) pen.H3(tagSel, 676.f, 340.f, w, 40.f, 40.f, sel);
        pen.Text(v.proceed, 676.f + w / 2.f, 373.f, Bare(word, gold), gold ? DZ::OnGold : White, k.ink, DZ::Anchor::Mid, DZ::Align::Center);

        Mid(pen, v.player, 696.f, 476.f, Font{ 60.f, 1000, true, 3.4f, 5.f, 0.f }, White, k.ink, 380.f, 34.f);
        if (!v.place.empty())
        {
            pen.Slice("t_pin_32x38", 698.f, 542.f);
            Mid(pen, v.place, 744.f, 562.f, O2(32.f), Lilac, k.ink, 350.f, 20.f);
        }
        if (!v.dex.empty()) Info(pen, k, v.dexLabel, v.dex, 444.f);
        Info(pen, k, v.timeLabel, v.time, v.dex.empty() ? 490.f : 536.f);
    }

    static void Entry(const Pen &pen, const Tone &k, const TitleView &v, int i, float sel)
    {
        const float x = EntryX(k.honey), y = EntryY(v, i), w = EntryW(k.honey);
        if (sel < 1.f) pen.Slice(k.honey ? "hc_t_row_640x84" : "t_row_624x84", x, y);
        if (sel > 0.f) pen.Slice(k.honey ? "hc_p_opt_640x84_gold_sel" : "p_opt_624x84_gold_sel", x, y, sel);
        const bool gold = sel >= 0.5f;
        pen.Slice(i == 1 ? gold ? "t_gift_48_dark" : "t_gift_48" : gold ? "t_cup_48_dark" : "t_cup_48", x + 50.f, y + 18.f);
        Mid(pen, v.entries[i - 1], 976.f, y + 42.f, Bare(Font{ 36.f, 1000, true, 2.6f, 3.f, 0.f }, gold), gold ? DZ::OnGold : White, k.ink,
            w - 220.f, 18.f, DZ::Align::Center);
    }

    bool TitleStandIn(const std::string &text)
    {
        size_t i = 0;
        while (i < text.size())
        {
            const unsigned char c = (unsigned char)text[i];
            if (c >= '0' && c <= '9')
                i++;
            else if (c == 0xEF && i + 2 < text.size() && (unsigned char)text[i + 1] == 0xBC
                     && (unsigned char)text[i + 2] >= 0x90 && (unsigned char)text[i + 2] <= 0x99)
                i += 3;
            else
                return false;
        }
        return !text.empty();
    }

    void DrawTitleMenu(UI::Canvas &canvas, const TitleView &v, bool honey, const TitleClock &c)
    {
        if (!UI::Slices::On(canvas)) return;
        // The app's own entrance would come on top of this one, and under Reduced and Off too. At rest the tag goes back
        // to the menu's own, so it leaves as it always did.
        const bool own = c.reduced || c.still || c.shown < InTime + 2.f * Step;
        canvas.Page(70, own ? (u8)UI::Entrance::PageInstant : 0);
        DZ::Begin(canvas);
        const Tone &k = honey ? HoneyTone : EdgeTone;
        const int chosen = TitleChosen(v);
        const float p = c.from < 0 || c.from == chosen ? 1.f : Ease(c.still, c.moved, 0.f, MoveTime);
        const auto sel = [&](int i) { return i == chosen ? p : i == c.from ? 1.f - p : 0.f; };
        // Part 0 the card, 1 and 2 what stands below it: each a little later, from a little lower.
        const auto part = [&](int i) {
            const float in = Ease(c.still, c.shown, Step * (float)i, InTime);
            return Pen(canvas).At(0.f, c.reduced ? 0.f : Rise * (1.f - in)).Faded(in);
        };
        if (Has(v, 0)) Card(part(0), k, v, sel(0));
        for (int i = 1; i <= 2; i++) if (Has(v, i)) Entry(part(i), k, v, i, sel(i));

        const std::string a = TR("prompt.choose", "Choose", "Button hint beside A: choose this. Max 10");
        const std::string b = TR("prompt.back", "Back", "Button hint beside B: go back. Max 10");
        const float wa = P::ChipWidth(a, 22.f), wb = P::ChipWidth(b, 22.f), x = Middle - (wa + 14.f + wb) / 2.f;
        const Pen last = part(2);
        last.Chip(x, HintY(v), Button::A, a, 22.f);
        last.Chip(x + wa + 14.f, HintY(v), Button::B, b, 22.f);
    }

    bool TitleMenuMoving(const TitleClock &c)
    {
        if (c.still) return false;
        return c.shown < InTime + 2.f * Step + 0.02f || (c.from >= 0 && c.moved < MoveTime + 0.02f);
    }

    int TitleHit(const TitleView &v, bool honey, float x, float y)
    {
        const float px = (x + DZ::Left) * DZ::Scale, py = y * DZ::Scale;
        const auto in = [&](float l, float t, float w, float h) { return px >= l - 4.f && px < l + w + 4.f && py >= t - 4.f && py < t + h + 4.f; };
        if (Has(v, 0) && in(CardX, CardY, CardW, CardH)) return 0;
        for (int i = 1; i <= 2; i++)
            if (Has(v, i) && in(EntryX(honey), EntryY(v, i), EntryW(honey), EntryH)) return i;
        return -1;
    }

    UI::Rect TitleMenuBox(void) { return DZ::LayerRect(350.f, 310.f, 1260.f, 690.f); }
}
}
