#pragma once

// What the Bag, the PC boxes and the Pokedex draw the same way in Alola Edge and Hau'oli Honeycomb:
// text that fits its place, the backdrop with its leaves, the title, info rows, flowers, the entrance.
// 1080p mockup px, on UI/PlateKit.hpp's pen. Only for the screens' own .cpp files: it opens the names they share.

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <initializer_list>
#include <string>
#include <utility>
#include <vector>

#include "Lang.hpp"
#include "Screens/BattleHud.hpp"
#include "Screens/MenuRest.hpp"
#include "UI/Design.hpp"
#include "UI/LineBreak.hpp"
#include "UI/PlateKit.hpp"
#include "UI/Record.hpp"
#include "UI/Slices.hpp"
#include "UI/Theme.hpp"

namespace OneScreen
{
namespace MenuParts
{
    namespace DZ = UI::Design;
    namespace P = UI::Plate;
    using P::Font;
    using P::Pen;
    using UI::Color;
    using UI::Rgb;

    inline constexpr Color White = Rgb(0xFF, 0xFF, 0xFF), Gold = Rgb(0xFF, 0xD2, 0x3F), Clear = Rgb(0, 0, 0, 0);

    // What the two looks do differently in every menu.
    struct Tone { bool honey; Color ink, label, soft; };
    inline const Tone EdgeTone = { false, Rgb(0x0B, 0x15, 0x30), Rgb(0x9F, 0xD8, 0xFF), Rgb(0xBF, 0xE6, 0xFF) };
    inline const Tone HoneyTone = { true, Rgb(0x14, 0x10, 0x30), Rgb(0xA8, 0xF0, 0xE0), Rgb(0xC8, 0xFF, 0xF2) };

    // --- Text ---

    inline Font O2(float size, bool italic = false) { return Font{ size, 1000, italic, 2.2f, 2.f, 0.f }; }
    inline Font O3(float size, bool italic = true) { return Font{ size, 1000, italic, 3.f, 4.f, 0.f }; }
    inline Font Flat(float size, u16 weight = 1000, bool italic = false) { return Font{ size, weight, italic, 0.f, 0.f, 0.f }; }
    // On gold the outline goes and the text is dark.
    inline Font Bare(Font f, bool gold) { if (gold) f.rim = f.drop = 0.f; return f; }

    // Text with its middle at `y`, smaller down to `least` to fit `room` (0: any width). Its width.
    inline float Mid(const Pen &pen, const std::string &text, float x, float y, Font f, Color c, Color ink, float room = 0.f, float least = 0.f,
                     DZ::Align align = DZ::Align::Left)
    {
        if (room > 0.f)
        {
            f = P::Fit(f, text, room, least);
            // A text wider than any we know of still stays in its place.
            if (P::TextWidth(text, f) > room) f = P::Fit(f, text, room, 10.f);
        }
        pen.Text(text, x, y, f, c, ink, DZ::Anchor::Mid, align);
        return P::TextWidth(text, f);
    }
    // A label: capitals, spaced, the look's own light blue or green.
    inline Font LabelFont(float size = 20.f) { return Font{ size, 1000, false, 2.2f, 2.f, 1.5f }; }
    inline void Label(const Pen &pen, const Tone &k, const std::string &text, float x, float mid, float room, float size = 20.f, float least = 14.f)
    {
        Mid(pen, UI::Theme::Upper(text), x, mid, LabelFont(size), k.label, k.ink, room, least);
    }

    // Wrapped text: smaller down to `least` until its lines fit `most` and `height` (0: any). Still too
    // much: with `cut` the last line ends in "...", else it goes on getting smaller.
    struct Flow
    {
        std::vector<std::string> lines;
        Font font;
        float pitch = 0.f;
        float Height(void) const { return pitch * (float)lines.size(); }
    };
    inline Flow Wrap(Font f, const std::string &text, float room, int most, float lineHeight, float least, float height = 0.f, bool cut = false)
    {
        Flow out;
        if (text.empty()) return out;
        room *= 0.985f;     // the host gets sizes in eighths of a layer pixel: up to 1.4 % more
        const auto cap = [&](float size) {
            const int fit = height > 0.f ? (int)std::floor(height / (size * lineHeight) + 0.001f) : most;
            return std::max(1, std::min(most, fit));
        };
        const auto over = [&] {
            if ((int)out.lines.size() > cap(f.size)) return true;
            for (const std::string &l : out.lines) if (P::TextWidth(l, f) > room) return true;
            return false;
        };
        const float end = cut ? least : 10.f;
        for (;; f.size -= 1.f)
        {
            out.lines = P::WrapLines(f, text, room);
            if (!over() || f.size - 1.f < end) break;
        }
        if ((int)out.lines.size() > cap(f.size))
        {
            out.lines.resize(cap(f.size));
            std::string &last = out.lines.back();
            while (!last.empty() && P::TextWidth(last + "\xE2\x80\xA6", f) > room)
            {
                const size_t at = UI::LineBreak::LastBreak(last);   // a space, or between CJK characters
                last.erase(at == std::string::npos ? 0 : at);
            }
            while (!last.empty() && (last.back() == ' ' || last.back() == '.' || last.back() == ',')) last.pop_back();
            last += "\xE2\x80\xA6";
        }
        out.font = f;
        out.pitch = f.size * lineHeight;
        return out;
    }
    inline void Put(const Pen &pen, const Flow &flow, float x, float top, Color c, Color ink)
    {
        for (size_t i = 0; i < flow.lines.size(); i++)
            pen.Text(flow.lines[i], x, top + flow.pitch * ((float)i + 0.5f), flow.font, c, ink, DZ::Anchor::Mid);
    }

    // --- Slices ---

    // A flower: `name` at (x, y); a bloom by its middle.
    inline void Flower(const Pen &pen, const Tone &k, const char *name, float x, float y, float alpha = 1.f)
    {
        char full[48];
        std::snprintf(full, sizeof(full), "%sf_%s", k.honey ? "hc_" : "", name);
        pen.Slice(full, x, y, alpha);
    }
    inline void Bloom(const Pen &pen, const Tone &k, int size, float cx, float cy, float alpha)
    {
        char name[16];
        std::snprintf(name, sizeof(name), "bloom_%d", size);
        Flower(pen, k, name, cx - size / 2.f, cy - size / 2.f, alpha);
    }
    inline void InfoRow(const Pen &pen, const Tone &k, float x, float y, float w, float h)
    {
        const float r = k.honey ? h / 2.f : 12.f;
        pen.Fill(x, y, w, h, r, k.honey ? Rgb(4, 40, 60, 0x80) : Rgb(8, 24, 70, 0x6B));
        pen.Ring(x, y, w, h, r, 2.f, Rgb(0xFF, 0xFF, 0xFF, 0x1A));
    }
    // A menu entry on the h3 slices `own`, `own`_sel and `own`_grey, `w` wide, its text `inset` in; gold as strongly as `sel`.
    inline void Entry(const Pen &pen, const Tone &k, const std::string &own, float x, float y, float w, const std::string &text, float inset,
                      float sel, bool grey, bool middle)
    {
        const float right = k.honey ? 37.f : 25.f;
        pen.H3((own + (grey ? "_grey" : "")).c_str(), x, y, w, 25.f, right);
        if (sel > 0.f)
        {
            pen.H3((own + "_sel").c_str(), x, y, w, 33.f, k.honey ? 44.f : 33.f, sel);
            Bloom(pen, k, 48, x + 1.f, y + 31.f, sel);
        }
        const bool gold = sel >= 0.5f;
        const Color c = gold ? k.ink : grey ? Rgb(0xD4, 0xDA, 0xE8) : White;
        Mid(pen, text, middle ? x + w / 2.f : x + inset, y + 31.f, Bare(O2(28.f, true), gold), c, k.ink, w - 86.f, 20.f,
            middle ? DZ::Align::Center : DZ::Align::Left);
    }
    // --- Buttons over the game's own picture. They take no taps: the screen says where its taps are. ---

    inline float FaceRoom(UI::Theme::Button b) { return b == UI::Theme::Button::Start ? 56.f : b == UI::Theme::Button::Select ? 62.f : 32.f; }
    // A button hint like Pen::Chip's, also for START and SELECT.
    inline float HintWidth(UI::Theme::Button b, const std::string &label) { return P::ChipWidth(label) + FaceRoom(b) - 32.f; }
    inline void Hint(const Pen &pen, float x, float y, UI::Theme::Button b, const std::string &label)
    {
        pen.H3("chip_46", x, y, HintWidth(b, label), 25.f, 25.f);
        if (b == UI::Theme::Button::Start || b == UI::Theme::Button::Select) pen.SliceD(b == UI::Theme::Button::Start ? "button_start" : "button_select", x + 1.f, y);
        else pen.Face(b, x + 8.f, y + 7.f);
        pen.Text(label, x + 18.f + FaceRoom(b), y + 23.f, Font{ 22.f, 900, false, 0.f, 0.f, 0.f }, White, DZ::Ink, DZ::Anchor::Mid);
    }
    // A button on a plate, 46 px, its middle at (cx, cy).
    inline void KeyCap(const Pen &pen, const Tone &k, UI::Theme::Button b, float cx, float cy)
    {
        pen.Fill(cx - 26.f, cy - 26.f, 52.f, 52.f, 26.f, k.ink);
        pen.At(cx - 23.f, cy - 23.f).Scaled(46.f / 32.f, 0.f, 0.f).Face(b, 0.f, 0.f);
    }

    // A round opening in the backdrop, on the 1080p picture: the Summary's window onto the game's 3D model.
    struct Hole { float x, y, r; };
    // The part of a flat shape that lies outside `hole`. `sides` gives its left and right end at a height.
    template <typename Sides>
    inline void Around(const Pen &pen, const Hole &hole, float top, float bottom, const Sides &sides, Color c)
    {
        const auto whole = [&](float y0, float y1) {
            if (y1 <= y0) return;
            const std::pair<float, float> a = sides(y0), b = sides(y1);
            const float xy[8] = { a.first, y0, a.second, y0, b.second, y1, b.first, y1 };
            pen.Path(xy, 4, c);
        };
        whole(top, std::min(bottom, hole.y - hole.r));
        whole(std::max(top, hole.y + hole.r), bottom);
        constexpr int Rows = 28;
        for (int side = 0; side < 2; side++)
        {
            float outer[Rows + 1][2], inner[Rows + 1][2];
            int n = 0;
            const auto flush = [&]() {
                float xy[4 * (Rows + 1)];
                for (int i = 0; i < n; i++)
                {
                    xy[2 * i] = outer[i][0]; xy[2 * i + 1] = outer[i][1];
                    xy[4 * n - 2 - 2 * i] = inner[i][0]; xy[4 * n - 1 - 2 * i] = inner[i][1];
                }
                if (n > 1) pen.Path(xy, 2 * n, c);
                n = 0;
            };
            for (int i = 0; i <= Rows; i++)
            {
                const float a = 3.14159265f * i / Rows, y = hole.y - hole.r * std::cos(a), half = hole.r * std::sin(a);
                if (y < top || y > bottom) { flush(); continue; }
                const std::pair<float, float> s = sides(y);
                const float from = side ? s.second : s.first, to = side ? std::max(s.first, hole.x + half) : std::min(s.second, hole.x - half);
                if (side ? to >= from : to <= from) { flush(); continue; }
                outer[n][0] = from; outer[n][1] = y;
                inner[n][0] = to; inner[n++][1] = y;
            }
            flush();
        }
    }
    // Opaque: the game's own screen is behind. With a `hole` the game's picture shows there.
    inline void Backdrop(UI::Canvas &canvas, const Tone &k, const Hole *hole = nullptr, float topLeavesX = 90.f)
    {
        if (!UI::Slices::On(canvas)) return;
        const Pen pen(canvas);
        const Color top = k.honey ? Rgb(0x0E, 0x5C, 0x74) : Rgb(0x14, 0x40, 0x8C), end = k.honey ? Rgb(0x06, 0x2F, 0x42) : Rgb(0x08, 0x1A, 0x46);
        const Color middle = Rgb((u8)((top.r + end.r) / 2), (u8)((top.g + end.g) / 2), (u8)((top.b + end.b) / 2));
        const UI::s32 l = std::min<UI::s32>(-14, (UI::s32)std::floor(DZ::Sx(DZ::PictureLeft())));
        const UI::Rect all = { l, 0, 400 - 2 * l, 240 };
        if (hole == nullptr) canvas.Gradient(all, 0, top, middle, end);
        else
        {
            // The same gradient left, right, above and below of the square round the hole...
            const UI::s32 x0 = (UI::s32)std::floor(DZ::Sx(hole->x - hole->r)), x1 = (UI::s32)std::ceil(DZ::Sx(hole->x + hole->r));
            const UI::s32 y0 = (UI::s32)std::floor(DZ::Sy(hole->y - hole->r)), y1 = (UI::s32)std::ceil(DZ::Sy(hole->y + hole->r));
            const UI::Rect parts[4] = { { l, 0, x0 - l, 240 }, { x1, 0, all.Right() - x1, 240 }, { x0 - 1, 0, x1 - x0 + 2, y0 }, { x0 - 1, y1, x1 - x0 + 2, 240 - y1 } };
            for (const UI::Rect &part : parts)
            {
                UI::Record::Clip(canvas.RecordSlot(), part);
                canvas.Gradient(all, 0, top, middle, end);
            }
            P::PagePen(canvas);     // the picture's own clip again
            // ...and the square's corners in rows so low that each is one colour. Each reaches a little under
            // the next one and over the four parts, so no seam shows.
            const float left = hole->x - hole->r - 8.f, right = hole->x + hole->r + 8.f, from = hole->y - hole->r - 8.f, to = hole->y + hole->r + 8.f;
            constexpr float Row = 12.f;
            for (float y = from; y < to; y += Row)
            {
                const float low = std::min(to, y + Row + 3.f), t = (y + Row / 2.f) / 1080.f;
                const auto mix = [t](u8 a, u8 b) { return (u8)std::lround(a + (b - a) * t); };
                const Color c = Rgb(mix(top.r, end.r), mix(top.g, end.g), mix(top.b, end.b));
                for (float side : { -1.f, 1.f })
                {
                    constexpr int Steps = 4;
                    float xy[2 * (Steps + 3)] = { side < 0.f ? left : right, low, side < 0.f ? left : right, y };
                    for (int i = 0; i <= Steps; i++)
                    {
                        const float at = y + (low - y) * i / Steps, d = at - hole->y;
                        xy[4 + 2 * i] = hole->x + side * std::sqrt(std::max(0.f, hole->r * hole->r - d * d));
                        xy[5 + 2 * i] = at;
                    }
                    pen.Path(xy, Steps + 3, c);
                }
            }
        }
        const Hole none = { 0.f, -9999.f, 1.f };
        const Hole &open = hole != nullptr ? *hole : none;
        if (k.honey)
        {
            static const float hexes[3][3] = { { 150.f, 930.f, 300.f }, { 610.f, 1080.f, 210.f }, { 430.f, 170.f, 170.f } };
            for (const float *h : hexes)
            {
                const auto sides = [h](float y) {
                    const float half = h[2] - std::fabs(y - h[1]) / 1.7320508f;
                    return std::make_pair(h[0] - half, h[0] + half);
                };
                const float tall = h[2] * 0.8660254f;
                if (hole != nullptr && std::fabs(open.y - h[1]) < open.r + tall && std::fabs(open.x - h[0]) < open.r + h[2])
                {
                    // Its widest line is a corner of the shape.
                    Around(pen, open, h[1] - tall, h[1], sides, Rgb(0xFF, 0xFF, 0xFF, 0x0B));
                    Around(pen, open, h[1], h[1] + tall, sides, Rgb(0xFF, 0xFF, 0xFF, 0x0B));
                    continue;
                }
                float xy[12];
                for (int i = 0; i < 6; i++)
                {
                    xy[2 * i] = h[0] + h[2] * std::cos(i * 3.14159265f / 3.f);
                    xy[2 * i + 1] = h[1] + h[2] * std::sin(i * 3.14159265f / 3.f);
                }
                pen.Path(xy, 6, Rgb(0xFF, 0xFF, 0xFF, 0x0B));
            }
        }
        else
        {
            static const float bands[3][2] = { { -120.f, 190.f }, { 230.f, 90.f }, { 470.f, 260.f } };
            for (const float *b : bands)
            {
                const auto sides = [b](float y) {
                    const float x = b[0] + 620.f * (1080.f - y) / 1080.f;
                    return std::make_pair(x, x + b[1]);
                };
                if (hole != nullptr) Around(pen, open, 0.f, 1080.f, sides, Rgb(0xFF, 0xFF, 0xFF, 0x0A));
                else
                {
                    const float xy[8] = { b[0], 1080.f, b[0] + 620.f, 0.f, b[0] + 620.f + b[1], 0.f, b[0] + b[1], 1080.f };
                    pen.Path(xy, 4, Rgb(0xFF, 0xFF, 0xFF, 0x0A));
                }
            }
        }
        // The leaves with the Summary's opening cut out of them (plugin/tools/cut_window_leaves.py).
        Flower(pen, k, hole != nullptr && !k.honey ? "back_window" : "back", DZ::PictureLeft(), k.honey ? 560.f : 440.f);
        Flower(pen, k, hole != nullptr ? "back_top_window" : "back_top", topLeavesX, 0.f);
    }

    // The panel at the right: in Alola Edge it runs on to the picture's edge, however wide that is.
    inline void SidePanel(const Pen &pen, const Tone &k, const char *name, float x, float y, float w)
    {
        if (k.honey) pen.Slice((std::string("hc_") + name).c_str(), x, y);
        else if (DZ::Side() <= 0.f) pen.Slice(name, x, y);
        else pen.H3(name, x, y, w + DZ::Side(), 110.f, 12.f);
    }

    // The rest picture (MenuRest.hpp) looks over the panel's upper edge (its middle line is at `edge`), its left side
    // at x + 18. Draw it right after the panel: only its lower part (rest_b) reaches below the edge.
    inline void Peek(const Pen &pen, const MenuRest &c, bool still, float x, float edge)
    {
        const float up = RestUp(c, still);
        if (up <= 0.f) return;
        const float h = 60.f * up;
        pen.Upper(RestBlinks(c, still) ? "rest_a_blink" : "rest_a", x, edge + 3.f - h, h);
        pen.Slice("rest_b", x, edge - 5.f, std::max(0.f, (up - 0.7f) / 0.3f));
    }

    // The field lists' panel, one picture per height (ChoiceStyled.cpp): Honeycomb's stretches between its ends, Edge's
    // is its left part and its right end.
    inline void TalkPanel(const Pen &pen, const Tone &k, int tall, float x, float y, float w)
    {
        const std::string name = (k.honey ? "hc_bl_talk_list_" : "bl_talk_list_") + std::to_string(tall);
        if (k.honey) { pen.H3(name.c_str(), x, y, w, 40.f, 40.f); return; }
        const float end = 60.f;
        pen.Part(name.c_str(), x, y, 0.f, w - end);
        pen.Part(name.c_str(), x + w - 960.f, y, 960.f - end, 960.f);
    }

    // The screen's name: on the navy plate, or in Honeycomb on a pill with its `icon` slice.
    inline void Title(const Pen &pen, const Tone &k, const std::string &title, const char *icon)
    {
        if (!k.honey)
        {
            pen.SliceD("header_navy_520x72", 48.f, 48.f);
            Flower(pen, k, "title", 504.f, 32.f);
            Mid(pen, title, 94.f, 84.f, O2(34.f), White, k.ink, 430.f, 24.f);
            return;
        }
        const Font f = P::Fit(Flat(28.f), title, 400.f, 20.f);
        const float w = 86.f + P::TextWidth(title, f);
        const Color navy = Rgb(0x1B, 0x2A, 0x4A);
        pen.H3("hc_x_pill_56", 48.f, 48.f, w, 34.f, 35.f);
        Flower(pen, k, "title", 48.f + w - 28.f, 14.f);
        pen.Slice(icon, 60.f, 58.f);
        pen.Text(title, 108.f, 76.f, f, navy, navy, DZ::Anchor::Mid);
    }

    inline void Shade(const Pen &screen, float alpha) { screen.Faded(alpha).Cover(Rgb(6, 12, 34, 0x8C)); }

    inline std::string Filled(const char *text, std::initializer_list<std::pair<const char *, std::string>> with) { return Lang::Fill(text, with); }

    // --- Motion ---

    inline constexpr float In = 0.42f, Fade = 0.16f;
    inline float Ease(bool still, float t, float from, float length) { return still ? 1.f : Screens::Hud::K(t, from, length, Screens::Hud::OutCubic); }
    // A group on its way in: from (dx, dy), fading in over the first two thirds.
    inline Pen Arrive(const Pen &pen, bool still, float t, float delay, float dx, float dy)
    {
        if (still) return pen;
        const float rest = 1.f - Ease(still, t, delay, In), linear = std::max(0.f, std::min(1.f, (t - delay) / In));
        return pen.At(dx * rest, dy * rest).Faded(std::min(1.f, 1.5f * linear));
    }
    // How gold place `i` is while the cursor goes from `from`, `t` seconds ago, to `to`.
    inline float Weight(bool still, float t, int from, int i, int to)
    {
        const float p = from < 0 || from == to ? 1.f : Ease(still, t, 0.f, Fade);
        return i == to ? p : i == from ? 1.f - p : 0.f;
    }
}
}
