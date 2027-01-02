#include "UI/Design.hpp"

#include <algorithm>
#include <cmath>
#include <cstring>
#include "UI/LineBreak.hpp"
#include "UI/Record.hpp"
#include "UI/Theme.hpp"

namespace OneScreen
{
    namespace UI
    {
        namespace Design
        {
            namespace
            {
                const Slice kSlices[] = {
#include "UI/SlicesD.inc"
                };
#include "UI/NunitoMetrics.inc"

                constexpr u8 FlagLeft = 0x10, FlagRight = 0x20, FlagFit = 0x40, FlagItalic = 0x01, FlagGame = 0x02;

                bool s_gameFont = false;
                u32 s_fontEpoch = 1;
                const GameFont *(*s_fontSource)(void) = nullptr;

                int s_sample = -1;   // SampleFont: -1 the player's choice, 0 Nunito, 1 the game's

                const GameFont *ActiveGameFont(void)
                {
                    const bool on = s_sample >= 0 ? s_sample == 1 : s_gameFont;
                    if (!on || s_fontSource == nullptr) return nullptr;
                    const GameFont *f = s_fontSource();
                    return f != nullptr && f->Ready() && f->Info().baseline > 0 ? f : nullptr;
                }

                // The game font's own glyph for `cp`, or -1 (the replacement glyph doesn't count).
                int GameGlyph(const GameFont &f, u32 cp)
                {
                    if (cp > 0xFFFF) return -1;
                    const int i = f.IndexOf(cp);
                    return i < 0 || (i == f.Info().altIndex && cp != '?') ? -1 : i;
                }

                int Slot(const Canvas &canvas) { return canvas.Recording() ? canvas.RecordSlot() : -1; }

                // UTF-8 to code points (invalid bytes as U+FFFD).
                u32 NextCode(const std::string &s, size_t &i)
                {
                    const u8 c = (u8)s[i++];
                    if (c < 0x80) return c;
                    int more = c >= 0xF0 ? 3 : c >= 0xE0 ? 2 : c >= 0xC0 ? 1 : 0;
                    u32 cp = more == 3 ? c & 0x07 : more == 2 ? c & 0x0F : c & 0x1F;
                    if (more == 0) return 0xFFFD;
                    while (more-- > 0 && i < s.size()) cp = (cp << 6) | ((u8)s[i++] & 0x3F);
                    return cp;
                }

                u16 Advance(u32 cp, u16 weight)
                {
                    // Drawn as these: Record::Text2.
                    if (cp == 0xE08A) return (u16)(Advance('e', weight) + Advance('r', weight));
                    cp = cp == 0xE0A6 ? 'e' : cp == 0xE092 ? 0x2665 : cp == 0xE09A ? 0x266A : cp;
                    cp = cp == 0xE08E ? 0x2642 : cp == 0xE08F ? 0x2640 : cp == 0xE08D ? 0x2026 : cp == 0xE07F || cp == 0x202F ? 0xA0 : cp;
                    const u16 *table = weight >= 950 ? kNunitoAdvance1000 : weight >= 850 ? kNunitoAdvance900 : kNunitoAdvance800;
                    const u16 *end = kNunitoCodes + sizeof(kNunitoCodes) / sizeof(kNunitoCodes[0]);
                    const u16 *it = std::lower_bound(kNunitoCodes, end, (u16)(cp > 0xFFFF ? 0xFFFF : cp));
                    if (it != end && *it == cp && table[it - kNunitoCodes] != 0) return table[it - kNunitoCodes];
                    // Not in Nunito: the apps draw it in the system's fallback font. A full-width
                    // character (CJK, kana, Hangul) is one em there; anything else an average glyph.
                    // The combining kana voicing marks and ideographic tone marks sit on the
                    // character before them and add no width.
                    if (cp == 0x3099 || cp == 0x309A || (cp >= 0x302A && cp <= 0x302F)) return 0;
                    return LineBreak::IsWide(cp) ? 1000 : 600;
                }

                void RimDrop(Outline o, float &rim, float &drop)
                {
                    switch (o)
                    {
                    case Outline::O2: rim = 2.2f; drop = 2.f; break;
                    case Outline::O26: rim = 2.6f; drop = 3.f; break;
                    case Outline::O3: rim = 3.f; drop = 4.f; break;
                    case Outline::O16: rim = 1.6f; drop = 0.f; break;
                    default: rim = drop = 0.f; break;
                    }
                }

                // A rect with its own radius per corner (top-left, top-right, bottom-right,
                // bottom-left), as a polygon in design px.
                int RoundedPoly(float *xy, float x, float y, float w, float h, const float r[4])
                {
                    constexpr int Steps = 6;
                    const float cx[4] = { x + r[0], x + w - r[1], x + w - r[2], x + r[3] };
                    const float cy[4] = { y + r[0], y + r[1], y + h - r[2], y + h - r[3] };
                    const float start[4] = { 180.f, 270.f, 0.f, 90.f };
                    int n = 0;
                    for (int k = 0; k < 4; k++)
                    {
                        if (r[k] <= 0.f)
                        {
                            const float px[4] = { x, x + w, x + w, x };
                            const float py[4] = { y, y, y + h, y + h };
                            xy[n * 2] = px[k]; xy[n * 2 + 1] = py[k]; n++;
                            continue;
                        }
                        for (int i = 0; i <= Steps; i++)
                        {
                            const float a = (start[k] + 90.f * i / Steps) * 3.14159265f / 180.f;
                            xy[n * 2] = cx[k] + std::cos(a) * r[k];
                            xy[n * 2 + 1] = cy[k] + std::sin(a) * r[k];
                            n++;
                        }
                    }
                    return n;
                }
            }

            static float s_left = 0.f;
            void SetPictureAspect(float aspect)
            {
                const float left = 960.f - 540.f * (aspect > 0.f ? aspect : 5.f / 3.f);
                const float now = std::fabs(left) < 0.5f ? 0.f : left;
                if (now != s_left) s_fontEpoch++;       // what is on the screen is drawn again
                s_left = now;
            }
            float PictureLeft(void) { return s_left; }
            float Side(void) { return std::max(0.f, -s_left); }
            float Fit(void) { return s_left > 0.f ? (960.f - s_left) / 960.f : 1.f; }
            Rect PageRect(float x, float y, float w, float h)
            {
                const float k = Fit();
                return SpotRect(960.f + (x - 960.f) * k, 540.f + (y - 540.f) * k, w * k, h * k);
            }

            static Rect RectWithin(float x, float y, float w, float h, s32 least, s32 most)
            {
                const s32 l = (s32)std::floor(Sx(x)), t = (s32)std::floor(Sy(y));
                const s32 r = (s32)std::ceil(Sx(x + w)), b = (s32)std::ceil(Sy(y + h));
                const s32 cl = std::max<s32>(least, l), ct = std::max<s32>(0, t);
                return Rect{ cl, ct, std::max<s32>(0, std::min<s32>(most, r) - cl), std::max<s32>(0, std::min<s32>(240, b) - ct) };
            }
            Rect HitRect(float x, float y, float w, float h) { return RectWithin(x, y, w, h, 0, 400); }
            Rect SpotRect(float x, float y, float w, float h)
            {
                return RectWithin(x, y, w, h, (s32)std::floor(Sx(PictureLeft())), (s32)std::ceil(Sx(PictureRight())));
            }

            Rect LayerRect(float x, float y, float w, float h)
            {
                Rect r = HitRect(x, y, w, h);
                r.x = std::min<s32>(r.x, 399);          // on a very wide picture all of it may be past the side
                r.w = std::max<s32>(1, r.w);
                return r;
            }

            Style HTitle(void) { Style s; s.size = 34.f; s.outline = Outline::O2; return s; }
            Style SubBack(float size) { Style s; s.size = size; s.colour = Ice; return s; }
            Style Title(float size) { Style s; s.size = size; s.italic = true; s.outline = Outline::O3; return s; }
            Style Plate(float size, bool o26) { Style s; s.size = size; s.italic = true; s.outline = o26 ? Outline::O26 : Outline::O2; return s; }
            Style OnGoldText(float size, bool second) { Style s; s.size = size; s.italic = true; s.colour = second ? OnGold2 : OnGold; return s; }
            Style Label(float size, float spacing) { Style s; s.size = size; s.colour = Sky; s.outline = Outline::O2; s.spacing = spacing; return s; }
            Style SectionHead(bool onBacking) { Style s; s.size = 20.f; s.colour = onBacking ? White : Section; s.spacing = 1.5f; return s; }
            Style RowKey(void) { Style s; s.size = 20.f; s.colour = Section; s.spacing = 1.f; return s; }
            Style RowValue(float size) { Style s; s.size = size; return s; }
            Style Sub(float size) { Style s; s.size = size; s.colour = Sky; s.outline = Outline::O2; return s; }
            Style Body(float size, Color colour) { Style s; s.size = size; s.weight = 800; s.colour = colour; s.outline = Outline::O2; return s; }
            Style ChipText(void) { Style s; s.size = 22.f; s.weight = 900; return s; }
            Style Status(Color colour) { Style s; s.size = 19.f; s.colour = colour; s.spacing = 0.5f; return s; }
            Style Step(bool notYet) { Style s; s.size = 28.f; s.colour = notYet ? NotYet : White; s.outline = Outline::O2; return s; }
            Style Level(float size) { Style s; s.size = size; s.outline = Outline::O2; return s; }

            void Begin(Canvas &canvas)
            {
                const int slot = Slot(canvas);
                if (slot >= 0) Record::Wide(slot);
            }

            const Slice *FindSlice(const char *id)
            {
                if (id == nullptr) return nullptr;
                for (const Slice &s : kSlices)
                    if (std::strcmp(s.id, id) == 0) return &s;
                return nullptr;
            }

            bool DrawSlice(Canvas &canvas, const char *id, float x, float y, u8 alpha, float shapeW)
            {
                const Slice *s = FindSlice(id);
                if (s == nullptr) return false;
                const int slot = Slot(canvas);
                if (slot < 0) return true;
                const bool stretch = s->threeSlice && shapeW > 0.f && std::fabs(shapeW - s->shapeW) > 0.5f;
                const float w = stretch ? s->pngW + (shapeW - s->shapeW) : s->pngW;
                Record::Asset(slot, s->id, Sx(x + s->ox), Sy(y + s->oy), Sl(w), Sl(s->pngH), alpha, stretch,
                              (u16)s->insetL, (u16)s->insetR);
                return true;
            }

            void SetGameFont(bool on)
            {
                if (on != s_gameFont) s_fontEpoch++;
                s_gameFont = on;
            }
            bool GameFontOn(void) { return s_gameFont; }
            void SampleFont(int which) { s_sample = which; }
            void SetGameFontSource(const GameFont *(*font)(void)) { s_fontSource = font; s_fontEpoch++; }
            u32 FontEpoch(void) { return s_fontEpoch + (ActiveGameFont() != nullptr ? 0x80000000u : 0u); }

            bool GameFontActive(void) { return ActiveGameFont() != nullptr; }

            float CapsDrop(const Style &style)
            {
                if (const GameFont *f = ActiveGameFont())
                {
                    // The host draws 1 font unit = 1.08 em / ascent; a capital's ink runs from the
                    // ascent down ~11 / 15 of it (USUM's menu font: cell 21, ascent 15, caps 11).
                    const float unit = 1.08f * style.size / (float)f->Info().baseline;
                    return unit * (float)f->Info().baseline * 0.39f;
                }
                return 0.3525f * style.size;   // Nunito: cap height 705 / 1000
            }

            float TextWidth(const std::string &text, const Style &style)
            {
                if (const GameFont *f = ActiveGameFont())
                {
                    // Mockup 13: each glyph's own advance x the unit, no kerning or spacing;
                    // what the font lacks at Nunito's width.
                    const float unit = 1.08f * style.size / (float)f->Info().baseline;
                    float w = 0.f;
                    for (size_t i = 0; i < text.size();)
                    {
                        u32 cp = NextCode(text, i);
                        // The small "er" and "e" of French go out as plain letters (Record::Text2).
                        if (cp == 0xE08A) { w += TextWidth("er", style); continue; }
                        if (cp == 0xE0A6) cp = 'e';
                        const int g = GameGlyph(*f, cp);
                        if (g >= 0)
                        {
                            s32 left = 0, glyphW = 0, advance = 0;
                            f->Widths(g, left, glyphW, advance);
                            w += advance * unit;
                        }
                        else
                            w += Advance(cp, style.weight) * style.size / 1000.f;
                    }
                    return w;
                }
                float units = 0.f;
                int count = 0;
                for (size_t i = 0; i < text.size();)
                {
                    units += Advance(NextCode(text, i), style.weight);
                    count++;
                }
                return units * style.size / 1000.f + style.spacing * count;
            }

            // An app from before OpText2 (0.1.0-beta.39 and older) leaves that command out: Options and the Stars menu, which
            // have no Classic drawing, were plates without a word. Its own text command, as wide as the layout expects.
            // That app sets it in the game's font, narrowed to 80 % at most; before that font is there, in one of its own.
            static void DrawTextOldHost(int slot, const std::string &text, float x, float baseline, const Style &style,
                                        Align align, float fitW)
            {
                const float natural = TextWidth(text, style);
                if (natural <= 0.f || style.colour.a == 0) return;
                float wide = fitW > 0.f ? std::min(natural, fitW) : natural;
                float size = style.size * wide / natural;
                float h = Sl(size), top = Sy(baseline) - 0.83f * h;
                const GameFont *f = s_fontSource != nullptr ? s_fontSource() : nullptr;
                if (f != nullptr && f->Ready() && f->Info().baseline > 0 && f->Info().lineFeed > 0)
                {
                    float units = 0.f;
                    for (size_t i = 0; i < text.size();)
                    {
                        s32 left = 0, glyphW = 0, advance = 0;
                        f->Widths(f->IndexOf(NextCode(text, i)), left, glyphW, advance);
                        units += (float)advance;
                    }
                    const float ascent = (float)f->Info().baseline;
                    float unit = 1.08f * size / ascent;             // as TextWidth
                    if (units * unit * 0.8f > wide) unit = wide / (units * 0.8f);
                    wide = std::min(wide, units * unit);
                    // The app: a glyph unit is h / line feed * 1.05, its cell in the middle of the line.
                    h = Sl(unit) * (float)f->Info().lineFeed / 1.05f;
                    top = Sy(baseline) - Sl(unit) * ascent - (h - Sl(unit) * (float)f->Info().cellH) / 2.f;
                }
                const float left = align == Align::Left ? x : align == Align::Right ? x - wide : x - wide / 2.f;
                Record::TextF(slot, text, Sx(left), top, Sl(wide), h, style.colour,
                              (Record::Font)(Record::FontSystem | (align == Align::Left ? Record::FontLeft
                                                                   : align == Align::Right ? Record::FontRight : 0)));
            }

            void DrawText(Canvas &canvas, const std::string &text, float x, float y, const Style &style, Anchor anchor,
                          Align align, float fitW)
            {
                const int slot = Slot(canvas);
                if (slot < 0 || text.empty()) return;
                const float baseline = anchor == Anchor::Top ? y + 0.829f * style.size
                                     : anchor == Anchor::Mid ? y + 0.329f * style.size
                                     : anchor == Anchor::Caps ? y + CapsDrop(style) : y;
                if (Record::HostActive() && !Record::HostDrawsSlices())
                {
                    DrawTextOldHost(slot, text, x, baseline, style, align, fitW);
                    return;
                }
                // The host aligns the run in a box (its own measure, with kerning): left at x,
                // centred on x, or ending at x.
                const float box = fitW > 0.f ? fitW : 1400.f;
                float left = x;
                u8 flags = style.italic ? FlagItalic : 0;
                const bool game = ActiveGameFont() != nullptr;
                if (game) flags |= FlagGame;
                if (fitW > 0.f) flags |= FlagFit;
                switch (align)
                {
                case Align::Left: flags |= FlagLeft; break;
                case Align::Center: left = x - box / 2.f; break;
                case Align::Right: left = x - box; flags |= FlagRight; break;
                }
                float rim, drop;
                RimDrop(style.outline, rim, drop);
                if (style.rim >= 0.f) rim = style.rim;
                if (style.drop >= 0.f) drop = style.drop;
                const Color outline = style.outline == Outline::None ? Rgb(0, 0, 0, 0) : style.outlineColour;
                Record::Text2(slot, text, Sx(left), Sy(baseline), Sl(box), Sl(style.size), style.colour, outline, flags,
                              style.weight, rim, drop, game ? 0.f : style.spacing);
            }

            void Fill(Canvas &canvas, float x, float y, float w, float h, float radius, Color c)
            {
                const int slot = Slot(canvas);
                if (slot >= 0) Record::FillRectF(slot, Sx(x), Sy(y), Sl(w), Sl(h), Sl(radius), c);
            }

            void Stroke(Canvas &canvas, float x, float y, float w, float h, float radius, Color c, float thickness)
            {
                const int slot = Slot(canvas);
                if (slot >= 0) Record::StrokeRectF(slot, Sx(x), Sy(y), Sl(w), Sl(h), Sl(radius), c, Sl(thickness));
            }

            void PadShape(Canvas &canvas, const std::string &name, float cx, float cy, float k, float alpha, const Color *flat)
            {
                const bool cross = name == "Cross", circle = name == "Circle", square = name == "Square";
                Color c = flat != nullptr ? *flat : cross ? Rgb(0x2E, 0x62, 0xC8) : circle ? Rgb(0xD8, 0x34, 0x44) : square ? Rgb(0xC0, 0x3C, 0x94)
                                                                                                              : Rgb(0x1E, 0x96, 0x6E);
                c.a = (u8)std::lround(c.a * (alpha < 0.f ? 0.f : alpha > 1.f ? 1.f : alpha));
                const float t = 3.2f * k, r = 7.f * k;
                const auto line = [&](float x0, float y0, float x1, float y1) { Line(canvas, cx + x0 * r, cy + y0 * r, cx + x1 * r, cy + y1 * r, t, c); };
                if (cross)
                {
                    line(-0.8f, -0.8f, 0.8f, 0.8f);
                    line(-0.8f, 0.8f, 0.8f, -0.8f);
                }
                else if (circle)
                    Stroke(canvas, cx - r, cy - r, 2.f * r, 2.f * r, r, c, t);
                else if (square)
                    Stroke(canvas, cx - 0.9f * r, cy - 0.9f * r, 1.8f * r, 1.8f * r, 1.5f * k, c, t);
                else
                {
                    line(0.f, -1.f, 0.95f, 0.72f);
                    line(0.95f, 0.72f, -0.95f, 0.72f);
                    line(-0.95f, 0.72f, 0.f, -1.f);
                }
            }

            void Inset(Canvas &canvas, float x, float y, float w, float h, float radius, Color c, float thickness)
            {
                Stroke(canvas, x, y, w, h, radius, c, thickness);
            }

            void Line(Canvas &canvas, float x0, float y0, float x1, float y1, float width, Color c)
            {
                const int slot = Slot(canvas);
                if (slot >= 0) Record::Line(slot, Sx(x0), Sy(y0), Sx(x1), Sy(y1), Sl(width), c);
            }

            void Circle(Canvas &canvas, float cx, float cy, float r, Color c)
            {
                Fill(canvas, cx - r, cy - r, 2.f * r, 2.f * r, r, c);
            }

            void Arc(Canvas &canvas, float cx, float cy, float r, float width, float turn, Color c)
            {
                turn = std::max(0.f, std::min(1.f, turn));
                if (turn <= 0.f) return;
                const int steps = std::max(2, (int)(turn * 60.f));
                float px = cx, py = cy - r;
                for (int i = 1; i <= steps; i++)
                {
                    const float a = turn * 6.2831853f * i / steps;
                    const float nx = cx + std::sin(a) * r, ny = cy - std::cos(a) * r;
                    Line(canvas, px, py, nx, ny, width, c);
                    px = nx; py = ny;
                }
            }

            void Shape(Canvas &canvas, const float *xy, int points, Color c)
            {
                const int slot = Slot(canvas);
                if (slot < 0 || points < 3 || points > 250) return;
                float pts[500];
                for (int i = 0; i < points; i++) { pts[i * 2] = Sx(xy[i * 2]); pts[i * 2 + 1] = Sy(xy[i * 2 + 1]); }
                Record::Path(slot, pts, points, c);
            }

            // .chip: h 46, radius 23, padding L 8 / R 20, gap 10, #14182B, inset 2 px white .16,
            // a hard 5 px drop rgba(8,12,30,.35); text 22 / 900.
            float ChipWidth(const char *button, const std::string &label)
            {
                const Slice *face = FindSlice(button);
                float w = 8.f + (face ? face->shapeW : 0.f);
                if (!label.empty()) w += (face ? 10.f : 8.f) + TextWidth(label, ChipText());
                return w + (label.empty() ? 8.f : 20.f);
            }

            float Chip(Canvas &canvas, float x, float y, const char *button, const std::string &label)
            {
                const float w = ChipWidth(button, label);
                Fill(canvas, x, y + 5.f, w, 46.f, 23.f, Rgb(8, 12, 30, 89));
                Fill(canvas, x, y, w, 46.f, 23.f, ChipFill);
                Inset(canvas, x, y, w, 46.f, 23.f, Rgb(255, 255, 255, 41));
                float at = x + 8.f;
                if (const Slice *face = FindSlice(button))
                {
                    DrawSlice(canvas, face->id, at, y + (46.f - face->shapeH) / 2.f);
                    at += face->shapeW + 10.f;
                }
                if (!label.empty()) DrawText(canvas, label, at, y + 23.f, ChipText(), Anchor::Mid);
                return w;
            }

            float StatusPillWidth(const std::string &text)
            {
                return 32.f + TextWidth(text, Status());
            }

            float StatusPill(Canvas &canvas, float x, float y, const std::string &text, Color fill, Color textColour)
            {
                const float w = StatusPillWidth(text);
                Fill(canvas, x - 3.f, y - 3.f, w + 6.f, 40.f, 20.f, Ink);
                Fill(canvas, x, y, w, 34.f, 17.f, fill);
                DrawText(canvas, text, x + 16.f, y + 17.f, Status(textColour), Anchor::Mid);
                return w;
            }

            // .row: rgba(8,24,70,.42), radius 12, inset 2 px white .1; key column rgba(8,20,60,.55),
            // key text 20 / 1px at left 20, value 25 at left keyW + 22.
            void InfoRow(Canvas &canvas, float x, float y, float w, float h, float keyW, const std::string &key,
                         const std::string &value, float valueSize)
            {
                float xy[2 * 32];
                const float left[4] = { 12.f, 0.f, 0.f, 12.f }, right[4] = { 0.f, 12.f, 12.f, 0.f };
                Shape(canvas, xy, RoundedPoly(xy, x, y, keyW, h, left), Rgb(8, 20, 60, 140));
                Shape(canvas, xy, RoundedPoly(xy, x + keyW, y, w - keyW, h, right), Rgb(8, 24, 70, 107));
                Inset(canvas, x, y, w, h, 12.f, Rgb(255, 255, 255, 26));
                if (!key.empty()) DrawText(canvas, key, x + 20.f, y + h / 2.f, RowKey(), Anchor::Mid, Align::Left, keyW - 24.f);
                if (!value.empty())
                    DrawText(canvas, value, x + keyW + 22.f, y + h / 2.f, RowValue(valueSize), Anchor::Mid, Align::Left,
                             w - keyW - 42.f);
            }

            void TextBacking(Canvas &canvas, float x, float y, float w, float h)
            {
                Fill(canvas, x, y, w, h, 10.f, Rgb(8, 16, 44, 168));
                Inset(canvas, x, y, w, h, 10.f, Rgb(255, 255, 255, 36));
            }

            void ProgressBar(Canvas &canvas, float x, float y, float fraction)
            {
                fraction = std::max(0.f, std::min(1.f, fraction));
                Fill(canvas, x, y, 300.f, 12.f, 6.f, Rgb(0x0C, 0x10, 0x24));
                if (fraction > 0.f)
                {
                    const float w = std::max(12.f, 300.f * fraction);
                    Fill(canvas, x, y, w, 12.f, 6.f, Busy);
                    // The gradient's light start (#FFE27A), fading over the first third of the fill.
                    Fill(canvas, x, y, std::min(w, 100.f), 12.f, 6.f, Rgb(0xFF, 0xE2, 0x7A, 150));
                }
                Inset(canvas, x, y, 300.f, 12.f, 6.f, Rgb(255, 255, 255, 46));
            }

            void Shade(Canvas &canvas, float alpha)
            {
                Fill(canvas, 0.f, 0.f, 1920.f, 1080.f, 0.f, Rgb(6, 12, 34, (u8)(alpha * 255.f + 0.5f)));
            }

            void ModalShade(Canvas &canvas, float alpha)
            {
                Shade(canvas, alpha);
#if SD_COVER_MODALS
                Theme::DropPromptHits();
#endif
            }
        }
    }
}
