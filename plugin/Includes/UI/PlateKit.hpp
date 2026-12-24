#pragma once

// The menus in Alola Edge (D) and Hau'oli Honeycomb (E): what Party, Summary, Bag, the PC
// and the Pokedex share. Not a second system: the slices are UI/Slices.hpp's (as the battle's), the
// grid and the text are UI/Design.hpp's (1080p mockup pixels, as battle E), the
// easing is Screens/BattleHud.hpp's. This only puts them behind one pen that can be moved, scaled and
// faded, because in the menus a whole row or card moves with everything on it.
//
// Every number is a mockup pixel (1920 x 1080). Draw only on a canvas that UI::Slices::On; on any other
// the calls do nothing. Pure code: tests/ build it.

#include <string>
#include <vector>

#include "UI/Design.hpp"
#include "UI/Raster.hpp"
#include "UI/Theme.hpp"

namespace OneScreen
{
namespace UI
{
struct PokeIcon;
namespace Plate
{
    // The two looks' own values where the menus differ.
    enum class Look : u8 { Edge, Honeycomb };

    // Text as the mockups set it: CSS font-size, weight, italic, the outline's rim and drop.
    struct Font
    {
        float size = 24.f;
        u16 weight = 1000;
        bool italic = false;
        float rim = 0.f, drop = 0.f;    // rim 0: no outline
        float spacing = 0.f;
    };
    float TextWidth(const std::string &text, const Font &f);
    // `f` one pixel smaller at a time, down to `least`, until `text` is no wider than `room`. The
    // outline keeps its width, as in the mockups.
    Font Fit(Font f, const std::string &text, float room, float least);
    // The mockups' fitWrap: one line down to size `one`; else two lines at `two`, split at the space
    // that evens them (smaller only if a word is still too wide); one long word just steps down.
    struct Wrapped
    {
        std::string line[2];            // line[1] empty: one line
        Font font;
    };
    Wrapped FitWrap(const Font &f, const std::string &text, float room, float one, float two);

    // `text` broken at its spaces (and its own line breaks) into lines no wider than `room`; Chinese,
    // Japanese also between their characters (UI/LineBreak.hpp; Korean only at spaces). A longer word stays whole.
    std::vector<std::string> WrapLines(const Font &f, const std::string &text, float room);

    // "normal" ... "fairy" (anything else: "normal"), as the slices are named.
    const char *TypeSlug(u8 type);
    Color TypeColor(u8 type);
    // The type colour darkened: 0.62 for names on a type plate, 0.55 for a type pill's label.
    Color TypeInk(u8 type, float k);
    // The type's name in the player's language, capitals ("GRASS"); English until the game's text is in.
    std::string TypeLabel(u8 type);

    float TypePillWidth(u8 type, float h);
    float StatusPillWidth(const std::string &text, float h = 28.f);     // 28, or the Summary's 32
    float ChipWidth(const std::string &label, float size = 22.f);
    static constexpr float ChipSecond = 36.f;   // a second button on the same chip ("L R Pocket")

    // Test only: the pixels of the grey (fainted) copy at `address` (its low 32 bits), 40 x 30.
    void GreyForTest(u32 address, u16 *px);

    // Where and how strongly to draw. Copies are cheap: a row's pen is its screen's pen moved to the
    // row, scaled and faded, and everything drawn with it follows.
    class Pen
    {
    public:
        explicit Pen(Canvas &canvas) : m_canvas(&canvas) {}
        Pen At(float dx, float dy) const;                       // (dx, dy) becomes the new (0, 0)
        Pen Scaled(float s, float px, float py) const;          // about the point (px, py)
        Pen Faded(float alpha) const;                           // times the alpha it has
        float Alpha(void) const { return m_alpha; }
        bool Visible(void) const { return m_alpha > 0.002f && m_k > 0.f; }

        // A slice with its shape's top-left at (x, y); stretched to (w, h) (gauge fills); an `h3`
        // slice `w` wide with its caps kept (insets from slices.json, shape px).
        void Slice(const char *name, float x, float y, float alpha = 1.f) const;
        // Its upper `h` px only (of the shape's height), at its own place: something comes up behind an edge.
        void Upper(const char *name, float x, float y, float h, float alpha = 1.f) const;
        // The slice's own columns `from` to `to` (shape px), where they are with the whole one at (x, y); from 0 on with
        // its left margin, up to its full width with the right one.
        void Part(const char *name, float x, float y, float from, float to, float alpha = 1.f) const;
        void Stretched(const char *name, float x, float y, float w, float h, float alpha = 1.f) const;
        void H3(const char *name, float x, float y, float w, float insetL, float insetR, float alpha = 1.f) const;

        // A slice of the D set (UI/SlicesD.inc), as large as this pen draws.
        void SliceD(const char *name, float x, float y, float alpha = 1.f) const;
        // The middle `cut` x `cut` px of an RGBA picture, `size` wide around (cx, cy), its pixels kept.
        // The host reads them where they are: they stay there while the layer shows.
        void Picture(const Image &image, s32 cut, float cx, float cy, float size) const;

        // `y`: the text's top (CSS line-height 1), or its middle.
        void Text(const std::string &text, float x, float y, const Font &f, Color colour, Color ink,
                  Design::Anchor anchor = Design::Anchor::Top, Design::Align align = Design::Align::Left,
                  float room = 0.f) const;
        // "Lv.20" / "Nv.20": the word `wordSize`, 2 px, then the number, on one baseline; ends at `right`.
        void Level(u8 level, float right, float top, const Font &f, float wordSize, Color word, Color number, Color ink) const;
        static float LevelWidth(u8 level, const Font &f, float wordSize);
        // "12" then "/34" smaller, on one baseline; from `x`, or ending at `x`.
        void Count(int value, int max, float x, float top, const Font &f, float maxSize, Color ink, bool toRight) const;

        // This place takes taps for row `index` of its list (Theme::CaptureRows), once it is at rest.
        void Row(int index, float x, float y, float w, float h) const;
        // This place is button `button` for taps, as a hint's chip is.
        void Hit(float x, float y, float w, float h, Theme::Button button) const;
        void Fill(float x, float y, float w, float h, float radius, Color c) const;
        // The same with a gradient from top to bottom.
        void Shaded(float x, float y, float w, float h, float radius, Color top, Color bottom) const;
        // The whole picture, whatever its shape and wherever this pen stands.
        void Cover(Color c) const;
        // An HP gauge: track, ring, inner, the fill in its colour (flat fills in Edge).
        void Gauge(float x, float y, float w, float h, float frac, Look look) const;
        void ExpBar(float x, float y, float w, float h, float frac, Look look) const;
        // The same track with a fill of its own (`fill_base_high`...).
        void GaugeOf(const char *fill, float x, float y, float w, float h, float frac, Look look) const;
        // A rounded frame, `width` thick, inside (x, y, w, h).
        void Ring(float x, float y, float w, float h, float radius, float width, Color c) const;
        // A filled shape, points around it; one that isn't convex starts with a point that sees all the
        // others (a star's middle).
        void Path(const float *xy, int points, Color c) const;
        void Line(float x0, float y0, float x1, float y1, float width, Color c) const;
        // Up or down triangle, `size` wide, its middle at (cx, cy).
        void Arrow(bool up, float cx, float cy, float size, Color c) const;
        // The Pokemon's icon `height` tall, its middle at (cx, cy). `grey`: fainted. `drop`: a hard
        // shadow that many pixels below.
        void Icon(u16 icon, float cx, float cy, float height, bool grey, float drop = 0.f) const;
        // The same for an icon of the caller's own cache (the PC's); the caller holds that cache's lock.
        void IconOf(const PokeIcon &icon, float cx, float cy, float height, float drop = 0.f) const;

        // Each returns its width.
        float TypePill(u8 type, float x, float y, float h, float least = 0.f) const;    // at least so wide
        float StatusPill(const std::string &text, float x, float y, Color fill, float h = 28.f) const;
        // The button alone, 32 px, in the glyphs of the settings.
        void Face(Theme::Button button, float x, float y) const;
        // A button hint (chip_46). It takes taps where it is drawn at rest (Theme's prompt hits).
        float Chip(float x, float y, Theme::Button button, const std::string &label, float size = 22.f) const;
        // Two buttons on one chip, then the label; each half is its own button for a finger.
        float Chip(float x, float y, Theme::Button first, Theme::Button second, const std::string &label, float size = 22.f) const;
        // A place that takes taps as that button, where a chip would (nothing is drawn).
        void TapsAs(float x, float y, float w, float h, Theme::Button button) const;
        // A button's face at any size: a white disc round (cx, cy) with the letter of the player's glyph set in it.
        void Key(Theme::Button button, float cx, float cy, float disc, float letter) const;
        // Any 32 px face (button_updown_32); it takes no taps.
        float ChipOf(const char *face, float x, float y, const std::string &label, float size = 22.f) const;
        // The chip's shape with only words on it: 20 px each side, smaller (down to 12) to fit `most`.
        float MessageChip(float x, float y, const std::string &text, float most) const;

    private:
        void Track(float x, float y, float w, float h, Look look) const;
        void Shape(Theme::Button button, float cx, float cy) const;
        float X(float x) const { return m_x + x * m_k; }
        float Y(float y) const { return m_y + y * m_k; }
        u8 A(float a) const;

        Canvas *m_canvas;
        float m_x = 0.f, m_y = 0.f, m_k = 1.f, m_alpha = 1.f;
    };

    // The pen of a page that takes the whole picture: nothing shows on the bars beside it, and on a picture
    // narrower than 16:9 the page shrinks to fit. Call it right after Design::Begin.
    Pen PagePen(Canvas &canvas);
}
}
}
