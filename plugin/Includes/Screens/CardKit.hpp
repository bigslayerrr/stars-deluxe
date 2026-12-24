#pragma once

// What a card over the picture draws the same way in Alola Edge and Hau'oli Honeycomb: the clock it moves by,
// where a tap on it lands, the hints under it, how it comes up, an answer. 1080p mockup px, on MenuParts' pen. The drawing parts
// (CardKit) are only for the screens' own .cpp files, as MenuParts.hpp; LinkClock and LinkMoving (GameMessageStyled.cpp) for any.

#include <algorithm>
#include <string>
#include <utility>
#include <vector>

#include "Screens/MenuParts.hpp"
#include "Screens/PlazaStyled.hpp"
#include "Screens/TreeClock.hpp"

namespace OneScreen
{
namespace Screens
{
    // still: Menu Motion Off, where also nothing fades between pages.
    struct LinkClock : TreeClock { bool still = false; };
    bool LinkMoving(const LinkClock &clock);
}

namespace CardKit
{
    using namespace MenuParts;
    using UI::Theme::Button;

    // Where a tap on (x, y, w, h) of a page lands: the page shrinks about its middle on a narrow picture (PagePen).
    inline UI::Rect PageSpot(float x, float y, float w, float h)
    {
        const float s = DZ::Fit();
        return DZ::SpotRect(960.f + (x - 960.f) * s, 540.f + (y - 540.f) * s, w * s, h * s);
    }

    // Hints side by side, their middle at `cx` (or from `cx` on, with `left`). They take taps where they are at rest.
    using Hints = std::vector<std::pair<Button, std::string>>;
    inline float HintsWidth(const Hints &hints)
    {
        float w = -14.f;
        for (const auto &h : hints) w += HintWidth(h.first, h.second) + 14.f;
        return w;
    }
    inline void PutHints(const Pen &pen, const Hints &hints, float cx, float y, bool left = false)
    {
        float x = left ? cx : cx - HintsWidth(hints) / 2.f;
        for (const auto &h : hints)
        {
            const float w = HintWidth(h.first, h.second);
            Hint(pen, x, y, h.first, h.second);
            UI::Theme::AddPromptHit(PageSpot(x, y, w, 46.f), h.first);
            x += w + 14.f;
        }
    }

    inline Screens::PlazaClock PageClock(const Screens::LinkClock &c) { Screens::PlazaClock p; p.shown = c.shown; p.reduced = c.reduced; p.still = c.still; return p; }

    inline constexpr float CardIn = 0.3f, Lead = 0.05f;
    // A card on its way in: 40 px from below. Reduced: only fades.
    inline Pen CardPen(const Pen &pen, const Screens::PlazaClock &c, float delay = 0.f)
    {
        if (c.still) return pen;
        const float in = Ease(false, c.shown, Lead + delay, CardIn);
        return pen.At(0.f, c.reduced ? 0.f : 40.f * (1.f - in)).Faded(std::min(1.f, std::max(0.f, (c.shown - Lead - delay) / CardIn) * 1.5f));
    }

    // The look's own slice of the cards' set ("o_entry", "hc_o_entry").
    inline std::string O(const Tone &k, const char *name) { return std::string(k.honey ? "hc_o_" : "o_") + name; }

    inline void Entry(const Pen &pen, const Tone &k, float x, float y, float w, float h, float sel, bool off = false)
    {
        // Its ends keep their shape at any height.
        const float s = h / 106.f, left = 36.f, right = k.honey ? 58.f : 36.f;
        const Pen at = pen.At(x, y).Scaled(s, 0.f, 0.f);
        if (sel < 1.f) at.H3(O(k, off ? "entry_off" : "entry").c_str(), 0.f, 0.f, w / s, left, right);
        if (sel > 0.f) at.H3(O(k, "entry_sel").c_str(), 0.f, 0.f, w / s, left, right, sel);
        if (sel > 0.f) Bloom(pen, k, 60, x + (k.honey ? 8.f : 4.f), y + h / 2.f, sel);
    }
}
}
