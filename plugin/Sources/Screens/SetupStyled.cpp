#include "Screens/SetupStyled.hpp"

#include "Screens/MenuParts.hpp"
#include "Screens/StripStyled.hpp"
#include "SettingsMenu.hpp"
#include "UI/Entrance.hpp"

namespace OneScreen
{
namespace Screens
{
    using namespace MenuParts;
    using UI::Theme::Button;
    using UI::Record::Nesting;

    // 1080p mockup px on a 16:9 picture; the whole page is fitted to the picture at the end (Whole).
    static constexpr float OutTime = 0.1f, InTime = 0.2f, Slide = 40.f, MoveTime = 0.12f, FontTime = 0.2f;
    static constexpr float ViewX = 704.f, ViewY = 252.f, ViewW = 1120.f, ViewH = 630.f;
    static constexpr Color Night = Rgb(0x0B, 0x0B, 0x2A), Lilac = Rgb(0xD9, 0xD2, 0xFF), Dark = Rgb(0x14, 0x18, 0x2B);
    static const Tone ClassicTone = { false, Rgb(0x0B, 0x15, 0x30), Rgb(0xCF, 0xE6, 0xFF), Rgb(0xCF, 0xE6, 0xFF) };
    static const Tone &ToneOf(int look) { return look == SetupHoney ? HoneyTone : look == SetupClassic ? ClassicTone : EdgeTone; }
    static bool Slants(int look) { return look != SetupClassic; }

    // --- Places ---

    struct Place { float x, y, w, h; };
    static constexpr Place BackAt = { 96.f, 942.f, 270.f, 72.f }, NextAt = { 1504.f, 942.f, 320.f, 72.f };

    int SetupOptions(SetupPage page)
    {
        static const int count[(int)SetupPage::Count] = { SettingsMenu::LanguageCount, 3, 2, 4, 2, 0 };
        return page < SetupPage::Count ? count[(int)page] : 0;
    }
    static Place OptionAt(SetupPage page, int i)
    {
        if (page == SetupPage::Hello)
        {
            if (i == 0) return { 630.f, 556.f, 660.f, 84.f };
            // English, Español, Français / Deutsch, Italiano, Português: the settings menu's order.
            return { 330.f + 430.f * (float)((i - 1) % 3), i <= 3 ? 676.f : 786.f, 400.f, 84.f };
        }
        static const float tops[3][4] = { { 439.f, 585.f }, { 366.f, 512.f, 658.f }, { 311.f, 445.f, 579.f, 713.f } };
        return { 96.f, tops[SetupOptions(page) - 2][i], 520.f, 108.f };
    }
    static bool HasBack(SetupPage page) { return page != SetupPage::Hello; }
    static bool HasSkip(SetupPage page) { return page != SetupPage::Done; }
    static bool Sky(SetupPage page) { return page == SetupPage::Hello || page == SetupPage::Done; }

    // --- Words ---

    static std::string OptionName(SetupPage page, int i)
    {
        switch (page)
        {
        case SetupPage::Hello:
            return i == 0 ? TR("settings.language.auto", "Follow the game", "Language list: use the game's language. Max 26") : SettingsMenu::LanguageName(i);
        case SetupPage::Look:
            return i == SetupEdge ? TR("settings.value.alola_edge", "Alola Edge", "Settings value (Battle/UI Style): style name. Max 12")
                 : i == SetupHoney ? TR("settings.value.honeycomb", "Honeycomb", "Settings value (Battle/UI Style): style name. Max 12")
                 : TR("settings.value.current", "Classic", "Settings value (Battle/UI Style): the earlier look. Max 12");
        case SetupPage::Font:
            return i == 0 ? "Nunito" : TR("settings.value.original", "Original", "Settings value (Font): the game's lettering. Max 12");
        case SetupPage::Size:
            return i == 0 ? TR("options.value.medium", "Medium", "Options value (Battle/Menu Size). Max 12")
                 : i == 1 ? TR("options.value.small", "Small", "Options value (Battle/Menu Size). Max 12")
                 : i == 2 ? TR("options.value.extra_small", "Extra Small", "Options value (Battle Size). Max 12")
                 : TR("options.value.minimal", "Minimal", "Options value (Battle/Menu Size). Max 12");
        case SetupPage::Shape:
            return i == 0 ? "16:9" : TR("options.value.fill", "Fill", "Options value (Screen Shape): fill a wide screen. Max 12");
        default: return "";
        }
    }
    static std::string Question(SetupPage page)
    {
        switch (page)
        {
        case SetupPage::Look: return TR("setup.look", "Choose your look", "First-time setup, the question on top. Max 44");
        case SetupPage::Font: return TR("setup.font", "Choose your font", "First-time setup, the question on top. Max 44");
        case SetupPage::Size: return TR("setup.size", "How big should battle menus be?", "First-time setup, the question on top. Max 44");
        case SetupPage::Shape: return TR("setup.shape", "How should the picture fit?", "First-time setup, the question on top. Max 44");
        default: return "";
        }
    }
    static std::string Line(SetupPage page, int i)
    {
        switch (page)
        {
        case SetupPage::Look:
            return i == SetupEdge ? TR("setup.look.edge", "Bold shapes and hibiscus flowers.", "First-time setup, under the question: the look Alola Edge. Max 70")
                 : i == SetupHoney ? TR("setup.look.honeycomb", "Soft shapes and white plumeria flowers.", "First-time setup, under the question: the look Honeycomb. Max 70")
                 : TR("setup.look.classic", "Simple blue glass, no flowers.", "First-time setup, under the question: the look Classic. Max 70");
        case SetupPage::Font:
            return i == 0 ? TR("setup.font.nunito", "Sharp at every size.", "First-time setup, under the question: the font Nunito. Max 70")
                 : TR("setup.font.original", "The game’s own font. It looks softer when it’s big.", "First-time setup, under the question: the game's font. Max 70");
        case SetupPage::Size:
            return i == 0 ? TR("setup.size.medium", "Big and easy to read.", "First-time setup, under the question: Battle Size Medium. Max 70")
                 : i == 1 ? TR("setup.size.small", "A little smaller, so you see more of the battle.", "First-time setup, under the question: Battle Size Small. Max 70")
                 : i == 2 ? TR("setup.size.extra_small", "Small, close to the corners.", "First-time setup, under the question: Battle Size Extra Small. Max 70")
                 : TR("setup.size.minimal", "Only thin HP bars.", "First-time setup, under the question: Battle Size Minimal. Max 70");
        case SetupPage::Shape:
            return i == 0 ? TR("setup.shape.16_9", "The whole picture, with bars at the sides.", "First-time setup, under the question: the shape 16:9. Max 70")
                 : TR("setup.shape.fill", "Fills your whole screen and shows more at the sides.", "First-time setup, under the question: the shape Fill. Max 70");
        default: return "";
        }
    }

    // --- Looks that cross over ---

    // Draws with the look before and the one now, each as strong as it is at this moment. Halfway both are nearly
    // whole, so a button that is in both never gets thin.
    struct Looks
    {
        int now, before;
        float p;            // 1: only `now`
        template <typename Draw> void Both(const Draw &draw) const
        {
            if (p < 1.f) draw(before, std::min(1.f, (1.f - p) / 0.6f));
            if (p > 0.f) draw(now, std::min(1.f, p / 0.6f));
        }
        // Text that only differs in its slant: once where both write it the same way.
        template <typename Draw> void Words(const Draw &draw) const
        {
            if (p >= 1.f || Slants(now) == Slants(before)) draw(p >= 0.5f ? now : before, 1.f);
            else Both(draw);
        }
    };

    // --- Classic, without slices ---

    static void ClassicRest(const Pen &pen, const Place &b)
    {
        const float r = b.h / 2.f;
        pen.Fill(b.x, b.y + 7.f, b.w, b.h, r, Rgb(8, 10, 30, 0x40));
        pen.Fill(b.x, b.y, b.w, b.h, r, Rgb(18, 34, 66, 0xDB));
        pen.Ring(b.x - 3.f, b.y - 3.f, b.w + 6.f, b.h + 6.f, r + 3.f, 3.f, Rgb(150, 200, 240, 0x99));
    }
    static void ClassicGold(const Pen &pen, const Place &b, bool ring)
    {
        const float r = b.h / 2.f;
        pen.Fill(b.x, b.y + 7.f, b.w, b.h, r, Rgb(8, 10, 30, 0x52));
        // The ring lies under the gradient's edge, so no seam shows between them.
        if (ring) pen.Fill(b.x - 5.f, b.y - 5.f, b.w + 10.f, b.h + 10.f, r + 5.f, White);
        pen.Shaded(b.x, b.y, b.w, b.h, r, Rgb(0xFF, 0xD4, 0x5E), Rgb(0xFF, 0xB4, 0x2A));
    }
    static void Glass(const Pen &pen, float x, float y, float w, float h, float r)
    {
        pen.Fill(x, y + 8.f, w, h, r, Rgb(8, 10, 30, 0x4D));
        pen.Shaded(x, y, w, h, r, Rgb(62, 160, 206, 0xF5), Rgb(27, 92, 152, 0xF5));
        pen.Ring(x - 4.f, y - 4.f, w + 8.f, h + 8.f, r + 4.f, 4.f, Rgb(0xFF, 0xFF, 0xFF, 0xD1));
    }

    // --- Buttons ---

    static void Gapped(const Pen &pen, int look, const char *name, const Place &b, float ends)
    {
        char full[48];
        std::snprintf(full, sizeof(full), "%s%s", look == SetupHoney ? "hc_" : "", name);
        pen.H3(full, b.x, b.y, b.w, ends, ends);
    }
    // An option's plate, gold as strongly as `sel`. `row`: the lower plates of the first page.
    static void Plate(const Pen &pen, int look, const Place &b, bool row, float sel)
    {
        if (look == SetupClassic)
        {
            if (sel < 1.f) ClassicRest(pen, b);
            if (sel > 0.f) ClassicGold(pen.Faded(sel), b, true);
        }
        else if (row)
        {
            const bool honey = look == SetupHoney;
            if (sel < 1.f) pen.H3(honey ? "hc_t_row_640x84" : "t_row_624x84", b.x, b.y, b.w, 60.f, 60.f);
            if (sel > 0.f) pen.H3(honey ? "hc_p_opt_640x84_gold_sel" : "p_opt_624x84_gold_sel", b.x, b.y, b.w, 60.f, 60.f, sel);
        }
        else
        {
            if (sel < 1.f) Gapped(pen, look, "b_party", b, 70.f);
            if (sel > 0.f) Gapped(pen.Faded(sel), look, "b_party_gold_sel", b, 70.f);
        }
    }
    static Font ButtonFont(float size, int look, bool gold) { return Bare(Font{ size, 1000, Slants(look), 2.8f, 3.f, 0.f }, gold); }

    // Back, Next and Play: the key and the word, in the middle together.
    static void KeyButton(const Pen &pen, const Looks &looks, const Place &b, bool gold, Button key, const std::string &word, float size, float room)
    {
        looks.Both([&](int look, float a) {
            const Pen p = pen.Faded(a);
            if (look == SetupClassic) { if (gold) ClassicGold(p, b, false); else ClassicRest(p, b); }
            else Gapped(p, look, gold ? "b_row_gold" : "b_row", b, 50.f);
        });
        const Font f = P::Fit(ButtonFont(size, looks.now, gold), word, room, 20.f);
        const float w = std::min(room, P::TextWidth(word, f)), x = b.x + (b.w - 58.f - w) / 2.f, mid = b.y + b.h / 2.f;
        pen.Key(key, x + 21.f, mid, 42.f, 24.f);
        looks.Words([&](int look, float a) {
            Mid(pen.Faded(a), word, x + 58.f, mid, ButtonFont(f.size, look, gold), gold ? DZ::OnGold : White, ToneOf(look).ink, room, 12.f);
        });
    }

    static float SkipLeft(float &pill)
    {
        const std::string key = UI::Theme::ButtonName(Button::Start, GetSettings().glyphs);
        const std::string word = TR("setup.skip", "Skip", "First-time setup, top right beside the Start button: leaves the setup. Max 14");
        pill = 26.f + P::TextWidth(key, Flat(17.f));
        return 1824.f - std::round(16.f + pill + 14.f + P::TextWidth(word, Flat(26.f, 900)) + 24.f);
    }
    static void Skip(const Pen &pen)
    {
        float pill = 0.f;
        const float x = SkipLeft(pill);
        pen.H3("chip_46", x, 60.f, 1824.f - x, 25.f, 25.f);
        pen.Fill(x + 16.f, 67.f, pill, 32.f, 16.f, White);
        pen.Text(UI::Theme::ButtonName(Button::Start, GetSettings().glyphs), x + 16.f + pill / 2.f, 83.f, Flat(17.f), Dark, Dark, DZ::Anchor::Mid, DZ::Align::Center);
        pen.Text(TR("setup.skip", "Skip", "First-time setup, top right beside the Start button: leaves the setup. Max 14"), x + 30.f + pill, 83.f, Flat(26.f, 900), White, Dark, DZ::Anchor::Mid);
    }

    static int Step(SetupPage page, bool shapes) { return (int)page - (!shapes && page > SetupPage::Shape ? 1 : 0); }
    static void Dots(const Pen &pen, const SetupView &v)
    {
        const int count = v.shapes ? 6 : 5, now = Step(v.page, v.shapes);
        for (int i = 0; i < count; i++)
        {
            const float x = 960.f + 46.f * ((float)i - (float)(count - 1) / 2.f), y = 978.f;
            const auto dot = [&](float r, Color c) { pen.Fill(x - r, y - r, 2.f * r, 2.f * r, r, c); };
            if (i == now) { dot(18.f, Rgb(0x0B, 0x15, 0x30)); dot(14.f, Gold); }
            else dot(10.f, i < now ? White : Rgb(0xFF, 0xFF, 0xFF, 0x61));
        }
    }

    // --- The battle in the picture ---

    // While a page is drawn nothing is cut: what it is cut to in the end is the picture, once it is fitted to it (Whole).
    static void Unclipped(UI::Canvas &canvas) { UI::Record::Clip(canvas.RecordSlot(), UI::Rect{ -400, -200, 1200, 640 }); }

    // Where a preview stands: its window and how much of a 1080p battle picture it shows the height of.
    struct Window { Place at; int radius; float k; };

    // One piece of the battle display, drawn at its place in battle, then put into the window with the corner it keeps.
    template <typename Draw>
    static void Piece(UI::Canvas &canvas, const Window &w, float k, float cornerX, float cornerY, bool right, bool bottom, float alpha, const Draw &draw)
    {
        const int slot = canvas.RecordSlot();
        const UI::u32 mark = UI::Record::Mark(slot);
        draw();
        UI::Record::SetStretch(slot, 1.f, 0.f);     // Alola Edge's drawing leaves its own behind
        Nesting n;
        n.k = k;
        n.fromX = DZ::Sx(cornerX); n.fromY = DZ::Sy(cornerY);
        n.toX = DZ::Sx(w.at.x + (right ? w.at.w : 0.f)); n.toY = DZ::Sy(w.at.y + (bottom ? w.at.h : 0.f));
        n.x = DZ::Sx(w.at.x); n.y = DZ::Sy(w.at.y); n.w = DZ::Sl(w.at.w); n.h = DZ::Sl(w.at.h);
        n.radius = w.radius;
        n.alpha = alpha;
        UI::Record::Nest(slot, mark, n);
    }

    static Hud::HpPlate Foe(void)
    {
        Hud::HpPlate p;
        p.name = "Kokoro"; p.level = 24; p.gender = 1; p.hp = 65; p.maxHp = 100; p.types[0] = 11;    // Grass
        return p;
    }
    static Hud::HpPlate Own(void)
    {
        Hud::HpPlate p;
        p.name = "Momo"; p.level = 25; p.gender = 0; p.hp = 58; p.maxHp = 74; p.exp = 620;
        return p;
    }
    static std::string LevelText(int level)
    {
        return Lang::Fill(TR("mon.level", "Lv. {level}", "Level on plates and cards; {level} a number. Max 8"), { { "level", std::to_string(level) } });
    }

    // The ball that stands in for a Pokémon's icon.
    static void Ball(const Pen &pen, float cx, float cy) { pen.Slice("ball_ok_34", cx - 17.f, cy - 17.f); }

    static void HpBar(const Pen &pen, float x, float y, float w, float h, int hp, int most)
    {
        pen.Fill(x, y, w, h, h / 2.f, Rgb(0x13, 0x20, 0x38));
        pen.Fill(x, y, std::round(w * (float)hp / (float)most), h, h / 2.f, Rgb(0x2B, 0xE6, 0x2B));
    }

    // Classic's battle display belongs to the battle screen and reads the game, so this is the spec's plain version.
    static void ClassicFoe(const Pen &pen, bool thin)
    {
        const Hud::HpPlate p = Foe();
        const Color ink = ClassicTone.ink;
        const Font f{ 46.f, 1000, false, 2.8f, 3.f, 0.f };
        const auto size = [&](float s) { Font g = f; g.size = s; return g; };
        if (thin)
        {
            Glass(pen, 1050.f, 27.f, 774.f, 108.f, 36.f);
            Mid(pen, p.name, 1086.f, 63.f, size(46.f), White, ink);
            Mid(pen, LevelText(p.level), 1680.f, 63.f, size(44.f), Rgb(0xFF, 0xD8, 0x4A), ink, 130.f, 20.f);
            HpBar(pen, 1086.f, 99.f, 702.f, 18.f, p.hp, p.maxHp);
            return;
        }
        Glass(pen, 1222.f, 28.f, 602.f, 124.f, 28.f);
        pen.Fill(1240.f, 34.f, 78.f, 78.f, 39.f, Rgb(0x16, 0x29, 0x4C));
        Ball(pen, 1279.f, 73.f);
        Mid(pen, p.name, 1338.f, 62.f, size(42.f), White, ink, 310.f, 20.f);
        pen.Fill(1664.f, 38.f, 132.f, 46.f, 23.f, Rgb(0xFF, 0xC9, 0x3C));
        Mid(pen, LevelText(p.level), 1730.f, 61.f, Flat(30.f), Dark, Dark, 112.f, 16.f, DZ::Align::Center);
        HpBar(pen, 1338.f, 90.f, 458.f, 16.f, p.hp, p.maxHp);
    }
    static void ClassicOwn(const Pen &pen, bool thin)
    {
        const Hud::HpPlate p = Own();
        const Color ink = ClassicTone.ink;
        const auto size = [](float s) { return Font{ s, 1000, false, 2.8f, 3.f, 0.f }; };
        const std::string hp = std::to_string(p.hp) + "/" + std::to_string(p.maxHp);
        if (thin)
        {
            Glass(pen, 96.f, 918.f, 774.f, 135.f, 36.f);
            Mid(pen, p.name, 132.f, 954.f, size(46.f), White, ink);
            Mid(pen, LevelText(p.level), 726.f, 954.f, size(44.f), Rgb(0xFF, 0xD8, 0x4A), ink, 130.f, 20.f);
            HpBar(pen, 132.f, 1008.f, 540.f, 18.f, p.hp, p.maxHp);
            Mid(pen, hp, 708.f, 1016.f, size(44.f), White, ink, 146.f, 20.f);
            return;
        }
        Glass(pen, 98.f, 922.f, 674.f, 126.f, 30.f);
        pen.Fill(118.f, 946.f, 82.f, 82.f, 41.f, Rgb(0x16, 0x29, 0x4C));
        Ball(pen, 159.f, 987.f);
        Mid(pen, p.name, 230.f, 960.f, size(44.f), White, ink, 366.f, 20.f);
        pen.Fill(612.f, 936.f, 132.f, 46.f, 23.f, Rgb(0xFF, 0xC9, 0x3C));
        Mid(pen, LevelText(p.level), 678.f, 959.f, Flat(30.f), Dark, Dark, 112.f, 16.f, DZ::Align::Center);
        HpBar(pen, 232.f, 998.f, 356.f, 17.f, p.hp, p.maxHp);
        Mid(pen, hp, 628.f, 1008.f, size(42.f), White, ink, 130.f, 20.f);
    }
    static void ClassicCommands(const Pen &pen)
    {
        const Hud::CommandLabels words = Hud::CommandTr();
        struct Command { int word; Place at; Color top, bottom; float size; };
        static const Command commands[4] = {
            { 2, { 1440.f, 790.f, 262.f, 82.f }, Rgb(0x58, 0xD8, 0x8C), Rgb(0x1F, 0x9E, 0x63), 40.f },
            { 1, { 1270.f, 884.f, 250.f, 82.f }, Rgb(0xFF, 0xC8, 0x60), Rgb(0xE8, 0x96, 0x2A), 40.f },
            { 3, { 1440.f, 984.f, 262.f, 78.f }, Rgb(0x6A, 0xA8, 0xFF), Rgb(0x2B, 0x62, 0xD8), 40.f },
            { 0, { 1540.f, 884.f, 300.f, 92.f }, Rgb(0xFF, 0x7A, 0xA0), Rgb(0xE0, 0x35, 0x6A), 52.f } };
        for (const Command &c : commands)
        {
            const Place &b = c.at;
            const bool on = c.word == 0;
            const float r = b.h / 2.f, ring = on ? 7.f : 4.f;
            pen.Fill(b.x, b.y + 8.f, b.w, b.h, r, Rgb(8, 10, 30, 0x4D));
            pen.Fill(b.x - ring, b.y - ring, b.w + 2.f * ring, b.h + 2.f * ring, r + ring, on ? Rgb(0xFF, 0xD8, 0x4A) : Rgb(0xFF, 0xFF, 0xFF, 0xD1));
            pen.Shaded(b.x, b.y, b.w, b.h, r, c.top, c.bottom);
            Mid(pen, words.label[c.word], b.x + b.w / 2.f, b.y + b.h / 2.f, Font{ c.size, 1000, false, 2.8f, 3.f, 0.f }, White, ClassicTone.ink, b.w - 44.f, 18.f, DZ::Align::Center);
        }
    }

    // The battle display at a Battle Size, as strong as `alpha`. `size`: as the page's options stand.
    static void Battle(UI::Canvas &canvas, const Window &w, int look, int size, float alpha)
    {
        static const float sizes[4] = { 1.f, 0.8f, 0.65f, 1.f };
        const bool thin = size == 3, honey = look == SetupHoney;
        const float k = w.k * sizes[size];
        const Hud::Look kit = honey ? Hud::Look::E : Hud::Look::D;
        const Pen pen(canvas);
        // The thin bars follow the picture's own edges, whatever its shape.
        const float left = thin && look != SetupClassic ? DZ::PictureLeft() : 0.f;
        Piece(canvas, w, k, 1920.f - left, 0.f, true, false, alpha, [&] {
            if (look == SetupClassic) { ClassicFoe(pen, thin); return; }
            const Hud::HpPlate p = Foe();
            if (thin)
            {
                StripView s;
                s.name = p.name; s.level = p.level; s.hp = p.hp; s.maxHp = p.maxHp;
                DrawStrip(canvas, Strip::Foe, s, honey, StripClock());
                return;
            }
            Hud::DrawFoePlate(canvas, p, kit, nullptr, 0);
            if (honey) Ball(pen, 1397.f - 0.42f * 114.f + 57.f, 46.f - 11.f + 0.44f * 114.f);
        });
        Piece(canvas, w, k, left, 1080.f, false, true, alpha, [&] {
            if (look == SetupClassic) { ClassicOwn(pen, thin); return; }
            const Hud::HpPlate p = Own();
            if (thin)
            {
                StripView s;
                s.name = p.name; s.level = p.level; s.hp = p.hp; s.maxHp = p.maxHp;
                DrawStrip(canvas, Strip::Own, s, honey, StripClock());
                return;
            }
            static const Hud::Ball team[6] = { Hud::Ball::Ok, Hud::Ball::Ok, Hud::Ball::Ok, Hud::Ball::Ok, Hud::Ball::Empty, Hud::Ball::Empty };
            Hud::PartyGem gems[6];
            for (int i = 0; i < 4; i++) { gems[i].present = true; gems[i].hp = i == 0 ? p.hp : 1; gems[i].maxHp = i == 0 ? p.maxHp : 1; }
            Hud::DrawPlayerPlate(canvas, p, kit, team, 6, 1.f, nullptr, honey ? gems : nullptr);
            if (!honey) return;
            Ball(pen, 92.f - 0.42f * 126.f + 63.f, 932.f - 11.f + 0.44f * 126.f);
            for (int i = 0; i < 4; i++) Ball(pen, 232.f + 68.f * (float)i + 31.f, 858.f + 27.3f);
        });
        Piece(canvas, w, k, 1920.f, 1080.f, true, true, alpha, [&] {
            if (look == SetupClassic) ClassicCommands(pen);
            else Hud::DrawCommands(canvas, Hud::CommandTr(), kit, 0, Hud::Clock());
        });
        Unclipped(canvas);
    }

    // --- Pages ---

    static void Beach(const Pen &pen, int look)
    {
        pen.Slice(look == SetupHoney ? "hc_su_view_1120x630" : look == SetupClassic ? "c_su_view_1120x630" : "su_view_1120x630", ViewX, ViewY);
    }

    static void FontPieces(const Pen &pen, int look)
    {
        const Color ink = ToneOf(look).ink;
        if (look == SetupClassic) Glass(pen, 764.f, 312.f, 560.f, 128.f, 28.f);
        else Gapped(pen, look, "b_party", Place{ 764.f, 312.f, 560.f, 108.f }, 70.f);
        Mid(pen, "Kokoro", 812.f, 352.f, Font{ 42.f, 1000, false, 2.6f, 3.f, 0.f }, White, ink, 280.f, 20.f);
        Mid(pen, LevelText(24), 1280.f, 352.f, Font{ 34.f, 1000, false, 2.2f, 2.f, 0.f }, Rgb(0xFF, 0xE5, 0x8A), ink, 160.f, 20.f, DZ::Align::Right);
        pen.Fill(808.f, 380.f, 476.f, 26.f, 13.f, Rgb(0x0B, 0x15, 0x30));
        pen.Fill(812.f, 384.f, 468.f, 18.f, 9.f, Rgb(0x13, 0x20, 0x38));
        pen.Shaded(812.f, 384.f, 330.f, 18.f, 9.f, Rgb(0x9C, 0xF0, 0x6A), Rgb(0x3C, 0xCB, 0x3C));
        if (look == SetupClassic) Glass(pen, 764.f, 652.f, 1000.f, 170.f, 30.f);
        else pen.H3(look == SetupHoney ? "hc_bl_talk_box" : "bl_talk_box", 764.f, 637.f, 1000.f, 120.f, 120.f);
        Mid(pen, TR("setup.font.sample", "Alola! Nice to meet you!", "First-time setup, example text in a text box. Max 32"), 820.f, 737.f,
            Font{ 54.f, 1000, false, 3.f, 4.f, 0.f }, White, ink, 890.f, 24.f);
    }

    static void Preview(UI::Canvas &canvas, const Pen &pen, const SetupView &v, SetupPage page, const Looks &looks)
    {
        const int at = v.at[(int)page];
        if (page == SetupPage::Shape)
        {
            // The phone is the same in all looks.
            const Window bars = { { 816.f, 315.f, 896.f, 504.f }, 0, 504.f / 1080.f }, full = { { 704.f, 315.f, 1120.f, 504.f }, 8, 504.f / 1080.f };
            pen.Slice(at == 0 ? "su_phone_169_1172x548" : "su_phone_fill_1172x548", 678.f, 293.f);
            looks.Both([&](int look, float a) { Battle(canvas, at == 0 ? bars : full, look, 1, a); });
            return;
        }
        looks.Both([&](int look, float a) { Beach(pen.Faded(a), look); });
        const Window view = { { ViewX, ViewY, ViewW, ViewH }, 6, ViewH / 1080.f };
        if (page == SetupPage::Font) looks.Both([&](int look, float a) { FontPieces(pen.Faded(a), look); });
        else looks.Both([&](int look, float a) { Battle(canvas, view, look, page == SetupPage::Size ? at : 0, a); });
    }

    // Text in the middle of an option, over its plates.
    static void OptionWords(const Pen &pen, const SetupView &v, const SetupClock &c, SetupPage page, int i, const Looks &looks, bool gold)
    {
        const Place b = OptionAt(page, i);
        const float mid = b.y + b.h / 2.f;
        const std::string name = OptionName(page, i);
        const Color fill = gold ? DZ::OnGold : White;
        // "Original" waits for the game's font: never written in Nunito.
        const float there = page != SetupPage::Font || i == 0 ? 1.f : !v.gameFont ? 0.f : c.still ? 1.f : std::min(1.f, c.font / FontTime);
        if (there <= 0.f) return;
        looks.Words([&](int look, float a) {
            const Pen p = pen.Faded(a * there);
            const Color ink = ToneOf(look).ink;
            if (page != SetupPage::Hello)
            {
                // Each font's name in that font, whatever is chosen.
                if (page == SetupPage::Font) DZ::SampleFont(i);
                Mid(p, name, b.x + 48.f, mid, ButtonFont(42.f, look, gold), fill, ink, 430.f, 20.f);
                if (page == SetupPage::Font) DZ::SampleFont(-1);
                return;
            }
            const std::string follows = i == 0 && !v.follows.empty() ? "(" + v.follows + ")" : std::string();
            const float room = b.w - 80.f;
            const Font f = P::Fit(ButtonFont(i == 0 ? 36.f : 34.f, look, gold), name, follows.empty() ? room : room * 0.62f, 20.f);
            if (follows.empty()) { Mid(p, name, b.x + b.w / 2.f, mid, f, fill, ink, room, 20.f, DZ::Align::Center); return; }
            const float w = P::TextWidth(name, f);
            Font small = Font{ 28.f, 900, f.italic, 2.2f, 2.f, 0.f };
            small = P::Fit(Bare(small, gold), follows, room - w - 14.f, 16.f);
            const float x = b.x + (b.w - w - 14.f - P::TextWidth(follows, small)) / 2.f;
            p.Text(name, x, mid, f, fill, ink, DZ::Anchor::Mid);
            p.Text(follows, x + w + 14.f, mid, small, gold ? DZ::OnGold2 : Lilac, ink, DZ::Anchor::Mid);
        });
    }

    static void Options(const Pen &pen, const SetupView &v, const SetupClock &c, SetupPage page, const Looks &looks, float p)
    {
        const int count = SetupOptions(page), at = v.at[(int)page];
        const auto sel = [&](int i) { return v.from < 0 || v.from == at ? (i == at ? 1.f : 0.f) : i == at ? p : i == v.from ? 1.f - p : 0.f; };
        // The chosen one last: its glow lies over its neighbours.
        for (int pass = 0; pass < 2; pass++)
            for (int i = 0; i < count; i++)
                if ((i == at) == (pass == 1))
                {
                    looks.Both([&](int look, float a) { Plate(pen.Faded(a), look, OptionAt(page, i), page == SetupPage::Hello, sel(i)); });
                    OptionWords(pen, v, c, page, i, looks, sel(i) >= 0.5f);
                }
    }

    static void DoneRow(const Pen &pen, const Looks &looks, int row)
    {
        const float shift = 148.f * (float)row;
        looks.Both([&](int look, float a) {
            const Pen p = pen.Faded(a);
            if (look == SetupClassic) Glass(p, 460.f, 536.f + shift, 1000.f, 122.f, 30.f);
            else Gapped(p, look, "b_party", Place{ 460.f, 543.f + shift, 1000.f, 108.f }, 70.f);
        });
        if (row == 0) pen.Key(Button::X, 556.f, 597.f, 56.f, 32.f);
        else
        {
            pen.Fill(508.f, 724.f, 100.f, 42.f, 21.f, White);
            const std::string key = UI::Theme::ButtonName(Button::Select, GetSettings().glyphs);
            Mid(pen, key, 558.f, 745.f, Flat(21.f), Dark, Dark, 84.f, 12.f, DZ::Align::Center);
        }
        const std::string menu = row == 0 ? TR("settings.header.options", "X menu", "Header tag: where Options opens from. Max 12")
                                          : TR("setup.stars", "Stars menu", "First-time setup, last page: the menu behind Select. Max 20");
        const std::string options = row == 0 ? TR("xmenu.name.options", "Options", "X menu button. Game's own word. Max 10 per line") : "";
        const std::string line = row == 0 ? TR("setup.xmenu.sub", "All of these settings, and many more.", "First-time setup, last page, under X menu > Options. Max 60")
                                          : TR("setup.stars.sub", "Quick, while you play.", "First-time setup, last page, under Stars menu. Max 60");
        looks.Words([&](int look, float a) {
            const Pen p = pen.Faded(a);
            const Tone &k = ToneOf(look);
            const Font f = ButtonFont(38.f, look, false);
            const float mid = 577.f + shift;
            const float w = Mid(p, menu, 638.f, mid, f, White, k.ink, options.empty() ? 770.f : 380.f, 20.f);
            if (!options.empty())
            {
                // The game's font has no sign for it. The edge is a bigger triangle behind.
                const float x = 638.f + w + 18.f;
                const float edge[6] = { x - 3.f, mid - 16.3f, x + 23.f, mid, x - 3.f, mid + 16.3f }, inner[6] = { x, mid - 11.f, x + 17.f, mid, x, mid + 11.f };
                p.Path(edge, 3, Rgb(0x0B, 0x15, 0x30));
                p.Path(inner, 3, Gold);
                Mid(p, options, x + 33.f, mid, f, White, k.ink, 1408.f - x - 33.f, 20.f);
            }
        });
        const Tone &k = ToneOf(looks.p >= 0.5f ? looks.now : looks.before);
        Mid(pen, line, 640.f, 621.f + shift, Font{ 27.f, 800, false, 2.2f, 2.f, 0.f }, k.soft, k.ink, 770.f, 16.f);
    }

    static void Page(UI::Canvas &canvas, const SetupView &v, const SetupClock &c, SetupPage page, const Looks &looks, float moved)
    {
        const Pen pen(canvas);
        const auto flower = [&](const char *name, float x, float y) {
            looks.Both([&](int look, float a) { if (look != SetupClassic) Flower(pen, ToneOf(look), name, x, y, a); });
        };
        if (Sky(page))
        {
            const bool hello = page == SetupPage::Hello;
            const std::string head = hello ? TR("setup.hello", "Alola!", "First-time setup, greeting, big. Max 14") : TR("setup.done", "All set!", "First-time setup, last page, big. Max 20");
            const std::string line = hello ? TR("setup.intro", "A few quick choices, then you can play.", "First-time setup, under the greeting. Max 60")
                                           : TR("setup.where", "You can change everything later:", "First-time setup, last page: over the two menus. Max 50");
            Mid(pen, head, 960.f, hello ? 402.f : 398.f, Font{ hello ? 92.f : 84.f, 1000, true, 4.f, 6.f, 0.f }, White, Night, 1200.f, 40.f, DZ::Align::Center);
            Mid(pen, line, 960.f, hello ? 478.f : 472.f, Font{ 34.f, 800, false, 2.2f, 2.f, 0.f }, Lilac, Night, 1300.f, 20.f, DZ::Align::Center);
            if (hello) { Options(pen, v, c, page, looks, moved); return; }
            for (int row = 0; row < 2; row++) DoneRow(pen, looks, row);
            flower("corner", 1364.f, 488.f);
            return;
        }
        const Tone &k = ToneOf(looks.p >= 0.5f ? looks.now : looks.before);
        looks.Words([&](int look, float a) {
            Mid(pen.Faded(a), Question(page), 96.f, 116.f, Font{ 64.f, 1000, Slants(look), 3.4f, 5.f, 0.f }, White, ToneOf(look).ink, 1440.f, 30.f);
        });
        Mid(pen, Line(page, v.at[(int)page]), 98.f, 186.f, Font{ 32.f, 800, false, 2.4f, 2.f, 0.f }, k.soft, k.ink, 1500.f, 18.f);
        Preview(canvas, pen, v, page, looks);
        if (page != SetupPage::Shape) flower("title", 636.f, 210.f);
        Options(pen, v, c, page, looks, moved);
    }

    // Everything drawn by `draw`, fitted to the picture, moved and faded as one.
    template <typename Draw>
    static void Whole(UI::Canvas &canvas, float dx, float alpha, bool fit, const Draw &draw)
    {
        if (alpha <= 0.f) return;
        const int slot = canvas.RecordSlot();
        const UI::u32 mark = UI::Record::Mark(slot);
        Unclipped(canvas);
        draw();
        Nesting n;
        n.k = fit ? DZ::Fit() : 1.f;
        n.fromX = DZ::Sx(960.f); n.fromY = DZ::Sy(540.f);
        n.toX = DZ::Sx(960.f + dx * n.k); n.toY = n.fromY;
        n.x = DZ::Sx(DZ::PictureLeft()); n.w = DZ::Sl(DZ::PictureRight() - DZ::PictureLeft());
        n.alpha = alpha;
        UI::Record::Nest(slot, mark, n);
        P::PagePen(canvas);
    }

    static void Background(UI::Canvas &canvas, int look)
    {
        if (look != SetupClassic) { Backdrop(canvas, ToneOf(look)); return; }
        const Pen pen(canvas);
        const float left = DZ::PictureLeft() - 4.f, w = DZ::PictureRight() + 4.f - left;
        pen.Shaded(left, -4.f, w, 1088.f, 0.f, Rgb(0x1C, 0x4E, 0x78), Rgb(0x0A, 0x1B, 0x34));
        pen.Stretched("c_su_waves_1920x320", left, 760.f, w, 320.f);
    }

    // Slow at both ends and the same both ways, so turning round halfway doesn't jump (FirstSetup::Move).
    static float Smooth(bool still, float t, float length)
    {
        const float x = still ? 1.f : std::max(0.f, std::min(1.f, t / length));
        return x * x * (3.f - 2.f * x);
    }
    static bool Turning(const SetupView &v, const SetupClock &c) { return !c.still && v.before != v.page && c.turned < OutTime + InTime; }

    // The look's own background: comes with the first question, goes with the last page.
    static float Turned(const SetupView &v, const SetupClock &c) { return Turning(v, c) ? Hud::K(c.turned, 0.f, OutTime + InTime, Hud::OutCubic) : 1.f; }
    static float Ground(const SetupView &v, const SetupClock &c)
    {
        const bool turning = Turning(v, c);
        const float whole = Turned(v, c);
        return Sky(v.page) ? (turning && !Sky(v.before) ? 1.f - whole : 0.f) : turning && Sky(v.before) ? whole : 1.f;
    }
    bool SetupOnSky(const SetupView &v, const SetupClock &c) { return Ground(v, c) < 1.f; }

    static void Pages(UI::Canvas &canvas, const SetupView &v, const SetupClock &c);
    void DrawSetup(UI::Canvas &canvas, const SetupView &v, const SetupClock &c, float veil, bool page)
    {
        if (!UI::Slices::On(canvas)) return;
        // Always our own entrance: the app's would bring the whole page in again with every page.
        canvas.Page(71, (UI::u8)UI::Entrance::PageInstant);
        DZ::Begin(canvas);
        if (page) Pages(canvas, v, c);
        if (veil > 0.f) Pen(canvas).Faded(veil).Cover(Night);
    }

    static void Pages(UI::Canvas &canvas, const SetupView &v, const SetupClock &c)
    {
        const float gone = c.leaving < 0.f ? 0.f : c.still ? 1.f : Ease(false, c.leaving, 0.f, SetupLeaveTime);
        const float up = 1.f - gone;
        if (up <= 0.f) return;
        const Looks looks = { v.at[(int)SetupPage::Look], v.lookBefore, v.lookBefore == v.at[(int)SetupPage::Look] ? 1.f : Smooth(c.still, c.restyled, SetupLookTime) };
        const float moved = Ease(c.still, c.moved, 0.f, MoveTime);
        const bool turning = Turning(v, c), out = turning && c.turned < OutTime;
        const float whole = Turned(v, c), ground = Ground(v, c);
        if (ground > 0.f)
        {
            // Opaque ones: the new one simply comes over the old one.
            if (looks.p < 1.f) Whole(canvas, 0.f, ground * up, false, [&] { Background(canvas, looks.before); });
            if (looks.p > 0.f) Whole(canvas, 0.f, ground * up * looks.p, false, [&] { Background(canvas, looks.now); });
        }

        if (out)
        {
            // The cursor has moved on with the page: the old one stays as it was.
            SetupView was = v;
            was.from = -1;
            Whole(canvas, 0.f, up * (1.f - c.turned / OutTime), true, [&] { Page(canvas, was, c, v.before, looks, 1.f); });
        }
        else
        {
            const float in = turning ? Hud::K(c.turned, OutTime, InTime, Hud::OutCubic) : 1.f;
            const float dx = c.reduced || c.still ? 0.f : (v.back ? -Slide : Slide) * (1.f - in);
            Whole(canvas, dx, up * in, true, [&] { Page(canvas, v, c, v.page, looks, moved); });
        }

        Whole(canvas, 0.f, up, true, [&] {
            const Pen pen(canvas);
            // What the next page doesn't have fades with the turn; the rest stays where it is.
            const auto part = [&](bool now, bool was) { return now ? (turning && !was ? whole : 1.f) : turning && was ? 1.f - whole : 0.f; };
            const float skip = part(HasSkip(v.page), HasSkip(v.before)), back = part(HasBack(v.page), HasBack(v.before));
            if (skip > 0.f) Skip(pen.Faded(skip));
            Dots(pen, v);
            if (back > 0.f)
                KeyButton(pen.Faded(back), looks, BackAt, false, Button::B, TR("prompt.back", "Back", "Button hint beside B: go back. Max 10"), 32.f, 122.f);
            KeyButton(pen, looks, NextAt, true, Button::A,
                      v.page == SetupPage::Done ? TR("setup.play", "Play", "First-time setup, last page: to the title. Max 12")
                                                : TR("prompt.next", "Next", "Button hint beside A: the next page. Max 10"), 36.f, 172.f);
        });
    }

    bool SetupMoving(const SetupView &v, const SetupClock &c)
    {
        if (c.leaving >= 0.f) return !c.still && c.leaving < SetupLeaveTime;
        if (c.still) return false;
        return Turning(v, c) || (v.page == SetupPage::Font && v.gameFont && c.font < FontTime) || (v.from >= 0 && c.moved < MoveTime) || (v.lookBefore != v.at[(int)SetupPage::Look] && c.restyled < SetupLookTime);
    }

    SetupHit SetupHitAt(const SetupView &v, float x, float y)
    {
        const float k = DZ::Fit(), px = 960.f + ((x + DZ::Left) * DZ::Scale - 960.f) / k, py = 540.f + (y * DZ::Scale - 540.f) / k;
        const auto in = [&](const Place &b) { return px >= b.x - 8.f && px < b.x + b.w + 8.f && py >= b.y - 8.f && py < b.y + b.h + 8.f; };
        float pill = 0.f;
        const float skip = SkipLeft(pill);
        if (HasSkip(v.page) && in(Place{ skip, 60.f, 1824.f - skip, 46.f })) return { SetupHit::Skip, -1 };
        if (HasBack(v.page) && in(BackAt)) return { SetupHit::Back, -1 };
        if (in(NextAt)) return { SetupHit::Next, -1 };
        for (int i = 0; i < SetupOptions(v.page); i++)
            if (in(OptionAt(v.page, i))) return { SetupHit::Option, i };
        return SetupHit();
    }

    UI::Rect SetupBox(void) { return UI::Rect{ 21, 0, 358, 240 }; }
}
}
