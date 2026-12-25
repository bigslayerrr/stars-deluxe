#pragma once

// Style D, as built from the mockups (the design files' BUILD-SPEC.md): every screen is
// authored in 1080p design pixels (1920 x 1080, the mockups' own numbers) and drawn by the host
// with pre-rendered slices (OpAsset), CSS-exact text (OpText2) and a few flat parts.
//
// The host maps plugin screen px onto the display at a uniform 4.5x, 400 px centred in the 16:9
// picture (426.67 px wide), so design px convert with x / 4.5 - 13.33 and y / 4.5. A layer that
// draws in design px calls Begin() first (OpWide: nothing is clipped at the layer's sides, so
// the 0..60 and 1860..1920 bands of the picture can be used).
//
// Host-only: nothing here rasterises. Every call is a no-op on a canvas that isn't recording.

#include "UI/GameAssets.hpp"
#include <string>
#include "UI/Raster.hpp"

// Each on by default; build with the flag =0 for the old look.
#ifndef SD_COVER_MODALS
#define SD_COVER_MODALS 1          // every modal of ours covers the game (ModalShade, ModalCover)
#endif
#ifndef SD_ONLINE_BOX_ICONS
#define SD_ONLINE_BOX_ICONS 1       // the online trade box shows the game's box icons, not type dots
#endif

namespace OneScreen
{
    namespace UI
    {
        namespace Design
        {
            constexpr float Scale = 4.5f;                                  // design px per screen px
            constexpr float PictureW = 240.f * 16.f / 9.f;                 // 426.67 screen px
            constexpr float Left = (PictureW - 400.f) / 2.f;               // 13.33
            inline float Sx(float x) { return x / Scale - Left; }          // design x -> screen x
            inline float Sy(float y) { return y / Scale; }
            inline float Sl(float v) { return v / Scale; }                 // a length
            // A design rect as a whole-pixel screen rect (hit boxes, clips).
            Rect HitRect(float x, float y, float w, float h);

            // The host shows the picture as wide as [display] aspect says, at the same height, with these
            // 1920 px in its middle. On a wider one there is room left and right of them, on a narrower one
            // (16:10, 5:3) their sides would be cut.
            void SetPictureAspect(float aspect);                    // width / height; 0: off, the 3DS's 5:3
            float PictureLeft(void);                                // the picture's left edge: 0 on 16:9, -120 on 2:1, 96 on 16:10
            inline float PictureRight(void) { return 1920.f - PictureLeft(); }
            float Side(void);                                       // the room on each side; 0 up to 16:9
            float Fit(void);                                        // what a whole page shrinks by, about its middle; 1 from 16:9 on
            // HitRect up to the picture's own sides (HitRect ends at the 400 px of the layer).
            Rect SpotRect(float x, float y, float w, float h);
            // The box of a UI::Layer round this: HitRect, never empty. (A layer whose box leaves the 400 px draws
            // nothing at all, so never give it SpotRect's. What is drawn past its sides still shows.)
            Rect LayerRect(float x, float y, float w, float h);
            // The same for a page drawn with PlateKit's PagePen.
            Rect PageRect(float x, float y, float w, float h);

            constexpr Color Ink      = Rgb(0x0B, 0x15, 0x30);   // outlines and drops (#0B1530)
            constexpr Color White    = Rgb(0xFF, 0xFF, 0xFF);
            constexpr Color Ice      = Rgb(0xE4, 0xF2, 0xFF);
            constexpr Color Sky      = Rgb(0xBF, 0xE6, 0xFF);   // label / sub
            constexpr Color Section  = Rgb(0x9F, 0xD8, 0xFF);   // section heads, row keys
            constexpr Color Gold     = Rgb(0xFF, 0xD2, 0x3F);
            constexpr Color OnGold   = Rgb(0x3A, 0x24, 0x00);
            constexpr Color OnGold2  = Rgb(0x5A, 0x3A, 0x00);
            constexpr Color NotYet   = Rgb(0x9F, 0xB8, 0xD8);
            constexpr Color Done     = Rgb(0x38, 0xD0, 0x58);
            constexpr Color Busy     = Rgb(0xFF, 0xC2, 0x1E);
            constexpr Color ChipFill = Rgb(0x14, 0x18, 0x2B);
            constexpr Color FaceText = Rgb(0x0E, 0x1C, 0x31);

            enum class Outline : u8 { None, O2, O26, O3, O16 };   // O16: rim 1.6, no drop (type pill labels)
            enum class Anchor : u8 { Top, Mid, Baseline, Caps };   // Caps: y is the middle of the capitals, in the font drawn
            enum class Align : u8 { Left, Center, Right };

            struct Style
            {
                float size = 24.f;            // CSS font-size, design px
                u16 weight = 1000;
                bool italic = false;
                Color colour = White;
                Outline outline = Outline::None;
                Color outlineColour = Ink;
                float spacing = 0.f;          // letter-spacing, design px
                // >= 0: this rim and drop (design px) instead of the outline preset's (battle E's
                // labels: S / 15 and S / 13, ...). The outline colour still needs outline != None.
                float rim = -1.f, drop = -1.f;
            };
            // §2 text styles.
            Style HTitle(void);                                     // 34, O2
            Style SubBack(float size = 22.f);                       // #E4F2FF, none
            Style Title(float size);                                // italic, O3 (big, title-NN, plate-44/34)
            Style Plate(float size, bool o26 = false);              // italic, O2 (plate-32/30, tabs O2.6)
            Style OnGoldText(float size, bool second = false);      // italic, #3A2400, none
            Style Label(float size = 20.f, float spacing = 1.f);    // #BFE6FF, O2
            Style SectionHead(bool onBacking = false);              // 20, #9FD8FF (white on backing), 1.5
            Style RowKey(void);                                     // 20, #9FD8FF, 1
            Style RowValue(float size = 25.f);                      // white, none
            Style Sub(float size = 22.f);                           // #BFE6FF, O2
            Style Body(float size = 24.f, Color colour = White);    // 800, O2
            Style ChipText(void);                                   // 22, 900, none
            Style Status(Color colour = White);                     // 19, 0.5
            Style Step(bool notYet);                                // 28, O2
            Style Level(float size = 22.f);                         // white, O2

            // Starts a design-px list (OpWide). Call once per layer, before anything else.
            void Begin(Canvas &canvas);

            // The Font option (owner, 17 Dec): text in the game's own font instead of Nunito
            // (mockup 13-offer-gamefont). Same anchors; upright, one weight, no letter-spacing;
            // 1 font unit = 1.08 S / the font's ascent; characters the font lacks stay Nunito.
            // `font` gives the loaded game font (null: Nunito until it loads). FontEpoch changes
            // with the choice so cached screens redraw.
            void SetGameFont(bool on);
            bool GameFontOn(void);
            // For a sample drawn in one face whatever the setting (the Font row's preview): 0 Nunito,
            // 1 the game's font, -1 back to the player's choice. No redraw is triggered.
            void SampleFont(int which);
            void SetGameFontSource(const GameFont *(*font)(void));
            u32 FontEpoch(void);

            struct Slice
            {
                const char *id;
                s32 shapeW, shapeH, ox, oy, pngW, pngH;
                u8 threeSlice;
                s32 insetL, insetR;
            };
            const Slice *FindSlice(const char *id);
            // A slice with its shape's top-left at (x, y), 1:1; `shapeW` > 0 stretches an h3 slice
            // to that shape width. False if the id is unknown (nothing drawn).
            bool DrawSlice(Canvas &canvas, const char *id, float x, float y, u8 alpha = 255, float shapeW = 0.f);

            // Text: (x, y) is the left edge (Align::Left), centre or right edge of the run, and y
            // its top (line-height 1 box), middle or baseline. `fitW` > 0 shrinks it into that width.
            void DrawText(Canvas &canvas, const std::string &text, float x, float y, const Style &style,
                          Anchor anchor = Anchor::Top, Align align = Align::Left, float fitW = 0.f);
            // The run's width as the host will draw it (Nunito advances, letter-spacing; no kerning).
            float TextWidth(const std::string &text, const Style &style);
            // How far below the middle of the capitals the baseline sits, in the font that draws (Nunito's
            // caps are 0.705 em tall; the game font's ~0.83 em at the host's 1.08 em / ascent).
            float CapsDrop(const Style &style);
            // True while text draws in the game's own font (ui_font = original and the font is loaded).
            bool GameFontActive(void);

            // Flat parts (§3), design px.
            void Fill(Canvas &canvas, float x, float y, float w, float h, float radius, Color c);
            void Stroke(Canvas &canvas, float x, float y, float w, float h, float radius, Color c, float thickness);
            // An inset 2 px edge: a stroke just inside (x, y, w, h).
            void Inset(Canvas &canvas, float x, float y, float w, float h, float radius, Color c, float thickness = 2.f);
            void Line(Canvas &canvas, float x0, float y0, float x1, float y1, float width, Color c);
            void Circle(Canvas &canvas, float cx, float cy, float r, Color c);
            // An arc of a circle (stroke `width`, round caps), clockwise from 12 o'clock over `turn` (0..1).
            void Arc(Canvas &canvas, float cx, float cy, float r, float width, float turn, Color c);
            void Shape(Canvas &canvas, const float *xy, int points, Color c);   // design-px polygon
            // PlayStation's shapes, drawn round (cx, cy): the names ("Cross") don't fit a face and the fonts lack the
            // signs. k 1: for a face 32 px wide. In their own colours, darkened for a white face, or all in `flat`.
            void PadShape(Canvas &canvas, const std::string &name, float cx, float cy, float k, float alpha, const Color *flat = nullptr);

            // §3 parts built from the above.
            // A button-hint chip at (x, y) (h 46): its width. `button` names a slice (button_A_32,
            // button_select, ...) or is empty for a text-only chip; label may be empty.
            float ChipWidth(const char *button, const std::string &label);
            float Chip(Canvas &canvas, float x, float y, const char *button, const std::string &label);
            // A status pill (h 34) at (x, y) with its 3 px ink ring: its width.
            float StatusPillWidth(const std::string &text);
            float StatusPill(Canvas &canvas, float x, float y, const std::string &text, Color fill,
                             Color textColour = White);
            void InfoRow(Canvas &canvas, float x, float y, float w, float h, float keyW, const std::string &key,
                         const std::string &value, float valueSize = 25.f);
            void TextBacking(Canvas &canvas, float x, float y, float w, float h);
            void ProgressBar(Canvas &canvas, float x, float y, float fraction);           // 300 x 12
            void Shade(Canvas &canvas, float alpha = 0.55f);                              // full screen
            // every modal of ours. A screen of ours that is over the game's own
            // layout starts with Shade(ModalCover): no more than 14% of the game reads through
            // (gate 18 Dec). A modal over it adds ModalShade, which dims our screen and drops the
            // taps registered under it (Theme DropPromptHits), so the modal alone answers a tap.
            constexpr float ModalCover = 0.86f;
            void ModalShade(Canvas &canvas, float alpha = 0.55f);
        }
    }
}
