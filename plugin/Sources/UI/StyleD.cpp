#include "UI/StyleD.hpp"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <vector>

#include "Lang.hpp"
#include "Settings.hpp"
#include "UI/Design.hpp"
#include "UI/IconService.hpp"
#include "UI/Layout.hpp"
#include "UI/LineBreak.hpp"
#include "UI/PokeIcons.hpp"

// Style D, "Alola Edge" (owner approved the mockups, 17 Dec; specs in
// the design files, style D, index.html). Sizes below are the mockup's 1920 x 1080
// numbers run through MX / MY, so a change there maps one to one. Every shape is a convex outline
// (FillPath: one smooth element on the host), drawn once when a screen's content changes, so the
// kit costs nothing per frame (the Thor's budget is ~6 ms for the whole plugin).
namespace OneScreen
{
namespace UI
{
namespace StyleD
{
    namespace T = Theme;

    // --- Shapes: convex polygons, clockwise on screen (y down) ---

    struct Poly
    {
        static constexpr int Max = 24;
        float xy[2 * Max];
        int n = 0;
        void Add(float x, float y)
        {
            if (n < Max) { xy[2 * n] = x; xy[2 * n + 1] = y; n++; }
        }
    };

    // The mockup's tHex: both ends cut to a point, the cut 0.3 of the height.
    static Poly HexPoly(float x, float y, float w, float h)
    {
        const float c = h * 0.3f;
        Poly p;
        p.Add(x + c, y); p.Add(x + w - c, y); p.Add(x + w, y + h / 2);
        p.Add(x + w - c, y + h); p.Add(x + c, y + h); p.Add(x, y + h / 2);
        return p;
    }

    // The mockup's dockR: the left corners cut, the right side running off the screen.
    static Poly DockPoly(const Rect &r)
    {
        const float c = (float)MX(26), x = (float)r.x, y = (float)r.y, b = (float)r.Bottom();
        const float right = (float)std::max(r.Right(), ScreenW) + 16.f;
        Poly p;
        p.Add(x + c, y); p.Add(right, y); p.Add(right, b); p.Add(x + c, b); p.Add(x, b - c); p.Add(x, y + c);
        return p;
    }

    // The mockup's cut(): top-left and bottom-right corners cut.
    static Poly CutPoly(const Rect &r, float c)
    {
        const float x = (float)r.x, y = (float)r.y, R = (float)r.Right(), B = (float)r.Bottom();
        Poly p;
        p.Add(x + c, y); p.Add(R, y); p.Add(R, B - c); p.Add(R - c, B); p.Add(x, B); p.Add(x, y + c);
        return p;
    }

    // The same outline moved `d` outward (d < 0: inward), mitred: an ink rim or a selection frame
    // is this drawn behind the shape, one element instead of a stroke per edge.
    static Poly Offset(const Poly &p, float d)
    {
        Poly out;
        for (int i = 0; i < p.n; i++)
        {
            const int a = (i + p.n - 1) % p.n, b = (i + 1) % p.n;
            float ux = p.xy[2 * i] - p.xy[2 * a], uy = p.xy[2 * i + 1] - p.xy[2 * a + 1];
            float vx = p.xy[2 * b] - p.xy[2 * i], vy = p.xy[2 * b + 1] - p.xy[2 * i + 1];
            const float lu = std::sqrt(ux * ux + uy * uy), lv = std::sqrt(vx * vx + vy * vy);
            if (lu < 1e-4f || lv < 1e-4f) { out.Add(p.xy[2 * i], p.xy[2 * i + 1]); continue; }
            // Outward normals of a clockwise-on-screen outline: (dy, -dx).
            const float n1x = uy / lu, n1y = -ux / lu, n2x = vy / lv, n2y = -vx / lv;
            const float k = d / std::max(0.2f, 1.f + n1x * n2x + n1y * n2y);
            out.Add(p.xy[2 * i] + (n1x + n2x) * k, p.xy[2 * i + 1] + (n1y + n2y) * k);
        }
        return out;
    }

    // Sutherland-Hodgman against one half-plane: keeps points where f(x, y) >= 0 (f linear).
    template<class F>
    static Poly ClipHalf(const Poly &p, F f)
    {
        Poly out;
        for (int i = 0; i < p.n; i++)
        {
            const int j = (i + 1) % p.n;
            const float ax = p.xy[2 * i], ay = p.xy[2 * i + 1], bx = p.xy[2 * j], by = p.xy[2 * j + 1];
            const float fa = f(ax, ay), fb = f(bx, by);
            if (fa >= 0) out.Add(ax, ay);
            if ((fa >= 0) != (fb >= 0))
            {
                const float t = fa / (fa - fb);
                out.Add(ax + (bx - ax) * t, ay + (by - ay) * t);
            }
        }
        return out;
    }

    // `p` cut to the inside of the convex outline `clip`.
    static Poly ClipTo(Poly p, const Poly &clip)
    {
        for (int i = 0; i < clip.n && p.n >= 3; i++)
        {
            const int j = (i + 1) % clip.n;
            const float ax = clip.xy[2 * i], ay = clip.xy[2 * i + 1];
            const float ex = clip.xy[2 * j] - ax, ey = clip.xy[2 * j + 1] - ay;
            p = ClipHalf(p, [&](float x, float y) { return ex * (y - ay) - ey * (x - ax); });
        }
        return p;
    }

    static Poly ClipBelow(const Poly &p, float yMax)
    {
        return ClipHalf(p, [&](float, float y) { return yMax - y; });
    }

    static void Fill(Canvas &canvas, const Poly &p, Color c)
    {
        if (p.n >= 3) canvas.FillPath(p.xy, p.n, c);
    }

    static float Top(const Poly &p)
    {
        float t = 1e9f;
        for (int i = 0; i < p.n; i++) t = std::min(t, p.xy[2 * i + 1]);
        return t;
    }

    static float Bottom(const Poly &p)
    {
        float b = -1e9f;
        for (int i = 0; i < p.n; i++) b = std::max(b, p.xy[2 * i + 1]);
        return b;
    }

    static Color Mix(Color a, Color b, float t)
    {
        t = std::max(0.f, std::min(1.f, t));
        return Rgb((u8)(a.r + (b.r - a.r) * t), (u8)(a.g + (b.g - a.g) * t), (u8)(a.b + (b.b - a.b) * t),
                   (u8)(a.a + (b.a - a.a) * t));
    }

    // The mockup's three-stop fills (top, middle, bottom).
    struct Stops { Color top, mid, bottom; };
    static constexpr Stops Blue  = { Rgb(0x2A, 0x9B, 0xE0), Rgb(0x14, 0x66, 0xC2), Rgb(0x12, 0x3E, 0x8E) };
    static constexpr Stops NavyS = { Rgb(0x4F, 0x8C, 0xFF), Rgb(0x25, 0x52, 0xD8), Rgb(0x1A, 0x3B, 0xA6) };
    static constexpr Stops Red   = { Rgb(0xFF, 0x8A, 0x6A), Rgb(0xF0, 0x44, 0x3C), Rgb(0xB0, 0x22, 0x34) };
    static constexpr Stops Teal  = { Rgb(0x5F, 0xF0, 0xD0), Rgb(0x18, 0xB8, 0xA8), Rgb(0x0E, 0x7E, 0x86) };
    static constexpr Stops GoldS = { Rgb(0xFF, 0xE6, 0x80), Rgb(0xFF, 0xC2, 0x1E), Rgb(0xE0, 0x8A, 0x00) };
    static constexpr Stops ErrS  = { Rgb(0xFF, 0x8A, 0x6A), Rgb(0xD8, 0x34, 0x3C), Rgb(0x8E, 0x1A, 0x2E) };

    static Color At(const Stops &s, float t)
    {
        return t < 0.5f ? Mix(s.top, s.mid, t * 2) : Mix(s.mid, s.bottom, t * 2 - 1);
    }

    static Stops FromColor(Color c)
    {
        // The team plates' tint(c, .3) / c / shade(c, .3).
        return Stops{ Mix(c, Rgb(255, 255, 255), 0.3f), c, Mix(c, Rgb(0, 0, 0), 0.3f) };
    }

    static Stops ModeStops(Mode mode)
    {
        return mode == Mode::Battle ? Red : mode == Mode::Trade ? Teal : mode == Mode::Error ? ErrS : Blue;
    }

    // A shape in the mockup's shapeSVG look: navy ink rim, a vertical three-stop fill (as bands drawn
    // top-down over each other, so no seam shows between them), an optional gloss on the top part and
    // white diagonal stripes. `rim` is the ink's width outside the outline.
    static void Shape(Canvas &canvas, const Poly &p, const Stops &s, float rim, float gloss, bool stripes)
    {
        Fill(canvas, Offset(p, rim), Navy);
        const float top = Top(p), h = Bottom(p) - top;
        const int bands = h > 60 ? 8 : h > 24 ? 5 : 3;
        Fill(canvas, p, At(s, (bands - 0.5f) / bands));
        for (int k = bands - 1; k >= 1; k--)
            Fill(canvas, ClipBelow(p, top + h * k / bands), At(s, (k - 0.5f) / bands));
        if (gloss > 0)
            Fill(canvas, ClipBelow(Offset(p, -0.5f), top + h * 0.42f), Rgb(255, 255, 255, (u8)(gloss * 160)));
        if (!stripes)
            return;
        // stripes(): 22 px bands every 60 px, leaning 600 px over the shape's height.
        float left = 1e9f, right = -1e9f;
        for (int i = 0; i < p.n; i++) { left = std::min(left, p.xy[2 * i]); right = std::max(right, p.xy[2 * i]); }
        const float period = 400.f * 60 / 1920, width = 400.f * 22 / 1920, lean = 400.f * 600 / 1920;
        const Color white = Rgb(255, 255, 255, 0x1A);
        for (float sx = left; sx < right + lean; sx += period)
        {
            Poly band;
            band.Add(sx, top); band.Add(sx + width, top); band.Add(sx + width - lean, top + h); band.Add(sx - lean, top + h);
            Fill(canvas, ClipTo(band, p), white);
        }
    }

    // --- Text ---

    s32 LabelWidth(const std::string &text, s32 lineH)
    {
        const s32 base = std::max<s32>(1, T::LineHeight(T::TextSize::Body));
        return (T::MeasureText(text, T::TextSize::Body) * lineH + base - 1) / base;
    }

    s32 Label(Canvas &canvas, const std::string &text, const Rect &box, s32 lineH, Color color, Align align, bool outline)
    {
        if (text.empty()) return 0;
        T::TextStyle s;
        s.size = T::TextSize::Body;
        s.color = color;
        s.outline = outline ? Navy : Rgb(0, 0, 0, 0);
        s.align = align;
        s.fit = true;
        s.maxHeight = lineH;
        T::DrawText(canvas, text, box, s);
        return std::min(box.w, LabelWidth(text, lineH));
    }

    // --- Palette ---

    Color TypeColor(int type)
    {
        const T::TypeColors c = T::TypeColor((u8)(type < 0 ? 0 : type));
        return Mix(c.dark, c.light, 0.5f);
    }

    Color ModeColor(Mode mode)
    {
        return mode == Mode::Battle ? BattleRed : mode == Mode::Trade ? TradeTeal : mode == Mode::Error ? ErrorRed : PanelBlue;
    }

    // --- Panels ---

    void DockedPanel(Canvas &canvas, const Rect &r)
    {
        canvas.Shadow(r, 10);
        Shape(canvas, DockPoly(r), Blue, 1.4f, 0.08f, true);
    }

    void Card(Canvas &canvas, const Rect &r, Mode mode)
    {
        canvas.Shadow(r, 8);
        Shape(canvas, CutPoly(r, (float)MX(30)), ModeStops(mode), 1.4f, 0.08f, true);
    }

    void Dim(Canvas &canvas, u8 alpha)
    {
        // The mockups' shade: rgba(6, 12, 34, .55).
        // Past the sides too: a wide layer (OpWide) shows them, any other one clips it to its box.
        canvas.FillRect(Rect{ -200, 0, ScreenW + 400, ScreenH }, Rgb(0x06, 0x0C, 0x22, alpha));
    }

    s32 HeaderTab(Canvas &canvas, s32 x, s32 y, const std::string &label, Mode mode)
    {
        const s32 h = MY(72), lineH = 9;
        const s32 w = std::max<s32>(MX(520), LabelWidth(label, lineH) + (s32)(h * 0.6f) + MX(92));
        const Stops &s = mode == Mode::None ? NavyS : ModeStops(mode);
        Shape(canvas, HexPoly((float)x, (float)y, (float)w, (float)h), s, 1.2f, 0.14f, false);
        Label(canvas, label, Rect{ x + MX(46), y, w - MX(46) - (s32)(h * 0.3f), h }, lineH, Ink);
        return x + w;
    }

    void SectionLabel(Canvas &canvas, s32 x, s32 y, s32 w, const std::string &text)
    {
        Label(canvas, text, Rect{ x, y, w, 6 }, 5, LabelBlue, Align::Left, false);
    }

    // --- Plates ---

    void HexPlate(Canvas &canvas, const Rect &r, Color fill, bool selected, u16 tag)
    {
        const Poly p = HexPoly((float)r.x, (float)r.y, (float)r.w, (float)r.h);
        if (selected)
        {
            // The gold frame: one shape behind the plate, so it glides as one element.
            if (tag != 0) canvas.Tag(tag, 110);
            Fill(canvas, Offset(p, 2.6f), Gold);
        }
        Shape(canvas, p, FromColor(fill), 1.2f, 0.16f, false);
    }

    void ActionPlate(Canvas &canvas, const Rect &r, Mode mode, const std::string &title,
                     const std::string &subtitle, Button button, bool selected)
    {
        const Poly p = HexPoly((float)r.x, (float)r.y, (float)r.w, (float)r.h);
        if (selected)
            Fill(canvas, Offset(p, 2.6f), Rgb(0xFF, 0xFF, 0xFF));
        Shape(canvas, p, ModeStops(mode), 1.3f, 0.18f, false);
        const float cut = r.h * 0.3f;
        // Mockup 01: glyph at H*.3+10 (60 px), text at H*.3+96, the button badge right-aligned H*.3+12
        // in from the end. Title (44 px) and subtitle (22 px) are one block centred in the plate's
        // height (design review, 17 Dec: every plate centres its multi-line text).
        const float gx = r.x + cut + r.h * 10.f / 150 + r.h * 30.f / 150;
        DrawGlyph(canvas, mode == Mode::Trade ? Glyph::Trade : Glyph::Battle, gx, r.y + r.h * 0.5f, r.h * 0.40f, Ink);
        const s32 tx = r.x + (s32)(cut + r.h * 96.f / 150);
        const s32 badgeH = std::max<s32>(8, r.h * 46 / 150);
        const s32 badgeR = r.Right() - (s32)(cut + r.h * 12.f / 150);
        const s32 textW = badgeR - ButtonBadgeWidth(button, badgeH) - 2 - tx;
        const s32 titleH = std::max<s32>(7, r.h * 11 / 33), subH = subtitle.empty() ? 0 : std::max<s32>(5, r.h * 6 / 33);
        const s32 gap = subtitle.empty() ? 0 : std::max<s32>(1, r.h * 8 / 150);
        const s32 top = r.y + (r.h - (titleH + gap + subH)) / 2;
        Label(canvas, title, Rect{ tx, top, textW, titleH }, titleH, Ink);
        Label(canvas, subtitle, Rect{ tx, top + titleH + gap, textW, subH }, subH, Ink);
        ButtonBadge(canvas, badgeR - ButtonBadgeWidth(button, badgeH) / 2, r.y + r.h / 2, badgeH, button);
        T::AddPromptHit(r, button);
    }

    // --- Discs and chips ---

    void PortraitDisc(Canvas &canvas, s32 cx, s32 cy, s32 radius, Color fill,
                      const std::string &letter, int iconSpecies, int iconForm)
    {
        // .av: a disc with a 4 px navy ring and a darker lower lip.
        T::FillCircle(canvas, (float)cx, (float)cy, radius + 1.f, Navy);
        T::FillCircle(canvas, (float)cx, (float)cy, (float)radius, fill);
        if (iconSpecies > 0)
        {
            // The icon must already be in (Icons::LoadAndCheck on the plugin thread); until then
            // the letter shows.
            const u16 index = Icons::Index((u16)iconSpecies, (u8)iconForm, 0, false);
            bool drew = false;
            Icons::Lock();
            if (const PokeIcon *icon = index != 0 ? Icons::Find(index) : nullptr)
            {
                const s32 w = radius * 2 * PokeIconW / PokeIconH;
                DrawPokeIconIn(canvas, *icon, Rect{ cx - w / 2, cy - radius, w, radius * 2 });
                drew = true;
            }
            Icons::Unlock();
            if (drew) return;
        }
        Label(canvas, letter, Rect{ cx - radius, cy - radius, radius * 2, radius * 2 }, std::max<s32>(5, radius), Ink,
              Align::Center);
    }

    static bool Light(Color c)
    {
        return c.r * 3 + c.g * 6 + c.b > 1800;
    }

    s32 StatusChip(Canvas &canvas, s32 x, s32 y, const std::string &text, Color fill)
    {
        // .st: 34 px tall, 16 px padding, 19 px text, a 3 px navy ring.
        const s32 h = MY(34) + 1, lineH = 5;
        const s32 w = LabelWidth(text, lineH) + 2 * MX(16) + 2;
        canvas.FillRoundRect(Rect{ x - 1, y - 1, w + 2, h + 2 }, (h + 2) / 2, Navy);
        canvas.FillRoundRect(Rect{ x, y, w, h }, h / 2, fill);
        Label(canvas, text, Rect{ x, y, w, h }, lineH, Light(fill) ? Navy : Ink, Align::Center, false);
        return w;
    }

    void OrderBadge(Canvas &canvas, s32 x, s32 y, int order)
    {
        const char *text = "";
        switch (order)
        {
        case 1: text = TR("online.order.1", "1st", "Order badge on a link battle team plate. Max 4"); break;
        case 2: text = TR("online.order.2", "2nd", "Order badge on a link battle team plate. Max 4"); break;
        case 3: text = TR("online.order.3", "3rd", "Order badge on a link battle team plate. Max 4"); break;
        case 4: text = TR("online.order.4", "4th", "Order badge on a link battle team plate. Max 4"); break;
        case 5: text = TR("online.order.5", "5th", "Order badge on a link battle team plate. Max 4"); break;
        case 6: text = TR("online.order.6", "6th", "Order badge on a link battle team plate. Max 4"); break;
        default: return;
        }
        StatusChip(canvas, x, y, text, Rgb(0xFF, 0xD2, 0x3F));
    }

    // --- Buttons ---

    s32 ButtonBadgeWidth(Button button, s32 h)
    {
        const char *name = T::ButtonName(button, GetSettings().glyphs);
        const bool face = (unsigned)button <= (unsigned)Button::Y;
        if (face || std::strlen(name) <= 2)
            return h;
        return h / 2 + LabelWidth(name, std::max<s32>(3, h * 45 / 100)) + h / 2;
    }

    s32 ButtonBadge(Canvas &canvas, s32 cx, s32 cy, s32 h, Button button)
    {
        const GlyphFamily family = GetSettings().glyphs;
        const char *name = T::ButtonName(button, family);
        const bool face = (unsigned)button <= (unsigned)Button::Y;
        const s32 w = ButtonBadgeWidth(button, h);
        const Rect r{ cx - w / 2, cy - h / 2, w, h };
        // BTN: a white badge, navy letter, a 3 px navy ring.
        canvas.FillRoundRect(Rect{ r.x - 1, r.y - 1, r.w + 2, r.h + 2 }, (h + 2) / 2, Navy);
        canvas.FillRoundRect(r, h / 2, Rgb(0xFF, 0xFF, 0xFF));
        const float fx = cx + (w % 2 ? 0.5f : 0.f), fy = cy + (h % 2 ? 0.5f : 0.f), u = h * 0.22f;
        if (family == GlyphFamily::PlayStation && face)
        {
            // The PlayStation shapes in their colours, drawn (the font has no such glyphs).
            switch (button)
            {
            case Button::A:      // Circle
                T::FillCircle(canvas, fx, fy, u * 1.2f, Rgb(0xE8, 0x40, 0x50));
                T::FillCircle(canvas, fx, fy, u * 0.6f, Rgb(0xFF, 0xFF, 0xFF));
                break;
            case Button::B:      // Cross
                canvas.Line(fx - u, fy - u, fx + u, fy + u, std::max(1.f, u * 0.5f), Rgb(0x3A, 0x7C, 0xE8));
                canvas.Line(fx + u, fy - u, fx - u, fy + u, std::max(1.f, u * 0.5f), Rgb(0x3A, 0x7C, 0xE8));
                break;
            case Button::X:      // Triangle
                canvas.Line(fx, fy - u * 1.1f, fx + u, fy + u * 0.8f, std::max(1.f, u * 0.45f), Rgb(0x20, 0xA8, 0x80));
                canvas.Line(fx + u, fy + u * 0.8f, fx - u, fy + u * 0.8f, std::max(1.f, u * 0.45f), Rgb(0x20, 0xA8, 0x80));
                canvas.Line(fx - u, fy + u * 0.8f, fx, fy - u * 1.1f, std::max(1.f, u * 0.45f), Rgb(0x20, 0xA8, 0x80));
                break;
            default:             // Square
            {
                const float s = u * 0.9f, t = std::max(1.f, u * 0.45f);
                const Color pink = Rgb(0xD8, 0x5A, 0xB8);
                canvas.Line(fx - s, fy - s, fx + s, fy - s, t, pink);
                canvas.Line(fx + s, fy - s, fx + s, fy + s, t, pink);
                canvas.Line(fx + s, fy + s, fx - s, fy + s, t, pink);
                canvas.Line(fx - s, fy + s, fx - s, fy - s, t, pink);
                break;
            }
            }
            return w;
        }
        // The letter fills most of the badge: the old 45-62% caps left a few pixels, so on the
        // Thor X / Y sat small and low and L / SELECT came out empty (17 Dec). Centred on the
        // badge in a line-high box, capped by the badge height.
        const bool longName = !face && std::strlen(name) > 2;
        // The text sits at the top of its box, so the box is exactly the capped text height.
        T::TextStyle s;
        s.size = T::TextSize::Small;
        s.color = Navy;
        s.align = Align::Center;
        s.fit = true;
        s.maxHeight = std::max<s32>(5, longName ? h - 2 : h - 1);
        T::DrawText(canvas, name, Rect{ r.x + (longName ? 2 : 0), cy - s.maxHeight / 2, r.w - (longName ? 4 : 0), s.maxHeight }, s);
        return w;
    }

    s32 PromptChipWidth(Button button, const std::string &label)
    {
        // .chip: 46 px tall, 8 px left pad, 32 px badge, 10 px gap, 22 px text, 20 px right pad.
        const s32 badge = ButtonBadgeWidth(button, ChipH - 2);
        return 2 + badge + (label.empty() ? 2 : 2 + LabelWidth(label, 6) + MX(20));
    }

    s32 PromptChip(Canvas &canvas, s32 x, s32 y, Button button, const std::string &label)
    {
        const s32 w = PromptChipWidth(button, label);
        const Rect r{ x, y, w, ChipH };
        canvas.FillRoundRect(Rect{ x, y + 1, w, ChipH }, ChipH / 2, Rgb(0x08, 0x0C, 0x1E, 0x59));   // its drop
        canvas.FillRoundRect(r, ChipH / 2, ChipFill);
        canvas.StrokeRoundRect(r, ChipH / 2, Rgb(0xFF, 0xFF, 0xFF, 0x29), 1);
        const s32 badge = ButtonBadgeWidth(button, ChipH - 2);
        ButtonBadge(canvas, x + 2 + badge / 2, y + ChipH / 2, ChipH - 2, button);
        Label(canvas, label, Rect{ x + 4 + badge, y, w - 4 - badge - 2, ChipH }, 6, Ink, Align::Left, false);
        T::AddPromptHit(r, button);
        return w;
    }

    void PromptRow(Canvas &canvas, s32 x, s32 y, const Prompt *prompts, int count)
    {
        for (int i = 0; i < count; i++)
            x += PromptChip(canvas, x, y, prompts[i].button, prompts[i].label) + MX(24);
    }

    s32 PromptRowWidth(const Prompt *prompts, int count)
    {
        s32 w = 0;
        for (int i = 0; i < count; i++)
            w += PromptChipWidth(prompts[i].button, prompts[i].label) + (i ? MX(16) : 0);
        return w;
    }

    Entrance::Motion CurrentMotion(void)
    {
        return Entrance::MotionOf(GetSettings().menuMotion);
    }

    void Page(Canvas &canvas, u16 id)
    {
        canvas.Page(id, Entrance::PageByte(CurrentMotion()));
    }

    void Enter(Canvas &canvas, u16 id, Entrance::From from, u32 delayMs)
    {
        const int byte = Entrance::GroupByte(CurrentMotion(), from, delayMs);
        canvas.Group(byte < 0 ? 0 : id, byte < 0 ? 0 : (u8)byte);
    }

    s32 CentredPromptRow(Canvas &canvas, s32 cx, s32 y, const Prompt *prompts, int count)
    {
        // crow(): flex, centred, 16 px gap.
        const s32 w = PromptRowWidth(prompts, count);
        s32 x = cx - w / 2;
        for (int i = 0; i < count; i++)
            x += PromptChip(canvas, x, y, prompts[i].button, prompts[i].label) + MX(16);
        return w;
    }

    s32 FieldLabel(Canvas &canvas, s32 x, s32 cy, const std::string &text, s32 lineH, Align align, Color color)
    {
        if (text.empty()) return 0;
        // rgba(8, 16, 44, .66), 10 px corners, 9 x 16 px padding, a 2 px inset ring (white .14).
        const s32 padX = MX(16), padY = MY(9);
        const s32 w = LabelWidth(text, lineH) + 2 * padX, h = lineH + 2 * padY;
        const s32 left = align == Align::Center ? x - w / 2 : align == Align::Right ? x - w : x;
        const Rect r{ left, cy - h / 2, w, h };
        canvas.FillRoundRect(r, MY(10), Rgb(0x08, 0x10, 0x2C, 0xA8));
        canvas.StrokeRoundRect(r, MY(10), Rgb(0xFF, 0xFF, 0xFF, 0x24), 1);
        Label(canvas, text, Rect{ r.x + padX, r.y, w - 2 * padX, h }, lineH, color, Align::Center, false);
        return w;
    }

    void Header(Canvas &canvas, const std::string &label, const std::string &sub, Mode mode)
    {
        // header(): the tab at (48, 48), 520 x 72; the sub 28 px after it, centred on the tab.
        const s32 right = HeaderTab(canvas, MX(48), MY(48), label, mode);
        FieldLabel(canvas, right + MX(28), MY(48 + 36), sub, 6);
    }

    void PrimaryButton(Canvas &canvas, const Rect &r, Button button, const std::string &label)
    {
        // Mockup 12: a gold tHex, badge at 36 px, italic 32 px label at 84 px, dark text.
        const Poly p = HexPoly((float)r.x, (float)r.y, (float)r.w, (float)r.h);
        Fill(canvas, Offset(p, 2.2f), Rgb(0xFF, 0xFF, 0xFF));   // the selected halo (A is the default)
        Shape(canvas, p, GoldS, 1.2f, 0.2f, false);
        const s32 bh = std::max<s32>(7, r.h * 34 / 84);
        ButtonBadge(canvas, r.x + r.h * 36 / 84 + bh / 2, r.y + r.h / 2, bh, button);
        const s32 tx = r.x + r.h * 84 / 84 + bh / 2;
        Label(canvas, label, Rect{ tx, r.y, r.Right() - (s32)(r.h * 0.3f) - tx, r.h }, std::max<s32>(6, r.h * 8 / 19),
              Rgb(0x3A, 0x24, 0x00), Align::Left, false);
        T::AddPromptHit(r, button);
    }

    void SecondaryButton(Canvas &canvas, const Rect &r, Button button, const std::string &label)
    {
        const Poly p = HexPoly((float)r.x, (float)r.y, (float)r.w, (float)r.h);
        Shape(canvas, p, NavyS, 1.2f, 0.2f, false);
        const s32 bh = std::max<s32>(7, r.h * 34 / 84);
        ButtonBadge(canvas, r.x + r.h * 36 / 84 + bh / 2, r.y + r.h / 2, bh, button);
        const s32 tx = r.x + r.h * 84 / 84 + bh / 2;
        Label(canvas, label, Rect{ tx, r.y, r.Right() - (s32)(r.h * 0.3f) - tx, r.h }, std::max<s32>(6, r.h * 8 / 19), Ink);
        T::AddPromptHit(r, button);
    }

    // --- Glyphs ---

    void DrawGlyph(Canvas &canvas, Glyph glyph, float cx, float cy, float size, Color color)
    {
        // The mockup's 24 x 24 line icons (stroke 2.6), scaled to `size`.
        const float s = size / 24.f, w = std::max(1.f, 2.6f * s);
        auto L = [&](float x0, float y0, float x1, float y1) {
            canvas.Line(cx + (x0 - 12) * s, cy + (y0 - 12) * s, cx + (x1 - 12) * s, cy + (y1 - 12) * s, w, color);
        };
        switch (glyph)
        {
        case Glyph::Battle:      // crossed swords
            L(4, 4, 13, 13); L(4, 4, 4, 8); L(4, 4, 8, 4);
            L(20, 4, 11, 13); L(20, 4, 20, 8); L(20, 4, 16, 4);
            L(8, 16, 5, 19); L(16, 16, 19, 19); L(6, 14, 10, 18); L(18, 14, 14, 18);
            break;
        case Glyph::Trade:       // two arrows, one each way
            L(4, 8, 18, 8); L(18, 8, 14, 4);
            L(20, 16, 6, 16); L(6, 16, 10, 20);
            break;
        case Glyph::Link:        // a chain link, broken in the middle
        {
            const float r = 5.f;
            // The mockup's path: "M9 7H6a5 5 0 0 0 0 10h3" and its mirror "M15 7h3a5 5 0 0 1 0 10h-3":
            // the left loop opens right (arc through the left), the right loop opens left.
            for (int side = 0; side < 2; side++)
            {
                const float ox = side == 0 ? 6.f : 18.f, start = side == 0 ? 1.5707963f : -1.5707963f;
                float px = 0, py = 0;
                for (int i = 0; i <= 8; i++)
                {
                    const float a = start + 3.1415927f * i / 8.f;
                    const float x = ox + std::cos(a) * r, y = 12 + std::sin(a) * r;
                    if (i > 0) L(px, py, x, y);
                    px = x; py = y;
                }
                L(ox, 7, side == 0 ? 9.f : 15.f, 7);
                L(ox, 17, side == 0 ? 9.f : 15.f, 17);
            }
            L(8, 12, 10, 12); L(14, 12, 16, 12);
            break;
        }
        }
    }

    // --- Countdown ---

    void CountdownRing(Canvas &canvas, s32 cx, s32 cy, s32 radius, int left, int total)
    {
        // Mockup 02: R 62 with a 22 px navy stroke, a 14 px track (white .15) and the arc on it,
        // gold above 30 % and red below; the number 50 px, "TIME LEFT" 15 px under it.
        const float fx = (float)cx, fy = (float)cy, R = (float)radius, band = R * 14.f / 62;
        T::FillCircle(canvas, fx, fy, R + R * 11.f / 62, Navy);
        T::FillCircle(canvas, fx, fy, R + band / 2, Mix(Navy, Rgb(255, 255, 255), 0.15f));
        T::FillCircle(canvas, fx, fy, R - band / 2, Rgb(0x0C, 0x10, 0x24));
        const float f = total > 0 ? std::max(0.f, std::min(1.f, (float)left / total)) : 0.f;
        if (f > 0)
        {
            const Color arc = f > 0.3f ? Rgb(0xFF, 0xD2, 0x3F) : Rgb(0xFF, 0x5A, 0x4A);
            const int n = std::max(2, (int)(36 * f));
            float px = fx, py = fy - R;
            for (int i = 1; i <= n; i++)
            {
                const float a = -1.5707963f + 6.2831853f * f * i / n;
                const float x = fx + std::cos(a) * R, y = fy + std::sin(a) * R;
                canvas.Line(px, py, x, y, band, arc);
                px = x; py = y;
            }
        }
        const s32 numH = std::max<s32>(6, radius * 11 / 14);
        Label(canvas, std::to_string(left < 0 ? 0 : left), Rect{ cx - radius, cy - radius * 2 / 3 - 1, radius * 2, numH + 2 },
              numH, Ink, Align::Center);
        Label(canvas, TR("online.time_left", "TIME LEFT", "Under the invite's countdown, small caps. Max 10"),
              Rect{ cx - radius + 2, cy + radius * 30 / 62 - 2, radius * 2 - 4, 5 }, 4, SubText, Align::Center, false);
    }

    // --- Steps ---

    void StepDot(Canvas &canvas, float cx, float cy, float r, Step state)
    {
        // tick(): green with a tick done, gold active, faint empty pending; a 3 px navy ring.
        T::FillCircle(canvas, cx, cy, r + 0.8f, Navy);
        const Color fill = state == Step::Done ? Rgb(0x38, 0xD0, 0x58)
                         : state == Step::Active ? Rgb(0xFF, 0xC2, 0x1E) : Rgb(0x3A, 0x5C, 0x9A);
        T::FillCircle(canvas, cx, cy, r, fill);
        if (state == Step::Done)
        {
            const float w = std::max(1.f, r * 0.28f);
            canvas.Line(cx - r * 0.45f, cy + r * 0.02f, cx - r * 0.1f, cy + r * 0.38f, w, Navy);
            canvas.Line(cx - r * 0.1f, cy + r * 0.38f, cx + r * 0.5f, cy - r * 0.35f, w, Navy);
        }
    }

    void ProgressBar(Canvas &canvas, const Rect &r, float progress, u16 tag, u16 ms)
    {
        progress = std::max(0.f, std::min(1.f, progress));
        canvas.FillRoundRect(Rect{ r.x - 1, r.y - 1, r.w + 2, r.h + 2 }, (r.h + 2) / 2, Rgb(0xFF, 0xFF, 0xFF, 0x2E));
        canvas.FillRoundRect(r, r.h / 2, Rgb(0x0C, 0x10, 0x24));
        const s32 w = std::max<s32>(r.h, (s32)(r.w * progress));
        if (tag != 0)
            canvas.TagHpFill(tag, ms, r.w, Rgb(0xFF, 0xC2, 0x1E), Rgb(0xFF, 0xC2, 0x1E), Rgb(0xFF, 0xC2, 0x1E));
        canvas.FillRoundRect(Rect{ r.x, r.y, w, r.h }, r.h / 2, Rgb(0xFF, 0xC2, 0x1E));
    }

    void StepRow(Canvas &canvas, const Rect &r, Step state, const std::string &text, float progress)
    {
        // stepsModal: `r` is one step's 40 px line: the dot fills its height, the text (28 px) starts
        // 62 px in, the bar (300 x 12) sits at the right.
        const float dotR = r.h * 0.5f;
        StepDot(canvas, r.x + dotR, r.y + r.h * 0.5f, dotR, state);
        const s32 tx = r.x + MX(62);
        const s32 barW = MX(300), barH = std::max<s32>(2, MY(12));
        const s32 textW = (state == Step::Active ? r.Right() - barW - 4 : r.Right()) - tx;
        Label(canvas, text, Rect{ tx, r.y, textW, r.h }, 7, state == Step::Pending ? PendingInk : Ink);
        if (state == Step::Active && progress >= 0)
            ProgressBar(canvas, Rect{ r.Right() - barW, r.y + (r.h - barH) / 2, barW, barH }, progress);
    }

    // --- Details ---

    s32 DetailRow(Canvas &canvas, s32 x, s32 y, s32 w, const std::string &label, const std::string &value)
    {
        // .row: 56 px, label column 230 px (20 px, light blue), value at 252 px (25 px, white).
        const s32 h = MY(56), kw = std::min(w / 2, MX(230));
        canvas.FillRoundRect(Rect{ x, y, w, h }, 3, Rgb(0x08, 0x18, 0x46, 0x6B));
        canvas.FillRoundRect(Rect{ x, y, kw, h }, 3, Rgb(0x08, 0x14, 0x3C, 0x8C));
        Label(canvas, label, Rect{ x + MX(20), y, kw - MX(24), h }, 5, LabelBlue, Align::Left, false);
        Label(canvas, value, Rect{ x + MX(252), y, w - MX(252) - MX(20), h }, 6, Ink, Align::Left, false);
        return y + MY(66);
    }

    void MovePill(Canvas &canvas, const Rect &r, int type, const std::string &name)
    {
        const Color c = TypeColor(type);
        canvas.FillRoundRect(Rect{ r.x - 1, r.y - 1, r.w + 2, r.h + 2 }, (r.h + 2) / 2, Navy);
        canvas.FillRoundRect(r, r.h / 2, c);
        Label(canvas, name, Rect{ r.x + 3, r.y, r.w - 6, r.h }, std::max<s32>(4, r.h * 6 / 10), Ink, Align::Center);
    }

    // --- Cutscene skip ---

    static Stops ToneStops(Tone tone)
    {
        switch (tone)
        {
        case Tone::Gold:  return GoldS;
        case Tone::Teal:  return Teal;
        case Tone::Grey:  return Stops{ Rgb(0x9A, 0xA4, 0xBC), Rgb(0x6E, 0x78, 0x90), Rgb(0x4E, 0x56, 0x6E) };
        case Tone::ETeal: return Stops{ Rgb(0x8F, 0xF7, 0xDF), Rgb(0x2E, 0xC4, 0xA8), Rgb(0x13, 0x90, 0x8A) };
        case Tone::Green: return Stops{ Rgb(0x9C, 0xF5, 0xB0), Rgb(0x5F, 0xE0, 0x7A), Rgb(0x38, 0xD0, 0x58) };
        case Tone::Pill:  return Stops{ Rgb(0xFF, 0xFF, 0xFF), Rgb(0xF2, 0xFB, 0xF9), Rgb(0xE4, 0xF6, 0xF2) };
        default:          return NavyS;
        }
    }

    // shapeSVG's drop: the outline (ink included) again, 7 px lower, rgba(8, 10, 30, .36). Hard, no blur.
    static void HardDrop(Canvas &canvas, const Poly &p, float rim)
    {
        Poly d = Offset(p, rim);
        const float dy = 7.f * ScreenH / 1080;
        for (int i = 0; i < d.n; i++) d.xy[2 * i + 1] += dy;
        Fill(canvas, d, Rgb(0x08, 0x0A, 0x1E, 0x5C));
    }

    // E's tHex: a point on the left (0.3 of the height in), a round right end (in layout pixels the
    // radius is narrower across, as the view is stretched 4.8 x 4.5).
    static Poly CapsulePoly(const Rect &r)
    {
        const float x = (float)r.x, y = (float)r.y, w = (float)r.w, h = (float)r.h;
        const float ry = h / 2, rx = ry * 4.5f / 4.8f, cx = x + w - rx, cy = y + ry;
        Poly p;
        p.Add(x + h * 0.3f, y);
        for (int k = 0; k <= 10; k++)
        {
            const float a = -1.5707964f + 3.1415927f * k / 10;
            p.Add(cx + rx * std::cos(a), cy + ry * std::sin(a));
        }
        p.Add(x + h * 0.3f, y + h);
        p.Add(x, cy);
        return p;
    }

    static Poly GemPoly(float cx, float cy, float rx, float ry)
    {
        Poly p;
        for (int k = 0; k < 6; k++)
        {
            const float a = -2.0943952f + 1.0471976f * k;   // clockwise from the top-left corner
            p.Add(cx + rx * std::cos(a), cy + ry * std::sin(a));
        }
        return p;
    }

    void TonePlate(Canvas &canvas, const Rect &r, Tone tone, bool capsule)
    {
        const Poly p = capsule ? CapsulePoly(r) : HexPoly((float)r.x, (float)r.y, (float)r.w, (float)r.h);
        HardDrop(canvas, p, 1.3f);
        Shape(canvas, p, ToneStops(tone), 1.3f, tone == Tone::Pill ? 0.f : 0.18f, false);
    }

    void ToneGem(Canvas &canvas, float cx, float cy, float rx, float ry, Tone tone)
    {
        const Poly p = GemPoly(cx, cy, rx, ry);
        HardDrop(canvas, p, 1.2f);
        Shape(canvas, p, ToneStops(tone), 1.2f, 0.f, false);
        // The inner white rim (hexP(80, 70) inside, white at .75).
        const Poly in = GemPoly(cx, cy, rx * 0.66f, ry * 0.66f);
        const Color rim = Rgb(0xFF, 0xFF, 0xFF, 0xBF);
        for (int k = 0; k < 6; k++)
        {
            const int j = (k + 1) % 6;
            canvas.Line(in.xy[2 * k], in.xy[2 * k + 1], in.xy[2 * j], in.xy[2 * j + 1], std::max(0.5f, rx * 0.06f), rim);
        }
    }

    void ToneDisc(Canvas &canvas, float cx, float cy, float r, Tone tone)
    {
        Poly p;
        for (int k = 0; k < 20; k++)
        {
            const float a = 6.2831855f * k / 20;
            p.Add(cx + r * std::cos(a), cy + r * std::sin(a));
        }
        HardDrop(canvas, p, 1.4f);
        Shape(canvas, p, ToneStops(tone), 1.4f, 0.18f, false);
    }

    // --- Battle kit ---

    // A capsule (E's plates): round ends as half-octagons, so it stays one convex outline.
    static Poly BattleCapsulePoly(const Rect &r)
    {
        const float h = (float)r.h, rad = h / 2, x = (float)r.x, y = (float)r.y, R = (float)r.Right();
        const float cy = y + rad;
        Poly p;
        static const float a[7] = { -1.5708f, -1.0472f, -0.5236f, 0.f, 0.5236f, 1.0472f, 1.5708f };
        for (int i = 0; i < 7; i++) p.Add(R - rad + rad * std::cos(a[i]), cy + rad * std::sin(a[i]));
        for (int i = 0; i < 7; i++) p.Add(x + rad - rad * std::cos(a[i]), cy - rad * std::sin(a[i]));
        return p;
    }

    // A rounded card (E's message card; the mockup's waveCard, whose wavy top edge is left out: the
    // kit draws convex outlines only).
    static Poly RoundCardPoly(const Rect &r, float rad)
    {
        const float x = (float)r.x, y = (float)r.y, R = (float)r.Right(), B = (float)r.Bottom();
        const float k = rad * 0.29f;   // 1 - cos(45)
        Poly p;
        p.Add(x + rad, y); p.Add(R - rad, y); p.Add(R - k, y + k); p.Add(R, y + rad);
        p.Add(R, B - rad); p.Add(R - k, B - k); p.Add(R - rad, B); p.Add(x + rad, B);
        p.Add(x + k, B - k); p.Add(x, B - rad); p.Add(x, y + rad); p.Add(x + k, y + k);
        return p;
    }

    // D's message flag: runs in from off the left edge, its right end cut back toward the bottom.
    static Poly FlagPoly(const Rect &r)
    {
        const float c = r.h * 0.42f, x = (float)r.x - 16.f, y = (float)r.y, R = (float)r.Right(), B = (float)r.Bottom();
        Poly p;
        p.Add(x, y); p.Add(R, y); p.Add(R - c, B); p.Add(x, B);
        return p;
    }

    static constexpr Stops FlagS  = { Rgb(0x2E, 0x6B, 0xFF), Rgb(0x1C, 0x9B, 0xE8), Rgb(0x22, 0xD3, 0xB5) };
    static constexpr Stops WaveS  = { Rgb(0x1F, 0xB3, 0xC8), Rgb(0x11, 0x80, 0x9E), Rgb(0x0C, 0x5E, 0x7E) };
    // POKeMON's command colours (#B4EC3C to #1FCF9E) and a pink from the foe rail (#FF6A7E to #C21C5E).
    static constexpr Stops GoS    = { Rgb(0xB4, 0xEC, 0x3C), Rgb(0x6A, 0xDE, 0x6D), Rgb(0x1F, 0xCF, 0x9E) };
    static constexpr Stops StayS  = { Rgb(0xFF, 0x6A, 0xB8), Rgb(0xFF, 0x3B, 0x8A), Rgb(0xC2, 0x1C, 0x5E) };

    void MessageCard(Canvas &canvas, const Rect &r, Look look)
    {
        if (look == Look::E)
        {
            const Poly p = RoundCardPoly(r, r.h * 0.28f);
            Shape(canvas, p, WaveS, 1.3f, 0.14f, false);
            // The card's dot pattern (white .1), two rows along the lower half.
            for (int row = 0; row < 2; row++)
                for (s32 cx = r.x + MX(120) + row * MX(17); cx < r.Right() - MX(40); cx += MX(34))
                    T::FillCircle(canvas, (float)cx, r.y + r.h * (0.58f + 0.24f * row), std::max(0.8f, MX(5) * 1.f),
                                  Rgb(0xFF, 0xFF, 0xFF, 0x1A));
            return;
        }
        Shape(canvas, FlagPoly(r), FlagS, 1.3f, 0.16f, true);
    }

    s32 RichLineWidth(const Run *runs, int count, s32 lineH)
    {
        s32 w = 0;
        for (int i = 0; i < count; i++)
            w += LabelWidth(runs[i].text, lineH);
        return w;
    }

    s32 RichLine(Canvas &canvas, const Run *runs, int count, const Rect &box, s32 lineH)
    {
        s32 x = box.x;
        for (int i = 0; i < count && x < box.Right(); i++)
        {
            const s32 w = LabelWidth(runs[i].text, lineH);
            Label(canvas, runs[i].text, Rect{ x, box.y, std::min(w + 2, box.Right() - x), lineH + 2 }, lineH,
                  runs[i].name ? NameYellow : Ink);
            x += w;
        }
        return x - box.x;
    }

    Rect ChoicePlateLabelBox(const Rect &r, Look look, Button button)
    {
        const s32 badgeH = std::max<s32>(8, r.h * 46 / 100);
        const s32 inset = look == Look::E ? r.h / 2 : (s32)(r.h * 0.3f) + 2;
        const s32 badgeR = r.Right() - inset;
        const s32 x = r.x + inset + 2;
        return Rect{ x, r.y, std::max<s32>(0, badgeR - ButtonBadgeWidth(button, badgeH) - 3 - x), r.h };
    }

    void ChoicePlate(Canvas &canvas, const Rect &r, Look look, Choice choice, const std::string &label,
                     Button button, bool selected, u16 tag)
    {
        const Poly p = look == Look::E ? BattleCapsulePoly(r) : HexPoly((float)r.x, (float)r.y, (float)r.w, (float)r.h);
        if (selected)
        {
            if (tag != 0) canvas.Tag(tag, 110);
            Fill(canvas, Offset(p, 2.6f), Gold);
        }
        Shape(canvas, p, choice == Choice::Go ? GoS : StayS, 1.3f, 0.16f, false);
        const Rect text = ChoicePlateLabelBox(r, look, button);
        const s32 lineH = std::max<s32>(6, r.h * 30 / 100);
        Label(canvas, label, Rect{ text.x, r.y + (r.h - lineH) / 2 - 1, text.w, lineH + 2 }, lineH, Ink);
        const s32 badgeH = std::max<s32>(8, r.h * 46 / 100);
        const s32 inset = look == Look::E ? r.h / 2 : (s32)(r.h * 0.3f) + 2;
        ButtonBadge(canvas, r.Right() - inset - ButtonBadgeWidth(button, badgeH) / 2, r.y + r.h / 2, badgeH, button);
    }
}

// The redesigned Options / Stars menu parts (StyleD.hpp MenuKit), D and E.
namespace MenuKit
{
    using namespace StyleD;
    namespace T = Theme;

    // E's palette (mockup kit.js with data-style="e").
    static constexpr Stops BlueE = { Rgb(0x2A, 0xA6, 0xC8), Rgb(0x14, 0x80, 0x9E), Rgb(0x0C, 0x5E, 0x7E) };
    static constexpr Stops NavyE = { Rgb(0x35, 0xB6, 0xD6), Rgb(0x1B, 0x8F, 0xB0), Rgb(0x10, 0x6A, 0x8A) };
    static constexpr Stops GameD = { Rgb(0x3A, 0x5A, 0x9E), Rgb(0x2A, 0x46, 0x86), Rgb(0x1E, 0x34, 0x68) };
    static constexpr Stops GameE = { Rgb(0x2C, 0x9A, 0xB8), Rgb(0x17, 0x7A, 0x96), Rgb(0x0E, 0x58, 0x72) };

    Color HeadingInk(Look look) { return look == Look::E ? Rgb(0xA8, 0xF0, 0xE0) : LabelBlue; }

    // --- Menu text (StyleD.hpp): OpText2 in the player's font, measured in it. ---
    namespace DS = Design;
    static TextStyle St(float size, u16 weight, bool italic, Color c, DS::Outline o = DS::Outline::None, float spacing = 0.f)
    {
        TextStyle s;
        s.size = size; s.weight = weight; s.italic = italic; s.colour = c; s.outline = o; s.spacing = spacing;
        return s;
    }
    static constexpr Color OnGoldInk = Rgb(0x3A, 0x24, 0x00);
    TextStyle TxTab(bool on) { return St(24.f, 1000, true, on ? Rgb(0xFF, 0xFF, 0xFF) : Rgb(0xD8, 0xE6, 0xFF), DS::Outline::O26); }
    TextStyle TxLabel(bool gold) { return gold ? St(28.f, 1000, true, OnGoldInk) : St(28.f, 1000, true, Rgb(0xFF, 0xFF, 0xFF), DS::Outline::O2); }
    TextStyle TxValue(bool gold) { return gold ? St(25.f, 1000, false, OnGoldInk) : St(25.f, 1000, false, Rgb(0xFF, 0xFF, 0xFF), DS::Outline::O2); }
    TextStyle TxCrumb(Color c) { return St(20.f, 1000, false, c, DS::Outline::None, 1.5f); }
    TextStyle TxCardTitle(float size) { return St(size, 1000, true, Rgb(0xFF, 0xFF, 0xFF), DS::Outline::O3); }
    TextStyle TxBody(Color c) { return St(24.f, 800, false, c); }
    TextStyle TxBadge(Color c) { return St(17.f, 1000, false, c, DS::Outline::None, 0.4f); }
    TextStyle TxChip(void) { return St(22.f, 900, false, Rgb(0xFF, 0xFF, 0xFF)); }
    TextStyle TxTileName(bool gold) { return gold ? St(32.f, 1000, true, OnGoldInk) : St(32.f, 1000, true, Rgb(0xFF, 0xFF, 0xFF), DS::Outline::O26); }
    TextStyle TxTileText(bool gold) { return St(22.f, 900, false, gold ? Rgb(0x5A, 0x3A, 0x00) : Rgb(0xE4, 0xF2, 0xFF)); }
    TextStyle TxHeader(Color ink) { TextStyle s = St(36.f, 1000, true, Rgb(0xFF, 0xFF, 0xFF), DS::Outline::O3); s.outlineColour = ink; return s; }
    TextStyle TxQuestion(void) { return St(34.f, 1000, true, Rgb(0xFF, 0xFF, 0xFF), DS::Outline::O3); }
    TextStyle TxButton(bool gold) { return gold ? St(32.f, 1000, true, OnGoldInk) : St(32.f, 1000, true, Rgb(0xFF, 0xFF, 0xFF), DS::Outline::O26); }

    static bool s_log = false;
    static std::vector<LoggedText> s_texts;
    static std::vector<LoggedBox> s_boxes;
    void LayoutLog(bool on) { s_log = on; s_texts.clear(); s_boxes.clear(); }
    const std::vector<LoggedText> &LoggedTexts(void) { return s_texts; }
    const std::vector<LoggedBox> &LoggedBoxes(void) { return s_boxes; }
    void LayoutCover(void) { if (s_log) { s_texts.clear(); s_boxes.clear(); } }
    int LogBox(float x, float y, float w, float h, const char *what)
    {
        if (!s_log) return -1;
        s_boxes.push_back(LoggedBox{ x, y, w, h, (int)s_boxes.size(), what });
        return (int)s_boxes.size() - 1;
    }

    float TextW(const std::string &text, const TextStyle &style)
    {
        return DS::TextWidth(text, style) / DS::Scale;
    }

    float Text(Canvas &canvas, const std::string &text, float x, float y, float w, float h, const TextStyle &style,
               Align align, int container)
    {
        if (text.empty() || w <= 0.f) return 0.f;
        const float natural = TextW(text, style);
        if (s_log)
        {
            // The ink: the run as drawn (shrunk to the box if it had to be), capitals to descenders.
            const float drawn = std::min(natural, w), em = style.size / DS::Scale;
            const float ix = align == Align::Left ? x : align == Align::Right ? x + w - drawn : x + (w - drawn) * 0.5f;
            const float mid = y + h * 0.5f;
            s_texts.push_back(LoggedText{ text, x, y, w, h, natural, em, container, ix, drawn, mid - em * 0.42f, em * 0.84f });
        }
        // Canvas px to design px: x = (cx + Left) * Scale (Design::Sx's inverse).
        const float dx = (x + DS::Left) * DS::Scale, dw = w * DS::Scale, mid = (y + h * 0.5f) * DS::Scale;
        const DS::Align a = align == Align::Left ? DS::Align::Left : align == Align::Right ? DS::Align::Right : DS::Align::Center;
        const float at = a == DS::Align::Left ? dx : a == DS::Align::Right ? dx + dw : dx + dw * 0.5f;
        DS::DrawText(canvas, text, at, mid, style, DS::Anchor::Caps, a, dw);
        return std::min(natural, w);
    }

    std::vector<std::string> WrapLines(const std::string &text, float w, const TextStyle &style, int maxLines)
    {
        std::vector<std::string> lines;
        std::string line;
        size_t i = 0;
        bool glued = false;   // the word goes on without a space: the line broke between CJK characters
        while (i <= text.size())
        {
            size_t j = text.find(' ', i);
            if (j == std::string::npos) j = text.size();
            const size_t k = UI::LineBreak::NextBreak(text, i, j);   // j but in Chinese, Japanese, Korean
            const std::string word = text.substr(i, k - i);
            const std::string tryLine = line.empty() ? word : line + (glued ? "" : " ") + word;
            if (!line.empty() && TextW(tryLine, style) > w)
            {
                lines.push_back(line);
                line = word;
            }
            else
                line = tryLine;
            glued = k < j;
            i = glued ? k : j + 1;
        }
        if (!line.empty()) lines.push_back(line);
        if (maxLines > 0 && (int)lines.size() > maxLines)
        {
            // Keep what fits; the last line ends in an ellipsis that fits too.
            lines.resize(maxLines);
            std::string &last = lines.back();
            while (!last.empty() && TextW(last + "\u2026", style) > w)
            {
                const size_t sp = UI::LineBreak::LastBreak(last);   // a space, or between CJK characters
                last = sp == std::string::npos ? std::string() : last.substr(0, sp);
            }
            last += "\u2026";
        }
        return lines;
    }

    int TextBlock(Canvas &canvas, const std::string &text, float x, float y, float w, float step, const TextStyle &style,
                  int maxLines)
    {
        const std::vector<std::string> lines = WrapLines(text, w, style, maxLines);
        for (size_t i = 0; i < lines.size(); i++)
            Text(canvas, lines[i], x, y + step * i, w, step, style, Align::Left);
        return (int)lines.size();
    }

    // The mockup's barP (D rows): a slanted left end, a pointed right end.
    static Poly BarPoly(const Rect &r)
    {
        const float x = (float)r.x, y = (float)r.y, w = (float)r.w, h = (float)r.h;
        Poly p;
        p.Add(x + h * 0.38f, y); p.Add(x + w - h * 0.3f, y); p.Add(x + w, y + h / 2);
        p.Add(x + w - h * 0.3f, y + h); p.Add(x, y + h);
        return p;
    }

    // E's tHex: a pointed left end, a round right end (as a polygon: the arc in 10 steps).
    static Poly CapsulePoly(const Rect &r)
    {
        const float x = (float)r.x, y = (float)r.y, w = (float)r.w, h = (float)r.h, rad = h * 0.5f;
        Poly p;
        p.Add(x + h * 0.3f, y);
        const float cx = x + w - rad, cy = y + rad;
        for (int i = 0; i <= 10; i++)
        {
            const float a = -1.5707963f + 3.1415927f * i / 10;
            p.Add(cx + rad * std::cos(a), cy + rad * std::sin(a));
        }
        p.Add(x + h * 0.3f, y + h);
        p.Add(x, y + h / 2);
        return p;
    }

    void Header(Canvas &canvas, Look look, const std::string &title, const std::string &tag)
    {
        const s32 x = MX(48), y = MY(48);
        if (look == Look::D)
        {
            const s32 right = HeaderTab(canvas, x, y, title, Mode::None);
            if (!tag.empty()) StatusChip(canvas, right + MX(28), y + MY(20), tag, ChipFill);
            return;
        }
        // E: a white pill with a teal dot, the tag in slate beside the title.
        const s32 h = MY(60);
        TextStyle ts = TxHeader(Navy);
        ts.colour = Rgb(0x14, 0x10, 0x30); ts.outline = Design::Outline::None; ts.size = 32.f;
        const TextStyle gs = TxCrumb(Rgb(0x4A, 0x6A, 0x8A));
        const float titleW = TextW(title, ts), tagW = tag.empty() ? 0.f : TextW(tag, gs);
        const s32 pillW = MX(16) + MX(26) + MX(14) + (s32)std::ceil(titleW) + (tag.empty() ? 0 : MX(16) + (s32)std::ceil(tagW)) + MX(30);
        const Rect r{ x, y + MY(6), pillW, h };
        canvas.Shadow(r, h / 2);
        canvas.FillRoundRect(Rect{ r.x - 1, r.y - 1, r.w + 2, r.h + 2 }, (h + 2) / 2, Navy);
        canvas.FillRoundRect(r, h / 2, Rgb(0xFF, 0xFF, 0xFF));
        canvas.FillRoundRect(Rect{ r.x + MX(16), r.y + (h - MY(26)) / 2, MX(26), MY(26) }, MX(13), NavyE.mid);
        const float tx = (float)(r.x + MX(16) + MX(26) + MX(14));
        const int id = LogBox((float)r.x, (float)r.y, (float)r.w, (float)r.h, "header");
        Text(canvas, title, tx, (float)r.y, titleW, (float)h, ts, Align::Left, id);
        if (!tag.empty()) Text(canvas, tag, tx + titleW + MX(16), (float)r.y, tagW, (float)h, gs, Align::Left, id);
    }

    s32 TabWidth(Look look, const std::string &label)
    {
        // Each tab as wide as its label (approved layout: nothing squeezed).
        return (s32)std::ceil(TextW(label, TxTab(true))) + (look == Look::E ? MX(60) : MX(80));
    }

    void Tab(Canvas &canvas, Look look, s32 x, s32 y, const std::string &label, bool on)
    {
        const s32 w = TabWidth(look, label), h = MY(64);
        if (look == Look::D)
        {
            const Poly p = HexPoly((float)x, (float)(y - (on ? 1 : 0)), (float)w, (float)h);
            if (on) Fill(canvas, Offset(p, 2.6f), Rgb(0xFF, 0xFF, 0xFF));
            Shape(canvas, p, NavyS, 1.2f, 0.14f, false);
            const int id = LogBox((float)x, (float)(y - (on ? 1 : 0)), (float)w, (float)h, "tab");
            Text(canvas, label, (float)x + h * 0.3f, (float)(y - (on ? 1 : 0)), (float)w - h * 0.6f, (float)h, TxTab(on), Align::Center, id);
            return;
        }
        const Rect r{ x, y - (on ? 1 : 0), w, MY(60) };
        canvas.FillRoundRect(Rect{ r.x - 1, r.y - 1, r.w + 2, r.h + 2 }, (r.h + 2) / 2, Navy);
        if (on) canvas.FillRoundRect(r, r.h / 2, Rgb(0xFF, 0xFF, 0xFF));
        else canvas.Gradient(r, r.h / 2, Rgb(0x1E, 0x8F, 0xAE), Rgb(0x17, 0x7C, 0x9B), Rgb(0x0F, 0x6A, 0x88));
        TextStyle s = TxTab(on);
        if (on) { s.colour = Rgb(0x14, 0x10, 0x30); s.outline = Design::Outline::None; }
        else s.colour = Rgb(0xE8, 0xFF, 0xF8);
        const int id = LogBox((float)r.x, (float)r.y, (float)r.w, (float)r.h, "tab");
        Text(canvas, label, (float)r.x + r.h * 0.4f, (float)r.y, (float)r.w - r.h * 0.8f, (float)r.h, s, Align::Center, id);
    }

    void RowPlate(Canvas &canvas, Look look, const Rect &r, bool selected, bool game)
    {
        const Poly p = look == Look::E ? CapsulePoly(r) : BarPoly(r);
        if (selected) Fill(canvas, Offset(p, 2.4f), Rgb(0xFF, 0xFF, 0xFF));
        const Stops &st = selected ? GoldS : game ? (look == Look::E ? GameE : GameD) : (look == Look::E ? NavyE : NavyS);
        Shape(canvas, p, st, 1.0f, 0.14f, false);
    }

    void ValueBox(Canvas &canvas, Look look, const Rect &r, const std::string &value, bool left, bool right, bool selected)
    {
        (void)look;
        const Color fill = selected ? Rgb(0xFF, 0xFF, 0xFF, 0x8C) : Rgb(0x04, 0x0C, 0x28, 0x73);
        canvas.FillRoundRect(r, r.h / 2, fill);
        canvas.StrokeRoundRect(r, r.h / 2, selected ? Rgb(0x0B, 0x15, 0x30, 0x59) : Rgb(0xFF, 0xFF, 0xFF, 0x1F), 1);
        const Color ink = selected ? DarkInk : Ink;
        const float cy = r.y + r.h * 0.5f, a = r.h * 0.22f;
        if (left) canvas.FillTriangle(r.x + MX(14), cy, r.x + MX(14) + a * 1.2f, cy - a, r.x + MX(14) + a * 1.2f, cy + a, ink);
        if (right) canvas.FillTriangle(r.Right() - MX(14), cy, r.Right() - MX(14) - a * 1.2f, cy - a, r.Right() - MX(14) - a * 1.2f, cy + a, ink);
        TextStyle s = TxValue(selected);
        if (selected) s.colour = DarkInk;
        const int id = LogBox((float)r.x, (float)r.y, (float)r.w, (float)r.h, "value");
        Text(canvas, value, (float)(r.x + MX(40)), (float)r.y, (float)(r.w - MX(80)), (float)r.h, s, Align::Center, id);
    }

    void Heading(Canvas &canvas, Look look, s32 x, s32 y, s32 w, const std::string &text)
    {
        // The crumb style: S 20 capitals; (x, y) the top of its line.
        Text(canvas, text, (float)x, (float)y, (float)w, 20.f / Design::Scale + 1.f, TxCrumb(HeadingInk(look)), Align::Left);
    }

    void HelpCard(Canvas &canvas, Look look, const Rect &r)
    {
        if (look == Look::D)
        {
            Card(canvas, r, Mode::None);   // the closed cut card (StyleD::Card): inside the safe area
            return;
        }
        // E: a round teal card. The mockup's wavy top edge is drawn as a round corner (TODO(device):
        // compare with the E stills; the wave is decoration only).
        canvas.Shadow(r, MX(22));
        canvas.FillRoundRect(Rect{ r.x - 1, r.y - 1, r.w + 2, r.h + 2 }, MX(22) + 1, Navy);
        canvas.Gradient(r, MX(22), BlueE.top, BlueE.mid, BlueE.bottom);
    }

    s32 BadgeWidth(const std::string &text, s32 h)
    {
        (void)h;
        // BUILD-SPEC §5 badge: S 17 text, 13 px padding each side.
        return (s32)std::ceil(TextW(text, TxBadge(Ink)) + 26.f / Design::Scale);
    }

    s32 DrawBadge(Canvas &canvas, s32 x, s32 y, s32 h, Badge badge, const std::string &text)
    {
        // The mockup's .bd pills (BUILD-SPEC §5): one look in both styles, a 3 px ink ring.
        Color bg = Rgb(0x5A, 0x6A, 0x8E), ink = Ink;
        switch (badge)
        {
        case Badge::Experimental: bg = Rgb(0xFF, 0x8A, 0x1E); ink = Navy; break;
        case Badge::New: bg = Rgb(0xEE, 0x22, 0x11); break;
        case Badge::Next: bg = Rgb(0x5A, 0x6A, 0x8E); break;
        case Badge::Restart: bg = Rgb(0xB0, 0x22, 0x34); break;
        case Badge::Game: bg = Rgb(0x3E, 0x4C, 0x74); break;
        case Badge::Live: bg = Rgb(0x38, 0xD0, 0x58); ink = Navy; break;
        }
        const s32 w = BadgeWidth(text, h);
        const Rect r{ x, y, w, h };
        canvas.FillRoundRect(Rect{ x - 1, y - 1, w + 2, h + 2 }, (h + 2) / 2, Navy);
        canvas.FillRoundRect(r, h / 2, bg);
        const int id = LogBox((float)x, (float)y, (float)w, (float)h, "badge");
        Text(canvas, text, (float)x, (float)y, (float)w, (float)h, TxBadge(ink), Align::Center, id);
        return w;
    }

    void Choice(Canvas &canvas, Look look, const Rect &r, const std::string &text, bool ticked)
    {
        canvas.FillRoundRect(r, look == Look::E ? r.h / 2 : MX(10), look == Look::E ? Rgb(0x04, 0x28, 0x3C, 0x80) : Rgb(0x08, 0x18, 0x46, 0x6B));
        TextStyle s = TxValue(false);
        s.size = 23.f; s.outline = Design::Outline::None;
        const int id = LogBox((float)r.x, (float)r.y, (float)r.w, (float)r.h, "choice");
        if (!text.empty()) Text(canvas, text, (float)(r.x + MX(22)), (float)r.y, (float)(r.w - MX(80)), (float)r.h, s, Align::Left, id);
        if (ticked)
        {
            const float cx = r.Right() - MX(34), cy = r.y + r.h * 0.5f, rad = std::min(r.h * 0.32f, (float)MX(14));
            canvas.FillRoundRect(Rect{ (s32)(cx - rad), (s32)(cy - rad), (s32)(2 * rad), (s32)(2 * rad) }, (s32)rad, OkGreen);
            canvas.Line(cx - rad * 0.45f, cy, cx - rad * 0.1f, cy + rad * 0.35f, 1.2f, Ink);
            canvas.Line(cx - rad * 0.1f, cy + rad * 0.35f, cx + rad * 0.5f, cy - rad * 0.35f, 1.2f, Ink);
        }
    }

    void InfoRow(Canvas &canvas, Look look, const Rect &r, const std::string &key, const std::string &value, bool tick)
    {
        canvas.FillRoundRect(r, look == Look::E ? r.h / 2 : MX(12), look == Look::E ? Rgb(0x04, 0x28, 0x3C, 0x80) : Rgb(0x08, 0x18, 0x46, 0x6B));
        const TextStyle ks = TxCrumb(HeadingInk(look));
        const s32 kw = std::max<s32>(MX(150), (s32)std::ceil(TextW(key, ks)) + MX(40));
        canvas.FillRoundRect(Rect{ r.x, r.y, kw, r.h }, look == Look::E ? r.h / 2 : MX(12), look == Look::E ? Rgb(0x04, 0x1E, 0x32, 0x8C) : Rgb(0x08, 0x14, 0x3C, 0x8C));
        const int id = LogBox((float)r.x, (float)r.y, (float)r.w, (float)r.h, "info");
        Text(canvas, key, (float)(r.x + MX(18)), (float)r.y, (float)(kw - MX(26)), (float)r.h, ks, Align::Left, id);
        TextStyle vs = TxValue(false);
        vs.outline = Design::Outline::None;
        const float tickW = tick ? r.h * 0.9f : 0.f;
        Text(canvas, value, (float)(r.x + kw + MX(18)), (float)r.y, (float)(r.w - kw - MX(26)) - tickW, (float)r.h, vs, Align::Left, id);
        if (tick)
        {
            // The value is the default: a green tick disc at the right end.
            const float rad = r.h * 0.3f, cx = r.x + r.w - r.h * 0.5f, cy = r.y + r.h * 0.5f;
            canvas.FillRoundRect(Rect{ (s32)(cx - rad), (s32)(cy - rad), (s32)(2 * rad), (s32)(2 * rad) }, (s32)rad, Rgb(0x38, 0xD0, 0x58));
            canvas.Line(cx - rad * 0.45f, cy, cx - rad * 0.1f, cy + rad * 0.35f, 1.2f, Navy);
            canvas.Line(cx - rad * 0.1f, cy + rad * 0.35f, cx + rad * 0.5f, cy - rad * 0.35f, 1.2f, Navy);
        }
    }

    void Tile(Canvas &canvas, Look look, const Rect &r, const std::string &title, const std::string &sub,
              const std::string &combo, bool selected, int icon)
    {
        if (look == Look::D)
        {
            const Poly p = CutPoly(r, (float)MX(26));
            if (selected) Fill(canvas, Offset(p, 2.6f), Rgb(0xFF, 0xFF, 0xFF));
            Shape(canvas, p, selected ? GoldS : Blue, 1.4f, 0.08f, !selected);
        }
        else
        {
            canvas.FillRoundRect(Rect{ r.x - 1, r.y - 1, r.w + 2, r.h + 2 }, MX(22) + 1, selected ? Rgb(0xFF, 0xFF, 0xFF) : Navy);
            if (selected) canvas.Gradient(r, MX(22), GoldS.top, GoldS.mid, GoldS.bottom);
            else canvas.Gradient(r, MX(22), BlueE.top, BlueE.mid, BlueE.bottom);
        }
        // The medallion: a white disc with the tile's icon (E: in the teal), the text beside it.
        const float mr = r.h * 0.26f, mx = r.x + MX(24) + mr, my = r.y + r.h * 0.5f;
        Disc(canvas, mx, my, mr + 1.f, mr + 1.f, Navy);
        Disc(canvas, mx, my, mr, mr, Rgb(0xF4, 0xF8, 0xFF));
        QuickIcon(canvas, icon, mx, my, mr * 0.62f, look == Look::E ? NavyE.bottom : Rgb(0x2A, 0x52, 0xC8));
        const float tx = mx + mr + MX(20), tw = r.Right() - MX(16) - tx;
        const int id = LogBox((float)r.x, (float)r.y, (float)r.w, (float)r.h, "tile");
        const float nameH = 32.f / Design::Scale + 2.f, subH = 22.f / Design::Scale + 2.f, comboH = (float)MY(30);
        const float block = nameH + MY(8) + subH + (combo.empty() ? 0.f : MY(12) + comboH);
        float y = r.y + (r.h - block) * 0.5f;
        // A name or line too long for the tile steps its size down (never squeezed).
        auto fit = [&](TextStyle st, const std::string &t, float minSize) {
            const float w = TextW(t, st);
            if (w > tw) st.size = std::max(minSize, st.size * tw / w);
            return st;
        };
        Text(canvas, title, tx, y, tw, nameH, fit(TxTileName(selected), title, 26.f), Align::Left, id);
        y += nameH + MY(8);
        Text(canvas, sub, tx, y, tw, subH, fit(TxTileText(selected), sub, 18.f), Align::Left, id);
        y += subH + MY(12);
        if (!combo.empty()) ComboBadge(canvas, tx, y, combo);
    }

    void ScrollBar(Canvas &canvas, const Rect &track, int first, int shown, int total)
    {
        if (total <= shown || total <= 0) return;
        canvas.FillRoundRect(track, track.w / 2, Rgb(0, 0, 0, 0x40));
        const s32 y = track.y + track.h * first / total, h = std::max<s32>(track.w, track.h * shown / total);
        canvas.FillRoundRect(Rect{ track.x, y, track.w, h }, track.w / 2, Rgb(0xFF, 0xFF, 0xFF, 0xCC));
    }

    // --- Style D "Edge Bloom". BUILD-SPEC.md (the design files) numbers are
    // 1920 x 1080 mockup pixels; K() turns a length into canvas pixels. Flowers are our own drawings
    // (mockup/flora.js), flattened to filled paths: one host element per petal. ---

    // Edge Bloom draws on the whole 16:9 picture (OpWide) at the mockups' own uniform scale,
    // 4.5 mockup px per canvas px, as UI/Design's screens do; before, 1920 px squeezed into the 400 px
    // canvas made every circle an oval and every text box 6 % narrower than its text.
    static constexpr float KX = 1.f / Design::Scale, KY = 1.f / Design::Scale, KR = 1.f / Design::Scale;
    static float Clamp01(float v) { return v < 0 ? 0 : v > 1 ? 1 : v; }
    static float OutCubic(float p) { p = 1 - Clamp01(p); return 1 - p * p * p; }
    static float OutQuint(float p) { p = 1 - Clamp01(p); return 1 - p * p * p * p * p; }
    static float OutBack(float p, float s) { p = Clamp01(p) - 1; return 1 + (s + 1) * p * p * p + s * p * p; }

    // A free-size path (Poly holds 24 points; petals need ~33).
    struct Path
    {
        std::vector<float> xy;
        void Add(float x, float y) { xy.push_back(x); xy.push_back(y); }
        int N(void) const { return (int)xy.size() / 2; }
    };

    static void FillP(Canvas &canvas, const Path &p, Color c)
    {
        if (p.N() >= 3 && c.a) canvas.FillPath(p.xy.data(), p.N(), c);
    }

    float WX(float x) { return x / Design::Scale - Design::Left; }
    float WY(float y) { return y / Design::Scale; }

    // A thick polyline (round-ish joins from overlapping segments).
    static void Stroke(Canvas &canvas, const float *xy, int n, float width, Color c)
    {
        for (int i = 0; i + 1 < n; i++) canvas.Line(xy[2 * i], xy[2 * i + 1], xy[2 * i + 2], xy[2 * i + 3], width, c);
    }

    void QuickIcon(Canvas &canvas, int icon, float cx, float cy, float s, Color c)
    {
        // Our own simple pictograms, s = half the icon's size: save, PC box, camera, reset,
        // bottom screen, settings file (pro2 inventory / stars-01-quick).
        const Color paper = Rgb(0xF4, 0xF8, 0xFF);
        const float t = std::max(1.0f, s * 0.22f);
        switch (icon)
        {
        case 0:   // a floppy disc
        {
            canvas.FillRoundRect(Rect{ (s32)(cx - s), (s32)(cy - s), (s32)(2 * s), (s32)(2 * s) }, (s32)(s * 0.25f), c);
            canvas.FillRect(Rect{ (s32)(cx - s * 0.5f), (s32)(cy - s), (s32)(s * 1.0f), (s32)(s * 0.7f) }, paper);
            canvas.FillRect(Rect{ (s32)(cx + s * 0.1f), (s32)(cy - s * 0.85f), (s32)(s * 0.25f), (s32)(s * 0.45f) }, c);
            canvas.FillRoundRect(Rect{ (s32)(cx - s * 0.62f), (s32)(cy + s * 0.05f), (s32)(s * 1.24f), (s32)(s * 0.8f) }, 1, paper);
            break;
        }
        case 1:   // a PC box: a tray with a lid band
        {
            canvas.FillRoundRect(Rect{ (s32)(cx - s), (s32)(cy - s * 0.8f), (s32)(2 * s), (s32)(1.6f * s) }, (s32)(s * 0.2f), c);
            canvas.FillRect(Rect{ (s32)(cx - s * 0.75f), (s32)(cy - s * 0.45f), (s32)(1.5f * s), (s32)(s * 0.4f) }, paper);
            canvas.FillRect(Rect{ (s32)(cx - s * 0.3f), (s32)(cy + s * 0.2f), (s32)(0.6f * s), (s32)(t) }, paper);
            break;
        }
        case 2:   // a camera
        {
            canvas.FillRoundRect(Rect{ (s32)(cx - s), (s32)(cy - s * 0.6f), (s32)(2 * s), (s32)(1.45f * s) }, (s32)(s * 0.25f), c);
            canvas.FillRoundRect(Rect{ (s32)(cx - s * 0.4f), (s32)(cy - s * 0.85f), (s32)(0.8f * s), (s32)(0.4f * s) }, 1, c);
            Disc(canvas, cx, cy + s * 0.12f, s * 0.48f, s * 0.48f, paper);
            Disc(canvas, cx, cy + s * 0.12f, s * 0.28f, s * 0.28f, c);
            break;
        }
        case 3:   // reset: a circular arrow
        {
            float xy[2 * 15];
            for (int i = 0; i < 15; i++)
            {
                const float a = (-60.f + 300.f * i / 14) * 3.14159265f / 180.f;
                xy[2 * i] = cx + std::cos(a) * s * 0.8f;
                xy[2 * i + 1] = cy + std::sin(a) * s * 0.8f;
            }
            Stroke(canvas, xy, 15, t * 1.3f, c);
            const float ax = xy[0], ay = xy[1];
            canvas.FillTriangle(ax - s * 0.45f, ay - s * 0.05f, ax + s * 0.4f, ay - s * 0.35f, ax + s * 0.15f, ay + s * 0.5f, c);
            break;
        }
        case 4:   // the bottom screen: two stacked screens
        {
            canvas.FillRoundRect(Rect{ (s32)(cx - s), (s32)(cy - s), (s32)(2 * s), (s32)(0.85f * s) }, (s32)(s * 0.15f), c);
            canvas.FillRoundRect(Rect{ (s32)(cx - s * 0.75f), (s32)(cy + s * 0.15f), (s32)(1.5f * s), (s32)(0.85f * s) }, (s32)(s * 0.15f), c);
            canvas.FillRect(Rect{ (s32)(cx - s * 0.75f), (s32)(cy - s * 0.78f), (s32)(1.5f * s), (s32)(0.42f * s) }, paper);
            canvas.FillRect(Rect{ (s32)(cx - s * 0.52f), (s32)(cy + s * 0.37f), (s32)(1.04f * s), (s32)(0.42f * s) }, paper);
            break;
        }
        default:  // a settings file: a page with a folded corner and lines
        {
            Path p;
            p.Add(cx - s * 0.75f, cy - s); p.Add(cx + s * 0.3f, cy - s); p.Add(cx + s * 0.75f, cy - s * 0.55f);
            p.Add(cx + s * 0.75f, cy + s); p.Add(cx - s * 0.75f, cy + s);
            FillP(canvas, p, c);
            for (int i = 0; i < 3; i++)
                canvas.FillRect(Rect{ (s32)(cx - s * 0.45f), (s32)(cy - s * 0.2f + i * s * 0.38f), (s32)(0.9f * s), (s32)t }, paper);
            break;
        }
        }
    }

    float ComboBadgeWidth(const std::string &combo)
    {
        TextStyle s = TxBadge(Ink);
        s.size = 18.f;
        return TextW(combo, s) + 26.f * KX;
    }

    void ComboBadge(Canvas &canvas, float x, float y, const std::string &combo)
    {
        // The key combo badge: #14182B, S 18, h 30, r 15, a 3 px ink ring.
        TextStyle s = TxBadge(Ink);
        s.size = 18.f;
        const float w = ComboBadgeWidth(combo), h = 30 * KY;
        const Rect r{ (s32)x, (s32)y, (s32)std::ceil(w), (s32)std::lround(h) };
        canvas.FillRoundRect(Rect{ r.x - 1, r.y - 1, r.w + 2, r.h + 2 }, r.h / 2 + 1, Navy);
        canvas.FillRoundRect(r, r.h / 2, ChipFill);
        const int id = LogBox((float)r.x, (float)r.y, (float)r.w, (float)r.h, "combo");
        Text(canvas, combo, (float)r.x, (float)r.y, (float)r.w, (float)r.h, s, Align::Center, id);
    }

    float ButtonW(Button b, float h)
    {
        const char *name = T::ButtonName(b, GetSettings().glyphs);
        const bool face = (unsigned)b <= (unsigned)Button::Y;
        if (face || std::strlen(name) <= 1) return h;
        TextStyle s = TxBadge(Navy);
        s.size = h * Design::Scale * 0.5f;
        return std::max(h, TextW(name, s) + h * 0.7f);
    }

    void ButtonGlyph(Canvas &canvas, float cx, float cy, float h, Button b)
    {
        // BTN: a white badge with a 3 px ink ring and the button's name in the menu's font
        // (PlayStation faces keep their drawn shapes).
        const GlyphFamily family = GetSettings().glyphs;
        const bool face = (unsigned)b <= (unsigned)Button::Y;
        if (family == GlyphFamily::PlayStation && face)
        {
            StyleD::ButtonBadge(canvas, (s32)std::lround(cx), (s32)std::lround(cy), (s32)std::lround(h), b);
            return;
        }
        const float w = ButtonW(b, h);
        const Rect r{ (s32)std::lround(cx - w * 0.5f), (s32)std::lround(cy - h * 0.5f), (s32)std::lround(w), (s32)std::lround(h) };
        canvas.FillRoundRect(Rect{ r.x - 1, r.y - 1, r.w + 2, r.h + 2 }, (r.h + 2) / 2, Navy);
        canvas.FillRoundRect(r, r.h / 2, Rgb(0xFF, 0xFF, 0xFF));
        TextStyle s = TxBadge(Navy);
        const char *name = T::ButtonName(b, family);
        s.size = h * Design::Scale * (std::strlen(name) <= 1 ? 0.62f : 0.5f);
        s.spacing = 0.f;
        const int id = LogBox((float)r.x, (float)r.y, (float)r.w, (float)r.h, "button");
        Text(canvas, name, (float)r.x, (float)r.y, (float)r.w, (float)r.h, s, Align::Center, id);
    }

    float FooterChipWidth(Button b, const std::string &label)
    {
        // kit .chip: 46 high, 8 px pad, the 32 px button, 10 px gap, S 22 text, 20 px pad.
        return (8 + 20 + 10) * KX + ButtonW(b, 32 * KY) + (label.empty() ? 0.f : TextW(label, TxChip()));
    }

    float FooterChip(Canvas &canvas, float x, float y, Button b, const std::string &label)
    {
        const float w = FooterChipWidth(b, label), h = 46 * KY;
        const Rect r{ (s32)std::lround(x), (s32)std::lround(y), (s32)std::lround(w), (s32)std::lround(h) };
        canvas.FillRoundRect(Rect{ r.x, r.y + 1, r.w, r.h }, r.h / 2, Rgb(0x08, 0x0C, 0x1E, 0x59));
        canvas.FillRoundRect(r, r.h / 2, ChipFill);
        canvas.StrokeRoundRect(r, r.h / 2, Rgb(0xFF, 0xFF, 0xFF, 0x29), 1);
        const float bw = ButtonW(b, 32 * KY);
        ButtonGlyph(canvas, r.x + 8 * KX + bw * 0.5f, r.y + r.h * 0.5f, 32 * KY, b);
        const int id = LogBox((float)r.x, (float)r.y, (float)r.w, (float)r.h, "chip");
        const float tx = r.x + 8 * KX + bw + 10 * KX;
        Text(canvas, label, tx, (float)r.y, r.Right() - 18 * KX - tx, (float)r.h, TxChip(), Align::Left, id);
        T::AddPromptHit(r, b);
        return w;
    }

    float HintChip(Canvas &canvas, float right, float y, const std::string &text)
    {
        // The touch hint: a hand, the text, right-aligned at `right`.
        const float h = 46 * KY, hand = 28 * KX, w = (18 + 12 + 22) * KX + hand + TextW(text, TxChip());
        const Rect r{ (s32)std::lround(right - w), (s32)std::lround(y), (s32)std::lround(w), (s32)std::lround(h) };
        canvas.FillRoundRect(r, r.h / 2, ChipFill);
        // A tap: a dot in a ring (a hand at this size read as the L button beside it).
        const float hx = r.x + 18 * KX + hand * 0.5f, hy = r.y + r.h * 0.5f;
        // Round rects, not Discs: they cost a few bytes of the HD slot instead of a polygon.
        auto dot = [&](float rad, Color c) {
            const s32 d = (s32)std::lround(rad * 2.f);
            canvas.FillRoundRect(Rect{ (s32)std::lround(hx - rad), (s32)std::lround(hy - rad), d, d }, d / 2, c);
        };
        dot(hand * 0.5f, Rgb(0xFF, 0xFF, 0xFF, 0x59));
        dot(hand * 0.24f, Rgb(0xFF, 0xFF, 0xFF));
        const int id = LogBox((float)r.x, (float)r.y, (float)r.w, (float)r.h, "hint");
        const float tx = r.x + (18 + 12) * KX + hand;
        Text(canvas, text, tx, (float)r.y, r.Right() - 20 * KX - tx, (float)r.h, TxChip(), Align::Left, id);
        return w;
    }

    // An SVG-style outline in the motif's own units: M x y, then C (6 numbers) or L (2 numbers) segments.
    struct Seg { char op; float v[6]; };
    static void Flatten(Path &out, const Seg *segs, int count, float sx, float sy, float deg, float cx, float cy, float ox = 0, float oy = 0)
    {
        const float a = deg * 3.14159265f / 180.f, ca = std::cos(a), sa = std::sin(a);
        auto put = [&](float x, float y) {
            x -= ox; y -= oy;
            out.Add(cx + (x * ca - y * sa) * sx, cy + (x * sa + y * ca) * sy);
        };
        float px = 0, py = 0;
        for (int i = 0; i < count; i++)
        {
            const Seg &s = segs[i];
            if (s.op == 'M' || s.op == 'L') { px = s.v[0]; py = s.v[1]; put(px, py); continue; }
            // Steps by on-screen size (a 32 KB layer slot holds the whole menu; 8 steps for every
            // petal made Edge Bloom need 40-64 KB): about one step per 2 px of control polygon, 2 to 8.
            const float len = (std::hypot(s.v[0] - px, s.v[1] - py) + std::hypot(s.v[2] - s.v[0], s.v[3] - s.v[1])
                               + std::hypot(s.v[4] - s.v[2], s.v[5] - s.v[3])) * std::max(std::fabs(sx), std::fabs(sy));
            const int steps = std::max(2, std::min(8, (int)std::ceil(len * 0.45f)));
            for (int k = 1; k <= steps; k++)
            {
                const float t = k / (float)steps, u = 1 - t;
                const float x = u * u * u * px + 3 * u * u * t * s.v[0] + 3 * u * t * t * s.v[2] + t * t * t * s.v[4];
                const float y = u * u * u * py + 3 * u * u * t * s.v[1] + 3 * u * t * t * s.v[3] + t * t * t * s.v[5];
                put(x, y);
            }
            px = s.v[4]; py = s.v[5];
        }
    }

    // FLORA.petal 'M0 10 C-7.5 4 -8.5 -4 0 -12 C8.5 -4 7.5 4 0 10Z' (22 long, centre y -1).
    static const Seg PetalSegs[] = { { 'M', { 0, 10 } }, { 'C', { -7.5f, 4, -8.5f, -4, 0, -12 } }, { 'C', { 8.5f, -4, 7.5f, 4, 0, 10 } } };
    // FLORA.HP (hibiscus petal) and FLORA.PP (plumeria petal), -100..100 box, base at the origin.
    static const Seg HibSegs[] = { { 'M', { 0, 0 } }, { 'C', { -20, -10, -50, -34, -52, -58 } }, { 'C', { -54, -76, -42, -90, -28, -90 } },
                                   { 'C', { -22, -97, -10, -99, -2, -94 } }, { 'C', { 8, -100, 24, -98, 32, -90 } },
                                   { 'C', { 48, -84, 55, -66, 48, -52 } }, { 'C', { 40, -32, 18, -10, 0, 0 } } };
    static const Seg PlumSegs[] = { { 'M', { 0, 0 } }, { 'C', { 6, -16, 26, -40, 30, -62 } }, { 'C', { 34, -84, 14, -98, -6, -92 } },
                                    { 'C', { -24, -86, -26, -62, -18, -44 } }, { 'C', { -12, -28, -6, -12, 0, 0 } } };

    void Disc(Canvas &canvas, float cx, float cy, float rx, float ry, Color c)
    {
        Path p;
        for (int i = 0; i < 16; i++)
        {
            const float a = i * 6.2831853f / 16;
            p.Add(cx + rx * std::cos(a), cy + ry * std::sin(a));
        }
        FillP(canvas, p, c);
    }

    Color CategoryColor(int tab)
    {
        static constexpr Color c[6] = { Rgb(0xFF, 0xC2, 0x1E), Rgb(0x3C, 0xD0, 0xEA), Rgb(0xFF, 0x5A, 0x4E),
                                        Rgb(0x52, 0xD4, 0x7E), Rgb(0xFF, 0x9A, 0x2E), Rgb(0xB0, 0x7C, 0xFF) };
        return c[tab >= 0 && tab < 6 ? tab : 1];
    }

    static constexpr Color PetalPink = Rgb(0xFF, 0x4F, 0x86);
    static constexpr Color OnGold = Rgb(0x3A, 0x24, 0x00);

    void Petal(Canvas &canvas, float cx, float cy, float len, float deg, Color fill, bool ink)
    {
        const float s = len / 22.f;
        if (ink)
        {
            Path rim;
            Flatten(rim, PetalSegs, 3, s * 1.22f, s * 1.22f, deg, cx, cy, 0, -1);
            FillP(canvas, rim, Navy);
        }
        Path p;
        Flatten(p, PetalSegs, 3, s, s, deg, cx, cy, 0, -1);
        FillP(canvas, p, fill);
    }

    // The flowers' radial gradients as three nested layers (outer, middle, throat).
    static void FlowerPetal(Canvas &canvas, Flower kind, float cx, float cy, float unit, float deg, float scale, const Color *c, bool ink)
    {
        const Seg *segs = kind == Flower::Hibiscus ? HibSegs : PlumSegs;
        const int n = kind == Flower::Hibiscus ? 7 : 5;
        const float u = unit * scale;
        if (ink)
        {
            Path rim;
            Flatten(rim, segs, n, u * 1.1f, u * 1.1f, deg, cx, cy, 0, -4);
            FillP(canvas, rim, Navy);
        }
        const float layer[3] = { 1.f, 0.62f, 0.3f };
        const Color col[3] = { c[3], c[2], c[1] };
        for (int k = 0; k < 3; k++)
        {
            Path p;
            Flatten(p, segs, n, u * layer[k], u * layer[k], deg, cx, cy);
            FillP(canvas, p, col[k]);
        }
    }

    static void BloomIn(Canvas &canvas, Flower kind, float cx, float cy, float r, float open, float deg, const Color *c, bool ink)
    {
        if (open <= 0.001f) return;
        const float unit = r / 100.f;
        static const float rot[5] = { 0, 72, 144, 216, 288 };
        for (int i = 0; i < 5; i++)
        {
            const float pi = Clamp01(open * 1.3f - i * 0.06f);
            const float a = deg + rot[i] + (kind == Flower::Hibiscus ? 8.f : 0.f) + (1 - pi) * -70.f;
            FlowerPetal(canvas, kind, cx, cy, unit, a, 0.25f + 0.75f * OutBack(pi, 1.2f), c, ink);
        }
        Disc(canvas, cx, cy, unit * (kind == Flower::Hibiscus ? 15 : 9), unit * (kind == Flower::Hibiscus ? 15 : 9), c[0]);
        if (kind == Flower::Hibiscus)
        {
            // The stamen column, once the flower is more than half open.
            const float col = Clamp01((open - 0.55f) / 0.45f);
            if (col <= 0) return;
            const float a = deg * 3.14159265f / 180.f, ca = std::cos(a), sa = std::sin(a), s = unit * (0.6f + 0.4f * col);
            auto at = [&](float x, float y, float &ox, float &oy) { ox = cx + (x * ca - y * sa) * s; oy = cy + (x * sa + y * ca) * s; };
            float x0, y0, x1, y1;
            at(0, 0, x0, y0); at(44, -70, x1, y1);
            canvas.Line(x0, y0, x1, y1, std::max(0.6f, 7 * s), Rgb(0xFF, 0xE9, 0xB0, (u8)(255 * col)));
            at(44, -66, x0, y0);
            Disc(canvas, x0, y0, 9 * s, 9 * s, Rgb(0xFF, 0xCF, 0x3A, (u8)(255 * col)));
            at(53, -78, x0, y0);
            Disc(canvas, x0, y0, 6 * s, 6 * s, Rgb(0xE3, 0x20, 0x4E, (u8)(255 * col)));
        }
    }

    static constexpr Color HibColors[4] = { Rgb(0x7E, 0x09, 0x34), Rgb(0xD4, 0x1A, 0x5C), Rgb(0xFF, 0x5C, 0x8E), Rgb(0xFF, 0xC6, 0xD6) };
    static constexpr Color PlumColors[4] = { Rgb(0xFF, 0xB8, 0x1E), Rgb(0xFF, 0xE0, 0x8A), Rgb(0xFF, 0xF6, 0xE4), Rgb(0xFF, 0xFF, 0xFF) };
    static constexpr Color KnobOff[4] = { Rgb(0x8A, 0x94, 0xA8), Rgb(0xB4, 0xBC, 0xCC), Rgb(0xD8, 0xDE, 0xE8), Rgb(0xF0, 0xF2, 0xF6) };

    void Bloom(Canvas &canvas, Flower kind, float cx, float cy, float r, float open, float deg)
    {
        BloomIn(canvas, kind, cx, cy, r, open, deg, kind == Flower::Hibiscus ? HibColors : PlumColors, true);
    }

    // The watermark flower: five petal silhouettes in one colour (the mockup's line art, kept to one
    // path per petal for the host).
    static void Silhouette(Canvas &canvas, Flower kind, float cx, float cy, float r, float deg, Color c)
    {
        const Seg *segs = kind == Flower::Hibiscus ? HibSegs : PlumSegs;
        const int n = kind == Flower::Hibiscus ? 7 : 5;
        for (int i = 0; i < 5; i++)
        {
            Path p;
            Flatten(p, segs, n, r / 100.f, r / 100.f, deg + i * 72.f, cx, cy);
            FillP(canvas, p, c);
        }
    }

    void FlowerPattern(Canvas &canvas, const Rect &r, Flower kind, u8 alpha, int seed)
    {
        // FLORA.pattern: a 300 px grid, every other row shifted half a step, jittered from a hash.
        const Color c = Rgb(0xFF, 0xFF, 0xFF, alpha);
        // 360, not FLORA's 300: about 30 % fewer flowers, so the menu fits its 32 KB layer slot.
        const float W = r.w / KX, H = r.h / KY, step = 360;
        int row = 0;
        for (float y = 90; y < H + 60; y += step * 0.62f, row++)
            for (float x = (row % 2 ? step / 2 : 0) + 70; x < W + 60; x += step)
            {
                const float h = std::sin((x * 12.9898f + y * 78.233f + seed) * 0.01f) * 43758.5453f, j = h - std::floor(h);
                const float fx = r.x + (x + (j - 0.5f) * 60) * KX, fy = r.y + (y + (j - 0.5f) * 40) * KY;
                if (fx > r.Right() + 4 || fy > r.Bottom() + 4) continue;
                Silhouette(canvas, kind, fx, fy, (0.2f + j * 0.12f) * 100 * KR, j * 360, c);
            }
    }

    static constexpr Stops OptionsHead = { Rgb(0xF4, 0x66, 0xC6), Rgb(0xCE, 0x30, 0xA0), Rgb(0x8C, 0x16, 0x70) };
    static constexpr Stops StarsHead   = { Rgb(0xFF, 0xB6, 0x48), Rgb(0xFF, 0x7E, 0x1E), Rgb(0xC9, 0x50, 0x0A) };
    static constexpr Stops CardS  = { Rgb(0x1D, 0x31, 0x74), Rgb(0x15, 0x23, 0x5C), Rgb(0x0F, 0x1A, 0x45) };
    static constexpr Stops RowS   = { Rgb(0x26, 0x39, 0x7F), Rgb(0x1C, 0x2D, 0x6A), Rgb(0x13, 0x21, 0x52) };
    static constexpr Stops SlateS = { Rgb(0x33, 0x45, 0x6F), Rgb(0x28, 0x38, 0x5D), Rgb(0x1C, 0x28, 0x47) };

    void BloomHeader(Canvas &canvas, bool stars, const std::string &title, const std::string &crumb, float bloomOpen, s32 dy)
    {
        const Stops &st = stars ? StarsHead : OptionsHead;
        const Color ink = stars ? Rgb(0x6A, 0x26, 0x00) : Rgb(0x56, 0x0A, 0x40);
        const float x = WX(48), y = WY(48) + dy, w = 544 * KX, h = 72 * KY;
        const Poly p = HexPoly(x, y, w, h);
        HardDrop(canvas, p, 1.2f);
        Shape(canvas, p, st, 1.2f, 0.14f, false);
        // Watermark flower in the plate's right half (baked in the slice).
        Silhouette(canvas, stars ? Flower::Plumeria : Flower::Hibiscus, x + 380 * KX, y + h * 0.5f, 56 * KR, stars ? -10.f : 14.f, Rgb(0xFF, 0xFF, 0xFF, 0x1C));
        // Medallion: Ø 52 at plate + (28, 10); a gear (Options) or a star (Stars) in white.
        const float mx = x + 54 * KX, my = y + 36 * KY, mr = 26 * KR;
        Disc(canvas, mx, my + 7 * KY, mr + 1.2f, mr + 1.2f, Rgb(0x08, 0x0A, 0x1E, 0x5C));
        Disc(canvas, mx, my, mr + 1.2f, mr + 1.2f, Navy);
        Disc(canvas, mx, my, mr, mr, Rgb(0xFF, 0xFF, 0xFF));
        Path g;
        const int pts = stars ? 10 : 16;
        for (int i = 0; i < pts; i++)
        {
            const float a = -1.5707963f + i * 6.2831853f / pts;
            const float rad = stars ? (i % 2 ? mr * 0.34f : mr * 0.78f) : (i % 2 ? mr * 0.56f : mr * 0.74f);
            g.Add(mx + rad * std::cos(a), my + rad * std::sin(a));
        }
        if (stars) { Path c; c.Add(mx, my); for (int i = 0; i <= pts; i++) c.Add(g.xy[2 * (i % pts)], g.xy[2 * (i % pts) + 1]); FillP(canvas, c, st.mid); }
        else { FillP(canvas, g, st.mid); Disc(canvas, mx, my, mr * 0.26f, mr * 0.26f, Rgb(0xFF, 0xFF, 0xFF)); }
        // Title (S 36, header ink outline) and the crumb 22 px after it, both before the bloom.
        const float tx = x + 96 * KX, room = (452 - 96) * KX, gap = 22 * KX;
        TextStyle ts = TxHeader(ink);
        const TextStyle cs = TxCrumb(stars ? Rgb(0xFF, 0xF1, 0xDC, 0xEB) : Rgb(0xFF, 0xE8, 0xF6, 0xEB));
        const float cw = crumb.empty() ? 0.f : TextW(crumb, cs);
        float tw = TextW(title, ts);
        if (tw + (cw > 0 ? gap + cw : 0) > room)   // a long translation: the title steps down to 28
        {
            ts.size = std::max(28.f, ts.size * (room - (cw > 0 ? gap + cw : 0)) / tw);
            tw = TextW(title, ts);
        }
        const int id = LogBox(x, y, w, h, "header");
        Text(canvas, title, tx, y, std::min(tw, room), h, ts, Align::Left, id);
        if (cw > 0 && tw + gap + cw <= room + 0.5f)
            Text(canvas, crumb, tx + tw + gap, y + 2 * KY, cw, h, cs, Align::Left, id);
        // The bloom: box 116 at plate (466, -20), hibiscus turned +14°, plumeria -10°.
        Bloom(canvas, stars ? Flower::Plumeria : Flower::Hibiscus, x + 524 * KX, y + 38 * KY, 58 * KR, bloomOpen, stars ? -10.f : 14.f);
    }

    void BloomCard(Canvas &canvas, const Rect &r, Flower kind, Color bar, bool pattern)
    {
        const float c = 30 * KX;
        const Poly p = CutPoly(r, c);
        HardDrop(canvas, p, 1.4f);
        Shape(canvas, p, CardS, 1.4f, 0.05f, false);
        if (pattern)
        {
            canvas.SetClip(r);
            FlowerPattern(canvas, r, kind, 0x0B, 3);
            Silhouette(canvas, kind, r.x + 474 * KX, r.y + 820 * KY, 200 * KR, 20, Rgb(0x9F, 0xD8, 0xFF, 0x1A));
            canvas.ResetClip();
        }
        // Category bar along the top: M30 0 H544 V10 H20Z (scaled to the card's width).
        const float k = r.w / (544 * KX);
        Poly b;
        b.Add(r.x + 30 * KX * k, (float)r.y); b.Add((float)r.Right(), (float)r.y);
        b.Add((float)r.Right(), r.y + 10 * KY); b.Add(r.x + 20 * KX * k, r.y + 10 * KY);
        Fill(canvas, b, bar);
    }

    void BloomDock(Canvas &canvas, const Rect &r, Flower kind, bool pattern)
    {
        const Poly p = DockPoly(r);
        HardDrop(canvas, p, 1.4f);
        Shape(canvas, p, Blue, 1.4f, 0.07f, true);
        if (!pattern) return;
        canvas.SetClip(Rect{ r.x, r.y, ScreenW - r.x, r.h });
        FlowerPattern(canvas, Rect{ r.x, r.y, ScreenW - r.x, r.h }, kind, 0x0E, 1);
        Silhouette(canvas, kind, r.x + (1280 - 150) * KX, r.y + (984 - 120) * KY, 260 * KR, -14, Rgb(0xBF, 0xE8, 0xFF, 0x21));
        canvas.ResetClip();
    }

    void BloomTab(Canvas &canvas, float rx, float ry, float rw, float rh, const std::string &label, Color cat, bool on, float size)
    {
        const float x = rx, y = ry - (on ? 3 * KY : 0), w = rw, h = rh;
        const Poly p = HexPoly(x, y, w, h);
        if (on) Fill(canvas, Offset(p, 2.6f), Rgb(0xFF, 0xFF, 0xFF));
        // Unselected tabs at opacity .62 over the dark backdrop: the stops mixed toward it.
        const Color back = Rgb(0x08, 0x0E, 0x28);
        const Stops st = on ? NavyS : Stops{ Mix(NavyS.top, back, 0.38f), Mix(NavyS.mid, back, 0.38f), Mix(NavyS.bottom, back, 0.38f) };
        Shape(canvas, p, st, 1.2f, on ? 0.14f : 0.08f, false);
        // The category bar along the bottom: M13.4 49 H(W-13.4) L(W-19.4) 58 H19.4Z.
        const float k = h / 58;
        Poly b;
        b.Add(x + 13.4f * k, y + 49 * k); b.Add(x + w - 13.4f * k, y + 49 * k); b.Add(x + w - 19.4f * k, y + h); b.Add(x + 19.4f * k, y + h);
        Fill(canvas, b, on ? cat : Mix(cat, back, 0.45f));
        // Label: centred between the hex points, 2 px above the middle (clear of the bar).
        TextStyle s = TxTab(on);
        s.size = size;
        const int id = LogBox(x, y, w, h, "tab");
        Text(canvas, label, x + 0.3f * h, y - 2 * KY, w - 0.6f * h, 49 * k, s, Align::Center, id);
    }

    // The selected row's outline: the corner cuts become concave scoops (quarter circles round the
    // top-left and bottom-right corners). `d` grows it (ink rim, halo). Vertex 0 is the centre and the
    // first edge point repeats at the end, so the fan triangulation (FillPath) fills it correctly.
    static Path ScoopPath(float x, float y, float w, float h, float c, float d)
    {
        Path p;
        p.Add(x + w * 0.5f, y + h * 0.5f);
        const float rad = std::max(0.f, c - d);
        p.Add(x - d, y + rad);
        for (int i = 0; i <= 6; i++)   // round the top-left corner (x, y)
        {
            const float a = 1.5707963f * i / 6;
            p.Add(x + rad * std::sin(a), y + rad * std::cos(a));
        }
        p.Add(x + rad, y - d);
        p.Add(x + w + d, y - d);
        p.Add(x + w + d, y + h - rad);
        for (int i = 0; i <= 6; i++)   // round the bottom-right corner (x + w, y + h)
        {
            const float a = 1.5707963f * i / 6;
            p.Add(x + w - rad * std::sin(a), y + h - rad * std::cos(a));
        }
        p.Add(x + w - rad, y + h + d);
        p.Add(x - d, y + h + d);
        p.Add(x - d, y + rad);
        return p;
    }

    static void GoldScoop(Canvas &canvas, float x, float y, float w, float h, float c, float rim)
    {
        Path drop = ScoopPath(x, y, w, h, c, rim);
        for (size_t i = 1; i < drop.xy.size(); i += 2) drop.xy[i] += 7.f * ScreenH / 1080;
        FillP(canvas, drop, Rgb(0x08, 0x0A, 0x1E, 0x5C));
        FillP(canvas, ScoopPath(x, y, w, h, c, rim + 14 * KX * 0.5f), Rgb(0xFF, 0xFF, 0xFF));   // halo (sw + 14)
        FillP(canvas, ScoopPath(x, y, w, h, c, rim), Navy);
        FillP(canvas, ScoopPath(x, y, w, h, c, 0), GoldS.mid);
        // The gold gradient (#FFE680 / #FFC21E / #E08A00) as soft bands, clear of both scoops: lighter
        // toward the top, deeper toward the bottom (one flat band read as a bar on the tall Quick tiles).
        const float edge[5] = { 0.f, 0.12f, 0.24f, 0.36f, 0.48f };
        for (int i = 0; i < 4; i++)
        {
            const s32 top = (s32)std::lround(y + h * edge[i]), bot = (s32)std::lround(y + h * edge[i + 1]);
            const float left = i == 0 ? x + c : x + std::max(0.f, c - (float)std::sqrt(std::max(0.f, c * c - (h * edge[i] - c) * (h * edge[i] - c))));
            canvas.FillRect(Rect{ (s32)std::ceil(left), top, (s32)(x + w - std::ceil(left)), bot - top }, Rgb(0xFF, 0xE6, 0x80, (u8)(0x90 - i * 0x22)));
        }
        for (int i = 0; i < 4; i++)
        {
            const s32 top = (s32)std::lround(y + h * (0.6f + 0.1f * i)), bot = (s32)std::lround(y + h * (0.7f + 0.1f * i));
            // Out to the bottom-right scoop (a notch of radius c round the corner), not a corner's width
            // short along the whole band: that left a lighter strip down the tile's right side.
            const float d = y + h - (float)bot;
            const float right = d >= c ? x + w : x + w - (float)std::sqrt(std::max(0.f, c * c - d * d));
            canvas.FillRect(Rect{ (s32)x, top, (s32)std::floor(right - x) - 1, bot - top }, Rgb(0xE0, 0x8A, 0x00, (u8)(0x1C + i * 0x18)));
        }
    }

    void BloomRow(Canvas &canvas, const Rect &r, Color cat, bool selected, bool game)
    {
        const float x = (float)r.x, y = (float)r.y, w = (float)r.w, h = (float)r.h, k = h / 64;
        if (selected)
        {
            GoldScoop(canvas, x, y, w, h, 28 * k, 1.0f);
            // A pink petal lying in the bottom-right scoop: FLORA.petal at (1135, 55), 135°, scale 1.05.
            Petal(canvas, x + w - 9 * k * KX / KY, y + 55 * k, 22 * 1.05f * k, 135, PetalPink, true);
            return;
        }
        const Poly p = CutPoly(r, 16 * k);
        HardDrop(canvas, p, 1.0f);
        Shape(canvas, p, game ? SlateS : RowS, 1.0f, 0.1f, false);
        // Category bar on the left: M0 64 L0 16 L16 0 H26 L10 64Z.
        Poly b;
        b.Add(x, y + h); b.Add(x, y + 16 * k); b.Add(x + 16 * k * KX / KY, y); b.Add(x + 26 * k * KX / KY, y); b.Add(x + 10 * k * KX / KY, y + h);
        Fill(canvas, b, cat);
    }

    void BloomPill(Canvas &canvas, const Rect &r, const std::string &value, bool left, bool right, bool gold)
    {
        const s32 rad = r.h / 2;
        canvas.FillRoundRect(Rect{ r.x - 1, r.y - 1, r.w + 2, r.h + 2 }, rad + 1, Navy);
        const Stops &st = gold ? GoldS : NavyS;
        canvas.Gradient(r, rad, st.top, st.mid, st.bottom);
        const Color ink = gold ? OnGold : Ink;
        // Arrows 16 x 22 at 12 px from each end; navy outline except on gold.
        const float aw = 16 * KX, ah = 22 * KY, cy = r.y + r.h * 0.5f;
        auto arrow = [&](bool l) {
            const float x0 = l ? r.x + 12 * KX : r.Right() - 12 * KX - aw;
            const float tip = l ? x0 : x0 + aw, base = l ? x0 + aw : x0;
            if (!gold) canvas.FillTriangle(base + (l ? 0.5f : -0.5f), cy - ah * 0.5f - 0.6f, tip + (l ? -0.8f : 0.8f), cy, base + (l ? 0.5f : -0.5f), cy + ah * 0.5f + 0.6f, Navy);
            canvas.FillTriangle(base, cy - ah * 0.5f, tip, cy, base, cy + ah * 0.5f, ink);
        };
        if (left) arrow(true);
        if (right) arrow(false);
        const int id = LogBox((float)r.x, (float)r.y, (float)r.w, (float)r.h, "pill");
        if (!value.empty())
            Text(canvas, value, r.x + 36 * KX, (float)r.y, r.w - 72 * KX, (float)r.h, TxValue(gold), Align::Center, id);
    }

    void PetalPips(Canvas &canvas, float right, float cy, int count, int value, bool gold)
    {
        if (count < 2) return;
        const float gap = (count <= 4 ? 34 : 28) * KX, first = right - gap * (count - 1);   // bigger than the mockup's 28 / 24
        canvas.Line(first, cy, right, cy, std::max(0.6f, 3 * KY), gold ? Rgb(0x3A, 0x24, 0x00, 0x59) : Rgb(0xFF, 0xFF, 0xFF, 0x4D));
        const float len = 28 * KY;   // the pips a little larger (mockup 22)
        for (int i = 0; i < count; i++)
        {
            const float px = first + gap * i;
            if (i == value) continue;
            // pip_hollow_24: an ink petal with the row's colour inside.
            Petal(canvas, px, cy, len, 0, gold ? Rgb(0x3A, 0x24, 0x00, 0xB0) : Rgb(0xFF, 0xFF, 0xFF, 0xC0), false);
            Petal(canvas, px, cy + 0.3f, len * 0.55f, 0, gold ? GoldS.mid : RowS.mid, false);
        }
        if (value >= 0 && value < count)
            Petal(canvas, first + gap * value, cy, len * 1.25f, 0, PetalPink, true);
    }

    void PetalToggle(Canvas &canvas, const Rect &track, float slide, bool gold)
    {
        slide = Clamp01(slide);
        const s32 rad = track.h / 2;
        canvas.FillRoundRect(Rect{ track.x - 1, track.y - 1, track.w + 2, track.h + 2 }, rad + 1, Navy);
        const Color off = gold ? Rgb(0xB8, 0x7A, 0x10) : Rgb(0x0E, 0x1C, 0x4A);
        canvas.FillRoundRect(track, rad, Mix(off, Rgb(0x20, 0xC9, 0xA0), slide));
        // Knob: a plumeria, Ø ~54, centre x 22 (off) .. 90 (on), rolling 72°; gold petals past half.
        const float kx = track.x + (22 + 68 * slide) * KX, ky = track.y + track.h * 0.5f;
        BloomIn(canvas, Flower::Plumeria, kx, ky, 27 * KR, 1.f, 72.f * slide, slide >= 0.5f ? PlumColors : KnobOff, true);
    }

    float PetalHeading(Canvas &canvas, float x, float y, float right, Color cat, const std::string &text, bool rule, Color colour)
    {
        // (x, y): the petal's box (24 px) top-left; the crumb text from x + 32, centred on the petal.
        Petal(canvas, x + 12 * KX, y + 12 * KY, 22 * KY, rule ? -30.f : 0.f, cat, true);
        const float tx = x + 32 * KX, cy = y + 12 * KY, th = 24 * KY;
        const TextStyle s = TxCrumb(colour);
        const float w = std::min(TextW(text, s), right - tx);
        Text(canvas, text, tx, cy - th * 0.5f, w, th, s, Align::Left);
        if (rule && tx + w + 26 * KX < right)
            canvas.FillRect(Rect{ (s32)(tx + w + 26 * KX), (s32)cy, (s32)(right - (tx + w + 26 * KX)), 1 }, Rgb(0x9F, 0xD8, 0xFF, 0x47));
        return tx + w;
    }

    void BloomTile(Canvas &canvas, const Rect &r, Color cat, const std::string &title, const std::string &sub,
                   const std::string &combo, bool selected, Flower kind, int icon)
    {
        const float x = (float)r.x, y = (float)r.y, w = (float)r.w, h = (float)r.h, k = h / (226 * KY);
        if (selected)
        {
            GoldScoop(canvas, x, y, w, h, 40 * KY * k, 1.2f);
            Petal(canvas, x + 10 * KX * k, y + 10 * KY * k, 22 * KY * k * 1.3f, -45, PetalPink, true);
            Petal(canvas, x + w - 10 * KX * k, y + h - 10 * KY * k, 22 * KY * k * 1.3f, 135, PetalPink, true);
        }
        else
        {
            const Poly p = CutPoly(r, 22 * KY * k);
            HardDrop(canvas, p, 1.2f);
            Shape(canvas, p, RowS, 1.2f, 0.08f, false);
            Poly b;   // the coloured bar: M0 226 V22 L22 0 H32 L(32 - 45.2) 226Z, leaning
            b.Add(x, y + h); b.Add(x, y + 22 * KY * k); b.Add(x + 22 * KX * k, y); b.Add(x + 32 * KX * k, y); b.Add(x + 4 * KX * k, y + h);
            Fill(canvas, b, cat);
            canvas.SetClip(r);
            Silhouette(canvas, kind, x + w - 60 * KX, y + h - 40 * KY, 90 * KR, 18, Rgb(0xFF, 0xFF, 0xFF, 0x10));
            canvas.ResetClip();
        }
        // Medallion: Ø 92 at tile (76, 113): a white disc with the tile's icon in its colour.
        const float mx = x + 76 * KX * k, my = y + 113 * KY * k, mr = 46 * KR * k;
        Disc(canvas, mx, my + 4 * KY, mr + 1.4f, mr + 1.4f, Rgb(0x08, 0x0A, 0x1E, 0x40));
        Disc(canvas, mx, my, mr + 1.4f, mr + 1.4f, Navy);
        Disc(canvas, mx, my, mr, mr, Rgb(0xF4, 0xF8, 0xFF));
        QuickIcon(canvas, icon, mx, my, mr * 0.56f, cat);
        // Name (S 32), its line (S 22) and the combo badge, as one block centred on the medallion.
        const float tx = x + 152 * KX * k, tw = w - (152 + 28) * KX * k;
        const float nameH = 40 * KY, subH = 30 * KY, comboH = 30 * KY;
        const float block = nameH + 10 * KY + subH + (combo.empty() ? 0.f : 18 * KY + comboH);
        float ty = my - block * 0.5f;
        const int id = LogBox(x, y, w, h, "tile");
        auto fit = [&](TextStyle st, const std::string &t, float minSize) {
            const float fw = TextW(t, st);
            if (fw > tw) st.size = std::max(minSize, st.size * tw / fw);
            return st;
        };
        Text(canvas, title, tx, ty, tw, nameH, fit(TxTileName(selected), title, 26.f), Align::Left, id);
        ty += nameH + 10 * KY;
        Text(canvas, sub, tx, ty, tw, subH, fit(TxTileText(selected), sub, 18.f), Align::Left, id);
        ty += subH + 18 * KY;
        if (!combo.empty()) ComboBadge(canvas, tx, ty, combo);
    }

    float CursorBloom(u8 motion, float s)
    {
        if (motion >= 2) return 1.f;
        if (motion == 1) return OutCubic(s / 0.2f);
        return Clamp01((s - 0.04f) / 0.36f);
    }

    float HeaderBloom(u8 motion, float s)
    {
        if (motion >= 2) return 1.f;
        if (motion == 1) return OutCubic((s - 0.30f) / 0.2f);
        return Clamp01((s - 0.30f) / 0.55f);
    }

    float Travel(u8 motion, float s, float delay, float dur, bool back)
    {
        if (motion != 0) return 0.f;
        const float p = Clamp01((s - delay) / dur);
        return 1.f - (back ? OutBack(p, 0.9f) : dur >= 0.5f && delay < 0.1f ? OutQuint(p) : OutCubic(p));
    }
}
}
}
