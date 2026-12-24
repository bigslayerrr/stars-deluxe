#pragma once

// Battle screens D ("Alola Edge") and E ("Hau'oli Honeycomb") from the real mockup frames:
// the design files' BUILD-SPEC.md §1 (layout) and §2 (motion).
// D draws the mockups' slices (UI/Slices.hpp) when the host bundles them, else the StyleD kit
// look; E has no slices and no spec, so it is drawn with the kit in E's shapes (partial).
//
// Every number in the spec is a 1080p pixel; these functions take and lay out in those numbers
// and map them to the 400 x 240 screen at the end (Slices::SX / SY). Pure code (no CTRPF): the
// battle menu (BattleMenu.cpp) and the HUD plates (BattleScreen.cpp) call it; tests/ build it.

#include <cstdint>
#include <string>
#include <vector>

#include "UI/Raster.hpp"
#include "UI/StyleD.hpp"
#include "UI/Theme.hpp"

namespace OneScreen
{
namespace Screens
{
namespace Hud
{
    using UI::u8;
    using UI::u16;
    using UI::u32;
    using UI::s32;
    using Look = UI::StyleD::Look;
    using Run = UI::StyleD::Run;

    // --- Motion (battle/lib.js) ---
    float OutCubic(float t);
    float OutQuint(float t);
    float InCubic(float t);
    float InOutCubic(float t);
    float OutBack(float t, float s = 1.5f);
    inline float OutBackSoft(float t) { return OutBack(t, 0.9f); }
    // k(t, a, d, ease): 0 before a, 1 after a + d.
    float K(float t, float a, float d, float (*ease)(float));
    // The press envelope (0..1): up over `up` s, held until `hold` s, down over `down` s.
    float Envelope(float t, float up = 0.05f, float hold = 0.15f, float down = 0.1f);

    // Times a screen's motion is drawn at, in seconds (negative: not yet / none). `shown`: since
    // the page came up; `cursor`: since the cursor last moved (from `from` to the cursor);
    // `press`: since A was pressed on it. `reduced`: [display] menu_motion = reduced (no slides,
    // no lean travel or pull-back: fades only, at the same times).
    struct Clock
    {
        float shown = 100.f;
        float cursor = 100.f;
        int from = -1;
        float press = -1.f;
        bool reduced = false;
    };
    // While any motion of this kind of screen is still running (redraw every frame until false).
    bool SwitchPromptMoving(const Clock &c);
    bool CommandsMoving(const Clock &c);
    bool MovesMoving(const Clock &c, float fightPress);

    // Selection weight of item `i` (0..1): the cursor's glide (0.14 s outCubic).
    float SelWeight(const Clock &c, int i, int cursor);

    // --- Text in 1080p sizes ---
    s32 LineH(float size);                          // the kit's text height for CSS size S
    enum class Cut : u8 { Bold, Italic, Medium };   // wght 1000, italic 1000, 900 (Edge's type)
    float TextW(const std::string &text, float size, Cut cut = Cut::Bold);  // width, 1080p
    float RunsW(const std::vector<Run> &runs, float size);
    // `text` with its left edge at `left` and its middle at `midY` (1080p), white unless `color`,
    // outlined in `ink`. maxW > 0: shrunk by the host to fit. Returns the width it uses.
    float Text(UI::Canvas &canvas, const std::string &text, float left, float midY, float size, UI::Color color,
               UI::Color ink, float alpha = 1.f, float maxW = 0.f, UI::Align align = UI::Align::Left,
               Cut cut = Cut::Bold);
    float RichText(UI::Canvas &canvas, const std::vector<Run> &runs, float left, float midY, float size, float alpha = 1.f);

    // A button-hint chip (chip_44): face + label; `x` its left edge, `y` its top (1080p). Width.
    float ChipW(const std::string &label);
    float Chip(UI::Canvas &canvas, float x, float y, UI::Theme::Button button, const std::string &label, float alpha = 1.f, bool taps = true);

    // --- Message flag (D: §1 "Message flag", "Two-line message flag"; E: the wave card) ---
    struct Flag
    {
        int lines = 1;
        std::vector<Run> text[2];
        float size = 33.f;      // S (shrinks for long two-line text, minimum 26)
        float W = 0.f;          // the flag's width (D), from screen x 0
        bool fits = true;       // W within 1400 at size >= 26 (two lines), else squeezed
        u16 icon = 0;           // the game's icon for the disc (UI/IconService index), 0 none
    };
    Flag LayoutFlag(const std::vector<Run> *lines, int count, Look look);
    // The flag's bounding box on screen (400 x 240) at rest.
    UI::Rect FlagBox(const Flag &f, Look look);
    // Drawn slid `dx` (1080p) at `alpha`; its text at `textAlpha`, slid `textDx`.
    void DrawFlag(UI::Canvas &canvas, const Flag &f, Look look, float dx = 0.f, float alpha = 1.f,
                  float textAlpha = 1.f, float textDx = 0.f);
    // The switch prompt's flag at time c (§2: in at 0.20, text from 0.32; out after the press).
    void DrawSwitchFlag(UI::Canvas &canvas, const Flag &f, Look look, const Clock &c);
    // A battle message's flag at time c.shown since the message came (§2 "message in": 0.45 s
    // outBackSoft from -(W + 80), the text fading in 0.12 s later over 0.3 s, sliding 24 px). `enter`
    // false: the flag is already up (the next message of a run): it stays, only the new text fades in
    // (DrawMessageSwap draws the full "next message" when the previous flag is known).
    bool MessageFlagMoving(const Clock &c);
    void DrawMessageFlag(UI::Canvas &canvas, const Flag &f, Look look, const Clock &c, bool enter = true, float at = 0.f);     // `at`: its left end, moved (outside battle: the picture's own edge)
    // §2 "next message" (0.45 s inOutCubic, s = its progress): the flag's width eases from
    // `from` to `to`, dipping by 60 sin(pi s); the disc squashes (scaleX |cos pi s|) and takes the new
    // icon at s 0.5 (the flag's one / two-line shape with it); the old text fades out by s 0.4, sliding
    // 20 px back; the new fades in over s 0.45-0.85, sliding 24 px. Reduced motion: the new shape at
    // s 0.5 (between the two texts' fades, at the same times), no width easing, squash or slide.
    float SwapWidth(float fromW, float toW, float s);
    void DrawMessageSwap(UI::Canvas &canvas, const Flag &from, const Flag &to, Look look, const Clock &c);
    // §2 "message out" (c.shown since the message went): 0.3 s inCubic to -(W + 80), its
    // opacity fading over the last two-thirds. Reduced motion: a 0.3 s fade where it stands.
    constexpr float MessageOutTime = 0.3f;
    bool MessageOutMoving(const Clock &c);
    void DrawMessageOut(UI::Canvas &canvas, const Flag &f, Look look, const Clock &c);
    // The widest a message flag may run while the foe's HP plate is up: its box, with the card's rim
    // and shadow, ends before the foe plate's box (x 1430). Inferred (the spec's flags are 640-962);
    // BUILD-SPEC gives no cap for the battle message flag (its 1400 is the switch prompt's two-line
    // shrink point, shown with the foe plate hidden), so it stays until the device pass.
    constexpr float FlagBesidePlateW = 1380.f;
    // Cap a laid-out flag at `maxW` (its text is squeezed by the host to fit).
    void CapFlag(Flag &f, float maxW);

    // --- Switch prompt plates (§1 "Choice plates") ---
    // `next`: the same two plates as "Use next Pokemon?": the second is Run, no B, and they stay until the game has
    // the answer (`waiting`: the other one dims). `quiet`: a note stands where "A Choose" is.
    struct SwitchLabels { std::string plate[2], choose; bool next = false, waiting = false, quiet = false; };
    struct SwitchPlates
    {
        float size[2] = { 40.f, 40.f };   // label S (shrunk past 360 wide)
        bool fit[2] = { true, true };
        float chipX[2] = {}, chipW[2] = {};   // 0 the A chip, 1 the B chip (left edges)
    };
    SwitchPlates LayoutSwitchPlates(const SwitchLabels &labels);
    UI::Rect SwitchPlatesBox(Look look = Look::D);   // the plates and chips area on screen (the menu layer)
    void DrawSwitchPlates(UI::Canvas &canvas, const SwitchLabels &labels, Look look, int cursor, const Clock &c);
    // Which plate (0, 1) is under screen point (x, y); -1 none.
    int SwitchPlateAt(s32 x, s32 y, Look look = Look::D);

    // --- Command select (§1 "Commands"): 0 Fight, 1 Bag, 2 Pokémon, 3 Run (BattleCommand order) ---
    // `off`: the button does nothing in this battle (Run from a trainer, a Bag that isn't there): it is
    // drawn faint, as a target that can't be picked is.
    struct CommandLabels { std::string label[4]; bool off[4] = {}; };
    CommandLabels CommandTr(void);
    UI::Rect CommandBox(Look look = Look::D);
    float CommandLabelSize(int i, const std::string &label);   // S, shrunk to the button's width
    void DrawCommands(UI::Canvas &canvas, const CommandLabels &labels, Look look, int cursor, const Clock &c,
                      bool leaving = false);
    int CommandAt(s32 x, s32 y, Look look = Look::D);

    // --- Move select (§1 "Move plates", "Hints") ---
    struct MovePlate
    {
        std::string name;
        u8 type = 0xFF, category = 0xFF, effect = 0xFF;
        u8 pp = 0, maxPp = 0;
        // Z-Power on: 1 it becomes the Z-Move in `name` (a gold edge, no PP), 2 it has none (tinted).
        u8 z = 0;
    };
    // The power button beside the moves (battle-additions, Part 2): one kind at a time (the game never
    // offers two; checked on the Thor with Ultranecrozium Z, 21 Dec).
    struct PowerButton
    {
        u8 kind = 0;            // 0 none, 1 Mega Evolution, 2 Z-Power, 3 Ultra Burst
        std::string label;
        bool on = false;
        float since = 100.f;    // seconds since it was switched (0.12 s crossfade)
        float On(void) const;   // 0..1
    };
    bool PowerAt(s32 x, s32 y, Look look);      // a tap on it
    // effect: 0 none, 1, 2 super, 3 not very. `card`: how far the move's card is in (0 to 1), its own hints with it.
    struct MoveLabels { std::string effect[4], info, back, noZ, next, close; float card = 0.f; bool raised = false; };
    MoveLabels MoveTr(void);
    // In a Battle Royal the whole move list stands higher (`raised`), so the game's bar and medal at the lower
    // right stay in view: this far, 400 x 240 px on the screen at every Battle Size.
    float RoyalLift(Look look);
    UI::Rect MovesBox(Look look = Look::D);
    float MoveNameSize(const std::string &name, float room = 250.f);   // S, shrunk to the plate (18 at the least)
    void MoveHintsX(const MoveLabels &labels, float &info, float &back);   // the two chips' left edges
    // `fightPress`: seconds since FIGHT was pressed (< 0: unknown, the page time is used).
    void DrawMoves(UI::Canvas &canvas, const MovePlate *moves, int count, const MoveLabels &labels, Look look,
                   int cursor, const Clock &c, float fightPress, const PowerButton &power = PowerButton());
    int MoveAt(s32 x, s32 y, int count, Look look = Look::D);

    // --- Doubles target select (§1 "Doubles") ---
    struct TargetHex
    {
        std::string name;
        bool present = false, selectable = false, foe = false;
        bool lit = false;        // hit too, wherever the cursor is (a spread move)
        u16 hp = 0, maxHp = 0;   // 0 / 0: no gauge (not read for this slot)
        u16 icon = 0;
    };
    UI::Rect TargetBox(Look look = Look::D);
    // DEVICE CHECK: whether the game's target slot 0 (TargetRecord: client 1 record 1) is the
    // foe on the left of the field. Unverified in true doubles; true swaps the two foe hexes (and their
    // taps), not what each hex targets.
    constexpr bool TargetFoesMirrored = false;
    // Slot i (0, 1 foes left / right; 2, 3 the player's side) top-left, 1080p.
    void TargetHexAt(int slot, float &x, float &y);
    void DrawTargets(UI::Canvas &canvas, const TargetHex hex[4], Look look, int cursor, const Clock &c,
                     const std::string &pick, const std::string &back);
    int TargetAt(s32 x, s32 y, Look look = Look::D);

    // --- HP plates, gauges and party rails (§1 "Foe HP plate", "Player HP plate", "Gauge and rail") ---
    struct HpPlate
    {
        std::string name;
        u8 level = 0;
        u8 gender = 2;          // 0 male, 1 female, 2 none
        u16 hp = 0, maxHp = 0;
        float lag = -1.f;       // the lag bar's fraction (< 0: = the fill)
        int exp = -1;           // player: 0..1000, < 0 none
        u16 icon = 0;           // E: the box icon in the plate's gem (UI/IconService), 0 none
        u8 types[2] = { 0xFF, 0xFF };   // E: the foe's type pills (0xFF none)
        // The marks beside the plate and in its name row (battle-additions, Part 1).
        u8 status = 0;          // 0 none, 1 PAR, 2 SLP, 3 FRZ, 4 BRN, 5 PSN (badly poisoned too)
        bool shiny = false, hiddenAbility = false, pokerus = false, caught = false;
        std::int8_t stages[7] = {};      // Atk, Def, SpA, SpD, Spe, Acc, Eva: -6..6
    };
    // One pill of the tray beside a plate, in the mockups' px. `key` is the same for the same mark.
    struct TrayPill
    {
        u16 key = 0;
        const char *slice = nullptr;
        std::string text;
        float x = 0.f, y = 0.f, w = 0.f, h = 0.f;
        float size = 0.f;       // the letters' size when a translation is shrunk to the English word's width (0: the usual)
    };
    constexpr int TrayMax = 10;
    // The tray's pills; `row` -1 in singles, 0 / 1 in doubles; `rail`: the foe's party row is up.
    int PlateTray(const HpPlate &p, Look look, bool foe, int row, bool rail, TrayPill out[TrayMax]);
    // The foe trays' left edge (1920 with none): the message box keeps clear of it.
    float TrayLeft(const HpPlate &p, Look look, bool foe, int row, bool rail);
    bool SameMarks(const HpPlate &a, const HpPlate &b);
    // Marks that changed: what the plate showed before, and the seconds since (new pills fade in over
    // 0.15 s, gone ones out over 0.1 s, then the rest move up over 0.12 s; the HP bar's edge 0.15 s).
    struct TrayMotion { const HpPlate *was = nullptr; float t = 100.f; bool reduced = false; };
    constexpr float TrayMotionTime = 0.27f;
    // E (Honeycomb): the player's party row of icon gems with mini HP bars, in party order.
    struct PartyGem
    {
        bool present = false;
        bool egg = false;       // an Egg: its icon (the strip's egg icon), no HP bar and no fainted veil
        u16 icon = 0;           // 0: not loaded (the gem without an icon)
        u16 hp = 0, maxHp = 0;
    };
    enum class Ball : u8 { Empty, Ok, Status, Fainted };
    // Gauge colour blend by fraction f: which fills and how much of the second (crossfade 4 %).
    void GaugeFills(float f, const char *&first, const char *&second, float &mix);
    UI::Rect FoePlateBox(bool rail, Look look = Look::D);
    UI::Rect PlayerPlateBox(Look look = Look::D);
    // The plates' entrance (§2, the mockup's render()): where a plate, its rail and each ball
    // are `t` s after the battle's HUD first came up. Foe plate in at 0.20, the player's at 0.34, 0.5 s
    // outQuint from +560 / -620 px, opacity min(1, 3p); the player's rail at 0.55 and the foe's at
    // 0.35, 0.45 s outQuint from -300 / +300 px; ball i at 0.67 + 0.045 i (player) or 0.47 + 0.045
    // (5 - i) (foe), 0.32 s outBack, scale 0 -> 1 (the spec's spin is not drawn: the host does not
    // rotate slices). Reduced motion: no travel or pop, a fade (outCubic) at the same times.
    struct PlateMotion
    {
        float dx = 0.f, alpha = 1.f;          // the plate (name, level, gauge, numbers)
        float dy = 0.f;                       // E: the plates drop in (foe from -30, player from +30)
        float railDx = 0.f, railAlpha = 1.f;
        float ball[6] = { 1.f, 1.f, 1.f, 1.f, 1.f, 1.f };        // scale
        float ballAlpha[6] = { 1.f, 1.f, 1.f, 1.f, 1.f, 1.f };
    };
    PlateMotion PlateMotionAt(const Clock &c, bool foe, Look look = Look::D);
    constexpr float PlateEntryTime = 1.22f;   // the last ball settles (0.67 + 5 x 0.045 + 0.32)
    bool PlatesEntering(const Clock &c);
    void DrawFoePlate(UI::Canvas &canvas, const HpPlate &p, Look look, const Ball *rail, int railCount, float alpha = 1.f,
                      const PlateMotion *motion = nullptr, const TrayMotion &marks = TrayMotion());
    // `gems` (E with slices): the party row drawn instead of the rail's balls.
    void DrawPlayerPlate(UI::Canvas &canvas, const HpPlate &p, Look look, const Ball *rail, int railCount, float alpha = 1.f,
                         const PlateMotion *motion = nullptr, const PartyGem *gems = nullptr,
                         const TrayMotion &marks = TrayMotion());
    // `ringWhite` 0: no light ring (a status colours the edge instead).
    void DrawGauge(UI::Canvas &canvas, float x, float y, float w, float h, float inset, float frac, float lag, float alpha = 1.f,
                   float ringWhite = 1.f);

    // --- Doubles HP plates (§1 "Doubles (04)"; inner layout from the mockup's plate(), d-edge/index.html) ---
    // Row 0 / 1 on each side: foes `hp_foe_450x60` at (1470, 92) and `hp_foe_420x60` at (1500, 210);
    // the player's `hp_player_470x60` at (0, 866) and `hp_player_500x60` at (0, 986). Name and level
    // 46 px above the plate, the gauge inside, with HP numbers on the player's two (battle-additions, 21 Dec; no EXP). The
    // player's rail goes above row 0 (y 770), the foe's under row 1 (y 286).
    UI::Rect DoublesPlateBox(bool foe, int row, bool rail, Look look = Look::D);
    void DrawDoublesPlate(UI::Canvas &canvas, const HpPlate &p, Look look, bool foe, int row, const Ball *rail,
                          int railCount, float alpha = 1.f, const PlateMotion *motion = nullptr, const PartyGem *gems = nullptr,
                          const TrayMotion &marks = TrayMotion());

    // --- E (Honeycomb) from the design files' slice pack (their
    // BUILD-SPEC.md, 20 Dec): its geometry is used when the host draws slices; without them E keeps
    // its kit stand-in at D's places. ---
    bool HoneyGeom(Look look);
}
}
}
