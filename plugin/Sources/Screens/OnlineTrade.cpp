#include "Screens/OnlineTrade.hpp"
#include "Screens/Dialogue.hpp"
#include "Screens/AnswerTap.hpp"
#include "Screens/LinkTimes.hpp"
#include "Screens/OnlineFlow.hpp"
#include "Screens/OnlinePlaza.hpp"
#include "Screens/OnlineTradeStyled.hpp"
#include "Screens/PromptTaps.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

#include <CTRPluginFramework.hpp>

#include "Box.hpp"
#include "Buttons.hpp"
#include "Cursor.hpp"
#include "LinkTrade.hpp"
#include "Lang.hpp"
#include "Panel.hpp"
#include "Party.hpp"
#include "SpeciesData.hpp"
#include "UI/Assets.hpp"
#include "UI/Design.hpp"
#include "UI/Device.hpp"
#include "UI/GameAssets.hpp"
#include "UI/IconService.hpp"
#include "UI/Layer.hpp"
#include "UI/SplitLayer.hpp"
#include "UI/Record.hpp"
#include "UI/StyleD.hpp"
#include "UI/Theme.hpp"
#include "Widescreen.hpp"

// The "confirming" card only right after the offer (LinkTrade.hpp). 0: as before.
#ifndef SD_LINK_TRADE_FIX
#define SD_LINK_TRADE_FIX 1
#endif

namespace OneScreen
{
    using namespace CTRPluginFramework;
    namespace T = UI::Theme;
    namespace SD = UI::StyleD;          // SD::Page / SD::Enter (Menu Motion, UI/Entrance.hpp)
    namespace Ent = UI::Entrance;
    using namespace OnlineDraw;

    // ------------------------------------------------------------------------------------------
    // Drawing
    // ------------------------------------------------------------------------------------------
    //
    // Online D as built: every number is the mockups' own, in 1080p design px (UI/Design.hpp;
    // the design files' BUILD-SPEC.md §5 07-11, index.html S.tpick / offer / tconfirm /
    // tsend / tevo). Panels, plates, discs, pills and buttons are the pre-rendered slices; live
    // text sits on top in the §2 styles.
    // Motion: each group carries its §4/§5 entrance (SD::Enter, UI/Entrance.hpp) and each
    // page how it replaces the one before (SD::Page), as Menu Motion says; a host that plays the
    // bytes (the HD overlays) slides the groups in, an older one keeps its own short slide.

    namespace D = UI::Design;

    static std::string Initial(const std::string &name)
    {
        if (name.empty()) return std::string();
        const unsigned char c = (unsigned char)name[0];
        return name.substr(0, c < 0x80 ? 1 : c < 0xE0 ? 2 : 3);
    }

    // 09 draws the offer behind it at .35 (index.html .dim): every part below goes through these.
    static float s_fade = 1.f;

    static u8 FadeA(u8 a = 255) { return (u8)(a * s_fade + 0.5f); }
    // A group with its BUILD-SPEC §5 entrance (SD::Enter, Menu Motion). A part drawn faded
    // behind a modal (s_fade < 1: 08's cards and the header behind 09) starts no group: it comes
    // with the page and doesn't slide in again under the modal.
    static void EnterGroup(UI::Canvas &canvas, u16 id, Ent::From from, u32 delayMs)
    {
        if (s_fade < 1.f) canvas.Group(0);
        else SD::Enter(canvas, id, from, delayMs);
    }
    static UI::Color Fa(UI::Color c) { c.a = FadeA(c.a); return c; }
    static D::Style Fs(D::Style s)
    {
        s.colour = Fa(s.colour);
        s.outlineColour = Fa(s.outlineColour);
        return s;
    }
    static void Txt(UI::Canvas &canvas, const std::string &text, float x, float y, const D::Style &style,
                    D::Anchor anchor = D::Anchor::Top, D::Align align = D::Align::Left, float fitW = 0.f)
    {
        D::DrawText(canvas, text, x, y, Fs(style), anchor, align, fitW);
    }
    static bool Slice(UI::Canvas &canvas, const char *id, float x, float y, u8 alpha = 255, float shapeW = 0.f)
    {
        return D::DrawSlice(canvas, id, x, y, (u8)(alpha * s_fade + 0.5f), shapeW);
    }
    static void FillF(UI::Canvas &canvas, float x, float y, float w, float h, float r, UI::Color c) { D::Fill(canvas, x, y, w, h, r, Fa(c)); }
    static void ShapeF(UI::Canvas &canvas, const float *xy, int n, UI::Color c) { D::Shape(canvas, xy, n, Fa(c)); }
    static void CircleF(UI::Canvas &canvas, float cx, float cy, float r, UI::Color c) { D::Circle(canvas, cx, cy, r, Fa(c)); }
    // A ring of width `t` centred on radius r.
    static void RingF(UI::Canvas &canvas, float cx, float cy, float r, float t, UI::Color c)
    {
        const float o = r + t / 2.f;
        D::Stroke(canvas, cx - o, cy - o, 2.f * o, 2.f * o, o, Fa(c), t);
    }
    // A stroke with round caps (SVG stroke-linecap / linejoin round; the host's lines are round).
    static void Stroke2(UI::Canvas &canvas, float x0, float y0, float x1, float y1, float w, UI::Color c)
    {
        D::Line(canvas, x0, y0, x1, y1, w, Fa(c));
    }

    static UI::Color Hex(u32 v, u8 a = 255) { return UI::Rgb((u8)(v >> 16), (u8)(v >> 8), (u8)v, a); }
    static UI::Color Mix(UI::Color a, UI::Color b, float p)
    {
        const auto l = [p](u8 x, u8 y) { return (u8)(x + (y - x) * p + 0.5f); };
        return UI::Rgb(l(a.r, b.r), l(a.g, b.g), l(a.b, b.b), a.a);
    }
    static UI::Color Darken(UI::Color c, float p) { return Mix(c, UI::Rgb(0, 0, 0), p); }
    static UI::Color Lighten(UI::Color c, float p) { return Mix(c, UI::Rgb(255, 255, 255), p); }

    // The game's type order; slice ids use these names (disc_bug_200, typepill_fire_32, ...).
    static const char *const TypeKeys[18] = { "normal", "fighting", "flying", "poison", "ground", "rock", "bug", "ghost", "steel",
                                              "fire", "water", "grass", "electric", "psychic", "ice", "dragon", "dark", "fairy" };
    // alola.js OT: the game's own type pill colours.
    static const u32 TypeHex[18] = { 0xB8B8A8, 0xB85040, 0x6098F8, 0xA85098, 0xD8B850, 0xB8A860, 0xA8B820, 0x6060B8, 0xA8A8B8,
                                     0xF84020, 0x3098F8, 0x70C850, 0xF8C830, 0xF85098, 0x70D8F8, 0x7060E8, 0x705040, 0xF8A8F8 };
    static u8 SafeType(u8 t) { return t < 18 ? t : 0; }
    static UI::Color TypeCol(u8 t) { return Hex(TypeHex[SafeType(t)]); }
    static const char *TypeSlice(char *buf, size_t n, const char *kind, u8 type, const char *size)
    {
        std::snprintf(buf, n, "%s_%s_%s", kind, TypeKeys[SafeType(type)], size);
        return buf;
    }

    // --- Fallbacks: only for the types the mockups didn't export a slice for (slices-d has 6-9
    // of the 18). Flat shapes in the same geometry and colours; the slice wins whenever it exists.
    // TODO(slices): export disc_*_{88,106,130,200}, team_*_530x136[_sel], move_*_{276,371}x58 and
    // typepill_*_32 for every type, then these never draw.

    // A convex polygon grown outward by `d` (miter joins).
    static int Grow(float *out, const float *xy, int n, float d)
    {
        for (int i = 0; i < n; i++)
        {
            const int p = (i + n - 1) % n, q = (i + 1) % n;
            float ax = xy[i * 2] - xy[p * 2], ay = xy[i * 2 + 1] - xy[p * 2 + 1];
            float bx = xy[q * 2] - xy[i * 2], by = xy[q * 2 + 1] - xy[i * 2 + 1];
            const float la = std::sqrt(ax * ax + ay * ay), lb = std::sqrt(bx * bx + by * by);
            ax /= la; ay /= la; bx /= lb; by /= lb;
            // Outward normals of a clockwise (screen) polygon: (dy, -dx).
            const float nx = ay + by, ny = -ax - bx, nl = std::sqrt(nx * nx + ny * ny);
            const float cosh = (ay * (ay + by) / nl) + (-ax * (-ax - bx) / nl);
            const float k = d / (cosh > 0.2f ? cosh : 0.2f);
            out[i * 2] = xy[i * 2] + nx / nl * k;
            out[i * 2 + 1] = xy[i * 2 + 1] + ny / nl * k;
        }
        return n;
    }

    // A convex polygon cut to the band y0..y1 (Sutherland-Hodgman, two horizontal edges).
    static int ClipY(float *out, const float *xy, int n, float y0, float y1)
    {
        float a[48], b[48];
        int na = 0;
        for (int pass = 0; pass < 2; pass++)
        {
            const float *in = pass == 0 ? xy : a;
            float *dst = pass == 0 ? a : b;
            const int cnt = pass == 0 ? n : na;
            int m = 0;
            const auto inside = [&](float y) { return pass == 0 ? y >= y0 : y <= y1; };
            const float edge = pass == 0 ? y0 : y1;
            for (int i = 0; i < cnt && m < 22; i++)
            {
                const float px = in[i * 2], py = in[i * 2 + 1];
                const float qx = in[((i + 1) % cnt) * 2], qy = in[((i + 1) % cnt) * 2 + 1];
                const bool pin = inside(py), qin = inside(qy);
                if (pin) { dst[m * 2] = px; dst[m * 2 + 1] = py; m++; }
                if (pin != qin && qy != py)
                {
                    const float t = (edge - py) / (qy - py);
                    dst[m * 2] = px + (qx - px) * t; dst[m * 2 + 1] = edge; m++;
                }
            }
            if (pass == 0) na = m;
            else
            {
                for (int i = 0; i < m * 2; i++) out[i] = b[i];
                return m;
            }
        }
        return 0;
    }

    // index.html shapeSVG in flat parts: the hard 7 px drop, the halo (selected), the ink outline
    // (width sw), the body as a vertical gradient (stops 0 / mid / 1) and the gloss over its top
    // 40 % (white at `gloss`). No rim, motif or stripes.
    static void FlatShape(UI::Canvas &canvas, const float *xy, int n, UI::Color top, UI::Color mid, UI::Color bottom, float midAt,
                          float gloss, float sw, bool halo, UI::Color ink = D::Ink)
    {
        float tmp[48], band[48];
        for (int i = 0; i < n; i++) { tmp[i * 2] = xy[i * 2]; tmp[i * 2 + 1] = xy[i * 2 + 1] + 7.f; }
        ShapeF(canvas, tmp, n, UI::Rgb(8, 10, 30, 92));
        if (halo)
        {
            Grow(tmp, xy, n, sw / 2.f + 7.f);
            ShapeF(canvas, tmp, n, D::White);
        }
        Grow(tmp, xy, n, sw / 2.f);
        ShapeF(canvas, tmp, n, ink);
        Grow(tmp, xy, n, -sw / 2.f);
        float y0 = tmp[1], y1 = tmp[1];
        for (int i = 1; i < n; i++) { y0 = std::min(y0, tmp[i * 2 + 1]); y1 = std::max(y1, tmp[i * 2 + 1]); }
        // Painter's gradient: the body in the last stop, then ever shorter top slices, lighter.
        ShapeF(canvas, tmp, n, bottom);
        constexpr int Bands = 8;
        for (int k = Bands - 1; k >= 1; k--)
        {
            const float p = (k - 0.5f) / Bands;
            const UI::Color c = p < midAt ? Mix(top, mid, p / midAt) : Mix(mid, bottom, (p - midAt) / (1.f - midAt));
            const int m = ClipY(band, tmp, n, y0 - 1.f, y0 + (y1 - y0) * k / Bands);
            if (m >= 3) ShapeF(canvas, band, m, c);
        }
        const int g = ClipY(band, tmp, n, y0 - 1.f, y0 + (y1 - y0) * 0.4f);
        if (g >= 3 && gloss > 0.f) ShapeF(canvas, band, g, UI::Rgb(255, 255, 255, (u8)(gloss * 255.f + 0.5f)));
    }

    // tHex(W, H): the plate shape (cut H * .3).
    static int HexShape(float *xy, float x, float y, float w, float h)
    {
        const float c = h * 0.3f;
        const float p[12] = { x + c, y, x + w - c, y, x + w, y + h / 2.f, x + w - c, y + h, x + c, y + h, x, y + h / 2.f };
        for (int i = 0; i < 12; i++) xy[i] = p[i];
        return 6;
    }

    // --- Pokémon portraits ---

    // The sprite (UI::Icons, 40 x 30) centred at (cx, cy), `h` design px tall, nearest-neighbour.
    static void MonSprite(UI::Canvas &canvas, const OnlineMon &mon, float cx, float cy, float h)
    {
        if (!mon.iconReady || mon.icon == 0) return;
        const float w = h * UI::PokeIconW / UI::PokeIconH;
        const s32 l = (s32)std::lround(D::Sx(cx - w / 2.f)), t = (s32)std::lround(D::Sy(cy - h / 2.f));
        const s32 r = (s32)std::lround(D::Sx(cx + w / 2.f)), b = (s32)std::lround(D::Sy(cy + h / 2.f));
        UI::Icons::Lock();
        if (const UI::PokeIcon *icon = UI::Icons::Find(mon.icon))
            UI::DrawPokeIconIn(canvas, *icon, UI::Rect{ l, t, r - l, b - t }, FadeA());
        UI::Icons::Unlock();
    }

    // disc(m, s, x, y): `disc_<type>_<s>` with the sprite on top at 78 % of the disc.
    static void Disc(UI::Canvas &canvas, u8 type, int size, float x, float y, const OnlineMon &mon)
    {
        char id[40], sz[8];
        std::snprintf(sz, sizeof(sz), "%d", size);
        const float s = (float)size, cx = x + s / 2.f, cy = y + s / 2.f;
        if (!Slice(canvas, TypeSlice(id, sizeof(id), "disc", type, sz), x, y))
        {
            // Fallback: the shadow (3 % down), the tinted disc, the ink rim (400 / s + 2 units).
            CircleF(canvas, cx, cy + s * 0.03f, s / 2.f, UI::Rgb(8, 10, 30, 92));
            CircleF(canvas, cx, cy, s / 2.f, Lighten(TypeCol(type), 0.45f));
            RingF(canvas, cx, cy, s * 0.48f, 4.f + s * 0.02f, D::Ink);
        }
        MonSprite(canvas, mon, cx, cy, s * 0.78f);
    }

    // --- Text helpers ---

    // GEN(): ♂ / ♀ (Nunito has neither) as lib.js SVG.male / female, 26 px at (x, y), a hard
    // 2 px ink drop.
    static void GenderMark(UI::Canvas &canvas, float x, float y, u8 gender)
    {
        if (gender > 1) return;
        const float k = 26.f / 24.f, w = 2.6f * k;
        const UI::Color c = gender == 0 ? Hex(0x58B4FF) : Hex(0xFF6FC8);
        for (int pass = 0; pass < 2; pass++)
        {
            const float oy = pass == 0 ? 2.f : 0.f;
            const UI::Color col = pass == 0 ? D::Ink : c;
            const auto P = [&](float u, float v, float &px, float &py) { px = x + u * k; py = y + oy + v * k; };
            float ax, ay, bx, by;
            if (gender == 0)
            {
                P(9.5f, 14.5f, ax, ay);
                RingF(canvas, ax, ay, 6.f * k, w, col);
                P(14.f, 3.f, ax, ay); P(21.f, 3.f, bx, by); Stroke2(canvas, ax, ay, bx, by, w, col);
                P(21.f, 10.f, ax, ay); Stroke2(canvas, bx, by, ax, ay, w, col);
                P(13.5f, 10.5f, ax, ay); Stroke2(canvas, bx, by, ax, ay, w, col);
            }
            else
            {
                P(12.f, 9.f, ax, ay);
                RingF(canvas, ax, ay, 6.f * k, w, col);
                P(12.f, 15.f, ax, ay); P(12.f, 22.f, bx, by); Stroke2(canvas, ax, ay, bx, by, w, col);
                P(8.5f, 19.f, ax, ay); P(15.5f, 19.f, bx, by); Stroke2(canvas, ax, ay, bx, by, w, col);
            }
        }
    }

    // "Lv.18": the level style (O2) with "Lv." at 0.83 S in gold, on one baseline (top anchor).
    static float LevelText(UI::Canvas &canvas, float x, float top, float size, int level)
    {
        if (level <= 0) return 0.f;
        D::Style small = D::Level(size * 0.83f);
        small.colour = D::Gold;
        const D::Style big = D::Level(size);
        const float base = top + 0.829f * size;
        Txt(canvas, "Lv.", x, base, small, D::Anchor::Baseline);
        const float lw = D::TextWidth("Lv.", small);
        char n[12];
        std::snprintf(n, sizeof(n), "%d", level);
        Txt(canvas, n, x + lw, base, big, D::Anchor::Baseline);
        return lw + D::TextWidth(n, big);
    }

    // ★ → ✓ aren't in Nunito: the mockups' fallback glyphs (measured on 08-offer.png at S 19) as
    // shapes. A run is split at them; every other character is Nunito text.
    enum class Sym : u8 { Star, Arrow, Check };
    static float SymAdvance(Sym s, float size) { return (s == Sym::Star ? 20.4f : s == Sym::Arrow ? 18.2f : 18.4f) * size / 19.f; }

    static void DrawSym(UI::Canvas &canvas, Sym s, float ox, float base, float size, UI::Color c)
    {
        const float k = size / 19.f;
        if (s == Sym::Star)
        {
            const float cx = ox + 10.4f * k, cy = base - 6.4f * k, R = 8.85f * k, r = R * 0.4f;
            float xy[20];
            for (int i = 0; i < 10; i++)
            {
                const float a = (-90.f + 36.f * i) * 3.14159265f / 180.f, rr = (i % 2) ? r : R;
                xy[i * 2] = cx + std::cos(a) * rr;
                xy[i * 2 + 1] = cy + std::sin(a) * rr;
            }
            ShapeF(canvas, xy, 10, c);
        }
        else if (s == Sym::Arrow)
        {
            const float y = base - 6.75f * k, w = 2.5f * k, tip = ox + 14.8f * k;
            Stroke2(canvas, ox + 1.3f * k, y, tip, y, w, c);
            Stroke2(canvas, ox + 9.5f * k, y - 5.5f * k, tip, y, w, c);
            Stroke2(canvas, ox + 9.5f * k, y + 5.5f * k, tip, y, w, c);
        }
        else
        {
            const float w = 3.2f * k;
            const float x1 = ox + 2.5f * k, y1 = base - 6.75f * k, x2 = ox + 7.5f * k, y2 = base - 1.5f * k;
            const float x3 = ox + 14.5f * k, y3 = base - 12.75f * k;
            Stroke2(canvas, x1, y1, x2, y2, w, c);
            Stroke2(canvas, x2, y2, x3, y3, w, c);
        }
    }

    // Splits at ★ (E2 98 85), → (E2 86 92) and ✓ (E2 9C 93). out: (symbol or -1, text) pairs.
    struct RunPart { int sym; std::string text; };
    static std::vector<RunPart> SplitRun(const std::string &text)
    {
        std::vector<RunPart> parts;
        std::string cur;
        for (size_t i = 0; i < text.size();)
        {
            int sym = -1;
            if (i + 2 < text.size() && (u8)text[i] == 0xE2)
            {
                const u8 b1 = (u8)text[i + 1], b2 = (u8)text[i + 2];
                if (b1 == 0x98 && b2 == 0x85) sym = (int)Sym::Star;
                else if (b1 == 0x86 && b2 == 0x92) sym = (int)Sym::Arrow;
                else if (b1 == 0x9C && b2 == 0x93) sym = (int)Sym::Check;
            }
            if (sym < 0) { cur += text[i++]; continue; }
            if (!cur.empty()) parts.push_back(RunPart{ -1, cur });
            cur.clear();
            parts.push_back(RunPart{ sym, std::string() });
            i += 3;
        }
        if (!cur.empty()) parts.push_back(RunPart{ -1, cur });
        return parts;
    }

    static float RunWidth(const std::string &text, const D::Style &style)
    {
        float w = 0.f;
        for (const RunPart &p : SplitRun(text))
            w += p.sym < 0 ? D::TextWidth(p.text, style) : SymAdvance((Sym)p.sym, style.size) + style.spacing;
        return w;
    }

    // Left-aligned on `base`.
    static void DrawRun(UI::Canvas &canvas, const std::string &text, float x, float base, const D::Style &style)
    {
        for (const RunPart &p : SplitRun(text))
        {
            if (p.sym < 0)
            {
                Txt(canvas, p.text, x, base, style, D::Anchor::Baseline);
                x += D::TextWidth(p.text, style);
            }
            else
            {
                DrawSym(canvas, (Sym)p.sym, x, base, style.size, style.colour);
                x += SymAdvance((Sym)p.sym, style.size) + style.spacing;
            }
        }
    }

    // --- §3 parts with the fade (Design's own take no alpha) ---

    // .st: h 34, radius 17, padding 16, a 3 px ink ring; text 19 / 1000 / .5. `top`/`bottom`
    // fill a vertical gradient (the evolve chip: #FFE680 -> #FFC21E). Returns the width.
    static float PillWidth(const std::string &text) { return 32.f + RunWidth(text, D::Status()); }

    static float Pill(UI::Canvas &canvas, float x, float y, const std::string &text, UI::Color top, UI::Color bottom, UI::Color ink)
    {
        const float w = PillWidth(text);
        FillF(canvas, x - 3.f, y - 3.f, w + 6.f, 40.f, 20.f, D::Ink);
        FillF(canvas, x, y, w, 34.f, 17.f, bottom);
        if (top.r != bottom.r || top.g != bottom.g || top.b != bottom.b)
        {
            // Painter's gradient: ever shorter top-anchored slices of the capsule, ever lighter.
            constexpr int Bands = 8;
            for (int k = Bands - 1; k >= 1; k--)
            {
                const float h = 34.f * k / Bands;
                const UI::Color c = Mix(top, bottom, (k - 0.5f) / Bands);
                float xy[2 * 24];
                int n = 0;
                const float r = 17.f, cy = y + r;
                for (int i = 0; i <= 10; i++)   // the left edge, top to h
                {
                    const float yy = y + h * i / 10.f, dy = yy - cy;
                    const float dx = std::sqrt(std::max(0.f, r * r - dy * dy));
                    xy[n * 2] = x + r - dx; xy[n * 2 + 1] = yy; n++;
                }
                for (int i = 10; i >= 0; i--)   // the right edge, back up
                {
                    const float yy = y + h * i / 10.f, dy = yy - cy;
                    const float dx = std::sqrt(std::max(0.f, r * r - dy * dy));
                    xy[n * 2] = x + w - r + dx; xy[n * 2 + 1] = yy; n++;
                }
                ShapeF(canvas, xy, n, c);
            }
        }
        DrawRun(canvas, text, x + 16.f, y + 17.f + 0.329f * 19.f, D::Status(ink));
        return w;
    }

    // A rounded rect with its own radius per corner (TL, TR, BR, BL), as a polygon.
    static int Rounded(float *xy, float x, float y, float w, float h, const float r[4])
    {
        const float cx[4] = { x + r[0], x + w - r[1], x + w - r[2], x + r[3] };
        const float cy[4] = { y + r[0], y + r[1], y + h - r[2], y + h - r[3] };
        const float start[4] = { 180.f, 270.f, 0.f, 90.f };
        const float px[4] = { x, x + w, x + w, x }, py[4] = { y, y, y + h, y + h };
        int n = 0;
        for (int k = 0; k < 4; k++)
        {
            if (r[k] <= 0.f) { xy[n * 2] = px[k]; xy[n * 2 + 1] = py[k]; n++; continue; }
            for (int i = 0; i <= 6; i++)
            {
                const float a = (start[k] + 15.f * i) * 3.14159265f / 180.f;
                xy[n * 2] = cx[k] + std::cos(a) * r[k];
                xy[n * 2 + 1] = cy[k] + std::sin(a) * r[k];
                n++;
            }
        }
        return n;
    }

    // .row on the trade cards: h 56, radius 12, key column 250 (rgba(8,20,60,.55)), value from + 272.
    static void Row(UI::Canvas &canvas, float x, float y, float w, float keyW, const std::string &key, const std::string &value)
    {
        constexpr float H = 56.f;
        float xy[2 * 32];
        const float left[4] = { 12.f, 0.f, 0.f, 12.f }, right[4] = { 0.f, 12.f, 12.f, 0.f };
        ShapeF(canvas, xy, Rounded(xy, x, y, keyW, H, left), UI::Rgb(8, 20, 60, 140));
        ShapeF(canvas, xy, Rounded(xy, x + keyW, y, w - keyW, H, right), UI::Rgb(8, 24, 70, 107));
        D::Stroke(canvas, x, y, w, H, 12.f, Fa(UI::Rgb(255, 255, 255, 26)), 2.f);
        Txt(canvas, key, x + 20.f, y + H / 2.f, D::RowKey(), D::Anchor::Mid, D::Align::Left, keyW - 24.f);
        Txt(canvas, value, x + keyW + 22.f, y + H / 2.f, D::RowValue(), D::Anchor::Mid, D::Align::Left, w - keyW - 42.f);
    }

    // A button-hint chip (Design::Chip) that also answers taps as its button.
    static float Chip(UI::Canvas &canvas, float x, float y, const char *face, const std::string &label, T::Button button)
    {
        const float w = D::Chip(canvas, x, y, face, label);
        T::AddPromptHit(D::HitRect(x, y, w, 46.f), button);
        return w;
    }

    // icon(I.trade): 'M4 8h14l-4-4M20 16H6l4 4' in a 24-unit box, stroke 2.6, round caps.
    static void TradeIcon(UI::Canvas &canvas, float x, float y, float size, UI::Color c)
    {
        const float k = size / 24.f, w = 2.6f * k;
        const auto L = [&](float a, float b, float e, float f) { Stroke2(canvas, x + a * k, y + b * k, x + e * k, y + f * k, w, c); };
        L(4, 8, 18, 8); L(18, 8, 14, 4);
        L(20, 16, 6, 16); L(6, 16, 10, 20);
    }

    // header('Link Trade', sub, TEAL): the plate on the margin, the title (H-title, left 94, mid
    // 84), the subtitle on its backing (left 596, text from 612, mid 84).
    // The "with Connor" pill: from x, or ending at x when right is set.
    static void PartnerPill(UI::Canvas &canvas, const std::string &line, float x, float y, bool right)
    {
        if (line.empty()) return;
        const D::Style st = D::SubBack(22.f);
        const float w = D::TextWidth(line, st) + 32.f;
        if (right) x -= w;
        FillF(canvas, x, y, w, 40.f, 10.f, UI::Rgb(8, 16, 44, 168));
        D::Stroke(canvas, x, y, w, 40.f, 10.f, Fa(UI::Rgb(255, 255, 255, 36)), 2.f);
        Txt(canvas, line, x + 16.f, y + 20.f, st, D::Anchor::Mid);
    }

    // pill false: the screen draws the pill itself (07, where the dock starts at 736 and cut it).
    static void TradeHeader(UI::Canvas &canvas, const std::string &partner, const std::string &sub = std::string(), bool pill = true)
    {
        EnterGroup(canvas, 700, Ent::From::Above, 0);
        Slice(canvas, "header_teal_520x72", 48.f, 48.f);
        Txt(canvas, TR("online.link_trade", "Link Trade", "Online mode name. Max 16"), 94.f, 84.f, D::HTitle(), D::Anchor::Mid,
            D::Align::Left, 440.f);
        if (pill) PartnerPill(canvas, sub.empty() ? WithPartner(partner) : sub, 596.f, 64.f, false);
        canvas.Group(0);
    }

    // --- Plates ---

    // teamPlate(m, x, y, 530, 136): `team_<type>_530x136[_sel]`, disc_<type>_106 at (34.8, 15),
    // the name (title-30) at (152.8, 34), the level (22) at (154.8, 76).
    static void TeamPlate136(UI::Canvas &canvas, const OnlineMon &mon, float x, float y, bool cursor)
    {
        constexpr float W = 530.f, H = 136.f;
        char id[48];
        std::snprintf(id, sizeof(id), "team_%s_530x136%s", TypeKeys[SafeType(mon.type)], cursor ? "_sel" : "");
        if (!Slice(canvas, id, x, y))
        {
            float xy[12];
            HexShape(xy, x, y, W, H);
            const UI::Color c = TypeCol(mon.type);
            FlatShape(canvas, xy, 6, Lighten(c, 0.3f), c, Darken(c, 0.3f), 0.5f, 0.16f, 6.f, cursor);
        }
        Disc(canvas, mon.type, 106, x + H * 0.3f - 6.f, y + 15.f, mon);
        const float tx = x + H * 0.3f + (H - 30.f) + 6.f;
        Txt(canvas, mon.name, tx, y + 34.f, D::Title(30.f), D::Anchor::Top, D::Align::Left, x + W - H * 0.3f - tx);
        LevelText(canvas, tx + 2.f, y + 76.f, 22.f, mon.level);
    }

    // typePill(t, 32): `typepill_<type>_32` (its label baked in); the slice's shape is its PNG
    // less the 3 px ring margin each side. Returns the width.
    static float TypePill(UI::Canvas &canvas, u8 type, float x, float y)
    {
        char id[40];
        // The slice's label is baked in, in English Nunito: only then. Font: Original and the
        // other languages draw the pill with live text (the game's own type name).
        const bool baked = !D::GameFontOn() && Lang::Code() == "en";
        if (const D::Slice *s = baked ? D::FindSlice(TypeSlice(id, sizeof(id), "typepill", type, "32")) : nullptr)
        {
            Slice(canvas, s->id, x, y);
            return (float)(s->pngW + 2 * s->ox);
        }
        const std::string name = T::Upper(UI::AssetTypeName(type));
        // The label-free pill (BUILD-SPEC §7): middle stretched to the text width + 1.1 h; label
        // white, 1000, .62 h, spacing .8, rim 1.6 (no drop) in the type colour darkened 55 %.
        if (D::FindSlice(TypeSlice(id, sizeof(id), "typepill", type, "32_blank")) != nullptr)
        {
            D::Style st;
            st.size = 32.f * 0.62f;
            st.weight = 1000;
            st.spacing = 0.8f;
            st.outline = D::Outline::O16;
            st.outlineColour = Darken(TypeCol(type), 0.55f);
            const float w = D::TextWidth(name, st) + 1.1f * 32.f;
            D::DrawSlice(canvas, id, x, y, 255, w);
            Txt(canvas, name, x + w / 2.f, y + 16.f, st, D::Anchor::Mid, D::Align::Center, w - 8.f);
            return w;
        }
        D::Style st;
        st.size = 32.f * 0.62f;
        st.spacing = 0.8f;
        st.outline = D::Outline::O2;
        st.outlineColour = Darken(TypeCol(type), 0.55f);
        const float w = D::TextWidth(name, st) + 2.f * 0.55f * 32.f;
        FillF(canvas, x - 2.5f, y - 2.5f, w + 5.f, 37.f, 18.5f, Hex(0x12152A));
        FillF(canvas, x, y, w, 32.f, 16.f, TypeCol(type));
        Txt(canvas, name, x + w / 2.f, y + 16.f, st, D::Anchor::Mid, D::Align::Center, w);
        return w;
    }

    // A move plate: `move_<type>_<mw>x58`; the name S 25 italic, white, a 2.2 rim in the type
    // colour darkened 62 %, drop 2, at left + 30, mid + 29.
    static void MovePlate(UI::Canvas &canvas, u8 type, float x, float y, int mw, const std::string &name)
    {
        char id[48];
        std::snprintf(id, sizeof(id), "move_%s_%dx58", TypeKeys[SafeType(type)], mw);
        if (!Slice(canvas, id, x, y))
        {
            // surfPlate(mw, 58) with a straight top.
            const float H = 58.f, c = H * 0.34f, w = (float)mw;
            const float xy[10] = { x + c, y + 3.f, x + w, y + 2.f, x + w - c * 0.6f, y + H, x + c, y + H, x, y + H * 0.52f };
            const UI::Color tc = TypeCol(type);
            FlatShape(canvas, xy, 5, Lighten(tc, 0.38f), tc, Darken(tc, 0.22f), 0.45f, 0.2f, 5.f, false, Hex(0x12152A));
        }
        D::Style st = D::Plate(25.f);
        st.outlineColour = Darken(TypeCol(type), 0.62f);
        Txt(canvas, name, x + 30.f, y + 29.f, st, D::Anchor::Mid, D::Align::Left, (float)mw - 54.f);
    }

    // monCard(): the card, its tab label, disc, name + gender, level, types, the evolve chip,
    // the four rows and the moves (BUILD-SPEC §5 "Mon card internals"). W 640 (07) or 830 (08).
    static void MonCard(UI::Canvas &canvas, float cx, float cy, float W, const OnlineMonCard &c, const std::string &label, bool red,
                        const std::string &ready)
    {
        const bool wide = W > 700.f;
        Slice(canvas, wide ? "card_mon_830_830x700" : "card_mon_640_640x700", cx, cy);
        Slice(canvas, !wide ? "label_navy_333x56" : red ? "label_red_432x56" : "label_navy_432x56", cx + 28.f, cy - 28.f);
        D::Style ls = D::Label(24.f, 1.5f);
        ls.colour = D::White;
        Txt(canvas, label, cx + 62.f, cy, ls, D::Anchor::Mid, D::Align::Left, W * 0.52f - 60.f);

        const u8 type = c.types[0] < 18 ? c.types[0] : c.mon.type;
        Disc(canvas, type, 200, cx + 36.f, cy + 50.f, c.mon);
        // The ball it was caught in at the disc's lower left, a gold star at its upper right for
        // a shiny (owner 19 Dec: level, gender, shiny, ball on both cards).
        if (const UI::GameAssets *assets = c.ball >= 1 && c.ball <= 16 ? UI::GetGameAssets() : nullptr)
            if (const UI::Image *ball = assets->Ball(c.ball))
            {
                const UI::ImageView view{ ball->rgba.data(), ball->w, ball->h, ball->w * 4 };
                const float bs = 64.f, bx = cx + 30.f, by = cy + 50.f + 200.f - bs + 6.f;
                const s32 l = (s32)std::lround(D::Sx(bx)), t = (s32)std::lround(D::Sy(by));
                const s32 r = (s32)std::lround(D::Sx(bx + bs)), b = (s32)std::lround(D::Sy(by + bs));
                canvas.DrawImage(view, UI::Rect{ 4, 4, ball->w - 8, ball->h - 8 }, UI::Rect{ l, t, r - l, b - t }, UI::ImageFilter::Bilinear,
                                 UI::Rgb(255, 255, 255, FadeA()));
            }
        if (c.mon.shiny && !c.mon.egg)
        {
            D::Style ss = D::Title(44.f);
            ss.colour = D::Gold;
            Txt(canvas, "\xE2\x98\x85", cx + 36.f + 182.f, cy + 50.f + 22.f, ss, D::Anchor::Mid, D::Align::Center);
        }

        // Name (title-50) and the gender glyph after it (flex, gap 8, centred on the 50 px line).
        const D::Style ns = D::Title(50.f);
        const float nameFit = W - 262.f - 36.f - 34.f;
        Txt(canvas, c.mon.name, cx + 262.f, cy + 70.f, ns, D::Anchor::Top, D::Align::Left, nameFit);
        GenderMark(canvas, cx + 262.f + std::min(nameFit, D::TextWidth(c.mon.name, ns)) + 8.f, cy + 70.f + 12.f, c.mon.gender);
        LevelText(canvas, cx + 264.f, cy + 134.f, 28.f, c.mon.level);
        float px = cx + 264.f;
        for (int i = 0; i < 2; i++)
            if (c.types[i] < 18) px += TypePill(canvas, c.types[i], px, cy + 178.f) + 8.f;
        if (!c.evolvesTo.empty())
            Pill(canvas, cx + 262.f, cy + 226.f,
                 "\xE2\x98\x85 " + Lang::Fill(TR("online.offer.evolves", "Evolves when traded \xE2\x86\x92 {name}",
                                                 "08 offer: chip on a Pokémon that evolves by this trade; {name} what it becomes. Max 36"),
                                              { { "name", c.evolvesTo } }),
                 Hex(0xFFE680), Hex(0xFFC21E), D::OnGold);
        if (!ready.empty())
        {
            const std::string t = "\xE2\x9C\x93 " + ready;
            Pill(canvas, cx + W - 36.f - PillWidth(t), cy + 40.f, t, D::Done, D::Done, D::Ink);
        }

        // NATURE / ABILITY / HELD ITEM / ORIGINAL TRAINER: always four rows; a value the game
        // hasn't told us (the partner's, mostly) shows a dash, never a guess.
        const std::string keys[4] = { TR("online.card.nature", "NATURE", "Online trade card row label, capitals. Max 16"),
                                      TR("online.card.ability", "ABILITY", "Online trade card row label, capitals. Max 16"),
                                      TR("online.card.item", "HELD ITEM", "Online trade card row label, capitals. Max 16"),
                                      TR("online.card.ot", "ORIGINAL TRAINER", "Online trade card row label, capitals. Max 18") };
        const std::string values[4] = { c.nature, c.ability, c.item, c.ot };
        const bool egg = c.mon.egg;
        for (int i = 0; i < 4; i++)
            Row(canvas, cx + 36.f, cy + 276.f + 64.f * i, W - 72.f, 250.f, keys[i],
                values[i].empty() && !egg ? std::string("\xE2\x80\x94") : values[i]);

        const int mw = wide ? 371 : 276;   // (W - 88) / 2
        for (int i = 0; i < 4; i++)
        {
            if (c.moves[i].empty()) continue;
            MovePlate(canvas, c.moveTypes[i], cx + 36.f + (mw + 16.f) * (i % 2), cy + 548.f + 70.f * (i / 2), mw, c.moves[i]);
        }
    }

    // ------------------------------------------------------------------------------------------
    // 07 tpick
    // ------------------------------------------------------------------------------------------

    // index.html: left column LX 48 w 640; dock RX 736; its content RGX 784, RGW 1088.
    static constexpr float LX = 48.f, LW = 640.f, RX = 736.f, RGX = 784.f, RGW = 1088.f;

    void DrawOnlineTradeBox(UI::Canvas &canvas, const TradeBoxView &view)
    {
        // Live, the game's own layout is behind (NBR's rules text, the pick screen's frame, the
        // trade layout's plates): dark enough that none of it reads through (gate 18 Dec).
        D::Shade(canvas, 1.f);
        SD::Page(canvas, 707);
        TradeHeader(canvas, view.partner, std::string(), false);
        const bool inParty = view.cursor >= BoxSlots && view.cursor < BoxSlots + BoxPartySlots;
        const bool inBox = view.cursor < BoxSlots;

        SD::Enter(canvas, 701, Ent::From::Left, 50);
        if (view.haveCard)
            MonCard(canvas, LX, 198.f, LW, view.card,
                    TR("online.tpick.choice", "YOUR CHOICE", "07 tpick: tab on the highlighted Pokémon's card, capitals. Max 20"), false,
                    std::string());
        canvas.Group(0);

        SD::Enter(canvas, 702, Ent::From::Right, 80);
        Slice(canvas, "dock_link_1184x984", RX, 48.f);
        // tabs(): L, the party and the box on screen, R (L / R turn boxes as in the game). The
        // selected tab sits 3 px higher with its halo; the other at opacity .6.
        Chip(canvas, RGX, 97.f, "button_L_32", std::string(), T::Button::L);
        const std::string tabs[2] = { TR("online.tpick.party", "Party", "07 tpick: tab. Max 12"), view.boxName };
        for (int i = 0; i < 2; i++)
        {
            const bool sel = i == 0 ? !inBox : inBox;
            const float x = RGX + 64.f + 246.f * i, y = 88.f - (sel ? 3.f : 0.f);
            Slice(canvas, sel ? "tab_230x64_sel" : "tab_230x64", x, y, sel ? 255 : 153);
            D::Style ts = D::Plate(30.f, true);
            if (!sel) { ts.colour.a = 153; ts.outlineColour.a = 153; }
            Txt(canvas, tabs[i], x + 115.f, y + 32.f, ts, D::Anchor::Mid, D::Align::Center, 200.f);
        }
        Chip(canvas, RGX + 64.f + 2.f * 246.f, 97.f, "button_R_32", std::string(), T::Button::R);
        // "with Connor" at the dock's top right, level with the tabs (the header's spot runs
        // under the dock here: "with Conno", gate 18 Dec).
        PartnerPill(canvas, WithPartner(view.partner), RGX + RGW, 100.f, true);

        if (!inBox)
        {
            // The party as six plates in the game's order (its left column 0, 2, 4; right 1, 3, 5).
            for (u32 i = 0; i < BoxPartySlots; i++)
            {
                const float x = RGX + 558.f * (i % 2), y = 188.f + 158.f * (i / 2);
                const bool here = inParty && view.cursor == BoxSlots + i;
                if (!view.party[i].name.empty())
                {
                    TeamPlate136(canvas, view.party[i], x, y, here);
                    continue;
                }
                // An empty spot: a faint well, and the cursor ring when the game's cursor is on
                // it (it can be; nothing showed, gate 18 Dec).
                FillF(canvas, x, y, 530.f, 136.f, 16.f, UI::Rgb(8, 24, 70, 107));
                D::Stroke(canvas, x, y, 530.f, 136.f, 16.f, Fa(UI::Rgb(255, 255, 255, 26)), 2.f);
                if (here)
                {
                    D::Stroke(canvas, x - 10.f, y - 10.f, 550.f, 156.f, 24.f, D::White, 7.f);
                    D::Stroke(canvas, x - 3.f, y - 3.f, 536.f, 142.f, 18.f, D::Ink, 3.f);
                }
            }
        }
        else
        {
            // The box on screen (not in the mockups): 6 x 5 cells, each Pokémon its box icon
            // (before: a dot of its first type, the shared icon service held 10 icons); the
            // cursor a hard white ring.
            constexpr float G = 12.f, Top = 188.f, Hgt = 462.f;
            const float cw = (RGW - G * (BoxColumns - 1)) / BoxColumns, ch = (Hgt - G * (BoxRows - 1)) / BoxRows;
            for (u32 s = 0; s < BoxSlots; s++)
            {
                const float x = RGX + (s % BoxColumns) * (cw + G), y = Top + (s / BoxColumns) * (ch + G);
                FillF(canvas, x, y, cw, ch, 12.f, UI::Rgb(8, 24, 70, 107));
                D::Stroke(canvas, x, y, cw, ch, 12.f, Fa(UI::Rgb(255, 255, 255, 26)), 2.f);
#if SD_ONLINE_BOX_ICONS
                // The game's box icon (as the PC shows it), 4 : 3 and as tall as the cell allows;
                // the type dot only until the icon is decoded (or if the game has none for it).
                if (view.slotType[s] != 0xFF && view.slotReady[s] && view.slotIcon[s] != 0)
                {
                    OnlineMon m;
                    m.icon = view.slotIcon[s];
                    m.iconReady = true;
                    MonSprite(canvas, m, x + cw / 2.f, y + ch / 2.f + 2.f, std::min(ch - 6.f, (cw - 12.f) * UI::PokeIconH / UI::PokeIconW));
                    if (view.slotMark[s] & BoxMarkShiny)
                    {
                        CircleF(canvas, x + cw - 18.f, y + 18.f, 11.f, D::Ink);
                        CircleF(canvas, x + cw - 18.f, y + 18.f, 8.f, D::Gold);
                    }
                }
                else
#endif
                if (view.slotType[s] != 0xFF)
                {
                    CircleF(canvas, x + cw / 2.f, y + ch / 2.f, 27.f, D::Ink);
                    CircleF(canvas, x + cw / 2.f, y + ch / 2.f, 24.f, TypeCol(view.slotType[s]));
                }
                if (s == view.cursor)
                {
                    D::Stroke(canvas, x - 10.f, y - 10.f, cw + 20.f, ch + 20.f, 20.f, D::White, 7.f);
                    D::Stroke(canvas, x - 3.f, y - 3.f, cw + 6.f, ch + 6.f, 14.f, D::Ink, 3.f);
                }
            }
        }
        if (!view.partnerStatus.empty())
        {
            // kai_choosing: avatar 62 at (44, 17), its letter S 0.48 x 62; the line S 28 at
            // left 124, mid 48.
            const float bx = RGX, by = 668.f;
            Slice(canvas, "kai_choosing_1088x96", bx, by);
            Slice(canvas, "avatar_ff4a5a_62", bx + 44.f, by + 17.f);
            D::Style av;
            av.size = 62.f * 0.48f;
            Txt(canvas, Initial(PartnerName(view.partner)), bx + 44.f + 31.f, by + 17.f + 31.f, av, D::Anchor::Mid, D::Align::Center, 60.f);
            D::Style st;
            st.size = 28.f;
            st.outline = D::Outline::O2;
            Txt(canvas, view.partnerStatus, bx + 124.f, by + 48.f, st, D::Anchor::Mid, D::Align::Left, RGW - 124.f - 60.f);
        }
        canvas.Group(0);

        if (!view.choices.empty())
        {
            // The game's question over the box ("Offer for trade" / "Summary" / ...; not in the
            // mockups): the shade, then 04's choice plates (gold = the game's cursor) centred over
            // the dock's content.
            D::ModalShade(canvas);
            const float n = (float)view.choices.size(), x = RGX + (RGW - 640.f) / 2.f;
            float y = 476.f - (n * 96.f - 16.f) / 2.f;
            if (!view.ask.empty())
                Txt(canvas, view.ask, RGX + RGW / 2.f, y - 40.f, D::Title(34.f), D::Anchor::Baseline, D::Align::Center, RGW - 120.f);
            for (size_t i = 0; i < view.choices.size(); i++, y += 96.f)
            {
                const bool sel = (int)i == view.choice;
                Slice(canvas, sel ? "choice_gold_640x80" : "choice_grey_640x80", x, y);
                D::Style st = sel ? D::OnGoldText(30.f) : D::Plate(30.f);
                st.italic = false;
                Txt(canvas, view.choices[i], x + 40.f, y + 40.f, st, D::Anchor::Mid, D::Align::Left, 560.f);
                T::AddRowHit(D::HitRect(x, y, 640.f, 80.f), (int)i);
            }
            return;
        }
        // Chips at y 942: A Offer this Pokémon (784), Y Summary (1084), B Cancel ending at 1872.
        // The mockup puts the Y chip at +300; a longer A label (de "Dieses Pokémon anbieten") pushes it on.
        const float offerW = Chip(canvas, RGX, 942.f, "button_A_32", TR("online.tpick.offer", "Offer this Pok\xC3\xA9mon", "07 tpick: A prompt. Max 22"), T::Button::A);
        Chip(canvas, RGX + std::max(300.f, offerW + 16.f), 942.f, "button_Y_32", TR("online.tpick.summary", "Summary", "07 tpick: Y prompt. Max 14"), T::Button::Y);
        const std::string cancel = TR("online.cancel", "Cancel", "Wait card prompt (B). Max 12");
        Chip(canvas, RGX + RGW - D::ChipWidth("button_B_32", cancel), 942.f, "button_B_32", cancel, T::Button::B);
    }

    // ------------------------------------------------------------------------------------------
    // 08 offer (and, dimmed, behind 09)
    // ------------------------------------------------------------------------------------------

    // offerCards(): both cards at y 178 (W 830) and the gold trade disc between them.
    static void OfferCards(UI::Canvas &canvas, const TradeOfferView &view)
    {
        const std::string partner = PartnerName(view.partner);
        EnterGroup(canvas, 701, Ent::From::Left, 50);
        MonCard(canvas, 48.f, 178.f, 830.f, view.mine, TR("online.offer.you", "YOU OFFER", "08 offer: tab on this player's card, capitals. Max 20"),
                false, std::string());
        EnterGroup(canvas, 702, Ent::From::Right, 50);
        MonCard(canvas, 1042.f, 178.f, 830.f, view.theirs,
                T::Upper(Lang::Fill(TR("online.offer.they", "{name} offers", "08 offer: tab on the partner's card (shown in capitals); {name} the partner. Max 20"),
                                    { { "name", partner } })),
                true,
                view.partnerReady ? Lang::Fill(TR("online.offer.ready", "{name} is ready", "08 offer: chip on the partner's card. Max 20"), { { "name", partner } })
                                  : std::string());
        EnterGroup(canvas, 703, Ent::From::Below, 200);
        // icon(I.trade, 64, '#3A2400') in the .av: the approved still draws the svg across the
        // whole 120 px disc (24 units at 5x), not at 64; the still wins.
        Slice(canvas, "iconbase_gold_120", 900.f, 468.f);
        TradeIcon(canvas, 900.f, 468.f, 120.f, D::OnGold);
        canvas.Group(0);
    }

    void DrawOnlineOffer(UI::Canvas &canvas, const TradeOfferView &view)
    {
        // Live, the game's own layout is behind (NBR's rules text, the pick screen's frame, the
        // trade layout's plates): dark enough that none of it reads through (gate 18 Dec).
        D::Shade(canvas, 1.f);
        SD::Page(canvas, 708);
        TradeHeader(canvas, view.partner);
        OfferCards(canvas, view);
        // The game's question, its own answers in its order (Trade / Check Yours / Check
        // Partner's / Cancel) at y 948, h 76: the first 300 wide, the rest 330, gap 30, centred
        // on 960 (four: x 270, 600, 960, 1320). The game's cursor is the gold plate with its halo
        // (btn_trade, 3-sliced to 330 where needed); Cancel grey, the rest navy. Badges as the
        // mockup: A, X, Y, B (the first A, the last B).
        SD::Enter(canvas, 704, Ent::From::Below, 200);     // not in the disc's group (u .2)
        const int n = (int)view.choices.size();
        float total = 0.f;
        for (int i = 0; i < n; i++) total += (i == 0 ? 300.f : 330.f) + (i ? 30.f : 0.f);
        float x = 960.f - total / 2.f;
        static const char *const faces[4] = { "button_A_32", "button_X_32", "button_Y_32", "button_B_32" };
        static const T::Button buttons[4] = { T::Button::A, T::Button::X, T::Button::Y, T::Button::B };
        for (int i = 0; i < n; i++)
        {
            const float w = i == 0 ? 300.f : 330.f, y = 948.f;
            const bool cur = i == view.choice, last = i == n - 1 && n > 1;
            const int f = i == 0 ? 0 : last ? 3 : std::min(i, 2);
            Slice(canvas, cur ? "btn_trade_300x76_sel" : last ? "btn_grey_330x76" : "btn_navy_330x76", x, y, 255, w);
            D::DrawSlice(canvas, faces[f], x + 49.f - 16.f, y + 38.f - 16.f);
            Txt(canvas, view.choices[i], x + 80.f, y + 38.f, cur ? D::OnGoldText(30.f) : D::Plate(30.f), D::Anchor::Mid, D::Align::Left,
                w - 80.f - 30.f);
            T::AddPromptHit(D::HitRect(x, y, w, 76.f), buttons[f]);
            x += w + 30.f;
        }
        canvas.Group(0);
    }

    // ------------------------------------------------------------------------------------------
    // 09 tconfirm: the offer at .35, the shade, the steps card (stepsModal, W 920, three steps)
    // ------------------------------------------------------------------------------------------

    void DrawOnlineTradeConfirm(UI::Canvas &canvas, const TradeConfirmView &view, const TradeOfferView *behind)
    {
        SD::Page(canvas, 709);
#if SD_COVER_MODALS
        // Over the game's trade layout like 08: covered first, so the faded cards and the card
        // never show the game's plates through them (modal bleed).
        D::Shade(canvas, D::ModalCover);
#endif
        const std::string partner = PartnerName(view.partner);
        s_fade = 0.35f;
        TradeHeader(canvas, view.partner);
        if (behind != nullptr) OfferCards(canvas, *behind);
        s_fade = 1.f;
        D::ModalShade(canvas);

        constexpr float CX = 500.f, CY = 297.f, CW = 920.f, CH = 426.f;
        SD::Enter(canvas, 705, Ent::From::Above, 50);
        Slice(canvas, "card_steps3_920x426", CX, CY);
        Txt(canvas, Lang::Fill(TR("online.tconfirm.title", "Trade {mine} for {theirs}?", "09 tconfirm: card title; {mine} and {theirs} Pokémon names. Max 40"),
                               { { "mine", view.mine }, { "theirs", view.theirs } }),
            CX + 48.f, CY + 50.f, D::Title(40.f), D::Anchor::Top, D::Align::Left, CW - 96.f);
        if (!view.evolvesTo.empty())
            Txt(canvas, Lang::Fill(TR("online.tconfirm.evolve", "{name}\xE2\x80\x99s {theirs} will evolve into {evo} when it arrives.",
                                      "09 tconfirm: card line; {name} partner, {theirs} their Pokémon, {evo} what it becomes. Max 64"),
                                   { { "name", partner }, { "theirs", view.theirs }, { "evo", view.evolvesTo } }),
                CX + 50.f, CY + 108.f, D::Sub(22.f), D::Anchor::Top, D::Align::Left, CW - 100.f);
        const std::string steps[3] = { TR("online.tconfirm.yes", "You said yes", "09 tconfirm: step 1 (done). Max 32"),
                                       Lang::Fill(TR("online.tconfirm.partner", "{name} is confirming", "09 tconfirm: step 2 (now). Max 32"), { { "name", partner } }),
                                       TR("online.tconfirm.starts", "The trade starts", "09 tconfirm: step 3 (next). Max 32") };
        static const char *const ticks[3] = { "tick_done_40", "tick_busy_40", "tick_todo_40" };
        for (int i = 0; i < 3; i++)
        {
            // The steps follow the handshake (HandshakeStep: 2 done, 1 busy, 0 not yet).
            const int st = HandshakeStep(view.phase, i);
            Slice(canvas, ticks[st == 2 ? 0 : st == 1 ? 1 : 2], CX + 48.f, CY + 168.f + 76.f * i);
            Txt(canvas, steps[i], CX + 110.f, CY + 188.f + 76.f * i, D::Step(st == 0), D::Anchor::Mid, D::Align::Left, 440.f);
            // The busy row's bar: from 15 % (§4), easing toward the phase's cap (HandshakeBar).
            if (st == 1) D::ProgressBar(canvas, CX + CW - 48.f - 300.f, CY + 168.f + 76.f * i + 14.f, view.percent / 100.f);
        }
        // crow(): the foot chip centred under the card, 26 below it.
        const std::string cancel = TR("online.tconfirm.cancel", "Cancel the trade", "09 tconfirm: B prompt under the card. Max 24");
        const float w = D::ChipWidth("button_B_32", cancel);
        Chip(canvas, CX + (CW - w) / 2.f, CY + CH + 26.f, "button_B_32", cancel, T::Button::B);
        canvas.Group(0);
    }

    // ------------------------------------------------------------------------------------------
    // 10 tsend: the bar over the game's 3D trade
    // ------------------------------------------------------------------------------------------

    void DrawOnlineTradeSend(UI::Canvas &canvas, const TradeSendView &view)
    {
        SD::Page(canvas, 710);
        TradeHeader(canvas, view.partner);
        const std::string partner = PartnerName(view.partner);
        constexpr float BX = 440.f, BY = 912.f, BW = 1040.f;
        SD::Enter(canvas, 701, Ent::From::Below, 100);
        Slice(canvas, "bar_send_1040x120", BX, BY);
        Disc(canvas, view.mine.type, 88, BX + 70.f, BY + 16.f, view.mine);
        Txt(canvas, T::Upper(Lang::Fill(TR("online.tsend.sending", "Sending to {name}", "10 tsend: small label (shown in capitals); {name} the partner. Max 24"),
                                        { { "name", partner } })),
            BX + 176.f, BY + 40.f, D::Label(22.f, 1.5f), D::Anchor::Top, D::Align::Left, 310.f);
        Txt(canvas, view.mine.name, BX + 176.f, BY + 74.f, D::Title(36.f), D::Anchor::Top, D::Align::Left, 310.f);
        // icon(I.trade, 60) at (500, 30): the still draws it at its 24-unit size (the svg isn't
        // scaled there), white.
        TradeIcon(canvas, BX + 500.f, BY + 30.f, 24.f, D::White);
        Disc(canvas, view.theirs.type, 88, BX + BW - 70.f - 88.f, BY + 16.f, view.theirs);
        Txt(canvas, TR("online.tsend.coming", "COMING TO YOU", "10 tsend: small label, capitals. Max 20"), BX + BW - 176.f, BY + 40.f,
            D::Label(22.f, 1.5f), D::Anchor::Top, D::Align::Right, 310.f);
        Txt(canvas, view.theirs.name, BX + BW - 176.f, BY + 74.f, D::Title(36.f), D::Anchor::Top, D::Align::Right, 310.f);
        canvas.Group(0);
    }

    // ------------------------------------------------------------------------------------------
    // 11 tevo: the card over the game's evolution scene
    // ------------------------------------------------------------------------------------------

    void DrawOnlineTradeEvolution(UI::Canvas &canvas, const TradeSendView &view)
    {
        SD::Page(canvas, 711);
        const std::string partner = PartnerName(view.partner);
        TradeHeader(canvas, view.partner,
                    Lang::Fill(TR("online.tevo.arrived", "{mon} arrived from {name}", "11 tevo: beside the header tab; {mon} the Pokémon, {name} the partner. Max 36"),
                               { { "mon", view.theirs.name }, { "name", partner } }));
        constexpr float CX = 48.f, CY = 842.f;
        SD::Enter(canvas, 701, Ent::From::Below, 100);
        Slice(canvas, "card_evo_1824x190", CX, CY);
        Disc(canvas, view.theirs.type, 130, CX + 40.f, CY + 30.f, view.theirs);
        Txt(canvas, Lang::Fill(TR("online.tevo.title", "What? {mon} is evolving!", "11 tevo: plate title; {mon} the Pokémon. Max 40"), { { "mon", view.theirs.name } }),
            CX + 204.f, CY + 64.f, D::Title(44.f), D::Anchor::Top, D::Align::Left, 1560.f);
        if (!view.evolvesTo.empty())
            Txt(canvas, Lang::Fill(TR("online.tevo.sub", "Traded from {name} \xC2\xB7 it evolves into {evo}", "11 tevo: plate line; {name} the partner, {evo} the evolution. Max 52"),
                                   { { "name", partner }, { "evo", view.evolvesTo } }),
                CX + 206.f, CY + 122.f, D::Sub(24.f), D::Anchor::Top, D::Align::Left, 1560.f);
        canvas.Group(0);
    }

    // ------------------------------------------------------------------------------------------
    // Plugin: reading
    // ------------------------------------------------------------------------------------------

    // Trade pane keys (Widescreen.hpp SetPaneWatch group 1), from the 17 Dec dumps
    // (screens 07-11, Thor and Mac). The trade box layout has two halves: the
    // top (Null_Visible_00, Player_00) is the partner's, the bottom (Null_Visible_01, Player) is
    // this player's. Why: in 11 the Thor's evolution says "Kadabra is evolving" and the Mac's 10
    // says its partner "sent over Haunter"; the Thor's _00 name is Kadabra and its _01 Haunter.
    // TODO(device): confirm with one more trade (swap the _00 / _01 keys if it is the other way).
    static const PaneKey TradeKeys[] = {
        { "TextName_00", "Null_Visible_00", nullptr },  // 07: the partner's highlighted Pokémon; 08: their offer
        { "Text_999_00", "Text_Lv_00", nullptr },       // its level ("40")
        { "TextComment_00", "Player_00", nullptr },     // the partner's line ("..." / "I'm going to offer ...")
        { "TextName_01", "Null_Visible_01", nullptr },  // this player's offer (the cursor's Pokémon)
        { "TextBox_2", "Null_Pos", nullptr },           // 08 "This Pokémon will be traded..."; 09 "Communicating..."
        { "TextBox_00", "All", "Message_L10" },         // 09: a game notice ("Attention! ..."): the game's own
        { "TextMsg_00", "Pos_Text", "Pos" },            // 10: "Sun sent over Haunter."
        { "TextBox_02", "Null_Text1", nullptr },        // 11: "Kadabra is evolving"
    };
    enum TradeKey : unsigned { KeyTheirName, KeyTheirLevel, KeyTheirComment, KeyMyName, KeyQuestion, KeyNotice, KeyDemo, KeyEvolving,
                               TradeKeyCount };
    // TODO(device): the scene of the game's 3D trade (NetEvent::TradeDemo; its message, KeyDemo,
    // only comes once the Pokémon is sent). 10 shows over it from its first frame once known.
    static const char *const TradeDemoScene = "TODO_TradeDemoScene";

    using LinkTrade::TradeScreen;

    static Mutex s_lock;
    static UI::SplitLayer s_layer;     // two half-height layers: no host scrim (UI/SplitLayer.hpp)
    static bool s_dirty = false;
    static TradeScreen s_screenNow = TradeScreen::None, s_screenDraw = TradeScreen::None;
    static TradeOfferView s_offerNow, s_offerDraw;
    static TradeConfirmView s_confirmNow, s_confirmDraw;
    static TradeSendView s_sendNow, s_sendDraw;
    static TradeBoxView s_boxNow, s_boxDraw;
    static bool s_linkTrade = false, s_boxActive = false;
#if SD_ONLINE_BOX_ICONS
    // The box, party and card icons wanted while the trade box shows (0 none), loaded two a frame.
    static constexpr u32 BoxWanted = BoxSlots + BoxPartySlots + 1;
    static u16 s_boxWanted[BoxWanted] = {};
    static bool s_boxAllReady = true;
    static u32 s_boxIdle = 1000;          // frames since the trade box last showed
#endif
    static std::string s_lastScene;
    static u32 s_boxTray = ~0u, s_boxCursor = ~0u, s_frames = 0, s_cardAt = 0;
    // The last offer pair (kept for 09-11, which no longer show the offers).
    static LinkTrade::TradeState s_flow;   // the pair of offers and how far its trade got (LinkTrade.hpp)
    static OnlineMonCard s_mine, s_theirs;
    static std::string s_offerDbg;

    // 09's handshake: the phase, when it began (osGetTime ms), the bar shown last.
    static Handshake s_shake = Handshake::None;
    static u64 s_shakeAt = 0;
    static float s_shakeShown = 0.f;

    // TODO(device): what tells this console that the partner said yes too. Nothing in the 17 Dec
    // dumps does; to log on both consoles during 09: KeyQuestion's text (does "Communicating..."
    // change?) and KeyTheirComment (Player_00 > TextComment_00). Until one is known this is false:
    // the card stays on step 2 ("{name} is confirming", its bar easing toward 60 %) until the
    // trade starts, and 10 then takes over. Never a step shown done that isn't.
    static bool TradePartnerConfirmed(const std::string &question, const std::string &theirComment)
    {
        (void)question;
        (void)theirComment;
        return false;
    }

    // The 09 view's phase and bar for this frame: a new phase starts its own clock; the bar never
    // goes back within one handshake (HandshakeBar).
    static void ShakeStep(Handshake phase, TradeConfirmView &view)
    {
        static u64 drawnAt = 0;
        const u64 now = osGetTime();
        const bool fresh = phase != s_shake;
        if (fresh)
        {
            if (s_shake == Handshake::None) s_shakeShown = 0.f;
            s_shake = phase;
            s_shakeAt = now;
        }
        // A new value at most once a second, or at once on a phase change. (The Design
        // bar has no tag for the host to ease by, so it steps.)
        if (fresh || now - drawnAt >= 1000)
        {
            drawnAt = now;
            s_shakeShown = HandshakeBar(phase, (u32)(now - s_shakeAt), s_shakeShown);
        }
        view.phase = phase;
        view.percent = (u8)(s_shakeShown * 100.f + 0.5f);
    }

    static std::string Utf8Units(const u16 *units, int max)
    {
        std::string out;
        for (int i = 0; i < max && units[i] != 0; i++)
        {
            const u16 c = units[i];
            if (c < 0x80) out += (char)c;
            else if (c < 0x800) { out += (char)(0xC0 | (c >> 6)); out += (char)(0x80 | (c & 0x3F)); }
            else { out += (char)(0xE0 | (c >> 12)); out += (char)(0x80 | ((c >> 6) & 0x3F)); out += (char)(0x80 | (c & 0x3F)); }
        }
        return out;
    }

    // A card from a Pokémon of this console (07's highlighted one, later 08's "You offer").
    static OnlineMonCard CardFrom(const Pk7 &m)
    {
        OnlineMonCard c;
        if (m.species == 0 || m.form == Pk7Form::Invalid) return c;
        c.mon.name = m.isEgg ? std::string(TR("mon.egg", "Egg", "Name shown for an Egg. Max 10")) : Utf8Units(m.nickname, 12);
        if (c.mon.name.empty()) c.mon.name = SpeciesName(m.species);
        c.mon.level = m.level;
        c.mon.gender = m.gender;
        c.mon.shiny = m.shiny;
        c.mon.egg = m.isEgg;
        c.species = m.species;
        c.form = m.altForm;
        c.itemId = m.heldItem;
        c.pid = m.personality;
        if (m.isEgg) return c;
        c.ball = m.ball;
        // A box Pok�mon has no party stats: its level from EXP (07 / "You offer" had none, owner
        // 19 Dec "why no levels").
        if (c.mon.level == 0) c.mon.level = SpeciesLevel(m.species, m.altForm, m.exp);
        if (SpeciesTypes(m.species, m.altForm, c.types)) c.mon.type = c.types[0];
        c.nature = NatureName(m.nature);
        // The summary's message file is only cached while a summary is open: the game's own
        // ability names from the RomFS otherwise (07 showed a dash, gate 18 Dec).
        c.ability = CachedLine(SummaryAbilityDat, m.ability);
        if (c.ability.empty()) c.ability = UI::AssetAbilityName(m.ability);
        c.item = m.heldItem != 0 ? ItemName(m.heldItem) : std::string(TR("online.card.none", "None", "Online trade card: no held item. Max 12"));
        c.ot = Utf8Units(m.otName, 12);
        for (int i = 0; i < 4; i++)
        {
            if (m.moves[i] == 0) continue;
            c.moves[i] = UI::AssetMoveName(m.moves[i]);
            const UI::MoveInfo info = UI::AssetMove(m.moves[i]);
            c.moveTypes[i] = info.valid ? info.type : 0xFF;
        }
        // It evolves on the partner's side (whose species is not known here: no Karrablast/Shelmet pair).
        const TradeEvo evo = TradeEvolution(m.species, m.altForm, m.heldItem, 0);
        if (evo.species != 0) c.evolvesTo = SpeciesName(evo.species);
#if SD_ONLINE_BOX_ICONS
        c.mon.icon = UI::Icons::Index(m.species, m.altForm, m.gender < 2 ? m.gender : 0, m.isEgg);   // an egg: the egg icon
#else
        c.mon.icon = UI::Icons::Index(m.species, m.altForm, m.gender < 2 ? m.gender : 0, false);
#endif
        return c;
    }

    // A species by its name, for the partner's offer (the layout shows a name, not a number); 0
    // for a nickname.
    static u16 SpeciesByName(const std::string &name)
    {
        static std::vector<std::string> names;
        if (names.empty())
        {
            names.resize(808);
            for (u16 s = 1; s <= 807; s++) names[s] = SpeciesName(s);
            if (names[25].empty()) { names.clear(); return 0; }   // the message file isn't up yet
        }
        for (u16 s = 1; s < (u16)names.size(); s++)
            if (names[s] == name) return s;
        return 0;
    }

    // --- Alola Edge / Honeycomb (OnlineTradeStyled.cpp) ---

    static LinkTimes s_times;                        // under s_lock
    static std::vector<T::PromptHit> s_hints;        // the button hints as drawn, under s_lock
    static std::vector<T::RowHit> s_rows;            // the answers of the window over the box, likewise (the current look's; the new ones have hints)
    static u32 s_hintsFor = 0;                       // the question (QuestionNow) of the picture they were drawn on, likewise
    static volatile bool s_takesTaps = false;

    static LinkTimes::Shown SeenNow(TradeScreen screen)
    {
        LinkTimes::Shown s;
        s.page = (int)screen;
        if (screen == TradeScreen::Box) { s.cursor = (int)s_boxNow.cursor; s.window = !s_boxNow.choices.empty(); s.choice = s_boxNow.choice; }
        else if (screen == TradeScreen::Offer) s.cursor = s_offerNow.choices.empty() ? -1 : s_offerNow.choice;
        return s;
    }

    // What the player is asked: the page, the question over it, what is offered, and the look it is in (its hints stand elsewhere
    // in another). Under s_lock.
    static u32 QuestionNow(void)
    {
        u32 key = 1 + (u32)s_screenDraw;
        key = (key ^ (Screens::PlazaIsStyled() ? Screens::PlazaLookKey() : 0u)) * 16777619u;
        if (s_screenDraw == TradeScreen::Box)
        {
            key = TapGuard::Of(s_boxDraw.ask, key);
            for (const std::string &c : s_boxDraw.choices) key = TapGuard::Of(c, key);
        }
        if (s_screenDraw == TradeScreen::Offer)
            for (const OnlineMonCard *c : { &s_offerDraw.theirs, &s_offerDraw.mine })      // a Magikarp for a Magikarp is another offer too
                key = (TapGuard::Of(c->mon.name, key) ^ c->pid) * 16777619u + (u32)c->mon.level;
        return key;
    }

    static constexpr u32 TouchOwner = 1u << 21;     // CursorHideTouch (OnlineBattle has 1 << 20)
    static u32 s_free = 0;          // frames the game's own touch screen stays open for an answer of ours

    void OnlineTradeFreeTouch(void)
    {
        s_free = 20;
        CursorHideTouch(TouchOwner, false);
    }

    // Taps on the button hints (phones, Mac): as if the button were pressed. On both offers' page the hints are the answers
    // themselves: Trade goes through the game's cursor, wherever that is, the others through the game's own buttons. The current
    // look's window over the box has no hints: its answers take the tap, through the game's cursor as well.
    // A tap counts only on a picture drawn for the question asked now: not on the last page's, nor on the last look's before the
    // new one is drawn (a new look is a new question), and not in the first 0.4 s of that picture. And a question takes one answer
    // by tap: the same offer, or the same window over the box, takes no second one until it has gone and come back.
    static void Taps(void)
    {
        static PromptTaps s_taps;
        static AnswerTap s_trade;       // Trade, or an answer of the window over the box
        static u32 s_tradeFor = 0;      // the two Pokémon that tap said yes to, or what that window asked
        static int s_answer = 0;        // X, Y or B there, until the finger is off
        static u32 s_answerFor = 0;     // what that was asked
        static bool s_answered = false; // a tap has answered s_answeredFor
        static u32 s_answeredFor = 0;
        s_lock.Lock();
        const std::vector<T::PromptHit> hits = s_screenDraw != TradeScreen::None ? s_hints : std::vector<T::PromptHit>();
        const std::vector<T::RowHit> rows = s_screenDraw != TradeScreen::None ? s_rows : std::vector<T::RowHit>();
        const u32 question = QuestionNow();
        const bool drawn = s_hintsFor == question;
        s_lock.Unlock();
        if (s_answered && question != s_answeredFor) s_answered = false;
        if (s_free > 0) s_free--;
        // Under a card of the game's (OnlineFlow.cpp) the taps are the card's.
        const bool takes = (!hits.empty() || !rows.empty()) && s_free == 0 && GetPanelMode() == PanelMode::Off && !OnlinePlazaShown() && !OnlineFlowShown() && UI::Record::HostTapsOnPicture();
        s_takesTaps = takes;
        CursorHideTouch(TouchOwner, takes);
        u32 tx = 0, ty = 0;
        const bool touching = CaptureRealTouch(tx, ty);
        float x = 0.f, y = 0.f;
        if (touching) TouchToLayer(tx, ty, x, y);
        T::Button b;
        // Until then the hints are none, and the 0.4 s start again once it is.
        const bool tapped = s_taps.Step(takes, touching, x, y, drawn ? hits : std::vector<T::PromptHit>(), drawn ? question : ~question, (u32)osGetTime(), b);
        const bool offer = takes && s_screenNow == TradeScreen::Offer;
        const bool window = takes && s_screenNow == TradeScreen::Box;
        // What the player answers here: both offers, or the window over the box.
        const bool asks = offer || (window && !s_boxNow.choices.empty());
        if (!offer) s_answer = 0;
        const std::vector<std::string> &list = offer ? s_offerNow.choices : s_boxNow.choices;
        switch (s_trade.Step((offer || window) && !list.empty() && question == s_tradeFor, offer ? s_offerNow.choice : s_boxNow.choice, (int)list.size()))
        {
        case AnswerTap::Press::Up: ButtonsPress(Key::DPadUp, AnswerTap::PressFrames); break;
        case AnswerTap::Press::Down: ButtonsPress(Key::DPadDown, AnswerTap::PressFrames); break;
        case AnswerTap::Press::A: ButtonsPress(Key::A, AnswerTap::PressFrames); s_answered = true; s_answeredFor = s_tradeFor; break;
        default: break;
        }
        if (s_answer != 0 && !touching)
        {
            // Once the finger is off, or the game would see it held on its own button; never for an offer that came up under it.
            const int answer = s_answer;
            s_answer = 0;
            if (question != s_answerFor) return;
            OnlineTradeFreeTouch();
            s_answered = true; s_answeredFor = question;
            OnlineFlowTradeAnswer(answer);
            return;
        }
        if (s_trade.Active() || (asks && s_answered)) return;
        if (window && !s_boxNow.choices.empty() && drawn && s_taps.Tapped())
        {
            const int row = T::HitRow(rows, (s32)x, (s32)y);
            if (row >= 0) { s_trade.Start(row, true); s_tradeFor = question; return; }
        }
        if (!tapped) return;
        if (offer)
        {
            if (b == T::Button::A) { s_trade.Start(0, true); s_tradeFor = question; }
            else { s_answer = b == T::Button::X ? 1 : b == T::Button::Y ? 2 : 3; s_answerFor = question; }
            return;
        }
        const u32 key = b == T::Button::A ? (u32)Key::A : b == T::Button::B ? (u32)Key::B : b == T::Button::Y ? (u32)Key::Y
                      : b == T::Button::L ? (u32)Key::L : b == T::Button::R ? (u32)Key::R : 0u;
        if (key == 0) return;
        ButtonsPress(key, 3);
        if (asks) { s_answered = true; s_answeredFor = question; }
    }

    static void Publish(TradeScreen screen)
    {
        s_lock.Lock();
        s_times.See(SeenNow(screen), (u32)osGetTime());
        bool changed = screen != s_screenDraw;
        switch (screen)
        {
        case TradeScreen::Offer: changed = changed || !(s_offerDraw == s_offerNow); s_offerDraw = s_offerNow; break;
        case TradeScreen::Confirm: changed = changed || !(s_confirmDraw == s_confirmNow); s_confirmDraw = s_confirmNow; break;
        case TradeScreen::Send:
        case TradeScreen::Evolve: changed = changed || !(s_sendDraw == s_sendNow); s_sendDraw = s_sendNow; break;
        case TradeScreen::Box: changed = changed || !(s_boxDraw == s_boxNow); s_boxDraw = s_boxNow; break;
        default: break;
        }
        s_screenNow = screen;
        if (changed)
        {
            s_screenDraw = screen;
            s_dirty = true;
        }
        if (screen == TradeScreen::None) { s_hints.clear(); s_rows.clear(); }
        s_lock.Unlock();
        Taps();
    }

    // --- `online preview` samples (data.js: Charjabug <-> Machoke) ---
    static OnlineMonCard SampleCard(bool mine)
    {
        OnlineMonCard c;
        if (mine)
        {
            c.mon.name = "Charjabug"; c.mon.level = 18; c.mon.gender = 0; c.species = 737;
            c.types[0] = 6; c.types[1] = 12; c.nature = "Calm"; c.ability = "Battery"; c.item = "None"; c.ot = "Elio";
            const char *moves[4] = { "Bug Bite", "Spark", "Mud-Slap", "Acrobatics" };
            const u8 types[4] = { 6, 12, 4, 2 };
            for (int i = 0; i < 4; i++) { c.moves[i] = moves[i]; c.moveTypes[i] = types[i]; }
        }
        else
        {
            c.mon.name = "Machoke"; c.mon.level = 31; c.mon.gender = 0; c.species = 67;
            c.types[0] = 1; c.nature = "Brave"; c.ability = "Guts"; c.item = "None"; c.ot = "Kai";
            const char *moves[4] = { "Karate Chop", "Revenge", "Rock Slide", "Bulk Up" };
            const u8 types[4] = { 1, 1, 5, 1 };
            for (int i = 0; i < 4; i++) { c.moves[i] = moves[i]; c.moveTypes[i] = types[i]; }
            const TradeEvo evo = TradeEvolution(c.species, 0, 0, 737);
            c.evolvesTo = evo.species == TradeIds::Machamp ? "Machamp" : "";
        }
        c.mon.type = c.types[0];
        c.mon.icon = UI::Icons::Index(c.species, 0, 0, false);
        bool ready = false;
        std::vector<std::string> ignored;
        UI::Icons::LoadAndCheck(&c.mon.icon, &ready, 1, ignored);
        c.mon.iconReady = ready;
        return c;
    }

    static bool UpdatePreview(const std::string &p)
    {
        if (p == "tpick")
        {
            s_boxNow = TradeBoxView();
            s_boxNow.boxName = "Box 1";
            const char *names[6] = { "Hoxogun", "Torracat", "Brionne", "Charjabug", "Noibat", "Yungoos" };
            const u16 species[6] = { 723, 726, 729, 737, 714, 734 };
            const int levels[6] = { 20, 19, 18, 18, 16, 15 };
            const u8 types[6] = { 11, 9, 10, 6, 2, 0 };
            u16 icons[6];
            bool ready[6] = {};
            for (int i = 0; i < 6; i++)
            {
                s_boxNow.party[i].name = names[i];
                s_boxNow.party[i].level = levels[i];
                s_boxNow.party[i].type = types[i];
                s_boxNow.party[i].icon = icons[i] = UI::Icons::Index(species[i], 0, 0, false);
            }
            std::vector<std::string> ignored;
            UI::Icons::LoadAndCheck(icons, ready, 6, ignored);
            for (int i = 0; i < 6; i++) s_boxNow.party[i].iconReady = ready[i];
            for (u32 i = 0; i < BoxSlots; i++) s_boxNow.slotType[i] = i < 11 ? (u8)((i * 7) % 18) : 0xFF;
            s_boxNow.cursor = BoxSlots + 3;
            s_boxNow.haveCard = true;
            s_boxNow.card = SampleCard(true);
            s_boxNow.partner = "Kai";
            s_boxNow.partnerStatus = "Kai is choosing what to offer";
            Publish(TradeScreen::Box);
            return true;
        }
#if SD_ONLINE_BOX_ICONS
        if (p == "tbox")
        {
            // The box itself (cursor in it), a full row of forms, a shiny, an egg and
            // gaps: the icons come in two a frame, the type dot standing in until each is decoded.
            s_boxNow = TradeBoxView();
            s_boxNow.boxName = "Box 1";
            struct Cell { u16 species; u8 form, gender, mark, type; };
            static const Cell cells[] = {
                { 25, 0, 0, 0, 12 }, { 25, 0, 1, 0, 12 }, { 26, 1, 0, 0, 12 }, { 745, 1, 0, 0, 5 }, { 745, 2, 0, 0, 5 }, { 778, 0, 2, 0, 13 },
                { 37, 1, 1, 0, 14 }, { 133, 0, 0, BoxMarkShiny, 0 }, { 0, 0, 0, 0, 0xFF }, { 172, 0, 0, BoxMarkEgg, 0 }, { 800, 0, 2, 0, 13 }, { 0, 0, 0, 0, 0xFF },
                { 723, 0, 0, 0, 11 }, { 726, 0, 0, 0, 9 }, { 729, 0, 1, 0, 10 }, { 737, 0, 0, 0, 6 }, { 714, 0, 1, 0, 2 }, { 734, 0, 0, 0, 0 },
            };
            for (u32 i = 0; i < BoxSlots; i++)
            {
                const Cell c = i < sizeof(cells) / sizeof(cells[0]) ? cells[i] : Cell{ 0, 0, 0, 0, 0xFF };
                s_boxNow.slotType[i] = c.species ? c.type : 0xFF;
                s_boxNow.slotMark[i] = c.mark;
                s_boxWanted[i] = s_boxNow.slotIcon[i] = c.species ? UI::Icons::Index(c.species, c.form, c.gender < 2 ? c.gender : 0, (c.mark & BoxMarkEgg) != 0) : 0;
            }
            for (u32 i = BoxSlots; i < BoxWanted; i++) s_boxWanted[i] = 0;
            UI::Icons::Reserve(UI::Icons::MaxIcons);
            bool ready[BoxWanted] = {};
            std::vector<std::string> ignored;
            UI::Icons::LoadAndCheck(s_boxWanted, ready, BoxWanted, ignored);
            for (u32 i = 0; i < BoxSlots; i++) s_boxNow.slotReady[i] = ready[i];
            s_boxNow.cursor = 7;
            s_boxNow.haveCard = true;
            s_boxNow.card = SampleCard(true);
            s_boxNow.partner = "Kai";
            s_boxNow.partnerStatus = "Kai is choosing what to offer";
            Publish(TradeScreen::Box);
            return true;
        }
#endif
        if (p == "offer")
        {
            s_offerNow = TradeOfferView();
            s_offerNow.mine = SampleCard(true);
            s_offerNow.theirs = SampleCard(false);
            s_offerNow.partner = "Kai";
            s_offerNow.partnerReady = true;
            s_offerNow.choices = { "Trade", "Check Yours", "Check Partner\xE2\x80\x99s", "Cancel" };
            s_offerNow.choice = 0;
            Publish(TradeScreen::Offer);
            return true;
        }
        if (p == "tconfirm")
        {
            // The handshake on a loop, to check the bar on the device: 6 s sent, 3 s confirmed,
            // 1 s starting (a real 09 only reaches "confirmed" once its TODO is known).
            static u64 start = 0;
            const u64 now = osGetTime();
            if (s_screenNow != TradeScreen::Confirm || start == 0) { start = now; s_shake = Handshake::None; }
            const u32 at = (u32)((now - start) % 10000);
            s_confirmNow = TradeConfirmView{ "Charjabug", "Machoke", "Machamp", "Kai" };
            // The offer it dims behind it.
            TradeOfferView behind;
            behind.mine = SampleCard(true);
            behind.theirs = SampleCard(false);
            behind.partner = "Kai";
            behind.partnerReady = true;
            s_lock.Lock();
            s_offerNow = s_offerDraw = behind;
            s_lock.Unlock();
            const Handshake phase = at < 6000 ? Handshake::Sent : at < 9000 ? Handshake::Confirmed : Handshake::Starting;
            if (phase == Handshake::Sent && s_shake == Handshake::Starting) s_shake = Handshake::None;   // the loop restarts
            ShakeStep(phase, s_confirmNow);
            Publish(TradeScreen::Confirm);
            return true;
        }
        if (p == "tsend" || p == "tevo")
        {
            s_sendNow = TradeSendView();
            s_sendNow.mine = SampleCard(true).mon;
            s_sendNow.theirs = SampleCard(false).mon;
            s_sendNow.partner = "Kai";
            s_sendNow.evolvesTo = "Machamp";
            Publish(p == "tsend" ? TradeScreen::Send : TradeScreen::Evolve);
            return true;
        }
        return false;
    }

    static std::string Watched(unsigned key)
    {
        std::string text;
        PaneWatchText(1, key, text);
        return RealName(text) ? text : std::string();
    }

    void OnlineTradeUpdate(u32 sceneManager, const std::string &scene)
    {
        s_frames++;
#if SD_ONLINE_BOX_ICONS
        // The icon room back a second after the box went (nothing of it can still be on screen).
        if (s_boxActive) s_boxIdle = 0;
        else if (s_boxIdle < 1000 && ++s_boxIdle == 30) UI::Icons::Reserve(0);
#endif
        const bool plaza = OnlineInPlaza();
        if (scene != s_lastScene)
        {
            if (scene == "FieldRo") { s_linkTrade = false; LinkTrade::TradeLeft(s_flow); }
            s_lastScene = scene;
        }
        const std::string &preview = OnlinePreview();
        if (!preview.empty() && UpdatePreview(preview))
        {
            s_boxActive = false;
            return;
        }

        // A few name compares per layout pane, only in the Plaza: the trade box is the Box scene
        // with the trade layout's two halves (GTS and Wonder Trade aren't in the Plaza's flow).
        SetPaneWatch(1, TradeKeys, plaza || s_linkTrade ? (unsigned)TradeKeyCount : 0);
        std::string probe;
        if (plaza && scene == "Box" && (PaneWatchText(1, KeyTheirName, probe) || PaneWatchText(1, KeyMyName, probe)))
            s_linkTrade = true;
        if (!s_linkTrade || !UI::Record::HostActive())
        {
            s_boxActive = false;
            Publish(TradeScreen::None);
            return;
        }
        const std::string partner = OnlinePartner();

        // The partner's line: "..." while they choose, "I'm going to offer ..." once they have.
        const std::string theirComment = Watched(KeyTheirComment);
        const bool theyOffered = !theirComment.empty() && theirComment.find_first_not_of(". \xE2\x80\xA6") != std::string::npos;
        std::string status;
        if (!theirComment.empty())
            status = theyOffered ? theirComment
                                 : Lang::Fill(TR("online.tpick.choosing", "{name} is choosing what to offer", "07 tpick: what the partner is doing. Max 40"),
                                              { { "name", PartnerName(partner) } });

        // 07: the game's box in the link trade (cursor, box, the screen's own party; Box.hpp).
        const BoxView game = scene == "Box" ? ReadBoxView(sceneManager) : BoxView();
        s_boxActive = game.valid;
        if (s_boxActive)
        {
            // Re-read on a move or a box turn, else twice a second (30 box Pokémon decoded).
            if (game.tray != s_boxTray || game.cursor != s_boxCursor || s_frames - s_cardAt >= 30)
            {
                s_boxTray = game.tray;
                s_boxCursor = game.cursor;
                s_cardAt = s_frames;
                const BoxStorage storage = ReadBoxStorage();
                s_boxNow.boxName = BoxName(storage, game.tray);
                s_boxNow.cursor = game.cursor;
                for (u32 i = 0; i < BoxSlots; i++)
                {
                    const Pk7 m = ReadBoxMon(storage, game.tray, i);
                    u8 types[2] = { 0xFF, 0xFF };
                    s_boxNow.slotType[i] = m.species == 0 || m.form == Pk7Form::Invalid ? 0xFF
                                           : m.isEgg || !SpeciesTypes(m.species, m.altForm, types) ? 0 : types[0];
#if SD_ONLINE_BOX_ICONS
                    const bool here = s_boxNow.slotType[i] != 0xFF;
                    s_boxNow.slotIcon[i] = here ? UI::Icons::Index(m.species, m.altForm, m.gender < 2 ? m.gender : 0, m.isEgg) : 0;
                    s_boxNow.slotMark[i] = (u8)(here && m.shiny && !m.isEgg ? BoxMarkShiny : 0) | (u8)(here && m.isEgg ? BoxMarkEgg : 0);
                    s_boxWanted[i] = s_boxNow.slotIcon[i];
#endif
                }
                Pk7 party[BoxPartySlots];
                u16 icons[BoxPartySlots + 1] = {};
                for (u32 i = 0; i < BoxPartySlots; i++)
                {
                    party[i] = game.partyValid && game.party[i] != 0 ? ReadParam(game.party[i]) : Pk7();
                    s_boxNow.party[i] = OnlineMon();
                    if (party[i].species == 0 || party[i].form == Pk7Form::Invalid) continue;
                    const OnlineMonCard c = CardFrom(party[i]);
                    s_boxNow.party[i] = c.mon;
                    icons[i] = c.mon.icon;
                }
                const Pk7 mon = game.cursor < BoxSlots ? ReadBoxMon(storage, game.tray, game.cursor)
                              : game.cursor < BoxSlots + BoxPartySlots ? party[game.cursor - BoxSlots] : Pk7();
                s_boxNow.haveCard = mon.species != 0 && mon.form != Pk7Form::Invalid;
                s_boxNow.card = s_boxNow.haveCard ? CardFrom(mon) : OnlineMonCard();
                icons[BoxPartySlots] = s_boxNow.card.mon.icon;
#if SD_ONLINE_BOX_ICONS
                for (u32 i = 0; i <= BoxPartySlots; i++) s_boxWanted[BoxSlots + i] = icons[i];
                s_boxAllReady = false;          // checked (and loaded) below, every frame until all are in
#else
                bool ready[BoxPartySlots + 1] = {};
                std::vector<std::string> ignored;
                UI::Icons::LoadAndCheck(icons, ready, BoxPartySlots + 1, ignored);
                for (u32 i = 0; i < BoxPartySlots; i++) s_boxNow.party[i].iconReady = ready[i];
                s_boxNow.card.mon.iconReady = ready[BoxPartySlots];
#endif
                if (s_boxNow.haveCard) s_mine = s_boxNow.card;    // the offer is the one the cursor is on
            }
#if SD_ONLINE_BOX_ICONS
            // Room for all 37 while the box shows; two decoded a frame (the service's limit) until
            // all are in (about 19 frames for a full box), each shown as soon as it is.
            UI::Icons::Reserve(UI::Icons::MaxIcons);
            if (!s_boxAllReady)
            {
                bool ready[BoxWanted] = {};
                std::vector<std::string> ignored;
                UI::Icons::LoadAndCheck(s_boxWanted, ready, BoxWanted, ignored);
                bool all = true;
                for (u32 i = 0; i < BoxWanted; i++) all &= s_boxWanted[i] == 0 || ready[i];
                for (u32 i = 0; i < BoxSlots; i++) s_boxNow.slotReady[i] = ready[i];
                for (u32 i = 0; i < BoxPartySlots; i++) s_boxNow.party[i].iconReady = ready[BoxSlots + i];
                s_boxNow.card.mon.iconReady = ready[BoxSlots + BoxPartySlots];
                if (s_boxNow.haveCard) s_mine.mon.iconReady = s_boxNow.card.mon.iconReady;
                s_boxAllReady = all;
            }
#endif
            s_boxNow.partner = partner;
            s_boxNow.partnerStatus = status;
            s_boxNow.choices.clear();
            s_boxNow.choice = -1;
            if (!FieldChoices(s_boxNow.choices, s_boxNow.choice)) s_boxNow.choices.clear();
            s_boxNow.ask.clear();
            if (s_boxNow.choices.size() == 2)
            {
                // Two answers over the box: the game asks something (the quit question). That is a
                // normal way out, not a lost link (OnlinePlaza's lost card, gate 18 Dec), and its
                // question goes over the answers.
                OnlineFlowNoteBoxNotice();
                OnlineNativeText t;
                if (OnlineNativeRead(t))
                    s_boxNow.ask = !t.block.empty() ? t.block : t.line1b.empty() ? t.line1a : t.line1a + " " + t.line1b;
            }
        }

        // 08: both offers and the game's four answers (Trade / Check Yours / Check Partner's /
        // Cancel); 07b's three (Trade / Summary / Cancel) stay a card over 07.
        const std::string theirName = Watched(KeyTheirName), myName = Watched(KeyMyName);
        std::string question, notice, demo, evolving;
        const bool asked = PaneWatchText(1, KeyQuestion, question) && RealName(question);
        PaneWatchText(1, KeyNotice, notice);
        PaneWatchText(1, KeyDemo, demo);
        PaneWatchText(1, KeyEvolving, evolving);
        std::vector<std::string> choices;
        int choice = -1;
        const bool list = FieldChoices(choices, choice) && !choices.empty();
        LinkTrade::TradeIn in;
        in.boxScene = scene == "Box";
        in.offerList = !theirName.empty() && list && choices.size() == 4;
        in.choice = choice;
        in.asked = asked;
        in.list = list;
        in.notice = !notice.empty();
        in.boxActive = s_boxActive;
        in.evolving = !evolving.empty();
        in.demo = scene == TradeDemoScene || !demo.empty();
        const TradeScreen screen = LinkTrade::PickTrade(in, s_flow, SD_LINK_TRADE_FIX != 0);
        const LinkTrade::TheirCard step = LinkTrade::TheirCardStep(s_flow.theirs, screen == TradeScreen::Offer,
                                                                   theirName == s_theirs.mon.name, !s_theirs.nature.empty(),
                                                                   SD_LINK_TRADE_FIX != 0);
        if (screen == TradeScreen::Offer)
        {
            if (step == LinkTrade::TheirCard::StartOver)
            {
                OnlineMonCard theirs;
                theirs.mon.name = theirName;
                theirs.species = SpeciesByName(theirName);
                if (theirs.species != 0)
                {
                    if (SpeciesTypes(theirs.species, 0, theirs.types)) theirs.mon.type = theirs.types[0];
                    theirs.mon.icon = UI::Icons::Index(theirs.species, 0, 0, false);
                    // Its held item isn't on the layout: only an evolution that needs none, and an
                    // Everstone can't be ruled out, so the chip is left to Kadabra (which evolves
                    // anyway). TODO(device): the partner's PK7 (item, nature, moves); until then
                    // their card shows name, level and types only.
                    const TradeEvo held = TradeEvolution(theirs.species, 0, TradeIds::Everstone, s_mine.species);
                    if (held.species != 0) theirs.evolvesTo = SpeciesName(held.species);
                }
                s_theirs = theirs;
            }
            // The partner's whole Pokémon: the link trade's box work holds both offers (gate 18
            // Dec); theirs is the one named on screen that isn't ours. Read until found.
            if (s_theirs.nature.empty())
            {
                // Console: why their card has no details (`online status`, gate 18 Dec).
                char dbg[160];
                std::snprintf(dbg, sizeof(dbg), "; offer read: valid %d party %d", game.valid ? 1 : 0, game.partyValid ? 1 : 0);
                s_offerDbg = dbg;
                for (u32 i = 0; i < BoxView::OfferSlots && game.valid; i++)
                    if (game.offer[i] != 0)
                    {
                        const Pk7 d = ReadParam(game.offer[i]);
                        s_offerDbg += " [" + std::to_string(d.species) + " '" + Utf8Units(d.nickname, 12) + "']";
                    }
            }
            if (step != LinkTrade::TheirCard::Keep && game.valid)
                for (u32 i = 0; i < BoxView::OfferSlots; i++)
                {
                    if (game.offer[i] == 0) continue;
                    const Pk7 m = ReadParam(game.offer[i]);
                    if (m.species == 0 || m.form == Pk7Form::Invalid || m.isEgg) continue;
                    // Both offers named alike (Ditto for Ditto): theirs is the one that isn't
                    // ours by its PID; without ours known, their card keeps name, level and types.
                    if (theirName == myName && (s_mine.pid == 0 || m.personality == s_mine.pid)) continue;
                    if (!s_theirs.nature.empty() && m.personality == s_theirs.pid) break;   // the one shown
                    OnlineMonCard full = CardFrom(m);
                    if (full.mon.name != theirName) continue;
                    full.evolvesTo = s_theirs.evolvesTo;
                    const TradeEvo evo = TradeEvolution(m.species, m.altForm, m.heldItem, s_mine.species);
                    if (evo.species != 0) full.evolvesTo = SpeciesName(evo.species);
                    if (!full.mon.iconReady && s_theirs.mon.icon == full.mon.icon) full.mon.iconReady = s_theirs.mon.iconReady;
                    s_theirs = full;
                    break;
                }
            s_theirs.mon.level = std::atoi(Watched(KeyTheirLevel).c_str());
            if (s_theirs.mon.icon != 0 && !s_theirs.mon.iconReady)
            {
                bool ready = false;
                std::vector<std::string> ignored;
                UI::Icons::LoadAndCheck(&s_theirs.mon.icon, &ready, 1, ignored);
                s_theirs.mon.iconReady = ready;
            }
            OnlineMonCard mine = s_mine;
            if (!myName.empty() && myName != mine.mon.name)
            {
                // Not the cursor's Pokémon (shouldn't happen): its name alone, never a wrong card.
                mine = OnlineMonCard();
                mine.mon.name = myName;
            }
            // Our chip again, now with the partner's species (Karrablast for Shelmet and back).
            if (mine.evolvesTo.empty() && mine.species != 0 && s_theirs.species != 0)
            {
                const TradeEvo evo = TradeEvolution(mine.species, mine.form, mine.itemId, s_theirs.species);
                if (evo.species != 0) mine.evolvesTo = SpeciesName(evo.species);
            }
            s_mine = mine;
            s_offerNow.mine = mine;
            s_offerNow.theirs = s_theirs;
            s_offerNow.partner = partner;
            s_offerNow.partnerReady = theyOffered;
            s_offerNow.choices = choices;
            s_offerNow.choice = choice;
        }
        else if (screen == TradeScreen::Confirm)
        {
            // 09: "Trade" picked, the game says it is communicating (a game notice stays the game's).
            // The bar starts here, when the yes has really gone out.
            s_confirmNow = TradeConfirmView{ s_mine.mon.name, s_theirs.mon.name, s_theirs.evolvesTo, partner };
            ShakeStep(TradePartnerConfirmed(question, theirComment) ? Handshake::Confirmed : Handshake::Sent, s_confirmNow);
        }
        else if (screen == TradeScreen::Evolve)
        {
            // 11: the received Pokémon evolves; what into is known only when the offer said so.
            s_sendNow = TradeSendView{ s_mine.mon, s_theirs.mon, partner, s_theirs.evolvesTo };
        }
        else if (screen == TradeScreen::Send)
            s_sendNow = TradeSendView{ s_mine.mon, s_theirs.mon, partner, std::string() };
        // The game's status page (Summary in 07, Check Yours / Partner's in 08) is the HD details
        // page's (BoxDetails.cpp); 07 / 08 hid it (gate 18 Dec).
        // Out of 09 (the trade started, or the game went back to the offer): the next yes starts
        // a new handshake from 15 %.
        if (screen != TradeScreen::Confirm) s_shake = Handshake::None;
        Publish(BoxDetailsShown() ? TradeScreen::None : screen);
    }

    bool OnlineTradeBoxActive(void) { return s_boxActive; }
    bool OnlineTradeShown(void) { return s_screenNow != TradeScreen::None; }
    bool OnlineTradeTakesTaps(void) { return s_takesTaps; }
    // Never under the page about one Pokemon: in that page's first frame this still said yes, and 08's keys were given up for good.
    bool OnlineTradeOfferShown(void) { return s_screenNow == TradeScreen::Offer && !BoxDetailsShown(); }
    u32 OnlineTradeOfferKey(void)
    {
        const OnlineMonCard &c = s_offerNow.theirs;
        return (TapGuard::Of(c.mon.name, 1) ^ c.pid) * 16777619u + (u32)c.mon.level;
    }
    int OnlineTradePartySlot(void)
    {
        if (s_screenNow != TradeScreen::Box || !s_boxActive || !s_boxNow.choices.empty()) return -1;
        const u32 c = s_boxNow.cursor;
        return c >= BoxSlots && c < BoxSlots + BoxPartySlots ? (int)(c - BoxSlots) : -1;
    }

    bool OnlineTradeOnScreen(const Screen &screen)
    {
        if (!screen.IsTop) return false;
        if (!UI::Record::HostActive())
        {
            s_layer.Hide();
            return false;
        }
        if (!s_lock.TryLock())
        {
            if (s_screenDraw == TradeScreen::None)
                s_layer.Hide();
            else
            {
                const UI::Surface fb = SurfaceFromScreen(screen);
                s_layer.wide = true;   // design px across the whole 16:9 picture (UI/Design.hpp)
                const bool styled = Screens::PlazaIsStyled(), honey = Screens::PlazaIsHoney();
                const Screens::LinkClock clock = styled ? s_times.Clock((u32)osGetTime()) : Screens::LinkClock();
                const bool again = s_times.Again(styled, clock);
                // The last offer stays behind the yes, dimmed (index.html S.tconfirm).
                const TradeOfferView *behind = s_offerDraw.mine.mon.name.empty() ? nullptr : &s_offerDraw;
                s_layer.Present(fb, s_dirty || again, 0, [&](UI::Canvas &canvas, int half)
                {
                    // Both halves lay out the whole page: the hints are taken down once.
                    std::vector<T::PromptHit> hits;
                    std::vector<T::RowHit> rows;
                    T::CapturePrompts(&hits);
                    T::CaptureRows(&rows);
                    if (styled)
                        switch (s_screenDraw)
                        {
                        case TradeScreen::Box: Screens::DrawTradeBoxStyled(canvas, s_boxDraw, honey, clock); break;
                        case TradeScreen::Offer: Screens::DrawOfferStyled(canvas, s_offerDraw, honey, clock); break;
                        case TradeScreen::Confirm: Screens::DrawTradeConfirmStyled(canvas, s_confirmDraw, behind, honey, clock); break;
                        case TradeScreen::Send: Screens::DrawTradeSendStyled(canvas, s_sendDraw, honey, clock); break;
                        case TradeScreen::Evolve: Screens::DrawTradeEvolutionStyled(canvas, s_sendDraw, honey, clock); break;
                        default: break;
                        }
                    else
                        switch (s_screenDraw)
                        {
                        case TradeScreen::Box: DrawOnlineTradeBox(canvas, s_boxDraw); break;
                        case TradeScreen::Offer: DrawOnlineOffer(canvas, s_offerDraw); break;
                        case TradeScreen::Confirm: DrawOnlineTradeConfirm(canvas, s_confirmDraw, behind); break;
                        case TradeScreen::Send: DrawOnlineTradeSend(canvas, s_sendDraw); break;
                        case TradeScreen::Evolve: DrawOnlineTradeEvolution(canvas, s_sendDraw); break;
                        default: break;
                        }
                    T::CapturePrompts(nullptr);
                    T::CaptureRows(nullptr);
                    if (half == 0) { s_hints = hits; s_rows = rows; s_hintsFor = QuestionNow(); }
                });
            }
            s_dirty = false;
            s_lock.Unlock();
        }
        return false;
    }

    std::string OnlineTradeStatus(void)
    {
        static const char *const names[] = { "none", "tpick", "offer", "tconfirm", "tsend", "tevo" };
        char buf[256];
        std::snprintf(buf, sizeof(buf), "online trade: link trade %d, box %d, pair %d, screen %s", s_linkTrade ? 1 : 0, s_boxActive ? 1 : 0,
                      s_flow.havePair ? 1 : 0, names[(int)s_screenNow]);
#if SD_ONLINE_BOX_ICONS
        // The icon service's room and decode cost (the per-frame figure to check).
        const UI::Icons::Stats st = UI::Icons::GetStats();
        const size_t n = std::strlen(buf);
        std::snprintf(buf + n, sizeof(buf) - n, "; icons %lu/%lu (%lu KB), decoded %lu, failed %lu, worst frame %.2f ms, mean %.2f ms",
                      (unsigned long)st.size, (unsigned long)st.capacity, (unsigned long)(st.size * sizeof(UI::PokeIcon) / 1024),
                      (unsigned long)st.decoded, (unsigned long)st.failed, st.ticksWorstFrame / 268111.856,
                      st.decoded ? st.ticksTotal / 268111.856 / st.decoded : 0.0);
#endif
        return std::string(buf) + s_offerDbg;
    }
}
