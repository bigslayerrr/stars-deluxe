#pragma once

// What the link battle's and the link trade's pages (OnlineBattleStyled.cpp, OnlineTradeStyled.cpp) draw the same way: the page with
// its big panel, plates, pills, tabs, a question with its answers. 1080p mockup px, on MenuParts' pen. Only for the screens' own
// .cpp files, as MenuParts.hpp.

#include <string>
#include <vector>

#include "Screens/CardKit.hpp"
#include "Screens/OnlineBattleStyled.hpp"
#include "Screens/OnlineParts.hpp"
#include "Screens/TreeParts.hpp"

namespace OneScreen
{
namespace OnlinePage
{
    using namespace CardKit;
    using namespace OnlineParts;
    using namespace TreeParts;
    using OnlineParts::Hints;

    inline constexpr float LeftX = 48.f, LeftW = 640.f, DockX = 736.f, DockY = 48.f, DockH = 984.f, FootY = 950.f;
    inline constexpr Color GoldInk = Rgb(0x6A, 0x46, 0x00), Pill = Rgb(0x14, 0x18, 0x2B), Busy = Rgb(0xFF, 0xC2, 0x1E);

    struct Dock { float x, right; float W(void) const { return right - x; } };     // where the big panel's content goes
    inline Dock DockOf(const Tone &k) { return k.honey ? Dock{ 776.f, 1832.f } : Dock{ 784.f, 1872.f }; }

    inline Font Spaced(float size) { return Font{ size, 1000, false, 2.2f, 2.f, 1.f }; }

    inline std::string PartnerOf(const std::string &partner)
    {
        return partner.empty() ? std::string(TR("online.partner_title", "Your partner", "Online screens: the other player when their name isn't known. Max 16")) : partner;
    }
    inline std::string BackWord(void) { return TR("online.back", "Back", "Online screens: B prompt. Max 14"); }
    inline Hints OkBack(void) { return { { Button::A, TR("online.ok", "OK", "Online screens: A prompt on a yes/no card. Max 10") }, { Button::B, BackWord() } }; }

    // A page of its own: the look's ground, all of the game covered. Returns its pen.
    inline Pen Page(UI::Canvas &canvas, const Tone &k, int id)
    {
        DZ::Begin(canvas);
        UI::StyleD::Page(canvas, (u16)(id + (k.honey ? 1 : 0)));
        const Pen pen = P::PagePen(canvas);
        Backdrop(canvas, k);
        return pen;
    }

    // A pill with a short word, `h` high, its left end at `x` or its right end with `right`. A tick stands before the word.
    inline constexpr float TickPad = 8.f;
    inline Font PillFont(const std::string &text, float h, float room, float size) { return P::Fit(Font{ size > 0.f ? size : std::round(h * 0.56f), 1000, false, 0.f, 0.f, 0.5f }, text, room, 13.f); }
    inline float PillWidth(const std::string &text, float h, float room, float size = 0.f, bool tick = false)
    {
        return std::round(P::TextWidth(text, PillFont(text, h, room, size)) + 34.f + (tick ? h - TickPad + 4.f : 0.f));
    }
    inline float PutPill(const Pen &pen, const std::string &text, float x, float y, float h, Color fill, Color ink, float room, bool right = false, float size = 0.f, bool tick = false)
    {
        const float w = PillWidth(text, h, room, size, tick), in = tick ? h - TickPad + 4.f : 0.f;
        if (right) x -= w;
        pen.Fill(x - 3.f, y - 3.f, w + 6.f, h + 6.f, h / 2.f + 3.f, Night);
        pen.Fill(x, y, w, h, h / 2.f, fill);
        if (tick) pen.At(x + TickPad, y + 4.f).Scaled((h - 8.f) / 40.f, 0.f, 0.f).SliceD("tick_done_40", 0.f, 0.f);
        Mid(pen, text, x + 17.f + in, y + h / 2.f, PillFont(text, h, room, size), ink, ink);
        return w;
    }

    // lift: "with Kai" this far higher (1080p px); the team page's sits over its "3rd" tag otherwise (Thor, 2026-12-23).
    inline void BigPanel(const Pen &pen, const Tone &k, bool cluster, const std::string &partner, float &pillLeft, float lift = 0.f)
    {
        const float side = k.honey ? 0.f : DZ::Side();
        if (k.honey || side <= 0.f) pen.Slice(O(k, "dock").c_str(), DockX, DockY);
        else pen.H3("o_dock", DockX, DockY, 1184.f + side, 110.f, 12.f);
        Flower(pen, k, "line_left", DockX, DockY + DockH - 440.f);
        if (cluster) Flower(pen, k, "cluster", (k.honey ? 1872.f : 1920.f + side) - 380.f, DockY + DockH - 280.f);
        Flower(pen, k, "corner", k.honey ? 1784.f : DockX - 86.f, k.honey ? -14.f : -10.f);
        // "with Kai", clear of the flower.
        const std::string with = With(partner);
        const float right = k.honey ? 1772.f : 1872.f, r = k.honey ? 21.f : 10.f;
        pillLeft = right;
        if (with.empty()) return;
        const Font f = P::Fit(Flat(22.f), with, 250.f, 13.f);
        const float w = std::round(P::TextWidth(with, f) + 36.f);
        pillLeft = right - w;
        pen.Fill(pillLeft, 97.f - lift, w, 42.f, r, Rgb(8, 16, 44, 0xA8));
        pen.Ring(pillLeft, 97.f - lift, w, 42.f, r, 2.f, Rgb(0xFF, 0xFF, 0xFF, 0x24));
        pen.Text(with, pillLeft + 18.f, 118.f - lift, f, PillText, k.ink, DZ::Anchor::Mid);
    }

    inline void Tab(const Pen &pen, const Tone &k, float x, float w, const std::string &text, bool on)
    {
        const std::string name = O(k, !on ? "tab" : k.honey ? "tab_on" : "tab_on_sel");
        const float cap = k.honey ? 34.f : 40.f;
        const Pen at = pen.Faded(on ? 1.f : 0.6f);
        if (w == 230.f) at.Slice(name.c_str(), x, 86.f);
        else at.H3(name.c_str(), x, 86.f, w, cap, cap);
        const bool light = k.honey && on;
        Mid(pen.Faded(on ? 1.f : 0.75f), text, x + w / 2.f, 118.f, light ? Flat(28.f, 1000, true) : O2(28.f, true), light ? Rgb(0x14, 0x50, 0x6A) : White, k.ink, w - 60.f, 15.f, DZ::Align::Center);
    }

    // The game's question over a page, with its answers, and the hints under it.
    inline void Question(const Pen &page, const Tone &k, const std::vector<Line> &lines, const std::vector<std::string> &choices, int choice, const Dock &d, const Screens::LinkClock &c)
    {
        Shade(page, WindowIn(c));
        const Pen up = Rising(page, c);
        const float cx = d.x + d.W() / 2.f, end = Window(up, k, lines, choices, choice, c, cx - 390.f, 520.f, 780.f, 560.f, true, true);
        PutHints(up, OkBack(), cx, end + 24.f);
    }
}
}
