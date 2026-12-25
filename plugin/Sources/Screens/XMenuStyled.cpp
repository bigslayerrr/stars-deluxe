// The X menu in Alola Edge (D) and Hauoli Honeycomb (E): Screens/XMenuStyled.hpp. Numbers are the
// build spec's, in 1080p design px (UI/Design.hpp), unless a comment says otherwise.

#include "Screens/XMenuStyled.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>

#include "Lang.hpp"
#include "Settings.hpp"
#include "UI/Design.hpp"
#include "UI/Record.hpp"
#include "UI/Slices.hpp"
#include "UI/Theme.hpp"

namespace OneScreen
{
    using UI::Canvas;
    using UI::Color;
    using UI::Rect;
    using UI::Rgb;
    using UI::s32;
    namespace DZ = UI::Design;
    namespace Slices = UI::Slices;

    static constexpr int Seats = 12;
    static constexpr float ButtonW = 348.f, ButtonH = 84.f, TileW = 184.f, TileH = 159.f;

    struct Seat { const char *name; float x, y; };
    // Edge: left column first, then right, row by row (the 12-entry layout).
    static const Seat EdgeSeats[Seats] = {
        { "pokedex", 1148.f, 172.f },          { "pokemon", 1524.f, 172.f },
        { "trainer_passport", 1148.f, 280.f }, { "bag", 1524.f, 280.f },
        { "pokemon_refresh", 1148.f, 388.f },  { "options", 1524.f, 388.f },
        { "poke_pelago", 1148.f, 496.f },      { "photo_album", 1524.f, 496.f },
        { "festival_plaza", 1148.f, 604.f },   { "battle_video", 1524.f, 604.f },
        { "map", 1148.f, 0.f },                { "save", 1524.f, 0.f } };
    // Honeycomb: columns 152 apart, rows 176, every other column 88 lower.
    static const Seat HoneySeats[Seats] = {
        { "poke_pelago", 1080.f, 380.f },      { "photo_album", 1080.f, 556.f },
        { "trainer_passport", 1232.f, 292.f }, { "pokemon_refresh", 1232.f, 468.f }, { "map", 1232.f, 644.f },
        { "pokemon", 1384.f, 380.f },          { "bag", 1384.f, 556.f },
        { "options", 1536.f, 292.f },          { "festival_plaza", 1536.f, 468.f }, { "battle_video", 1536.f, 644.f },
        { "pokedex", 1688.f, 380.f },          { "save", 1688.f, 556.f } };

    static bool Honey(void) { return GetSettings().uiStyle == UiStyle::Honeycomb; }
    bool XMenuStyledOn(void) { return GetSettings().uiStyle != UiStyle::Current && UI::Record::HostDrawsSlices(); }

    // Menu Size: the whole menu shrinks toward the right edge's middle (the spec has one size).
    static float MenuScale(void)
    {
        return GetSettings().menuSize == MenuSize::Minimal ? 0.74f : GetSettings().menuSize == MenuSize::Small ? 0.87f : 1.f;
    }
    static constexpr float PivotX = 1920.f, PivotY = 540.f;

    // Edge's panel runs off the picture's right side: on a picture wider than 16:9 (Screen Shape Fill) the
    // menu moves out to it (its open side showed: a player's S24 Ultra). Screen px.
    static float DockX(void) { return Honey() ? 0.f : DZ::Side() / 4.5f; }

    static Rect Screen(float x, float y, float w, float h)
    {
        const float k = MenuScale();
        const float l = DZ::Sx(PivotX + (x - PivotX) * k), t = DZ::Sy(PivotY + (y - PivotY) * k);
        const float r = DZ::Sx(PivotX + (x + w - PivotX) * k), b = DZ::Sy(PivotY + (y + h - PivotY) * k);
        const float dock = DockX();
        const s32 most = 400 + (s32)std::ceil(dock);
        const s32 x0 = std::max<s32>(0, (s32)std::floor(l + dock)), y0 = std::max<s32>(0, (s32)std::floor(t));
        return Rect{ x0, y0, std::max<s32>(1, std::min<s32>(most, (s32)std::ceil(r + dock)) - x0),
                     std::max<s32>(1, std::min<s32>(240, (s32)std::ceil(b)) - y0) };
    }

    static int SeatOf(int index, bool honey)
    {
        const std::vector<XMenuEntry> &entries = XMenuEntries();
        if (index < 0 || index >= (int)entries.size()) return -1;
        const Seat *seats = honey ? HoneySeats : EdgeSeats;
        for (int i = 0; i < Seats; i++)
            if (std::strcmp(seats[i].name, entries[index].name) == 0) return i;
        return -1;
    }
    static void SeatAt(int seat, bool honey, float &x, float &y)
    {
        const Seat &s = (honey ? HoneySeats : EdgeSeats)[seat];
        x = s.x;
        // Edge's Map and Save sit in row 6, 14 px under the divider (y 698).
        y = honey || s.y > 0.f ? s.y : 172.f + 108.f * 5.f;
    }

    // --- XMenuGrid.cpp's hooks ---

    // The whole right side: the header and chips stay inside it in both looks. At full size whatever
    // Menu Size is: the host scales the layer, its clip included (a scaled area cut the header and
    // chips off at Small and Minimal, Thor 21 Dec).
    static Rect StyledArea(void)
    {
        // Top to bottom with the flowers on its corners: they were cut off flat (22 Dec).
        const float l = Honey() ? 1040.f : 1080.f, t = Honey() ? 0.f : 12.f, b = Honey() ? 1080.f : 1000.f;
        const s32 x = (s32)std::floor(DZ::Sx(l)), y = (s32)std::floor(DZ::Sy(t));
        return Rect{ x, y, 400 - x, std::min<s32>(240, (s32)std::ceil(DZ::Sy(b))) - y };
    }

    static Rect StyledCell(int index)
    {
        const bool honey = Honey();
        const int seat = SeatOf(index, honey);
        if (seat < 0) return Rect{ 0, 0, 0, 0 };
        float x, y;
        SeatAt(seat, honey, x, y);
        // Honeycomb: the tile less its corners' overlap with the next column, so a tap has one owner.
        return honey ? Screen(x + 16.f, y, TileW - 32.f, TileH) : Screen(x, y, ButtonW, ButtonH);
    }

    static bool Can(unsigned enabled, int i) { return XMenuVisible(i) && ((enabled >> i) & 1u) != 0; }

    // Honeycomb, left / right: which tile the last sideways step left, to go back to it.
    static int s_cameFrom = -1, s_cameTo = -1;

    static int StyledMove(int from, int dx, int dy, unsigned enabled)
    {
        const bool honey = Honey();
        const int seat = SeatOf(from, honey);
        if (seat < 0) return from;
        float fx, fy;
        SeatAt(seat, honey, fx, fy);
        int best = -1;
        float bestScore = 0.f;
        for (int i = 0; i < (int)XMenuEntries().size(); i++)
        {
            const int other = SeatOf(i, honey);
            if (i == from || other < 0 || !Can(enabled, i)) continue;
            float x, y;
            SeatAt(other, honey, x, y);
            float score;
            if (dy != 0)
            {
                // Up / down stay in the column, no wrap. Edge only: a column with nothing further
                // that way falls to the other one (a locked seat).
                if ((y - fy) * dy <= 0.f) continue;
                if (x != fx && honey) continue;
                score = std::fabs(y - fy) + (x != fx ? 10000.f : 0.f);
            }
            else
            {
                if (dx == 0 || (x - fx) * dx <= 0.f) continue;
                // The next column with an entry, its nearer tile; level ones: back where we came
                // from, else the upper.
                score = std::fabs(x - fx) * 100.f + std::fabs(y - fy) + (y > fy ? 1.f : 0.f);
                if (honey && s_cameTo == from && s_cameFrom == i) score -= 2.f;
            }
            if (best < 0 || score < bestScore) { best = i; bestScore = score; }
        }
        if (best < 0) return from;
        s_cameFrom = dx != 0 ? from : -1;
        s_cameTo = dx != 0 ? best : -1;
        return best;
    }

    // --- Motion (seconds) ---

    static float Clamp01(float v) { return v < 0.f ? 0.f : v > 1.f ? 1.f : v; }
    static float Linear(float t) { return t; }
    static float OutQuint(float t) { const float u = 1.f - t; return 1.f - u * u * u * u * u; }
    static float OutCubic(float t) { const float u = 1.f - t; return 1.f - u * u * u; }
    static float OutBackSoft(float t) { const float u = t - 1.f; return 1.f + 1.9f * u * u * u + 0.9f * u * u; }
    static float K(float t, float at, float len, float (*ease)(float))
    {
        return t <= at ? 0.f : t >= at + len ? 1.f : ease((t - at) / len);
    }
    // Press A: 0.05 up, 0.15 hold, 0.1 down.
    static float Press(float t)
    {
        if (t < 0.f) return 0.f;
        if (t < 0.05f) return t / 0.05f;
        if (t < 0.2f) return 1.f;
        return t < 0.3f ? 1.f - (t - 0.2f) / 0.1f : 0.f;
    }

    bool XMenuStyledMoving(const XMenuView &view)
    {
        return view.shown < 1.05f || view.moved < 0.2f || (view.press >= 0.f && view.press < 0.35f);
    }

    static float Weight(const XMenuView &view, int index)
    {
        const float p = view.reduced ? 1.f : K(view.moved, 0.f, 0.16f, OutCubic);
        if (index == view.cursor) return view.from == index || view.from < 0 ? 1.f : p;
        return index == view.from ? 1.f - p : 0.f;
    }

    // --- Drawing ---

    // A part that moves as one: scaled about (cx, cy), shifted, faded.
    struct Group { float cx = 0.f, cy = 0.f, k = 1.f, dx = 0.f, dy = 0.f, alpha = 1.f; };
    static float GX(const Group &g, float x) { return g.cx + (x - g.cx) * g.k + g.dx; }
    static float GY(const Group &g, float y) { return g.cy + (y - g.cy) * g.k + g.dy; }
    static u8 A8(float a) { return (u8)std::lround(255.f * Clamp01(a)); }
    static Color Fade(Color c, float a) { c.a = (u8)std::lround(c.a * Clamp01(a)); return c; }
    static Color Dark(Color c) { return Rgb((u8)(c.r * 0.4f), (u8)(c.g * 0.4f), (u8)(c.b * 0.4f)); }

    // `name` with its shape's top-left at (x, y).
    static void Slice(Canvas &canvas, const Group &g, const char *name, float x, float y, float alpha = 1.f)
    {
        const Slices::Info *s = Slices::Find(name);
        const u8 a = A8(alpha * g.alpha);
        if (s == nullptr || a == 0) return;
        canvas.DrawSlice(name, DZ::Sx(GX(g, x + s->ox)), DZ::Sy(GY(g, y + s->oy)), DZ::Sl(s->pngW * g.k), DZ::Sl(s->pngH * g.k),
                         Rect{ 0, 0, s->pngW, s->pngH }, a);
    }
    // h3: the caps 1:1 (PNG px), the middle stretched so the shape is `w` wide.
    static void Slice3(Canvas &canvas, const Group &g, const char *name, float x, float y, float w, s32 capL, s32 capR)
    {
        const Slices::Info *s = Slices::Find(name);
        const u8 a = A8(g.alpha);
        if (s == nullptr || a == 0) return;
        const float px = x + s->ox + g.dx, py = y + s->oy + g.dy, pw = w + (s->pngW - s->shapeW), mid = pw - capL - capR;
        if (mid <= 0.f) return;
        const float h = DZ::Sl((float)s->pngH);
        canvas.DrawSlice(name, DZ::Sx(px), DZ::Sy(py), DZ::Sl((float)capL), h, Rect{ 0, 0, capL, s->pngH }, a);
        canvas.DrawSlice(name, DZ::Sx(px + capL), DZ::Sy(py), DZ::Sl(mid), h, Rect{ capL, 0, s->pngW - capL - capR, s->pngH }, a);
        canvas.DrawSlice(name, DZ::Sx(px + capL + mid), DZ::Sy(py), DZ::Sl((float)capR), h, Rect{ s->pngW - capR, 0, capR, s->pngH }, a);
    }

    static DZ::Style TextStyle(float size, Color colour, u16 weight = 1000, bool italic = false, float spacing = 0.f)
    {
        DZ::Style st;
        st.size = size;
        st.colour = colour;
        st.weight = weight;
        st.italic = italic;
        st.spacing = spacing;
        return st;
    }
    static DZ::Style Inked(DZ::Style st, Color ink, float rim, float drop)
    {
        st.outline = DZ::Outline::O2;
        st.outlineColour = ink;
        st.rim = rim;
        st.drop = drop;
        return st;
    }
    static void Label(Canvas &canvas, const Group &g, const std::string &text, float x, float midY, DZ::Style st, DZ::Align align)
    {
        if (text.empty() || g.alpha <= 0.f) return;
        st.size *= g.k; st.rim *= g.k; st.drop *= g.k; st.spacing *= g.k;
        st.colour = Fade(st.colour, g.alpha);
        st.outlineColour = Fade(st.outlineColour, g.alpha);
        DZ::DrawText(canvas, text, GX(g, x), GY(g, midY), st, DZ::Anchor::Mid, align);
    }

    static int Chars(const std::string &s)
    {
        int n = 0;
        for (char c : s) n += ((u8)c & 0xC0) != 0x80;
        return n;
    }

    static DZ::Style ItemStyle(float size) { return TextStyle(size, DZ::White, 1000, true, 0.3f); }

    XMenuLabel XMenuStyledLabel(int index, bool honey)
    {
        XMenuLabel l;
        XMenuNameLines(index, l.line[0], l.line[1]);
        l.lines = l.line[1].empty() ? 1 : 2;
        const bool save = index == XMenuFind("save");
        if (honey)
            l.size = l.lines == 2 ? 22.f : 25.f;
        else
        {
            if (l.lines == 2)
            {
                // Edge joins a short name into one line. A hyphen at the break goes before a small
                // letter (Kampf- / video: Kampfvideo) and stays, with no space, before a capital.
                std::string joined = l.line[0];
                const bool hyphen = !joined.empty() && joined.back() == '-';
                const u8 next = (u8)l.line[1][0];
                if (hyphen && next >= 'a' && next <= 'z') joined.pop_back();
                else if (!hyphen) joined += ' ';
                joined += l.line[1];
                if (Chars(joined) <= 12) { l.line[0] = joined; l.line[1].clear(); l.lines = 1; }
            }
            l.size = l.lines == 2 ? 24.f : Chars(l.line[0]) <= 8 ? 30.f : 25.f;
        }
        // The room beside the medallion (Save's Y badge takes some), or across the tile at the text.
        const float room = honey ? 140.f : save ? 146.f : 236.f;
        const auto widest = [&] { return std::max(DZ::TextWidth(l.line[0], ItemStyle(l.size)), DZ::TextWidth(l.line[1], ItemStyle(l.size))); };
        while (l.size > 15.f && widest() > room) l.size -= 1.f;
        return l;
    }

    static std::string MoneyText(u32 money) { return Lang::Thousands(money); }     // the sign is drawn on its own

    // `text` at the largest size from `from` down to `least` (2 px steps) that fits `room`; past
    // that it ends in "...".
    static float FitPlace(std::string &text, float room, float from, float least)
    {
        float size = from;
        while (size > least && DZ::TextWidth(text, TextStyle(size, DZ::White)) > room) size = std::max(least, size - 2.f);
        if (DZ::TextWidth(text, TextStyle(size, DZ::White)) <= room) return size;
        const std::string dots = "\xE2\x80\xA6";
        while (!text.empty() && DZ::TextWidth(text + dots, TextStyle(size, DZ::White)) > room)
        {
            // Drop the last UTF-8 character whole, as UI::Ellipsize does: its continuation bytes, then its lead byte
            // (popping a byte and then continuation bytes left the lead byte of "é" before the "...").
            while (!text.empty() && ((u8)text.back() & 0xC0) == 0x80) text.pop_back();
            if (!text.empty()) text.pop_back();
        }
        while (!text.empty() && text.back() == ' ') text.pop_back();
        text += dots;
        return size;
    }

    static const char *FaceSlice(UI::Theme::Button b)
    {
        switch (b)
        {
        case UI::Theme::Button::A: return "button_A_32";
        case UI::Theme::Button::B: return "button_B_32";
        case UI::Theme::Button::Y: return "button_Y_32";
        default:                   return "button_blank_32";
        }
    }

    // The button's own sign in the middle of a blank face or badge: a letter (Xbox, Nintendo) or a shape (PlayStation).
    static void Sign(Canvas &canvas, const Group &g, UI::Theme::Button b, float cx, float cy, float size, Color letter, const Color *shape = nullptr)
    {
        const std::string name = UI::Theme::ButtonName(b, GetSettings().glyphs);
        if (GetSettings().glyphs == GlyphFamily::PlayStation) DZ::PadShape(canvas, name, GX(g, cx), GY(g, cy), size / 18.f * g.k, g.alpha, shape);
        else Label(canvas, g, name, cx, cy, TextStyle(size, letter), DZ::Align::Center);
    }

    // A letter on the blank face for the PlayStation, Xbox and Nintendo glyphs.
    static void Face(Canvas &canvas, const Group &g, float x, float y, UI::Theme::Button b)
    {
        if (GetSettings().glyphs == GlyphFamily::ThreeDS) { Slice(canvas, g, FaceSlice(b), x, y); return; }
        Slice(canvas, g, "button_blank_32", x, y);
        Sign(canvas, g, b, x + 16.f, y + 16.f, 18.f, DZ::FaceText);
    }

    static DZ::Style ChipStyle(float size = 22.f) { return TextStyle(size, DZ::White, 900); }
    static float ChipW(const std::string &label) { return 8.f + 32.f + 10.f + DZ::TextWidth(label, ChipStyle()) + 20.f; }
    static float Chip(Canvas &canvas, const Group &g, float x, float y, UI::Theme::Button b, const std::string &label)
    {
        const float w = ChipW(label);
        Slice3(canvas, g, "chip_46", x, y, w, 26, 26);
        Face(canvas, g, x + 8.f, y + 7.f, b);
        Label(canvas, g, label, x + 50.f, y + 23.f, ChipStyle(), DZ::Align::Left);
        UI::Theme::AddPromptHit(Screen(x, y, w, 46.f), b);
        return w;
    }

    static void Footer(Canvas &canvas, const Group &g, const XMenuView &view, float x, float y, float gridW)
    {
        const std::string message = XMenuFooterMessage(view);
        if (!message.empty())
        {
            float size = 22.f;
            while (size > 17.f && DZ::TextWidth(message, ChipStyle(size)) + 40.f > gridW) size -= 1.f;
            const float w = std::min(gridW, DZ::TextWidth(message, ChipStyle(size)) + 40.f);
            Slice3(canvas, g, "chip_46", x, y, w, 26, 26);
            Label(canvas, g, message, x + 20.f, y + 23.f, ChipStyle(size), DZ::Align::Left);
            return;
        }
        const float a = Chip(canvas, g, x, y, UI::Theme::Button::A, TR("xmenu.prompt.open", "Open", "X menu button hint beside A. Max 10"));
        Chip(canvas, g, x + std::max(158.f, a + 24.f), y, UI::Theme::Button::B,
             TR("prompt.close", "Close", "Button hint beside B: close this menu. Max 10"));
    }

    static void Labels(Canvas &canvas, const Group &g, const XMenuLabel &l, float x, float midOne, float midTwo, float lineH, Color ink,
                       float rim, float drop, DZ::Align align)
    {
        const DZ::Style st = Inked(ItemStyle(l.size), ink, rim, drop);
        if (l.lines == 1) { Label(canvas, g, l.line[0], x, midOne, st, align); return; }
        Label(canvas, g, l.line[0], x, midTwo - lineH * l.size / 2.f, st, align);
        Label(canvas, g, l.line[1], x, midTwo + lineH * l.size / 2.f, st, align);
    }

    // The item's state shared by both looks; false: draw the empty seat.
    struct Item { int index; float sel, press; const XMenuEntry *entry; float dim; };
    static bool ItemAt(const XMenuView &view, const char *name, Item &it)
    {
        it.index = XMenuFind(name);
        it.entry = it.index >= 0 ? &XMenuEntries()[it.index] : nullptr;
        it.sel = Weight(view, it.index);
        it.press = it.index == view.cursor ? Press(view.press) : 0.f;
        it.dim = it.index >= 0 && Can(view.enabled, it.index) ? 1.f : 0.45f;
        return it.index >= 0 && XMenuVisible(it.index);
    }

    static void DrawEdge(Canvas &canvas, const XMenuView &view)
    {
        const float t = view.shown;
        Group panel;
        panel.dx = view.reduced ? 0.f : (1.f - K(t, 0.10f, 0.5f, OutQuint)) * 900.f;
        Slice(canvas, panel, "x_panel_820x860", 1100.f, 56.f);
        // Flowers (mockups export/menu-flowers): with the panel, under everything else on it.
        Slice(canvas, panel, "x_flora_panel", 1100.f, 56.f);
        Slice(canvas, panel, "x_flora_corner_192", 996.f, 822.f);
        Slice(canvas, panel, "p_flora_title_92", 1060.f, 18.f);
        // Header: the sun, the place, the money at the right.
        const float mid = 122.f;
        float right = 1872.f;
        if (view.hasMoney)
        {
            const DZ::Style st = Inked(TextStyle(32.f, DZ::White), DZ::Ink, 3.f, 4.f);
            const std::string n = MoneyText(view.money);
            Label(canvas, panel, n, right, mid, st, DZ::Align::Right);
            right -= DZ::TextWidth(n, st) + 12.f;
            Label(canvas, panel, "\xE2\x82\xBD", right, mid, Inked(TextStyle(32.f, DZ::Gold), DZ::Ink, 3.f, 4.f), DZ::Align::Right);
            right -= DZ::TextWidth("\xE2\x82\xBD", st) + 24.f;
        }
        Slice(canvas, panel, "x_sun_40", 1148.f, 102.f);
        std::string place = view.place;
        const float size = FitPlace(place, right - 1200.f, 34.f, 26.f);
        Label(canvas, panel, place, 1200.f, mid, Inked(TextStyle(size, DZ::White), DZ::Ink, 3.f, 4.f), DZ::Align::Left);
        DZ::Fill(canvas, 1148.f + panel.dx, 698.f, 724.f, 4.f, 2.f, Rgb(255, 255, 255, 77));

        for (int pass = 0; pass < 2; pass++)
            for (int i = 0; i < Seats; i++)
            {
                Item it;
                const bool there = ItemAt(view, EdgeSeats[i].name, it);
                if ((pass == 1) != (there && it.index == view.cursor)) continue;    // the chosen one last
                float x, y;
                SeatAt(i, false, x, y);
                const float at = 0.30f + 0.05f * (i / 2) + 0.03f * (i % 2);
                const float p = view.reduced ? 1.f : K(t, at, 0.42f, OutBackSoft), lin = K(t, at, 0.42f, Linear);
                Group g;
                g.cx = x + ButtonW / 2.f;
                g.cy = y + ButtonH / 2.f;
                g.k = 0.7f + 0.3f * p;
                g.dx = (1.f - p) * 120.f + panel.dx * 0.f;
                g.alpha = view.reduced ? 1.f : Clamp01(2.5f * lin);
                char name[64];
                if (!there) { Slice(canvas, g, "x_btn_empty_348x84", x, y); continue; }
                g.k *= 1.f - 0.03f * it.press;
                g.dy = -3.f * it.sel;
                g.alpha *= it.dim;
                std::snprintf(name, sizeof(name), "x_btn_%s_348x84", it.entry->name);
                Slice(canvas, g, name, x, y);
                std::snprintf(name, sizeof(name), "x_btn_%s_348x84_sel", it.entry->name);
                Slice(canvas, g, name, x, y, it.sel);
                std::snprintf(name, sizeof(name), "x_medal_%s_58", it.entry->name);
                Slice(canvas, g, name, x + 25.f, y + 13.f);
                Labels(canvas, g, XMenuStyledLabel(it.index, false), x + 99.f, y + 42.f, y + 42.f, 1.12f, Dark(it.entry->color), 2.6f, 3.f,
                       DZ::Align::Left);
                if (std::strcmp(it.entry->name, "save") == 0)
                {
                    if (GetSettings().glyphs == GlyphFamily::ThreeDS) Slice(canvas, g, "x_ybadge_40", x + 256.f, y + 22.f);
                    else
                    {
                        Slice(canvas, g, "x_ybadge_40_blank", x + 256.f, y + 22.f);
                        Sign(canvas, g, UI::Theme::Button::Y, x + 276.f, y + 42.f, 22.f, DZ::White, &DZ::White);
                    }
                }
                Slice(canvas, g, "x_btn_flash_348x84", x, y, 0.5f * it.press);
            }
        Group foot;
        const float f = K(t, 0.70f, 0.3f, OutCubic);
        foot.alpha = view.reduced ? 1.f : f;
        foot.dx = view.reduced ? 0.f : (1.f - f) * 30.f;
        Footer(canvas, foot, view, 1148.f, 824.f, 724.f);
    }

    static void DrawHoney(Canvas &canvas, const XMenuView &view)
    {
        const float t = view.shown;
        static constexpr float RingX = 1476.f, RingY = 548.f;
        static constexpr Color InkText = Rgb(0x1B, 0x2A, 0x4A);
        Group ring;
        const float rp = K(t, 0.05f, 0.5f, OutQuint);
        ring.cx = RingX;
        ring.cy = RingY;
        ring.k = view.reduced ? 1.f : 0.6f + 0.4f * rp;
        ring.alpha = view.reduced ? 1.f : rp;
        Slice(canvas, ring, "hc_x_ring_808", 1072.f, 144.f);
        Slice(canvas, ring, "hc_x_flora_corner_212", 1078.f, 738.f);     // on the ring, under the tiles
        Slice(canvas, ring, "hc_p_flora_menu_76", 1726.f, 220.f);

        for (int pass = 0; pass < 2; pass++)
            for (int i = 0; i < Seats; i++)
            {
                Item it;
                const bool there = ItemAt(view, HoneySeats[i].name, it);
                if ((pass == 1) != (there && it.index == view.cursor)) continue;
                float x, y;
                SeatAt(i, true, x, y);
                Group g;
                g.cx = x + TileW / 2.f;
                g.cy = y + TileH / 2.f;
                const float d = std::sqrt((g.cx - RingX) * (g.cx - RingX) + (g.cy - RingY) * (g.cy - RingY));
                const float at = 0.15f + d / 2200.f;
                const float p = view.reduced ? 1.f : K(t, at, 0.42f, OutBackSoft), lin = K(t, at, 0.42f, Linear);
                g.k = 0.4f + 0.6f * p;
                g.alpha = view.reduced ? 1.f : Clamp01(2.5f * lin);
                char name[64];
                if (!there) { Slice(canvas, g, "hc_x_tile_empty_184", x, y); continue; }
                g.k *= 1.f - 0.05f * it.press;
                g.alpha *= it.dim;
                std::snprintf(name, sizeof(name), "hc_x_tile_%s_184", it.entry->name);
                Slice(canvas, g, name, x, y);
                std::snprintf(name, sizeof(name), "hc_x_tile_%s_184_sel", it.entry->name);
                Slice(canvas, g, name, x, y, it.sel);
                const XMenuLabel l = XMenuStyledLabel(it.index, true);
                std::snprintf(name, sizeof(name), "hc_x_medal_%s_60", it.entry->name);
                Slice(canvas, g, name, x + 62.f, y + (l.lines == 2 ? 23.f : 31.f));
                Labels(canvas, g, l, x + 92.f, y + 118.f, y + 115.f, 0.95f, Dark(it.entry->color), 2.4f, 3.f, DZ::Align::Center);
                if (std::strcmp(it.entry->name, "save") == 0)
                {
                    if (GetSettings().glyphs == GlyphFamily::ThreeDS) Slice(canvas, g, "hc_x_ybadge_36", x + 136.f, y + 25.f);
                    else
                    {
                        Slice(canvas, g, "hc_x_ybadge_36_blank", x + 136.f, y + 25.f);
                        Sign(canvas, g, UI::Theme::Button::Y, x + 154.f, y + 43.f, 20.f, DZ::White, &DZ::White);
                    }
                }
                Slice(canvas, g, "hc_x_tile_flash_184", x, y, 0.5f * it.press);
            }

        // Header pills and chips: in from the right at 0.60 s.
        Group side;
        const float s = K(t, 0.60f, 0.3f, OutCubic);
        side.alpha = view.reduced ? 1.f : s;
        side.dx = view.reduced ? 0.f : (1.f - s) * 30.f;
        float left = 1872.f;
        if (view.hasMoney)
        {
            const DZ::Style st = TextStyle(28.f, InkText);
            const std::string n = MoneyText(view.money), sign = "\xE2\x82\xBD";
            const float signW = DZ::TextWidth(sign, st), w = 12.f + signW + 12.f + DZ::TextWidth(n, st) + 26.f;
            left = 1872.f - w;
            Slice3(canvas, side, "hc_x_pill_56", left, 40.f, w, 38, 43);
            Label(canvas, side, sign, left + 12.f, 68.f, TextStyle(28.f, Rgb(0xE8, 0xA4, 0x00)), DZ::Align::Left);
            Label(canvas, side, n, left + 24.f + signW, 68.f, st, DZ::Align::Left);
        }
        if (!view.place.empty())
        {
            std::string place = view.place;
            const float size = FitPlace(place, left - 24.f - 26.f - 1140.f, 28.f, 22.f);
            const DZ::Style st = TextStyle(size, InkText);
            const float pillW = std::round(60.f + DZ::TextWidth(place, st) + 26.f);
            Slice3(canvas, side, "hc_x_pill_56", 1080.f, 40.f, pillW, 38, 43);
            Slice(canvas, side, "hc_p_flora_title_72", 1080.f + pillW - 22.f, 6.f);     // moves with the name's length
            Slice(canvas, side, "hc_x_sun_36", 1092.f, 50.f);
            Label(canvas, side, place, 1140.f, 68.f, st, DZ::Align::Left);
        }
        Footer(canvas, side, view, 1080.f, 1000.f, 792.f);
    }

    static void StyledDraw(Canvas &canvas, const XMenuView &view)
    {
        DZ::Begin(canvas);
        const float k = MenuScale();
        if (k < 1.f) UI::Record::Scale(canvas.RecordSlot(), k, DZ::Sx(PivotX), DZ::Sy(PivotY));
        UI::Record::Dock(canvas.RecordSlot(), DockX() / k);
        if (Honey()) DrawHoney(canvas, view);
        else DrawEdge(canvas, view);
    }

    void XMenuInstallStyles(void)
    {
        static const XMenuStyleOps ops = { XMenuStyledOn, StyledArea, StyledCell, StyledMove, StyledDraw };
        XMenuSetStyleOps(&ops);
    }
}
