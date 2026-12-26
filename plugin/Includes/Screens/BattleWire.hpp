#pragma once

// The game's battle data fed to the D / E battle screens (Screens/BattleHud.hpp)
// that BattleHud draws: the doubles target hexes' HP and icons, the HP plates and
// the battle message flag, and the foe party rail. Pure code (no CTRPF): BattleScreen.cpp copies
// what it already reads (its `Plate`s, the battle records, the game's message lines) into these
// plain structs, and tests/ checks the mapping with stand-in data.
//
// Nothing here reads memory. Where the game's own side of a mapping is not yet checked on a device,
// the value goes through one named constant (marked DEVICE CHECK), and the screen falls back to a
// safe look until it is (no gauge, no icon, no rail, the stock plates).

#include <cstdint>
#include <string>
#include <vector>

#include "BattleRules.hpp"
#include "Screens/BattleHud.hpp"

namespace OneScreen
{
namespace Screens
{
namespace Wire
{
    using UI::u8;
    using UI::u16;
    using UI::u32;
    using UI::s32;

    // The HUD's plates: 0 the player, 1 the foe, 2 the player's second (doubles), 3 the foe's second
    // (doubles, SOS). BattleScreen.cpp PlateCount.
    constexpr int Plates = 4;

    // One HUD plate as BattleScreen keeps it (its `Plate`), the parts these screens use.
    struct PlateData
    {
        bool valid = false;
        u32 record = 0;          // the battle record it was read from (BattleMon::address), 0 none
        std::string name;        // what the plate shows
        std::string said;        // what the game's text calls it (the player's own: the nickname)
        u8 level = 0, gender = 2;
        u16 hp = 0, maxHp = 0;   // hp: what the plate shows now (it follows the game's own bar)
        u16 lagHp = 0;           // the white lag bar's HP while it shows (LagHp), 0 none
        s32 exp = -1;            // the player's: 0..1000, -1 none
        u16 icon = 0;            // UI/IconService index, 0 none
        u8 types[2] = { 0xFF, 0xFF };   // the foe's types (E's pills; 0xFF none)
        // The marks (Hud::HpPlate's): the game's status condition (0 none, 1 PAR .. 5 PSN), the rest as
        // the Current look's plates show them.
        u32 status = 0;
        u8 pokerus = 0;          // PK7 0x2B: shown while infected (the low four bits)
        bool shiny = false, hiddenAbility = false, caught = false;
        std::int8_t stages[7] = {};
    };

    // --- Doubles target hexes ---

    // The plate read from battle record `record`; -1 none (or record 0).
    int PlateForRecord(const PlateData plates[Plates], u32 record);
    // A target hex's gauge and icon. The hex already names the Pokemon of its slot's battle record
    // (TargetRecord, MakeTargetSlot), so its HP comes from that same record: from the plate read from
    // it when one is up (its HP follows the game's bar, its icon is loaded), else the record's own HP
    // and no icon. No record: 0 / 0 (no gauge, an empty disc).
    struct TargetVitals
    {
        u16 hp = 0, maxHp = 0, icon = 0;
        int plate = -1;          // the plate used, -1 none
    };
    TargetVitals TargetFromPlates(const PlateData plates[Plates], u32 record, u16 recordHp, u16 recordMaxHp);

    // --- HP plates ---

    // How plate i is drawn: the stock HD plate, the minimal strip (battle_size minimal, Battle Royal),
    // or the D / E plates, singles or doubles (its side has two plates up).
    enum class PlateDraw : u8 { Stock, Minimal, Single, Double };
    PlateDraw PlateDrawFor(bool styled, bool minimal, bool sideHasTwo);
    // DEVICE CHECK: which doubles row (0 the upper, 1 the lower; BUILD-SPEC §1 "Doubles (04)") each
    // plate takes. Inferred: the first foe (plate 1) on top, the player's first (plate 0) at the
    // bottom, where its singles plate sits. Should match the field and the target hexes' sides.
    constexpr int DoublesPlateRow[Plates] = { 1, 0, 0, 1 };
    inline bool PlateIsFoe(int plate) { return plate == 1 || plate == 3; }
    // The layer's area for a D / E plate (screen, 400 x 240). `rail`: the party rail is drawn with it.
    UI::Rect StyledPlateArea(int plate, PlateDraw draw, bool rail, Hud::Look look = Hud::Look::D);
    // The plate as the D / E drawing takes it. The fill and the HP numbers follow the shown HP, which
    // drains with the game's own bar; the white lag bar is at lagHp (LagHp below).
    Hud::HpPlate HudPlate(const PlateData &p);
    // §2 "HP drain": the lag bar holds where the drain started, then follows down to the new
    // HP 0.85 s after the drain started, over 0.45 s (the player's plates: 0.75 s, over 0.4 s);
    // inOutCubic, as the mockup's render(). `since`: seconds since the shown HP started to drain. 0 once
    // it has reached `to` (the bar goes). The fill itself keeps following the game's own bar.
    struct LagTiming { float delay, duration; };
    LagTiming LagFor(bool foe);
    u16 LagHp(u16 from, u16 to, float since, bool foe);
    bool LagFollowing(float since, bool foe);   // the lag bar has not yet reached the new HP
    // Whose bar one of the game's own HP gauges is, by its middle on the top screen (y up): the foes' at
    // the top; the player's at the bottom left, where a Battle Royal has a foe at the bottom right.
    inline bool GaugeIsFoe(float x, float y) { return y >= 0.f || x >= 80.f; }
    // A plate's HP has dropped in the battle data, which has it before the move is even shown (`waited`
    // frames ago). True: the plate may show it now, as that side's own bar in the game has moved, or the
    // turn is over (the menu is back). With no bar to watch, after 4 s.
    inline bool HpDropShows(bool barMoved, bool barSeen, u32 waited, bool menuUp)
    {
        return barMoved || menuUp || waited > (barSeen ? 1800u : 240u);
    }
    // Whether the rail goes with this plate: the player's on plate 0, the foe's on plate 1 (singles)
    // or on the lower foe row (doubles).
    bool RailWithPlate(int plate, PlateDraw draw);

    // --- Party rails ---

    struct RailMon
    {
        bool present = false;    // a Pokemon in this party slot (a record with a species)
        bool egg = false;        // an Egg: can't battle; the game's ball row shows it as an empty slot, no HP
        u16 hp = 0, maxHp = 0;
        u8 status = 0;           // the battle's condition (BattleMon::status), 0 none
        u8 teamIndex = 0xFF;     // BattleMon::partyIndex (record +0x19), for the order check
    };
    Hud::Ball BallFor(const RailMon &m);
    // DEVICE CHECK: the foe rail's order. The battle records of the foe's side (client 1) are read in
    // the order the battle keeps them; whether the game's own ball row is in that order or by the
    // records' team index (+0x19) is not checked. False: the records' order.
    constexpr bool FoeRailByTeamIndex = false;
    // Six balls from up to six party slots (missing ones empty). Returns how many slots there were
    // (0: no rail).
    int RailBalls(const RailMon *mons, int count, Hud::Ball out[6], bool byTeamIndex = false);
    // The foe party is known only for one trainer facing the player (singles or doubles), as the
    // battle records hold it: not in wild battles (the side holds SOS callers and their history), Multi
    // battles (two trainers a side) or the Battle Royal.
    bool FoeRailKnown(BattleKind kind, bool multi);
    // The foe rail is opt-in, on the one Opponent Party switch ([battle]
    // opponent_party; off by default: the owner-approved mockup has it off, "too cluttering"). Off: no
    // balls (count 0, the plate's layer without the rail). The foe party is still read (the device-check
    // log), only not drawn.
    int FoeRailBalls(bool optIn, const RailMon *mons, int count, Hud::Ball out[6]);

    // --- Classic: the slim strips (battle_size = minimal, and the player's in a Battle Royal) ---

    // The strips' widths (BattleScreen's MinimalArea, RoyalPlayerArea: short of the score medallion) and
    // their text inset on each side.
    constexpr s32 MinimalStripW = 172, RoyalStripW = 124, StripPad = 8;
    constexpr s32 StripShinyW = 14;     // the star after the name
    constexpr s32 StripNameMin = 32;    // the name's least room (screen px): a few letters and "..."
    // The name row: name, star, status and Pokerus pills, then the level at the right (6 px apart).
    struct StripNameRow
    {
        s32 nameBox = 0;                 // never below 0; min(StripNameMin, the name) or more unless the row itself is narrower
        bool status = false, pokerus = false;   // the pills still drawn
        bool fit = false;                // shrink the name into its box; false and wider: cut with "..."
        // The box handed to DrawText. A cut name is cut by the plugin font's measure but drawn in the HD
        // font, about 10 % wider: it gets nameBox * 10 / 11 so it ends inside nameBox, clear of the star and
        // pills. 0: not even "..." fits, nothing is drawn.
        s32 textW = 0;
        bool cut = false;                // the name is cut (textW < nameBox)
    };
    // `row`: right - left; `lvW` the level's box; `statusW` / `pokerusW` each pill with its 4 px gap (0:
    // none); `nameW` the name's measure as the host draws it (x 1.1). Short of room (less than StripNameMin,
    // or the name's own width when it is narrower), the Pokerus pill goes first (it does nothing in
    // battle), then the status pill; the star stays (shiny hunters rely on it).
    // A name is shrunk while it keeps 60 % of its width, narrower than that it is cut, as the player card's.
    // `dotsW`: "..." as the host draws it (x 1.1); a cut name in a box narrower than that is not drawn.
    StripNameRow StripNameLayout(s32 row, s32 lvW, s32 statusW, s32 pokerusW, bool shiny, s32 nameW, s32 dotsW = 0);

    // --- The game's command prompt (BattleScreen remembers it so it is never shown as a message) ---

    // `text` without the blanks at its end: spaces, line breaks and other control bytes, the no-break space
    // (U+00A0) and the full-width space (U+3000), the blanks BattleScreen's Inked skips.
    std::string TrimBlank(const std::string &text);
    // Whether the text asks: it ends in ? or the full-width ？ once trimmed.
    bool Asks(const std::string &text);
    // Whether `name` is in `text` as a whole name, not inside a longer word ("Mew" in "Mewtwo", an Egg's
    // German "Ei" in "kein"): a Latin letter or digit (accented ones too) or a katakana right before or
    // after it makes it part of a word. Kana particles, Hangul and Chinese follow a name with no space,
    // so there it is a plain find. An empty name is never in a text.
    bool NamesWhole(const std::string &text, const std::string &name);
    // One of the player's Pokemon in battle (never an Egg), as the prompt calls it: its nickname, and
    // under Illusion the name it shows as (else empty).
    struct PromptMon { std::string name, shownAs; };
    // Which of `mons` the text names whole, the longest name winning ("Mewtwo" over "Mew"); -1 none.
    int PromptNamed(const std::string &text, const PromptMon *mons, int count);
    // Whether the steady text in the box with the command menu up is the prompt (`text`: both lines). It
    // names one of `mons` whole and asks (? / ？), or, for the lines that end in ! or . (a Pokemon fond of
    // the player, Pokemon Refresh), names the one choosing (`chooser`, an index into `mons`) and first
    // came after the command menu opened (`sinceMenu`): never the turn's last message, still in the box
    // as the menu opens, though it may name the same Pokemon ("Mew's Attack rose!").
    bool IsCommandPrompt(const std::string &text, const PromptMon *mons, int count, int chooser, bool sinceMenu);
    // The prompts remembered: the two most recent distinct ones (doubles ask for each of the two in
    // turn), a new one replacing the older. Not filed by who is choosing: that answer can be stale
    // (a name inside the other's, Illusion, the last doubles battle) and filed one over the other.
    struct PromptMemory
    {
        std::string line[2][2];
        bool used[2] = {};
        u8 newest = 0;
        void Keep(const std::string &line1, const std::string &line2);
        bool Has(const std::string &line1, const std::string &line2) const;
        void Clear() { *this = PromptMemory(); }
    };

    // --- The battle message flag ---

    // The game's message, as the flag's runs: each name a plate's Pokemon is called in the text
    // (`said`, else `name`) is drawn in the name colour. `speaker`: the plate named first (its icon
    // goes in the disc), -1 none. Lines without ink (the game's blank box) are left out.
    struct MessageFlag
    {
        int lines = 0;           // 0: nothing to show
        std::vector<UI::StyleD::Run> text[2];
        int speaker = -1;
    };
    MessageFlag MessageRuns(const std::string &line1, const std::string &line2, const PlateData plates[Plates]);
    // Who a message can be about, kept through a battle: each plate's Pokemon as last read (the plates are
    // away during a move and at a level-up), and a party member the text names that has no plate.
    struct Talker { std::string name; u16 icon = 0; };
    void KeepTalkers(PlateData talkers[Plates], const PlateData now[Plates], const Talker *party, int partyCount, const std::string &text);
    // The flag laid out (§1 "Message flag"), capped beside the foe's plate when that is up.
    // `trayLeft`: the foe's marks begin there (Hud::TrayLeft); a long message shrinks to stay clear of them.
    Hud::Flag LayoutMessageFlag(const MessageFlag &m, u16 icon, Hud::Look look, bool foePlateUp, float trayLeft = 1920.f);
}
}
}
