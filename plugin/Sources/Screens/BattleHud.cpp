// Battle screens D and E from the real mockup frames (Screens/BattleHud.hpp). Numbers are
// the design files' BUILD-SPEC.md (1080p) unless a comment says they are inferred.

#include "Screens/BattleHud.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>

#include "Lang.hpp"
#include "Settings.hpp"
#include "UI/IconService.hpp"
#include "UI/PlateKit.hpp"
#include "UI/PokeIcons.hpp"
#include "UI/Record.hpp"
#include "UI/Slices.hpp"

namespace OneScreen
{
namespace Screens
{
namespace Hud
{
    using namespace UI;
    namespace SD = UI::StyleD;
    namespace T = UI::Theme;
    using Slices::SX;
    using Slices::SY;

    // An HP fill `full` px long at `frac`: a Pokemon with any HP left keeps at least MinHpFill px (1080p
    // design px, scaled with the bar), so HP 1 of 999 (0.3 px) doesn't read as an empty, fainted bar;
    // 0 HP stays empty. (The kit gauge keeps 1 screen px, the Party panel 3 px, Classic 1 px.)
    static constexpr float MinHpFill = 2.f;
    static float HpFillW(float full, float frac)
    {
        if (frac <= 0.f || full <= 0.f) return 0.f;
        return std::min(full, std::max(MinHpFill, full * frac));
    }

    static constexpr float HcGemRowY = 858.f, HcDoublesGemRowY = 742.f;   // doubles: above the upper plate (inferred)
    static constexpr float HcDoublesFoeRailX = 1327.f - 216.f - 16.f;       // doubles: left of the lower foe plate (inferred)

    // E (Honeycomb) with the host's slices: the end of this file.
    static bool HoneyOn(const Canvas &canvas, Look look);
    static void CommandsHoney(Canvas &canvas, const CommandLabels &labels, int cursor, const Clock &c, bool leaving);
    static void MovesHoney(Canvas &canvas, const MovePlate *moves, int count, const MoveLabels &labels, int cursor, const Clock &c,
                           float fightPress, const PowerButton &power);
    static void TargetsHoney(Canvas &canvas, const TargetHex hex[4], int cursor, const Clock &c, const std::string &pick,
                             const std::string &back);
    static void SwitchHoney(Canvas &canvas, const SwitchLabels &labels, int cursor, const Clock &c);
    struct HcPlate { const char *slice; float x, y, W, H, G, L; bool foe; };
    static const HcPlate HcFoe = { "hc_plate_foe_480x92", 1397.f, 46.f, 480.f, 92.f, 114.f, 88.9f, true };
    static const HcPlate HcPlayer = { "hc_plate_player_520x104", 92.f, 932.f, 520.f, 104.f, 126.f, 98.3f, false };
    // Doubles [foe][row]: row 0 the upper.
    static const HcPlate HcDoubles[2][2] = {
        { { "hc_plate_player_480x96", 162.f, 814.f, 480.f, 96.f, 118.f, 92.f, false },
          { "hc_plate_player_480x96", 92.f, 940.f, 480.f, 96.f, 118.f, 92.f, false } },
        { { "hc_plate_foe_460x86", 1397.f, 40.f, 460.f, 86.f, 108.f, 84.2f, true },
          { "hc_plate_foe_460x86", 1327.f, 166.f, 460.f, 86.f, 108.f, 84.2f, true } } };
    static void HoneyPlate(Canvas &canvas, const HpPlate &p, const HcPlate &g, float dx, float dy, float alpha, const TrayMotion &marks);
    static void Tray(Canvas &canvas, const HpPlate &p, Look look, bool foe, int row, bool rail, float dx, float dy, float alpha,
                     const TrayMotion &marks);
    static float StatusRing(Canvas &canvas, const HpPlate &p, float x, float y, float w, float h, float radius, float alpha,
                            const TrayMotion &marks);
    static void EdgeMark(Canvas &canvas, const char *slice, float x, float y, float alpha);
    static bool LiveTypePill(Canvas &canvas, u8 type, const char *art, const char *blank, float x, float y, float alpha, float s, float px,
                             float py, float &w);
    static void EdgeNumbers(Canvas &canvas, const HpPlate &p, float right, float top, float alpha);
    static void PartyGems(Canvas &canvas, const PartyGem *gems, int count, float rowY, float alpha, const PlateMotion &m);
    static void FoeRailHoney(Canvas &canvas, float x, float y, const Ball *balls, int count, float alpha, const PlateMotion &m);
    static bool CardHoney(Canvas &canvas, const Flag &f, float dx, float alpha, float discSx);
    static void CardText(Canvas &canvas, const Flag &f, float dx, float alpha);
    static float CardRunsW(const std::vector<Run> &runs, float size);
    static Rect HBox(float l, float t, float r, float b);
    static float DX(s32 x);
    static float DY(s32 y);

    // Alola Edge (D) is laid out at the mockups' x / 4.8 (Slices::SX): 1920 to 400, the layer's
    // width. Every host shows that layer centred at square pixels, so D landed in x 60..1860 of
    // the 1080p picture, squeezed 6 %, its bleeds cut short of the screen's edges (owner, 20 Dec).
    // On a slice host D's lists are stretched as recorded (Record::StretchX) onto E's design grid,
    // x / 4.5 - 13.33: D's 0..400 becomes the picture's -13.33..413.33, and its boxes and taps
    // follow. Other hosts (the kit look) keep the layer as it is.
    static constexpr float EdgeA = 4.8f / 4.5f, EdgeB = -40.f / 3.f;
    static bool EdgeWide(Look look) { return look == Look::D && Record::HostDrawsSlices(); }
    static void EdgeBegin(Canvas &canvas, Look look)
    {
        if (look == Look::D && Slices::On(canvas)) Record::StretchX(canvas.RecordSlot(), EdgeA, EdgeB);
    }
    static Rect EdgeBox(const Rect &r, Look look)
    {
        if (!EdgeWide(look) || r.Empty()) return r;
        const s32 l = std::max<s32>(0, (s32)std::floor(r.x * EdgeA + EdgeB));
        const s32 rt = std::min<s32>(400, (s32)std::ceil(r.Right() * EdgeA + EdgeB));
        return Rect{ l, r.y, std::max<s32>(1, rt - l), r.h };
    }
    static float EdgeTextW(const std::string &text, float size, Cut cut);
    static void EdgeText(Canvas &canvas, const std::string &text, float x, float midY, float size, Cut cut, Color colour, Color ink,
                         float alpha, Align align, float fitW);
    static void EdgeGaugeTrack(Canvas &canvas, float x, float y, float w, float h, float inset, float lag, float alpha, float ringWhite);
    static s32 EdgeTap(s32 x, Look look) { return EdgeWide(look) ? (s32)std::lround((x - EdgeB) / EdgeA) : x; }
    static void HexCentre(int slot, float &cx, float &cy);
    static bool InHex(float x, float y, float cx, float cy, float w);

    // --- Motion ---

    static float Clamp01(float v) { return v < 0.f ? 0.f : v > 1.f ? 1.f : v; }
    float OutCubic(float t) { const float u = 1.f - t; return 1.f - u * u * u; }
    float OutQuint(float t) { const float u = 1.f - t; return 1.f - u * u * u * u * u; }
    float InCubic(float t) { return t * t * t; }
    float InOutCubic(float t) { return t < 0.5f ? 4.f * t * t * t : 1.f - std::pow(-2.f * t + 2.f, 3.f) / 2.f; }
    float OutBack(float t, float s) { const float u = t - 1.f; return 1.f + (s + 1.f) * u * u * u + s * u * u; }
    static float OutBackSoftFn(float t) { return OutBack(t, 0.9f); }

    float K(float t, float a, float d, float (*ease)(float))
    {
        if (t <= a) return 0.f;
        if (t >= a + d || d <= 0.f) return 1.f;
        return ease((t - a) / d);
    }

    float Envelope(float t, float up, float hold, float down)
    {
        if (t < 0.f) return 0.f;
        if (t < up) return t / up;
        if (t < hold) return 1.f;
        if (t < hold + down) return 1.f - (t - hold) / down;
        return 0.f;
    }

    float SelWeight(const Clock &c, int i, int cursor)
    {
        const float p = c.reduced ? 1.f : K(c.cursor, 0.f, 0.14f, OutCubic);
        if (i == cursor) return c.from == cursor || c.from < 0 ? 1.f : p;
        if (i == c.from) return 1.f - p;
        return 0.f;
    }

    // §2 "Switch prompt motion": plates in by 0.45 + 0.06 + 0.5, chips by 0.85 + 0.3; out 0.3 s after
    // the 0.3 s press (+0.04 for the second plate).
    bool SwitchPromptMoving(const Clock &c)
    {
        if (c.press >= 0.f) return c.press < 0.3f + 0.3f + 0.04f + 0.05f;
        return c.shown < 1.2f || c.cursor < 0.2f;
    }
    bool CommandsMoving(const Clock &c)
    {
        if (c.press >= 0.f) return c.press < 0.12f + 0.05f + 0.3f + 0.05f;
        return c.shown < 0.7f || c.cursor < 0.2f;
    }
    bool MovesMoving(const Clock &c, float fightPress)
    {
        const float t = fightPress >= 0.f ? fightPress : c.shown + 0.29f;
        if (c.press >= 0.f) return c.press < 0.15f + 0.1f + 0.32f + 0.05f;
        return t < 0.29f + 0.15f + 0.5f + 0.05f || t < 0.65f + 0.3f + 0.05f || c.cursor < 0.2f;
    }

    // --- Text ---

    s32 LineH(float size) { return std::max<s32>(4, (s32)std::lround(size / 4.5f) + 1); }

    // Edge on a slice host draws the mockups' own type (Nunito, or the game's font with Font:
    // Original), as Honeycomb does (EdgeText, near the end of the file). The kit's text here is the
    // game's font whatever the setting, so Font: Nunito changed nothing in Edge's battle (21 Dec).
    float TextW(const std::string &text, float size, Cut cut)
    {
        if (Record::HostDrawsSlices()) return EdgeTextW(text, size, cut);
        return SD::LabelWidth(text, LineH(size)) * 4.8f;
    }

    float RunsW(const std::vector<Run> &runs, float size)
    {
        float w = 0.f;
        for (const Run &r : runs) w += TextW(r.text, size, r.name ? Cut::Bold : Cut::Medium);
        return w;
    }

    static Color Fade(Color c, float alpha)
    {
        c.a = (u8)std::lround(c.a * Clamp01(alpha));
        return c;
    }

    // `lineCap` > 0: the line at most this tall (screen px), its box exactly the line and
    // centred on midY, for text that must stay inside a band (the HP numbers over the EXP bar, the
    // effectiveness pill). The box's left and right edges are each rounded on their own
    // (ceil of the width pushed a box up to 1.5 px into the next run's): two runs laid out side by
    // side with a gap of 4.8 (1080p, one screen px) or more never share a pixel, which matters as
    // the host fits a FontFit run to its whole box.
    static float TextIn(Canvas &canvas, const std::string &text, float left, float midY, float size, Color color, Color ink,
                        float alpha, float maxW, Align align, s32 lineCap, Cut cut = Cut::Bold)
    {
        if (text.empty() || alpha <= 0.f) return 0.f;
        const s32 lh = lineCap > 0 ? std::min(LineH(size), lineCap) : LineH(size);
        const float w = TextW(text, size, cut);
        if (Slices::On(canvas))
        {
            EdgeText(canvas, text, left, midY, size, cut, color, ink, alpha, align, maxW > 0.f && w > maxW ? maxW : 0.f);
            return maxW > 0.f ? std::min(w, maxW) : w;
        }
        const float boxW = maxW > 0.f ? maxW : w + 8.f;
        float x = left;
        if (align == Align::Right) x = left - boxW;
        else if (align == Align::Center) x = left - boxW / 2.f;
        T::TextStyle s;
        s.size = T::TextSize::Body;
        s.color = Fade(color, alpha);
        s.outline = ink.a == 0 ? Rgb(0, 0, 0, 0) : Fade(ink, alpha);
        s.align = align;
        s.fit = true;
        s.maxHeight = lh;
        const s32 l = (s32)std::lround(SX(x)), r = (s32)std::lround(SX(x + boxW));
        // Without a cap the box keeps its 2 px of slack below the line (as before).
        T::DrawText(canvas, text, Rect{ l, (s32)std::lround(SY(midY) - lh / 2.f), std::max<s32>(1, r - l), lineCap > 0 ? lh : lh + 2 }, s);
        return maxW > 0.f ? std::min(w, maxW) : w;
    }

    float Text(Canvas &canvas, const std::string &text, float left, float midY, float size, Color color, Color ink,
               float alpha, float maxW, Align align, Cut cut)
    {
        return TextIn(canvas, text, left, midY, size, color, ink, alpha, maxW, align, 0, cut);
    }

    static constexpr Color Navy = Rgb(0x0B, 0x15, 0x30);
    static constexpr Color White = Rgb(0xFF, 0xFF, 0xFF);
    static constexpr Color NoInk = Rgb(0, 0, 0, 0);

    float RichText(Canvas &canvas, const std::vector<Run> &runs, float left, float midY, float size, float alpha)
    {
        float x = left;
        for (const Run &r : runs)
            x += Text(canvas, r.text, x, midY, size, r.name ? SD::NameYellow : White, Navy, alpha, 0.f, Align::Left,
                      r.name ? Cut::Bold : Cut::Medium);
        return x - left;
    }

    // --- Chips and button faces ---

    static const char *FaceSlice(T::Button b)
    {
        switch (b)
        {
        case T::Button::A: return "button_A_31";
        case T::Button::B: return "button_B_31";
        case T::Button::X: return "button_X_31";
        case T::Button::Y: return "button_Y_31";
        case T::Button::L: return "button_L_31";
        case T::Button::R: return "button_R_31";
        default:           return "button_blank_31";
        }
    }

    // The face for the player's glyph family: the 3DS letters are slices; other families draw the
    // blank face with their own letter on it.
    static void Face(Canvas &canvas, float x, float y, T::Button b, float alpha)
    {
        if (GetSettings().glyphs == GlyphFamily::ThreeDS || b == T::Button::L || b == T::Button::R)
        {
            Slices::Draw(canvas, FaceSlice(b), x, y, alpha);
            return;
        }
        Slices::Draw(canvas, "button_blank_31", x, y, alpha);
        if (GetSettings().glyphs == GlyphFamily::PlayStation)
        {
            // Its shape, on the design grid: the same numbers with the stretch off (see EdgeFont).
            float a = 1.f, c = 0.f;
            Record::StretchOf(canvas.RecordSlot(), a, c);
            Record::SetStretch(canvas.RecordSlot(), 1.f, 0.f);
            UI::Design::PadShape(canvas, T::ButtonName(b, GlyphFamily::PlayStation), x + 15.5f, y + 15.5f, 31.f / 32.f, alpha);
            Record::SetStretch(canvas.RecordSlot(), a, c);
            return;
        }
        Text(canvas, T::ButtonName(b, GetSettings().glyphs), x + 15.5f, y + 15.5f, 17.f, Rgb(0x14, 0x18, 0x2B), NoInk, alpha,
             31.f, Align::Center);
    }

    // A 1080p box on the 400 x 240 layer (D's x / 4.8).
    static Rect ScreenBox(float x, float y, float w, float h)
    {
        const s32 l = (s32)std::floor(SX(x)), t = (s32)std::floor(SY(y));
        return Rect{ l, t, (s32)std::ceil(SX(x + w)) - l, (s32)std::ceil(SY(y + h)) - t };
    }

    float ChipW(const std::string &label) { return 7.f + 31.f + 10.f + TextW(label, 21.f, Cut::Medium) + 18.f; }

    // The card's "up / down" hint: no button of its own.
    static float UpDownChip(Canvas &canvas, float x, float y, const std::string &label, float alpha)
    {
        const float w = ChipW(label);
        if (alpha <= 0.f || !Slices::On(canvas)) return w;
        Slices::DrawH3(canvas, "chip_44", x, y, w, 24, 24, alpha);
        Slices::Draw(canvas, "button_updown_32", x + 6.5f, y + 6.f, alpha);
        Text(canvas, label, x + 48.f, y + 22.f, 21.f, White, NoInk, alpha);
        return w;
    }

    float Chip(Canvas &canvas, float x, float y, T::Button button, const std::string &label, float alpha, bool taps)
    {
        const float w = ChipW(label);
        if (alpha <= 0.f) return w;
        if (Slices::On(canvas))
        {
            Slices::DrawH3(canvas, "chip_44", x, y, w, 24, 24, alpha);
            Face(canvas, x + 7.f, y + 6.5f, button, alpha);
            Text(canvas, label, x + 48.f, y + 22.f, 21.f, White, NoInk, alpha, 0.f, Align::Left, Cut::Medium);
            // Taps: where it is seen (EdgeBegin's stretch), once it is mostly in.
            if (taps && alpha > 0.5f) T::AddPromptHit(EdgeBox(ScreenBox(x, y, w, 44.f), Look::D), button);
            return w;
        }
        SD::PromptChip(canvas, (s32)std::lround(SX(x)), (s32)std::lround(SY(y + 22.f) - SD::ChipH / 2.f), button, label);
        return w;
    }

    // `sx`: squashed across about its centre (the flag's disc on a message swap).
    static void DrawIcon(Canvas &canvas, u16 icon, float cx, float cy, float height, float alpha, float sx = 1.f)
    {
        if (icon == 0 || sx <= 0.02f || alpha <= 0.f) return;
        UI::Icons::Lock();
        if (const UI::PokeIcon *p = UI::Icons::Find(icon))
        {
            const float w = height * PokeIconW / PokeIconH * sx;
            UI::DrawPokeIconIn(canvas, *p, Rect{ (s32)std::lround(SX(cx - w / 2)), (s32)std::lround(SY(cy - height / 2)),
                                                 std::max<s32>(1, (s32)std::lround(SX(w))), std::max<s32>(1, (s32)std::lround(SY(height))) },
                               (u8)std::lround(255.f * Clamp01(alpha)));
        }
        UI::Icons::Unlock();
    }

    static void Disc(Canvas &canvas, const char *slice, float x, float y, float size, float alpha, float sx = 1.f)
    {
        if (sx >= 0.999f && Slices::Draw(canvas, slice, x, y, alpha)) return;
        if (alpha <= 0.f || sx <= 0.02f) return;
        const float cx = x + size / 2.f;
        // Squashed across about its centre (the PNG, margins and all, at sx of its width).
        const Slices::Info *s = slice[0] != 0 && Slices::On(canvas) ? Slices::Find(slice) : nullptr;
        if (s != nullptr)
        {
            const float px = cx + (x + s->ox - cx) * sx;
            if (canvas.DrawSlice(slice, SX(px), SY(y + s->oy), SX(s->pngW * sx), SY((float)s->pngH), Rect{ 0, 0, s->pngW, s->pngH },
                                 (u8)std::lround(255.f * Clamp01(alpha))))
                return;
        }
        const float r = SY(size / 2.f);
        if (sx >= 0.999f)
        {
            T::FillCircle(canvas, SX(cx), SY(y + size / 2.f), r + 1.2f, Fade(Navy, alpha));
            T::FillCircle(canvas, SX(cx), SY(y + size / 2.f), r, Fade(Rgb(0xF2, 0xFA, 0xFF), alpha));
            return;
        }
        const s32 h = (s32)std::lround(2.f * r), w = std::max<s32>(1, (s32)std::lround(2.f * r * sx));
        const Rect inner{ (s32)std::lround(SX(cx) - w / 2.f), (s32)std::lround(SY(y + size / 2.f) - r), w, h };
        canvas.FillRoundRect(Rect{ inner.x - 1, inner.y - 1, inner.w + 2, inner.h + 2 }, std::min(inner.w + 2, inner.h + 2) / 2, Fade(Navy, alpha));
        canvas.FillRoundRect(inner, std::min(inner.w, inner.h) / 2, Fade(Rgb(0xF2, 0xFA, 0xFF), alpha));
    }

    // --- Message flag ---

    static constexpr float FlagY = 40.f, FlagMaxW = 1400.f, FlagMinS = 26.f;
    static const float FlagRoomW = 1900.f;   // the widest the flag may run: 20 px short of the right edge

    Flag LayoutFlag(const std::vector<Run> *lines, int count, Look look)
    {
        Flag f;
        f.lines = std::max(1, std::min(2, count));
        for (int i = 0; i < f.lines; i++) f.text[i] = lines[i];
        // E with slices: the card's own text (Nunito 900, names 1000), as CardText draws it.
        const bool honey = HoneyGeom(look);
        const auto widest = [&](float s) {
            float w = 0.f;
            for (int i = 0; i < f.lines; i++) w = std::max(w, honey ? CardRunsW(f.text[i], s) : RunsW(f.text[i], s));
            return w;
        };
        // D: W = text + 206 (two lines: left 136 + text + 70) or + 182 (one line: left 112 + 70).
        // E (inferred from e-honeycomb's msgCard): text left 118, + 96 at the right, from x 40.
        const float extra = look == Look::E ? 118.f + 96.f + 40.f : f.lines == 2 ? 206.f : 182.f;
        f.size = honey ? 32.f : 33.f;
        // E: S 32, shrunk while the card (text + 214) would pass 1300, to 26.
        if (f.lines == 2 || honey)
            while (f.size > FlagMinS && widest(f.size) + extra > (honey ? 1300.f + 40.f : FlagMaxW))
                f.size -= 1.f;
        // Past 1400 at the smallest size the flag runs on across the top (inferred: the spec's flag
        // is 962 wide; at the switch question the foe has fainted, so its HP plate isn't there).
        f.W = widest(f.size) + extra;
        f.fits = f.W <= FlagRoomW;
        if (!f.fits) f.W = FlagRoomW;
        return f;
    }

    static float FlagH(const Flag &f, Look look)
    {
        if (look == Look::E) return f.lines == 2 ? 132.f : 104.f;   // E: hc_card_body 640x104 / 640x132
        return f.lines == 2 ? 124.f : 82.f;
    }

    static Rect FlagBoxLaid(const Flag &f, Look look)
    {
        // E: the card from x 40 (its shadow 6 px above, 13 below) to its hibiscus cap.
        if (HoneyGeom(look)) return HBox(0.f, 36.f - 14.f, f.W + 12.f, 36.f + FlagH(f, look) + 20.f);
        const float top = look == Look::E ? 36.f : FlagY - 4.f, h = FlagH(f, look) + 16.f;
        // 4 px round it on screen: the kit card's rim and shadow, and the disc's ring.
        const s32 y = std::max<s32>(0, (s32)std::floor(SY(top)) - 4);
        return Rect{ 0, y, std::min<s32>(400, (s32)std::ceil(SX(f.W + 12.f)) + 4), (s32)std::ceil(SY(top + h)) + 4 - y };
    }

    // Where a flag's parts sit (its look and line count).
    struct FlagGeom { float textLeft, mid0, discX, discY, discSize, iconH; };
    static FlagGeom GeomFor(const Flag &f, Look look)
    {
        const bool two = f.lines == 2;
        const float h = FlagH(f, look);
        if (look == Look::E)
            return FlagGeom{ 40.f + 118.f, two ? 36.f + 4.f + h / 2.f - 0.59f * f.size : 36.f + 4.f + h / 2.f, 40.f + 14.f,
                             36.f + (two ? 29.5f : 12.f), 80.f, 68.f };
        return FlagGeom{ two ? 136.f : 112.f, two ? 102.f - 0.59f * f.size : 81.f, two ? 18.f : 16.f, two ? 54.f : 46.f,
                         two ? 96.f : 70.f, two ? 86.f : 62.f };
    }

    // The flag's shape (f.lines, f.W) and its disc with f.icon, slid `dx`; the disc squashed to `discSx`.
    static void FlagBody(Canvas &canvas, const Flag &f, Look look, float dx, float alpha, float discSx)
    {
        if (alpha <= 0.f) return;
        const bool two = f.lines == 2;
        const float h = FlagH(f, look);
        const FlagGeom g = GeomFor(f, look);
        if (look == Look::E && CardHoney(canvas, f, dx, alpha, discSx)) return;
        if (look == Look::E)
        {
            // E: the wave card inset 40 px (e-honeycomb msgCard), text at 118, a gem disc at (14, 12).
            SD::MessageCard(canvas, Rect{ (s32)std::lround(SX(40.f + dx)), (s32)std::lround(SY(36.f)),
                                          (s32)std::lround(SX(f.W - 40.f)), (s32)std::lround(SY(h)) }, Look::E);
            Disc(canvas, "", g.discX + dx, g.discY, g.discSize, alpha, discSx);
        }
        else
        {
            const char *tile = two ? "flag2_tile_60x124" : "flag_tile_60x82";
            const float tipBack = two ? 56.f : 36.f;
            const Slices::Info *ti = Slices::Find(tile);
            char tip[24];
            std::snprintf(tip, sizeof(tip), two ? "flag2_tip_p%02d" : "flag_tip_p%02d", (int)std::lround(f.W) % 60);
            const Slices::Info *pi = Slices::Find(tip);
            if (Slices::On(canvas) && ti != nullptr && pi != nullptr)
            {
                const float body = std::round(f.W) - tipBack;
                for (float x = 0.f; x < body; x += 60.f)
                {
                    const s32 w = (s32)std::min(60.f, body - x);
                    Slices::DrawPart(canvas, tile, x + dx, FlagY + ti->oy, Rect{ 0, 0, w, ti->pngH }, alpha);
                }
                Slices::DrawPart(canvas, tip, body + dx, FlagY + pi->oy, Rect{ 0, 0, pi->pngW, pi->pngH }, alpha);
            }
            else
                SD::MessageCard(canvas, Rect{ (s32)std::lround(SX(dx)), (s32)std::lround(SY(FlagY)),
                                              (s32)std::lround(SX(f.W)), (s32)std::lround(SY(h)) }, Look::D);
            Disc(canvas, two ? "disc_white_96" : "disc_white_70", g.discX + dx, g.discY, g.discSize, alpha, discSx);
            // Nobody's message yet ("You are challenged by ..."): a ball, not an empty disc.
            if (f.icon == 0 && discSx >= 0.999f)
                Slices::Draw(canvas, "bl_ball_44", g.discX + dx + g.discSize / 2.f - 22.f, g.discY + g.discSize / 2.f - 22.f, alpha);
        }
        DrawIcon(canvas, f.icon, g.discX + dx + g.discSize / 2, g.discY + g.discSize / 2, g.iconH, alpha, discSx);
    }

    // The flag's text (its own layout and room), slid `dx`, at `alpha`.
    static void FlagText(Canvas &canvas, const Flag &f, Look look, float dx, float alpha)
    {
        if (alpha <= 0.f) return;
        if (HoneyOn(canvas, look)) { CardText(canvas, f, dx, alpha); return; }
        const bool two = f.lines == 2;
        const FlagGeom g = GeomFor(f, look);
        const float step = two ? 2.f * 0.59f * f.size : 0.f;
        const float maxW = (look == Look::E ? f.W - 118.f - 40.f - 60.f : f.W - g.textLeft - 40.f);
        for (int i = 0; i < f.lines; i++)
        {
            // Squeezed by the host only when the text is wider than its room (W capped).
            float x = g.textLeft + dx;
            const float w = RunsW(f.text[i], f.size);
            const float squeeze = w > maxW && maxW > 0.f ? maxW / w : 1.f;
            for (const Run &r : f.text[i])
            {
                const Cut cut = r.name ? Cut::Bold : Cut::Medium;
                const float rw = TextW(r.text, f.size, cut) * squeeze;
                Text(canvas, r.text, x, g.mid0 + step * i, f.size, r.name ? (look == Look::E ? Rgb(0xFF, 0xE4, 0x5C) : SD::NameYellow) : White, Navy, alpha,
                     squeeze < 1.f ? rw : 0.f, Align::Left, cut);
                x += rw;
            }
        }
    }

    void DrawFlag(Canvas &canvas, const Flag &f, Look look, float dx, float alpha, float textAlpha, float textDx)
    {
        EdgeBegin(canvas, look);
        if (alpha <= 0.f) return;
        FlagBody(canvas, f, look, dx, alpha, 1.f);
        FlagText(canvas, f, look, dx + textDx, alpha * textAlpha);
    }

    void DrawSwitchFlag(Canvas &canvas, const Flag &f, Look look, const Clock &c)
    {
        EdgeBegin(canvas, look);
        float p = K(c.shown, 0.20f, 0.45f, OutBackSoftFn);
        float tp = K(c.shown, 0.32f, 0.35f, OutCubic);
        float out = c.press >= 0.f ? K(c.press, 0.30f, 0.3f, InCubic) : 0.f;
        const float travel = f.W + 80.f;
        if (c.reduced)
        {
            const float a = Clamp01(K(c.shown, 0.20f, 0.45f, OutCubic)) * (1.f - out);
            DrawFlag(canvas, f, look, 0.f, a, tp, 0.f);
            return;
        }
        const float dx = -(1.f - p) * travel - out * travel;
        const float alpha = Clamp01(3.f * K(c.shown, 0.20f, 0.45f, [](float t) { return t; })) * (1.f - Clamp01(1.2f * out));
        DrawFlag(canvas, f, look, dx, alpha, tp, -(1.f - tp) * 24.f);
    }

    bool MessageFlagMoving(const Clock &c) { return c.shown < 0.47f; }

    void DrawMessageFlag(Canvas &canvas, const Flag &f, Look look, const Clock &c, bool enter, float at)
    {
        EdgeBegin(canvas, look);
        if (!enter)
        {
            // The flag stays; the new text fades in (the spec's s 0.45..0.85 of its 0.45 s swap).
            const float tp = K(c.shown, 0.2f, 0.18f, OutCubic);
            DrawFlag(canvas, f, look, at, 1.f, tp, c.reduced ? 0.f : -(1.f - tp) * 24.f);
            return;
        }
        const float tp = K(c.shown, 0.12f, 0.3f, OutCubic);
        if (c.reduced)
        {
            DrawFlag(canvas, f, look, at, Clamp01(K(c.shown, 0.f, 0.45f, OutCubic)), tp, 0.f);
            return;
        }
        const float p = K(c.shown, 0.f, 0.45f, OutBackSoftFn);
        const float ts = K(c.shown, 0.12f, 0.35f, OutCubic);
        const float alpha = Clamp01(3.f * K(c.shown, 0.f, 0.45f, [](float t) { return t; }));
        DrawFlag(canvas, f, look, at - (1.f - p) * (f.W + 80.f), alpha, tp, -(1.f - ts) * 24.f);
    }

    float SwapWidth(float fromW, float toW, float s)
    {
        const float k = Clamp01(s);
        return fromW + (toW - fromW) * k - 60.f * std::sin(3.14159265f * k);
    }

    void DrawMessageSwap(Canvas &canvas, const Flag &from, const Flag &to, Look look, const Clock &c)
    {
        EdgeBegin(canvas, look);
        const float sw = K(c.shown, 0.f, 0.45f, InOutCubic);
        // The old text out by s 0.4 (sliding 20 px back), the new in over s 0.45-0.85 (sliding 24 px in).
        const float oldA = Clamp01(1.f - sw * 2.5f), newA = Clamp01((sw - 0.45f) * 2.5f);
        Flag body = sw < 0.5f ? from : to;   // the shape and the disc's sprite swap at s 0.5
        if (c.reduced)
        {
            // No easing, squash or slide: the shape changes at s 0.5, between the two texts' fades.
            FlagBody(canvas, body, look, 0.f, 1.f, 1.f);
            FlagText(canvas, from, look, 0.f, oldA);
            FlagText(canvas, to, look, 0.f, newA);
            return;
        }
        body.W = std::max(60.f, SwapWidth(from.W, to.W, sw));
        FlagBody(canvas, body, look, 0.f, 1.f, std::fabs(std::cos(3.14159265f * sw)));
        FlagText(canvas, from, look, -sw * 20.f, oldA);
        FlagText(canvas, to, look, (1.f - sw) * 24.f, newA);
    }

    bool MessageOutMoving(const Clock &c) { return c.shown < MessageOutTime + 0.02f; }

    void DrawMessageOut(Canvas &canvas, const Flag &f, Look look, const Clock &c)
    {
        EdgeBegin(canvas, look);
        const float mo = K(c.shown, 0.f, MessageOutTime, InCubic);
        if (c.reduced)
        {
            DrawFlag(canvas, f, look, 0.f, 1.f - K(c.shown, 0.f, MessageOutTime, [](float t) { return t; }));
            return;
        }
        // Opacity over the last two-thirds: 1 - clamp(1.5 mo - 0.5).
        DrawFlag(canvas, f, look, -mo * (f.W + 80.f), 1.f - Clamp01(mo * 1.5f - 0.5f));
    }

    void CapFlag(Flag &f, float maxW)
    {
        if (f.W > maxW)
        {
            f.W = maxW;
            f.fits = false;
        }
    }

    // --- Switch prompt plates ---

    static constexpr float OptX = 1450.f, OptW = 470.f, OptH = 112.f;
    static constexpr float OptY[2] = { 700.f, 836.f };
    static constexpr Color OptInk[2] = { Rgb(0x07, 0x53, 0x3E), Rgb(0x5E, 0x0A, 0x35) }, RunInk = Rgb(0x0A, 0x2A, 0x75);
    // The second plate: Keep Battling, or Run.
    static Color OptInkOf(const SwitchLabels &l, int i) { return i == 1 && l.next ? RunInk : OptInk[i]; }
    static float OptDim(const SwitchLabels &l, int i, int cursor) { return l.waiting && i != cursor ? 0.5f : 1.f; }

    SwitchPlates LayoutSwitchPlates(const SwitchLabels &labels)
    {
        SwitchPlates l;
        for (int i = 0; i < 2; i++)
        {
            while (l.size[i] > 20.f && TextW(labels.plate[i], l.size[i], Cut::Italic) > 360.f) l.size[i] -= 1.f;
            l.fit[i] = TextW(labels.plate[i], l.size[i], Cut::Italic) <= 360.f;
        }
        // "B Keep Battling" ends at 1890; "A Choose" 12 px to its left.
        l.chipW[1] = ChipW(labels.plate[1]);
        l.chipX[1] = 1890.f - l.chipW[1];
        l.chipW[0] = ChipW(labels.choose);
        l.chipX[0] = l.chipX[1] - 12.f - l.chipW[0];
        return l;
    }

    static Rect SwitchPlatesBoxLaid(Look look)
    {
        // E: the choice bars (944 less the lean), the dial (top 554) and "A Choose" (y 652) to the edges.
        if (HoneyGeom(look)) return HBox(900.f, 545.f, 1920.f, 1080.f);
        // From the A chip's leftmost (long labels) and the selected plate's halo to the screen's
        // bottom right: x 1250, y 620 (1080p). Under 360 x 200, so the host doesn't dim behind it.
        return Rect{ (s32)SX(1250.f), (s32)SY(620.f), 400 - (s32)SX(1250.f), 240 - (s32)SY(620.f) };
    }

    static int SwitchPlateAtLaid(s32 x, s32 y, Look look)
    {
        if (HoneyGeom(look))
        {
            static const float bx[2] = { 944.3f, 958.3f }, by[2] = { 718.f, 814.f };
            const float px = DX(x), py = DY(y);
            for (int i = 0; i < 2; i++)
                if (px >= bx[i] - 22.f && px < bx[i] + 486.f && py >= by[i] && py < by[i] + 84.f) return i;
            return -1;
        }
        for (int i = 0; i < 2; i++)
            if (x >= SX(OptX - 26.f) && y >= SY(OptY[i]) - 1 && y < SY(OptY[i] + OptH) + 1)
                return i;
        return -1;
    }

    void DrawSwitchPlates(Canvas &canvas, const SwitchLabels &labels, Look look, int cursor, const Clock &c)
    {
        EdgeBegin(canvas, look);
        if (HoneyOn(canvas, look)) { SwitchHoney(canvas, labels, cursor & 1, c); return; }
        const SwitchPlates l = LayoutSwitchPlates(labels);
        const bool slices = Slices::On(canvas) && look == Look::D;
        const float press = c.press >= 0.f ? Envelope(c.press) : 0.f;
        for (int i = 0; i < 2; i++)
        {
            const float p = K(c.shown, 0.45f + 0.06f * i, 0.5f, OutBackSoftFn);
            const float lin = K(c.shown, 0.45f + 0.06f * i, 0.5f, [](float t) { return t; });
            const float out = c.press >= 0.f && !labels.next ? K(c.press, 0.30f + 0.04f * i, 0.3f, InCubic) : 0.f;
            float alpha = Clamp01(3.f * lin) * (1.f - Clamp01(1.2f * out)) * OptDim(labels, i, cursor);
            const float sel = SelWeight(c, i, cursor);
            const float chosen = i == cursor ? press : 0.f;
            float x = OptX - sel * 26.f;
            if (!c.reduced)
                x += (1.f - p) * (OptW + 80.f) + out * (OptW + 80.f) + chosen * 10.f;
            if (alpha <= 0.f) continue;
            const float y = OptY[i];
            if (slices)
            {
                const char *plain = i == 0 ? "opt_switch_470x112" : labels.next ? "bl_opt_run" : "opt_keep_470x112";
                const char *selName = i == 0 ? "opt_switch_470x112_sel" : labels.next ? "bl_opt_run_sel" : "opt_keep_470x112_sel";
                Slices::Draw(canvas, plain, x, y, alpha);
                if (sel > 0.f) Slices::Draw(canvas, selName, x, y, alpha * sel);
                if (chosen > 0.f) Slices::Draw(canvas, "opt_flash_470x112", x, y, alpha * 0.55f * chosen);
            }
            else
            {
                // The kit look (E, or D without the host's slices): the job-27 plates at these places.
                const Rect r{ (s32)std::lround(SX(x)), (s32)std::lround(SY(y)), (s32)std::lround(SX(OptW + 40.f)), (s32)std::lround(SY(OptH)) };
                SD::ChoicePlate(canvas, r, look, i == 0 ? SD::Choice::Go : SD::Choice::Stay, std::string(),
                                i == 0 ? T::Button::A : T::Button::B, sel > 0.5f);
            }
            Text(canvas, labels.plate[i], x + 70.3f, y + 53.6f, l.size[i], White, OptInkOf(labels, i), alpha, 360.f, Align::Left, Cut::Italic);
        }
        // Chips: in at 0.85 over 0.3 s, sliding 30 px from the right; out: fade over 0.2 s.
        const float cp = K(c.shown, 0.85f, 0.3f, OutCubic);
        const float cout = c.press >= 0.f ? K(c.press, 0.30f, 0.2f, [](float t) { return t; }) : 0.f;
        const float ca = cp * (1.f - cout), cdx = c.reduced ? 0.f : (1.f - cp) * 30.f;
        if (labels.next)
        {
            if (!labels.quiet) Chip(canvas, 1890.f - l.chipW[0] + cdx, 636.f, T::Button::A, labels.choose, cp);
            return;
        }
        Chip(canvas, l.chipX[0] + cdx, 636.f, T::Button::A, labels.choose, ca);
        Chip(canvas, l.chipX[1] + cdx, 636.f, T::Button::B, labels.plate[1], ca);
    }

    // --- Commands ---

    struct Cmd { const char *slice, *sel; float x, y, size, cx, cy, maxW; Color ink; float delay, outDelay; };
    // BattleCommand order: Fight, Bag, Pokémon, Run.
    static const Cmd Cmds[4] = {
        { "cmd_fight_330x232",   "cmd_fight_330x232_sel",   1590.f, 640.f, 66.f, 162.f, 116.f, 280.f, Rgb(0x5E, 0x0A, 0x35), 0.06f, 0.12f },
        { "cmd_bag_244x130",     "cmd_bag_244x130_sel",     1676.f, 886.f, 40.f, 132.f, 68.f,  200.f, Rgb(0x7A, 0x30, 0x00), 0.12f, 0.04f },
        { "cmd_pokemon_244x130", "cmd_pokemon_244x130_sel", 1676.f, 496.f, 36.f, 127.f, 68.f,  200.f, Rgb(0x07, 0x53, 0x3E), 0.00f, 0.00f },
        { "cmd_run_282x96",      "cmd_run_282x96_sel",      1290.f, 984.f, 36.f, 141.f, 42.f,  230.f, Rgb(0x0A, 0x2A, 0x75), 0.16f, 0.06f },
    };

    static constexpr float OffAlpha = 0.55f;   // a command that does nothing here (the targets' value)

    CommandLabels CommandTr(void)
    {
        CommandLabels l;
        l.label[0] = TR("battle.cmd.fight", "FIGHT", "Battle command button (styles D/E), caps. Max 8");
        l.label[1] = TR("battle.cmd.bag", "BAG", "Battle command button (styles D/E), caps. Max 8");
        l.label[2] = TR("battle.cmd.pokemon", "POK\xC3\x89MON", "Battle command button (styles D/E), caps. Max 9");
        l.label[3] = TR("battle.cmd.run", "RUN", "Battle command button (styles D/E), caps. Max 8");
        return l;
    }

    static Rect CommandBoxLaid(Look look)
    {
        // E: the hexes' lean (POKéMON / BAG at 1352 less the 7 % growth) and the dial (top 516) to the edges.
        if (HoneyGeom(look)) return HBox(1320.f, 505.f, 1920.f, 1080.f);
        // RUN's left (1290, lean 26 in its halo) to the right edge, POKeMON's halo top (485) down.
        return Rect{ (s32)SX(1270.f), (s32)SY(470.f), 400 - (s32)SX(1270.f), 240 - (s32)SY(470.f) };
    }

    float CommandLabelSize(int i, const std::string &label)
    {
        float s = Cmds[i & 3].size;
        while (s > 16.f && TextW(label, s, Cut::Italic) > Cmds[i & 3].maxW) s -= 1.f;
        return s;
    }

    static int CommandAtLaid(s32 x, s32 y, Look look)
    {
        if (HoneyGeom(look))
        {
            const float px = DX(x), py = DY(y);
            static const float cx[4] = { 1640.f, 1444.5f, 1444.5f, 1640.f }, cy[4] = { 772.f, 884.9f, 659.2f, 997.7f };
            for (int i = 0; i < 4; i++)
                if (InHex(px, py, cx[i], cy[i], i == 0 ? 300.f : 184.f)) return i;
            return -1;
        }
        // FIGHT first (it overlaps nothing); hit boxes are the shapes.
        static const int order[4] = { 0, 2, 1, 3 };
        for (int k = 0; k < 4; k++)
        {
            const Cmd &m = Cmds[order[k]];
            const Slices::Info *s = Slices::Find(m.slice);
            if (s == nullptr) continue;
            if (x >= SX(m.x) && x < SX(m.x + s->shapeW) && y >= SY(m.y) && y < SY(m.y + s->shapeH))
                return order[k];
        }
        return -1;
    }

    // E (partial, inferred from e-honeycomb's CMD): flat-top hexes round FIGHT at (1640, 772).
    static void CommandE(Canvas &canvas, int i, const std::string &label, float alpha, float sel, float dx, float dy)
    {
        static const float w[4] = { 300.f, 184.f, 184.f, 184.f };
        const float ap = 130.f + 79.7f + 16.f;
        const float cx[4] = { 1640.f, 1640.f - ap * 0.866f, 1640.f - ap * 0.866f, 1640.f };
        const float cy[4] = { 772.f, 772.f + ap * 0.5f, 772.f - ap * 0.5f, 772.f + ap };
        static const Color fill[4] = { Rgb(0xFF, 0x3B, 0x6B), Rgb(0xFF, 0xC2, 0x33), Rgb(0x6A, 0xDE, 0x6D), Rgb(0x31, 0x82, 0xF8) };
        const float hw = w[i] / 2.f, hh = w[i] * 0.866f / 2.f;
        const float x0 = cx[i] + dx, y0 = cy[i] + dy - sel * 8.f;
        const float pts[12] = { SX(x0 - hw * .5f), SY(y0 - hh), SX(x0 + hw * .5f), SY(y0 - hh), SX(x0 + hw), SY(y0),
                                SX(x0 + hw * .5f), SY(y0 + hh), SX(x0 - hw * .5f), SY(y0 + hh), SX(x0 - hw), SY(y0) };
        float ring[12];
        for (int k = 0; k < 6; k++)
        {
            ring[k * 2] = SX(x0) + (pts[k * 2] - SX(x0)) * 1.08f;
            ring[k * 2 + 1] = SY(y0) + (pts[k * 2 + 1] - SY(y0)) * 1.08f;
        }
        canvas.FillPath(ring, 6, Fade(sel > 0.5f ? Rgb(0xFF, 0xFF, 0xFF) : Navy, alpha));
        canvas.FillPath(pts, 6, Fade(fill[i], alpha));
        Text(canvas, label, x0, y0, i == 0 ? 58.f : i == 3 ? 32.f : i == 2 ? 24.f : 32.f, White, Cmds[i].ink, alpha, w[i] * 0.8f,
             Align::Center);
    }

    void DrawCommands(Canvas &canvas, const CommandLabels &labels, Look look, int cursor, const Clock &c, bool leaving)
    {
        EdgeBegin(canvas, look);
        if (HoneyOn(canvas, look)) { CommandsHoney(canvas, labels, cursor & 3, c, leaving); return; }
        const bool slices = Slices::On(canvas) && look == Look::D;
        const float press = c.press >= 0.f ? Envelope(c.press) : 0.f;
        // Draw order: RUN, BAG, POKeMON, then FIGHT on top.
        static const int order[4] = { 3, 1, 2, 0 };
        for (int k = 0; k < 4; k++)
        {
            const int i = order[k];
            const Cmd &m = Cmds[i];
            const Slices::Info *s = Slices::Find(m.slice);
            const float W = s != nullptr ? (float)s->shapeW : 300.f;
            // In: the stagger only (the HUD's 0.85 s lead-in is the battle's first entrance, not every turn).
            const float p = K(c.shown, m.delay, 0.5f, OutBackSoftFn);
            const float lin = K(c.shown, m.delay, 0.5f, [](float t) { return t; });
            const float out = c.press >= 0.f || leaving ? K(c.press, 0.05f + m.outDelay, 0.3f, InCubic) : 0.f;
            const float alpha = Clamp01(3.f * lin) * (1.f - Clamp01(1.2f * out)) * (labels.off[i] ? OffAlpha : 1.f);
            if (alpha <= 0.f) continue;
            const float sel = SelWeight(c, i, cursor);
            float dx = 0.f, dy = 0.f;
            if (i == 3) dy -= sel * 16.f; else dx -= sel * 26.f;
            if (i == 0) dx -= press * 10.f;
            if (!c.reduced)
            {
                const float in = 1.f - p;
                if (i == 3) dy += (in + out) * 150.f; else dx += (in + out) * (W + 80.f);
            }
            if (look == Look::E)
            {
                CommandE(canvas, i, labels.label[i], alpha, sel, c.reduced ? 0.f : dx + sel * 26.f, dy);
                continue;
            }
            const float x = m.x + dx, y = m.y + dy;
            if (slices)
            {
                Slices::Draw(canvas, m.slice, x, y, alpha);
                if (sel > 0.f) Slices::Draw(canvas, m.sel, x, y, alpha * sel);
                if (i == 0 && press > 0.f && cursor == 0) Slices::Draw(canvas, "cmd_fight_flash", x, y, alpha * 0.55f * press);
            }
            else if (s != nullptr)
            {
                static const SD::Choice choice[4] = { SD::Choice::Stay, SD::Choice::Go, SD::Choice::Go, SD::Choice::Go };
                const Rect r{ (s32)std::lround(SX(x)), (s32)std::lround(SY(y)), (s32)std::lround(SX(W)), (s32)std::lround(SY((float)s->shapeH)) };
                SD::HexPlate(canvas, r, i == 0 ? Rgb(0xFF, 0x3B, 0x8A) : i == 1 ? Rgb(0xFF, 0xA8, 0x1C) : i == 2 ? Rgb(0x3C, 0xD8, 0x8A)
                             : Rgb(0x2E, 0x6B, 0xFF), sel > 0.5f);
                (void)choice;
            }
            const float size = CommandLabelSize(i, labels.label[i]);
            Text(canvas, labels.label[i], x + m.cx, y + m.cy - 0.06f * size, size, White, m.ink, alpha, m.maxW, Align::Center, Cut::Italic);
        }
    }

    // --- Moves ---

    static const char *const TypeSlug[18] = { "normal", "fighting", "flying", "poison", "ground", "rock", "bug", "ghost", "steel",
                                              "fire", "water", "grass", "electric", "psychic", "ice", "dragon", "dark", "fairy" };
    static constexpr float MoveX = 1504.f, MoveW = 416.f, MoveH = 76.f;
    static constexpr float MoveY[4] = { 662.f, 748.f, 834.f, 920.f };
    // E (stand-in, no slices): the capsule's shift left and width (DrawMoves, MoveAt).
    static constexpr float HoneyMoveShift = 48.f, HoneyMoveW = 440.f;

    MoveLabels MoveTr(void)
    {
        MoveLabels l;
        l.effect[0] = TR("battle.effect.none", "No effect", "Move plate tag (styles D/E): the move won't affect the target. Max 18");
        l.effect[1] = TR("battle.effect.normal", "Effective", "Move plate tag (styles D/E): normal damage. Max 18");
        l.effect[2] = TR("battle.effect.super", "Super effective", "Move plate tag (styles D/E). Max 18");
        l.effect[3] = TR("battle.effect.weak", "Not very effective", "Move plate tag (styles D/E). Max 18");
        l.next = TR("battle.hint.next_move", "Next move", "Chip beside up and down on a move's card (styles D/E). Max 14");
        l.close = TR("prompt.close", "Close", "Button hint beside B: close this menu. Max 10");
        l.info = TR("battle.hint.move_info", "Move info", "Chip beside L in move select (styles D/E): the move's card. Max 14");
        l.back = TR("prompt.back", "Back", "Button hint beside B: go back. Max 10");
        l.noZ = TR("battle.power.no_z", "No Z-Move", "Move plate tag (styles D/E) while Z-Power is on: this move has no Z-Move. Max 18");
        return l;
    }

    static Rect MovesBoxLaid(Look look)
    {
        // E: the bars (944 less the 22 px lean and their shadow) and the hints (y 556) to the edges.
        if (HoneyGeom(look)) return HBox(900.f, 545.f, 1920.f, 1080.f);
        // The hints (y 598, from x 1472) and the plates (x 1504 less the 30 px lean) to the edge.
        // From x 1340: the plates lean to 1474, and long hint labels push the L chip left of them.
        // The power button (x 1160 with its R key and glow) needs 1130.
        const float left = EdgeWide(look) ? 1130.f : 1340.f;
        return Rect{ (s32)SX(left), (s32)SY(590.f), 400 - (s32)SX(left), 240 - (s32)SY(590.f) };
    }

    float RoyalLift(Look look) { return (look == Look::E ? 92.f : 88.f) / 4.5f; }

    void MoveHintsX(const MoveLabels &labels, float &info, float &back)
    {
        back = std::min(1770.f, 1890.f - ChipW(labels.back));
        info = std::min(1472.f, back - 12.f - ChipW(labels.info));
    }

    float MoveNameSize(const std::string &name, float room)
    {
        float s = 32.f;
        while (s > 18.f && TextW(name, s, Cut::Italic) > room) s -= 1.f;
        return s;
    }

    static int MoveAtLaid(s32 x, s32 y, int count, Look look)
    {
        if (HoneyGeom(look))
        {
            static const float bx[4] = { 968.1f, 944.3f, 958.3f, 1018.8f }, by[4] = { 622.f, 718.f, 814.f, 910.f };
            const float px = DX(x), py = DY(y);
            for (int i = 0; i < count && i < 4; i++)
                if (px >= bx[i] - 22.f && px < bx[i] + 486.f && py >= by[i] && py < by[i] + 84.f) return i;
            return -1;
        }
        for (int i = 0; i < count && i < 4; i++)
            // From E's capsule start, 48 px left of D's plate lean. Not on D: the Mega / Z button's right end is there, and
            // a tap on it before the button is known would choose a move.
            if (x >= SX(MoveX - 30.f - (look == Look::E ? HoneyMoveShift : 0.f)) && y >= SY(MoveY[i]) && y < SY(MoveY[i] + MoveH))
                return i;
        return -1;
    }

    // The PP numbers, as in Current: yellow at half, orange when low, red with none left.
    static Color PpColor(const MovePlate &m) { return m.maxPp > 0 ? T::PpTextColor(m.pp, m.maxPp) : White; }

    static Color Darken(Color c, float k) { return Rgb((u8)(c.r * (1.f - k)), (u8)(c.g * (1.f - k)), (u8)(c.b * (1.f - k))); }

    // `s`: the tag's scale about its right-middle (D's plates: 90 %, E's bars: 100 %).
    // Effect 4: "No Z-Move".
    static void EffectTag(Canvas &canvas, float right, float top, u8 effect, const MoveLabels &labels, float alpha, float s = 0.9f)
    {
        if (effect > 4) return;
        static const Color colours[5] = { Rgb(0x9A, 0xA4, 0xB4), Rgb(0xFF, 0xFF, 0xFF), Rgb(0xFF, 0xD8, 0x4A), Rgb(0xB8, 0xB4, 0xFF), Rgb(0xC9, 0xD3, 0xEE) };
        const std::string &text = effect == 4 ? labels.noZ : labels.effect[effect];
        // At 90 % about its right-middle: h 26 -> 23.4, padding 13 -> 11.7.
        const float h = 26.f * s, tw = TextW(text, 16.f, Cut::Medium) * s, w = tw + 2.f * 13.f * s;
        const float x = right - w, y = top + (26.f - h) / 2.f;
        const Rect r{ (s32)std::lround(SX(x)), (s32)std::lround(SY(y)), (s32)std::lround(SX(w)), std::max<s32>(3, (s32)std::lround(SY(h))) };
        canvas.FillRoundRect(r, r.h / 2, Fade(Rgb(0x14, 0x18, 0x2B), alpha));
        canvas.StrokeRoundRect(r, r.h / 2, Fade(Rgb(0xFF, 0xFF, 0xFF, 0x24), alpha), 1);
        // The text's line inside the pill (its height less the 1 px rim), centred on the
        // pill as drawn. Its 4 px line with 2 px of slack, a pixel low, ran past the pill to the
        // plate's bottom edge, where the plate below (drawn after; its selected slice reaches 14 px
        // over its top) covered the line's lower part.
        const s32 cap = std::max<s32>(2, r.h - 2);
        TextIn(canvas, text, x + 13.f * s, (r.y + r.h / 2.f) * 1080.f / 240.f, 16.f * s, colours[effect], NoInk, alpha, tw,
               Align::Left, cap, Cut::Medium);
    }

    // No PP left: a grey plate, its name and numbers dimmed, no effectiveness.
    static bool NoPp(const MovePlate &m) { return m.maxPp > 0 && m.pp == 0; }
    static std::string PpWord() { return TR("move.pp", "PP", "PP label, as the game abbreviates it. Max 3"); }
    // The word before the level on the battle plates ("Lv.", "Nv.", "N."): the one the other menus use, without the number.
    static std::string LevelWord()
    {
        std::string w = Lang::Fill(TR("mon.level", "Lv. {level}", "Level on plates and cards; {level} a number. Max 8"), { { "level", "" } });
        while (!w.empty() && w.back() == ' ') w.pop_back();
        return w.empty() ? "Lv." : w;
    }
    static constexpr Color NoPpName = Rgb(0xC9, 0xCD, 0xDA), NoPpNumbers = Rgb(0xFF, 0x8A, 0x7A);

    // The power button: Edge (1160, 783) 290 x 92, Honeycomb the dial's middle (1573, 680) 214 x 185.
    float PowerButton::On(void) const { const float k = Clamp01(since / 0.12f); return on ? k : 1.f - k; }
    bool PowerAt(s32 px, s32 py, Look look)
    {
        const float x = DX(px), y = DY(py);     // Edge's taps are on the same grid (StretchX)
        if (HoneyGeom(look)) return x >= 1573.f && x < 1573.f + 214.f && y >= 680.f && y < 680.f + 185.f;
        return EdgeWide(look) && x >= 1160.f && x < 1160.f + 290.f && y >= 783.f && y < 783.f + 92.f;
    }
    static const char *const PowerSlug[4] = { "", "mega", "z", "burst" };
    static constexpr Color OnGold = Rgb(0x3A, 0x24, 0x00);

    static void PowerEdge(Canvas &canvas, const PowerButton &b, float t, float out, bool reduced)
    {
        if (b.kind == 0 || b.kind > 3) return;
        const float p = K(t, 0.40f, 0.3f, OutCubic);
        const float alpha = std::min(1.f, 2.f * p) * (1.f - out);
        if (alpha <= 0.f) return;
        const float x = 1160.f + (reduced ? 0.f : (1.f - p) * 60.f), y = 783.f, on = b.On();
        char off[40], lit[40];
        std::snprintf(off, sizeof(off), "power_icon_%s_off_50", PowerSlug[b.kind]);
        std::snprintf(lit, sizeof(lit), "power_icon_%s_on_50", PowerSlug[b.kind]);
        if (on < 1.f) { Slices::Draw(canvas, "power_off_290x92", x, y, alpha); Slices::Draw(canvas, off, x + 40.f, y + 21.f, alpha * (1.f - on)); }
        if (on > 0.f) { Slices::Draw(canvas, "power_on_290x92_sel", x, y, alpha * on); Slices::Draw(canvas, lit, x + 40.f, y + 21.f, alpha * on); }
        float size = 29.f;
        while (size > 16.f && TextW(b.label, size, Cut::Italic) > 154.f) size -= 1.f;
        const float w = std::min(154.f, TextW(b.label, size, Cut::Italic));
        if (on < 1.f) Text(canvas, b.label, x + 104.f, y + 46.f, size, White, Navy, alpha * (1.f - on), w, Align::Left, Cut::Italic);
        if (on > 0.f) Text(canvas, b.label, x + 104.f, y + 46.f, size, OnGold, NoInk, alpha * on, w, Align::Left, Cut::Italic);
        EdgeMark(canvas, "button_R_40", x - 4.f, y - 14.f, alpha);
    }

    static void MovePlateContent(Canvas &canvas, const MovePlate &m, const MoveLabels &labels, float x, float y, float alpha,
                                 bool slices)
    {
        const u8 type = m.type < 18 ? m.type : 0;
        const Color ink = Darken(SD::TypeColor(type), 0.62f);
        float pillR = x + 36.f;
        if (slices)
        {
            char pill[32], blank[40];
            std::snprintf(pill, sizeof(pill), "typepill_%s_21", TypeSlug[type]);
            // Another language: the game's name on a blank pill (there is no 21 px one: the 22 px, on the same middle).
            std::snprintf(blank, sizeof(blank), "typepill_%s_22_blank", TypeSlug[type]);
            float live = 0.f;
            if (LiveTypePill(canvas, type, pill, blank, x + 36.f, y + 9.5f, alpha, 1.f, 0.f, 0.f, live))
                pillR = x + 36.f + live;
            else
            {
                const Slices::Info *pi = Slices::Find(pill);
                Slices::Draw(canvas, pill, x + 36.f, y + 10.f, alpha);
                pillR = x + 36.f + (pi != nullptr ? pi->pngW + 2 * pi->ox : 56);
            }
            static const char *const cats[3] = { "cat_stat_28", "cat_phys_28", "cat_spec_28" };
            if (m.category <= 2) Slices::Draw(canvas, cats[m.category], pillR + 8.f, y + 10.f, alpha);
        }
        // The name stops short of the effectiveness tag beside it ("High Horsepower" ran into "Not
        // very effective").
        const bool noPp = NoPp(m), z = m.z == 1 && !noPp;
        const u8 effect = noPp ? (u8)0xFF : m.z == 2 ? (u8)4 : m.effect;
        const std::string tag = effect == 4 ? labels.noZ : effect <= 3 ? labels.effect[effect] : std::string();
        const float tagW = tag.empty() || z ? 0.f : (TextW(tag, 16.f, Cut::Medium) + 26.f) * 0.9f;
        const float room = z ? 346.f : std::min(250.f, 386.f - tagW - 8.f - 34.f);
        const float ns = MoveNameSize(m.name, room);
        Text(canvas, m.name, x + 34.f, y + 37.f + 16.f, ns, noPp ? NoPpName : White, ink, alpha, room, Align::Left, Cut::Italic);
        // A Z-Move: no PP; the effectiveness tag in its place.
        if (z)
        {
            EffectTag(canvas, x + 386.f, y + 8.f, effect, labels, alpha);
            return;
        }
        const Color ppColour = noPp ? NoPpNumbers : White;
        // PP: "PP" 17 (letter-spacing 1) + margin 6, then "56/56" 26, right edge 386. Laid
        // out from the right edge, each run in its measured box (each had 8 px of slack, so the
        // label's box reached 2 px under the numbers' and the numbers' 8 px past the edge; the host
        // fits a run to its whole box).
        const std::string pp = std::to_string(m.pp) + "/" + std::to_string(m.maxPp);
        const float ppW = TextW(pp, 26.f), labelW = TextW(PpWord(), 17.f) + 2.f * 1.f;
        Text(canvas, pp, x + 386.f, y + 11.f + 13.f, 26.f, noPp ? NoPpNumbers : PpColor(m), ink, alpha, ppW, Align::Right);
        Text(canvas, PpWord(), x + 386.f - ppW - 6.f, y + 11.f + 15.f, 17.f, ppColour, ink, alpha, labelW, Align::Right);
        EffectTag(canvas, x + 386.f, y + 44.f, effect, labels, alpha);
    }

    void DrawMoves(Canvas &canvas, const MovePlate *moves, int count, const MoveLabels &labels, Look look, int cursor,
                   const Clock &c, float fightPress, const PowerButton &power)
    {
        EdgeBegin(canvas, look);
        if (HoneyOn(canvas, look)) { MovesHoney(canvas, moves, count, labels, cursor, c, fightPress, power); return; }
        const bool slices = Slices::On(canvas) && look == Look::D;
        // Moves come in 0.29 s after FIGHT's press; without one, as if FIGHT was pressed as the page came up.
        const float t = fightPress >= 0.f ? fightPress : c.shown + 0.29f;
        const float press = c.press >= 0.f ? Envelope(c.press) : 0.f;
        for (int i = 0; i < count && i < 4; i++)
        {
            const MovePlate &m = moves[i];
            const u8 type = m.type < 18 ? m.type : 0;
            const float p = K(t, 0.29f + 0.05f * i, 0.5f, OutBackSoftFn);
            const float lin = K(t, 0.29f + 0.05f * i, 0.5f, [](float v) { return v; });
            const float outAt = i == cursor ? 0.15f + 0.1f : 0.15f + 0.03f * i;
            const float out = c.press >= 0.f ? K(c.press, outAt, 0.32f, InCubic) : 0.f;
            const float alpha = Clamp01(3.f * lin) * (1.f - Clamp01(1.2f * out));
            if (alpha <= 0.f) continue;
            const float sel = SelWeight(c, i, cursor);
            float x = MoveX - sel * 30.f + (i == cursor ? press * 8.f : 0.f);
            if (!c.reduced) x += (1.f - p) * (MoveW + 80.f) + out * (MoveW + 80.f);
            const float y = MoveY[i];
            // E's stand-in capsules: 48 px further left and 440 wide, so the round end stops at
            // 1896 (at rest) inside the page's box. At 456 wide from 1504 they ran past the right
            // edge, and the box cut them straight (worst with Battle Size Small; owner, 20 Dec).
            if (look == Look::E && !slices) x -= HoneyMoveShift;
            if (slices)
            {
                char plain[40], selName[40];
                const char *dead = NoPp(m) ? "_nopp" : "";
                std::snprintf(plain, sizeof(plain), "move_%s_416x76%s", TypeSlug[type], dead);
                std::snprintf(selName, sizeof(selName), "move_%s_416x76%s_sel", TypeSlug[type], dead);
                Slices::Draw(canvas, plain, x, y, alpha);
                if (sel > 0.f) Slices::Draw(canvas, selName, x, y, alpha * sel);
                if (m.z != 0 && dead[0] == 0) Slices::Draw(canvas, m.z == 1 ? "move_zrim_416x76" : "move_veil_416x76", x, y, alpha * power.On());
                if (i == cursor && press > 0.f) Slices::Draw(canvas, "move_flash_416x76", x, y, alpha * 0.5f * press);
            }
            else
            {
                // Kit: D a hex plate, E (partial) a capsule bar, in the type colour.
                const Rect r{ (s32)std::lround(SX(x)), (s32)std::lround(SY(y)),
                              (s32)std::lround(SX(look == Look::E ? HoneyMoveW : MoveW + 40.f)), (s32)std::lround(SY(MoveH)) };
                if (look == Look::E)
                {
                    canvas.FillRoundRect(Rect{ r.x - 1, r.y - 1, r.w + 2, r.h + 2 }, r.h / 2, Fade(sel > 0.5f ? Rgb(0xFF, 0xFF, 0xFF) : Navy, alpha));
                    canvas.FillRoundRect(r, r.h / 2, Fade(SD::TypeColor(type), alpha));
                }
                else
                    SD::HexPlate(canvas, r, SD::TypeColor(type), sel > 0.5f);
            }
            MovePlateContent(canvas, m, labels, x, y, alpha, slices);
        }
        if (slices) PowerEdge(canvas, power, t, c.press >= 0.f ? K(c.press, 0.f, 0.2f, [](float v) { return v; }) : 0.f, c.reduced);
        // Hints: in at FIGHT's press + 0.65 over 0.3 s (30 px from the right, fading); out over 0.2 s.
        const float hp = K(t, 0.65f, 0.3f, OutCubic);
        const float hout = c.press >= 0.f ? K(c.press, 0.f, 0.2f, [](float v) { return v; }) : 0.f;
        const float ha = hp * (1.f - hout), hdx = c.reduced ? 0.f : (1.f - hp) * 30.f;
        // (The mockup shows Y; this menu opens the move card with L, so the chip names L.) The
        // mockup's chips sit at x 1472 and 1770; longer labels keep B's chip on screen (right edge
        // 1890 at most, as on the switch prompt) and push the L chip left, 12 px apart.
        float bx, ix;
        MoveHintsX(labels, ix, bx);
        const float card = Clamp01(labels.card);
        // While the card slides they take no taps: "B Back" comes where "L Close" was, and the second tap of a
        // double tap on Close left the page.
        const bool still = card <= 0.f || card >= 1.f;
        Chip(canvas, ix + hdx, 598.f, T::Button::L, labels.info, ha * (1.f - card), still);
        Chip(canvas, bx + hdx, 598.f, T::Button::B, labels.back, ha * (1.f - card), still);
        if (card > 0.f)
        {
            const float cx = 1890.f - ChipW(labels.close);
            Chip(canvas, cx, 598.f, T::Button::L, labels.close, ha * card, still);
            UpDownChip(canvas, cx - 14.f - ChipW(labels.next), 598.f, labels.next, ha * card);
        }
    }

    // --- Doubles target select ---

    static Rect TargetBoxLaid(Look look)
    {
        // E: the left hexes (1524 less 92 x 1.08 and the shadow), the "A Target" chip (y 522) down.
        if (HoneyGeom(look)) return HBox(1400.f, 512.f, 1920.f, 1080.f);
        // The hexes (x 1110 less the 104 % growth) to the edge, the "A Target" chip (y 638) down.
        return Rect{ (s32)SX(1090.f), (s32)SY(630.f), 400 - (s32)SX(1090.f), 240 - (s32)SY(630.f) };
    }

    void TargetHexAt(int slot, float &x, float &y)
    {
        const int column = (slot & 1) ^ (TargetFoesMirrored && slot < 2 ? 1 : 0);
        x = column ? 1480.f : 1110.f;
        y = slot < 2 ? 690.f : 850.f;
    }

    static int TargetAtLaid(s32 px, s32 py, Look look)
    {
        if (HoneyGeom(look))
        {
            for (int i = 0; i < 4; i++)
            {
                float cx, cy;
                HexCentre(i, cx, cy);
                if (InHex(DX(px), DY(py), cx, cy, 184.f)) return i;
            }
            return -1;
        }
        for (int i = 0; i < 4; i++)
        {
            float x, y;
            TargetHexAt(i, x, y);
            if (px >= SX(x) && px < SX(x + 380.f) && py >= SY(y) && py < SY(y + 128.f)) return i;
        }
        return -1;
    }

    void DrawGauge(Canvas &canvas, float x, float y, float w, float h, float inset, float frac, float lag, float alpha, float ringWhite)
    {
        frac = Clamp01(frac);
        lag = lag < 0.f ? frac : Clamp01(std::max(lag, frac));
        if (Slices::On(canvas))
        {
            // The spec's own px: track radius 7 in a 2 px ring, inner radius 4 (whole screen px made
            // them half round, with the fill's square ends in them).
            EdgeGaugeTrack(canvas, x, y, w, h, inset, lag > frac ? lag : 0.f, alpha, ringWhite);
            if (frac <= 0.f) return;
            const char *first, *second;
            float mix;
            GaugeFills(frac, first, second, mix);
            const float fw = HpFillW(w - 2.f * inset, frac);
            Slices::DrawStretched(canvas, first, x + inset, y + inset, fw, h - 2.f * inset, alpha * (1.f - mix));
            if (mix > 0.f) Slices::DrawStretched(canvas, second, x + inset, y + inset, fw, h - 2.f * inset, alpha * mix);
            return;
        }
        const Rect track{ (s32)std::lround(SX(x)), (s32)std::lround(SY(y)), std::max<s32>(2, (s32)std::lround(SX(w))), std::max<s32>(2, (s32)std::lround(SY(h))) };
        canvas.FillRoundRect(Rect{ track.x - 1, track.y - 1, track.w + 2, track.h + 2 }, (track.h + 2) / 2, Fade(Rgb(0xFF, 0xFF, 0xFF, 0x38), alpha));
        canvas.FillRoundRect(track, track.h / 2, Fade(Rgb(0x0C, 0x10, 0x24), alpha));
        const float ix = x + inset, iy = y + inset, iw = w - 2.f * inset, ih = h - 2.f * inset;
        const Rect inner{ (s32)std::lround(SX(ix)), (s32)std::lround(SY(iy)), std::max<s32>(1, (s32)std::lround(SX(iw))), std::max<s32>(1, (s32)std::lround(SY(ih))) };
        canvas.FillRoundRect(inner, inner.h / 2, Fade(Rgb(0x2A, 0x2E, 0x44), alpha));
        if (lag > frac)
            canvas.FillRoundRect(Rect{ inner.x, inner.y, std::max<s32>(1, (s32)std::lround(SX(iw * lag))), inner.h }, inner.h / 2,
                                 Fade(Rgb(0xFF, 0xFF, 0xFF, 0xBF), alpha));
        if (frac <= 0.f) return;
        const Color green = Rgb(0x38, 0xE0, 0x4A), yellow = Rgb(0xFF, 0xC2, 0x1E), red = Rgb(0xFF, 0x3B, 0x4A);
        const Color c = frac > 0.5f ? green : frac > 0.2f ? yellow : red;
        canvas.FillRoundRect(Rect{ inner.x, inner.y, std::max<s32>(1, (s32)std::lround(SX(iw * frac))), inner.h }, inner.h / 2, Fade(c, alpha));
    }

    void GaugeFills(float f, const char *&first, const char *&second, float &mix)
    {
        // Green above 50 %, yellow 20-50 %, red under 20 %; within 4 % above a threshold the upper
        // colour fades into the lower one (at 54 % -> 50 % green fades to yellow).
        if (f > 0.54f) { first = second = "hpfill_green"; mix = 0.f; }
        else if (f > 0.5f) { first = "hpfill_green"; second = "hpfill_yellow"; mix = (0.54f - f) / 0.04f; }
        else if (f > 0.24f) { first = second = "hpfill_yellow"; mix = 0.f; }
        else if (f > 0.2f) { first = "hpfill_yellow"; second = "hpfill_red"; mix = (0.24f - f) / 0.04f; }
        else { first = second = "hpfill_red"; mix = 0.f; }
    }

    void DrawTargets(Canvas &canvas, const TargetHex hex[4], Look look, int cursor, const Clock &c, const std::string &pick,
                     const std::string &back)
    {
        EdgeBegin(canvas, look);
        if (HoneyOn(canvas, look)) { TargetsHoney(canvas, hex, cursor, c, pick, back); return; }
        const bool slices = Slices::On(canvas) && look == Look::D;
        const float appear = c.reduced ? K(c.shown, 0.f, 0.25f, OutCubic) : K(c.shown, 0.f, 0.4f, OutBackSoftFn);
        for (int i = 0; i < 4; i++)
        {
            if (!hex[i].present) continue;
            float x, y;
            TargetHexAt(i, x, y);
            const float sel = hex[i].lit ? 1.f : SelWeight(c, i, cursor);
            // Unselectable (an ally the move can't aim at): opacity .55 (§1 "unselected allies").
            float alpha = Clamp01(appear * 3.f) * (hex[i].selectable ? 1.f : 0.55f);
            const float lift = sel * 6.f, scale = 1.f + 0.04f * sel;
            if (!c.reduced) x += (1.f - appear) * 120.f;
            const char *plain = hex[i].foe ? "target_foe_380x128" : "target_ally_380x128";
            const char *selName = hex[i].foe ? "target_foe_380x128_sel" : "target_ally_380x128_sel";
            if (slices)
            {
                Slices::Draw(canvas, plain, x, y - lift, alpha, scale);
                if (sel > 0.f) Slices::Draw(canvas, selName, x, y - lift, alpha * sel, scale);
            }
            else
            {
                const Rect r{ (s32)std::lround(SX(x)), (s32)std::lround(SY(y - lift)), (s32)std::lround(SX(380.f)), (s32)std::lround(SY(128.f)) };
                if (look == Look::E)
                {
                    canvas.FillRoundRect(Rect{ r.x - 1, r.y - 1, r.w + 2, r.h + 2 }, r.h / 2, Fade(sel > 0.5f ? Rgb(0xFF, 0xFF, 0xFF) : Navy, alpha));
                    canvas.FillRoundRect(r, r.h / 2, Fade(hex[i].foe ? Rgb(0x3A, 0x44, 0xC8) : Rgb(0x14, 0x80, 0x9E), alpha));
                }
                else
                    SD::HexPlate(canvas, r, hex[i].foe ? Rgb(0xFF, 0x3B, 0x8A) : Rgb(0x2E, 0x6B, 0xFF), sel > 0.5f);
            }
            const float yy = y - lift;
            Disc(canvas, "disc_white_80", x + 48.f, yy + 24.f, 80.f, alpha);
            DrawIcon(canvas, hex[i].icon, x + 48.f + 40.f, yy + 24.f + 40.f, 72.f, alpha);
            const Color ink = hex[i].foe ? Rgb(0x5E, 0x0A, 0x35) : Rgb(0x0A, 0x2A, 0x75);
            float ns = 34.f;
            while (ns > 18.f && TextW(hex[i].name, ns) > 200.f) ns -= 1.f;
            Text(canvas, hex[i].name, x + 146.f, yy + 34.f + ns * 0.5f, ns, White, ink, alpha, 200.f);
            if (hex[i].maxHp > 0)
                DrawGauge(canvas, x + 148.f, yy + 78.f, 170.f, 20.f, 3.f, (float)hex[i].hp / hex[i].maxHp, -1.f, alpha);
        }
        const float ca = K(c.shown, 0.3f, 0.3f, OutCubic);
        Chip(canvas, 1690.f, 638.f, T::Button::A, pick, ca);
        Chip(canvas, 1880.f - ChipW(back), 1040.f - 44.f, T::Button::B, back, ca);
    }

    // --- HP plates ---

    // The tray of marks beside a plate (battle-additions BUILD-SPEC.md): the edge next to the plate and
    // the middle. [Edge, Honeycomb][yours, foe][singles, doubles row 0, row 1].
    struct TrayAt { float edge, mid; };
    static constexpr TrayAt TrayPlaces[2][2][3] = {
        { { { 534.f, 994.f }, { 484.f, 896.f }, { 514.f, 1016.f } }, { { 1434.f, 130.f }, { 1454.f, 122.f }, { 1484.f, 240.f } } },
        { { { 628.f, 984.f }, { 658.f, 862.f }, { 588.f, 988.f } }, { { 1335.f, 92.f }, { 1335.f, 83.f }, { 1265.f, 209.f } } } };
    // With the foe's party row on, Honeycomb's tray hangs under it: y 126 in singles; in doubles (not in
    // the spec, the row is at y 189) the same 14 px under it.
    static constexpr float HcRailTrayTopSingles = 126.f, HcRailTrayTop = 243.f;

    static Rect FoePlateBoxLaid(bool rail, Look look)
    {
        // E: the gem (1349) or the foe rail (1159) to the edge; from the top (the plate drops in from
        // -30) to under the type pills (136 + 22).
        // The marks' tray reaches left to about 935 (four stat changes a row) and, under the rail, down to 237.
        if (HoneyGeom(look)) return HBox(910.f, 0.f, 1920.f, rail ? 246.f : 170.f);
        // Name row (top 52) to the plate's shadow (98 + 76); the rail under it to 178 + 46.
        // The marks' tray: from about 1034, y 71 to 189.
        const float left = EdgeWide(look) ? 1010.f : 1430.f;
        return Rect{ (s32)SX(left), (s32)SY(44.f), 400 - (s32)SX(left), (s32)std::ceil(SY(rail ? 228.f - 44.f : 194.f - 44.f)) };
    }

    static Rect PlayerPlateBoxLaid(Look look)
    {
        // E: the party gems (from y 858, x to 634) and the plate (gem at 39, to 612).
        if (HoneyGeom(look)) return HBox(0.f, 846.f, 1055.f, 1080.f);     // the tray to about 1030
        return Rect{ 0, (s32)SY(838.f), (s32)std::ceil(SX(EdgeWide(look) ? 960.f : 530.f)), 240 - (s32)SY(838.f) };
    }

    // --- The plates' entrance ---

    PlateMotion PlateMotionAt(const Clock &c, bool foe, Look look)
    {
        PlateMotion m;
        const float t = c.shown;
        if (HoneyGeom(look))
        {
            // E §5: foe plate k(0.20, 0.55, outBackSoft) from (+120, -30), the player's k(0.34, ...) from
            // (-140, +30), opacity min(1, 2.5 p); party gem i k(0.55 + 0.05 i, 0.38, outBack) from +24 y,
            // scale .5 -> 1 (the spin left out: the host has no rotation), opacity min(1, 2 p); the foe
            // rail k(0.35, 0.45, outBackSoft) from +60 x, ball i k(0.45 + 0.045 (5 - i), 0.32, outBack).
            const float at = foe ? 0.20f : 0.34f;
            const float p = c.reduced ? 1.f : K(t, at, 0.55f, OutBackSoftFn);
            m.alpha = c.reduced ? K(t, at, 0.5f, OutCubic) : std::min(1.f, 2.5f * K(t, at, 0.55f, [](float u) { return u; }));
            m.dx = (1.f - p) * (foe ? 120.f : -140.f);
            m.dy = (1.f - p) * (foe ? -30.f : 30.f);
            if (foe)
            {
                const float rp = c.reduced ? 1.f : K(t, 0.35f, 0.45f, OutBackSoftFn);
                m.railDx = (1.f - rp) * 60.f;
                m.railAlpha = c.reduced ? K(t, 0.35f, 0.45f, OutCubic) : Clamp01(3.f * K(t, 0.35f, 0.45f, [](float u) { return u; }));
            }
            for (int i = 0; i < 6; i++)
            {
                const float a = foe ? 0.45f + 0.045f * (5 - i) : 0.55f + 0.05f * i, d = foe ? 0.32f : 0.38f;
                if (c.reduced)
                {
                    m.ball[i] = 1.f;
                    m.ballAlpha[i] = K(t, a, d, OutCubic);
                    continue;
                }
                const float q = K(t, a, d, [](float u) { return OutBack(u, 1.5f); });
                m.ball[i] = foe ? std::max(0.f, q) : 0.5f + 0.5f * q;
                m.ballAlpha[i] = foe ? (q > 0.f ? 1.f : 0.f) : std::min(1.f, 2.f * K(t, a, d, [](float u) { return u; }));
            }
            return m;
        }
        const float plateAt = foe ? 0.20f : 0.34f, railAt = foe ? 0.35f : 0.55f;
        if (c.reduced)
        {
            m.alpha = K(t, plateAt, 0.5f, OutCubic);
            m.railAlpha = K(t, railAt, 0.45f, OutCubic);
            for (int i = 0; i < 6; i++)
                m.ballAlpha[i] = K(t, foe ? 0.47f + 0.045f * (5 - i) : 0.67f + 0.045f * i, 0.32f, OutCubic);
            return m;
        }
        const float p = K(t, plateAt, 0.5f, OutQuint);
        m.dx = (1.f - p) * (foe ? 560.f : -620.f);
        m.alpha = Clamp01(3.f * p);
        m.railDx = (1.f - K(t, railAt, 0.45f, OutQuint)) * (foe ? 300.f : -300.f);
        for (int i = 0; i < 6; i++)
        {
            // Foe balls pop from the far end of its rail (5 - i), as the mockup's render().
            const float q = K(t, foe ? 0.47f + 0.045f * (5 - i) : 0.67f + 0.045f * i, 0.32f,
                              [](float u) { return OutBack(u, 1.5f); });
            m.ball[i] = std::max(0.f, q);
            m.ballAlpha[i] = q > 0.f ? 1.f : 0.f;
        }
        return m;
    }

    bool PlatesEntering(const Clock &c) { return c.shown >= 0.f && c.shown < PlateEntryTime; }

    static const PlateMotion &Still(void)
    {
        static const PlateMotion still;
        return still;
    }

    static void Rail(Canvas &canvas, Look look, bool foe, float x, float y, const Ball *balls, int count, float alpha,
                     const PlateMotion &m = Still())
    {
        x += m.railDx;
        const float railAlpha = alpha * m.railAlpha;
        if (railAlpha <= 0.f) return;
        const bool slices = Slices::On(canvas) && look == Look::D;   // the rail shape is D art (balls are common)
        if (!slices || !Slices::Draw(canvas, foe ? "rail_foe_240x36" : "rail_player_240x36", x, y, railAlpha))
        {
            const Rect r{ (s32)std::lround(SX(x)), (s32)std::lround(SY(y)), (s32)std::lround(SX(240.f)), (s32)std::lround(SY(36.f)) };
            canvas.FillRoundRect(r, r.h / 2, Fade(foe ? Rgb(0xC2, 0x1C, 0x5E) : Rgb(0x1E, 0x5C, 0xC8), railAlpha));
        }
        static const char *const names[4] = { "ball_empty_30", "ball_ok_30", "ball_st_30", "ball_fnt_30" };
        for (int i = 0; i < 6; i++)
        {
            // Player: from x 26, step 34. Foe (mirrored, padding 14 left): from x 14.
            const Ball b = i < count ? balls[i] : Ball::Empty;
            const float bx = x + (foe ? 14.f : 26.f) + 34.f * i, by = y + 3.f;
            const float ba = railAlpha * m.ballAlpha[i], bs = m.ball[i];
            if (ba <= 0.f || bs <= 0.01f) continue;
            if (slices) Slices::Draw(canvas, names[(int)b], bx, by, ba, bs);
            else
                T::FillCircle(canvas, SX(bx + 15.f), SY(by + 15.f), SY(13.f) * bs,
                              Fade(b == Ball::Ok ? Rgb(0xF0, 0x40, 0x40) : b == Ball::Status ? Rgb(0xFF, 0xC2, 0x1E)
                                   : b == Ball::Fainted ? Rgb(0x70, 0x70, 0x80) : Rgb(0x30, 0x30, 0x40), ba));
        }
    }

    // `room`: the name's (the spec's: W - 202 yours, W - 142 - 0.6 H the foe's), before the marks' share.
    static void NameLevel(Canvas &canvas, const HpPlate &p, float nameLeft, float levelLeft, float top, float room, float alpha)
    {
        const float S = 34.f;
        // The name (S 34 down to 22), the gender sign 8 px after it, the shiny star 8 px after that.
        const bool marks = Slices::On(canvas);
        if (p.gender <= 1) room -= 35.f;
        if (p.shiny && marks) room -= 37.f;
        float ns = S;
        while (ns > 22.f && TextW(p.name, ns) > room) ns -= 1.f;
        // The name's box is its measured width, not the whole room: the host fits a
        // run to its box (the game font centred in it, Nunito stretched to it), so a name in the
        // room's box ran under the sign placed at the measured width ("Primarina", "Ambipom").
        const float nw = std::min(TextW(p.name, ns), room), mid = top + S * 0.5f;
        Text(canvas, p.name, nameLeft, mid, ns, White, Navy, alpha, nw);
        float x = nameLeft + nw + 8.f;
        if (p.gender <= 1)
        {
            Slices::Draw(canvas, p.gender == 0 ? "gender_male_26" : "gender_female_26", x, top + 4.f, alpha);
            x += 26.f + 8.f;
        }
        if (p.shiny && marks) EdgeMark(canvas, "mark_shiny_28", x, mid - 14.f, alpha);
        if (p.caught && marks) EdgeMark(canvas, "ball_ok_26", nameLeft - 34.f, mid - 13.f, alpha);
        // "Lv." S 22 #FFD23F, 2 px, then the number S 34 ("Lv." in its measured box too: its
        // 8 px of slack reached under the number).
        const std::string word = LevelWord();
        const float lvW = TextW(word, 22.f);
        Text(canvas, word, levelLeft, top + S * 0.829f - 22.f * 0.329f, 22.f, Rgb(0xFF, 0xD2, 0x3F), Navy, alpha, lvW);
        Text(canvas, std::to_string(p.level), levelLeft + lvW + 2.f, top + S * 0.5f, S, White, Navy, alpha);
    }

    void DrawFoePlate(Canvas &canvas, const HpPlate &p, Look look, const Ball *rail, int railCount, float alpha,
                      const PlateMotion *motion, const TrayMotion &marks)
    {
        EdgeBegin(canvas, look);
        const PlateMotion &m = motion != nullptr ? *motion : Still();
        const float a = alpha * m.alpha, dx = m.dx;
        const bool railOn = rail != nullptr && railCount > 0;
        if (HoneyOn(canvas, look))
        {
            Tray(canvas, p, look, true, -1, railOn, dx, m.dy, a, marks);
            HoneyPlate(canvas, p, HcFoe, dx, m.dy, a, marks);
            if (rail != nullptr && railCount > 0) FoeRailHoney(canvas, 1159.f, 72.f, rail, railCount, alpha, m);
            return;
        }
        if (a > 0.f)
        {
            if (!Slices::Draw(canvas, look == Look::D ? "hp_foe_470x64" : "", 1450.f + dx, 98.f, a))
                SD::HexPlate(canvas, Rect{ (s32)SX(1450.f + dx), (s32)SY(98.f), (s32)SX(470.f + 20.f), (s32)SY(64.f) },
                             look == Look::E ? Rgb(0x3A, 0x44, 0xC8) : Rgb(0x1F, 0xB5, 0x9C), false);
            Tray(canvas, p, look, true, -1, railOn, dx, 0.f, a, marks);
            NameLevel(canvas, p, 1492.f + dx, 1450.f + 470.f - 124.f + dx, 52.f, 470.f - 142.f - 0.6f * 64.f, a);
            const float white = StatusRing(canvas, p, 1552.f + dx, 116.f, 324.f, 28.f, 7.f, a, marks);
            DrawGauge(canvas, 1552.f + dx, 116.f, 324.f, 28.f, 4.f, p.maxHp > 0 ? (float)p.hp / p.maxHp : 0.f, p.lag, a, white);
        }
        if (rail != nullptr && railCount > 0)
            Rail(canvas, look, true, 1680.f, 178.f, rail, railCount, alpha, m);
    }

    void DrawPlayerPlate(Canvas &canvas, const HpPlate &p, Look look, const Ball *rail, int railCount, float alpha,
                         const PlateMotion *motion, const PartyGem *gems, const TrayMotion &marks)
    {
        EdgeBegin(canvas, look);
        const PlateMotion &m = motion != nullptr ? *motion : Still();
        const float a = alpha * m.alpha, dx = m.dx;
        if (HoneyOn(canvas, look))
        {
            if (gems != nullptr && railCount > 0) PartyGems(canvas, gems, railCount, HcGemRowY, alpha, m);
            Tray(canvas, p, look, false, -1, false, dx, m.dy, a, marks);
            HoneyPlate(canvas, p, HcPlayer, dx, m.dy, a, marks);
            return;
        }
        const bool slices = Slices::On(canvas) && look == Look::D;
        if (a > 0.f)
        {
            if (!Slices::Draw(canvas, look == Look::D ? "hp_player_520x104" : "", 0.f + dx, 942.f, a))
                SD::HexPlate(canvas, Rect{ (s32)SX(dx) - (s32)SX(30.f), (s32)SY(942.f), (s32)SX(550.f), (s32)SY(104.f) },
                             look == Look::E ? Rgb(0x14, 0x80, 0x9E) : Rgb(0x2E, 0x6B, 0xFF), false);
            Tray(canvas, p, look, false, -1, false, dx, 0.f, a, marks);
            NameLevel(canvas, p, 28.f + dx, 360.f + dx, 896.f, 520.f - 202.f, a);
            const float white = StatusRing(canvas, p, 30.f + dx, 958.f, 340.f, 30.f, 7.f, a, marks);
            DrawGauge(canvas, 30.f + dx, 958.f, 340.f, 30.f, 4.f, p.maxHp > 0 ? (float)p.hp / p.maxHp : 0.f, p.lag, a, white);
            // The EXP bar first and the HP numbers over it (they were drawn first and the
            // bar over their lower part), each number's line held between the gauge (988 + its 2 px
            // ring) and the bar's ring (1028 - 1.5): the 9 px line (+ 2 px slack) centred on 1014 ran
            // 4 px into the bar.
            const Rect track{ (s32)std::lround(SX(30.f + dx)), (s32)std::lround(SY(1028.f)), (s32)SX(300.f), std::max<s32>(2, (s32)std::lround(SY(8.f))) };
            if (p.exp >= 0)
            {
                canvas.FillRoundRect(track, track.h / 2, Fade(Rgb(0x0C, 0x10, 0x24), a));
                const float f = std::min(1000, p.exp) / 1000.f;
                if (f > 0.f && !Slices::DrawStretched(canvas, "fill_exp", 32.f + dx, 1030.f, 296.f * f, 4.f, a))
                    canvas.FillRect(Rect{ track.x + 1, track.y + 1, std::max<s32>(1, (s32)std::lround(SX(296.f * f))), 1 },
                                    Fade(Rgb(0x3F, 0xD8, 0xFF), a));
            }
            // HP numbers: "70" S 36, "/70" S 24 on the same baseline, from x 30. The band (1080p):
            // its bottom is the bar's top (the screen row it starts on), its top 990.
            const float bandBottom = track.y * 1080.f / 240.f, bandTop = 990.f;
            const s32 band = std::max<s32>(4, (s32)std::floor(SY(bandBottom - bandTop)));
            const std::string cur = std::to_string(p.hp), max = "/" + std::to_string(p.maxHp);
            const s32 curH = std::min(LineH(36.f), band), maxH = std::min(LineH(24.f), band);
            const float cw = TextW(cur, 36.f);
            if (slices)     // the spec's own place: top 996 at S 36, "/70" on its baseline
            {
                Text(canvas, cur, 30.f + dx, 996.f + 18.f, 36.f, White, Navy, a);
                Text(canvas, max, 30.f + dx + cw + 1.f, 996.f + 18.f + 0.329f * (36.f - 24.f), 24.f, White, Navy, a);
            }
            else
            {
            TextIn(canvas, cur, 30.f + dx, bandBottom - curH * 4.5f / 2.f, 36.f, White, Navy, a, cw, Align::Left, curH);
            TextIn(canvas, max, 30.f + dx + cw, bandBottom - maxH * 4.5f / 2.f, 24.f, White, Navy, a, TextW(max, 24.f), Align::Left, maxH);
            }
        }
        if (rail != nullptr && railCount > 0)
            Rail(canvas, look, false, 0.f, 846.f, rail, railCount, alpha, m);
    }

    // --- Doubles HP plates ---

    struct DoublesGeom { const char *slice; float x, y, w, h; };
    // [foe][row]; x is the plate's left edge (the foe's are docked right: 1920 - W).
    static const DoublesGeom DoublesPlates[2][2] = {
        { { "hp_player_470x60", 0.f, 866.f, 470.f, 60.f }, { "hp_player_500x60", 0.f, 986.f, 500.f, 60.f } },
        { { "hp_foe_450x60", 1470.f, 92.f, 450.f, 60.f }, { "hp_foe_420x60", 1500.f, 210.f, 420.f, 60.f } } };
    static constexpr float DoublesPlayerRailY = 770.f, DoublesFoeRailY = 286.f;

    static Rect DoublesPlateBoxLaid(bool foe, int row, bool rail, Look look)
    {
        if (HoneyGeom(look))
        {
            const HcPlate &g = HcDoubles[foe ? 1 : 0][row & 1];
            float left = g.x - 0.42f * g.G - 4.f, top = g.y - 11.f - 8.f, right = g.x + g.W + 10.f, bottom = g.y + g.H + (foe ? 30.f : 10.f);
            if (rail && foe) left = std::min(left, HcDoublesFoeRailX - 6.f);
            if (rail && !foe) { top = std::min(top, HcDoublesGemRowY - 6.f); right = std::max(right, 650.f); }
            if (foe) { top -= 32.f; right = 1920.f; }       // the drop-in from -30
            else { left = 0.f; bottom += 32.f; }            // ... and from +30
            // The marks' tray: 3 stat changes a row (300 wide), 104 tall about its middle.
            const TrayAt &t = TrayPlaces[1][foe ? 1 : 0][1 + (row & 1)];
            if (foe) { left = std::min(left, t.edge - 325.f); bottom = std::max(bottom, rail && row == 1 ? HcRailTrayTop + 112.f : t.mid + 62.f); }
            else { right = std::max(right, t.edge + 325.f); top = std::min(top, t.mid - 60.f); bottom = std::max(bottom, t.mid + 62.f); }
            return HBox(left, top, right, bottom);
        }
        const DoublesGeom &g = DoublesPlates[foe ? 1 : 0][row & 1];
        // The name row (46 above the plate) less 8, to the plate's shadow (+ 18); a rail adds its 46 + 4.
        float top = g.y - 54.f, bottom = g.y + g.h + 18.f;
        if (rail && foe && row == 1) bottom = DoublesFoeRailY + 50.f;
        if (rail && !foe && row == 0) top = DoublesPlayerRailY - 8.f;
        float left = g.x - 4.f, rightPx = g.x + g.w + 30.f;
        if (EdgeWide(look))     // the marks' tray, as above
        {
            const TrayAt &t = TrayPlaces[0][foe ? 1 : 0][1 + (row & 1)];
            left = std::min(left, t.edge - 325.f);
            rightPx = std::max(rightPx, t.edge + 325.f);
            top = std::min(top, t.mid - 60.f);
            bottom = std::max(bottom, t.mid + 62.f);
        }
        const s32 y = std::max<s32>(0, (s32)std::floor(SY(top)));
        const s32 x = foe ? (s32)std::floor(SX(left)) : 0;
        const s32 right = foe ? 400 : std::min<s32>(400, (s32)std::ceil(SX(rightPx)));
        return Rect{ x, y, right - x, std::min<s32>(240, (s32)std::ceil(SY(bottom))) - y };
    }

    static void DoublesPlateBody(Canvas &canvas, const HpPlate &p, Look look, bool foe, const DoublesGeom &g, float alpha,
                                 const TrayMotion &marks);

    void DrawDoublesPlate(Canvas &canvas, const HpPlate &p, Look look, bool foe, int row, const Ball *rail, int railCount,
                          float alpha, const PlateMotion *motion, const PartyGem *gems, const TrayMotion &marks)
    {
        EdgeBegin(canvas, look);
        const PlateMotion &m = motion != nullptr ? *motion : Still();
        if (HoneyOn(canvas, look))
        {
            // Doubles (inferred: the spec's 04 has no rails): the gems above the upper player plate, the
            // foe rail left of the lower foe plate.
            if (!foe && row == 0 && gems != nullptr && railCount > 0) PartyGems(canvas, gems, railCount, HcDoublesGemRowY, alpha, m);
            Tray(canvas, p, look, foe, row & 1, rail != nullptr && railCount > 0, m.dx, m.dy, alpha * m.alpha, marks);
            HoneyPlate(canvas, p, HcDoubles[foe ? 1 : 0][row & 1], m.dx, m.dy, alpha * m.alpha, marks);
            if (foe && row == 1 && rail != nullptr && railCount > 0)
                FoeRailHoney(canvas, HcDoublesFoeRailX, 166.f + 23.f, rail, railCount, alpha, m);
            return;
        }
        // Both rows of a side come in together, on their side's timing (inferred: the spec has singles only).
        DoublesGeom g = DoublesPlates[foe ? 1 : 0][row & 1];
        g.x += m.dx;
        const float railAlpha = alpha;
        alpha *= m.alpha;
        if (alpha > 0.f)
        {
            Tray(canvas, p, look, foe, row & 1, rail != nullptr && railCount > 0, m.dx, 0.f, alpha, marks);
            DoublesPlateBody(canvas, p, look, foe, g, alpha, marks);
        }
        if (rail != nullptr && railCount > 0)
        {
            if (foe && row == 1) Rail(canvas, look, true, 1680.f, DoublesFoeRailY, rail, railCount, railAlpha, m);
            if (!foe && row == 0) Rail(canvas, look, false, 0.f, DoublesPlayerRailY, rail, railCount, railAlpha, m);
        }
    }

    static void DoublesPlateBody(Canvas &canvas, const HpPlate &p, Look look, bool foe, const DoublesGeom &g, float alpha,
                                 const TrayMotion &marks)
    {
        if (!Slices::Draw(canvas, look == Look::D ? g.slice : "", g.x, g.y, alpha))
        {
            const Color c = foe ? (look == Look::E ? Rgb(0x3A, 0x44, 0xC8) : Rgb(0x1F, 0xB5, 0x9C))
                                : (look == Look::E ? Rgb(0x14, 0x80, 0x9E) : Rgb(0x2E, 0x6B, 0xFF));
            const float x = foe ? g.x : g.x - 30.f, w = foe ? g.w + 20.f : g.w + 30.f;
            SD::HexPlate(canvas, Rect{ (s32)SX(x), (s32)SY(g.y), (s32)SX(w), (s32)SY(g.h) }, c, false);
        }
        // plate(): name at H * .6 + 4 (foe) or 28, level at W - 124 (foe) or W - 160, 46 above; the
        // gauge at H * 1.4 + 12 (foe) or 30, top 18, W - H * 1.4 - 56 (foe) or W - 206 wide, 28 tall;
        // yours with HP numbers after it.
        const float nameLeft = g.x + (foe ? g.h * 0.6f + 4.f : 28.f);
        const float levelLeft = g.x + g.w - (foe ? 124.f : 160.f);
        NameLevel(canvas, p, nameLeft, levelLeft, g.y - 46.f, foe ? g.w - 142.f - 0.6f * g.h : g.w - 202.f, alpha);
        const float gx = g.x + (foe ? g.h * 1.4f + 12.f : 30.f);
        const bool numbers = !foe && Slices::On(canvas) && look == Look::D;
        const float gw = numbers ? g.w - 206.f : g.w - g.h * 1.4f - 56.f;
        const float white = StatusRing(canvas, p, gx, g.y + 18.f, gw, 28.f, 7.f, alpha, marks);
        DrawGauge(canvas, gx, g.y + 18.f, gw, 28.f, 4.f, p.maxHp > 0 ? (float)p.hp / p.maxHp : 0.f, p.lag, alpha, white);
        if (numbers) EdgeNumbers(canvas, p, g.x + g.w - 30.f, g.y + 13.f, alpha);
    }

    // Edge's boxes and taps on the stretched grid (EdgeBox, EdgeTap).
    Rect FlagBox(const Flag &f, Look look) { return EdgeBox(FlagBoxLaid(f, look), look); }
    Rect SwitchPlatesBox(Look look) { return EdgeBox(SwitchPlatesBoxLaid(look), look); }
    Rect CommandBox(Look look) { return EdgeBox(CommandBoxLaid(look), look); }
    Rect MovesBox(Look look) { return EdgeBox(MovesBoxLaid(look), look); }
    Rect TargetBox(Look look) { return EdgeBox(TargetBoxLaid(look), look); }
    Rect FoePlateBox(bool rail, Look look) { return EdgeBox(FoePlateBoxLaid(rail, look), look); }
    Rect PlayerPlateBox(Look look) { return EdgeBox(PlayerPlateBoxLaid(look), look); }
    Rect DoublesPlateBox(bool foe, int row, bool rail, Look look) { return EdgeBox(DoublesPlateBoxLaid(foe, row, rail, look), look); }
    int SwitchPlateAt(s32 x, s32 y, Look look) { return SwitchPlateAtLaid(EdgeTap(x, look), y, look); }
    int CommandAt(s32 x, s32 y, Look look) { return CommandAtLaid(EdgeTap(x, look), y, look); }
    int MoveAt(s32 x, s32 y, int count, Look look) { return MoveAtLaid(EdgeTap(x, look), y, count, look); }
    int TargetAt(s32 px, s32 py, Look look) { return TargetAtLaid(EdgeTap(px, look), py, look); }

    // ===== E (Honeycomb) from the design files' slice pack (their
    // BUILD-SPEC.md, 20 Dec; the owner's IMG_1573 / IMG_1574). Every slice is hc_* (plus the common
    // type pills 22, flat fills, chip and faces). Times are the spec's §5 less the HUD's lead-in, as
    // D's are.
    //
    // E draws on Style D's design grid (UI/Design.hpp): the mockups' 1920 x 1080 across the
    // whole 16:9 picture, in which every host shows the 400 px layer centred at square pixels (x / 4.5
    // - 13.33, a wide list). D's x / 4.8 (Slices::SX) lands in x 60..1860 there, squeezed 6 %. Text is
    // the mockups' own (Design::DrawText: Nunito, italic, weights, outline and drop; the game's font
    // with Font: Original). =====

    namespace DZ = UI::Design;

    bool HoneyGeom(Look look) { return look == Look::E && Record::HostDrawsSlices(); }
    static bool HoneyOn(const Canvas &canvas, Look look) { return look == Look::E && Slices::On(canvas); }

    static float HX(float x) { return DZ::Sx(x); }
    static float HY(float y) { return DZ::Sy(y); }
    static float HL(float v) { return DZ::Sl(v); }
    static u8 A8(float a) { return (u8)std::lround(255.f * Clamp01(a)); }
    static float Linear(float t) { return t; }

    // A layer's area (screen px) from a design rect, inside the screen.
    static Rect HBox(float l, float t, float r, float b)
    {
        const s32 x = std::max<s32>(0, (s32)std::floor(HX(l))), y = std::max<s32>(0, (s32)std::floor(HY(t)));
        return Rect{ x, y, std::min<s32>(400, (s32)std::ceil(HX(r))) - x, std::min<s32>(240, (s32)std::ceil(HY(b))) - y };
    }
    // A screen point to the design grid (taps).
    static float DX(s32 x) { return (x + 40.f / 3.f) * 4.5f; }
    static float DY(s32 y) { return y * 4.5f; }

    // --- Slices on the design grid ---

    // `name` with its shape's top-left at (x, y), scaled by `s` about the shape's centre.
    static void HSlice(Canvas &canvas, const char *name, float x, float y, float alpha, float s = 1.f)
    {
        const Slices::Info *i = Slices::Find(name);
        if (i == nullptr || alpha <= 0.f || s <= 0.f) return;
        const float cx = x + i->shapeW * 0.5f, cy = y + i->shapeH * 0.5f;
        const float px = cx + (x + i->ox - cx) * s, py = cy + (y + i->oy - cy) * s;
        canvas.DrawSlice(name, HX(px), HY(py), HL(i->pngW * s), HL(i->pngH * s), Rect{ 0, 0, i->pngW, i->pngH }, A8(alpha));
    }

    // ... scaled by `s` about (px, py).
    static void SliceAbout(Canvas &canvas, const char *name, float x, float y, float alpha, float s, float px, float py)
    {
        const Slices::Info *i = Slices::Find(name);
        if (i == nullptr) return;
        const float cx = px + (x + i->shapeW * 0.5f - px) * s, cy = py + (y + i->shapeH * 0.5f - py) * s;
        HSlice(canvas, name, cx - i->shapeW * 0.5f, cy - i->shapeH * 0.5f, alpha, s);
    }

    // ... with its shape centred on (cx, cy).
    static void SliceCentred(Canvas &canvas, const char *name, float cx, float cy, float alpha, float s = 1.f)
    {
        const Slices::Info *i = Slices::Find(name);
        if (i == nullptr) return;
        HSlice(canvas, name, cx - i->shapeW * 0.5f, cy - i->shapeH * 0.5f, alpha, s);
    }

    // ... squashed across its shape's centre to `sx` of its width (the card gem's flip).
    static void SliceSquashed(Canvas &canvas, const char *name, float x, float y, float alpha, float sx)
    {
        const Slices::Info *s = Slices::Find(name);
        if (s == nullptr || sx <= 0.02f || alpha <= 0.f) return;
        const float cx = x + s->shapeW * 0.5f, px = cx + (x + s->ox - cx) * sx;
        canvas.DrawSlice(name, HX(px), HY(y + s->oy), HL(s->pngW * sx), HL((float)s->pngH), Rect{ 0, 0, s->pngW, s->pngH }, A8(alpha));
    }

    // `stretch` slices: the shape (the PNG less its margins) onto (x, y, w, h).
    static void HStretched(Canvas &canvas, const char *name, float x, float y, float w, float h, float alpha)
    {
        const Slices::Info *s = Slices::Find(name);
        if (s == nullptr || alpha <= 0.f || w <= 0.f || h <= 0.f) return;
        const Rect src{ -std::min<s32>(0, s->ox), -std::min<s32>(0, s->oy), std::min(s->shapeW, s->pngW), std::min(s->shapeH, s->pngH) };
        canvas.DrawSlice(name, HX(x), HY(y), HL(w), HL(h), src, A8(alpha));
    }

    // `h3` slices: the caps (PNG px) 1:1, the middle stretched so the shape is `w` wide.
    static void HCaps(Canvas &canvas, const char *name, float x, float y, float w, s32 capL, s32 capR, float alpha)
    {
        const Slices::Info *s = Slices::Find(name);
        if (s == nullptr || alpha <= 0.f) return;
        const u8 a = A8(alpha);
        const float px = x + s->ox, py = y + s->oy, pw = w + (s->pngW - s->shapeW);
        const s32 mid = s->pngW - capL - capR;
        if (mid <= 0 || pw < capL + capR) { HSlice(canvas, name, x, y, alpha); return; }
        canvas.DrawSlice(name, HX(px), HY(py), HL((float)capL), HL((float)s->pngH), Rect{ 0, 0, capL, s->pngH }, a);
        canvas.DrawSlice(name, HX(px + capL), HY(py), HL(pw - capL - capR), HL((float)s->pngH), Rect{ capL, 0, mid, s->pngH }, a);
        canvas.DrawSlice(name, HX(px + pw - capR), HY(py), HL((float)capR), HL((float)s->pngH), Rect{ s->pngW - capR, 0, capR, s->pngH }, a);
    }

    // ... caps from the spec's insets (shape px) and the slice's margins.
    static void SliceH3(Canvas &canvas, const char *name, float x, float y, float w, float insetL, float insetR, float alpha)
    {
        const Slices::Info *s = Slices::Find(name);
        if (s == nullptr) return;
        HCaps(canvas, name, x, y, w, (s32)std::lround(insetL - s->ox), (s32)std::lround(insetR + (s->pngW - s->shapeW + s->ox)), alpha);
    }

    // --- Text, icons, gauges, chips on the design grid ---

    struct HFont
    {
        float size;
        u16 weight;
        bool italic;
        float rim, drop;        // the outline (design px); rim 0: none
        float spacing;
    };
    static DZ::Style StyleOf(const HFont &f, Color colour, Color ink, float alpha, float scale)
    {
        DZ::Style st;
        st.size = f.size * scale;
        st.weight = f.weight;
        st.italic = f.italic;
        st.colour = Fade(colour, alpha);
        st.outline = f.rim > 0.f ? DZ::Outline::O2 : DZ::Outline::None;
        st.outlineColour = Fade(ink, alpha);
        st.rim = f.rim * scale;
        st.drop = f.drop * scale;
        st.spacing = f.spacing * scale;
        return st;
    }
    static float HTextW(const std::string &text, const HFont &f, float scale = 1.f)
    {
        return text.empty() ? 0.f : DZ::TextWidth(text, StyleOf(f, White, NoInk, 1.f, scale));
    }
    // `y`: the line box's top (Anchor::Top) or middle (Anchor::Mid); x its left, centre or right.
    static void HText(Canvas &canvas, const std::string &text, float x, float y, const HFont &f, Color colour, Color ink, float alpha,
                      DZ::Anchor anchor, DZ::Align align = DZ::Align::Left, float fitW = 0.f, float scale = 1.f)
    {
        if (text.empty() || alpha <= 0.f) return;
        DZ::DrawText(canvas, text, x, y, StyleOf(f, colour, ink, alpha, scale), anchor, align, fitW);
    }
    // Edge's text (BUILD-SPEC.md section 1): names, levels, HP and PP wght 1000; the buttons' and
    // moves' labels italic 1000; messages, chips and tags 900. StretchX already puts D's px on this
    // grid (x / 4.8 stretched = x / 4.5 - 13.33), so its px are D's: the text is drawn with the stretch off.
    static HFont EdgeFont(float size, Cut cut)
    {
        HFont f = { size, (u16)(cut == Cut::Medium ? 900 : 1000), cut == Cut::Italic, 0.f, 0.f, 0.f };
        if (cut == Cut::Italic && size >= 36.f) { f.rim = size / 16.f; f.drop = size / 14.f; f.spacing = 0.5f; }
        else if (cut == Cut::Bold && size >= 34.f) f.rim = f.drop = 3.f;
        else if (cut == Cut::Bold) { f.rim = size * 0.085f; f.drop = size * 0.08f; }
        else { f.rim = size * 0.08f; f.drop = size * 0.09f; }
        if (cut == Cut::Medium && size <= 16.f) f.spacing = 0.3f;
        return f;
    }
    static float EdgeTextW(const std::string &text, float size, Cut cut) { return HTextW(text, EdgeFont(size, cut)); }
    static void EdgeText(Canvas &canvas, const std::string &text, float x, float midY, float size, Cut cut, Color colour, Color ink,
                         float alpha, Align align, float fitW)
    {
        HFont f = EdgeFont(size, cut);
        if (ink.a == 0) f.rim = f.drop = 0.f;
        float a, b;
        Record::StretchOf(canvas.RecordSlot(), a, b);
        Record::SetStretch(canvas.RecordSlot(), 1.f, 0.f);
        HText(canvas, text, x, midY, f, colour, ink, alpha, DZ::Anchor::Mid,
              align == Align::Center ? DZ::Align::Center : align == Align::Right ? DZ::Align::Right : DZ::Align::Left, fitW);
        Record::SetStretch(canvas.RecordSlot(), a, b);
    }
    static void EdgeGaugeTrack(Canvas &canvas, float x, float y, float w, float h, float inset, float lag, float alpha, float ringWhite)
    {
        float a, b;
        Record::StretchOf(canvas.RecordSlot(), a, b);
        Record::SetStretch(canvas.RecordSlot(), 1.f, 0.f);
        const float iw = w - 2.f * inset, ih = h - 2.f * inset;
        if (ringWhite > 0.f) DZ::Fill(canvas, x - 2.f, y - 2.f, w + 4.f, h + 4.f, 9.f, Fade(Rgb(0xFF, 0xFF, 0xFF, 0x38), alpha * ringWhite));
        DZ::Fill(canvas, x, y, w, h, 7.f, Fade(Rgb(0x0C, 0x10, 0x24), alpha));
        DZ::Fill(canvas, x + inset, y + inset, iw, ih, 4.f, Fade(Rgb(0x2A, 0x2E, 0x44), alpha));
        if (lag > 0.f) DZ::Fill(canvas, x + inset, y + inset, iw * lag, ih, 4.f, Fade(Rgb(0xFF, 0xFF, 0xFF, 0xBF), alpha));
        Record::SetStretch(canvas.RecordSlot(), a, b);
    }
    // A label at `size` shrunk (1 px at a time, to `least`) until it is no wider than `room`.
    static HFont Fit(HFont f, const std::string &text, float room, float least)
    {
        while (f.size > least && HTextW(text, f) > room)
        {
            const float k = (f.size - 1.f) / f.size;
            f.size -= 1.f;
            f.rim *= k;
            f.drop *= k;
        }
        return f;
    }

    static void HIcon(Canvas &canvas, u16 icon, float cx, float cy, float height, float alpha, float sx = 1.f)
    {
        if (icon == 0 || sx <= 0.02f || alpha <= 0.f) return;
        UI::Icons::Lock();
        if (const UI::PokeIcon *p = UI::Icons::Find(icon))
        {
            const float w = height * PokeIconW / PokeIconH * sx;
            UI::DrawPokeIconIn(canvas, *p, Rect{ (s32)std::lround(HX(cx - w / 2)), (s32)std::lround(HY(cy - height / 2)),
                                                 std::max<s32>(1, (s32)std::lround(HL(w))), std::max<s32>(1, (s32)std::lround(HL(height))) }, A8(alpha));
        }
        UI::Icons::Unlock();
    }

    // §1 gauge: track #0C1024 (radius 8) in a 2 px ring rgba(255,255,255,.25); inner inset 4 (radius
    // 5) #2A2E44; the lag bar white .75; the fill stretched (D's thresholds).
    static void HGauge(Canvas &canvas, float x, float y, float w, float h, float frac, float lag, float alpha, float ringWhite = 1.f)
    {
        frac = Clamp01(frac);
        lag = lag < 0.f ? frac : Clamp01(std::max(lag, frac));
        if (ringWhite > 0.f) DZ::Fill(canvas, x - 2.f, y - 2.f, w + 4.f, h + 4.f, 10.f, Fade(Rgb(0xFF, 0xFF, 0xFF, 0x40), alpha * ringWhite));
        DZ::Fill(canvas, x, y, w, h, 8.f, Fade(Rgb(0x0C, 0x10, 0x24), alpha));
        const float ix = x + 4.f, iy = y + 4.f, iw = w - 8.f, ih = h - 8.f;
        DZ::Fill(canvas, ix, iy, iw, ih, 5.f, Fade(Rgb(0x2A, 0x2E, 0x44), alpha));
        if (lag > frac) DZ::Fill(canvas, ix, iy, iw * lag, ih, 5.f, Fade(Rgb(0xFF, 0xFF, 0xFF, 0xBF), alpha));
        if (frac <= 0.f) return;
        const char *first, *second;
        float mix;
        GaugeFills(frac, first, second, mix);
        const float fw = HpFillW(iw, frac);
        HStretched(canvas, first, ix, iy, fw, ih, alpha * (1.f - mix));
        if (mix > 0.f) HStretched(canvas, second, ix, iy, fw, ih, alpha * mix);
    }

    static const HFont ChipFont = { 21.f, 900, false, 0.f, 0.f, 0.f };
    static float HChipW(const std::string &label) { return 7.f + 31.f + 10.f + HTextW(label, ChipFont) + 18.f; }

    // "Y Move info" / "B Back": chip_44 (h3), the face, the label S 21 wght 900.
    static void HChip(Canvas &canvas, float x, float y, T::Button b, const std::string &label, float alpha, bool taps = true)
    {
        if (alpha <= 0.f) return;
        HCaps(canvas, "chip_44", x, y, HChipW(label), 24, 24, alpha);
        if (GetSettings().glyphs == GlyphFamily::ThreeDS || b == T::Button::L || b == T::Button::R)
            HSlice(canvas, FaceSlice(b), x + 7.f, y + 6.5f, alpha);
        else
        {
            HSlice(canvas, "button_blank_31", x + 7.f, y + 6.5f, alpha);
            static const HFont face = { 17.f, 1000, false, 0.f, 0.f, 0.f };
            if (GetSettings().glyphs == GlyphFamily::PlayStation)
                DZ::PadShape(canvas, T::ButtonName(b, GlyphFamily::PlayStation), x + 22.5f, y + 22.f, 31.f / 32.f, alpha);
            else HText(canvas, T::ButtonName(b, GetSettings().glyphs), x + 22.5f, y + 22.f, face, Rgb(0x14, 0x18, 0x2B), NoInk, alpha,
                  DZ::Anchor::Mid, DZ::Align::Center);
        }
        HText(canvas, label, x + 48.f, y + 22.f, ChipFont, White, NoInk, alpha, DZ::Anchor::Mid);
        if (taps && alpha > 0.5f) T::AddPromptHit(HBox(x, y, x + HChipW(label), y + 44.f), b);   // taps
    }

    // The effectiveness tag: pill h 26 (radius 13, padding 0 13) #14182B, inset 2 px rgba(255,255,255,
    // .14); S 16 wght 900 (letter-spacing 0.3); scaled `s` about its right-middle.
    static const HFont TagFont = { 16.f, 900, false, 0.f, 0.f, 0.3f };
    static float HTagW(const std::string &text) { return HTextW(text, TagFont) + 26.f; }
    static void HEffectTag(Canvas &canvas, float right, float top, u8 effect, const MoveLabels &labels, float alpha, float s)
    {
        if (effect > 4 || alpha <= 0.f) return;
        static const Color colours[5] = { Rgb(0x9A, 0xA4, 0xB4), Rgb(0xFF, 0xFF, 0xFF), Rgb(0xFF, 0xD8, 0x4A), Rgb(0xB8, 0xB4, 0xFF), Rgb(0xC9, 0xD3, 0xEE) };
        const std::string &text = effect == 4 ? labels.noZ : labels.effect[effect];
        const float w = HTagW(text) * s, h = 26.f * s, x = right - w, y = top + 13.f - h / 2.f;
        DZ::Fill(canvas, x, y, w, h, h / 2.f, Fade(Rgb(0x14, 0x18, 0x2B), alpha));
        DZ::Inset(canvas, x, y, w, h, h / 2.f, Fade(Rgb(0xFF, 0xFF, 0xFF, 0x24), alpha), 2.f * s);
        HText(canvas, text, x + w / 2.f, top + 13.f, TagFont, colours[effect], NoInk, alpha, DZ::Anchor::Mid, DZ::Align::Center, 0.f, s);
    }

    // --- The dial: glow, the white ring, the marks at a detent (crossfading between two), the X ---

    struct HcDial
    {
        float cx = 1640.f, cy = 772.f, scale = 1.f, alpha = 1.f;
        int from = -1, to = 0;      // detents in degrees (from < 0: none)
        float p = 1.f;              // from -> to
    };

    static void Dial(Canvas &canvas, const HcDial &d)
    {
        if (d.alpha <= 0.f) return;
        const float x = d.cx - 256.f, y = d.cy - 256.f;
        HSlice(canvas, "hc_ring_glow_512", x, y, d.alpha, d.scale);
        HSlice(canvas, "hc_ring_base_512", x, y, d.alpha, d.scale);
        char a[32], b[32];
        std::snprintf(b, sizeof(b), "hc_ring_marks_a%03d", d.to);
        const bool fade = d.from >= 0 && d.from != d.to && d.p < 1.f;
        if (fade)
        {
            std::snprintf(a, sizeof(a), "hc_ring_marks_a%03d", d.from);
            HSlice(canvas, a, x, y, d.alpha * (1.f - Clamp01(d.p)), d.scale);
        }
        HSlice(canvas, b, x, y, d.alpha * (fade ? Clamp01(d.p) : 1.f), d.scale);
        HSlice(canvas, "hc_ring_x_512", x, y, d.alpha, d.scale);
    }

    static float CursorP(const Clock &c) { return c.reduced ? 1.f : K(c.cursor, 0.f, 0.14f, OutCubic); }

    // --- Command select ---

    // BattleCommand order: Fight, Bag, Pokémon, Run. `order`: the entrance's i (1 POKéMON, 2 BAG, 3 RUN).
    struct HcCmd { const char *slice, *sel; float cx, cy, w, size; int detent, order; };
    static const HcCmd HcCmds[4] = {
        { "hc_hex_fight_300",   "hc_hex_fight_300_sel",   1640.f,  772.f,   300.f, 58.f, 0,   0 },
        { "hc_hex_bag_184",     "hc_hex_bag_184_sel",     1444.5f, 884.9f, 184.f, 32.f, 240, 2 },
        { "hc_hex_pokemon_184", "hc_hex_pokemon_184_sel", 1444.5f, 659.2f, 184.f, 24.f, 300, 1 },
        { "hc_hex_run_184",     "hc_hex_run_184_sel",     1640.f,  997.7f, 184.f, 32.f, 180, 3 },
    };

    // A flat-top hex of width w about (cx, cy).
    static bool InHex(float x, float y, float cx, float cy, float w)
    {
        const float dx = std::fabs(x - cx), dy = std::fabs(y - cy), hh = w * 0.433f;
        return dy <= hh && dx <= w * 0.5f - dy * (w * 0.25f) / hh;
    }

    // §1 labels: italic, wght 1000, letter-spacing 0.4, white; outline S / 15 and drop S / 13 in the
    // hex's ink; the box centred on (cx, cy); shrunk past 0.78 of the hex's width.
    static void HexLabel(Canvas &canvas, const std::string &label, float cx, float cy, float w, float size, Color ink, float alpha,
                         float scale)
    {
        if (alpha <= 0.f || label.empty()) return;
        const HFont f = Fit(HFont{ size, 1000, true, size / 15.f, size / 13.f, 0.4f }, label, 0.78f * w, 14.f);
        HText(canvas, label, cx, cy, f, White, ink, alpha, DZ::Anchor::Mid, DZ::Align::Center, 0.f, scale);
    }

    // The dial and FIGHT as the move page takes them over: `toMoves` 0 (command select) .. 1 (FIGHT
    // the dial's core at (1680, 772), the dial at 0.85).
    static void FightHex(Canvas &canvas, const std::string &label, float toMoves, float sel, float press, float alpha, float fightIn,
                         bool reduced)
    {
        if (alpha <= 0.f) return;
        const HcCmd &m = HcCmds[0];
        const float cx = 1640.f + 40.f * toMoves, cy = m.cy;
        const float s = (reduced ? 1.f : 0.3f + 0.7f * fightIn) * (1.f + 0.07f * sel * (1.f - toMoves)) * (1.f - 0.06f * press)
                        * (1.f - 0.5f * toMoves);
        SliceCentred(canvas, m.slice, cx, cy, alpha, s);
        const float sa = sel * (1.f - toMoves);
        if (sa > 0.f) SliceCentred(canvas, m.sel, cx, cy, alpha * sa, s);
        if (toMoves > 0.f) SliceCentred(canvas, "hc_hex_fight_300_core", cx, cy, alpha * Clamp01(toMoves), s);
        if (press > 0.f) SliceCentred(canvas, "hc_hex_fight_flash_300", cx, cy, alpha * 0.55f * press, s);
        HexLabel(canvas, label, cx, cy, m.w, m.size, Cmds[0].ink, alpha * (1.f - Clamp01(toMoves)), s);
    }

    static HcDial CommandDial(float toMoves, float dialIn, float alpha, int from, int to, float p, bool reduced)
    {
        HcDial d;
        d.cx = 1640.f + 40.f * toMoves;
        d.scale = (reduced ? 1.f : 0.6f + 0.4f * dialIn) * (1.f - 0.15f * toMoves);
        d.alpha = alpha;
        d.from = from;
        d.to = to;
        d.p = p;
        return d;
    }

    static void CommandsHoney(Canvas &canvas, const CommandLabels &labels, int cursor, const Clock &c, bool leaving)
    {
        DZ::Begin(canvas);
        const float press = c.press >= 0.f ? Envelope(c.press) : 0.f;
        const bool fight = c.press >= 0.f && cursor == 0;
        const float t = c.shown;
        const float out = c.press >= 0.f || leaving ? K(c.press, 0.10f, 0.3f, InCubic) : 0.f;
        const float toMoves = fight ? K(c.press, 0.15f, 0.45f, c.reduced ? Linear : InOutCubic) : 0.f;
        // The marks: the cursor's detent (crossfading from the last), or on to the moves' a270.
        int from = c.from >= 0 && c.from < 4 ? HcCmds[c.from].detent : -1, to = HcCmds[cursor & 3].detent;
        float markP = CursorP(c);
        if (toMoves > 0.f) { from = HcCmds[0].detent; to = 270; markP = toMoves; }
        // The dial in: scale 0.6 -> 1 over 0.6 s outQuint (opacity with it).
        const float dialIn = c.reduced ? 1.f : K(t, 0.f, 0.6f, OutQuint);
        const float dialAlpha = (c.reduced ? K(t, 0.f, 0.3f, OutCubic) : dialIn) * (fight ? 1.f : 1.f - out);
        Dial(canvas, CommandDial(toMoves, dialIn, dialAlpha, from, to, markP, c.reduced));
        // Small hexes (RUN, BAG, POKéMON) slide out from the dial's centre to their places, 0.3 -> 1;
        // out: back to the centre, x 0.3, fading.
        static const int order[3] = { 3, 1, 2 };
        for (int k = 0; k < 3; k++)
        {
            const int i = order[k];
            const HcCmd &m = HcCmds[i];
            const float delay = 0.22f + 0.05f * m.order;
            const float p = c.reduced ? 1.f : K(t, delay, 0.5f, OutBackSoftFn);
            const float lin = c.reduced ? K(t, delay, 0.3f, OutCubic) : K(t, delay, 0.5f, Linear);
            const float alpha = std::min(1.f, 3.f * lin) * (1.f - out) * (labels.off[i] ? OffAlpha : 1.f);
            if (alpha <= 0.f) continue;
            const float sel = SelWeight(c, i, cursor);
            const float travel = c.reduced ? 1.f : p * (1.f - out);
            const float cx = 1640.f + (m.cx - 1640.f) * travel, cy = 772.f + (m.cy - 772.f) * travel;
            const float s = (c.reduced ? 1.f : (0.3f + 0.7f * p) * (1.f - 0.7f * out)) * (1.f + 0.07f * sel)
                            * (i == cursor ? 1.f - 0.06f * press : 1.f);
            SliceCentred(canvas, m.slice, cx, cy, alpha, s);
            if (sel > 0.f) SliceCentred(canvas, m.sel, cx, cy, alpha * sel, s);
            HexLabel(canvas, labels.label[i], cx, cy + 2.f * s, m.w, m.size, Cmds[i].ink, alpha, s);
        }
        // FIGHT on top: 0.3 -> 1 about its centre.
        const float fp = c.reduced ? 1.f : K(t, 0.10f, 0.5f, OutBackSoftFn);
        const float flin = c.reduced ? K(t, 0.10f, 0.3f, OutCubic) : K(t, 0.10f, 0.5f, Linear);
        FightHex(canvas, labels.label[0], toMoves, SelWeight(c, 0, cursor), cursor == 0 ? press : 0.f,
                 std::min(1.f, 3.f * flin) * (fight ? 1.f : 1.f - out), fp, c.reduced);
    }

    // --- Move select ---

    static constexpr float HcBarX[4] = { 968.1f, 944.3f, 958.3f, 1018.8f }, HcBarY[4] = { 622.f, 718.f, 814.f, 910.f };
    static constexpr float HcBarW = 486.f, HcBarH = 84.f;

    static void BarContent(Canvas &canvas, const MovePlate &m, const MoveLabels &labels, float x, float y, float s, float alpha)
    {
        const u8 type = m.type < 18 ? m.type : 0;
        const Color ink = Darken(SD::TypeColor(type), 0.62f);
        const float px = x + HcBarW, py = y + HcBarH * 0.5f;   // the pivot: the bar's right-middle
        const auto X = [&](float v) { return px + (x + v - px) * s; };
        const auto Y = [&](float v) { return py + (y + v - py) * s; };
        char pill[40], blank[48];
        std::snprintf(pill, sizeof(pill), "hc_typepill_%s_23", TypeSlug[type]);
        std::snprintf(blank, sizeof(blank), "hc_typepill_%s_23_blank", TypeSlug[type]);
        float live = 0.f;
        if (!LiveTypePill(canvas, type, pill, blank, x + 39.9f, y + 10.1f, alpha, s, px, py, live))
            SliceAbout(canvas, pill, x + 39.9f, y + 10.1f, alpha, s, px, py);
        static const char *const cats[3] = { "hc_cat_stat_34", "hc_cat_phys_34", "hc_cat_spec_34" };
        if (m.category <= 2) SliceAbout(canvas, cats[m.category], x + 440.f, y + 29.8f, alpha, s, px, py);
        // PP: "PP" S 15 (letter-spacing 1, margin-right 5), then "56/56" S 26 wght 1000; outline 2.2 / 2
        // in the darkened type colour; right edge 426.8, top 11.8, on one baseline.
        static const HFont ppNum = { 26.f, 1000, false, 2.2f, 2.f, 0.f }, ppLabel = { 15.f, 1000, false, 2.2f, 2.f, 1.f };
        const std::string pp = std::to_string(m.pp) + "/" + std::to_string(m.maxPp);
        const float numW = HTextW(pp, ppNum);
        const float base = 11.8f + 0.829f * 26.f;   // the numbers' baseline (bar px)
        const bool noPp = NoPp(m), z = m.z == 1 && !noPp;
        const u8 effect = noPp ? (u8)0xFF : m.z == 2 ? (u8)4 : m.effect;
        if (!z)
        {
            const Color ppColour = noPp ? NoPpNumbers : White;
            HText(canvas, pp, X(426.8f), Y(base), ppNum, noPp ? NoPpNumbers : PpColor(m), ink, alpha, DZ::Anchor::Baseline, DZ::Align::Right, 0.f, s);
            HText(canvas, PpWord(), X(426.8f - numW - 5.f), Y(base), ppLabel, ppColour, ink, alpha, DZ::Anchor::Baseline, DZ::Align::Right, 0.f, s);
        }
        // The effectiveness tag (right edge 426.8, top 47.9) and the name (S 35 italic) left of it.
        float tagW = 0.f;
        if (effect <= 4)
        {
            // A Z-Move has no PP: the tag goes there (top 9), and its long name gets the whole line.
            tagW = z ? 0.f : HTagW(effect == 4 ? labels.noZ : labels.effect[effect]);
            HEffectTag(canvas, X(426.8f), Y(z ? 9.f : 47.9f), effect, labels, alpha, s);
        }
        const float room = z ? 382.f : 426.8f - (tagW > 0.f ? tagW + 12.f : 0.f) - 37.9f;
        const HFont name = Fit(HFont{ 35.f, 1000, true, 2.5f, 3.f, 0.f }, m.name, room, z ? 18.f : 20.f);
        HText(canvas, m.name, X(37.9f), Y(41.2f), name, noPp ? NoPpName : White, ink, alpha, DZ::Anchor::Top, DZ::Align::Left, 0.f, s);
    }

    // A bar riding the ring: in from the dial's centre (scale 0.5 -> 1 about its right-middle), the
    // cursor's 22 px lean and `_sel`, the press's 6 px and flash, out +60 px at 0.8.
    struct HcBar { float x, y, s, alpha, sel, flash; };
    static HcBar BarAt(float restX, float y, float inP, float inLin, float out, float sel, float chosen, bool reduced, float fromX)
    {
        HcBar b;
        const float rest = restX - 22.f * sel + 6.f * chosen;
        b.x = reduced ? rest : fromX + (rest - fromX) * inP + 60.f * out;
        b.y = y;
        b.s = reduced ? 1.f : (0.5f + 0.5f * inP) * (1.f - 0.2f * out);
        b.alpha = std::min(1.f, 3.f * inLin) * (1.f - out);
        b.sel = sel;
        b.flash = chosen;
        return b;
    }

    static void DrawBar(Canvas &canvas, const char *plain, const char *selName, const HcBar &b)
    {
        const float px = b.x + HcBarW, py = b.y + HcBarH * 0.5f;
        SliceAbout(canvas, plain, b.x, b.y, b.alpha, b.s, px, py);
        if (b.sel > 0.f) SliceAbout(canvas, selName, b.x, b.y, b.alpha * b.sel, b.s, px, py);
        if (b.flash > 0.f) SliceAbout(canvas, "hc_bar_flash_486x84", b.x, b.y, b.alpha * 0.5f * b.flash, b.s, px, py);
    }

    // The power button in the dial's middle, scaled about its centre (1680, 772.5).
    static void PowerHoney(Canvas &canvas, const PowerButton &b, float alpha, float s)
    {
        if (b.kind == 0 || b.kind > 3 || alpha <= 0.f) return;
        const float cx = 1573.f + 107.f, cy = 680.f + 92.5f, on = b.On();
        const auto X = [&](float v) { return cx + (v - 107.f) * s; };
        const auto Y = [&](float v) { return cy + (v - 92.5f) * s; };
        const auto part = [&](const char *name, float x, float y, float a) { SliceAbout(canvas, name, 1573.f + x, 680.f + y, a, s, cx, cy); };
        char off[40], lit[40];
        std::snprintf(off, sizeof(off), "hc_power_icon_%s_off_58", PowerSlug[b.kind]);
        std::snprintf(lit, sizeof(lit), "hc_power_icon_%s_on_58", PowerSlug[b.kind]);
        if (on < 1.f) { part("hc_power_off_214", 0.f, 0.f, alpha); part(off, 78.f, 30.f, alpha * (1.f - on)); }
        if (on > 0.f) { part("hc_power_on_214_sel", 0.f, 0.f, alpha * on); part(lit, 78.f, 30.f, alpha * on); }
        // The label on two lines when it has two words, S 27, line height .98, about y 126.
        std::string lines[2] = { b.label, std::string() };
        const size_t gap = b.label.find(' ');
        if (gap != std::string::npos) { lines[0] = b.label.substr(0, gap); lines[1] = b.label.substr(gap + 1); }
        const int n = lines[1].empty() ? 1 : 2;
        HFont f = { 27.f, 1000, true, 2.6f, 3.f, 0.f };
        for (int i = 0; i < n; i++) f = Fit(f, lines[i], 150.f, 16.f);
        HFont flat = f;
        flat.rim = flat.drop = 0.f;
        for (int i = 0; i < n; i++)
        {
            const float y = Y(126.f + ((float)i - (n - 1) * 0.5f) * f.size * 0.98f);
            if (on < 1.f) HText(canvas, lines[i], X(107.f), y, f, White, Navy, alpha * (1.f - on), DZ::Anchor::Mid, DZ::Align::Center, 0.f, s);
            if (on > 0.f) HText(canvas, lines[i], X(107.f), y, flat, OnGold, NoInk, alpha * on, DZ::Anchor::Mid, DZ::Align::Center, 0.f, s);
        }
        part("button_R_40", 143.f, -12.f, alpha);
    }

    static void MovesHoney(Canvas &canvas, const MovePlate *moves, int count, const MoveLabels &labels, int cursor, const Clock &c,
                           float fightPress, const PowerButton &power)
    {
        DZ::Begin(canvas);
        const float press = c.press >= 0.f ? Envelope(c.press) : 0.f;
        // No FIGHT press seen (back from target select, the second Pokémon): the dial is already there.
        const float tb = fightPress >= 0.f ? fightPress : c.shown + 0.33f;
        const float toMoves = fightPress >= 0.f ? K(fightPress, 0.15f, 0.45f, c.reduced ? Linear : InOutCubic) : 1.f;
        const float dialOut = c.press >= 0.f ? K(c.press, 0.20f, 0.35f, InCubic) : 0.f;
        Dial(canvas, CommandDial(toMoves, 1.f, 1.f - dialOut, 0, 270, toMoves, c.reduced));
        // The power button takes the core's place in the dial's middle: in 0.30 s after FIGHT, 0.35 s.
        const float pp = power.kind != 0 ? K(tb, 0.30f, 0.35f, OutCubic) : 0.f, pa = std::min(1.f, 2.f * pp);
        FightHex(canvas, toMoves < 1.f ? CommandTr().label[0] : std::string(), toMoves, 1.f,
                 fightPress >= 0.f ? Envelope(fightPress) : 0.f, (1.f - dialOut) * (1.f - pa), 1.f, c.reduced);
        PowerHoney(canvas, power, pa * (1.f - (c.press >= 0.f ? K(c.press, 0.f, 0.2f, Linear) : 0.f)), c.reduced ? 1.f : 0.4f + 0.6f * pp);
        for (int i = 0; i < count && i < 4; i++)
        {
            const MovePlate &m = moves[i];
            const u8 type = m.type < 18 ? m.type : 0;
            const float at = 0.33f + 0.05f * i;
            const float out = c.press >= 0.f ? K(c.press, 0.15f + (i == cursor ? 0.08f : 0.f), 0.3f, InCubic) : 0.f;
            const HcBar b = BarAt(HcBarX[i], HcBarY[i], K(tb, at, 0.5f, OutBackSoftFn),
                                  c.reduced ? K(tb, at, 0.3f, OutCubic) : K(tb, at, 0.5f, Linear), out, SelWeight(c, i, cursor),
                                  i == cursor ? press : 0.f, c.reduced, 1680.f - 243.f);
            if (b.alpha <= 0.f) continue;
            char plain[40], selName[48];
            const char *dead = NoPp(m) ? "_nopp" : "";
            std::snprintf(plain, sizeof(plain), "hc_bar_%s_486x84%s", TypeSlug[type], dead);
            std::snprintf(selName, sizeof(selName), "hc_bar_%s_486x84%s_sel", TypeSlug[type], dead);
            DrawBar(canvas, plain, selName, b);
            if (m.z != 0 && dead[0] == 0)
                SliceAbout(canvas, m.z == 1 ? "hc_bar_zrim_486x84" : "hc_bar_veil_486x84", b.x, b.y, b.alpha * power.On(), b.s, b.x + HcBarW, b.y + HcBarH * 0.5f);
            BarContent(canvas, m, labels, b.x, b.y, b.s, b.alpha);
        }
        // Hints: "Move info" at (1310, 556) (the mockup's Y; this menu opens the card with L), "B Back"
        // at (1730, 968), in 0.65 s after FIGHT from +20 px, out over 0.2 s.
        const float hp = K(tb, 0.65f, 0.3f, OutCubic);
        const float hout = c.press >= 0.f ? K(c.press, 0.f, 0.2f, Linear) : 0.f;
        const float ha = hp * (1.f - hout), hdx = c.reduced ? 0.f : (1.f - hp) * 20.f;
        const float card = Clamp01(labels.card);
        // Raised (a Battle Royal), B would lie on the game's medal: it goes beside L, left of the dial.
        const float il = HChipW(labels.info), ix = labels.raised ? std::min(1226.f, 1566.f - 14.f - HChipW(labels.back) - il) : 1310.f;
        const bool still = card <= 0.f || card >= 1.f;     // no taps while the card slides, as in Edge
        HChip(canvas, ix + hdx, 556.f, T::Button::L, labels.info, ha * (1.f - card), still);
        HChip(canvas, (labels.raised ? ix + il + 14.f : std::min(1730.f, 1880.f - HChipW(labels.back))) + hdx, labels.raised ? 556.f : 968.f, T::Button::B,
              labels.back, ha * (1.f - card), still);
        if (card <= 0.f) return;
        const float cx = 1566.f - HChipW(labels.close), nx = cx - 14.f - HChipW(labels.next);
        HChip(canvas, cx, 556.f, T::Button::L, labels.close, ha * card, still);
        HCaps(canvas, "chip_44", nx, 556.f, HChipW(labels.next), 24, 24, ha * card);
        HSlice(canvas, "button_updown_32", nx + 6.5f, 562.f, ha * card);
        HText(canvas, labels.next, nx + 48.f, 578.f, ChipFont, White, NoInk, ha * card, DZ::Anchor::Mid);
    }

    // --- The marks beside a plate (battle-additions BUILD-SPEC.md, Part 1), the same in both looks ---

    static const struct { const char *slice, *text; Color ring, ink; } StatusMarks[6] = {
        { nullptr, "", Rgb(0, 0, 0, 0), Rgb(0, 0, 0, 0) },
        { "mark_par_40", "PAR", Rgb(0xD8, 0xA8, 0x00), Rgb(0x56, 0x43, 0x00) },
        { "mark_slp_40", "SLP", Rgb(0x7A, 0x7F, 0x99), Rgb(0x31, 0x33, 0x3D) },
        { "mark_frz_40", "FRZ", Rgb(0x3F, 0xB8, 0xD8), Rgb(0x19, 0x4A, 0x56) },
        { "mark_brn_40", "BRN", Rgb(0xE8, 0x60, 0x3A), Rgb(0x5D, 0x26, 0x17) },
        { "mark_psn_40", "PSN", Rgb(0xA0, 0x40, 0xC8), Rgb(0x40, 0x1A, 0x50) } };
    static const HFont StatusFont = { 27.f, 1000, false, 1.8f, 0.f, 0.5f }, MarkFont = { 18.f, 1000, false, 0.f, 0.f, 0.5f };
    static u8 StatusOf(const HpPlate &p) { return p.status < 6 ? p.status : 0; }
    // The marks' words in the player's language (as Party and Summary write them); Acc and Eva have no translation yet.
    static std::string StatusWord(u8 s)
    {
        switch (s)
        {
        case 1:  return TR("mon.status.par", "PAR", "Status pill: paralysis, as the game abbreviates it. Max 4");
        case 2:  return TR("mon.status.slp", "SLP", "Status pill: asleep, as the game abbreviates it. Max 4");
        case 3:  return TR("mon.status.frz", "FRZ", "Status pill: frozen, as the game abbreviates it. Max 4");
        case 4:  return TR("mon.status.brn", "BRN", "Status pill: burned, as the game abbreviates it. Max 4");
        case 5:  return TR("mon.status.psn", "PSN", "Status pill: poisoned, as the game abbreviates it. Max 4");
        default: return std::string();
        }
    }
    static std::string StageWord(int i)
    {
        switch (i)
        {
        case 0:  return TR("mon.short.atk", "Atk", "Stat on the hexagon/tile, abbreviated. Max 4");
        case 1:  return TR("mon.short.def", "Def", "Stat on the hexagon/tile, abbreviated. Max 4");
        case 2:  return TR("mon.short.spa", "SpA", "Stat on the hexagon/tile, abbreviated. Max 4");
        case 3:  return TR("mon.short.spd", "SpD", "Stat on the hexagon/tile, abbreviated. Max 4");
        case 4:  return TR("mon.short.spe", "Spe", "Stat on the hexagon/tile, abbreviated. Max 4");
        case 5:  return "Acc";
        default: return "Eva";
        }
    }
    // A pill's letters: the look's, or smaller when a translation was shrunk to the English word's width.
    static HFont TrayFont(const TrayPill &q)
    {
        HFont f = q.h == 40.f ? StatusFont : MarkFont;
        if (q.size > 0.f && q.size < f.size)
        {
            const float k = q.size / f.size;
            f.size = q.size;
            f.rim *= k;
            f.drop *= k;
        }
        return f;
    }

    bool SameMarks(const HpPlate &a, const HpPlate &b)
    {
        return StatusOf(a) == StatusOf(b) && a.pokerus == b.pokerus && a.hiddenAbility == b.hiddenAbility
               && std::equal(a.stages, a.stages + 7, b.stages);
    }

    int PlateTray(const HpPlate &p, Look look, bool foe, int row, bool rail, TrayPill out[TrayMax])
    {
        const TrayAt &at = TrayPlaces[look == Look::E ? 1 : 0][foe ? 1 : 0][row < 0 ? 0 : 1 + (row & 1)];
        int n = 0;
        float bottom = 0.f;     // the rows so far, from 0
        const auto place = [&](int from, float h, float y)
        {
            // Row 1 runs outwards from the plate (status nearest); the stats always left to right.
            float w = 0.f;
            for (int i = from; i < n; i++) w += out[i].w + (i > from ? 8.f : 0.f);
            const bool outwards = foe && from == 0 && out[0].key < 40;
            float x = !foe ? at.edge : outwards ? at.edge : at.edge - w;
            for (int i = from; i < n; i++)
            {
                if (outwards) x -= out[i].w;
                out[i].x = x;
                out[i].y = y + (h - out[i].h) * 0.5f;
                x += outwards ? -8.f : out[i].w + 8.f;
            }
        };
        // `text` in the player's language takes no more room than the English: a longer word's letters shrink (Fit).
        const auto add = [&](u16 key, const char *slice, const std::string &text, const std::string &english, float h)
        {
            TrayPill &q = out[n++];
            q.key = key;
            q.slice = slice;
            q.text = text;
            q.h = h;
            const HFont base = h == 40.f ? StatusFont : MarkFont;
            const HFont f = text == english ? base : Fit(base, text, HTextW(english, base), h == 40.f ? 20.f : 14.f);
            q.size = f.size < base.size ? f.size : 0.f;
            q.w = h == 40.f ? 40.f + HTextW(text, f) + 14.f : HTextW(text, f) + 22.f;
        };
        if (const u8 s = StatusOf(p)) add((u16)(10 + s), StatusMarks[s].slice, StatusWord(s), StatusMarks[s].text, 40.f);
        if (p.pokerus) add(20, "mark_pkrs_28", "PKRS", "PKRS", 28.f);
        if (p.hiddenAbility) add(21, "mark_ha_28", TR("mon.ha", "HA", "Pill beside a hidden ability, abbreviated. Max 3"), "HA", 28.f);
        if (n > 0)
        {
            const float h = StatusOf(p) ? 40.f : 28.f;
            place(0, h, 0.f);
            bottom = h;
        }
        static const char *const stat[7] = { "Atk", "Def", "SpA", "SpD", "Spe", "Acc", "Eva" };   // the English: a translation's room
        int changed = 0, shown = 0;
        for (int i = 0; i < 7; i++) changed += p.stages[i] != 0;
        const int perRow = row < 0 ? 4 : 3, most = row >= 0 && changed > 6 ? 5 : 7;
        int from = n;
        const auto endRow = [&]
        {
            if (n == from) return;
            const float y = bottom > 0.f ? bottom + 6.f : 0.f;
            place(from, 26.f, y);
            bottom = y + 26.f;
            from = n;
        };
        for (int i = 0; i < 7; i++)
        {
            const int v = p.stages[i];
            if (v == 0) continue;
            if (shown == most) { add(40, "mark_more_26", "\xE2\x80\xA2\xE2\x80\xA2\xE2\x80\xA2", "\xE2\x80\xA2\xE2\x80\xA2\xE2\x80\xA2", 26.f); break; }
            // Stat, a thin space, the sign (an en dash: the game's font has no U+2212), the number.
            const std::string value = std::string("\xE2\x80\x89") + (v > 0 ? "+" : "\xE2\x80\x93") + std::to_string(v > 0 ? v : -v);
            add((u16)(100 + i * 16 + v + 6), v > 0 ? "mark_up_26" : "mark_down_26", StageWord(i) + value, std::string(stat[i]) + value, 26.f);
            if (++shown % perRow == 0) endRow();
        }
        endRow();
        const bool under = foe && look == Look::E && rail && row != 0;
        const float top = under ? (row < 0 ? HcRailTrayTopSingles : HcRailTrayTop) : at.mid - bottom * 0.5f;
        for (int i = 0; i < n; i++) out[i].y += top;
        return n;
    }

    float TrayLeft(const HpPlate &p, Look look, bool foe, int row, bool rail)
    {
        TrayPill pills[TrayMax];
        const int n = PlateTray(p, look, foe, row, rail, pills);
        float left = 1920.f;
        for (int i = 0; i < n; i++) left = std::min(left, pills[i].x);
        return left;
    }

    static void DrawPill(Canvas &canvas, const TrayPill &q, float x, float y, float alpha)
    {
        if (alpha <= 0.f) return;
        const float cap = q.h * 0.5f;
        if (q.h == 40.f)
        {
            SliceH3(canvas, q.slice, x, y, q.w, 41.f, 20.f, alpha);
            const u8 s = (u8)(q.key - 10);
            HText(canvas, q.text, x + 40.f, y + 20.f, TrayFont(q), White, StatusMarks[s < 6 ? s : 0].ink, alpha, DZ::Anchor::Mid);
            return;
        }
        SliceH3(canvas, q.slice, x, y, q.w, cap, cap, alpha);
        HText(canvas, q.text, x + q.w * 0.5f, y + q.h * 0.5f, TrayFont(q), q.key == 21 ? Rgb(0x3A, 0x24, 0x00) : White, NoInk, alpha,
              DZ::Anchor::Mid, DZ::Align::Center);
    }

    // The marks' px are the design grid's in both looks: Edge draws them with its stretch off (EdgeText).
    struct Unstretched
    {
        int slot;
        float a, b;
        explicit Unstretched(Canvas &canvas) : slot(canvas.RecordSlot())
        {
            Record::StretchOf(slot, a, b);
            Record::SetStretch(slot, 1.f, 0.f);
        }
        ~Unstretched() { Record::SetStretch(slot, a, b); }
    };

    // The type pills' pictures (typepill_<type>_21 / _22, hc_typepill_<type>_23) carry the English word. When the game's name for
    // the type is another (a game in another language), `blank`, the plain pill, is drawn at (x, y) with that name as Party and
    // Summary write it (PlateKit's TypePill: 0.62 of the height, outlined in the type colour darkened 0.55), its letters shrunk so
    // the pill stays inside `art`'s slot, where the English was. Scaled by `s` about (px, py), as SliceAbout. True when it drew;
    // `w` the pill's width. False (nothing drawn): the picture says the name.
    static bool LiveTypePill(Canvas &canvas, u8 type, const char *art, const char *blank, float x, float y, float alpha, float s, float px,
                             float py, float &w)
    {
        const u8 t = type < 18 ? type : 0;
        const std::string label = Plate::TypeLabel(t);
        if (label == T::Upper(TypeSlug[t])) return false;
        const Slices::Info *a = Slices::Find(art), *b = Slices::Find(blank);
        if (a == nullptr || b == nullptr) return false;
        const float h = (float)b->shapeH, inset = h < 25.f ? 17.f : 20.f;
        HFont f = Fit(HFont{ h * 0.62f, 1000, false, 1.6f, 0.f, 0.8f }, label, (float)a->shapeW - 1.1f * h, 10.f);
        f.rim = 1.6f;       // the outline keeps its width (PlateKit's Fit)
        w = std::max(2.f * inset, HTextW(label, f) + 1.1f * h);
        if (alpha <= 0.f) return true;
        const Unstretched flat(canvas);
        const auto X = [&](float v) { return px + (v - px) * s; };
        const auto Y = [&](float v) { return py + (v - py) * s; };
        // As HCaps: the caps 1:1, the middle stretched, all scaled by `s`.
        const s32 capL = (s32)std::lround(inset - b->ox), capR = (s32)std::lround(inset + (b->pngW - b->shapeW + b->ox));
        const s32 mid = b->pngW - capL - capR;
        const float bx = x + b->ox, by = y + b->oy, pw = w + (b->pngW - b->shapeW);
        const u8 a8 = A8(alpha);
        if (mid > 0)
        {
            canvas.DrawSlice(blank, HX(X(bx)), HY(Y(by)), HL(capL * s), HL(b->pngH * s), Rect{ 0, 0, capL, b->pngH }, a8);
            canvas.DrawSlice(blank, HX(X(bx + capL)), HY(Y(by)), HL((pw - capL - capR) * s), HL(b->pngH * s), Rect{ capL, 0, mid, b->pngH }, a8);
            canvas.DrawSlice(blank, HX(X(bx + pw - capR)), HY(Y(by)), HL(capR * s), HL(b->pngH * s), Rect{ b->pngW - capR, 0, capR, b->pngH }, a8);
        }
        HText(canvas, label, X(x + w * 0.5f), Y(y + h * 0.5f), f, White, Plate::TypeInk(t, 0.55f), alpha, DZ::Anchor::Mid, DZ::Align::Center,
              0.f, s);
        return true;
    }

    static void Tray(Canvas &canvas, const HpPlate &p, Look look, bool foe, int row, bool rail, float dx, float dy, float alpha,
                     const TrayMotion &marks)
    {
        if (alpha <= 0.f || !Slices::On(canvas)) return;
        TrayPill now[TrayMax], was[TrayMax];
        const int n = PlateTray(p, look, foe, row, rail, now);
        const int k = marks.was != nullptr && marks.t < TrayMotionTime ? PlateTray(*marks.was, look, foe, row, rail, was) : -1;
        if (n == 0 && k <= 0) return;
        DZ::Begin(canvas);
        const Unstretched flat(canvas);
        const auto in = [](const TrayPill *list, int count, u16 key) -> const TrayPill *
        {
            for (int i = 0; i < count; i++) if (list[i].key == key) return &list[i];
            return nullptr;
        };
        bool gone = false;
        for (int i = 0; i < k; i++)
            if (in(now, n, was[i].key) == nullptr)
            {
                gone = true;
                DrawPill(canvas, was[i], was[i].x + dx, was[i].y + dy, alpha * (1.f - K(marks.t, 0.f, 0.1f, OutCubic)));
            }
        const float move = marks.reduced ? 1.f : K(marks.t, gone ? 0.1f : 0.f, 0.12f, OutCubic);
        for (int i = 0; i < n; i++)
        {
            const TrayPill *old = k >= 0 ? in(was, k, now[i].key) : &now[i];
            if (old == nullptr)
                DrawPill(canvas, now[i], now[i].x + dx, now[i].y + dy, alpha * K(marks.t, 0.f, 0.15f, OutCubic));
            else
                DrawPill(canvas, now[i], old->x + (now[i].x - old->x) * move + dx, old->y + (now[i].y - old->y) * move + dy, alpha);
        }
    }

    // A status colours the HP bar's edge: 4 px in its pill's colour instead of the 2 px light ring.
    // Returns how much of the light ring is left.
    static float StatusRing(Canvas &canvas, const HpPlate &p, float x, float y, float w, float h, float radius, float alpha,
                            const TrayMotion &marks)
    {
        if (!Slices::On(canvas)) return 1.f;
        const u8 now = StatusOf(p);
        const bool moving = marks.was != nullptr && marks.t < 0.15f && StatusOf(*marks.was) != now;
        const u8 was = moving ? StatusOf(*marks.was) : now;
        if (now == 0 && was == 0) return 1.f;
        const float in = moving ? marks.t / 0.15f : 1.f;
        const Unstretched flat(canvas);
        const auto ring = [&](u8 s, float a)
        {
            if (s != 0 && a > 0.f) DZ::Fill(canvas, x - 4.f, y - 4.f, w + 8.f, h + 8.f, radius + 4.f, Fade(StatusMarks[s].ring, alpha * a));
        };
        if (moving) ring(was, 1.f - in);
        ring(now, in);
        return now != 0 && was != 0 ? 0.f : now != 0 ? 1.f - in : in;
    }

    // A mark in Edge's name row, on the design grid like the text beside it.
    static void EdgeMark(Canvas &canvas, const char *slice, float x, float y, float alpha)
    {
        const Unstretched flat(canvas);
        HSlice(canvas, slice, x, y, alpha);
    }

    // Edge's doubles: "128" S 30 + "/714" S 20 on one baseline, ending at `right`.
    static void EdgeNumbers(Canvas &canvas, const HpPlate &p, float right, float top, float alpha)
    {
        static const HFont curF = { 30.f, 1000, false, 2.6f, 3.f, 0.f }, maxF = { 20.f, 1000, false, 2.6f, 3.f, 0.f };
        const std::string cur = std::to_string(p.hp), max = "/" + std::to_string(p.maxHp);
        const float base = top + 0.829f * 30.f;
        const Unstretched flat(canvas);
        HText(canvas, max, right, base, maxF, White, Navy, alpha, DZ::Anchor::Baseline, DZ::Align::Right);
        HText(canvas, cur, right - HTextW(max, maxF), base, curF, White, Navy, alpha, DZ::Anchor::Baseline, DZ::Align::Right);
    }

    // --- HP plates (a hex gem holding the icon, a gold level pill) and the party gems ---

    static void Gem(Canvas &canvas, int G, const char *back, float x, float y, u16 icon, float iconH, float alpha, float sx = 1.f)
    {
        char frame[32];
        std::snprintf(frame, sizeof(frame), "hc_gem_%d_frame", G);
        SliceSquashed(canvas, back, x, y, alpha, sx);
        // The icon fades with its gem (the hosts' image tint carries an alpha, as the trade cards use).
        if (icon != 0) HIcon(canvas, icon, x + G * 0.5f, y + G * 0.44f, iconH, alpha, sx);
        SliceSquashed(canvas, frame, x, y, alpha, sx);
    }

    static void HoneyPlate(Canvas &canvas, const HpPlate &p, const HcPlate &g, float dx, float dy, float alpha, const TrayMotion &marks)
    {
        if (alpha <= 0.f) return;
        DZ::Begin(canvas);
        const float x = g.x + dx, y = g.y + dy, W = g.W, H = g.H, L = g.L;
        HSlice(canvas, g.slice, x, y, alpha);
        char back[32];
        std::snprintf(back, sizeof(back), "hc_gem_white_%d_back", (int)g.G);
        Gem(canvas, (int)g.G, back, x - 0.42f * g.G, y - 11.f, p.icon, 0.74f * g.G, alpha);
        // Level pill (left W - 118, top 10): "Lv." S 15 + the number S 24, wght 1000 #3A2400, gap 2,
        // on one baseline, centred in a pill text + 24 wide.
        static const HFont lvF = { 15.f, 1000, false, 0.f, 0.f, 0.f }, numF = { 24.f, 1000, false, 0.f, 0.f, 0.f };
        const std::string lv = std::to_string(p.level), word = LevelWord();
        const float lvW = HTextW(word, lvF), numW = HTextW(lv, numF), textW = lvW + 2.f + numW, pillW = textW + 24.f;
        const float pillX = x + W - 118.f;
        SliceH3(canvas, "hc_lvpill_32_blank", pillX, y + 10.f, pillW, 19.f, 19.f, alpha);
        const Color onGold = Rgb(0x3A, 0x24, 0x00);
        const float base = y + 10.f + 16.f + 0.329f * 24.f;
        HText(canvas, word, pillX + 12.f, base, lvF, onGold, NoInk, alpha, DZ::Anchor::Baseline);
        HText(canvas, lv, pillX + 12.f + lvW + 2.f, base, numF, onGold, NoInk, alpha, DZ::Anchor::Baseline);
        // Name (left L, top 13, S 31 wght 1000, outline 2.6 / 3 #0B1530) and the gender glyph 7 px after it.
        // The caught ball first in the row, the shiny star 7 px after the sign (or the name).
        const float nameX = x + L + (p.caught ? 33.f : 0.f), rowMid = y + 13.f + 15.5f;
        const float room = pillX - nameX - (p.gender <= 1 ? 7.f + 30.f : 0.f) - (p.shiny ? 35.f : 0.f) - 10.f;
        const HFont nameF = Fit(HFont{ 31.f, 1000, false, 2.6f, 3.f, 0.f }, p.name, room, 20.f);
        const float nw = std::min(HTextW(p.name, nameF), room);
        HText(canvas, p.name, nameX, rowMid, nameF, White, Navy, alpha, DZ::Anchor::Mid, DZ::Align::Left, nw < room ? 0.f : room);
        float markX = nameX + nw + 7.f;
        if (p.gender <= 1)
        {
            HSlice(canvas, p.gender == 0 ? "hc_t_male_30" : "hc_t_female_30", markX, rowMid - 15.f, alpha);
            markX += 30.f + 7.f;
        }
        if (p.shiny) HSlice(canvas, "mark_shiny_28", markX, rowMid - 14.f, alpha);
        if (p.caught) HSlice(canvas, "ball_ok_26", x + L, rowMid - 13.f, alpha);
        // Gauge: left L, top 52, 24 tall, to 40 px (foe) or 168 px (player: the HP numbers) short of the end.
        const float gaugeW = W - L - (g.foe ? 40.f : 168.f);
        const float white = StatusRing(canvas, p, x + L, y + 52.f, gaugeW, 24.f, 8.f, alpha, marks);
        HGauge(canvas, x + L, y + 52.f, gaugeW, 24.f, p.maxHp > 0 ? (float)p.hp / p.maxHp : 0.f, p.lag, alpha, white);
        if (g.foe)
        {
            // Types: typepill_<type>_22 at (L, H - 2), 6 apart.
            float tx = x + L;
            for (int k = 0; k < 2; k++)
            {
                if (p.types[k] >= 18 || (k == 1 && p.types[1] == p.types[0])) continue;
                char pill[32], blank[40];
                std::snprintf(pill, sizeof(pill), "typepill_%s_22", TypeSlug[p.types[k]]);
                std::snprintf(blank, sizeof(blank), "typepill_%s_22_blank", TypeSlug[p.types[k]]);
                const Slices::Info *pi = Slices::Find(pill);
                if (pi == nullptr) continue;
                float live = 0.f;
                if (LiveTypePill(canvas, p.types[k], pill, blank, tx, y + H - 2.f, alpha, 1.f, 0.f, 0.f, live))
                {
                    tx += live + 6.f;       // another language: the game's name on the blank pill
                    continue;
                }
                HSlice(canvas, pill, tx, y + H - 2.f, alpha);
                tx += std::min<s32>(pi->shapeW, pi->pngW + 2 * pi->ox) + 6.f;   // the pill itself (the slot is 143)
            }
            return;
        }
        // The player's HP ("70" S 30 + "/70" S 21, wght 1000, outline 2.6 / 3, right edge W - 40, top 49).
        static const HFont curF = { 30.f, 1000, false, 2.6f, 3.f, 0.f }, maxF = { 21.f, 1000, false, 2.6f, 3.f, 0.f };
        const std::string cur = std::to_string(p.hp), max = "/" + std::to_string(p.maxHp);
        const float mw = HTextW(max, maxF), hpBase = y + 49.f + 0.829f * 30.f;
        HText(canvas, max, x + W - 40.f, hpBase, maxF, White, Navy, alpha, DZ::Anchor::Baseline, DZ::Align::Right);
        HText(canvas, cur, x + W - 40.f - mw, hpBase, curF, White, Navy, alpha, DZ::Anchor::Baseline, DZ::Align::Right);
        if (p.exp >= 0)
        {
            // EXP: left L, top H - 24, 170 x 8 (radius 4) #0C1024, hc_fill_exp_e inset 2.
            // On the doubles plates 10 px lower: a status's edge round the gauge ends at y + 80.
            const float ex = x + L, ey = y + H - (H < 100.f ? 14.f : 24.f);
            DZ::Fill(canvas, ex, ey, 170.f, 8.f, 4.f, Fade(Rgb(0x0C, 0x10, 0x24), alpha));
            const float f = std::min(1000, p.exp) / 1000.f;
            if (f > 0.f) HStretched(canvas, "hc_fill_exp_e", ex + 2.f, ey + 2.f, 166.f * f, 4.f, alpha);
        }
    }

    // Six gems of 62 x 54.6 at x = 232 + 68 i: the lead warm, the rest cool; icon 46 tall; a veil
    // over a fainted one; a 46 x 7 HP bar under each. Empty slots: the cool gem at .45.
    static void PartyGems(Canvas &canvas, const PartyGem *gems, int count, float rowY, float alpha, const PlateMotion &m)
    {
        DZ::Begin(canvas);
        for (int i = 0; i < 6; i++)
        {
            const float ga = alpha * m.ballAlpha[i], gp = m.ball[i];
            if (ga <= 0.f) continue;
            const float x = 232.f + 68.f * i + m.railDx, y = rowY + 24.f * (1.f - gp);
            const bool present = i < count && gems[i].present;
            if (!present)
            {
                Gem(canvas, 62, "hc_gem_cool_62_back", x, y, 0, 0.f, ga * 0.45f);
                continue;
            }
            const PartyGem &g = gems[i];
            HSlice(canvas, i == 0 ? "hc_gem_warm_62_back" : "hc_gem_cool_62_back", x, y, ga);
            if (g.icon != 0) HIcon(canvas, g.icon, x + 31.f, y + 27.3f, 46.f, ga);
            if (!g.egg && g.maxHp > 0 && g.hp == 0) HSlice(canvas, "hc_gem_62_veil", x, y, ga);
            HSlice(canvas, "hc_gem_62_frame", x, y, ga);
            if (g.egg || g.maxHp == 0) continue;   // an Egg has no HP to show (as the Classic strip)
            // The bar: gem + (8, 58), 46 x 7 (radius 4), track #0C1024 in a 1.5 px ring rgba(255,255,255,.3);
            // the flat fill inset 1.5.
            DZ::Fill(canvas, x + 6.5f, y + 56.5f, 49.f, 10.f, 5.f, Fade(Rgb(0xFF, 0xFF, 0xFF, 0x4D), ga));
            DZ::Fill(canvas, x + 8.f, y + 58.f, 46.f, 7.f, 3.5f, Fade(Rgb(0x0C, 0x10, 0x24), ga));
            const float f = Clamp01((float)g.hp / g.maxHp);
            if (f > 0.f)
                HStretched(canvas, f > 0.5f ? "hpfill_flat_green" : f > 0.2f ? "hpfill_flat_yellow" : "hpfill_flat_red", x + 9.5f, y + 59.5f,
                           HpFillW(43.f, f), 4.f, ga);
        }
    }

    // The foe rail (opponent_party on): the h3 capsule at (1159, 72), six balls 28 at x 14 + 32 i.
    static void FoeRailHoney(Canvas &canvas, float x, float y, const Ball *balls, int count, float alpha, const PlateMotion &m)
    {
        x += m.railDx;
        const float ra = alpha * m.railAlpha;
        if (ra <= 0.f) return;
        DZ::Begin(canvas);
        SliceH3(canvas, "hc_frail_216x40", x, y, 216.f, 23.f, 24.f, ra);
        static const char *const names[4] = { "hc_ball_empty_28", "hc_ball_ok_28", "hc_ball_st_28", "hc_ball_fnt_28" };
        for (int i = 0; i < 6; i++)
        {
            const Ball b = i < count ? balls[i] : Ball::Empty;
            const float ba = ra * m.ballAlpha[i], bs = m.ball[i];
            if (ba <= 0.f || bs <= 0.01f) continue;
            HSlice(canvas, names[(int)b], x + 14.f + 32.f * i, y + 6.f, ba, bs);
        }
    }

    // --- Doubles target select: the dial at (1620, 782) x 0.96 (marks a030), four target hexes ---

    static void HexCentre(int slot, float &cx, float &cy)
    {
        const int column = (slot & 1) ^ (TargetFoesMirrored && slot < 2 ? 1 : 0);
        cx = column ? 1716.f : 1524.f;
        cy = slot < 2 ? 698.f : 866.f;
    }

    static void TargetsHoney(Canvas &canvas, const TargetHex hex[4], int cursor, const Clock &c, const std::string &pick,
                             const std::string &back)
    {
        DZ::Begin(canvas);
        const float appear = c.reduced ? K(c.shown, 0.f, 0.25f, OutCubic) : K(c.shown, 0.f, 0.4f, OutBackSoftFn);
        const float dialIn = K(c.shown, 0.f, 0.6f, OutQuint);
        HcDial d;
        d.cx = 1620.f;
        d.cy = 782.f;
        d.scale = 0.96f * (c.reduced ? 1.f : 0.6f + 0.4f * dialIn);
        d.alpha = c.reduced ? appear : dialIn;
        d.to = 30;
        Dial(canvas, d);
        static const HFont nameBase = { 22.f, 1000, true, 2.2f, 2.5f, 0.f };
        for (int i = 0; i < 4; i++)
        {
            if (!hex[i].present) continue;
            float cx, cy;
            HexCentre(i, cx, cy);
            const float sel = hex[i].lit ? 1.f : SelWeight(c, i, cursor);
            const float alpha = Clamp01(appear * 3.f) * (hex[i].selectable ? 1.f : 0.55f);
            const float s = (c.reduced ? 1.f : 0.6f + 0.4f * appear) * (1.f + 0.08f * sel);
            SliceCentred(canvas, hex[i].foe ? "hc_target_foe_184" : "hc_target_ally_184", cx, cy, alpha, s);
            if (sel > 0.f) SliceCentred(canvas, hex[i].foe ? "hc_target_foe_184_sel" : "hc_target_ally_184_sel", cx, cy, alpha * sel, s);
            // The icon at hex + (54, 14), 76 tall; the name centred at hex + (92, 125.3).
            const float x0 = cx - 92.f * s, y0 = cy - 79.5f * s;
            HIcon(canvas, hex[i].icon, x0 + 92.f * s, y0 + 52.f * s, 76.f * s, alpha);
            const HFont nf = Fit(nameBase, hex[i].name, 150.f, 14.f);
            HText(canvas, hex[i].name, x0 + 92.f * s, y0 + 125.3f * s, nf, White, hex[i].foe ? Rgb(0x5E, 0x0A, 0x35) : Rgb(0x0A, 0x2A, 0x75),
                  alpha, DZ::Anchor::Mid, DZ::Align::Center, 0.f, s);
        }
        const float ca = K(c.shown, 0.3f, 0.3f, OutCubic);
        HChip(canvas, 1680.f, 522.f, T::Button::A, pick, ca);
        HChip(canvas, 1880.f - HChipW(back), 996.f, T::Button::B, back, ca);
    }

    // --- Switch prompt: the dial at (1680, 772) x 0.85 with POKéMON its core, two choice bars ---

    static constexpr float HcOptX[2] = { 944.3f, 958.3f }, HcOptY[2] = { 718.f, 814.f };

    static void SwitchHoney(Canvas &canvas, const SwitchLabels &labels, int cursor, const Clock &c)
    {
        DZ::Begin(canvas);
        const float press = c.press >= 0.f ? Envelope(c.press) : 0.f;
        const float out = c.press >= 0.f && !labels.next ? K(c.press, 0.30f, 0.3f, InCubic) : 0.f;
        const float dialIn = K(c.shown, 0.20f, 0.6f, OutQuint);
        HcDial d;
        d.cx = 1680.f;
        d.scale = 0.85f * (c.reduced ? 1.f : 0.6f + 0.4f * dialIn);
        d.alpha = (c.reduced ? K(c.shown, 0.20f, 0.3f, OutCubic) : dialIn) * (1.f - out);
        d.from = c.from == 0 ? 330 : c.from == 1 ? 30 : -1;
        d.to = (cursor & 1) == 0 ? 330 : 30;
        d.p = CursorP(c);
        Dial(canvas, d);
        const float cp = K(c.shown, 0.35f, 0.5f, OutBackSoftFn);
        const float ca = std::min(1.f, 3.f * (c.reduced ? K(c.shown, 0.35f, 0.3f, OutCubic) : K(c.shown, 0.35f, 0.5f, Linear))) * (1.f - out);
        const float run = labels.next ? SelWeight(c, 1, cursor) : 0.f, core = c.reduced ? 0.82f : 0.25f + 0.57f * cp;
        if (run < 1.f) SliceCentred(canvas, "hc_hex_pokemon_184", 1680.f, 772.f, ca, core);
        if (run > 0.f) SliceCentred(canvas, "hc_hex_run_184", 1680.f, 772.f, ca * run, core);
        for (int i = 0; i < 2; i++)
        {
            const float at = 0.63f + 0.05f * i;
            const float o = c.press >= 0.f && !labels.next ? K(c.press, 0.30f + 0.04f * i, 0.3f, InCubic) : 0.f;
            HcBar b = BarAt(HcOptX[i], HcOptY[i], K(c.shown, at, 0.5f, OutBackSoftFn),
                                  c.reduced ? K(c.shown, at, 0.3f, OutCubic) : K(c.shown, at, 0.5f, Linear), o, SelWeight(c, i, cursor),
                                  i == cursor ? press : 0.f, c.reduced, 1680.f - 243.f);
            if (b.alpha <= 0.f) continue;
            b.alpha *= OptDim(labels, i, cursor);
            DrawBar(canvas, i == 0 ? "hc_opt_switch_486x84" : labels.next ? "hc_bl_opt_run" : "hc_opt_keep_486x84",
                    i == 0 ? "hc_opt_switch_486x84_sel" : labels.next ? "hc_bl_opt_run_sel" : "hc_opt_keep_486x84_sel", b);
            // The label: left 45.9, centred on y 42 - 0.06 S, S 35 italic wght 1000, outline S / 16 and
            // drop S / 14 in the choice's ink.
            const HFont f = Fit(HFont{ 35.f, 1000, true, 35.f / 16.f, 35.f / 14.f, 0.f }, labels.plate[i], 380.f, 20.f);
            const float px = b.x + HcBarW, py = b.y + HcBarH * 0.5f;
            HText(canvas, labels.plate[i], px + (b.x + 45.9f - px) * b.s, py + (b.y + 42.f - 0.06f * f.size - py) * b.s, f, White, OptInkOf(labels, i),
                  b.alpha, DZ::Anchor::Mid, DZ::Align::Left, 0.f, b.s);
        }
        // Chips: "A Choose" at (1310, 652), "B Keep Battling" ending at 1880, y 968; in at 0.85 from +20.
        const float hp = K(c.shown, 0.85f, 0.3f, OutCubic);
        const float hout = c.press >= 0.f ? K(c.press, 0.30f, 0.2f, Linear) : 0.f;
        const float ha = hp * (1.f - hout), hdx = c.reduced ? 0.f : (1.f - hp) * 20.f;
        if (labels.next)
        {
            if (!labels.quiet) HChip(canvas, 1310.f + hdx, 652.f, T::Button::A, labels.choose, hp);
            return;
        }
        HChip(canvas, 1310.f + hdx, 652.f, T::Button::A, labels.choose, ha);
        HChip(canvas, 1880.f - HChipW(labels.plate[1]) + hdx, 968.f, T::Button::B, labels.plate[1], ha);
    }

    // --- Message card: the h3 body (hibiscus in its right cap), whole dots over it, the speaker's gem,
    // the text S 32 wght 900 (names 1000 #FFE45C), outline 2.6 / 3 ---

    static const HFont CardFont = { 32.f, 900, false, 2.6f, 3.f, 0.f }, CardName = { 32.f, 1000, false, 2.6f, 3.f, 0.f };
    static float CardRunsW(const std::vector<Run> &runs, float size)
    {
        float w = 0.f;
        for (const Run &r : runs)
        {
            HFont f = r.name ? CardName : CardFont;
            f.size = size;
            w += HTextW(r.text, f);
        }
        return w;
    }

    static bool CardHoney(Canvas &canvas, const Flag &f, float dx, float alpha, float discSx)
    {
        const bool two = f.lines == 2;
        const char *body = two ? "hc_card_body_640x132" : "hc_card_body_640x104";
        if (!Slices::On(canvas) || Slices::Find(body) == nullptr) return false;
        DZ::Begin(canvas);
        const float x = 40.f + dx, y = 36.f, W = f.W - 40.f;
        SliceH3(canvas, body, x, y, W, two ? 44.f : 43.f, two ? 99.f : 100.f, alpha);
        for (int row = 0; row < 2; row++)
            for (int i = 0;; i++)
            {
                const float cx = (row == 0 ? 120.f : 137.f) + 34.f * i;
                if (cx > W - 100.f) break;
                HSlice(canvas, "hc_card_dot_10", x + cx - 5.f, y + (row == 0 ? 62.f : 92.f) - 5.f, alpha);
            }
        Gem(canvas, 92, "hc_gem_warm_92_back", x + 14.f, y + (two ? 29.5f : 12.f), f.icon, 68.f, alpha, discSx);
        if (f.icon == 0 && discSx >= 0.999f) HSlice(canvas, "bl_ball_44", x + 14.f + 24.f, y + (two ? 29.5f : 12.f) + 20.f, alpha);
        return true;
    }

    static void CardText(Canvas &canvas, const Flag &f, float dx, float alpha)
    {
        if (alpha <= 0.f) return;
        const bool two = f.lines == 2;
        // One line: centred on card y 56; two: mids at card y 70 -/+ 0.59 S.
        const float mid0 = two ? 36.f + 70.f - 0.59f * f.size : 36.f + 56.f, step = two ? 2.f * 0.59f * f.size : 0.f;
        const float maxW = f.W - 40.f - 214.f;
        for (int i = 0; i < f.lines; i++)
        {
            float x = 40.f + 118.f + dx;
            const float w = CardRunsW(f.text[i], f.size);
            const float squeeze = w > maxW && maxW > 0.f ? maxW / w : 1.f;
            for (const Run &r : f.text[i])
            {
                HFont font = r.name ? CardName : CardFont;
                font.size = f.size;
                const float rw = HTextW(r.text, font) * squeeze;
                HText(canvas, r.text, x, mid0 + step * i, font, r.name ? Rgb(0xFF, 0xE4, 0x5C) : White, Navy, alpha, DZ::Anchor::Mid,
                      DZ::Align::Left, squeeze < 1.f ? rw : 0.f);
                x += rw;
            }
        }
    }
}
}
}
