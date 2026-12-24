#pragma once

// What the Battle Tree (TreeStyled.cpp) and the link battle's pages draw the same way in Alola Edge and
// Hau'oli Honeycomb: a Pokemon on its plate, a window with a question, the entrance. 1080p mockup px, on MenuParts' pen. Only for
// the screens' own .cpp files, as MenuParts.hpp.

#include <functional>
#include <string>
#include <vector>

#include "Screens/MenuParts.hpp"
#include "Screens/TreeClock.hpp"

namespace OneScreen
{
namespace TreeParts
{
    using namespace MenuParts;
    using UI::Theme::Button;

    inline constexpr float CursorTime = 0.14f, WindowTime = 0.18f;
    inline constexpr Color Dark = Rgb(0x3A, 0x24, 0x00), Night = Rgb(0x0B, 0x15, 0x30);

    inline std::string Own(const Tone &k, const std::string &name) { return (k.honey ? "hc_t_" : "t_") + name; }
    inline Font Thin(float size) { return Font{ size, 800, false, 2.2f, 2.f, 0.f }; }

    // One line down to `least`, or two of that size.
    inline void Block(const Pen &pen, const std::string &text, float x, float mid, const Font &f, Color c, Color ink, float room, float least, DZ::Align align = DZ::Align::Left)
    {
        const Font one = P::Fit(f, text, room, least);
        if (P::TextWidth(text, one) <= room) { pen.Text(text, x, mid, one, c, ink, DZ::Anchor::Mid, align); return; }
        const Flow flow = Wrap(one, text, room, 2, 1.05f, 13.f);
        for (size_t i = 0; i < flow.lines.size(); i++)
            pen.Text(flow.lines[i], x, mid + flow.pitch * ((float)i + 0.5f - (float)flow.lines.size() / 2.f), flow.font, c, ink, DZ::Anchor::Mid, align);
    }
    // One size for a whole list.
    inline float Common(const std::vector<std::string> &texts, const Font &f, const std::function<float(size_t)> &room, float least)
    {
        float size = f.size;
        for (size_t i = 0; i < texts.size(); i++) size = std::min(size, P::Fit(f, texts[i], room(i), least).size);
        return size;
    }

    // An answer, 64 high; gold as strongly as `sel`.
    inline void Answer(const Pen &pen, const Tone &k, const std::string &text, float x, float y, float w, float sel)
    {
        const std::string row = k.honey ? "hc_bl_talk_row" : "bl_talk_row";
        if (sel < 1.f) pen.H3(row.c_str(), x, y, w, 40.f, 40.f);
        if (sel > 0.f) pen.H3((row + "_sel").c_str(), x, y, w, 40.f, 40.f, sel);
        if (sel > 0.f) Bloom(pen, k, 48, x + (k.honey ? 8.f : 4.f), y + 33.f, sel);
        const bool gold = sel >= 0.5f;
        Mid(pen, text, x + w / 2.f, y + 33.f, Bare(O2(30.f, true), gold), gold ? Dark : White, k.ink, w - 100.f, 16.f, DZ::Align::Center);
    }

    // The talk window's panel, 76 * `tall` + 46 high. Alola Edge's stripes repeat every 60 px: widths 960 less a multiple of 60 show
    // no seam (600, 720, 780, 840, 960).
    inline void TalkPanel(const Pen &pen, const Tone &k, float x, float y, float w, int tall)
    {
        const std::string name = std::string(k.honey ? "hc_" : "") + "bl_talk_list_" + std::to_string(tall);
        if (k.honey) pen.H3(name.c_str(), x, y, w, 40.f, 40.f);
        else
        {
            pen.Part(name.c_str(), x, y, 0.f, w - 60.f);
            pen.Part(name.c_str(), x + w - 960.f, y, 900.f, 960.f);
        }
    }

    struct Line { std::string text; Font font; Color color; };
    // A window with the game's words and its answers. `x`: its left; `y`: its top, or with `middle` its middle. Where it ends.
    inline float Window(const Pen &pen, const Tone &k, const std::vector<Line> &lines, const std::vector<std::string> &choices, int choice, const Screens::TreeClock &c,
                       float x, float y, float w, float answers, bool corner, bool middle = false)
    {
        std::vector<Flow> flows;
        float text = 0.f;
        for (const Line &l : lines)
        {
            if (l.text.empty()) continue;
            flows.push_back(Wrap(l.font, l.text, w - 100.f, 2, 1.25f, 20.f));
            text += flows.back().Height() + (flows.size() > 1 ? 8.f : 0.f);
        }
        const int n = std::min((int)choices.size(), 4);
        const float list = 78.f * (float)n - 14.f, in = 40.f + text + (n > 0 ? 26.f + list : 0.f) + 40.f;
        // The panels come in steps of a row; what is left over goes above and below.
        const int tall = std::max(1, std::min(9, (int)std::ceil((in - 46.f) / 76.f)));
        if (middle) y -= std::round((76.f * (float)tall + 46.f) / 2.f);
        TalkPanel(pen, k, x, y, w, tall);
        if (corner) Flower(pen, k, "corner", x + w - 88.f, y - 62.f);
        float at = y + 40.f + std::max(0.f, (76.f * (float)tall + 46.f - in) / 2.f);
        size_t f = 0;
        for (const Line &l : lines)
        {
            if (l.text.empty()) continue;
            const Flow &flow = flows[f++];
            for (const std::string &s : flow.lines)
            {
                pen.Text(s, x + w / 2.f, at + flow.pitch / 2.f, flow.font, l.color, k.ink, DZ::Anchor::Mid, DZ::Align::Center);
                at += flow.pitch;
            }
            at += 8.f;
        }
        at += 18.f;
        for (int gold = 0; gold < 2; gold++)        // the gold one last: its white line reaches over its neighbours
            for (int i = 0; i < n; i++)
            {
                const float sel = Weight(false, c.chosen, c.choiceFrom, i, choice);
                if ((sel > 0.f) == (gold == 1)) Answer(pen, k, choices[i], x + (w - answers) / 2.f, at + 78.f * (float)i, answers, sel);
            }
        return y + 76.f * (float)tall + 46.f;
    }
    inline float WindowIn(const Screens::TreeClock &c) { return Ease(false, c.window, 0.f, WindowTime); }
    inline Pen Rising(const Pen &pen, const Screens::TreeClock &c) { const float in = WindowIn(c); return pen.At(0.f, c.reduced ? 0.f : 30.f * (1.f - in)).Faded(in); }

    // How gold place `i` is.
    inline float Lit(const Screens::TreeClock &c, int i, int cursor)
    {
        const float p = c.from < 0 || c.from == cursor ? 1.f : Ease(false, c.moved, 0.f, CursorTime);
        return i == cursor ? p : i == c.from ? 1.f - p : 0.f;
    }

    // A group on its way in; Reduced only fades.
    inline Pen Enter(const Pen &pen, const Screens::TreeClock &c, float delay, float dx, float dy) { return Arrive(pen, false, c.shown, 0.05f + delay, c.reduced ? 0.f : dx, c.reduced ? 0.f : dy); }

    // --- A Pokemon ---

    struct Mon { std::string name, level, hp; u16 icon = 0; u8 type = 0xFF, gender = 2; bool ready = false, shiny = false, egg = false; };
    inline const char *TypeOf(const Mon &m) { return P::TypeSlug(m.type); }

    inline void Portrait(const Pen &pen, const Tone &k, const Mon &m, float x, float y, float size)
    {
        char name[40];
        const bool small = size < 100.f;
        const float own = small ? 84.f : k.honey ? 118.f : 210.f;
        if (small) std::snprintf(name, sizeof(name), "%sbl_disc_%s_84", k.honey ? "hc_" : "", TypeOf(m));
        else std::snprintf(name, sizeof(name), k.honey ? "hc_p_gem_%s_118" : "p_portrait_%s_210", TypeOf(m));
        // The menus' gem is as high as its picture, the battle's stands in the middle of a square.
        const float down = k.honey && !small ? size * 0.06f : 0.f;
        pen.At(x, y + down).Scaled(size / own, 0.f, 0.f).Slice(name, 0.f, 0.f);
        if (m.ready) pen.Icon(m.icon, x + size / 2.f, y + size / 2.f - (k.honey ? 2.f : 0.f), size * (k.honey ? 0.62f : 0.72f), false);
    }

    // A plate in the type's colour, `w` wide and 160 high. `lit`: the white line; `out`: grey, it can't go in any more.
    inline void MonPlate(const Pen &at, const Tone &k, const Mon &m, float w, float lit, bool out)
    {
        const Pen pen = at.Faded(out ? 0.62f : 1.f), words = at.Faded(out ? 0.8f : 1.f);
        const float left = 48.f, right = k.honey ? 84.f : 48.f, tx = 180.f, end = w - 48.f, drawing = w - (k.honey ? 170.f : 168.f);
        pen.H3(Own(k, std::string("mon_") + (out || m.egg ? "out" : TypeOf(m))).c_str(), 0.f, 0.f, w, left, right);
        // The type's drawing stands right of everything on the second line.
        if (!m.egg) pen.Slice((std::string("t_motif_") + TypeOf(m)).c_str(), drawing, 18.f, out ? 0.5f : 1.f);
        Portrait(pen, k, m, 42.f, 15.f, 130.f);
        if (lit > 0.f)
        {
            at.H3(Own(k, "mon_ring").c_str(), 0.f, 0.f, w, left, right, lit);
            Bloom(at, k, 60, k.honey ? 8.f : 6.f, 80.f, lit);
        }
        // The name with its marks, then the level and the HP.
        const float marks = (m.gender < 2 ? 34.f : 0.f) + (m.shiny ? 34.f : 0.f);
        float mark = tx + Mid(words, m.name, tx, 57.f, O3(32.f), m.shiny ? Gold : White, k.ink, end - tx - marks, 18.f) + 12.f;
        if (m.gender < 2)
        {
            const float g = k.honey ? 30.f : 26.f;
            words.Slice(k.honey ? (m.gender == 0 ? "hc_t_male_30" : "hc_t_female_30") : m.gender == 0 ? "gender_male_26" : "gender_female_26", mark, 57.f - g / 2.f);
            mark += 34.f;
        }
        if (m.shiny) words.Slice("mark_shiny_28", mark, 43.f);
        const float y = 104.f;
        float x = tx + 1.f;
        if (!m.level.empty())
        {
            std::string word = Filled(TR("mon.level", "Lv. {level}", "Level on plates and cards; {level} a number. Max 8"), { { "level", "" } });
            while (!word.empty() && word.back() == ' ') word.pop_back();
            x += Mid(words, word, x, y + 2.f, O2(22.f), Gold, k.ink) + 3.f;
            x += Mid(words, m.level, x, y, O2(27.f), White, k.ink) + 14.f;
        }
        if (m.hp.empty()) return;
        const std::string hp = TR("mon.hp", "HP", "HP label, as the game abbreviates it. Max 3");
        Font label = O2(20.f), value = O2(25.f);
        while (value.size > 14.f && x + P::TextWidth(hp, label) + 6.f + P::TextWidth(m.hp, value) > drawing - 4.f) { value.size -= 1.f; label.size -= 0.8f; }
        x += Mid(words, hp, x, y + 1.f, label, k.label, k.ink) + 6.f;
        Mid(words, m.hp, x, y, value, White, k.ink);
    }
}
}
