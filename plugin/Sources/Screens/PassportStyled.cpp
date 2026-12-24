#include "Screens/PassportStyled.hpp"

#include "Lang.hpp"
#include "Screens/MenuParts.hpp"
#include "UI/Slices.hpp"
#include "UI/StyleD.hpp"

namespace OneScreen
{
namespace Screens
{
    using namespace MenuParts;
    using UI::Theme::Button;

    // On a wide picture Edge's card and page stand at its two sides, as in the Party.
    static float Spread(bool honey) { return honey ? 0.f : DZ::Side(); }

    static constexpr float InTime = 0.25f, PressTime = 0.18f, FadeTime = 0.12f, PhotoTime = 0.2f, Middle = 1344.f;

    // The game's text on one line; a word split at its end ("Trainer-", "pass") whole again.
    static std::string OneLine(const std::string &text)
    {
        std::string out;
        for (char c : text)
        {
            if (c != '\n') { out += c; continue; }
            if (!out.empty() && out.back() == '-') out.pop_back();
            else out += ' ';
        }
        while (!out.empty() && out.back() == ' ') out.pop_back();
        return out;
    }
    // One of the game's labels, without the colon some languages have at its end.
    static std::string LabelOf(const std::string &text, const char *fallback)
    {
        std::string out = text.empty() ? fallback : OneLine(text);
        while (!out.empty() && (out.back() == ':' || out.back() == ' ')) out.pop_back();
        if (out.size() >= 3 && out.compare(out.size() - 3, 3, "\xEF\xBC\x9A") == 0) out.resize(out.size() - 3);
        return out;
    }

    // --- The trainer's card ---

    static void Row(const Pen &card, const Tone &k, float y, const std::string &label, const std::string &value, bool money)
    {
        const Pen row = card.At(40.f, y);
        InfoRow(row, k, 0.f, 0.f, 640.f, 76.f);
        const Font f = P::Fit(Font{ 36.f, 1000, false, 2.6f, 3.f, 0.f }, value, 260.f, 20.f);
        const float w = P::TextWidth(value, f);
        row.Text(value, 610.f, 38.f, f, White, k.ink, DZ::Anchor::Mid, DZ::Align::Right);
        // Nunito has the sign (0.6 em); the plugin's table of its widths doesn't, nor does the game's font.
        if (money) row.Text("\xE2\x82\xBD", 610.f - w - 6.f - 0.6f * f.size, 38.f, f, Gold, k.ink, DZ::Anchor::Mid);
        Mid(row, UI::Theme::Upper(label), 30.f, 38.f, Font{ 24.f, 1000, false, 2.2f, 2.f, 1.f }, k.label, k.ink, 300.f, 14.f);
    }

    // The window onto the game's own photo of the player: its middle, and the radius of the opening in the backdrop, whose rim
    // lies under the card.
    static constexpr float PhotoY = 330.f;
    static float CardX(bool honey) { return honey ? 48.f : 0.f; }
    static float PhotoX(bool honey) { return CardX(honey) + 360.f; }

    // The card's top half, over the player's name, while there is no photo: leaves, disc and ID card.
    static void TopHalf(const Pen &card, const Tone &k)
    {
        Flower(card, k, "nest", 120.f, 160.f);
        if (k.honey) card.At(228.f, 222.f).Scaled(0.8f, 0.f, 0.f).Slice("hc_p_gem_egg_330", 0.f, 0.f);
        else card.At(240.f, 216.f).Scaled(0.8f, 0.f, 0.f).Slice("p_disc_300", 0.f, 0.f);
        card.Slice("pass_card_124x92", 298.f, 290.f);
    }

    static void Card(const Pen &pen, const Tone &k, const PassportView &v, const PassportClock &c)
    {
        const PassportData &d = *v.data;
        const Pen card = pen.At(CardX(k.honey), 0.f);
        // The photo's card has the window in it. The plain one goes away over it, so the game's page never shows between them.
        if (v.photo)
        {
            card.Slice(k.honey ? "hc_pass_photo_card_720x771" : "pass_photo_card_720x800", 0.f, 154.f);
            if (v.canTake) card.Hit(221.f, 191.f, 278.f, 278.f, Button::A);     // a tap on the photo does what its hint does
        }
        const float plain = v.photo ? 1.f - Ease(false, c.photo, 0.f, PhotoTime) : 1.f;
        if (plain > 0.f)
        {
            const Pen top = card.Faded(plain);
            top.Slice(k.honey ? "hc_p_card_720x771" : "p_card_720x800", 0.f, 154.f);
            TopHalf(top, k);
        }
        Mid(card, d.found ? d.name : "?", 360.f, 526.f, Font{ 58.f, 1000, true, 3.4f, 5.f, 0.f }, White, k.ink, 620.f, 30.f, DZ::Align::Center);
        Row(card, k, 594.f, LabelOf(d.labelId, "ID No."), d.idValid ? FormatTrainerId(d.id) : "?", false);
        Row(card, k, 686.f, LabelOf(d.labelMoney, "Money"), d.moneyValid ? Lang::Thousands(d.money) : "?", d.moneyValid);
        Row(card, k, 778.f, LabelOf(d.labelTime, "Play time"), d.timeValid ? FormatPlayTime(d.hours, d.minutes) : "?", false);
        if (v.canTake)
        {
            const std::string what = LabelOf(d.labelPhoto, "Portrait Photo");
            card.Chip(360.f - P::ChipWidth(what) / 2.f, 866.f, Button::A, what);
        }
    }

    // --- The stamp page ---

    static const char *BlankOf(int page)
    {
        const int n = page + 1;
        return n >= 2 && n <= 5 ? "stamp_blank_flower" : n == 6 ? "stamp_blank_sun" : n >= 7 && n <= 11 ? "stamp_blank_book"
             : n == 14 ? "stamp_blank_lens" : n >= 12 ? "stamp_blank_star" : "stamp_blank_ball";
    }

    static void Stamp(const Pen &pen, const Tone &k, const PassportView &v, const PassportClock &c)
    {
        const std::string own = k.honey ? "hc_" : "";
        const bool earned = v.read && v.earned;
        const float press = Ease(false, c.stamped, 0.f, PressTime), fade = Ease(false, c.stamped, 0.f, FadeTime);
        // The empty place, until the stamp on it is there.
        if (!earned || press < 1.f) pen.Slice(BlankOf(v.page), 1194.f, 112.f);
        if (earned)
        {
            char name[24];
            std::snprintf(name, sizeof(name), "stamp_%02d", v.page + 1);
            const float size = c.reduced ? 1.f : 1.15f - 0.15f * press;
            pen.At(1194.f, 112.f).Scaled(size, 150.f, 150.f).Faded(press).Slice(name, 0.f, 0.f);
        }

        const std::string name = earned ? OneLine(v.data->stampName[v.page]) : std::string(), text = earned ? OneLine(v.data->stampText[v.page]) : std::string();
        if (!earned || fade < 1.f) pen.H3((own + "bl_row_grey").c_str(), 880.f, 460.f, 928.f, 60.f, 60.f);
        const Pen in = pen.Faded(fade);
        if (earned)
        {
            in.H3((own + "bl_row_gold").c_str(), 880.f, 460.f, 928.f, 60.f, 60.f);
            Mid(in, name, Middle, 496.f, Flat(38.f, 1000, true), DZ::OnGold, DZ::OnGold, 800.f, 20.f, DZ::Align::Center);
        }
        else
        {
            const char *word = !v.read ? "\xE2\x80\xA6" : TR("passport.not_earned", "Not earned yet", "Trainer Passport, on the plate of a stamp the player doesn't have. Max 24");
            Mid(v.read ? in : pen, word, Middle, 496.f, O2(38.f, true), Rgb(0xE4, 0xE2, 0xEA), Rgb(0x35, 0x34, 0x3C), 800.f, 20.f, DZ::Align::Center);
        }
        if (text.empty()) return;
        in.Slice((own + "bl_card").c_str(), k.honey ? 968.f : 944.f, 566.f);
        const Flow flow = Wrap(Font{ 36.f, 800, false, 2.2f, 2.f, 0.f }, text, 660.f, 3, 1.36f, 22.f);
        for (size_t i = 0; i < flow.lines.size(); i++)
            in.Text(flow.lines[i], Middle, 692.f + flow.pitch * ((float)i + 0.5f - (float)flow.lines.size() / 2.f), flow.font, White, k.ink, DZ::Anchor::Mid, DZ::Align::Center);
    }

    static void Page(const Pen &pen, const Tone &k, const PassportView &v, const PassportClock &c)
    {
        pen.Slice(k.honey ? "hc_c_info" : "c_info", 790.f, 54.f);
        Flower(pen, k, "corner", 1794.f, 8.f);
        Stamp(pen, k, v, c);
        if (v.page > 0) { pen.Slice("pass_left_52x56", 884.f, 236.f); pen.Slice("button_L_32", 894.f, 316.f); }
        if (v.page >= 0 && v.page < PassportPages - 1) { pen.Slice("pass_right_52x56", 1752.f, 236.f); pen.Slice("button_R_32", 1762.f, 316.f); }
        for (int i = 0; i < PassportPages; i++)
        {
            const float x = Middle + 40.f * (float)(i - PassportPages / 2), y = 870.f;
            if (i != v.page) { pen.Fill(x - 9.f, y - 9.f, 18.f, 18.f, 9.f, Rgb(0xFF, 0xFF, 0xFF, 0x66)); continue; }
            pen.Fill(x - 17.f, y - 17.f, 34.f, 34.f, 17.f, Rgb(0x0B, 0x15, 0x30));
            pen.Fill(x - 13.f, y - 13.f, 26.f, 26.f, 13.f, Gold);
        }
        const std::string at = v.page >= 0 ? std::to_string(v.page + 1) : "?";
        Mid(pen, at + " / " + std::to_string(PassportPages), 1842.f, 973.f, O2(28.f), k.soft, k.ink, 160.f, 20.f, DZ::Align::Right);
        const float w = pen.Chip(838.f, 950.f, Button::B, TR("prompt.back", "Back", "Button hint beside B: go back. Max 10"));
        pen.Chip(838.f + w + 14.f, 950.f, Button::L, Button::R, TR("xmenu.prompt.page", "Page", "X menu button hint beside R: next page of buttons. Max 10"));
    }

    // --- All of it ---

    bool PassportStyledMoving(const PassportClock &c) { return c.shown < InTime + 0.02f || c.stamped < PressTime + 0.02f || c.photo < PhotoTime + 0.02f; }
    bool PassportPhotoMayOpen(const PassportClock &c) { return c.reduced || c.shown >= InTime; }

    void PassportPhotoPlace(bool honey, float &x, float &y)
    {
        // The 2D's unit is 4.5 px of the 1080p picture, at any picture width.
        const float fit = DZ::Fit();
        x = (PhotoX(honey) - Spread(honey) - 960.f) * fit / 4.5f;
        y = (540.f - PhotoY) * fit / 4.5f;
    }

    int PassportStyledTap(float x, float y, int page, bool honey)
    {
        // Back from the layer to the page, which shrinks about its middle on a narrow picture (PagePen).
        const float fit = DZ::Fit();
        const float px = 960.f + ((x + DZ::Left) * DZ::Scale - 960.f) / fit - Spread(honey), py = 540.f + (y * DZ::Scale - 540.f) / fit;
        if (page < 0 || py < 112.f || py > 412.f) return 0;
        if (px >= 820.f && px <= 1000.f && page > 0) return -1;
        return px >= 1690.f && px <= 1870.f && page < PassportPages - 1 ? 1 : 0;
    }

    void DrawPassportStyled(UI::Canvas &canvas, const PassportView &v, bool honey, const PassportClock &c)
    {
        if (!UI::Slices::On(canvas) || v.data == nullptr) return;
        DZ::Begin(canvas);
        const Tone &k = honey ? HoneyTone : EdgeTone;
        UI::StyleD::Page(canvas, honey ? 64 : 63);
        const Pen screen = P::PagePen(canvas);
        // On a picture that isn't 16:9 the opening goes with the card.
        const float fit = DZ::Fit();
        const Hole hole = { 960.f + (PhotoX(honey) - Spread(honey) - 960.f) * fit, 540.f + (PhotoY - 540.f) * fit, (honey ? 150.f : 145.f) * fit };
        Backdrop(canvas, k, v.photo ? &hole : nullptr, v.photo ? 90.f + hole.x - (honey ? 358.f : 388.f) : 90.f);
        const float in = Ease(false, c.shown, 0.f, InTime), off = c.reduced ? 0.f : 60.f * (1.f - in);
        const Pen left = screen.At(-off, 0.f).Faded(in);
        Card(left.At(-Spread(honey), 0.f), k, v, c);
        Page(screen.At(off + Spread(honey), 0.f).Faded(in), k, v, c);
        const std::string title = OneLine(TR("xmenu.name.trainer_passport", "Trainer\nPassport", "X menu button, two lines split by \\n. Game's own word. Max 10 per line"));
        if (honey)
        {
            // MenuParts' title, with room for the X menu's medal.
            const Font f = P::Fit(Flat(28.f), title, 400.f, 20.f);
            const float w = 90.f + P::TextWidth(title, f);
            const Color navy = Rgb(0x1B, 0x2A, 0x4A);
            left.H3("hc_x_pill_56", 48.f, 48.f, w, 34.f, 35.f);
            Flower(left, k, "title", 48.f + w - 28.f, 14.f);
            left.At(57.f, 54.f).Scaled(0.74f, 0.f, 0.f).Slice("hc_x_medal_trainer_passport_60", 0.f, 0.f);
            left.Text(title, 112.f, 76.f, f, navy, navy, DZ::Anchor::Mid);
        }
        else Title(left, k, title, "");
    }
}
}
