#pragma once

// What the online pages draw the same way in Alola Edge and Hau'oli Honeycomb (mockup: the design files):
// the title with the mode's colour and the partner, cards that come up from below, answers, steps, hints in the middle.
// 1080p mockup px, on MenuParts' pen. Only for the screens' own .cpp files, as MenuParts.hpp.

#include <functional>
#include <string>
#include <utility>
#include <vector>

#include "Screens/CardKit.hpp"
#include "Screens/MenuParts.hpp"
#include "Screens/OnlinePlaza.hpp"
#include "Screens/PlazaStyled.hpp"
#include "UI/StyleD.hpp"

namespace OneScreen
{
namespace OnlineParts
{
    using namespace MenuParts;
    using namespace CardKit;
    using UI::Theme::Button;

    inline constexpr Color DarkOnGold = Rgb(0x3A, 0x24, 0x00), PaleText = Rgb(0xD8, 0xF0, 0xFF), PillText = Rgb(0xE4, 0xF2, 0xFF);

    // The first character of a name (UTF-8).
    inline std::string First(const std::string &name)
    {
        if (name.empty()) return "?";
        const unsigned char c = (unsigned char)name[0];
        return name.substr(0, c < 0x80 ? 1 : c < 0xE0 ? 2 : c < 0xF0 ? 3 : 4);
    }

    // One line down to `one`, else two at `two`, the middle at `y`.
    inline void Lines(const Pen &pen, const std::string &text, float x, float y, const Font &f, float room, float one, float two, Color ink,
                      Color c = White, DZ::Align align = DZ::Align::Left)
    {
        const P::Wrapped w = P::FitWrap(f, text, room, one, two);
        const bool both = !w.line[1].empty();
        const float step = both ? w.font.size * 0.525f : 0.f;
        for (int i = 0; i < (both ? 2 : 1); i++)
            Mid(pen, w.line[i], x, y + (i == 0 ? -step : step), w.font, c, ink, room, 10.f, align);
    }

    // A name's first letter on its badge slice (124 px), `size` wide.
    inline void Badge(const Pen &pen, const Tone &k, const char *slice, const std::string &name, float x, float y, float size)
    {
        const std::string own = std::string(k.honey ? "hc_" : "") + slice;
        pen.At(x, y + (k.honey ? size * 0.06f : 0.f)).Scaled(size / 124.f, 0.f, 0.f).Slice(own.c_str(), 0.f, 0.f);
        pen.Text(First(name), x + size / 2.f, y + size / 2.f + 1.f, Flat(std::round(size * 0.48f)), White, k.ink, DZ::Anchor::Mid, DZ::Align::Center);
    }

    // A small line on a dark backing, its left end at `x` (or its middle, with `middle`).
    inline void Backed(const Pen &pen, const Tone &k, const std::string &text, float x, float y, float room, bool middle = false)
    {
        const Font f = P::Fit(Flat(22.f), text, room - 32.f, 13.f);
        const float w = P::TextWidth(text, f) + 32.f, r = k.honey ? 21.f : 10.f;
        if (middle) x -= w / 2.f;
        pen.Fill(x, y, w, 42.f, r, Rgb(8, 16, 44, 0xA8));
        pen.Ring(x, y, w, 42.f, r, 2.f, Rgb(0xFF, 0xFF, 0xFF, 0x24));
        pen.Text(text, x + 16.f, y + 21.f, f, PillText, k.ink, DZ::Anchor::Mid);
    }

    // The mode's name on its colour (no mode: the Plaza's), `sub` beside it; in Honeycomb both on the pill, with the mode's icon.
    inline void Head(const Pen &pen, const Tone &k, OnlineMode mode, const std::string &sub, float room = 400.f)
    {
        const bool battle = mode == OnlineMode::Battle, trade = mode == OnlineMode::Trade;
        const std::string title = battle || trade ? OnlineModeTitle(mode) : TR("online.festival_plaza", "Festival Plaza", "Header tab over the Plaza. Max 20");
        if (!k.honey)
        {
            pen.SliceD(battle ? "header_red_520x72" : trade ? "header_teal_520x72" : "header_navy_520x72", 48.f, 48.f);
            Flower(pen, k, "title", 504.f, 32.f);
            Mid(pen, title, 94.f, 84.f, O2(34.f), White, k.ink, 410.f, 22.f);
            if (!sub.empty()) Backed(pen, k, sub, 618.f, 63.f, 760.f);
            return;
        }
        const Font f = P::Fit(Flat(28.f), title, 400.f, 20.f), g = P::Fit(Flat(22.f), sub, room, 13.f);
        const float tw = P::TextWidth(title, f), w = 86.f + tw + (sub.empty() ? 0.f : 16.f + P::TextWidth(sub, g));
        const Color navy = Rgb(0x1B, 0x2A, 0x4A), pale = Rgb(0x4A, 0x6A, 0x8A);
        pen.H3("hc_x_pill_56", 48.f, 48.f, w, 34.f, 35.f);
        Flower(pen, k, "title", 48.f + w - 28.f, 14.f);
        pen.Slice(battle ? "hc_o_t_battle_36" : trade ? "hc_o_t_trade_36" : "hc_t_ticket_36", 60.f, 58.f);
        pen.Text(title, 108.f, 76.f, f, navy, navy, DZ::Anchor::Mid);
        if (!sub.empty()) pen.Text(sub, 108.f + tw + 16.f, 77.f, g, pale, pale, DZ::Anchor::Mid);
    }
    inline std::string With(const std::string &partner)
    {
        return partner.empty() ? std::string()
             : Filled(TR("online.with", "with {name}", "Header subtitle beside the mode (\"with Kai\"). Max 22"), { { "name", partner } });
    }

    // A card's own slice with the look's flower on its corner.
    inline void Card(const Pen &pen, const Tone &k, const char *name, float x, float y, float w)
    {
        pen.Slice((std::string(k.honey ? "hc_" : "") + name).c_str(), x, y);
        Flower(pen, k, "corner", x + w - 88.f, y - 62.f);
    }

    // An answer on the Bag's entries, stretched, its middle at y + 32: gold as strongly as `sel`, grey for the way back.
    inline void Answer(const Pen &pen, const Tone &k, float x, float y, float w, const std::string &text, float sel, bool grey = false)
    {
        const std::string own = k.honey ? "hc_b_opt" : "b_opt";
        if (sel < 1.f) pen.H3((own + (grey ? "_grey" : "")).c_str(), x, y + 1.f, w, 25.f, k.honey ? 37.f : 25.f);
        if (sel > 0.f)
        {
            pen.H3((own + "_sel").c_str(), x, y + 1.f, w, 33.f, k.honey ? 44.f : 33.f, sel);
            Bloom(pen, k, 48, x + (k.honey ? 8.f : 4.f), y + 32.f, sel);
        }
        const bool gold = sel >= 0.5f;
        Mid(pen, text, x + w / 2.f, y + 32.f, Bare(O2(30.f, true), gold), gold ? DarkOnGold : White, k.ink, w - 80.f, 18.f, DZ::Align::Center);
    }

    // The bar of a step that is running, `w` wide.
    inline void Progress(const Pen &pen, float x, float y, float w, float fraction)
    {
        pen.Fill(x, y, w, 14.f, 7.f, Rgb(0x0B, 0x15, 0x30));
        pen.Ring(x, y, w, 14.f, 7.f, 2.f, Rgb(0xFF, 0xFF, 0xFF, 0x38));
        const float room = w - 6.f, p = std::max(8.f, room * std::max(0.f, std::min(1.f, fraction)));
        pen.Fill(x + 3.f, y + 3.f, p, 8.f, 4.f, Rgb(0xFF, 0xC2, 0x1E));
        pen.Fill(x + 3.f, y + 3.f, p, 4.f, 2.f, Rgb(0xFF, 0xE6, 0x80, 0x90));
    }

    inline constexpr float StepsW = 920.f;
    inline float StepsHeight(const OnlineSteps &s) { return s.steps.size() > 2 ? 416.f : 340.f; }
    // The steps' card with its top at `y`: title, the line under it, two or three steps.
    inline void Steps(const Pen &pen, const Tone &k, const OnlineSteps &s, float y, float progress)
    {
        const float x = 960.f - StepsW / 2.f;
        const bool three = s.steps.size() > 2, sub = !s.sub.empty();
        Card(pen, k, three ? "o_card_steps_3" : "o_card_steps_2", x, y, StepsW);
        Lines(pen, s.title, x + 48.f, y + (sub ? 64.f : 82.f), O3(40.f), StepsW - 140.f, 28.f, 28.f, k.ink);
        if (sub) Lines(pen, s.sub, x + 50.f, y + 117.f, O2(22.f), StepsW - 100.f, 18.f, 18.f, k.ink, PaleText);
        static const char *const ticks[] = { "tick_done_40", "tick_busy_40", "tick_todo_40" };
        for (size_t i = 0; i < s.steps.size() && i < 3; i++)
        {
            const float ry = y + 168.f + 76.f * (float)i;
            const OnlineStep::State state = s.steps[i].state;
            const bool busy = state == OnlineStep::Busy;
            pen.SliceD(ticks[(int)state], x + 50.f, ry);
            for (int j = 0; j < 3 && busy; j++) pen.Fill(x + 59.4f + 8.f * (float)j, ry + 17.4f, 5.2f, 5.2f, 2.6f, Rgb(0x0B, 0x15, 0x30));
            Lines(pen, s.steps[i].text, x + 112.f, ry + 20.f, O2(28.f), StepsW - (busy ? 520.f : 170.f), 21.f, 21.f, k.ink,
                  state == OnlineStep::Todo ? Rgb(0xBF, 0xD8, 0xF2) : White);
            if (busy) Progress(pen, x + StepsW - 348.f, ry + 13.f, 300.f, progress);
        }
    }

    inline Pen HeadPen(const Pen &pen, const Screens::PlazaClock &c) { return Arrive(pen, c.still, c.shown, Lead, 0.f, c.reduced ? 0.f : -60.f); }
}
}
