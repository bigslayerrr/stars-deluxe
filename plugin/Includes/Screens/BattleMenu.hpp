#pragma once

// Native battle menu (P2-1, W7-1): the top-screen version of the game's
// battle command menu, move list, Pokémon list, Bag and questions. This
// header is the pure part, with no CTRPF dependency, so tests/ can build it
// on the PC: menu state, input, the steps that carry a choice out, and
// drawing. Screens/BattleScreen.cpp feeds it the battle state (RE1) and
// names (RE2) once per frame and starts the actions it asks for.
//
// The menu follows the game: each page shows while the matching game screen
// is up on the hidden bottom screen, and a choice is carried out by tapping
// the game's own buttons (ActionQueue.hpp: battle-fight ... battle-moves-back,
// and single taps for the Pokémon list, the Bag and the questions), one step
// at a time, looking at the game again after each.

#include "Screens/BattleFastInput.hpp"
#include <string>
#include <vector>
#include "BattleRules.hpp"

#include "UI/Raster.hpp"
#include "Settings.hpp"

namespace OneScreen
{
    namespace UI { struct Image; }
}

namespace OneScreen
{
namespace Screens
{
    using UI::u8;
    using UI::u16;
    using UI::u32;
    using UI::s32;

    // What the game's bottom screen shows in battle (BattleMenu in
    // Battle.hpp, same order; mirrored so this builds on the PC).
    enum class GameMenu : u8 { None, Command, Moves, Pokemon, Bag, Other, PokemonPage, Question, Target };

    // One move as the menu shows it. type and effect come from the game's
    // move list (0xFF if unknown; the plugin fills type from the game's move
    // table when the list isn't up); effect: 0 no effect, 1 effective,
    // 2 super effective, 3 not very effective (docs/RE1-battle.md).
    struct MoveRow
    {
        u16 move = 0;
        std::string name;
        std::string description;
        u8 type = 0xFF;
        u8 effect = 0xFF;
        u8 pp = 0, maxPp = 0;
        u8 power = 0, accuracy = 0; // raw move-table values; accuracy 101 = never misses
        bool spread = false;
        u8 category = 0xFF;        // 0 status, 1 physical, 2 special; 0xFF unknown
        u8 target = 0xFF;          // the move table's target kind (MoveTargetKind); 0xFF unknown
        std::string typeName;   // the game's name for the type, if known (else TypeName)
    };

    // One Pokémon of the battle party, in battle order (slot 0 = in battle),
    // which is the order of the game's Pokémon list and of the Bag's
    // "Which Pokémon...?" column.
    struct BattlePartyMon
    {
        std::string name;       // nickname if known, else the species
        std::string species;
        u8 level = 0;
        u16 hp = 0, maxHp = 0;
        u32 status = 0;         // PK7 status word (PartyStatusName)
        std::string item;       // held item, empty if none
        u16 itemId = 0;         // its item ID, 0 if none
        bool egg = false;
        bool shiny = false, hiddenAbility = false;
        u16 icon = 0;           // the game's icon (UI/IconService), 0 none
        bool iconReady = false;
        // The D / E panel (BattlePanelStyled.hpp) only: 0 male, 1 female, 2 none; its first type; its
        // held item's icon (the Pokemon under the cursor).
        u8 gender = 2, type = 0xFF;
        const UI::Image *itemIcon = nullptr;
    };

    // The D / E panel's Summary of one party Pokemon. Filled while its menu or Summary is open.
    struct BattleSummary
    {
        struct Move { u16 id = 0; std::string name; u8 type = 0xFF, category = 0xFF, pp = 0, maxPp = 0; };
        u8 slot = 0xFF;             // whose, 0xFF nobody's
        u8 types[2] = { 0xFF, 0xFF };
        std::string ability;
        Move moves[4];
        u16 stats[5] = {};          // Attack, Defense, Sp. Atk, Sp. Def, Speed; all 0 if they couldn't be read
    };

    // One entry of the battle Bag's open pocket.
    struct BattleBagItem
    {
        u16 id = 0;
        u16 count = 0;
        std::string name;
        const UI::Image *icon = nullptr;   // the item's icon (Screens/Bag.hpp BagItemIcon), shown rows only
    };

    struct BattlerInfo
    {
        std::string name;
        u8 types[3] = { 18, 18, 18 };
        u8 stages[7] = { 6, 6, 6, 6, 6, 6, 6 };
        bool caught = false;
    };
    struct TargetSlot
    {
        std::string name;
        bool live = false, foe = false, self = false;
        u8 level = 0;           // to tell two of the same species apart
        u8 types[3] = { 0xFF, 0xFF, 0xFF };   // for the chosen move's effectiveness (0xFF none)
        // D/E target hexes: its HP and icon when the HUD's plates read them (BattleScreen
        // TargetPlateFor); 0 / 0 draws no gauge, icon 0 an empty disc.
        u16 hp = 0, maxHp = 0, icon = 0;
    };
    // How well a move of type `move` hits a Pokémon of these types, as the game labels it:
    // 0 no effect, 1 normal, 2 super effective, 3 not very effective (EffectLabel), by the
    // type chart alone (abilities such as Levitate are not counted). 1 if a type is unknown.
    u8 TypeEffect(u8 move, const u8 types[3]);
    // The same for move `id` when it is used as `type`, with the three the chart alone gets wrong: Freeze-Dry (super
    // effective on Water), Flying Press (Fighting and Flying at once), Thousand Arrows (hits Flying). 0: by its type only.
    u8 MoveEffect(u16 id, u8 type, const u8 types[3]);
    // The record's types, when it has them (test stand-ins may not).
    template<class Mon>
    auto CopyTargetTypes(TargetSlot &slot, const Mon &mon, int) -> decltype(mon.types[0], void())
    {
        for (int t = 0; t < 3; t++)
            slot.types[t] = mon.types[t];
    }
    template<class Mon>
    void CopyTargetTypes(TargetSlot &, const Mon &, long) {}

    template<class Mon>
    // `choosing`: in doubles, which of the player's two Pokemon is choosing (0 or 1); that one is
    // "You" on the target page (it was always the first, also while the second chose).
    TargetSlot MakeTargetSlot(BattleKind kind, u8 format, u8 plate, const Mon &mon, const std::string &name, u8 choosing = 0)
    {
        const bool occupied = TargetOccupied(kind, format, plate)
            && mon.address && mon.species >= 1 && mon.species <= 807;
        TargetSlot slot{occupied ? name : std::string(), occupied && LiveBattleRecord(mon),
                        TargetRecord(kind, plate).client != 0,
                        plate == (kind == BattleKind::Royal ? 2 : 2 + (choosing & 1)), (u8)(occupied ? mon.level : 0)};
        if (occupied)
            CopyTargetTypes(slot, mon, 0);
        return slot;
    }
    // The move table's target byte (record +0x14, read from the game, "moveraw"): who a move can
    // be aimed at. In doubles and SOS battles the game asks for a target for every move; for a
    // self move only the user's own button takes the tap.
    enum MoveTargetKind : u8
    {
        TargetAdjacent = 0,      // one adjacent Pokemon, ally or foe (Tackle)
        TargetAllyOrSelf = 1,    // Acupressure
        TargetAlly = 2,          // Helping Hand
        TargetAdjacentFoe = 3,   // Me First
        TargetAllAdjacent = 4,   // Earthquake, Surf
        TargetAllFoes = 5,       // Growl, Swift
        TargetOwnParty = 6,      // Aromatherapy
        TargetSelf = 7,          // Swords Dance, Growth
        TargetEveryone = 8,      // Perish Song
        TargetRandomFoe = 9,     // Outrage
        TargetField = 10,        // Rain Dance
        TargetFoeSide = 11,      // Spikes
        TargetOwnSide = 12,      // Light Screen
        TargetVaries = 13,       // Counter, Curse
        TargetAny = 14,          // Flying moves in triples
        TargetUnknown = 0xFF,    // foes only, as before the table was read
    };
    bool TargetSelectable(const TargetSlot &slot, u8 moveTarget = TargetUnknown);
    u8 FirstTarget(const TargetSlot slots[4], u8 moveTarget = TargetUnknown); // 0xFF when none
    u8 NextTarget(const TargetSlot slots[4], u8 cursor, int delta, u8 moveTarget = TargetUnknown);
    bool SpreadTarget(u8 moveTarget);   // one tap confirms several Pokemon
    bool SelfOnlyTarget(u8 moveTarget); // only the user's own button
    std::string StatStagesText(const u8 stages[7]);
    // Whether a Pokemon holding Z-Crystal `item` can turn move `move` (of type `type`) into a
    // Z-Move: a type crystal matches its type, a signature crystal its one move. False if
    // `item` is not a Z-Crystal.
    bool ZCrystalMatches(u16 item, u16 move, u8 type);
    bool IsZCrystal(u16 item);
    // The Z-Move that move `move` (type `type`) becomes with crystal `item`: a move ID in the
    // game's move table (type Z-Moves 622 + 2 x type, signature Z-Moves their own), or 0 when
    // it does not match or is a status move (those keep their name as a Z- move).
    u16 ZMoveFor(u16 item, u16 move, u8 type, u8 category);
    std::string BattlerTypesText(const u8 types[3]);
    UI::Rect BattleInfoArea(BattleLayout layout);

    // The battle as the menu needs it, once per frame.
    struct BattleSnapshot
    {
        bool inBattle = false;
        BattleKind kind = BattleKind::Unknown;
        u8 battleType = 0xFF;       // the game's battle type (2+: facilities, no Bag)
        BattlerInfo foeInfo, playerInfo;
        TargetSlot targets[4];
        bool spread = false;
        GameMenu menu = GameMenu::None;
        BattlePower power = BattlePower::None; // fresh, stable button probe; Moves only
        bool powerStepSucceeded = false; // action completion, never infer success from a timeout
        u8 zSlots = 0; // confirmed gold Z bars, one bit per original move row
        u8 gameCursor = 0;          // the game's highlighted entry
        u8 choosing = 0;            // doubles: the party slot whose move is being chosen
        u8 listCount = 0;           // entries in the game's list
        std::string activeName;     // the player's battler
        bool activeShiny = false, activeHiddenAbility = false;
        bool foeShiny = false, foeHiddenAbility = false;
        MoveRow moves[4];
        u8 moveCount = 0;
        // The battle party, in battle order.
        BattlePartyMon party[6];
        BattleSummary summary;
        u8 partyCount = 0;
        u8 ownInBattle = 1;         // how many of them, from the first, are in battle (2 in doubles)
        // Bag (menu Bag): tab, item page, the open pocket's items, the item
        // an item page shows, "Which Pokémon...?" and its cursor (0xFF
        // unknown).
        u8 bagPocket = 0;
        bool bagItemPage = false;
        BattleBagItem bagItems[64];
        u8 bagItemCount = 0;
        u8 bagPageIndex = 0xFF;
        bool bagPick = false;
        u8 bagPickCursor = 0xFF;
        // The highlighted item's description (the field Bag's, Screens/Bag.hpp); empty until read.
        std::string bagDescription;
        // A caught Pokémon would have nowhere to go: six in the party and
        // every PC box full. The game's Use button does nothing for a ball
        // then (no message either), so the Bag refuses balls itself.
        bool bagNoRoom = false;
        // Question (menu Question): its message ID.
        u16 question = 0;
        bool actionRunning = false; // an action is driving the bottom screen
        // After a catch, out of the battle: the Pokédex scene asks whether
        // to nickname the new Pokémon (Yes/No on the bottom screen).
        bool afterCatch = false;
        // menu == Other: the game's screen object's vtable (module-relative
        // in a CRO), for the log.
        u32 otherVtable = 0;
        // The panel_key setting as text ("L+R"), for the helpers' hints.
        std::string panelKey = "L+R";
        // The game's current message (its question, when it asks one the menu doesn't know).
        std::string promptText;
        // [battle] switch_prompt and ui_style (Settings.hpp), and the foe party's names (in
        // yellow when the switch prompt's message names them).
        bool switchPromptOn = false;
        UiStyle uiStyle = UiStyle::Current;
        std::vector<std::string> foeNames;
        // The foe party's icons (UI/IconService, parallel to foeNames; 0 none) for the switch
        // prompt's disc, the time for the D/E motion (ms, any origin; 0 in tests = at rest), and
        // [display] menu_motion = reduced.
        std::vector<u16> foeIcons;
        u32 nowMs = 0;
        bool reducedMotion = false;
        bool motionOff = false;         // Menu Motion Off: the Bag and Pokemon list panel stands still
        // [battle] fast_input and the game menu's input-ready byte for the page
        // it is on (BattleFastInput.hpp; readyByteValid: read this frame from the menu object).
        bool fastInput = false;
        bool lIsA = false;             // the game's Button Mode is L=A: it reads L as A
        FastInput::ReadyByte readyCommand, readyMoves;
        bool readyByteValid = false;
        u8 readyByte = 0;
    };
    // Whether the battle screens use the redesigned looks: [battle] ui_style alola_edge or
    // honeycomb (default current: the stock HD menu, unchanged) and the host drawing in HD.
    bool StyledBattle(const BattleSnapshot &snap);
    // Whether Run does something: not against a trainer, but in a link battle it ends the battle.
    bool BattleRunAllowed(BattleKind kind);

    std::string BattleInfoKey(const BattleSnapshot &snap);
    void DrawBattleInfo(UI::Canvas &canvas, const BattleSnapshot &snap, BattleLayout layout);

    enum class BattlePage : u8
    {
        Hidden,     // nothing to choose (animations, messages) or not in battle
        Command,    // Fight / Bag / Pokémon / Run
        Moves,      // the move list
        Game,       // a game screen the menu doesn't know: helper only
        Party,      // the Pokémon list (switch)
        Bag,        // the Bag: pockets, items, "Which Pokémon...?"
        Question,   // "Use next Pokémon?": Use next Pokémon / Run
        Target,     // verified target vtable: explicit choice/confirmation (SOS / Royal)
        SwitchPrompt, // "Will you switch your Pokémon?" (switch_prompt on): Switch Pokémon / Keep Battling
    };

    // Command bar entries, in the order the menu lists them.
    enum class BattleCommand : u8 { Fight, Bag, Pokemon, Run, Count };

    // Messages of the battle's two-choice question (docs/OFFSETS.md).
    static const u16 QuestionNextPokemon = 0x4E;   // "Use next Pokémon?": Use Next Pokémon / Run
    static const u16 QuestionForgetMove = 0x2F;    // learning a move (Screens/MoveLearn.hpp)

    struct BattleMenuOutput
    {
        const char *action = nullptr;   // built-in action to start now (ActionQueue name)
        const char *tap = nullptr;      // or one tap of this layout button (then a short wait)
        u32 press = 0;                  // or one press of these keys
        bool capture = false;           // keep the page's keys from the game this frame
        u32 keys = 0;                   // which (BattleMenu::CaptureKeys)
    };

    // HID key bits (same values as CTRPF's Key::).
    namespace BattleKeys
    {
        const u32 A = 1u << 0, B = 1u << 1, DRight = 1u << 4, DLeft = 1u << 5, DUp = 1u << 6, DDown = 1u << 7;
        const u32 R = 1u << 8, L = 1u << 9;
        const u32 CPadRight = 1u << 28, CPadLeft = 1u << 29, CPadUp = 1u << 30, CPadDown = 1u << 31;
        const u32 Up = DUp | CPadUp, Down = DDown | CPadDown, Left = DLeft | CPadLeft, Right = DRight | CPadRight;
    }

    // Keys the menu keeps from the game while it is up (the circle pad too).
    // Y (quick ball) and touch pass. Moves capture L (description) and R (power);
    // the Bag captures L/R (pockets).
    const u32 BattleMenuKeys = BattleKeys::A | BattleKeys::B | BattleKeys::DRight | BattleKeys::DLeft
                               | BattleKeys::DUp | BattleKeys::DDown;
    const u32 BattleBagKeys = BattleMenuKeys | BattleKeys::L | BattleKeys::R;

    // SOS/Royal target screen and taps verified in trainer-double.md.
    static const u32 TargetVtable = 0x10B848;
    static const u8 TargetCount = 4;
    const char *TargetButton(u8 slot);
    const char *TargetLabel(u8 slot);

    // Item IDs that only restore HP (Potion ... Sitrus Berry): the menu
    // won't use one on a Pokémon at full HP or fainted ("It won't have any
    // effect"); the game would take the turn anyway (seen 2026-11-02).
    bool IsHpOnlyItem(u16 item);
    // The PP items for one move (Ether, Max Ether, Leppa Berry): after the Pokemon the game asks which move, on its own
    // screen only. The Bag refuses them until it has that list.
    bool AsksForMove(u16 item);

    struct MoveInfoClock;

    class BattleMenu
    {
    public:
        // Frames the game's menu must have been up before a choice is sent
        // (a tap as the command menu slid in only moved its cursor), and how
        // long a choice may stay unanswered before the menu takes input again.
        static const u32 CommandSettleFrames = 30;
        static const u32 MovesSettleFrames = 10;
        // Tests on the device ("battlesettle 20 6"): how long a choice waits for the game's menu, in place
        // of the two above. 0: as built. Not saved; it only changes when the tap goes.
        static void SetSettleForTest(u32 command, u32 moves);
        static const u32 RefusedSettleFrames = 10, RefusedShowFrames = 240;
        static const u32 BoxShowMs = 4000;      // how long the message box keeps a note or a reason
        static const u32 PendingFrames = 310;   // just past the action's 3 taps (~297 frames)
        // After a move or an item the game's command menu shows for a few
        // frames before the turn starts; the command bar waits this long
        // before it shows.
        static const u32 ShowFrames = 30;
        // Stars Deluxe: at the start of a turn (no choice sent since the last turn played
        // out) the command bar shows almost at once; the long wait is only for the flash.
        static const u32 QuickShowFrames = 6;
        static const u32 OldMenuFrames = 300;     // the longest that menu is taken for the old one
        static const u32 TurnPlayedFrames = 30;   // hidden this long: the turn has played
        // Step driver (Pokémon list, Bag, questions): the game must look the
        // same this long before the next step is chosen; a goal fails after
        // GoalFrames or GoalSteps.
        static const u32 StepSettleFrames = 12;
        static const u32 PowerKeptFrames = 45;   // R pressed before the game's button was up: how long it waits for it
        static const u32 ZListNoticeFrames = 60; // after power action: allow the Z list to animate in
        static const u32 ListSettleFrames = 24;   // a list that just slid in
        static const u32 GoalFrames = 900;
        static const u32 GoalSteps = 16;
        static const u32 ItemStepFrames = 40;     // one "next" tap on the item page: 18-frame tap, settling
        // How long a page with a goal running stays up while the game shows
        // no screen between two of its own.
        static const u32 GapFrames = 45;

        // `pressed`: keys newly pressed this frame (real input, before capture).
        BattleMenuOutput Update(const BattleSnapshot &snap, u32 pressed);

        void SetLayout(BattleLayout layout) { m_layout = layout; }
        BattleLayout Layout(void) const { return m_layout; }

        BattlePage Page(void) const { return m_page; }
        // What is drawn: right after Fight is chosen the move list shows at once, while the
        // game still slides its own in (input waits for the game as before).
        BattlePage ViewPage(void) const { return Peeking() ? m_peek : m_page; }
        u8 Cursor(void) const { return Peeking() ? m_peekCursor : m_cursor; }
        bool Spread(void) const { return m_spread; }
        BattlePower PowerSelected(void) const { return m_power; }
        bool PowerSent(void) const { return m_powerSent; }
        bool ZMode(void) const { return m_zMode; }
        bool DescriptionOpen(void) const { return m_description; }
        // D / E: the move's card, up or on its way out (MoveInfoStyled.hpp).
        bool InfoCard(void) const;
        MoveInfoClock InfoClock(const BattleSnapshot &snap) const;
        bool Pending(void) const { return m_pending && !Peeking(); }
        // A page drawn ahead of the game's (Fight: the moves; Pokémon: the party).
        bool Peeking(void) const { return m_peek != BattlePage::Hidden && m_page == BattlePage::Command; }
        // The list drawn ahead shows the moves of this snapshot (not in the frame another Pokemon's moves come in).
        bool RowsAsDrawn(const BattleSnapshot &snap) const;
        u32 Stable(void) const { return m_stable; }   // frames on this page
        const std::string &Note(void) const { return m_note; }
        // The game turned the chosen move down and its own reason ("...can't use the same move
        // twice in a row due to the torment!") is to be shown from its message window.
        bool Refused(void) const { return m_refused > 0; }
        // The D/E pages have no line of their own for a note: it goes in the message box.
        // How far up the page stands (a Battle Royal's moves in D / E), screen px of 240.
        float Lift(void) const;
        // Not the Bag, the Pokemon list and "Use next Pokemon?": they show their own notes.
        bool NoteInBox(void) const
        {
            const BattlePage page = ViewPage();
            return !m_note.empty() && StyledPage() && !m_noteOld
                   && (page == BattlePage::Command || page == BattlePage::Moves || page == BattlePage::Target);
        }
        // Party page: the Switch / Cancel popup is open (its cursor).
        bool PopupOpen(void) const { return m_popup; }
        u8 PopupCursor(void) const { return m_popupCursor; }
        // Switch / Cancel; the D / E panel has Summary between them.
        u8 PopupEntries(void) const { return PanelPage() ? 3 : 2; }
        bool SummaryOpen(void) const { return m_summary && PanelPage(); }
        // Party page: chosen by the game (a Pokémon fainted): no way back.
        bool Forced(void) const { return m_forced; }
        // Bag page: the native list cursor, its first shown row, and the
        // pocket being switched to (-1 none).
        u8 BagCursor(void) const { return m_bagCursor; }
        u8 LastMove(void) const { return m_lastMove; }   // the move last chosen (its row)
        u8 MoveTarget(void) const { return m_moveTarget; } // its target kind (MoveTargetKind)
        // The type the game's list gave it (Judgment, Pixilate, Electrify: not the move's own; the target page has no
        // list any more), 0xFF unknown, and its id for MoveEffect (0 as a Z-Move, which goes by its type).
        u8 MoveType(void) const { return m_moveType; }
        u16 MoveId(void) const { return m_moveId; }
        u8 BagTop(void) const { return m_bagTop; }
        s32 WantPocket(void) const { return m_wantPocket; }
        u8 PickCursor(void) const { return m_pickCursor; }
        // A goal is being carried out (what for the footer, "" if none).
        bool Busy(void) const { return m_goal != Goal::None; }
        const std::string &BusyText(void) const { return m_busyText; }
        // A tap chooses nothing now: a goal runs, an action drives the bottom screen or a sent choice waits for the game. The
        // keys that choose wait for the same (Update). The Classic target, Pokemon and Bag taps didn't: the second tap of a
        // double tap moved the highlight to another target, Pokemon or item while the game carried out the first. Not the
        // Classic Bag's pocket arrows: UpdateBag holds those, as it holds the d-pad's Left / Right (TapBag).
        bool TapsWait(const BattleSnapshot &snap) const { return Busy() || snap.actionRunning || m_pending; }

        // Whether the page should be on screen now.
        bool Visible(void) const;
        // A game screen in battle not reached from the Bag or Pokémon list
        // (a question the menu doesn't know): shown after PromptShowFrames
        // so intro objects don't flash it.
        bool Prompt(void) const;
        static const u32 PromptShowFrames = 90;
        // That screen is the game's question after Run in a link battle ("Would you like to forfeit the match?").
        bool Forfeit(void) const { return m_forfeit && Prompt(); }
        // Where Draw draws for the current page (empty when hidden).
        UI::Rect Area(void) const;
        // A tap at (x, y) (layer space) on the party page (phones, Mac): on a card, the cursor
        // goes there; on the Switch / Cancel popup, its cursor; returns BattleKeys::A to press
        // (0: not on anything).
        u32 TapParty(s32 x, s32 y, const BattleSnapshot &snap);
        // The same on the Bag dock: the header's left / right third turns the pocket (returns
        // Left / Right), a row is picked (a tap on the picked row returns A), and on
        // "Use on which?" a Pokemon is chosen (A).
        u32 TapBag(s32 x, s32 y, const BattleSnapshot &snap);
        // A finger on the Bag's list (ListDrag.hpp). DragPitch: px from row to row for a drag from (x, y), 0 on the
        // pockets. DragBag: `rows` further down; false: the list ends there. The item a drag leaves chosen wants
        // a tap of its own before the next one uses it.
        float DragPitch(s32 x, s32 y, const BattleSnapshot &snap) const;
        bool DragBag(int rows, const BattleSnapshot &snap);
        // A tap on a target card (doubles, SOS): the cursor there and A, if it can be targeted.
        u32 TapTarget(s32 x, s32 y, const BattleSnapshot &snap);
        // The same for "Use next Pokemon?" in its window (Current look): a row picks it.
        u32 TapQuestion(s32 x, s32 y, const BattleSnapshot &snap);
        // The same on the switch prompt: Switch Pokémon (cursor there, A) or Keep Battling (B).
        u32 TapSwitchPrompt(s32 x, s32 y, const BattleSnapshot &snap);
        // D/E command and move pages: a tap on a button moves the cursor there and returns A.
        u32 TapStyled(s32 x, s32 y, const BattleSnapshot &snap);
        // The D/E motion of the current page at snap.nowMs (BattleHud.hpp Clock).
        struct MotionTimes { u32 shown = 0, cursor = 0, press = 0, fightPress = 0, power = 0; int from = -1; bool pressed = false, fight = false;
                             u32 pocket = 0, pick = 0, popup = 0; int dir = 1;   // the panel's (0: not since it opened)
                             u32 info = 0, infoEnd = 0; };   // the move's card opened, closed (0: not on this page)
        const MotionTimes &Motion(void) const { return m_motion; }
        // Whether the page is still moving (DrawKey then changes every frame).
        bool Moving(const BattleSnapshot &snap) const;
        // The message flag layer (BattleScreen): the switch prompt's two-line flag and the target
        // page's "Use X on which Pokémon?" flag, D/E only. Empty area: none.
        UI::Rect FlagArea(const BattleSnapshot &snap) const;
        void DrawFlag(UI::Canvas &canvas, const BattleSnapshot &snap) const;
        std::string FlagKey(const BattleSnapshot &snap) const;
        // Corner radius of Area() (the layer copies a rounded rect).
        s32 Radius(void) const;
        // Draws the current page inside Area(), in screen coordinates.
        void Draw(UI::Canvas &canvas, const BattleSnapshot &snap) const;
        // Changes whenever what Draw would show changes.
        std::string DrawKey(const BattleSnapshot &snap) const;

        // "battle-ui: page moves, cursor 1 of 4, ..." for the log.
        std::string Status(const BattleSnapshot &snap) const;
        // The device test's lines since the last call ("fast-input: ...":
        // timing per choice, a command menu the game only flashed). Taken (cleared) by the caller.
        std::vector<std::string> TakeFastLog(void) { std::vector<std::string> l; l.swap(m_fastLog); return l; }
        bool AwaitingReady(void) const { return m_awaitReady; }

        // Bag rows shown at once (four: the highlighted item's description goes under them).
        static const u8 BagRows = 4;
        static const u8 StyledBagRows = 5;      // the D / E panel's
        u8 ShownBagRows(void) const { return PanelPage() ? StyledBagRows : BagRows; }

    private:
        enum class Goal : u8
        {
            None,
            Switch,     // the Pokémon list: tap the slot, then Switch
            PartyBack,  // leave the Pokémon list (back button)
            Tab,        // the Bag: show pocket m_goalArg
            Use,        // the Bag: open item m_goalArg (m_goalItem) and tap Use
            Pick,       // "Which Pokémon...?": slot m_goalArg (a tap off the cursor only moves it)
            BagList,    // back to the Bag's list (from an item page or the pick)
            BagBack,    // leave the Bag (from an item page or the pick: back to the list first)
            Answer,     // the question: entry m_goalArg
            Target,     // the target screen: button m_goalArg
            TargetBack, // the target screen: back to the move list
        };

        void Enter(BattlePage page, const BattleSnapshot &snap);
        void StartGoal(Goal goal, int arg, const std::string &busy, u16 item = 0);
        void EndGoal(const std::string &note);
        void UpdateParty(const BattleSnapshot &snap, u32 pressed);
        void UpdateBag(const BattleSnapshot &snap, u32 pressed);
        void UpdateQuestion(const BattleSnapshot &snap, u32 pressed);
        void UpdateTarget(const BattleSnapshot &snap, u32 pressed);
        void UpdateSwitchPrompt(const BattleSnapshot &snap, u32 pressed);
        // The next step of the goal, or done / failed (m_goal None).
        void Drive(const BattleSnapshot &snap, BattleMenuOutput &out);
        // Sends one step; the same button more than `limit` times in a row
        // ends the goal (the game isn't answering).
        void Tap(BattleMenuOutput &out, const char *button, u32 limit = 3);
        void PressB(BattleMenuOutput &out);
        u32 GameSignature(const BattleSnapshot &snap) const;

        BattleLayout m_layout = BattleLayout::Classic;
        BattlePage m_page = BattlePage::Hidden;
        GameMenu m_menu = GameMenu::None;
        bool m_afterCatch = false;
        bool m_fromGame = false;    // this page came from the game's Bag / Pokémon list
        u8 m_cursor = 0;
        u32 m_stable = 0;           // frames the game's menu has been up
        bool m_spread = false;
        BattlePower m_power = BattlePower::None;
        bool m_zMode = false; // survives transient unknown/hidden pages
        bool m_zBackPending = false;
        bool m_powerSent = false;
        u32 m_powerWait = 0;
        // R took back a Mega / Ultra Burst the game already had on (sent with a move it refused): the power its toggle
        // tap turns off, until that tap is known to have run (None: no such tap).
        BattlePower m_powerOff = BattlePower::None;
        bool m_powerStays = false;  // ... and it never ran: the game's toggle is still on, with no tap to wait for
        bool m_powerOffHeld = false;    // that R came while the game's refusal message was still up: tapped once it is done
        std::string m_promptSeen;       // the game's message on the move list, and the frames it has stood unchanged
        u32 m_promptStill = 0;
        bool m_description = false; // L toggles; reset on leaving moves
        bool m_pending = false;     // a choice was sent, the game hasn't moved yet
        bool m_pendingRun = false;  // ... and it was Run (refused at once when trapped)
        u32 m_pendingFrames = 0;
        std::string m_sentText;     // the game's message when a move was sent; a new one while its
        u32 m_refusing = 0;         // move list stays up is the reason it was refused (frames seen)
        u32 m_refused = 0;          // frames left to show that reason
        u32 m_refusedAt = 0;        // ... and when it came (nowMs): the Thor runs 30 frames a second
        std::string m_noteSeen;     // the note last seen, when it came, and whether its box has had its time
        u32 m_noteAt = 0;
        bool m_noteOld = false;
        // After a sent choice the game's menu went away: for this many more frames its command
        // and move lists, which it still reports for a moment before the attack plays, stay
        // hidden (testers, 4 Dec: mashing A showed the HD menu again just before the animation).
        u32 m_sentHold = 0, m_oldFrames = 0;
        bool m_moveSent = false;
        u16 m_questionThisTurn = 0; // a question since the last command menu (0: none)
        u16 m_lastQuestion = 0;     // the last two-choice question the game asked (its message id)
        MotionTimes m_motion;
        u8 m_trackCursor = 0xFF;
        BattlePage m_trackPage = BattlePage::Hidden;
        void TrackMotion(const BattleSnapshot &snap, u32 pressed);
        BattleMenuOutput UpdatePage(const BattleSnapshot &snap, u32 pressed);
        u8 TrackedCursor(const BattleSnapshot &snap) const;
        float m_panelScale = 1.f;
        u8 m_trackPocket = 0xFF;
        bool m_trackPick = false, m_trackPopup = false, m_trackInfo = false, m_infoLeaving = false;
        // The D/E style as last seen (Area() has no snapshot), and whether the move page
        // has no Mega / Z / Ultra Burst button (D/E draw the plain four plates only; else stock).
        UiStyle m_style = UiStyle::Current;
        bool m_royal = false;
        bool m_powerWas = false;    // for the button's crossfade
        bool m_usedClosed = false;         // a command menu has been up since: the Bag let it go
        u8 m_usedBy = 0;                   // who chose it (BattleSnapshot::choosing)
        u16 m_usedItem = 0, m_lastItem = 0; // used this turn; the last one used in this battle, once the next menu is up
        bool m_words = false;               // the game's question came with its words
    public:
        // D/E pages: the style is on, the host draws, and the page has a D/E version.
        bool Styled(void) const;
        bool StyledPage(void) const;
        // The Bag or the Pokemon list as the D / E panel (BattlePanelStyled.hpp), at [battle] battle_size.
        bool PanelPage(void) const;
        // The helper for the game's own screen, drawn in D / E (it finds its own size too).
        u16 LastItem(void) const { return m_lastItem; }
        bool HelperPage(void) const { return ViewPage() == BattlePage::Game && StyledPage(); }
        void SetPanelScale(float scale) { m_panelScale = scale; }
        struct BattlePanelView PanelView(const BattleSnapshot &snap) const;
        struct BattlePanelClock PanelClock(const BattleSnapshot &snap) const;
    private:
        u16 m_switchQuestion = 0;   // the switch prompt's question, kept while its text flickers
        BattlePage m_peek = BattlePage::Hidden;   // chosen page drawn before the game's is up
        u32 m_peekGap = 0;
        // The Bag as it was last open (pocket and items), drawn at once when Bag is chosen.
        bool m_bagCached = false;
        u8 m_bagCachePocket = 0, m_bagCacheCount = 0;
        BattleBagItem m_bagCacheItems[64];
        const BattleSnapshot &CachedBag(const BattleSnapshot &snap) const;
        u8 m_peekCursor = 0;
        // Keys on the move list drawn before the game's was up (EarlyKey): the A or B kept for it, R, and for which rows.
        u32 m_peekHeld = 0;
        u32 m_peekHeldAge = 0;
        bool m_peekPower = false;
        u32 m_peekPowerWait = 0;       // frames the game's list has been up without its Mega / Z / Ultra Burst button
        u32 m_peekMoves = 0;
        bool m_early = false;          // the game's list just came for the one drawn ahead: its first keys still go to EarlyKey
        bool m_unseen = false;         // the move list came up this frame and was not drawn before
        u32 m_chosenMoves = 0;         // the rows the chosen move was picked from
        struct LastUsed { u32 moves = 0; u8 row = 0; };
        LastUsed m_lastUsed[2];        // the last move used, by who chooses (doubles)
        BattlePower m_keptPower = BattlePower::None;    // fast_input: R of the choice kept over a gap
        bool m_powerKept = false;
        void EarlyKey(const BattleSnapshot &snap, u32 pressed, u8 &cursor);
        void DropEarlyKeys(void);
        u8 MoveStep(const BattleSnapshot &snap, u8 cursor, u32 pressed) const;
        u8 OpeningMove(const BattleSnapshot &snap) const;
        u8 m_lastMove = 0;             // the row last chosen
        u8 m_moveTarget = TargetUnknown; // the chosen move's target kind
        u8 m_moveType = 0xFF;            // ... its type as the game listed it, and its id (0 as a Z-Move)
        u16 m_moveId = 0;
        bool m_turnSent = false;       // a move, item or switch went since the last turn played
        bool m_turnSentBefore = false; // m_turnSent before the goal that set it (a Use stopped by B gives it back)
        u8 m_asked = 0;                // whom the game asks (BattleSnapshot::choosing; 1: the second of a double)
        u8 m_sentBy = 0;               // ... and who was asked when m_turnSent was set
        bool m_nextAsked = false;      // the second one is asked and only the first one's choice went: its menu is a new one
        u32 m_hiddenFrames = 0;
        const char *m_queued = nullptr; // chosen before the menu settled
        // fast_input only: arrival of the game's menu on this page, the press kept
        // across a gap in the game's menus (and the cursor it was made at), the flicker guard (a
        // choice went: the bar waits for the next input-ready command menu) and the timing log.
        bool m_fast = false, m_cmdByteKnown = false;
        FastInput::Arrival m_arrival;
        FastInput::Kept m_kept;
        u8 m_keptCursor = 0;
        bool m_awaitReady = false;
        FastInput::Timing m_timing;
        std::vector<std::string> m_fastLog;
        std::string m_note;         // one-line message (e.g. no PP left)

        // The game's command menu has been up in this battle: the intro's
        // objects come before it, the battle's questions after.
        bool m_seenCommand = false;
        bool m_forfeit = false;     // Forfeit
        // Party page.
        bool m_sentPokemon = false; // the Pokémon command was sent (not a faint)
        bool m_forced = false;
        bool m_popup = false;
        u8 m_popupCursor = 0;
        bool m_summary = false, m_trackSummary = false;     // the Summary of the one under the cursor
        // Bag page.
        u8 m_bagCursor = 0, m_bagTop = 0;
        bool m_bagDragged = false;  // DragBag moved the cursor
        u32 m_bagHeldPress = 0;     // a list key pressed while the Bag was busy
        s32 m_wantPocket = -1;
        u8 m_seenPocket = 0xFF;
        bool m_seenPick = false;
        u8 m_pickCursor = 0;

        // Step driver.
        Goal m_goal = Goal::None;
        int m_goalArg = 0;
        int m_pageSlot = -1;        // the party slot whose page our last tap opened
        u16 m_goalItem = 0;
        u32 m_goalFrames = 0;
        u32 m_goalSteps = 0;
        u32 m_tries = 0;            // the same step sent this many times in a row
        const char *m_lastTap = nullptr;
        bool m_stepSent = false;    // waiting for the action layer to finish our step
        bool m_used = false;        // Use / Switch: the final tap was sent
        u32 m_gameSig = 0;          // the game as last seen, and for how long
        u32 m_gameStable = 0;
        u32 m_gapFrames = 0;
        std::string m_busyText;
    };

    // Description body, inside the existing moves window in every layout.
    UI::Rect BattleDescriptionArea(BattleLayout layout);

    // Gen 7 type order: 0 Normal ... 17 Fairy. "?" if unknown.
    const char *TypeName(u8 type);
    // Selected-move details (UTF-8 em dash for absent power / always-hit accuracy).
    std::string MoveDetailsText(const MoveRow &row);
    const char *BattleCategoryName(u8 category);
    // A flat colour per type (the move-learning screen's chips).
    UI::Color TypeColor(u8 type);
    // "Super effective", "Not very effective", "No effect"; "" for plain
    // effective or unknown.
    const char *EffectLabel(u8 effect);
    // The battle Bag's tabs, 0 = leftmost: Rotom Powers, HP/PP Restore,
    // Status Restore, Poké Balls, Battle Items.
    const char *BattlePocketName(u8 pocket);
    static const u8 BattlePocketCount = 5;
    static const u8 BattlePocketBalls = 3;
    // LayoutButtons name of a battle Bag tab.
    const char *BattlePocketButton(u8 pocket);
    // True for Poké Ball items (the battle Bag's Poké Balls tab).
    bool IsBallItem(u16 item);
    // Commands as the menu labels them.
    const char *CommandLabel(BattleCommand command);
    // The centre of the battle choices' d-pad cross on the commands or the moves.
    void BattleChoiceHub(bool moves, s32 &x, s32 &y);
    // The Classic look's plate in a direction (0 up, 1 right, 2 down, 3 left) on the commands or the moves, in layer px
    // before Battle Size's scale: as it is drawn. BattleChoiceAt: the direction of the plate under (x, y), -1 on none.
    UI::Rect BattleChoicePlate(bool moves, int place);
    int BattleChoiceAt(bool moves, float x, float y);

    // The move rows from the battler's record (move IDs and PP, 4 slots) and
    // the game's move list (type and effectiveness, listCount entries in the
    // same order; pass listCount 0 when the list isn't up). The rows stop at
    // the first empty slot (move 0). Names are left empty. Returns the count.
    u8 BuildMoveRows(MoveRow rows[4], const u16 moves[4], const u8 pp[4], const u8 maxPp[4], const u8 type[4],
                     const u8 effect[4], u8 listCount);

    // cursor moved by delta in a list of count entries, wrapping.
    u8 StepCursor(u8 cursor, u8 count, s32 delta);
}
}
