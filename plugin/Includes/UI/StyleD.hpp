#pragma once

// Style D, "Alola Edge": the drawing kit for the redesigned screens (owner approved the
// mockups on 17 Dec; specs in the design files, style D).
// The look: a blue striped panel docked to the right edge, slanted "hex" plates (left and
// right ends cut at an angle) in type colours, round portrait discs, a coloured
// header tab per mode (red, teal), a gold primary button, small status chips.
// The Plaza (or whatever the game draws) stays visible behind the panels.
//
// Every function draws into the 400x240 one-screen canvas and returns nothing unless noted.
// Screens never draw raw shapes for these parts themselves, so style E can later swap the kit
// (same calls, its capsule plates and wavy teal cards) behind the Battle/UI Style setting.

#include "UI/Design.hpp"
#include "UI/Entrance.hpp"
#include "UI/Raster.hpp"
#include "UI/Theme.hpp"
#include <string>
#include <vector>

// Inside OneScreen like the rest of UI (Raster.hpp, Theme.hpp): Color, Canvas and Theme::Button
// resolve from here. Screens call it as UI::StyleD::... from namespace OneScreen.
namespace OneScreen
{
namespace UI
{
    namespace StyleD
    {
        using Theme::Button;
        // Palette (from the D mockups).
        constexpr Color PanelBlue    = Rgb(0x1E, 0x5C, 0xC8, 0xF2);  // docked panel fill
        constexpr Color PanelStripe  = Rgb(0x2A, 0x6E, 0xDC, 0xF2);  // its diagonal stripes
        constexpr Color PanelEdge    = Rgb(0xFF, 0xFF, 0xFF, 0x70);
        constexpr Color PlateFill    = Rgb(0x16, 0x3E, 0x8E, 0xF0);  // a neutral plate
        constexpr Color PlateLight   = Rgb(0xE9, 0xF1, 0xFF);        // a light (unselected) plate
        constexpr Color Gold         = Rgb(0xFF, 0xC8, 0x2E);        // primary button, cursor frame
        constexpr Color GoldText     = Rgb(0x2A, 0x1A, 0x00);
        constexpr Color BattleRed    = Rgb(0xE8, 0x3A, 0x3A);        // the red tab and button
        constexpr Color TradeTeal    = Rgb(0x1F, 0xB5, 0x9C);        // the teal tab and button
        constexpr Color ErrorRed     = Rgb(0xD8, 0x3A, 0x3A);
        constexpr Color OkGreen      = Rgb(0x3C, 0xC2, 0x5A);
        constexpr Color Muted        = Rgb(0xB8, 0xC8, 0xE6);
        constexpr Color Ink          = Rgb(0xFF, 0xFF, 0xFF);
        constexpr Color DarkInk      = Rgb(0x10, 0x20, 0x40);

        // The game's 18 types, in the game's order (0 Normal ... 17 Fairy): plate colours.
        Color TypeColor(int type);

        enum class Mode : u8 { None, Battle, Trade, Error };
        Color ModeColor(Mode mode);   // red, teal, error red; None = PanelBlue

        // Panels and cards.
        void DockedPanel(Canvas &canvas, const Rect &r);                 // right-docked striped panel
        void Card(Canvas &canvas, const Rect &r, Mode mode = Mode::None); // centred striped card
        void Dim(Canvas &canvas, u8 alpha = 0x70);                       // darken the scene behind a card

        // A header tab (top-left of a screen or card). Returns its right edge.
        s32 HeaderTab(Canvas &canvas, s32 x, s32 y, const std::string &label, Mode mode);
        // A small caps section label ("YOUR PARTY · 6").
        void SectionLabel(Canvas &canvas, s32 x, s32 y, s32 w, const std::string &text);

        // Hex plates: slanted ends. `fill` is the body colour (a type colour, PlateFill, ...).
        // `selected` draws the gold frame (tagged for the glide animation with `tag` if non-zero).
        void HexPlate(Canvas &canvas, const Rect &r, Color fill, bool selected, u16 tag = 0);
        // A big action plate: icon letter/glyph area, title, subtitle, and its button badge on the right.
        void ActionPlate(Canvas &canvas, const Rect &r, Mode mode, const std::string &title,
                         const std::string &subtitle, Button button, bool selected);

        // A round portrait disc with a letter (player initial) or, if icon >= 0, a Pokémon icon.
        void PortraitDisc(Canvas &canvas, s32 cx, s32 cy, s32 radius, Color fill,
                          const std::string &letter, int iconSpecies = -1, int iconForm = 0);

        // A rounded status chip (a short tag, as beside a header). Returns its width.
        s32 StatusChip(Canvas &canvas, s32 x, s32 y, const std::string &text, Color fill);
        // An order badge ("1st", "2nd", "3rd") on a team plate.
        void OrderBadge(Canvas &canvas, s32 x, s32 y, int order);

        // Buttons. Primary = gold with dark text; secondary = dark plate with white text.
        // Both draw their button glyph on the left and register a tap area that acts as `button`.
        void PrimaryButton(Canvas &canvas, const Rect &r, Button button, const std::string &label);
        void SecondaryButton(Canvas &canvas, const Rect &r, Button button, const std::string &label);

        // A row of prompts along the bottom-left, A first and B last (button audit rule).
        struct Prompt { Button button; const char *label; };
        void PromptRow(Canvas &canvas, s32 x, s32 y, const Prompt *prompts, int count);

        // The same chips as one row centred on cx (the mockups' crow(): button hints under a card,
        // 16 px apart). Returns the row's width.
        s32 CentredPromptRow(Canvas &canvas, s32 cx, s32 y, const Prompt *prompts, int count);
        s32 PromptRowWidth(const Prompt *prompts, int count);

        // Text that sits on the field (not on a panel): a flat translucent navy backing, no blur
        // (header subtitles, the "closes by itself" note under a card). `x` is the
        // left edge (Align::Left), centre (Center) or right edge (Right); `cy` the vertical centre.
        // Returns the backing's width.
        s32 FieldLabel(Canvas &canvas, s32 x, s32 cy, const std::string &text, s32 lineH = 6,
                       Align align = Align::Left, Color color = Rgb(0xE4, 0xF2, 0xFF));
        // The screen header at the 48 px margin: HeaderTab, then `sub` as a FieldLabel beside it
        // (a title and its subtitle); sub may be empty.
        void Header(Canvas &canvas, const std::string &label, const std::string &sub, Mode mode);

        // A countdown ring (invite Time Left): `left` of `total` seconds, number in the middle.
        void CountdownRing(Canvas &canvas, s32 cx, s32 cy, s32 radius, int left, int total);
        // A step line for a card of steps: done (green tick), active (progress 0..1 bar; < 0 none), or
        // pending. `r` is the step's line (the mockup's 40 px dot height); rows are MY(76) apart.
        enum class Step : u8 { Pending, Active, Done };
        void StepRow(Canvas &canvas, const Rect &r, Step state, const std::string &text, float progress);

        // Label / value rows in a details card (NATURE  Calm). Returns the next y.
        s32 DetailRow(Canvas &canvas, s32 x, s32 y, s32 w, const std::string &label, const std::string &value);
        // A move pill in its type colour.
        void MovePill(Canvas &canvas, const Rect &r, int type, const std::string &name);
    
        // --- Added with StyleD.cpp (mockup screens 01-03, 12) ---

        // The mockups are 1920 x 1080 renders of the 400 x 240 view: their pixels to ours.
        constexpr s32 MX(s32 v) { return (v * 400 + 960) / 1920; }
        constexpr s32 MY(s32 v) { return (v * 240 + 540) / 1080; }

        constexpr Color Navy      = Rgb(0x0B, 0x15, 0x30);        // the ink outline round every shape
        constexpr Color ChipFill  = Rgb(0x14, 0x18, 0x2B);        // prompt chips, dark status chips
        constexpr Color LabelBlue = Rgb(0x9F, 0xD8, 0xFF);        // section labels
        constexpr Color SubText   = Rgb(0xBF, 0xE6, 0xFF);        // secondary lines ("Rank 22")
        constexpr Color PendingInk = Rgb(0x9F, 0xB8, 0xD8);       // a step not reached yet

        // Text in the kit's sizes: `lineH` is the line height in canvas pixels (the host draws it at
        // display resolution, shrunk to fit `box` if wider). Outlined in Navy unless `outline` is
        // false. Returns the width it expects to use (an estimate: the host's font decides).
        s32 Label(Canvas &canvas, const std::string &text, const Rect &box, s32 lineH, Color color,
                  Align align = Align::Left, bool outline = true);
        s32 LabelWidth(const std::string &text, s32 lineH);

        // A round white button badge (A, B, X, Y; SELECT and friends as a short pill), centred on
        // (cx, cy), `h` tall, in the player's glyph family. Returns its width.
        s32 ButtonBadge(Canvas &canvas, s32 cx, s32 cy, s32 h, Button button);
        s32 ButtonBadgeWidth(Button button, s32 h);

        // One prompt chip (the mockups' "L Party"): dark pill, badge, label. Registers a tap area.
        // Returns its width. PromptRow lays these out with a gap.
        s32 PromptChip(Canvas &canvas, s32 x, s32 y, Button button, const std::string &label);
        s32 PromptChipWidth(Button button, const std::string &label);
        constexpr s32 ChipH = 12;   // mockup .chip is ~10; 12 keeps the 10 px badge text readable on the host (Thor, 17 Dec)

        // Line glyphs for the action plates and the error card (mockup icon set).
        enum class Glyph : u8 { Battle, Trade, Link };
        void DrawGlyph(Canvas &canvas, Glyph glyph, float cx, float cy, float size, Color color);

        // --- Entrances (UI/Entrance.hpp) ---
        // Menu Motion now (Settings::menuMotion).
        Entrance::Motion CurrentMotion(void);
        // The screen's page tag, with how it replaces the screen before under Menu Motion.
        void Page(Canvas &canvas, u16 id);
        // Starts element group `id` (up to the next Enter / Group call), entering from `from`
        // `delayMs` after the screen (or the modal it belongs to) appears: the mockups' kinds r, l,
        // u, d and delays (BUILD-SPEC §5). Reduced and Off start no group: the elements come with
        // the page. EndGroup: the elements after it enter with nothing.
        void Enter(Canvas &canvas, u16 id, Entrance::From from, u32 delayMs);
        inline void EndGroup(Canvas &canvas) { canvas.Group(0); }

        // A gold progress bar on a dark track. `tag` != 0: the host eases the fill to its new width
        // over `ms` (for a card redrawn once a second).
        void ProgressBar(Canvas &canvas, const Rect &r, float progress, u16 tag = 0, u16 ms = 0);
        // The step dot of StepRow on its own: green tick, gold, or empty ring.
        void StepDot(Canvas &canvas, float cx, float cy, float r, Step state);

        // --- Added for the cutscene skip overhaul (mockups in the design files) ---

        // The mockups' gradients: D NAVY / GOLD / TEAL / GREY, E's TEAL gem, a green gem, E's white
        // header pill (white to #E4F6F2).
        enum class Tone : u8 { Navy, Gold, Teal, Grey, ETeal, Green, Pill };
        // A plate in `tone` with the shapeSVG layers: hard 7 px drop, gradient, gloss, navy ink.
        // D: hex ends (tHex). capsule (E): the left end a point, the right end round.
        void TonePlate(Canvas &canvas, const Rect &r, Tone tone, bool capsule);
        // E's portrait gem: a flat-top hexagon (points left and right) centred on (cx, cy), half
        // width rx, half height ry; ink rim, hard drop, gradient, a thin white inner rim.
        void ToneGem(Canvas &canvas, float cx, float cy, float rx, float ry, Tone tone);
        // A round disc (D iconbase): ink rim, hard drop, gradient, gloss.
        void ToneDisc(Canvas &canvas, float cx, float cy, float r, Tone tone);

        // --- Battle kit (the switch prompt; battle/d-edge and battle/e-honeycomb) ---
        // The battle screens come in two looks behind the Battle/UI Style setting: D "Alola Edge"
        // (flags docked to the screen edge, slanted hex plates) and E "Hau'oli Honeycomb" (inset wavy
        // teal cards, capsule plates). Same calls, the look picks the outline.
        enum class Look : u8 { D, E };
        constexpr Color NameYellow = Rgb(0xFF, 0xE4, 0x5C);   // .msgt b: names in battle messages

        // The battle message card: D a flag docked to the left screen edge (blue to teal, stripes),
        // E a teal card inset from the edge (dots). `r` is the card's box (D: its x is the screen edge).
        void MessageCard(Canvas &canvas, const Rect &r, Look look);

        // A run of message text: plain runs white, `name` runs in NameYellow, laid out left to right
        // from (x, box.y) at `lineH`. Returns the width used. RichLineWidth measures without drawing.
        struct Run { std::string text; bool name = false; };
        s32 RichLine(Canvas &canvas, const Run *runs, int count, const Rect &box, s32 lineH);
        s32 RichLineWidth(const Run *runs, int count, s32 lineH);

        // A choice plate: Go is the command menu's green (POKeMON), Stay its pink (FIGHT).
        // D a slanted hex plate, E a capsule. The label is italic white on the plate's own ink, the
        // button badge sits at its right end; `selected` draws the gold frame, tagged `tag` so the host
        // glides it between the plates. No tap area: the screen maps taps to its own cursor (a tap on
        // a plate that isn't highlighted must not confirm the highlighted one).
        enum class Choice : u8 { Go, Stay };
        void ChoicePlate(Canvas &canvas, const Rect &r, Look look, Choice choice, const std::string &label,
                         Button button, bool selected, u16 tag = 0);
        // The label box inside a plate of this size (for fit checks).
        Rect ChoicePlateLabelBox(const Rect &r, Look look, Button button);
    }

    // The parts of the redesigned Options / Stars menu, in style D (Alola Edge: hex
    // plates, striped blue cards) or E (Hau'oli Honeycomb: capsules, round teal cards, white pill
    // tabs), from the approved mockups (the design files). Same calls for both looks, so
    // the menu follows the Battle/UI Style setting. Coordinates are the 400 x 240 canvas (StyleD::MX/MY
    // convert the mockups' 1920 x 1080 pixels). Kept in StyleD.cpp to share its shape helpers.
    namespace MenuKit
    {
        enum class Look : u8 { D, E };
        // ui_style: 0 current, 1 D, 2 E. These menus have no older look, so "current" draws D.
        inline Look FromSetting(u8 uiStyle) { return uiStyle == 2 ? Look::E : Look::D; }

        // The header (D: a hex plate; E: a white pill with a dot) and a small tag beside it ("X menu").
        void Header(Canvas &canvas, Look look, const std::string &title, const std::string &tag);
        // One category tab, as wide as its label; `on` the current one. Returns its width.
        s32 TabWidth(Look look, const std::string &label);
        void Tab(Canvas &canvas, Look look, s32 x, s32 y, const std::string &label, bool on);
        // A setting row's plate (gold when selected; the game's own rows a little darker).
        void RowPlate(Canvas &canvas, Look look, const Rect &r, bool selected, bool game);
        // The value box at a row's right: ◀ value ▶, an arrow only where the value can still move.
        void ValueBox(Canvas &canvas, Look look, const Rect &r, const std::string &value, bool left, bool right, bool selected);
        // A group heading in the list ("SHINY LOOKS"), and the help card's small caps lines.
        void Heading(Canvas &canvas, Look look, s32 x, s32 y, s32 w, const std::string &text);
        // The help card on the right (inside the 60/1860 safe area).
        void HelpCard(Canvas &canvas, Look look, const Rect &r);
        // A badge pill: EXPERIMENTAL / NEW / NEXT SCREEN / RESTART / GAME / LIVE. Returns its width.
        enum class Badge : u8 { Experimental, New, Next, Restart, Game, Live };
        s32 BadgeWidth(const std::string &text, s32 h);
        s32 DrawBadge(Canvas &canvas, s32 x, s32 y, s32 h, Badge badge, const std::string &text);
        // A choice line in the help card (the current one ticked) and a label / value line.
        void Choice(Canvas &canvas, Look look, const Rect &r, const std::string &text, bool ticked);
        void InfoRow(Canvas &canvas, Look look, const Rect &r, const std::string &key, const std::string &value, bool tick = false);
        // A Quick tile: title, line under it, and its button combo ("R + Y") if any.
        void Tile(Canvas &canvas, Look look, const Rect &r, const std::string &title, const std::string &sub,
                  const std::string &combo, bool selected, int icon);
        // A Quick tile's pictogram (0 save, 1 PC, 2 photo, 3 reset, 4 bottom screen, 5 settings file),
        // s = half its size, in `c`.
        void QuickIcon(Canvas &canvas, int icon, float cx, float cy, float s, Color c);
        // A filled ellipse (radii rx, ry).
        void Disc(Canvas &canvas, float cx, float cy, float rx, float ry, Color c);
        // The key combo badge ("R + Y"), top-left at (x, y), 30 mockup px high.
        float ComboBadgeWidth(const std::string &combo);
        void ComboBadge(Canvas &canvas, float x, float y, const std::string &combo);
        // A button's badge (white, ink ring, its name in the menu font), its width at height h.
        float ButtonW(Theme::Button b, float h);
        void ButtonGlyph(Canvas &canvas, float cx, float cy, float h, Theme::Button b);
        // A footer chip ("A Change") with (x, y) its top-left; returns its width. And the touch hint,
        // right-aligned at `right`.
        float FooterChipWidth(Theme::Button b, const std::string &label);
        float FooterChip(Canvas &canvas, float x, float y, Theme::Button b, const std::string &label);
        float HintChip(Canvas &canvas, float right, float y, const std::string &text);
        // The list's scroll bar: `first` and `shown` of `total` entries.
        void ScrollBar(Canvas &canvas, const Rect &track, int first, int shown, int total);
        // The palette's text colours for the look.
        Color HeadingInk(Look look);

        // --- Menu text (owner, 19 Dec: "every part of the menu should fit ... on both font
        // options"). Every word in these menus is the mockups' CSS text (BUILD-SPEC §5, sizes in 1080p
        // px) drawn by the host from OpText2 in the player's font, Nunito or the game's own (ui_font),
        // and measured here in that same font. Boxes are canvas px; a text is centred on its capitals
        // and only shrinks if it would not fit (the layout test makes sure nothing in English does). ---
        using TextStyle = Design::Style;
        TextStyle TxTab(bool on);                      // S 24 italic 1000, white O2.6 (dimmer when off)
        TextStyle TxLabel(bool gold);                  // S 28 italic 1000, white O2; on gold #3A2400
        TextStyle TxValue(bool gold);                  // S 25 1000, white O2; on gold #3A2400
        TextStyle TxCrumb(Color c);                    // S 20 1000, letter-spacing 1.5 (Nunito only)
        TextStyle TxCardTitle(float size);             // S 40 / 34 italic 1000, white O3
        TextStyle TxBody(Color c);                     // S 24 800, line height 1.36
        TextStyle TxBadge(Color c);                    // S 17 1000, upright, no outline
        TextStyle TxChip(void);                        // S 22 900, white (footer chips, the touch hint)
        TextStyle TxTileName(bool gold);               // S 32 italic 1000, white O2; on gold #3A2400
        TextStyle TxTileText(bool gold);               // S 22 900, #E4F2FF; on gold #5A3A00
        TextStyle TxHeader(Color ink);                 // S 36 italic 1000, white O3 in the header's ink
        TextStyle TxQuestion(void);                    // S 34 italic 1000, white O3
        TextStyle TxButton(bool gold);                 // S 32 italic 1000, white O2; on gold #3A2400
        // A text's width in canvas px, as the host lays it out in the current font.
        float TextW(const std::string &text, const TextStyle &style);
        // The text in the box (canvas px), centred on its capitals; shrunk only if wider than the box.
        // `box` is the box this text belongs in (its pill, chip, tab...): the layout test checks it.
        // Returns the drawn width.
        float Text(Canvas &canvas, const std::string &text, float x, float y, float w, float h, const TextStyle &style,
                   Align align, int container = -1);
        inline float Text(Canvas &canvas, const std::string &text, const Rect &box, const TextStyle &style, Align align,
                          int container = -1)
        {
            return Text(canvas, text, (float)box.x, (float)box.y, (float)box.w, (float)box.h, style, align, container);
        }
        // Lines of at most `w` canvas px (words kept whole; a word wider than the line is shrunk).
        std::vector<std::string> WrapLines(const std::string &text, float w, const TextStyle &style, int maxLines);
        // The lines at `step` canvas px apart from (x, y); returns how many.
        int TextBlock(Canvas &canvas, const std::string &text, float x, float y, float w, float step, const TextStyle &style,
                      int maxLines);
        // Layout log for the host tests: every text (its box, natural width and size) and every
        // part a text must keep clear of (badges, pills, toggles, pips, chips) while it is on.
        struct LoggedText { std::string text; float x, y, w, h, natural, em; int container; float inkX, inkW, inkY, inkH; };
        struct LoggedBox { float x, y, w, h; int id; const char *what; };
        void LayoutLog(bool on);
        const std::vector<LoggedText> &LoggedTexts(void);
        const std::vector<LoggedBox> &LoggedBoxes(void);
        int LogBox(float x, float y, float w, float h, const char *what);   // its id (-1 while off)
        // A dialog shades everything drawn so far: the log starts again from it.
        void LayoutCover(void);

        // --- Style D "Edge Bloom" (the design files). Our own
        // hibiscus / plumeria drawings (the design files' flora.js), vector only: no slices, no game art.
        // Coordinates are canvas pixels unless a name says mockup pixels. ---
        enum class Flower : u8 { Hibiscus, Plumeria };
        // Category colours (BUILD-SPEC §3), by SettingsMenu::Tab: Quick, Display, Battle, Gameplay, Language, Experimental.
        Color CategoryColor(int tab);
        // FLORA.petal: tip up, `len` long from tip to base, centred on (cx, cy), turned `deg` clockwise.
        void Petal(Canvas &canvas, float cx, float cy, float len, float deg, Color fill, bool ink);
        // A full-colour flower of radius r. `open` 0..1 unfurls it (0 draws nothing).
        void Bloom(Canvas &canvas, Flower kind, float cx, float cy, float r, float open, float deg);
        // The sparse line-flower watermark (FLORA.pattern) inside `r`, white at `alpha`.
        void FlowerPattern(Canvas &canvas, const Rect &r, Flower kind, u8 alpha, int seed);
        // Header plate at (48, 48) 544 x 72 with medallion, title, crumb and its bloom (box at (514, 28)).
        // stars: the orange Stars plate with the plumeria; else the magenta Options plate with the hibiscus.
        void BloomHeader(Canvas &canvas, bool stars, const std::string &title, const std::string &crumb, float bloomOpen, s32 dy);
        // The help card / dialog (category bar along the top) and the right dock (runs off the edge).
        // pattern = false: no faint flower pattern or silhouette (behind a dimmed dialog: the HD slot).
        void BloomCard(Canvas &canvas, const Rect &r, Flower kind, Color bar, bool pattern = true);
        void BloomDock(Canvas &canvas, const Rect &r, Flower kind, bool pattern = true);
        // A hex tab (points 0.3 h) with the category bar along its bottom.
        void BloomTab(Canvas &canvas, float x, float y, float w, float h, const std::string &label, Color cat, bool on, float size);
        // A list row: D's corner cuts and the category bar; selected: gold with petal scoops and a petal.
        void BloomRow(Canvas &canvas, const Rect &r, Color cat, bool selected, bool game);
        // The value pill (r = h / 2); an arrow only where the value can still move.
        void BloomPill(Canvas &canvas, const Rect &r, const std::string &value, bool left, bool right, bool gold);
        // Pips: one hollow petal per value ending at `right`, the current one pink and bigger.
        void PetalPips(Canvas &canvas, float right, float cy, int count, int value, bool gold);
        // Off / On track with the plumeria knob; `slide` 0 (off) .. 1 (on).
        void PetalToggle(Canvas &canvas, const Rect &track, float slide, bool gold);
        // The section line / group heading: a petal in the category colour, the text, a rule to `right`.
        // (x, y): the petal's 24 px box; the text is centred on it. Returns the text's right end.
        float PetalHeading(Canvas &canvas, float x, float y, float right, Color cat, const std::string &text, bool rule, Color colour);
        // A Quick tile (navy, coloured bar, medallion disc); selected: gold with petal scoops.
        void BloomTile(Canvas &canvas, const Rect &r, Color cat, const std::string &title, const std::string &sub,
                       const std::string &combo, bool selected, Flower kind, int icon);
        // Mockup px to canvas px on the whole 16:9 picture (OpWide), uniform 4.5.
        float WX(float x);
        float WY(float y);

        // Menu Motion (BUILD-SPEC §8). motion: 0 Full, 1 Reduced, 2 Off.
        // `s` = seconds since the event (cursor move, menu open). Results 0..1.
        float CursorBloom(u8 motion, float s);
        float HeaderBloom(u8 motion, float s);
        // Entrance travel left: 1 at the start, 0 once arrived; always 0 for Reduced / Off (no travel).
        float Travel(u8 motion, float s, float delay, float dur, bool back);
    }
}
}
