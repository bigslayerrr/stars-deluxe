#include "Screens/SkipHint.hpp"
#include "Screens/Dialogue.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>

#include <3ds.h>
#include <CTRPluginFramework.hpp>

#include "CutsceneSkip.hpp"
#include "Lang.hpp"
#include "Screens/DrawnTaps.hpp"
#include "Screens/Notice.hpp"
#include "Screens/XMenuGrid.hpp"
#include "Settings.hpp"
#include "UI/Design.hpp"
#include "UI/Device.hpp"
#include "UI/Layer.hpp"
#include "UI/Record.hpp"
#include "UI/StyleD.hpp"
#include "UI/Theme.hpp"

// The cut-scene skip's hint and cover, overhauled (owner approved the mockups 18 Dec:
// the design files, D "Alola Edge" and E "Hau'oli Honeycomb"). Sizes are the mockups'
// 1920 x 1080 numbers through StyleD::MX / MY.
//
//  - The hint: a plate at the top right (D: hex ends; E: a white capsule with a hex gem). Idle it
//    says "Hold to skip" beside the Y badge, and tucks to the badge after 3.5 s. Holding Y fills a
//    gold ring (E: a hex trace) with the real hold time. Skipping, the plate is gold. Afterwards,
//    for 1.6 s: "Skipped" (with the time saved), "Skip stopped" (B) or "Your choice" (a choice
//    came up); then it slides up and away.
//  - The cover: the same two half-screen layers as before (each under the host's 360 x 200 modal
//    limit). D: a striped navy wipe in from the right with a gold rim, off to the left when the
//    scene ends, back out to the right after B. E: honeycomb cells bloom out from the hint's corner
//    and close back toward it. On it, once up: a gold (E: teal gem) fast-forward badge, "Skipping
//    ahead", a line on what still happens, live counters and the B chip. A choice lifts it with a
//    quick fade; Menu Motion: Reduced uses fades for everything.
//  - Nothing loops. What moves is real state: the hold ring and the counters.
namespace OneScreen
{
    using namespace CTRPluginFramework;
    namespace T = UI::Theme;
    namespace SD = UI::StyleD;
    using SD::MX;
    using SD::MY;
    using SD::Tone;

    namespace
    {
        // ---------------------------------------------------------------- timings (ms)
        constexpr u32 EnterMs = 420, TuckAfterMs = 3500, TuckMs = 320, OpenMs = 200, DrainMs = 150;
        constexpr u32 ToastMs = 1600, ExitMs = 300;
        constexpr u32 WipeInMs = 340, WipeOutMs = 380, WipeBackMs = 300, HexMs = 400, CellMs = 160;
        constexpr u32 FadeInMs = 180, FadeOutMs = 260, ChoiceFadeMs = 180;
        constexpr u32 CounterRedrawMs = 250;

        float OutCubic(float p) { p = std::min(1.f, std::max(0.f, p)); const float q = 1 - p; return 1 - q * q * q; }
        float InOutCubic(float p)
        {
            p = std::min(1.f, std::max(0.f, p));
            return p < 0.5f ? 4 * p * p * p : 1 - std::pow(-2 * p + 2, 3.f) / 2;
        }
        float Prog(u64 now, u64 start, u32 dur) { return dur == 0 || now >= start + dur ? 1.f : now <= start ? 0.f : (float)(now - start) / dur; }
        UI::Color Mix(UI::Color a, UI::Color b, float t)
        {
            t = std::min(1.f, std::max(0.f, t));
            return UI::Rgb((u8)(a.r + (b.r - a.r) * t), (u8)(a.g + (b.g - a.g) * t), (u8)(a.b + (b.b - a.b) * t), (u8)(a.a + (b.a - a.a) * t));
        }
        UI::Color Alpha(UI::Color c, float a) { c.a = (u8)(c.a * std::min(1.f, std::max(0.f, a))); return c; }

        // ---------------------------------------------------------------- colours (mockup)
        constexpr UI::Color Ink = UI::Rgb(0x0B, 0x15, 0x30);
        constexpr UI::Color White = UI::Rgb(0xFF, 0xFF, 0xFF);
        constexpr UI::Color Gold = UI::Rgb(0xFF, 0xD2, 0x3F);
        constexpr UI::Color OnGold = UI::Rgb(0x3A, 0x24, 0x00), OnGold2 = UI::Rgb(0x5A, 0x3A, 0x00);
        constexpr UI::Color LabelD = UI::Rgb(0xBF, 0xE6, 0xFF);
        constexpr UI::Color PillText = UI::Rgb(0x1B, 0x2A, 0x4A), PillSub = UI::Rgb(0x4A, 0x6A, 0x8A);
        constexpr UI::Color Mint = UI::Rgb(0x8F, 0xF7, 0xDF);
        constexpr UI::Color SubE = UI::Rgb(0xC8, 0xFF, 0xF2);
        constexpr UI::Color ChipFill = UI::Rgb(0x14, 0x18, 0x2B);
        constexpr UI::Color TrackFill = UI::Rgb(0x0C, 0x10, 0x24);
        constexpr UI::Color SavedGreen = UI::Rgb(0x1F, 0xAE, 0x6A);
        // D cover: the dock's blue taken to navy; E cover: E's BLUE panel taken deeper.
        constexpr UI::Color CoverDTop = UI::Rgb(0x12, 0x3E, 0x8E), CoverDBottom = UI::Rgb(0x0B, 0x15, 0x30);
        constexpr UI::Color CoverETop = UI::Rgb(0x14, 0x80, 0x9E), CoverEBottom = UI::Rgb(0x08, 0x3E, 0x58);
        constexpr UI::Color CoverETint = UI::Rgb(0x2A, 0xA6, 0xC8);

        bool StyleE(void) { return CutsceneSkipHint().style == 1; }

        // ---------------------------------------------------------------- words
        // Alola Edge and Honeycomb set theirs like their other screens: the host draws them in the
        // player's font (ui_font: Nunito or the game's own). The Current look, and a host without the
        // slices, keep the plates' labels. `lineH` is the label's height, `size` the mockup's px.
        namespace DS = UI::Design;
        namespace MK = UI::MenuKit;
        struct Face { s32 lineH; float size; u16 weight; float spacing; };
        constexpr Face LabelF = { 4, 16.f, 1000, 1.f }, MainF = { 7, 30.f, 1000, 0.f }, PillF = { 5, 20.f, 1000, 0.f };
        bool HdWords(void) { return GetSettings().uiStyle != UiStyle::Current && UI::Record::HostDrawsSlices(); }
        MK::TextStyle StyleOf(const Face &f, UI::Color c, bool outline)
        {
            MK::TextStyle s;
            s.size = f.size;
            s.weight = f.weight;
            s.colour = c;
            s.spacing = f.spacing;
            s.outline = !outline ? DS::Outline::None : f.size >= 34.f ? DS::Outline::O3 : DS::Outline::O2;
            return s;
        }
        s32 WordWidth(const std::string &text, const Face &f)
        {
            return HdWords() ? (s32)std::ceil(MK::TextW(text, StyleOf(f, UI::Rgb(0, 0, 0), false))) : SD::LabelWidth(text, f.lineH);
        }
        void Word(UI::Canvas &canvas, const std::string &text, const UI::Rect &box, const Face &f, UI::Color c, UI::Align align, bool outline)
        {
            if (HdWords()) MK::Text(canvas, text, box, StyleOf(f, c, outline), align);
            else SD::Label(canvas, text, box, f.lineH, c, align, outline);
        }
        // What a drawn word depends on: the font, and the picture's shape (FontEpoch moves with both).
        int FontKey(void) { return (int)DS::FontEpoch() * 2 + (T::UsingGameFont() ? 1 : 0); }

        // ---------------------------------------------------------------- polygons
        struct Poly
        {
            static constexpr int Max = 16;
            float xy[2 * Max];
            int n = 0;
            void Add(float x, float y) { if (n < Max) { xy[2 * n] = x; xy[2 * n + 1] = y; n++; } }
        };
        // Keeps the part where a*x + b*y + c >= 0 (Sutherland-Hodgman, one half-plane).
        Poly ClipHalf(const Poly &p, float a, float b, float c)
        {
            Poly out;
            for (int i = 0; i < p.n; i++)
            {
                const int j = (i + 1) % p.n;
                const float ax = p.xy[2 * i], ay = p.xy[2 * i + 1], bx = p.xy[2 * j], by = p.xy[2 * j + 1];
                const float fa = a * ax + b * ay + c, fb = a * bx + b * by + c;
                if (fa >= 0) out.Add(ax, ay);
                if ((fa >= 0) != (fb >= 0)) { const float t = fa / (fa - fb); out.Add(ax + (bx - ax) * t, ay + (by - ay) * t); }
            }
            return out;
        }
        Poly ClipRows(const Poly &p, float y0, float y1) { return ClipHalf(ClipHalf(p, 0, 1, -y0), 0, -1, y1); }
        void Fill(UI::Canvas &canvas, const Poly &p, UI::Color c) { if (p.n >= 3 && c.a > 0) canvas.FillPath(p.xy, p.n, c); }
        Poly Quad(float x0, float y0, float x1, float y1, float x2, float y2, float x3, float y3)
        {
            Poly p; p.Add(x0, y0); p.Add(x1, y1); p.Add(x2, y2); p.Add(x3, y3); return p;
        }

        // ---------------------------------------------------------------- glyphs (24-unit boxes, as the mockup)
        enum class Glyph : u8 { None, FastForward, Tick, Pause, Choice };
        void DrawGlyph(UI::Canvas &canvas, Glyph g, float cx, float cy, float size, UI::Color c)
        {
            const float kx = size / 24 * 4.5f / 4.8f, ky = size / 24;   // square on the 16:9 display
            auto X = [&](float u) { return cx + (u - 12) * kx; };
            auto Y = [&](float v) { return cy + (v - 12) * ky; };
            switch (g)
            {
            case Glyph::FastForward:
                canvas.FillTriangle(X(3), Y(4.5f), X(12.5f), Y(12), X(3), Y(19.5f), c);
                canvas.FillTriangle(X(12), Y(4.5f), X(21.5f), Y(12), X(12), Y(19.5f), c);
                break;
            case Glyph::Tick:
                canvas.Line(X(5), Y(12.5f), X(9.6f), Y(17), 3.4f * ky, c);
                canvas.Line(X(9.6f), Y(17), X(19), Y(7.5f), 3.4f * ky, c);
                break;
            case Glyph::Pause:
                canvas.FillRoundRect(UI::Rect{ (s32)X(5.5f), (s32)Y(4.5f), std::max<s32>(1, (s32)(4.6f * kx)), (s32)(15 * ky) }, 1, c);
                canvas.FillRoundRect(UI::Rect{ (s32)X(13.9f), (s32)Y(4.5f), std::max<s32>(1, (s32)(4.6f * kx)), (s32)(15 * ky) }, 1, c);
                break;
            case Glyph::Choice:
                T::FillCircle(canvas, X(5.5f), Y(7.5f), 2.2f * ky, c);
                T::FillCircle(canvas, X(5.5f), Y(16.5f), 2.2f * ky, c);
                canvas.Line(X(11), Y(7.5f), X(19), Y(7.5f), 3.2f * ky, c);
                canvas.Line(X(11), Y(16.5f), X(19), Y(16.5f), 3.2f * ky, c);
                break;
            default: break;
            }
        }

        // An arc from 12 o'clock, clockwise, `turn` of a circle (the hold ring).
        void Arc(UI::Canvas &canvas, float cx, float cy, float r, float turn, float width, UI::Color c)
        {
            if (turn <= 0.0f) return;
            const float rx = r * 4.5f / 4.8f;
            const int steps = std::max(2, (int)(turn * 36.0f + 0.5f));
            float px = cx, py = cy - r;
            for (int i = 1; i <= steps; i++)
            {
                const float a = -1.5707964f + turn * 6.2831855f * i / steps;
                const float x = cx + rx * std::cos(a), y = cy + r * std::sin(a);
                canvas.Line(px, py, x, y, width, c);
                px = x; py = y;
            }
        }
        // A filled disc of radius r (round on the 16:9 display).
        void Disc(UI::Canvas &canvas, float cx, float cy, float r, UI::Color c)
        {
            Poly p;
            for (int k = 0; k < 16; k++)
            {
                const float a = 6.2831855f * k / 16;
                p.Add(cx + r * 4.5f / 4.8f * std::cos(a), cy + r * std::sin(a));
            }
            Fill(canvas, p, c);
        }
        // A share of a flat-top hexagon's outline from the middle of its top edge, clockwise (E's ring).
        void HexTrace(UI::Canvas &canvas, float cx, float cy, float rx, float ry, float p, float width, UI::Color c)
        {
            if (p <= 0) return;
            float vx[6], vy[6];
            for (int k = 0; k < 6; k++) { const float a = -2.0943952f + 1.0471976f * k; vx[k] = cx + rx * std::cos(a); vy[k] = cy + ry * std::sin(a); }
            const float sx = (vx[0] + vx[1]) / 2, sy = (vy[0] + vy[1]) / 2;
            const float px[8] = { sx, vx[1], vx[2], vx[3], vx[4], vx[5], vx[0], sx };
            const float py[8] = { sy, vy[1], vy[2], vy[3], vy[4], vy[5], vy[0], sy };
            const float seg[7] = { .5f, 1, 1, 1, 1, 1, .5f };
            float left = p * 6;
            for (int i = 0; i < 7 && left > 0; i++)
            {
                const float f = std::min(1.f, left / seg[i]);
                left -= seg[i];
                canvas.Line(px[i], py[i], px[i] + (px[i + 1] - px[i]) * f, py[i] + (py[i + 1] - py[i]) * f, width, c);
            }
        }

        // ---------------------------------------------------------------- the hint
        enum class Mode : u8 { Hidden, Idle, Skipping, Done, Stopped, Choice };

        UI::Layer s_layer;
        // The top right, both rows: the hint sits in the first, or under a notice when one is up.
        constexpr UI::Rect Area = { 8, 4, 390, 74 };
        constexpr s32 SecondRow = 34;

        struct HintState
        {
            Mode mode = Mode::Hidden;
            float expand = 1.f;      // 0 tucked to the badge, 1 open
            float ring = 0.f;        // the hold, 0..1
            float exit = 0.f;        // 0..1: sliding up and away (toasts)
            u32 savedMs = 0;
        };

        struct Copy { std::string label, main; };
        Copy CopyFor(Mode m, bool press)
        {
            Copy c;
            c.label = m == Mode::Choice ? TR("skip.paused", "SKIP PAUSED", "Cut-scene skip hint, small capitals above the main line when the skip let go at a choice. Max 14")
                                        : TR("skip.label", "CUTSCENE", "Cut-scene skip hint, small capitals above the main line. Max 12");
            switch (m)
            {
            case Mode::Skipping: c.main = TR("skip.running", "Skipping", "Cut-scene skip hint while it skips. Max 16"); break;
            case Mode::Done:     c.main = TR("skip.done", "Skipped", "Cut-scene skip hint after a skipped scene ended. Max 14"); break;
            case Mode::Stopped:  c.main = TR("skip.stopped", "Skip stopped", "Cut-scene skip hint after B stopped a skip. Max 16"); break;
            case Mode::Choice:   c.main = TR("skip.choice", "Your choice", "Cut-scene skip hint when a choice came up (the skip lets go so the player answers). Max 16"); break;
            default:
                c.main = press ? TR("skip.press", "Press to skip", "Cut-scene skip hint beside the Y button: one press skips. Max 16")
                               : TR("skip.hold", "Hold to skip", "Cut-scene skip hint beside the Y button: hold it to skip. Max 16");
            }
            return c;
        }
        std::string SavedText(u32 ms)
        {
            if (ms < 1000) return "";
            char n[12];
            std::snprintf(n, sizeof n, "%lu", (unsigned long)((ms + 500) / 1000));
            std::string t = TR("skip.saved", "%s s saved", "Cut-scene skip hint after a skipped scene: the time it saved (%s is the number of seconds). Max 12");
            const size_t at = t.find("%s");
            if (at != std::string::npos) t.replace(at, 2, n);
            return t;
        }

        // Draws the hint into `canvas`. `right` is its right edge, `top` its top.
        void DrawHint(UI::Canvas &canvas, const HintState &st, bool press, s32 right, s32 top)
        {
            const bool e = StyleE();
            const Copy copy = CopyFor(st.mode, press);
            const std::string extra = st.mode == Mode::Done ? SavedText(st.savedMs) : "";
            const s32 H = e ? MY(64) : MY(72);
            const s32 textW = std::max(WordWidth(copy.main, MainF), WordWidth(copy.label, LabelF));
            const s32 extraW = extra.empty() ? 0 : WordWidth(extra, PillF) + MX(32) + MX(14);
            // The badge part: D, the cut plus the ring (78 px); E, the gem (84 px).
            const float cut = H * 0.3f;
            const s32 badgeW = e ? MX(84) : (s32)(cut + MX(84));
            const s32 full = badgeW + MX(12) + textW + extraW + (e ? MX(34) : (s32)cut + MX(10));
            const s32 w = badgeW + (s32)((full - badgeW) * st.expand + 0.5f);
            // A toast leaves upward, out of the layer's top edge.
            const s32 y = top - (s32)((top - Area.y + H + MY(8)) * OutCubic(st.exit) + 0.5f);
            const s32 x = right - w;
            const bool gold = st.mode == Mode::Skipping;
            const float bcx = e ? x + MX(42) : x + cut + MX(45), bcy = y + H * 0.5f;

            // The plate, once open enough to show past the badge.
            if (st.expand > 0.02f)
            {
                const Tone tone = gold ? Tone::Gold
                                : e ? Tone::Pill
                                : st.mode == Mode::Done ? Tone::Teal : st.mode == Mode::Stopped ? Tone::Grey : Tone::Navy;
                const UI::Rect plate = e ? UI::Rect{ x + MX(42), y, w - MX(42), H } : UI::Rect{ x, y, w, H };
                SD::TonePlate(canvas, plate, tone, e);
                if (st.expand > 0.5f)
                {
                    // Text only when it has room (the tuck hides it, it doesn't squeeze it).
                    // E's plate is 8 px less high than D's, so its lines stand that much closer.
                    const s32 tx = x + badgeW + MX(12);
                    const s32 room = std::max<s32>(0, right - (e ? MX(30) : (s32)cut) - tx - extraW);
                    const UI::Color labelC = gold ? OnGold2 : e ? PillSub : LabelD;
                    const UI::Color mainC = gold ? OnGold : e ? PillText : White;
                    const bool outline = !gold && !e;
                    Word(canvas, copy.label, UI::Rect{ tx, y + MY(e ? 5 : 9), room, MY(18) }, LabelF, labelC, UI::Align::Left, outline);
                    Word(canvas, copy.main, UI::Rect{ tx, y + MY(e ? 24 : 30), room, MY(34) }, MainF, mainC, UI::Align::Left, outline);
                    if (!extra.empty())
                    {
                        // A status pill (h 34, a 3 px ink ring): D dark with gold text, E green with white.
                        const s32 pw = extraW - MX(14), ph = MY(34) + 1;
                        const UI::Rect pill = { tx + textW + MX(14), (s32)(bcy - ph / 2), pw, ph };
                        canvas.FillRoundRect(UI::Rect{ pill.x - 1, pill.y - 1, pill.w + 2, pill.h + 2 }, (ph + 2) / 2, Ink);
                        canvas.FillRoundRect(pill, ph / 2, e ? SavedGreen : ChipFill);
                        Word(canvas, extra, pill, PillF, e ? White : Gold, UI::Align::Center, false);
                    }
                }
            }

            // The badge. D: button_key_46 in a ring_base track; E: the hex gem.
            const Glyph glyph = st.mode == Mode::Skipping ? Glyph::FastForward : st.mode == Mode::Done ? Glyph::Tick
                              : st.mode == Mode::Stopped ? Glyph::Pause : st.mode == Mode::Choice ? Glyph::Choice : Glyph::None;
            if (!e)
            {
                const float R = MY(33), w1 = MY(12), w2 = MY(7);
                // ring_base: a #0C1024 disc in a 12 px ink ring, a faint white track on it.
                Disc(canvas, bcx, bcy, R + w1 / 2, Ink);
                Disc(canvas, bcx, bcy, R - w1 / 2 + 0.5f, TrackFill);
                Arc(canvas, bcx, bcy, R, 1.f, w2, UI::Rgb(0xFF, 0xFF, 0xFF, 0x26));
                if (st.mode == Mode::Idle && st.ring > 0) Arc(canvas, bcx, bcy, R, st.ring, w2, Gold);
                const s32 faceH = MY(46);
                if (glyph == Glyph::None && HdWords())
                    MK::ButtonGlyph(canvas, bcx, bcy, (float)faceH, T::Button::Y);
                else if (glyph == Glyph::None)
                    SD::ButtonBadge(canvas, (s32)std::lround(bcx), (s32)std::lround(bcy), faceH, T::Button::Y);   // rounded, not cut: cut, the Y sat 0.8 px left of the ring's centre
                else
                {
                    const UI::Color face = st.mode == Mode::Skipping ? Ink : st.mode == Mode::Done ? UI::Rgb(0x38, 0xD0, 0x58)
                                         : st.mode == Mode::Stopped ? UI::Rgb(0x6E, 0x78, 0x90) : Gold;
                    T::FillCircle(canvas, bcx, bcy, faceH * 0.5f + 0.7f, Ink);
                    T::FillCircle(canvas, bcx, bcy, faceH * 0.5f, face);
                    DrawGlyph(canvas, glyph, bcx, bcy, MY(26), st.mode == Mode::Skipping ? Gold : st.mode == Mode::Choice ? OnGold : White);
                }
            }
            else
            {
                const float ry = MY(36), rx = MX(36) * 1.0f;
                Poly track;   // the ink hex behind the gem and its gold trace
                for (int k = 0; k < 6; k++)
                {
                    const float a = -2.0943952f + 1.0471976f * k;
                    track.Add(bcx + (rx + MX(6)) * std::cos(a), bcy + (ry + MY(6)) * std::sin(a));
                }
                Poly drop = track;
                for (int k = 0; k < drop.n; k++) drop.xy[2 * k + 1] += MY(6);
                Fill(canvas, drop, UI::Rgb(0x08, 0x0A, 0x1E, 0x5C));
                Fill(canvas, track, Ink);
                const Tone tone = st.mode == Mode::Skipping || st.mode == Mode::Choice ? Tone::Gold : st.mode == Mode::Done ? Tone::Green
                                : st.mode == Mode::Stopped ? Tone::Grey : Tone::ETeal;
                SD::ToneGem(canvas, bcx, bcy, rx - MX(6), ry - MY(6), tone);
                // Over the gem: its own ink rim reaches this far out and covered the trace.
                if (st.mode == Mode::Idle && st.ring > 0) HexTrace(canvas, bcx, bcy, rx + MX(2), ry + MY(2), st.ring, 6 / 4.5f, Gold);
                if (glyph == Glyph::None && GetSettings().glyphs == GlyphFamily::PlayStation)
                    SD::ButtonBadge(canvas, (s32)std::lround(bcx), (s32)std::lround(bcy), MY(40), T::Button::Y);   // the font has no PlayStation shapes
                else if (glyph == Glyph::None)
                    Word(canvas, T::ButtonName(T::Button::Y, GetSettings().glyphs), UI::Rect{ (s32)(bcx - MX(30)), (s32)(bcy - MY(16)), MX(60), MY(32) },
                         Face{ MY(26), 30.f, 1000, 0.f }, White, UI::Align::Center, true);
                else
                    DrawGlyph(canvas, glyph, bcx, bcy, MY(26), st.mode == Mode::Skipping || st.mode == Mode::Choice ? OnGold : White);
            }
        }

        // ---------------------------------------------------------------- the cover
        UI::Layer s_cover[2];
        constexpr UI::Rect CoverHalf[2] = { { 0, 0, 400, 120 }, { 0, 120, 400, 120 } };
        // The upper half's layer has one row more, and its solid fills run on into it under the lower half: where the two only
        // touched, the game shone through as a thin line (at most window sizes).
        constexpr UI::Rect CoverArea[2] = { { 0, 0, 400, 121 }, { 0, 120, 400, 120 } };
        float SolidBottom(const UI::Rect &half) { return (float)half.Bottom() + (half.y == 0 ? 1.f : 0.f); }
        enum class Cover : u8 { Down, In, Up, Out };
        enum class Leave : u8 { Wipe, Back, Fade };
        struct CoverAnim
        {
            Cover state = Cover::Down;
            Leave leave = Leave::Wipe;
            bool fade = false;      // this transition is a fade (Reduced, a choice, a stall)
            u64 start = 0;          // when the transition started
            u64 upAt = 0;           // when it was fully up (the centre content enters from here)
        };
        CoverAnim s_anim;

        u32 InMs(void) { return s_anim.fade ? FadeInMs : StyleE() ? HexMs : WipeInMs; }
        u32 OutMs(void)
        {
            if (s_anim.fade) return s_anim.leave == Leave::Fade && !GetSettings().reducedMotion ? ChoiceFadeMs : FadeOutMs;
            return StyleE() ? HexMs : s_anim.leave == Leave::Back ? WipeBackMs : WipeOutMs;
        }

        // D: the covered region between two edges that lean like the stripes (600 px over the screen).
        constexpr float Slant = 400.f * 600 / 1920;
        // The layer is the 400 px of the 3DS's screen; the picture goes on past them on 16:9 and wider
        // (13 px a side on 16:9). The cover ends 2 px outside the picture.
        float CoverLeft(void) { return std::min(0.f, DS::Sx(DS::PictureLeft())) - 2.f; }
        float CoverRight(void) { return 400.f - CoverLeft(); }
        struct Wipe { float left, right; float alpha; };   // covered: left(y) <= x <= right(y), edge(y) = e - Slant * y / 240

        Wipe WipeAt(float p, bool in, Leave leave, bool fade)
        {
            // Off to the right: past the side also at the bottom, where the edge has leaned `Slant` to the left.
            const float out = CoverRight() + Slant + 4, gone = CoverLeft() - 4, span = out - gone;
            if (fade) return { -1e4f, 1e4f, in ? InOutCubic(p) : 1 - InOutCubic(p) };
            if (in) return { out - span * OutCubic(p), 1e4f, 1.f };
            if (leave == Leave::Back) return { gone + span * InOutCubic(p), 1e4f, 1.f };
            return { -1e4f, out - span * InOutCubic(p), 1.f };
        }

        // The covered part of a row band [y0, y1] as one convex outline.
        Poly CoveredBand(const Wipe &w, float y0, float y1)
        {
            const float L = CoverLeft(), R = CoverRight();
            const float l0 = std::max(L, w.left - Slant * y0 / 240), l1 = std::max(L, w.left - Slant * y1 / 240);
            const float r0 = std::min(R, w.right - Slant * y0 / 240), r1 = std::min(R, w.right - Slant * y1 / 240);
            Poly p;
            if (r0 <= l0 && r1 <= l1) return p;
            return Quad(l0, y0, std::max(l0, r0), y0, std::max(l1, r1), y1, l1, y1);
        }

        void DrawCoverD(UI::Canvas &canvas, const UI::Rect &half, const Wipe &w, bool leading, bool trailing)
        {
            const float y0 = (float)half.y, y1 = (float)half.Bottom();
            // The fill: the gradient in bands (one element each), cut to the covered region.
            constexpr int Bands = 6;
            for (int b = 0; b < Bands; b++)
            {
                const float a = y0 + (y1 - y0) * b / Bands, z = y0 + (y1 - y0) * (b + 1) / Bands;
                // Solid, each band runs on to the bottom under the next ones: where two only touch, the
                // host's smooth edges let a thin line of the game through. Fading, that would show double.
                Fill(canvas, CoveredBand(w, a, w.alpha >= 1.f ? SolidBottom(half) : z), Alpha(Mix(CoverDTop, CoverDBottom, (a + z) / 2 / 240), w.alpha));
            }
            // D's stripes: 22 px bands every 60 px, 600 px across the height, white at 7 %.
            const float period = 400.f * 60 / 1920, width = 400.f * 22 / 1920;
            const Poly region = CoveredBand(w, y0, y1);
            if (region.n >= 3)
                for (float sx = std::floor((CoverLeft() - width) / period) * period; sx < CoverRight() + Slant; sx += period)
                {
                    Poly band = Quad(sx, 0, sx + width, 0, sx + width - Slant, 240, sx - Slant, 240);
                    band = ClipRows(band, y0, y1);
                    // cut to the covered region (two leaning edges)
                    if (w.left > -1e3f) band = ClipHalf(band, 1, Slant / 240, -w.left);          // x + Slant*y/240 - left >= 0
                    if (w.right < 1e3f) band = ClipHalf(band, -1, -Slant / 240, w.right);
                    Fill(canvas, band, UI::Rgb(0xFF, 0xFF, 0xFF, (u8)(18 * w.alpha)));
                }
            // The moving edge: a gold band with an ink line, like a plate's rim.
            auto edge = [&](float e, float side) {
                const float ink = 4.f * 400 / 1920, gold = 14.f * 400 / 1920;
                auto band = [&](float a, float b, UI::Color c) {
                    const float lo = std::min(a, b), hi = std::max(a, b);
                    Fill(canvas, Quad(lo - Slant * y0 / 240, y0, hi - Slant * y0 / 240, y0, hi - Slant * y1 / 240, y1, lo - Slant * y1 / 240, y1), c);
                };
                band(e - ink * side, e + (gold + ink) * side, Ink);
                band(e, e + gold * side, Gold);
            };
            if (leading) edge(w.left, -1);
            if (trailing) edge(w.right, 1);
        }

        // E: flat-top cells, r 78 px, in columns 1.5 r apart; odd columns half a cell down.
        constexpr float CellRx = 78.f * 400 / 1920, CellRy = 78.f * 240 / 1080;
        constexpr float OriginX = 1700.f * 400 / 1920, OriginY = 86.f * 240 / 1080;
        float CellScale(float k, float p, bool in, Leave leave)
        {
            const float total = HexMs, stagger = total - CellMs;
            if (in) return OutCubic((p * total - k * stagger) / CellMs);
            const float kk = leave == Leave::Back ? 1 - k : k;
            return 1 - OutCubic((p * total - kk * stagger) / CellMs);
        }
        void DrawCoverE(UI::Canvas &canvas, const UI::Rect &half, float p, bool in, Leave leave, bool fade, float alpha)
        {
            const float stepX = CellRx * 1.5f, stepY = CellRy * 1.7320508f;
            const float reach = OriginX - CoverLeft();
            const float dmax = std::sqrt(reach * reach + (240 - OriginY) * (240 - OriginY)) + CellRx;
            for (int col = (int)std::floor((CoverLeft() - CellRx) / stepX) + 1; col * stepX - CellRx < CoverRight(); col++)
                for (int row = -1; row * stepY < 240 + stepY; row++)
                {
                    const float cx = col * stepX, cy = row * stepY + ((col & 1) ? stepY / 2 : 0);
                    if (cy + CellRy < half.y || cy - CellRy > half.Bottom()) continue;
                    const float dx = (cx - OriginX) * 4.8f / 4.5f, dy = cy - OriginY;
                    const float k = std::min(1.f, std::sqrt(dx * dx + dy * dy) / (dmax * 1.05f));
                    const float s = fade ? 1.f : CellScale(k, p, in, leave);
                    if (s <= 0.01f) continue;
                    UI::Color fill = Mix(CoverETop, CoverEBottom, cy / 240);
                    if ((row * 7 + col * 3) % 5 == 0) fill = Mix(fill, CoverETint, 0.18f);
                    auto hex = [&](float sc, UI::Color c) {
                        Poly h;
                        for (int i = 0; i < 6; i++)
                        {
                            const float a = -2.0943952f + 1.0471976f * i;
                            h.Add(cx + CellRx * sc * std::cos(a), cy + CellRy * sc * std::sin(a));
                        }
                        Fill(canvas, ClipRows(h, (float)half.y, s >= 0.99f && alpha >= 1.f ? SolidBottom(half) : (float)half.Bottom()), c);
                    };
                    if (s >= 0.99f)
                    {
                        hex(1.03f, Alpha(Mix(fill, Ink, 0.35f), alpha));   // the grout
                        hex(0.95f, Alpha(fill, alpha));
                    }
                    else
                    {
                        hex(s * 1.02f, Alpha(Mint, 0.55f * alpha));       // the blooming rim
                        hex(s * 0.94f, Alpha(fill, alpha));
                    }
                }
        }

        // ---------------------------------------------------------------- the centre of the cover
        struct Centre { u32 lines = 0, scenes = 0; };
        std::string Count(u32 n, const char *one, const char *many)
        {
            char t[48];
            std::snprintf(t, sizeof t, "%lu", (unsigned long)n);
            return std::string(t) + " " + (n == 1 ? one : many);
        }
        void DrawCentre(UI::Canvas &canvas, const UI::Rect &half, const Centre &c, u64 now, bool reduced)
        {
            const bool e = StyleE();
            const float cx = 200;
            auto entr = [&](float delay) {   // spec §4: kind u, 60 px from below, 0.42 s outCubic, 50 ms apart
                if (reduced) return 0.f;
                return (1 - OutCubic(Prog(now, s_anim.upAt + 50 + (u64)(delay * 1000), EnterMs))) * MY(60);
            };
            auto hits = [&](float y0, float y1) { return y1 >= half.y && y0 <= half.Bottom(); };
            // The badge: D iconbase_gold_120 with the fast-forward in #3A2400; E the portrait gem, teal.
            float dy = entr(0);
            const float by = MY(392) + dy;
            if (hits(by - MY(70), by + MY(78)))
            {
                if (!e) SD::ToneDisc(canvas, cx, by, MY(60), Tone::Gold);
                else SD::ToneGem(canvas, cx, by, MX(64), MY(64), Tone::ETeal);
                DrawGlyph(canvas, Glyph::FastForward, cx + MX(3), by, MY(66), e ? White : OnGold);
            }
            dy = entr(.05f);
            if (hits(MY(470) + dy, MY(536) + dy))
                Word(canvas, TR("skip.title", "Skipping ahead", "Over the cut-scene while it is skipped: the title. Max 22"),
                          UI::Rect{ 0, (s32)(MY(470) + dy), 400, MY(66) }, Face{ MY(64), 60.f, 1000, 0.f }, White, UI::Align::Center, true);
            dy = entr(.1f);
            if (hits(MY(548) + dy, MY(584) + dy))
                Word(canvas, TR("skip.sub", "Story events, items and flags still happen in order.", "Over the cut-scene while it is skipped: what still happens. Max 60"),
                          UI::Rect{ 20, (s32)(MY(548) + dy), 360, MY(34) }, Face{ MY(24), 24.f, 800, 0.f }, e ? SubE : LabelD, UI::Align::Center, true);
            // Live counters as dark status pills: the number gold (E: mint), the word white.
            dy = entr(.15f);
            const float py = MY(614) + dy;
            if (hits(py, py + MY(44)))
            {
                const std::string a = Count(c.lines, TR("skip.line", "line", "Counter over a skipped cut-scene: 1 line answered. Max 10"),
                                            TR("skip.lines", "lines", "Counter over a skipped cut-scene: lines answered. Max 10"));
                const std::string b = Count(c.scenes, TR("skip.scene", "scene", "Counter over a skipped cut-scene: 1 scene. Max 10"),
                                            TR("skip.scenes", "scenes", "Counter over a skipped cut-scene: scenes it went through. Max 10"));
                const s32 h = MY(40), gap = MX(16);
                auto wide = [](const std::string &s) {              // the number, 8 px, the word, 16 px at each end
                    const size_t sp = s.find(' ');
                    return WordWidth(s.substr(0, sp), PillF) + MX(8) + WordWidth(s.substr(sp + 1), PillF) + MX(32);
                };
                const s32 wa = wide(a), wb = wide(b);
                s32 x = (s32)(cx - (wa + gap + wb) / 2.f);
                for (const auto &t : { std::make_pair(a, wa), std::make_pair(b, wb) })
                {
                    const UI::Rect r = { x, (s32)py, t.second, h };
                    canvas.FillRoundRect(UI::Rect{ r.x - 1, r.y - 1, r.w + 2, r.h + 2 }, (h + 2) / 2, Ink);
                    canvas.FillRoundRect(r, h / 2, ChipFill);
                    const size_t sp = t.first.find(' ');
                    const std::string num = t.first.substr(0, sp), word = t.first.substr(sp + 1);
                    const s32 nw = WordWidth(num, PillF);
                    Word(canvas, num, UI::Rect{ r.x + MX(16), r.y, nw + 1, h }, PillF, e ? Mint : Gold, UI::Align::Left, false);
                    Word(canvas, word, UI::Rect{ r.x + MX(16) + nw + MX(8), r.y, r.w - MX(32) - nw - MX(8) + 1, h }, PillF, White, UI::Align::Left, false);
                    x += t.second + gap;
                }
            }
            // B Stop skipping: the shared chip (it also registers B as a tap).
            dy = entr(.2f);
            const float chy = MY(704) + dy;
            if (hits(chy, chy + SD::ChipH + 2))
            {
                const std::string stop = TR("skip.stop_long", "Stop skipping", "Chip over a skipped cut-scene, beside the B button: B stops the skip. Max 16");
                if (HdWords()) MK::FooterChip(canvas, cx - MK::FooterChipWidth(T::Button::B, stop) / 2.f, chy, T::Button::B, stop);
                else
                {
                    const s32 w = SD::PromptChipWidth(T::Button::B, stop);
                    SD::PromptChip(canvas, (s32)(cx - w / 2.f), (s32)chy, T::Button::B, stop);
                }
            }
        }

        // ---------------------------------------------------------------- per frame
        struct CoverKey { int step = -1; Cover state = Cover::Down; u32 lines = ~0u, scenes = ~0u; int entr = -1; bool e = false; int font = -1, glyphs = -1; };
        CoverKey s_coverKey;
        u64 s_counterAt = 0;
        Centre s_centre;
        bool s_coverWasWanted = false;
        Mutex s_tapLock;
        TapSheet s_tapSheet[2];             // the two halves as drawn, under s_tapLock

        // Moves the cover's animation on and presents it. `reason` is why it came down, when it did.
        void CoverFrame(const UI::Surface &fb, bool want, Leave reason, bool fadeOut, const CutsceneSkipView &v, u64 now)
        {
            const bool reduced = GetSettings().reducedMotion;
            if (want && !s_coverWasWanted)
            {
                // Up again (also mid-way down: it restarts its way in).
                s_anim.state = Cover::In;
                s_anim.fade = reduced;
                s_anim.start = now;
            }
            else if (!want && s_coverWasWanted && s_anim.state != Cover::Down)
            {
                s_anim.state = Cover::Out;
                s_anim.leave = reason;
                s_anim.fade = reduced || fadeOut || reason == Leave::Fade;
                s_anim.start = now;
            }
            s_coverWasWanted = want;
            if (s_anim.state == Cover::In && now >= s_anim.start + InMs()) { s_anim.state = Cover::Up; s_anim.upAt = now; }
            if (s_anim.state == Cover::Out && now >= s_anim.start + OutMs()) s_anim.state = Cover::Down;
            if (s_anim.state == Cover::Down)
            {
                if (s_coverKey.state != Cover::Down)
                {
                    for (UI::Layer &half : s_cover) half.Hide();
                    s_tapLock.Lock();
                    for (TapSheet &half : s_tapSheet) half.Clear();
                    s_tapLock.Unlock();
                }
                s_coverKey = CoverKey();
                s_coverKey.state = Cover::Down;
                return;
            }
            const bool in = s_anim.state == Cover::In, up = s_anim.state == Cover::Up;
            const float p = up ? 1.f : Prog(now, s_anim.start, in ? InMs() : OutMs());
            // The counters change a few times a second at most; the centre's entrance plays once.
            if (up && now - s_counterAt >= CounterRedrawMs) { s_centre.lines = v.lines; s_centre.scenes = v.scenes; s_counterAt = now; }
            const int entrStep = up && !reduced ? (int)std::min<u64>(16, (now - s_anim.upAt) / 40) : 16;
            CoverKey key;
            key.state = s_anim.state;
            key.step = up ? 0 : (int)(p * 40);
            key.lines = up ? s_centre.lines : 0;
            key.scenes = up ? s_centre.scenes : 0;
            key.entr = entrStep;
            key.e = StyleE();
            key.font = FontKey();                                  // the font toggle, the window's shape: redraw
            key.glyphs = (int)GetSettings().glyphs;
            const bool redraw = key.state != s_coverKey.state || key.step != s_coverKey.step || key.lines != s_coverKey.lines
                             || key.scenes != s_coverKey.scenes || key.entr != s_coverKey.entr || key.e != s_coverKey.e
                             || key.font != s_coverKey.font || key.glyphs != s_coverKey.glyphs;
            for (int i = 0; i < 2; i++)
            {
                bool draw = redraw;
                if (!s_cover[i].Matches(fb)) { s_cover[i].Setup(fb, CoverArea[i], 0, nullptr, 0); draw = true; }
                if (draw)
                {
                    UI::Canvas canvas = s_cover[i].Begin();
                    TapSheet drawn;
                    {
                    const TapSheet::Pen pen(drawn);
                    if (canvas.Recording())
                    {
                        DS::Begin(canvas);                          // it goes to the picture's own sides
                        if (!key.e)
                        {
                            const Wipe w = up ? Wipe{ -1e4f, 1e4f, 1.f } : WipeAt(p, in, s_anim.leave, s_anim.fade);
                            const bool lead = !s_anim.fade && !up && (in || s_anim.leave == Leave::Back);
                            const bool trail = !s_anim.fade && !up && !in && s_anim.leave == Leave::Wipe;
                            DrawCoverD(canvas, CoverHalf[i], w, lead, trail);
                        }
                        else
                        {
                            const float a = !s_anim.fade || up ? 1.f : in ? InOutCubic(p) : 1 - InOutCubic(p);
                            DrawCoverE(canvas, CoverHalf[i], up ? 1.f : p, in || up, s_anim.leave, s_anim.fade || up, a);
                        }
                        // The centre: once the cover is up (it goes with the cover when it leaves).
                        if (up) DrawCentre(canvas, CoverHalf[i], s_centre, now, reduced);
                    }
                    }
                    s_tapLock.Lock();
                    s_tapSheet[i] = drawn;
                    s_tapLock.Unlock();
                }
                s_cover[i].SetLevel(1);
                s_cover[i].Present(fb);
            }
            s_coverKey = key;
        }

        // ---------------------------------------------------------------- the hint's own state
        struct HintKey
        {
            Mode mode = Mode::Hidden; int expand = -1, ring = -1, exit = -1; bool press = false, below = false, beside = false, e = false;
            u32 saved = 0; s32 right = 0; int font = -1, glyphs = -1;
            bool operator!=(const HintKey &o) const
            {
                return mode != o.mode || expand != o.expand || ring != o.ring || exit != o.exit || press != o.press || below != o.below
                    || beside != o.beside || e != o.e || saved != o.saved || right != o.right
                    || font != o.font || glyphs != o.glyphs;
            }
        };
        HintKey s_hintKey;
        Mode s_toast = Mode::Hidden;
        u64 s_toastAt = 0;
        u32 s_toastSaved = 0;
        u64 s_idleSince = 0, s_holdAt = 0, s_releaseAt = 0;
        float s_lastRing = 0.f;
        bool s_wasSkipping = false;
    }

    // The chip said B, but only the real button stopped a skip: on a phone there was no way to.
    bool SkipStopTapped(void)
    {
        static constexpr u32 TouchOwner = 1u << 25;     // CursorHideTouch
        static PromptTaps s_taps;
        static bool s_hides = false;
        TapSheet all;
        s_tapLock.Lock();
        for (const TapSheet &half : s_tapSheet) all.Add(half);
        s_tapLock.Unlock();
        const bool take = !all.hints.empty() && UI::Record::HostActive() && UI::Record::HostTapsOnPicture() && GetPanelMode() == PanelMode::Off;
        if (take != s_hides) CursorHideTouch(TouchOwner, take);
        s_hides = take;
        u32 tx = 0, ty = 0;
        float x = 0.f, y = 0.f;
        const bool touching = CaptureRealTouch(tx, ty);
        if (touching) TouchToLayer(tx, ty, x, y);
        T::Button b;
        return s_taps.Step(take, touching, x, y, all.hints, 0, (u32)osGetTime(), b);
    }

    bool SkipHintOnScreen(const Screen &screen)
    {
        if (!screen.IsTop)
            return false;
        const CutsceneSkipView v = CutsceneSkipHint();
        if (!UI::Record::HostActive())
        {
            s_layer.Hide();
            for (UI::Layer &half : s_cover) half.Hide();
            s_anim = CoverAnim();
            s_coverKey = CoverKey();
            s_coverWasWanted = false;
            s_toast = Mode::Hidden;
            return false;
        }
        const u64 now = osGetTime();
        const UI::Surface fb = SurfaceFromScreen(screen);
        const bool reduced = GetSettings().reducedMotion;
        const bool want = CutsceneSkipCoverWanted();

        // Why a skip ended (when the cover comes down, or the skipping stops).
        const bool recentStop = v.stopAgeMs < 1000;
        Leave reason = Leave::Wipe;
        Mode ended = Mode::Done;
        if (recentStop && v.stop == CutsceneStopB) { reason = Leave::Back; ended = Mode::Stopped; }
        else if (recentStop && v.stop == CutsceneStopTurn) { reason = Leave::Fade; ended = Mode::Choice; }
        // A cover lifted while it still skips (nothing moved for 3 s): a plain fade, no toast.
        const bool stall = !want && v.skipping;
        CoverFrame(fb, want, reason, stall, v, now);

        // The toasts: when skipping ends (or the cover comes down after a skip), for ToastMs.
        if (s_wasSkipping && !v.skipping && !want)
        {
            s_toast = ended;
            s_toastAt = now;
            s_toastSaved = v.savedMs;
        }
        if (v.skipping) s_toast = Mode::Hidden;
        s_wasSkipping = v.skipping || (s_wasSkipping && want);

        HintState st;
        // Not over a shop's list, whose "in the Bag" number stands in the same corner.
        const bool idleShown = v.show && !v.engaged && !ShopUp();
        if (v.skipping) st.mode = Mode::Skipping;
        else if (s_toast != Mode::Hidden && now < s_toastAt + ToastMs + ExitMs)
        {
            st.mode = s_toast;
            st.savedMs = s_toastSaved;
            st.exit = reduced ? (now >= s_toastAt + ToastMs ? 1.f : 0.f) : Prog(now, s_toastAt + ToastMs, ExitMs);
            if (st.exit >= 1.f) st.mode = Mode::Hidden;
        }
        else if (idleShown) st.mode = Mode::Idle;
        if (s_toast != Mode::Hidden && now >= s_toastAt + ToastMs + ExitMs) s_toast = Mode::Hidden;

        // Idle: open while Y is held (0.2 s), tucked to the badge 3.5 s after it last mattered.
        if (st.mode == Mode::Idle)
        {
            if (s_hintKey.mode != Mode::Idle) s_idleSince = now;
            if (v.progress > 0) { if (s_holdAt == 0) s_holdAt = now; s_idleSince = now; s_releaseAt = 0; s_lastRing = v.progress; }
            else if (s_holdAt != 0) { s_holdAt = 0; s_releaseAt = now; s_idleSince = now; }
            float open = 1.f - OutCubic(Prog(now, s_idleSince + TuckAfterMs, TuckMs));
            if (s_holdAt != 0) open = std::max(open, OutCubic(Prog(now, s_holdAt, OpenMs)));
            st.expand = reduced ? (open > 0.5f ? 1.f : 0.f) : open;
            st.ring = v.progress > 0 ? v.progress : s_releaseAt != 0 ? s_lastRing * (1 - Prog(now, s_releaseAt, DrainMs)) : 0.f;
        }
        else { s_holdAt = 0; s_releaseAt = 0; }

        if (st.mode == Mode::Hidden)
        {
            if (s_hintKey.mode != Mode::Hidden) s_layer.Hide();
            s_hintKey = HintKey();
            s_hintKey.mode = Mode::Hidden;
            return false;
        }

        const bool belowNotice = NoticeShowing();
        const bool besideMenu = XMenuShownNow() && XMenuDocked();
        const s32 right = besideMenu ? XMenuActiveArea().x - 6 : MX(1872);
        const s32 top = MY(48) + (belowNotice ? SecondRow : 0);   // the 48 px margin
        HintKey key;
        key.mode = st.mode;
        key.expand = (int)(st.expand * 10 + 0.5f);
        key.ring = (int)(st.ring * 24 + 0.5f);
        key.exit = (int)(st.exit * 8 + 0.5f);
        key.press = v.press;
        key.below = belowNotice;
        key.beside = besideMenu;
        key.e = StyleE();
        key.saved = st.savedMs / 1000;
        key.right = right;
        key.font = FontKey();                                      // the font toggle: redraw in the other font
        key.glyphs = (int)GetSettings().glyphs;
        bool redraw = key != s_hintKey;
        if (!s_layer.Matches(fb)) { s_layer.Setup(fb, Area, 0, nullptr, 0); redraw = true; }
        if (redraw)
        {
            UI::Canvas canvas = s_layer.Begin();
            if (canvas.Recording())
            {
                // It slides and fades in when it appears (the host's group entrance; Reduced: it just appears).
                if (!reduced) canvas.Group(1);
                HintState q = st;
                q.expand = key.expand / 10.f;
                q.ring = key.ring / 24.f;
                q.exit = key.exit / 8.f;
                DrawHint(canvas, q, v.press, right, top);
                canvas.Group(0);
            }
        }
        s_hintKey = key;
        s_layer.SetLevel(1);
        s_layer.Present(fb);
        return false;
    }
}
