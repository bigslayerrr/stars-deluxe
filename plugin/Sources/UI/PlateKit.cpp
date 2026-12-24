#include "UI/PlateKit.hpp"
#include "UI/Record.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>

#include "Lang.hpp"
#include "Settings.hpp"
#include "UI/GameAssets.hpp"
#include "UI/IconService.hpp"
#include "UI/LineBreak.hpp"
#include "UI/PokeIcons.hpp"
#include "UI/Slices.hpp"
#include "UI/StyleD.hpp"

namespace OneScreen
{
namespace UI
{
namespace Plate
{
    namespace DZ = UI::Design;
    namespace LB = UI::LineBreak;

    static constexpr Color White = Rgb(0xFF, 0xFF, 0xFF), Ink = Rgb(0x0B, 0x15, 0x30);
    static float Clamp01(float v) { return std::max(0.f, std::min(1.f, v)); }
    static Color Fade(Color c, float a) { return Rgb(c.r, c.g, c.b, (u8)std::lround(c.a * Clamp01(a))); }

    // --- Text ---

    static DZ::Style StyleOf(const Font &f, Color colour, Color ink, float alpha, float k)
    {
        DZ::Style st;
        st.size = f.size * k;
        st.weight = f.weight;
        st.italic = f.italic;
        st.colour = Fade(colour, alpha);
        st.outline = f.rim > 0.f ? DZ::Outline::O2 : DZ::Outline::None;
        st.outlineColour = Fade(ink, alpha);
        st.rim = f.rim * k;
        st.drop = f.drop * k;
        st.spacing = f.spacing * k;
        return st;
    }

    float TextWidth(const std::string &text, const Font &f)
    {
        return text.empty() ? 0.f : DZ::TextWidth(text, StyleOf(f, White, Ink, 1.f, 1.f));
    }

    Font Fit(Font f, const std::string &text, float room, float least)
    {
        while (f.size > least && TextWidth(text, f) > room) f.size = std::max(least, f.size - 1.f);
        return f;
    }

    Wrapped FitWrap(const Font &f, const std::string &text, float room, float one, float two)
    {
        Wrapped out;
        out.line[0] = text;
        out.font = Fit(f, text, room, one);
        if (TextWidth(text, out.font) <= room) return out;
        Font small = f;
        small.size = two;
        // At a space (dropped) or, in Chinese and Japanese, between two characters (UI/LineBreak.hpp).
        size_t best = std::string::npos, bestSkip = 0;
        float bestW = 0.f;
        for (size_t at = 0; at < text.size();)
        {
            const size_t space = text.find(' ', at), end = space == std::string::npos ? text.size() : space;
            for (size_t cut = LB::NextBreak(text, at, end); cut < end; cut = LB::NextBreak(text, cut, end))
            {
                const float w = std::max(TextWidth(text.substr(0, cut), small), TextWidth(text.substr(cut), small));
                if (best == std::string::npos || w < bestW) { best = cut; bestSkip = 0; bestW = w; }
            }
            if (space == std::string::npos) break;
            const float w = std::max(TextWidth(text.substr(0, space), small), TextWidth(text.substr(space + 1), small));
            if (best == std::string::npos || w < bestW) { best = space; bestSkip = 1; bestW = w; }
            at = space + 1;
        }
        if (best == std::string::npos)
        {
            out.font = Fit(f, text, room, 10.f);
            return out;
        }
        out.line[0] = text.substr(0, best);
        out.line[1] = text.substr(best + bestSkip);
        out.font = Fit(Fit(small, out.line[0], room, 10.f), out.line[1], room, 10.f);
        return out;
    }

    // --- Types ---

    static const char *const Slugs[18] = { "normal", "fighting", "flying", "poison", "ground", "rock", "bug", "ghost", "steel",
                                           "fire", "water", "grass", "electric", "psychic", "ice", "dragon", "dark", "fairy" };
    const char *TypeSlug(u8 type) { return Slugs[type < 18 ? type : 0]; }
    Color TypeColor(u8 type) { return StyleD::TypeColor(type < 18 ? type : 0); }
    Color TypeInk(u8 type, float k)
    {
        const Color c = TypeColor(type);
        return Rgb((u8)(c.r * (1.f - k)), (u8)(c.g * (1.f - k)), (u8)(c.b * (1.f - k)));
    }
    std::string TypeLabel(u8 type)
    {
        const GameAssets *assets = GetGameAssets();
        const std::string name = assets != nullptr && type < 18 ? assets->TypeName(type) : std::string();
        return Theme::Upper(name.empty() ? std::string(TypeSlug(type)) : name);
    }

    static Font PillFont(float h) { return Font{ h * 0.62f, 1000, false, 1.6f, 0.f, 0.8f }; }
    float TypePillWidth(u8 type, float h) { return TextWidth(TypeLabel(type), PillFont(h)) + 1.1f * h; }

    static Font StatusFont(float h) { return Font{ h > 30.f ? 20.f : 18.f, 1000, false, 0.f, 0.f, 1.f }; }
    float StatusPillWidth(const std::string &text, float h) { return TextWidth(text, StatusFont(h)) + (h > 30.f ? 28.f : 24.f); }

    float ChipWidth(const std::string &label, float size)
    {
        return 8.f + 32.f + (label.empty() ? 8.f : 10.f + TextWidth(label, Font{ size, 900, false, 0.f, 0.f, 0.f }) + 20.f);
    }

    std::vector<std::string> WrapLines(const Font &f, const std::string &text, float room)
    {
        std::vector<std::string> out(1);
        bool glued = false;   // the piece goes on without a space: the line broke between CJK characters
        for (size_t at = 0; at < text.size();)
        {
            if (text[at] == '\n') { out.push_back(""); at++; glued = false; continue; }
            if (text[at] == ' ') { at++; glued = false; continue; }
            const size_t space = std::min(text.find_first_of(" \n", at), text.size());
            const size_t end = LB::NextBreak(text, at, space);   // `space` but in Chinese, Japanese, Korean
            const std::string word = text.substr(at, end - at), gap = glued ? "" : " ";
            if (out.back().empty()) out.back() = word;
            else if (TextWidth(out.back() + gap + word, f) <= room) out.back() += gap + word;
            else out.push_back(word);
            glued = end < space;
            at = end;
        }
        return out;
    }

    // --- The pen ---

    u8 Pen::A(float a) const { return (u8)std::lround(255.f * Clamp01(a * m_alpha)); }

    Pen Pen::At(float dx, float dy) const
    {
        Pen p = *this;
        p.m_x = X(dx);
        p.m_y = Y(dy);
        return p;
    }
    Pen Pen::Scaled(float s, float px, float py) const
    {
        Pen p = *this;
        p.m_x = m_x + m_k * px * (1.f - s);
        p.m_y = m_y + m_k * py * (1.f - s);
        p.m_k = m_k * s;
        return p;
    }
    Pen Pen::Faded(float alpha) const
    {
        Pen p = *this;
        p.m_alpha = m_alpha * Clamp01(alpha);
        return p;
    }

    void Pen::Slice(const char *name, float x, float y, float alpha) const
    {
        const Slices::Info *s = Slices::Find(name);
        const u8 a = A(alpha);
        if (s == nullptr || a == 0 || !Slices::On(*m_canvas)) return;
        m_canvas->DrawSlice(name, DZ::Sx(X(x + s->ox)), DZ::Sy(Y(y + s->oy)), DZ::Sl(s->pngW * m_k), DZ::Sl(s->pngH * m_k),
                            Rect{ 0, 0, s->pngW, s->pngH }, a);
    }

    void Pen::Upper(const char *name, float x, float y, float h, float alpha) const
    {
        const Slices::Info *s = Slices::Find(name);
        const u8 a = A(alpha);
        if (s == nullptr || a == 0 || !Slices::On(*m_canvas)) return;
        const s32 rows = std::min(s->pngH, (s32)std::lround(h - s->oy));
        if (rows <= 0) return;
        m_canvas->DrawSlice(name, DZ::Sx(X(x + s->ox)), DZ::Sy(Y(y + s->oy)), DZ::Sl(s->pngW * m_k), DZ::Sl(rows * m_k),
                            Rect{ 0, 0, s->pngW, rows }, a);
    }

    void Pen::Part(const char *name, float x, float y, float from, float to, float alpha) const
    {
        const Slices::Info *s = Slices::Find(name);
        const u8 a = A(alpha);
        if (s == nullptr || a == 0 || !Slices::On(*m_canvas)) return;
        const s32 l = from <= 0.f ? 0 : (s32)std::lround(from - s->ox), r = to >= s->shapeW ? s->pngW : (s32)std::lround(to - s->ox);
        if (r <= l) return;
        m_canvas->DrawSlice(name, DZ::Sx(X(x + s->ox + l)), DZ::Sy(Y(y + s->oy)), DZ::Sl((r - l) * m_k), DZ::Sl(s->pngH * m_k),
                            Rect{ l, 0, r - l, s->pngH }, a);
    }

    void Pen::SliceD(const char *name, float x, float y, float alpha) const
    {
        const u8 a = A(alpha);
        if (a == 0 || !Slices::On(*m_canvas)) return;
        const DZ::Slice *s = m_k == 1.f ? nullptr : DZ::FindSlice(name);
        if (s == nullptr) { DZ::DrawSlice(*m_canvas, name, X(x), Y(y), a); return; }
        // On a narrow picture it shrinks with the page.
        Record::Asset(m_canvas->RecordSlot(), s->id, DZ::Sx(X(x + s->ox)), DZ::Sy(Y(y + s->oy)), DZ::Sl(s->pngW * m_k), DZ::Sl(s->pngH * m_k), a, false,
                      (u16)s->insetL, (u16)s->insetR);
    }

    void Pen::Picture(const Image &image, s32 cut, float cx, float cy, float size) const
    {
        const u8 a = A(1.f);
        if (a == 0 || image.Empty() || image.w < cut || image.h < cut || !Slices::On(*m_canvas)) return;
        const s32 w = std::max<s32>(1, (s32)std::lround(DZ::Sl(size * m_k)));
        m_canvas->DrawImage(ImageView{ image.rgba.data(), image.w, image.h, image.w * 4 }, Rect{ (image.w - cut) / 2, (image.h - cut) / 2, cut, cut },
                            Rect{ (s32)std::lround(DZ::Sx(X(cx - size / 2.f))), (s32)std::lround(DZ::Sy(Y(cy - size / 2.f))), w, w },
                            ImageFilter::Nearest, Rgb(255, 255, 255, a));
    }

    void Pen::Stretched(const char *name, float x, float y, float w, float h, float alpha) const
    {
        const Slices::Info *s = Slices::Find(name);
        const u8 a = A(alpha);
        if (s == nullptr || a == 0 || w <= 0.f || h <= 0.f || !Slices::On(*m_canvas)) return;
        const Rect src{ -std::min<s32>(0, s->ox), -std::min<s32>(0, s->oy), std::min(s->shapeW, s->pngW), std::min(s->shapeH, s->pngH) };
        m_canvas->DrawSlice(name, DZ::Sx(X(x)), DZ::Sy(Y(y)), DZ::Sl(w * m_k), DZ::Sl(h * m_k), src, a);
    }

    void Pen::H3(const char *name, float x, float y, float w, float insetL, float insetR, float alpha) const
    {
        const Slices::Info *s = Slices::Find(name);
        const u8 a = A(alpha);
        if (s == nullptr || a == 0 || !Slices::On(*m_canvas)) return;
        const s32 capL = (s32)std::lround(insetL - s->ox), capR = (s32)std::lround(insetR + (s->pngW - s->shapeW + s->ox));
        const s32 mid = s->pngW - capL - capR;
        const float px = x + s->ox, py = y + s->oy, pw = std::max(w + (s->pngW - s->shapeW), (float)(capL + capR));
        const float h = DZ::Sl(s->pngH * m_k);
        const auto part = [&](float at, float width, s32 src, s32 srcW) {
            if (width > 0.f)
                m_canvas->DrawSlice(name, DZ::Sx(X(at)), DZ::Sy(Y(py)), DZ::Sl(width * m_k), h, Rect{ src, 0, srcW, s->pngH }, a);
        };
        // The three share their edges exactly: the list rounds both edges of a part, and the apps draw
        // these inner edges on whole pixels. Any overlap doubles the shadow there: a thin dark line.
        part(px + capL, pw - capL - capR, capL, mid);
        part(px, (float)capL, 0, capL);
        part(px + pw - capR, (float)capR, s->pngW - capR, capR);
    }

    void Pen::Text(const std::string &text, float x, float y, const Font &f, Color colour, Color ink, DZ::Anchor anchor,
                   DZ::Align align, float room) const
    {
        if (text.empty() || !Visible() || !Slices::On(*m_canvas)) return;
        DZ::DrawText(*m_canvas, text, X(x), Y(y), StyleOf(f, colour, ink, m_alpha, m_k), anchor, align, room * m_k);
    }

    // "Lv. {level}" -> "Lv." and what comes after the number (nothing in the languages so far).
    static std::string LevelWord(void)
    {
        std::string word = TR("mon.level", "Lv. {level}", "Level on plates and cards; {level} a number. Max 8");
        const size_t at = word.find("{level}");
        if (at != std::string::npos) word.erase(at);
        while (!word.empty() && word.back() == ' ') word.pop_back();
        return word;
    }

    float Pen::LevelWidth(u8 level, const Font &f, float wordSize)
    {
        Font word = f;
        word.size = wordSize;
        return TextWidth(LevelWord(), word) + 2.f + TextWidth(std::to_string(level), f);
    }

    void Pen::Level(u8 level, float right, float top, const Font &f, float wordSize, Color word, Color number, Color ink) const
    {
        const std::string n = std::to_string(level);
        const float base = top + 0.829f * f.size;
        Font small = f;
        small.size = wordSize;
        Text(n, right, base, f, number, ink, DZ::Anchor::Baseline, DZ::Align::Right);
        Text(LevelWord(), right - TextWidth(n, f) - 2.f, base, small, word, ink, DZ::Anchor::Baseline, DZ::Align::Right);
    }

    void Pen::Count(int value, int max, float x, float top, const Font &f, float maxSize, Color ink, bool toRight) const
    {
        const std::string a = std::to_string(value), b = "/" + std::to_string(max);
        Font small = f;
        small.size = maxSize;
        const float base = top + 0.829f * f.size;
        const float left = toRight ? x - TextWidth(b, small) - TextWidth(a, f) : x;
        Text(a, left, base, f, White, ink, DZ::Anchor::Baseline);
        Text(b, left + TextWidth(a, f), base, small, White, ink, DZ::Anchor::Baseline);
    }

    void Pen::Cover(Color c) const
    {
        const float k = m_k > 0.f ? m_k : 1.f;
        Fill((DZ::PictureLeft() - m_x) / k, -m_y / k, (DZ::PictureRight() - DZ::PictureLeft()) / k, 1080.f / k, 0.f, c);
    }

    Pen PagePen(Canvas &canvas)
    {
        const s32 l = (s32)std::floor(DZ::Sx(DZ::PictureLeft())), r = (s32)std::ceil(DZ::Sx(DZ::PictureRight()));
        if (Slices::On(canvas)) Record::Clip(canvas.RecordSlot(), Rect{ l, 0, r - l, 240 });
        const float k = DZ::Fit();
        return k < 1.f ? Pen(canvas).Scaled(k, 960.f, 540.f) : Pen(canvas);
    }

    void Pen::Row(int index, float x, float y, float w, float h) const
    {
        if (m_alpha > 0.5f) Theme::AddRowHit(DZ::SpotRect(X(x), Y(y), w * m_k, h * m_k), index);
    }

    void Pen::Hit(float x, float y, float w, float h, Theme::Button button) const
    {
        if (m_alpha > 0.5f) Theme::AddPromptHit(DZ::SpotRect(X(x), Y(y), w * m_k, h * m_k), button);
    }

    void Pen::Fill(float x, float y, float w, float h, float radius, Color c) const
    {
        if (!Visible() || w <= 0.f || h <= 0.f || !Slices::On(*m_canvas)) return;
        DZ::Fill(*m_canvas, X(x), Y(y), w * m_k, h * m_k, radius * m_k, Fade(c, m_alpha));
    }

    void Pen::Shaded(float x, float y, float w, float h, float radius, Color top, Color bottom) const
    {
        if (!Visible() || !Slices::On(*m_canvas)) return;
        const Color a = Fade(top, m_alpha), c = Fade(bottom, m_alpha);
        const Color b = Rgb((u8)((a.r + c.r) / 2), (u8)((a.g + c.g) / 2), (u8)((a.b + c.b) / 2), (u8)((a.a + c.a) / 2));
        Record::GradientF(m_canvas->RecordSlot(), DZ::Sx(X(x)), DZ::Sy(Y(y)), DZ::Sl(w * m_k), DZ::Sl(h * m_k), DZ::Sl(radius * m_k), a, b, c);
    }

    void Pen::Track(float x, float y, float w, float h, Look look) const
    {
        const bool edge = look == Look::Edge;
        const float r = edge ? 7.f : 8.f, ri = edge ? 4.f : 5.f;
        Fill(x - 2.f, y - 2.f, w + 4.f, h + 4.f, r + 2.f, Rgb(0xFF, 0xFF, 0xFF, edge ? 0x38 : 0x40));
        Fill(x, y, w, h, r, Rgb(0x0C, 0x10, 0x24));
        Fill(x + 4.f, y + 4.f, w - 8.f, h - 8.f, ri, Rgb(0x2A, 0x2E, 0x44));
    }

    void Pen::GaugeOf(const char *fill, float x, float y, float w, float h, float frac, Look look) const
    {
        Track(x, y, w, h, look);
        Stretched(fill, x + 4.f, y + 4.f, (w - 8.f) * Clamp01(frac), h - 8.f);
    }

    void Pen::Ring(float x, float y, float w, float h, float radius, float width, Color c) const
    {
        if (!Visible() || !Slices::On(*m_canvas)) return;
        DZ::Inset(*m_canvas, X(x), Y(y), w * m_k, h * m_k, radius * m_k, Fade(c, m_alpha), width * m_k);
    }

    void Pen::Path(const float *xy, int points, Color c) const
    {
        if (!Visible() || points > 64 || !Slices::On(*m_canvas)) return;
        float to[128];
        for (int i = 0; i < points; i++)
        {
            to[2 * i] = X(xy[2 * i]);
            to[2 * i + 1] = Y(xy[2 * i + 1]);
        }
        DZ::Shape(*m_canvas, to, points, Fade(c, m_alpha));
    }

    void Pen::Line(float x0, float y0, float x1, float y1, float width, Color c) const
    {
        if (!Visible() || !Slices::On(*m_canvas)) return;
        DZ::Line(*m_canvas, X(x0), Y(y0), X(x1), Y(y1), width * m_k, Fade(c, m_alpha));
    }

    void Pen::Arrow(bool up, float cx, float cy, float size, Color c) const
    {
        const float d = up ? size * 0.44f : -size * 0.44f, w = size / 2.f;
        const float xy[6] = { cx, cy - d, cx + w, cy + d, cx - w, cy + d };
        Path(xy, 3, c);
    }

    void Pen::Gauge(float x, float y, float w, float h, float frac, Look look) const
    {
        const bool edge = look == Look::Edge;
        frac = Clamp01(frac);
        Track(x, y, w, h, look);
        if (frac <= 0.f) return;
        // The battle's thresholds and crossfades (Hud::GaugeFills): green over 50 %, yellow to 20 %.
        const char *const names[2][3] = { { "hpfill_green", "hpfill_yellow", "hpfill_red" },
                                          { "hpfill_flat_green", "hpfill_flat_yellow", "hpfill_flat_red" } };
        const char *const *n = names[edge ? 1 : 0];
        const int first = frac > 0.5f ? 0 : frac > 0.2f ? 1 : 2;
        const float edgeAt = first == 0 ? 0.5f : 0.2f;
        const float mix = first < 2 && frac < edgeAt + 0.04f ? (edgeAt + 0.04f - frac) / 0.04f : 0.f;
        const float fw = (w - 8.f) * frac, fh = h - 8.f;
        Stretched(n[first], x + 4.f, y + 4.f, fw, fh);
        if (mix > 0.f) Stretched(n[first + 1], x + 4.f, y + 4.f, fw, fh, mix);
    }

    void Pen::ExpBar(float x, float y, float w, float h, float frac, Look look) const
    {
        const bool edge = look == Look::Edge;
        Fill(x - 1.5f, y - 1.5f, w + 3.f, h + 3.f, h / 2.f + 1.5f, Rgb(0xFF, 0xFF, 0xFF, edge ? 0x2E : 0x33));
        Fill(x, y, w, h, h / 2.f, Rgb(0x0C, 0x10, 0x24));
        Stretched(edge ? "fill_exp" : "hc_fill_exp_e", x + 2.f, y + 2.f, (w - 4.f) * Clamp01(frac), h - 4.f);
    }

    // The fainted icons, greyscale at 75 % brightness. The host reads an icon's pixels from the
    // plugin's memory by address, so a grey copy must stay put while it shows: a party has six, the Ride Pager seven.
    struct GreyIcon { u16 icon = 0; PokeIcon px; };
    static constexpr int GreyIcons = 7;
    static GreyIcon s_grey[GreyIcons];
    void GreyForTest(u32 address, u16 *px)
    {
        for (const GreyIcon &g : s_grey)
            if ((u32)(uintptr_t)g.px.px == address) std::memcpy(px, g.px.px, sizeof(g.px.px));
    }
    static const PokeIcon *Grey(u16 icon, const PokeIcon &from)
    {
        static int s_next = 0;
        for (const GreyIcon &g : s_grey)
            if (g.icon == icon) return &g.px;
        GreyIcon &g = s_grey[s_next];
        s_next = (s_next + 1) % GreyIcons;
        g.icon = icon;
        for (int i = 0; i < PokeIconW * PokeIconH; i++)
        {
            const u16 p = from.px[i];
            const int l = (54 * (p >> 11) + 183 * ((p >> 6) & 31) + 19 * ((p >> 1) & 31)) * 3 / 1024;
            g.px.px[i] = (u16)(l << 11 | l << 6 | l << 1 | (p & 1));
        }
        return &g.px;
    }

    void Pen::Icon(u16 icon, float cx, float cy, float height, bool grey, float drop) const
    {
        if (icon == 0 || A(1.f) == 0 || !Slices::On(*m_canvas)) return;
        Icons::Lock();
        if (const PokeIcon *found = Icons::Find(icon)) IconOf(grey ? *Grey(icon, *found) : *found, cx, cy, height, drop);
        Icons::Unlock();
    }

    void Pen::IconOf(const PokeIcon &icon, float cx, float cy, float height, float drop) const
    {
        const u8 a = A(1.f);
        if (a == 0 || !Slices::On(*m_canvas)) return;
        const float w = height * PokeIconW / PokeIconH;
        const auto rect = [&](float dy) {
            return Rect{ (s32)std::lround(DZ::Sx(X(cx - w / 2.f))), (s32)std::lround(DZ::Sy(Y(cy + dy - height / 2.f))),
                         std::max<s32>(1, (s32)std::lround(DZ::Sl(w * m_k))), std::max<s32>(1, (s32)std::lround(DZ::Sl(height * m_k))) };
        };
        if (drop > 0.f)
            m_canvas->DrawImage(ImageView{ reinterpret_cast<const u8 *>(icon.px), PokeIconW, PokeIconH, PokeIconW * 2, ImageFormat::RGB5A1 },
                                Rect{ 0, 0, PokeIconW, PokeIconH }, rect(drop), ImageFilter::Nearest, Fade(Rgb(8, 10, 30, 89), m_alpha));
        DrawPokeIconIn(*m_canvas, icon, rect(0.f), a);
    }

    float Pen::TypePill(u8 type, float x, float y, float h, float least) const
    {
        const std::string label = TypeLabel(type);
        const Font f = PillFont(h);
        const float w = std::max(least, TextWidth(label, f) + 1.1f * h), inset = h < 25.f ? 17.f : h < 29.f ? 20.f : h < 31.f ? 21.f : 23.f;
        char name[40];
        std::snprintf(name, sizeof(name), "typepill_%s_%d_blank", TypeSlug(type), (int)h);
        H3(name, x, y, w, inset, inset);
        Text(label, x + w / 2.f, y + h / 2.f, f, White, TypeInk(type, 0.55f), DZ::Anchor::Mid, DZ::Align::Center);
        return w;
    }

    float Pen::StatusPill(const std::string &text, float x, float y, Color fill, float h) const
    {
        const float w = StatusPillWidth(text, h);
        Fill(x - 2.5f, y - 2.5f, w + 5.f, h + 5.f, h / 2.f + 2.5f, Ink);
        Fill(x, y, w, h, h / 2.f, fill);
        Text(text, x + (h > 30.f ? 14.f : 12.f), y + h / 2.f, StatusFont(h), White, Ink, DZ::Anchor::Mid);
        return w;
    }

    // PlayStation's shapes, drawn: their names ("Cross") don't fit a face and the fonts lack the signs.
    // Colours as StyleD's badges, darkened for the white face.
    void Pen::Shape(Theme::Button button, float cx, float cy) const
    {
        using Theme::Button;
        const float t = 3.2f * m_k, r = 7.f * m_k, px = X(cx), py = Y(cy);
        const auto line = [&](float x0, float y0, float x1, float y1, Color c) {
            DZ::Line(*m_canvas, px + x0 * r, py + y0 * r, px + x1 * r, py + y1 * r, t, Fade(c, m_alpha));
        };
        const std::string name = Theme::ButtonName(button, GlyphFamily::PlayStation);
        if (name == "Cross")
        {
            const Color c = Rgb(0x2E, 0x62, 0xC8);
            line(-0.8f, -0.8f, 0.8f, 0.8f, c);
            line(-0.8f, 0.8f, 0.8f, -0.8f, c);
        }
        else if (name == "Circle")
            DZ::Stroke(*m_canvas, px - r, py - r, 2.f * r, 2.f * r, r, Fade(Rgb(0xD8, 0x34, 0x44), m_alpha), t);
        else if (name == "Square")
            DZ::Stroke(*m_canvas, px - 0.9f * r, py - 0.9f * r, 1.8f * r, 1.8f * r, 1.5f * m_k, Fade(Rgb(0xC0, 0x3C, 0x94), m_alpha), t);
        else
        {
            const Color c = Rgb(0x1E, 0x96, 0x6E);
            line(0.f, -1.f, 0.95f, 0.72f, c);
            line(0.95f, 0.72f, -0.95f, 0.72f, c);
            line(-0.95f, 0.72f, 0.f, -1.f, c);
        }
    }

    void Pen::Face(Theme::Button button, float x, float y) const
    {
        using Theme::Button;
        const char *face = button == Button::A ? "button_A_32" : button == Button::B ? "button_B_32" : button == Button::X ? "button_X_32"
                         : button == Button::Y ? "button_Y_32" : button == Button::L ? "button_L_32" : "button_R_32";
        if (GetSettings().glyphs == GlyphFamily::ThreeDS || button == Button::L || button == Button::R)
            Slice(face, x, y);
        else
        {
            Slice("button_blank_32", x, y);
            if (GetSettings().glyphs == GlyphFamily::PlayStation)
                Shape(button, x + 16.f, y + 16.f);
            else
                Text(Theme::ButtonName(button, GetSettings().glyphs), x + 16.f, y + 16.f, Font{ 18.f, 1000, false, 0.f, 0.f, 0.f },
                     Rgb(0x14, 0x18, 0x2B), Ink, DZ::Anchor::Mid, DZ::Align::Center);
        }
    }

    void Pen::Key(Theme::Button button, float cx, float cy, float disc, float letter) const
    {
        Fill(cx - disc / 2.f, cy - disc / 2.f, disc, disc, disc / 2.f, White);
        const Color dark = Rgb(0x14, 0x18, 0x2B);
        if (GetSettings().glyphs == GlyphFamily::PlayStation) Scaled(disc / 32.f, cx, cy).Shape(button, cx, cy);
        else Text(Theme::ButtonName(button, GetSettings().glyphs), cx, cy, Font{ letter, 1000, false, 0.f, 0.f, 0.f }, dark, dark, DZ::Anchor::Mid, DZ::Align::Center);
    }

    float Pen::Chip(float x, float y, Theme::Button button, const std::string &label, float size) const
    {
        const float w = ChipWidth(label, size);
        if (!Visible() || !Slices::On(*m_canvas)) return w;
        H3("chip_46", x, y, w, 25.f, 25.f);
        Face(button, x + 8.f, y + 7.f);
        Text(label, x + 50.f, y + 23.f, Font{ size, 900, false, 0.f, 0.f, 0.f }, White, Ink, DZ::Anchor::Mid);
        if (m_alpha > 0.5f) Theme::AddPromptHit(DZ::SpotRect(X(x), Y(y), w * m_k, 46.f * m_k), button);
        return w;
    }

    float Pen::Chip(float x, float y, Theme::Button first, Theme::Button second, const std::string &label, float size) const
    {
        const float w = ChipWidth(label, size) + ChipSecond;
        if (!Visible() || !Slices::On(*m_canvas)) return w;
        H3("chip_46", x, y, w, 25.f, 25.f);
        Face(first, x + 8.f, y + 7.f);
        Face(second, x + 8.f + ChipSecond, y + 7.f);
        Text(label, x + 50.f + ChipSecond, y + 23.f, Font{ size, 900, false, 0.f, 0.f, 0.f }, White, Ink, DZ::Anchor::Mid);
        if (m_alpha > 0.5f)
        {
            const float half = 6.f + ChipSecond;        // between the two faces
            Theme::AddPromptHit(DZ::SpotRect(X(x), Y(y), half * m_k, 46.f * m_k), first);
            Theme::AddPromptHit(DZ::SpotRect(X(x + half), Y(y), (w - half) * m_k, 46.f * m_k), second);
        }
        return w;
    }

    void Pen::TapsAs(float x, float y, float w, float h, Theme::Button button) const
    {
        if (Visible() && Slices::On(*m_canvas) && m_alpha > 0.5f) Theme::AddPromptHit(DZ::SpotRect(X(x), Y(y), w * m_k, h * m_k), button);
    }

    float Pen::ChipOf(const char *face, float x, float y, const std::string &label, float size) const
    {
        const float w = ChipWidth(label, size);
        if (!Visible() || !Slices::On(*m_canvas)) return w;
        H3("chip_46", x, y, w, 25.f, 25.f);
        Slice(face, x + 8.f, y + 7.f);
        Text(label, x + 50.f, y + 23.f, Font{ size, 900, false, 0.f, 0.f, 0.f }, White, Ink, DZ::Anchor::Mid);
        return w;
    }

    float Pen::MessageChip(float x, float y, const std::string &text, float most) const
    {
        const Font f = Fit(Font{ 22.f, 900, false, 0.f, 0.f, 0.f }, text, most - 40.f, 12.f);
        const float w = std::max(50.f, TextWidth(text, f) + 40.f);
        if (!Visible() || !Slices::On(*m_canvas)) return w;
        H3("chip_46", x, y, w, 25.f, 25.f);
        Text(text, x + 20.f, y + 23.f, f, White, Ink, DZ::Anchor::Mid);
        return w;
    }
}
}
}
