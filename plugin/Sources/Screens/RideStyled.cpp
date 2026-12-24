#include "Screens/RideStyled.hpp"

#include "Screens/BattlePanelParts.hpp"
#include "UI/Entrance.hpp"

namespace OneScreen
{
namespace Screens
{
    using namespace BattlePanelParts;

    // 1080p mockup px; the panel is the battle's own (BattlePanelParts.hpp: its place, the hints' line).
    static constexpr float RowY = 146.f, Pitch = 112.f, RowH = 104.f, TextX = 128.f;
    static constexpr float InTime = 0.22f, Step = 0.03f, MoveTime = 0.12f;
    static constexpr Color GreyName = Rgb(0xE4, 0xE2, 0xEA), GreyLine = Rgb(0xD2, 0xD0, 0xDC), GreyInk = Rgb(0x35, 0x34, 0x3C);

    UI::u16 RideSpecies(unsigned id)
    {
        static const UI::u16 species[] = { 128, 508, 750, 68, 131, 319, 6 };    // Tauros, Stoutland, Mudsdale, Machamp, Lapras, Sharpedo, Charizard
        return id < 7 ? species[id] : 0;
    }
    UI::u8 RideType(unsigned id)
    {
        static const UI::u8 types[] = { 0, 0, 4, 1, 10, 10, 9 };
        return id < 7 ? types[id] : 0;
    }

    // The game's "+": in a white circle at the disc's foot.
    static void Plus(const Pen &pen)
    {
        const float ring = Even(3.f, 1.f);
        const Color orange = Rgb(0xF0, 0x8A, 0x1E);
        pen.Fill(86.f - ring, 62.f - ring, 34.f + 2.f * ring, 34.f + 2.f * ring, 17.f + ring, Navy);
        pen.Fill(86.f, 62.f, 34.f, 34.f, 17.f, White);
        pen.Fill(95.f, 76.f, 16.f, 6.f, 3.f, orange);
        pen.Fill(100.f, 71.f, 6.f, 16.f, 3.f, orange);
    }

    static void Row(const Pen &pen, const Skin &k, const RideRow &r, const std::string &riding, float sel)
    {
        const bool grey = !r.usable && !r.ridden;
        const char *slug = grey ? "fainted" : P::TypeSlug(r.type);
        char name[40];
        const auto plate = [&](const char *end, float alpha) { std::snprintf(name, sizeof(name), "mon_%s%s", slug, end); Own(pen, k, name, 0.f, 0.f, alpha); };
        if (sel < 1.f) plate("", 1.f);
        if (sel > 0.f) plate("_sel", sel);
        std::snprintf(name, sizeof(name), "disc_%s_84", slug);
        Own(pen, k, name, 28.f, 10.f);
        pen.Faded(grey ? 0.55f : 1.f).Icon(r.icon, 70.f, k.honey ? 47.f : 51.f, 58.f, grey);
        if (r.plus) Plus(pen);

        const float right = k.w - 48.f;
        float room = right - TextX;
        if (r.ridden) room -= SmallPill(pen, 1.f, riding, right, 38.f, Rgb(0xEA, 0xF4, 0xFF), Navy, true) + 18.f;
        const Color ink = grey ? GreyInk : P::TypeInk(r.type, 0.62f);
        Mid(pen, r.name, TextX, 35.f, Ol(34.f, true), grey ? GreyName : White, ink, room, 14.f);
        const bool note = grey && r.refused;
        if (note) pen.Scaled(0.8f, TextX, 56.f).Slice("bl_note_34", TextX, 56.f);
        const float in = note ? 36.f : 0.f;
        Mid(pen, r.line, TextX + in, 73.f, Font{ 24.f, 800, false, 2.2f, 2.f, 0.f }, note ? Amber : grey ? GreyLine : White, ink, room - in, 14.f);
    }

    static void Hints(const Pen &pen, const Skin &k, const RideView &v)
    {
        const std::string back = Back();
        float size = 22.f;
        while (size > 14.f && P::ChipWidth(v.ask, size) + 14.f + P::ChipWidth(back, size) > k.w) size -= 1.f;
        const float w = pen.Faded(v.can ? 1.f : 0.4f).Chip(k.x, FootY, Button::A, v.ask, size);
        // So faint a chip takes no taps by itself, but A does answer: the row says why.
        if (!v.can) UI::Theme::AddPromptHit(DZ::SpotRect(k.x - DZ::PictureLeft(), FootY, w, 46.f), Button::A);
        pen.Chip(k.x + w + 14.f, FootY, Button::B, back, size);
    }

    void DrawRides(UI::Canvas &canvas, const RideView &v, bool honey, const RideClock &c)
    {
        if (!UI::Slices::On(canvas)) return;
        // The app's own entrance slides a docked layer in from further out, under every Menu Motion: this one brings its
        // own. At rest the tag goes, so Full still leaves with the app's short fade.
        if (c.reduced || c.still || c.shown < InTime) canvas.Page(53, UI::Entrance::PageInstant);
        DZ::Begin(canvas);
        const Skin &k = SkinOf(honey);
        const float in = Ease(false, c.shown, 0.f, InTime);
        const Pen pen = Pen(canvas).At(-DZ::PictureLeft() + (c.reduced ? 0.f : 60.f * (1.f - in)), 0.f).Faded(in);
        Own(pen, k, "panel", PanelX, PanelY);
        if (honey) pen.Slice("hc_x_flora_corner_212", 922.f, 876.f);
        else pen.Slice("x_flora_corner_192", 918.f, 914.f);
        if (honey) pen.Slice("hc_p_flora_title_72", 1792.f, 22.f);
        else pen.Slice("p_flora_title_92", 996.f, 8.f);
        Mid(pen, v.title, k.x, 106.f, O3(40.f), White, k.tone.ink, 460.f, 14.f);

        const int n = (int)v.rows.size();
        // The chosen one last: its white outline lies over its neighbours. The one it leaves just before.
        const auto turn = [&](int i) { return i == v.cursor ? 2 : i == c.from ? 1 : 0; };
        for (int pass = 0; pass < 3; pass++)
            for (int i = 0; i < n; i++)
            {
                if (turn(i) != pass) continue;
                const float q = Ease(false, c.shown, Step * (float)(i + 1), InTime);
                const float p = c.from >= 0 && c.from != v.cursor ? Ease(false, c.moved, 0.f, MoveTime) : 1.f;
                Row(pen.At(k.x + (c.reduced ? 0.f : 36.f * (1.f - q)), RowY + Pitch * (float)i).Faded(q), k, v.rows[i], v.riding,
                    pass == 2 ? p : pass == 1 ? 1.f - p : 0.f);
            }
        Hints(pen, k, v);
    }

    bool RidesMoving(const RideView &v, const RideClock &c)
    {
        return c.shown < InTime + Step * (float)v.rows.size() + 0.02f || (c.from >= 0 && c.moved < MoveTime + 0.02f);
    }

    UI::Rect RideRowBox(int i, bool honey)
    {
        const Skin &k = SkinOf(honey);
        return DZ::SpotRect(k.x - DZ::PictureLeft(), RowY + Pitch * (float)i, k.w, RowH);
    }

    UI::Rect RideBox(void) { return DZ::LayerRect(880.f - DZ::PictureLeft(), 0.f, 1040.f, 1080.f); }
}
}
