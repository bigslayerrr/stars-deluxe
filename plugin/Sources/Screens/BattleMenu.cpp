#include "UI/Record.hpp"
#include "Screens/BattleMenu.hpp"
#include <algorithm>
#include <initializer_list>

#include <cstdio>

#include "ActionQueue.hpp"
#include "Lang.hpp"
#include "Screens/PartyMenu.hpp"
#include "LinkGuard.hpp"
#include "Screens/BattleSwitchPrompt.hpp"
#include "Screens/BattleHud.hpp"
#include "Screens/BattlePanelStyled.hpp"
#include "Screens/MoveInfoStyled.hpp"
#include "Screens/PressLead.hpp"

namespace
{
    bool RunAllowed(OneScreen::BattleKind kind)
    {
        // A link battle is a trainer battle to the game's rules table (type 3), but its Run is the
        // forfeit ("Would you like to forfeit the match?"): let it through while a link may be up
        // (the Festival Plaza watch, as the link guard takes it).
#ifdef __3DS__
        if (OneScreen::OnlineSessionActive()) return true;
#endif
        return OneScreen::BattleCanRun(kind);
    }
}

namespace OneScreen
{
namespace Screens
{
    // Tester (beta.7, SOS battle): the page only offered foes, so a self move (Growth) had its
    // own Pokemon greyed out as "You" and could not be used.
    bool TargetSelectable(const TargetSlot &slot, u8 moveTarget)
    {
        if (!slot.live)
            return false;
        bool self = false, ally = false, foe = true;
        switch (moveTarget)
        {
        case TargetAdjacent: case TargetAllAdjacent: case TargetAny: ally = true; break;
        case TargetAllyOrSelf: self = ally = true; foe = false; break;
        case TargetAlly: ally = true; foe = false; break;
        case TargetOwnParty: case TargetSelf: case TargetOwnSide: self = true; foe = false; break;
        case TargetEveryone: case TargetField: self = ally = true; break;
        case TargetVaries: self = true; break;
        default: break;   // foes: one or all of them, a side, random, unknown
        }
        return slot.self ? self : slot.foe ? foe : ally;
    }
    u8 FirstTarget(const TargetSlot slots[4], u8 moveTarget)
    {
        for (u8 i = 0; i < 4; i++) if (TargetSelectable(slots[i], moveTarget)) return i;
        return 0xFF;
    }
    u8 NextTarget(const TargetSlot slots[4], u8 cursor, int delta, u8 moveTarget)
    {
        if (cursor >= 4) return FirstTarget(slots, moveTarget);
        for (int i = 0; i < 4; i++) {
            cursor = StepCursor(cursor, 4, delta);
            if (TargetSelectable(slots[cursor], moveTarget)) return cursor;
        }
        return 0xFF;
    }
    bool SpreadTarget(u8 moveTarget)
    {
        return moveTarget == TargetAllAdjacent || moveTarget == TargetAllFoes || moveTarget == TargetEveryone
            || moveTarget == TargetField || moveTarget == TargetFoeSide || moveTarget == TargetOwnSide
            || moveTarget == TargetOwnParty;
    }
    bool SelfOnlyTarget(u8 moveTarget)
    {
        return moveTarget == TargetSelf || moveTarget == TargetOwnParty || moveTarget == TargetOwnSide;
    }
    std::string StatStagesText(const u8 stages[7])
    {
        static const char *const names[] = { "Atk", "Def", "SpA", "SpD", "Spe", "Acc", "Eva" };
        std::string text;
        for (u8 i = 0; i < 7; i++) {
            if (stages[i] > 12 || stages[i] == 6) continue;
            if (!text.empty()) text += " ";
            const int stage = (int)stages[i] - 6;
            text += names[i];
            text += stage > 0 ? "+" : "";
            text += std::to_string(stage);
        }
        return text;
    }
    // Z-Crystals (item IDs, USUM): the type crystals Normalium Z .. Fairium Z, in item order,
    // and the signature crystals with the one move each unlocks.
    static const u8 TypeCrystalTypes[18] = { 0, 9, 10, 12, 11, 14, 1, 3, 4, 2, 13, 6, 5, 7, 15, 16, 8, 17 };
    static const struct { u16 item, move, zMove; } SignatureCrystals[] = {
        { 794, 344, 658 },   // Pikanium Z: Volt Tackle -> Catastropika
        { 798, 662, 695 },   // Decidium Z: Spirit Shackle -> Sinister Arrow Raid
        { 799, 663, 696 },   // Incinium Z: Darkest Lariat -> Malicious Moonsault
        { 800, 664, 697 },   // Primarium Z: Sparkling Aria -> Oceanic Operetta
        { 801, 717, 698 },   // Tapunium Z: Nature's Madness -> Guardian of Alola
        { 802, 712, 699 },   // Marshadium Z: Spectral Thief -> Soul-Stealing 7-Star Strike
        { 803, 85, 700 },    // Aloraichium Z: Thunderbolt -> Stoked Sparksurfer
        { 804, 416, 701 },   // Snorlium Z: Giga Impact -> Pulverizing Pancake
        { 805, 387, 702 },   // Eevium Z: Last Resort -> Extreme Evoboost
        { 806, 94, 703 },    // Mewnium Z: Psychic -> Genesis Supernova
        { 836, 85, 719 },    // Pikashunium Z: Thunderbolt -> 10,000,000 Volt Thunderbolt
        { 921, 713, 724 },   // Solganium Z: Sunsteel Strike -> Searing Sunraze Smash
        { 922, 714, 725 },   // Lunalium Z: Moongeist Beam -> Menacing Moonraze Maelstrom
        { 923, 722, 723 },   // Ultranecrozium Z: Photon Geyser -> Light That Burns the Sky
        { 924, 583, 726 },   // Mimikium Z: Play Rough -> Let's Snuggle Forever
        { 925, 444, 727 },   // Lycanium Z: Stone Edge -> Splintered Stormshards
        { 926, 691, 728 },   // Kommonium Z: Clanging Scales -> Clangorous Soulblaze
    };

    bool IsZCrystal(u16 item)
    {
        if (item >= 776 && item <= 793)
            return true;
        for (const auto &c : SignatureCrystals)
            if (c.item == item)
                return true;
        return false;
    }

    bool ZCrystalMatches(u16 item, u16 move, u8 type)
    {
        if (item >= 776 && item <= 793)
            return type == TypeCrystalTypes[item - 776];
        for (const auto &c : SignatureCrystals)
            if (c.item == item)
                return move == c.move;
        return false;
    }

    u16 ZMoveFor(u16 item, u16 move, u8 type, u8 category)
    {
        if (!ZCrystalMatches(item, move, type))
            return 0;
        for (const auto &c : SignatureCrystals)
            if (c.item == item)
                return c.zMove;
        // Type crystals: damaging moves become the type's Z-Move (physical and special share
        // the name); status moves stay themselves as Z- moves.
        return (category != 1 && category != 2) || type >= 18 ? 0 : (u16)(622 + 2 * type);
    }

    std::string BattlerTypesText(const u8 types[3])
    {
        std::string text;
        for (u8 i = 0; i < 3; i++) {
            if (types[i] >= 18) continue;
            bool duplicate = false;
            for (u8 j = 0; j < i; j++) duplicate = duplicate || types[i] == types[j];
            if (duplicate) continue;
            if (!text.empty()) text += " / ";
            text += TypeName(types[i]);
        }
        return text;
    }

    const char *TypeName(u8 type)
    {
        static const char *const names[] = {
            "Normal", "Fighting", "Flying", "Poison", "Ground", "Rock", "Bug", "Ghost", "Steel",
            "Fire", "Water", "Grass", "Electric", "Psychic", "Ice", "Dragon", "Dark", "Fairy",
        };
        return type < 18 ? names[type] : "?";
    }

    const char *BattleCategoryName(u8 category)
    {
        static const char *const names[] = { "Status", "Physical", "Special" };
        return category < 3 ? names[category] : "\xE2\x80\x94";
    }

    std::string MoveDetailsText(const MoveRow &row)
    {
        const char *dash = "\xE2\x80\x94";
        const std::string power = row.category == 0 || row.power == 0 ? dash : std::to_string(row.power);
        const std::string accuracy = row.accuracy == 0 || row.accuracy > 100 ? dash : std::to_string(row.accuracy);
        return "Power " + power + "  Acc " + accuracy;
    }

    UI::Color TypeColor(u8 type)
    {
        using UI::Rgb;
        static const UI::Color colors[] = {
            Rgb(168, 168, 120), Rgb(192, 48, 40),   Rgb(168, 144, 240), Rgb(160, 64, 160),
            Rgb(224, 192, 104), Rgb(184, 160, 56),  Rgb(168, 184, 32),  Rgb(112, 88, 152),
            Rgb(184, 184, 208), Rgb(240, 128, 48),  Rgb(104, 144, 240), Rgb(120, 200, 80),
            Rgb(248, 208, 48),  Rgb(248, 88, 136),  Rgb(152, 216, 216), Rgb(112, 56, 248),
            Rgb(112, 88, 72),   Rgb(238, 153, 172),
        };
        return type < 18 ? colors[type] : Rgb(110, 110, 110);
    }

    // Multiplies the chart's factors into num / den; false when no type is known. `dry`: Freeze-Dry, twice as good on Water.
    static bool ChartFactor(u8 move, const u8 types[3], bool dry, int &num, int &den)
    {
        // The Gen 7 type chart, attacking type -> defending type (game order Normal .. Fairy).
        enum : u8 { No = 0, Half = 1, One = 2, Double = 4, WaterType = 10 };
        static u8 table[18][18];
        static bool built = false;
        if (!built)
        {
            for (int a = 0; a < 18; a++)
                for (int d = 0; d < 18; d++)
                    table[a][d] = One;
            const auto set = [](int a, std::initializer_list<int> ds, u8 v) { for (int d : ds) table[a][d] = v; };
            enum { NOR, FIG, FLY, POI, GRO, ROC, BUG, GHO, STE, FIR, WAT, GRA, ELE, PSY, ICE, DRA, DAR, FAI };
            set(NOR, { ROC, STE }, Half); set(NOR, { GHO }, No);
            set(FIG, { NOR, ROC, STE, ICE, DAR }, Double); set(FIG, { FLY, POI, BUG, PSY, FAI }, Half); set(FIG, { GHO }, No);
            set(FLY, { FIG, BUG, GRA }, Double); set(FLY, { ROC, STE, ELE }, Half);
            set(POI, { GRA, FAI }, Double); set(POI, { POI, GRO, ROC, GHO }, Half); set(POI, { STE }, No);
            set(GRO, { POI, ROC, STE, FIR, ELE }, Double); set(GRO, { BUG, GRA }, Half); set(GRO, { FLY }, No);
            set(ROC, { FLY, BUG, FIR, ICE }, Double); set(ROC, { FIG, GRO, STE }, Half);
            set(BUG, { GRA, PSY, DAR }, Double); set(BUG, { FIG, FLY, POI, GHO, STE, FIR, FAI }, Half);
            set(GHO, { GHO, PSY }, Double); set(GHO, { DAR }, Half); set(GHO, { NOR }, No);
            set(STE, { ROC, ICE, FAI }, Double); set(STE, { STE, FIR, WAT, ELE }, Half);
            set(FIR, { BUG, STE, GRA, ICE }, Double); set(FIR, { ROC, FIR, WAT, DRA }, Half);
            set(WAT, { GRO, ROC, FIR }, Double); set(WAT, { WAT, GRA, DRA }, Half);
            set(GRA, { GRO, ROC, WAT }, Double); set(GRA, { FLY, POI, BUG, STE, FIR, GRA, DRA }, Half);
            set(ELE, { FLY, WAT }, Double); set(ELE, { GRA, ELE, DRA }, Half); set(ELE, { GRO }, No);
            set(PSY, { FIG, POI }, Double); set(PSY, { STE, PSY }, Half); set(PSY, { DAR }, No);
            set(ICE, { FLY, GRO, GRA, DRA }, Double); set(ICE, { STE, FIR, WAT, ICE }, Half);
            set(DRA, { DRA }, Double); set(DRA, { STE }, Half); set(DRA, { FAI }, No);
            set(DAR, { GHO, PSY }, Double); set(DAR, { FIG, DAR, FAI }, Half);
            set(FAI, { FIG, DRA, DAR }, Double); set(FAI, { POI, STE, FIR }, Half);
            built = true;
        }
        bool any = false;       // the product of the multipliers, as halves
        if (move >= 18)
            return false;
        for (int i = 0; i < 3; i++)
        {
            if (types[i] >= 18 || (i > 0 && types[i] == types[0]) || (i == 2 && types[2] == types[1]))
                continue;
            any = true;
            num *= dry && types[i] == WaterType ? (u8)Double : table[move][types[i]];
            den *= 2;
        }
        return any;
    }

    u8 TypeEffect(u8 move, const u8 types[3])
    {
        return MoveEffect(0, move, types);
    }

    u8 MoveEffect(u16 id, u8 type, const u8 types[3])
    {
        enum : u16 { FlyingPress = 560, FreezeDry = 573, ThousandArrows = 614 };
        enum : u8 { Flying = 2 };
        int num = 1, den = 1;
        if (!ChartFactor(type, types, id == FreezeDry, num, den))
            return 1;
        if (id == FlyingPress)
            ChartFactor(Flying, types, false, num, den);        // Fighting and Flying at once
        // It brings a Flying one down, with the plain damage.
        if (id == ThousandArrows && (types[0] == Flying || types[1] == Flying || types[2] == Flying))
            return 1;
        return num == 0 ? 0 : num > den ? 2 : num < den ? 3 : 1;
    }

    const char *EffectLabel(u8 effect)
    {
        switch (effect)
        {
        case 0:  return "No effect";
        case 2:  return "Super effective";
        case 3:  return "Not very effective";
        default: return "";
        }
    }

    const char *BattlePocketName(u8 pocket)
    {
        switch (pocket)
        {
            case 0: return TR("battle_bag.pocket.rotom_powers", "Rotom Powers", "Battle Bag pocket name. Max 16");
            case 1: return TR("battle_bag.pocket.hp_pp", "HP/PP Restore", "Battle Bag pocket name. Max 16");
            case 2: return TR("battle_bag.pocket.status", "Status Restore", "Battle Bag pocket name. Max 16");
            case 3: return TR("battle_bag.pocket.balls", "Pok\xC3\xA9 Balls", "Battle Bag pocket name. Max 16");
            case 4: return TR("battle_bag.pocket.battle_items", "Battle Items", "Battle Bag pocket name. Max 16");
        }
        return "?";
    }

    const char *BattlePocketButton(u8 pocket)
    {
        static const char *const buttons[] = {
            "battle_bag.pocket_rotom_powers", "battle_bag.pocket_hp_pp", "battle_bag.pocket_status",
            "battle_bag.pocket_balls", "battle_bag.pocket_battle_items",
        };
        return pocket < BattlePocketCount ? buttons[pocket] : nullptr;
    }

    const char *TargetButton(u8 slot)
    {
        static const char *const buttons[] = { "battle_target.top_left", "battle_target.top_right",
                                               "battle_target.bottom_left", "battle_target.bottom_right" };
        return slot < TargetCount ? buttons[slot] : nullptr;
    }

    const char *TargetLabel(u8 slot)
    {
        static const char *const labels[] = { "Top left", "Top right", "Bottom left", "Bottom right" };
        return slot < TargetCount ? labels[slot] : "?";
    }

    bool IsBallItem(u16 item)
    {
        // Master .. Cherish, Fast .. Park, Dream, Beast.
        return (item >= 1 && item <= 16) || (item >= 492 && item <= 500) || item == 576 || item == 851;
    }

    bool IsHpOnlyItem(u16 item)
    {
        // Max / Hyper / Super Potion, Potion; Fresh Water, Soda Pop,
        // Lemonade, Moomoo Milk, Energy Powder, Energy Root; Berry Juice;
        // Oran, Sitrus Berry.
        switch (item)
        {
        case 17: case 24: case 25: case 26:
        case 30: case 31: case 32: case 33: case 34: case 35:
        case 43: case 155: case 158:
            return true;
        default:
            return false;
        }
    }

    bool AsksForMove(u16 item)
    {
        return item == 38 || item == 39 || item == 154;     // Ether, Max Ether, Leppa Berry
    }

    const char *CommandLabel(BattleCommand command)
    {
        static const char *const names[] = { "Fight", "Bag", "Pok\xC3\xA9mon", "Run" };
        return (u8)command < (u8)BattleCommand::Count ? names[(u8)command] : "?";
    }

    u8 BuildMoveRows(MoveRow rows[4], const u16 moves[4], const u8 pp[4], const u8 maxPp[4], const u8 type[4],
                     const u8 effect[4], u8 listCount)
    {
        u8 count = 0;
        for (u8 i = 0; i < 4 && moves[i] != 0; i++)
        {
            MoveRow &row = rows[count++];
            row = MoveRow();
            row.move = moves[i];
            row.pp = pp[i];
            row.maxPp = maxPp[i];
            if (i < listCount)
            {
                row.type = type[i];
                row.effect = effect[i];
            }
        }
        for (u8 i = count; i < 4; i++)
            rows[i] = MoveRow();
        return count;
    }

    u8 StepCursor(u8 cursor, u8 count, s32 delta)
    {
        if (count == 0)
            return 0;
        return (u8)(((s32)cursor + delta % count + count) % count);
    }

    static std::string Format(const char *fmt, unsigned a, unsigned b = 0)
    {
        char buf[48];
        std::snprintf(buf, sizeof(buf), fmt, a, b);
        return buf;
    }

    static const char *const CommandActions[] = { "battle-fight", "battle-bag", "battle-pokemon", "battle-flee" };
    static const char *const MoveActions[] = { "battle-move1", "battle-move2", "battle-move3", "battle-move4" };
    static const char *const MoveBack = "battle-moves-back";
    // Doubles, the second Pokemon's commands: the game's back arrow (where Run is for the
    // first) returns to the first Pokemon's commands.
    static const char *const CommandBack = "battle-command-back";
    static const char *const PartySlots[] = { "party.slot1", "party.slot2", "party.slot3",
                                              "party.slot4", "party.slot5", "party.slot6" };
    static const char *const PickSlots[] = { "bag_party.slot1", "bag_party.slot2", "bag_party.slot3",
                                             "bag_party.slot4", "bag_party.slot5", "bag_party.slot6" };

    // Which page shows for the game's screen. Other screens (intro objects,
    // questions the menu doesn't know) get the helper; one not reached from
    // the Bag or Pokémon list shows only once it has stayed (Visible).
    static BattlePage PageFor(const BattleSnapshot &snap, u8 moveTarget)
    {
        if (snap.afterCatch)
            return BattlePage::Game;
        if (!snap.inBattle)
            return BattlePage::Hidden;
        switch (snap.menu)
        {
        case GameMenu::Command:     return BattlePage::Command;
        case GameMenu::Moves:       return BattlePage::Moves;
        case GameMenu::Pokemon:
        case GameMenu::PokemonPage: return BattlePage::Party;
        case GameMenu::Bag:         return BattlePage::Bag;
        case GameMenu::Question:
            if (snap.question == QuestionNextPokemon)
                return BattlePage::Question;
            // Off by default; the game's own screen (and its helper) as before.
            return snap.switchPromptOn && UI::Record::HostActive() && IsSwitchQuestion(snap.question, snap.promptText) ? BattlePage::SwitchPrompt
                                                                                           : BattlePage::Game;
        // The HD target page only when it has a target it can vouch for: in battles whose
        // slots it cannot verify (a partner on either side) every slot is marked not live, and
        // the HD page then held A with nothing to pick (26 Nov, Route 5 double: stuck 10 min).
        // The game's own target screen takes those.
        case GameMenu::Target:
            return FirstTarget(snap.targets, moveTarget) < 4 ? BattlePage::Target : BattlePage::Game;
        case GameMenu::Other:
            return snap.otherVtable == TargetVtable && FirstTarget(snap.targets, moveTarget) < 4 ? BattlePage::Target
                                                                                     : BattlePage::Game;
        default:                    return BattlePage::Hidden;
        }
    }

    // Where the Pokemon list starts: the first one that could come in (0: none could). In a double the
    // second is in battle too.
    static u8 FirstInReserve(const BattleSnapshot &snap)
    {
        for (u8 i = std::max<u8>(1, snap.ownInBattle); i < snap.partyCount && i < 6; i++)
            if (snap.party[i].hp > 0 && !snap.party[i].egg)
                return i;
        return 0;
    }

    // Which four moves a list shows: a key is for the row it was pressed on, so it only counts while the same rows are up.
    static u32 MovesDrawn(const BattleSnapshot &snap)
    {
        u32 sum = snap.moveCount;
        for (u8 i = 0; i < 4; i++)
            sum = sum * 1009 + (i < snap.moveCount ? snap.moves[i].move : 0u);
        return sum;
    }

    bool BattleMenu::RowsAsDrawn(const BattleSnapshot &snap) const
    {
        return !Peeking() || m_peek != BattlePage::Moves || m_peekMoves == MovesDrawn(snap);
    }

    // Where Fight's list opens: on the move this Pokemon used last in this battle, as the game's does. (One row was
    // remembered for everybody, also from the battle before.)
    u8 BattleMenu::OpeningMove(const BattleSnapshot &snap) const
    {
        const LastUsed &last = m_lastUsed[snap.choosing & 1];
        return last.moves == MovesDrawn(snap) && last.row < snap.moveCount ? last.row : 0;
    }

    void BattleMenu::DropEarlyKeys(void)
    {
        m_peekHeld = 0;
        m_peekHeldAge = 0;
        m_peekPower = false;
        m_peekPowerWait = 0;
    }

    void BattleMenu::Enter(BattlePage page, const BattleSnapshot &snap)
    {
        // Fight's list was drawn before the game's was up: it stays as it was drawn, on the row it is on.
        const bool ahead = page == BattlePage::Moves && Peeking() && m_peek == BattlePage::Moves && m_peekMoves == MovesDrawn(snap)
                           && m_peekCursor < snap.moveCount;
        // fast_input: a choice made while the game's menu was still coming
        // survives the game showing no menu for a moment and comes back with the same page; a
        // command menu the game only flashed after a choice went is logged (the bar stayed hidden).
        if (m_fast)
        {
            if (m_queued != nullptr && !m_pending && page == BattlePage::Hidden
                && (m_page == BattlePage::Command || m_page == BattlePage::Moves))
            {
                m_kept.Offer(m_queued, (int)m_page);
                m_keptCursor = m_cursor;
                m_keptPower = m_powerSent ? BattlePower::None : m_power;
            }
            else if (page != BattlePage::Hidden && m_kept.choice != nullptr && (int)page != m_kept.page)
                m_kept.Clear();
            if (m_page == BattlePage::Command && page != BattlePage::Command && m_awaitReady && !m_arrival.ready
                && m_arrival.frames > 0 && m_fastLog.size() < 16)
                m_fastLog.push_back(Format("fast-input: command menu flashed %uf, bar kept hidden", (unsigned)m_arrival.frames));
        }
        m_arrival.Reset();
        m_fromGame = (m_page == BattlePage::Game && m_menu != GameMenu::Other) || m_page == BattlePage::Party
                     || m_page == BattlePage::Bag;
        // The Pokémon list without the Pokémon command: the game asks for
        // the next Pokémon (a faint), so there is no way back.
        // The game's own "Will you switch your Pok�mon?" (after a foe faints) opens the list too,
        // but B goes back from it (tester, 4 Dec: B did nothing); only "Use next Pok�mon?" and a
        // faint with no question force a choice.
        // The question is remembered until the next turn's menu, not only the frame before the
        // list: the game shows no menu or a message between its Yes and the list (a player,
        // Windows beta.25: B did nothing on the list after "Will you switch?" + Yes).
        if (page == BattlePage::Party)
            m_forced = !m_sentPokemon && !(m_questionThisTurn != 0 && m_questionThisTurn != QuestionNextPokemon
                                           && m_questionThisTurn != QuestionForgetMove);
        if (page != BattlePage::Hidden)
            m_sentPokemon = false;
        m_description = false;
        m_power = BattlePower::None;
        m_powerSent = false;
        m_powerWait = 0;
        m_powerOff = BattlePower::None;
        m_powerStays = false;
        m_powerOffHeld = false;
        m_powerKept = false;
        m_zBackPending = false;
        if (page != BattlePage::Command)
            m_peek = BattlePage::Hidden;
        // A key kept for the move list belongs to that one Fight press: leaving the command and
        // move pages drops it. (This was checked only on those pages, so it never ran: a kept A
        // survived the turn or the battle and picked a move the moment Fight was next chosen.
        // A player, PC with a controller, beta.13.)
        if (!ahead)
            DropEarlyKeys();
        m_early = ahead;
        if (page == BattlePage::Hidden && m_pending && (m_page == BattlePage::Moves || m_page == BattlePage::Command
                                                        || m_page == BattlePage::Target))
            m_sentHold = 60;
        // An A in the very frame another page turns into the move list was not for a row of it.
        m_unseen = page == BattlePage::Moves && !ahead && m_page != BattlePage::Moves;
        // Run is sent in a battle without an escape only to forfeit a link battle. The game asks first: shown at once, or its answers
        // stay out of the picture for 1.5 s while A already takes the one its cursor stands on.
        m_forfeit = page == BattlePage::Game && (m_page == BattlePage::Game ? m_forfeit : m_pendingRun && !BattleCanRun(snap.kind));
        m_page = page;
        m_menu = snap.menu;
        m_afterCatch = snap.afterCatch;
        m_stable = 0;
        m_pending = false;
        m_pendingFrames = 0;
        m_refusing = m_refused = 0;
        m_queued = nullptr;
        m_note.clear();
        m_popup = false;
        m_summary = false;
        m_popupCursor = 0;
        m_goal = Goal::None;
        m_busyText.clear();
        m_stepSent = false;
        // Fight first every turn; the move list starts where the game's does
        // (it remembers the last move used). The game taps a move by its place, so its own cursor need not follow.
        m_cursor = ahead ? m_peekCursor : page == BattlePage::Moves && snap.gameCursor < snap.moveCount ? snap.gameCursor : 0;
        if (page == BattlePage::Party)
        {
            // The first Pokémon that could come in.
            m_cursor = FirstInReserve(snap);
        }
        if (page == BattlePage::Target) m_cursor = FirstTarget(snap.targets, m_moveTarget);
        m_bagCursor = 0;
        m_bagTop = 0;
        m_wantPocket = -1;
        m_seenPocket = snap.bagPocket;
        m_seenPick = false;
        m_pickCursor = 0;
        if (m_fast && m_kept.choice != nullptr && (int)page == m_kept.page)
        {
            m_queued = m_kept.choice;
            m_cursor = m_keptCursor;
            m_power = page == BattlePage::Moves ? m_keptPower : BattlePower::None;
            m_powerKept = m_power != BattlePower::None;
            m_kept.Clear();
        }
    }

    static std::string MonName(const BattleSnapshot &snap, u8 slot);

    // Notes more than one place ends a goal with.
    static std::string NoAnswer(void) { return TR("battle_bag.silent", "The game didn't answer, try again", "Battle menu note. Max 60"); }
    static std::string NoZMove(void) { return TR("battle.power.no_z", "No Z-Move", "Move plate tag (styles D/E) while Z-Power is on: this move has no Z-Move. Max 18"); }
    static std::string CantRun(void) { return TR("battle_note.trainer", "Can't run from a trainer", "Battle menu note. Max 48"); }
    static std::string BagChanged(void) { return TR("battle_bag.changed", "The Bag changed, choose again", "Battle Bag note. Max 60"); }
    static std::string AskMoveNote(const std::string &item)
    {
        return Lang::Fill(TR("bag.unread", "{command}: use the bottom screen (L+R)", "Bag message; {command} a menu entry, L+R the buttons. Max 60"), { { "command", item } });
    }
    static std::string Trapped(const std::string &mon)
    {
        return Lang::Fill(TR("battle_party.trapped", "{mon} can't be switched out (trapped)", "Battle Pok\xC3\xA9mon list note. Max 60"), { { "mon", mon } });
    }

    // Why the game didn't switch. One in battle: it can't leave (Wrap, Mean Look, Shadow Tag). With two there is another
    // reason, the one the first already changes places with, and for a fainted one nobody is trapped: no guess then.
    static std::string SwitchRefused(const BattleSnapshot &snap, bool forced)
    {
        if (snap.ownInBattle > 1 || forced)
            return TR("battle_party.refused", "The game didn't allow this switch", "Battle Pok\xC3\xA9mon list note, in a double battle or when one has fainted. Max 60");
        return Trapped(MonName(snap, snap.choosing < snap.partyCount ? snap.choosing : 0));
    }

    void BattleMenu::StartGoal(Goal goal, int arg, const std::string &busy, u16 item)
    {
        m_goal = goal;
        if (goal == Goal::Use || goal == Goal::Switch || goal == Goal::Pick || goal == Goal::Target)
        {
            m_turnSentBefore = m_turnSent;
            m_turnSent = true;
            m_sentBy = m_asked;
        }
        m_goalArg = arg;
        m_goalItem = item;
        m_goalFrames = 0;
        m_goalSteps = 0;
        m_tries = 0;
        m_lastTap = nullptr;
        m_stepSent = false;
        m_used = false;
        m_busyText = busy;
        m_note.clear();
    }

    void BattleMenu::EndGoal(const std::string &note)
    {
        m_goal = Goal::None;
        m_busyText.clear();
        m_note = note;
    }

    u32 BattleMenu::GameSignature(const BattleSnapshot &snap) const
    {
        u32 sig = (u32)snap.menu;
        sig = sig * 31 + snap.bagPocket;
        sig = sig * 31 + (snap.bagItemPage ? 1 : 0) + (snap.bagPick ? 2 : 0);
        sig = sig * 31 + snap.bagPickCursor;
        sig = sig * 31 + snap.bagPageIndex;
        sig = sig * 31 + snap.bagItemCount;
        sig = sig * 31 + snap.question;
        sig = sig * 31 + snap.partyCount;
        return sig;
    }

    void BattleMenu::Tap(BattleMenuOutput &out, const char *button, u32 limit)
    {
        // The action layer refuses a button nobody has tapped yet; say so
        // instead of waiting for it.
        const LayoutButton *known = button != nullptr ? FindLayoutButton(button) : nullptr;
        if (known == nullptr || known->verified != LayoutVerified::Tap)
        {
            EndGoal("Not tried in the game yet: use the bottom screen");
            return;
        }
        m_tries = button == m_lastTap ? m_tries + 1 : 1;
        m_lastTap = button;
        if (m_tries > limit)
        {
            EndGoal(NoAnswer());
            return;
        }
        out.tap = button;
        m_stepSent = true;
        m_goalSteps++;
    }

    void BattleMenu::PressB(BattleMenuOutput &out)
    {
        static const char *const pressB = "press B";
        m_tries = m_lastTap == pressB ? m_tries + 1 : 1;
        m_lastTap = pressB;
        if (m_tries > 3)
        {
            EndGoal(NoAnswer());
            return;
        }
        out.press = BattleKeys::B;
        m_stepSent = true;
        m_goalSteps++;
    }

    void BattleMenu::Drive(const BattleSnapshot &snap, BattleMenuOutput &out)
    {
        if (m_goal == Goal::None)
            return;
        // Use reaches its item's page one "next" tap at a time: a step (and its time) per item.
        const u32 items = m_goal == Goal::Use ? snap.bagItemCount : 0;
        if (++m_goalFrames > GoalFrames + items * ItemStepFrames || m_goalSteps > GoalSteps + items)
        {
            EndGoal(NoAnswer());
            return;
        }
        // Use is done once the game asks "Which Pokemon?". Not after the settle wait below: that counts game frames (about
        // 23, 0.8 s at 30 fps or with lag) and the pick list is drawn meanwhile, so the first tap on it, once the tap guard's
        // 0.4 s were over, came while Busy and did nothing. Pick waits for a settled game before its own tap.
        if (m_goal == Goal::Use && snap.menu == GameMenu::Bag && snap.bagPick)
        {
            EndGoal("");
            return;
        }
        if (snap.actionRunning)
            return;
        if (m_stepSent)
        {
            // Our step is done: look again once the game has settled.
            m_stepSent = false;
            m_gameStable = 0;
            return;
        }
        if (m_gameStable < StepSettleFrames || m_stable < ListSettleFrames || m_gapFrames > 0)
            return;

        switch (m_goal)
        {
        case Goal::Switch:
            // The game refuses a switch when the Pokemon in battle can't leave (Wrap, Bind,
            // Mean Look, Shadow Tag, ...), in a double also to the one the other already changes places with:
            // it says so on its own (hidden) screen and stays. Say it
            // here at once instead of retrying into "The game didn't answer" (tester, Mac alpha.8,
            // trapped by Wrap). The fainted / already-in-battle cases never get here.
            if (snap.menu == GameMenu::Pokemon)
            {
                if (m_used)
                    EndGoal(SwitchRefused(snap, m_forced));
                else if (m_goalArg >= 0 && m_goalArg < 6)
                {
                    Tap(out, PartySlots[m_goalArg]);
                    m_pageSlot = m_goalArg;
                }
            }
            else if (snap.menu == GameMenu::PokemonPage && m_pageSlot != m_goalArg)
                // Another Pokemon's page, left open by a Switch that went nowhere: its Switch would
                // bring that one in. Back to the list first.
                Tap(out, "battle_party_page.back");
            else if (snap.menu == GameMenu::PokemonPage)
            {
                // Two taps on Switch (a first one can be lost), then the game's refusal.
                if (m_used && m_tries >= 2)
                    EndGoal(SwitchRefused(snap, m_forced));
                else
                {
                    Tap(out, "battle_party_page.switch", 2);
                    m_used = true;
                }
            }
            else
                EndGoal("");
            break;
        case Goal::PartyBack:
            if (snap.menu == GameMenu::Pokemon)
            {
                Tap(out, "battle_party.back");
                m_used = true;
            }
            else if (snap.menu == GameMenu::PokemonPage)
                Tap(out, "battle_party_page.back");
            else
                EndGoal("");
            break;
        case Goal::Tab:
            if (snap.menu != GameMenu::Bag)
                EndGoal("");
            else if (snap.bagPick)
                PressB(out);
            else if (snap.bagItemPage)
                Tap(out, "battle_bag_item_page.back");
            else if (snap.bagPocket == m_goalArg)
                EndGoal("");
            else
                Tap(out, BattlePocketButton((u8)m_goalArg));
            break;
        case Goal::Use:
            if (snap.menu != GameMenu::Bag || snap.bagPick)
                EndGoal("");    // used (a ball, the Bag closed), or the game asks for a Pokémon
            else if (!snap.bagItemPage)
            {
                if (m_used)
                    EndGoal(TR("battle_bag.refused", "The game didn't use it", "Battle Bag note. Max 48"));
                else if (m_goalArg >= snap.bagItemCount || snap.bagItems[m_goalArg].id != m_goalItem)
                    EndGoal(BagChanged());
                else
                {
                    // Its own row opens its page. From the eighth item on the last whole row is the nearest one, and
                    // a list still scrolled from before opens another item: the arrows go the rest of the way.
                    static const char *const Rows[] = { "bag.item_row1", "bag.item_row2", "bag.item_row3", "bag.item_row4",
                                                        "bag.item_row5", "bag.item_row6", "bag.item_row7" };
                    Tap(out, Rows[std::min<int>(std::max<int>(m_goalArg, 0), 6)]);
                }
            }
            else if (snap.bagPageIndex >= snap.bagItemCount)
                EndGoal(NoAnswer());
            else if (snap.bagPageIndex != m_goalArg)
                Tap(out, snap.bagPageIndex < m_goalArg ? "battle_bag_item_page.next_item"
                                                       : "battle_bag_item_page.prev_item",
                    snap.bagItemCount + 1u);
            else if (snap.bagItems[m_goalArg].id != m_goalItem)
                EndGoal(BagChanged());
            else
            {
                Tap(out, "battle_bag_item_page.use", 2);
                m_used = true;
            }
            break;
        case Goal::Pick:
            // A tap on a slot off the game's cursor only moves the cursor;
            // the next tap uses the item.
            if (snap.menu != GameMenu::Bag || !snap.bagPick)
                EndGoal("");
            else if (m_goalArg >= 0 && m_goalArg < 6)
            {
                Tap(out, PickSlots[m_goalArg], 3);
                m_used = true;
            }
            break;
        case Goal::BagList:
        case Goal::BagBack:
            if (snap.menu != GameMenu::Bag)
                EndGoal("");
            else if (snap.bagPick)
                PressB(out);
            else if (snap.bagItemPage)
                Tap(out, "battle_bag_item_page.back");
            else if (m_goal == Goal::BagBack)
            {
                Tap(out, "battle_bag.back");
                m_used = true;
            }
            else
                EndGoal("");
            break;
        case Goal::Target:
        case Goal::TargetBack:
            if (PageFor(snap, m_moveTarget) != BattlePage::Target)
                EndGoal("");
            else if (m_goal == Goal::Target && m_used)
                EndGoal(NoAnswer());
            else if (m_goal == Goal::Target && (m_goalArg < 0 || m_goalArg >= 4
                     || !TargetSelectable(snap.targets[m_goalArg], m_moveTarget)))
                EndGoal(NoAnswer());
            else
            {
                Tap(out, m_goal == Goal::Target ? TargetButton((u8)m_goalArg) : "battle_target.back", 2);
                m_used = true;
            }
            break;
        case Goal::Answer:
            if (snap.menu != GameMenu::Question)
                EndGoal("");
            else
            {
                Tap(out, m_goalArg == 0 ? "battle_ask.first" : "battle_ask.second");
                m_used = true;
            }
            break;
        default:
            EndGoal("");
            break;
        }
    }

    static std::string MonName(const BattleSnapshot &snap, u8 slot)
    {
        if (slot >= snap.partyCount)
            return "?";
        return snap.party[slot].name.empty() ? std::string("that Pok\xC3\xA9mon") : snap.party[slot].name;
    }

    void BattleMenu::UpdateParty(const BattleSnapshot &snap, u32 pressed)
    {
        const int count = snap.partyCount;
        if (m_cursor >= count && count > 0)
            m_cursor = (u8)(count - 1);
        if (m_summary)
        {
            if ((pressed & BattleKeys::B) || !PanelPage())
                m_summary = false;
            return;
        }
        if (m_popup)
        {
            const u8 entries = PopupEntries();
            if (m_popupCursor >= entries)
                m_popupCursor = 0;
            if (pressed & (BattleKeys::Up | BattleKeys::Down))
                m_popupCursor = StepCursor(m_popupCursor, entries, pressed & BattleKeys::Up ? -1 : 1);
            else if (pressed & BattleKeys::B)
                m_popup = false;
            else if (pressed & BattleKeys::A)
            {
                m_popup = false;
                if (m_popupCursor == 0)
                    StartGoal(Goal::Switch, m_cursor, Lang::Fill(m_forced ? TR("battle_party.go_forced", "Go, {mon}!", "Battle: sending {mon} out. Max 48")
                                                          : TR("battle_party.go", "Come back! Go, {mon}!", "Battle: switching to {mon}. Max 48"),
                                                 { { "mon", MonName(snap, m_cursor) } }));
                else if (m_popupCursor == 1 && entries == 3)
                    m_summary = true;
            }
            return;
        }

        int dx = 0, dy = 0;
        if (pressed & BattleKeys::Left)
            dx = -1;
        else if (pressed & BattleKeys::Right)
            dx = 1;
        else if (pressed & BattleKeys::Up)
            dy = -1;
        else if (pressed & BattleKeys::Down)
            dy = 1;
        if (dx != 0 || dy != 0)
        {
            m_cursor = (u8)(PartyDocked() || PanelPage() ? PartyListMove(m_cursor, dx, dy, count) : PartyMove(m_cursor, dx, dy, count));
            m_note.clear();
        }
        else if ((pressed & BattleKeys::A) && m_cursor < count)
        {
            const BattlePartyMon &mon = snap.party[m_cursor];
            if (mon.egg)
                m_note = TR("battle_party.egg", "An Egg can't battle!", "Battle Pok\xC3\xA9mon list note. Max 48");
            else if (mon.hp == 0)
                m_note = Lang::Fill(TR("battle_party.fainted", "{mon} has no energy left to battle!", "Battle Pok\xC3\xA9mon list note. Max 60"), { { "mon", MonName(snap, m_cursor) } });
            else if (m_cursor < std::max<u8>(1, snap.ownInBattle))
                m_note = Lang::Fill(TR("battle_party.active", "{mon} is already in battle!", "Battle Pok\xC3\xA9mon list note. Max 60"), { { "mon", MonName(snap, m_cursor) } });
            else
            {
                m_popup = true;
                m_popupCursor = 0;
                m_note.clear();
            }
        }
        else if (pressed & BattleKeys::B)
        {
            if (m_forced)
                m_note = TR("battle_party.choose", "Choose a Pok\xC3\xA9mon to send out", "Battle Pok\xC3\xA9mon list: title when one has fainted, and the note if B is pressed. Max 40");
            else
                StartGoal(Goal::PartyBack, 0, "");
        }
    }

    void BattleMenu::UpdateBag(const BattleSnapshot &snap, u32 pressed)
    {
        if (snap.bagPocket != m_seenPocket)
        {
            m_seenPocket = snap.bagPocket;
            m_bagCursor = 0;
            m_bagTop = 0;
        }
        if (m_wantPocket == (s32)snap.bagPocket || m_goal != Goal::Tab)
            m_wantPocket = -1;
        if (snap.bagPick && !m_seenPick)
        {
            // Where the game's cursor is, or for an HP item the first
            // Pokémon it would help.
            m_pickCursor = snap.bagPickCursor < snap.partyCount ? snap.bagPickCursor : 0;
            const u16 item = snap.bagPageIndex < snap.bagItemCount ? snap.bagItems[snap.bagPageIndex].id : 0;
            const BattlePartyMon &on = snap.party[m_pickCursor];
            if (IsHpOnlyItem(item) && (on.hp == 0 || on.hp >= on.maxHp))
                for (u8 i = 0; i < snap.partyCount; i++)
                    if (snap.party[i].hp > 0 && snap.party[i].hp < snap.party[i].maxHp && !snap.party[i].egg)
                    {
                        m_pickCursor = i;
                        break;
                    }
        }
        m_seenPick = snap.bagPick;
        const u8 count = snap.bagItemCount;
        if (m_bagCursor >= count)
            m_bagCursor = count > 0 ? (u8)(count - 1) : 0;
        // A press while a pocket is changing is kept (the latest one) and applied once the new
        // pocket is up, instead of being dropped (roadmap bug 5). Only list keys: A, B and
        // the pick list wait for a settled screen.
        const u32 listKeys = BattleKeys::Up | BattleKeys::Down | BattleKeys::Left | BattleKeys::Right
                             | BattleKeys::L | BattleKeys::R;
        // "Which Pokemon?" is ours as soon as it is up (Goal::Use ends there, Drive), also while the Use tap's action still
        // runs: its A or B starts a goal that waits for the action and a settled game before its own tap. Dropped, the first
        // A on a pick list shown ready did nothing (last_item_test).
        const bool pickUp = snap.bagPick && snap.menu == GameMenu::Bag;
        if (Busy() || (snap.actionRunning && !pickUp))
        {
            // Stars Deluxe: B (or Back) while Use still walks the item page to a far item, one "next" tap at a time, stops
            // it: back to the list, nothing used, the cursor on the item the game's page had come to. B did nothing until
            // the item was used (as in the field Bag).
            if (m_goal == Goal::Use && !m_used && (pressed & BattleKeys::B))
            {
                m_turnSent = m_turnSentBefore;
                if (snap.bagItemPage && snap.bagPageIndex < count)
                {
                    m_bagCursor = snap.bagPageIndex;
                    if (m_bagCursor < m_bagTop)
                        m_bagTop = m_bagCursor;
                    else if (m_bagCursor >= m_bagTop + ShownBagRows())
                        m_bagTop = (u8)(m_bagCursor - ShownBagRows() + 1);
                }
                StartGoal(Goal::BagList, 0, "");
                m_bagHeldPress = 0;
                return;
            }
            if (pressed & listKeys)
                m_bagHeldPress = pressed & listKeys;
            return;
        }
        if (m_bagHeldPress != 0 && !snap.bagPick && (pressed & ~listKeys) == 0)
        {
            pressed |= m_bagHeldPress;
            if ((pressed & (BattleKeys::Up | BattleKeys::Down)) && (pressed & (BattleKeys::Left | BattleKeys::Right | BattleKeys::L | BattleKeys::R)))
                pressed &= ~(BattleKeys::Up | BattleKeys::Down);   // one thing at a time: the pocket first
        }
        m_bagHeldPress = 0;
        if (pressed != 0) m_bagDragged = false;

        if (snap.bagPick)
        {
            if (pressed & BattleKeys::Up)
                m_pickCursor = StepCursor(m_pickCursor, snap.partyCount, -1);
            else if (pressed & BattleKeys::Down)
                m_pickCursor = StepCursor(m_pickCursor, snap.partyCount, 1);
            else if (pressed & BattleKeys::B)
                StartGoal(Goal::BagList, 0, "");
            else if ((pressed & BattleKeys::A) && m_pickCursor < snap.partyCount)
            {
                const BattlePartyMon &mon = snap.party[m_pickCursor];
                const u16 item = snap.bagPageIndex < count ? snap.bagItems[snap.bagPageIndex].id : 0;
                if (AsksForMove(item))
                    m_note = AskMoveNote(snap.bagItems[snap.bagPageIndex].name);        // the Bag was opened on the game's screen
                else if (IsHpOnlyItem(item) && (mon.hp == 0 || mon.hp >= mon.maxHp))
                    m_note = TR("battle_bag.no_effect", "It won't have any effect.", "Battle Bag note. Max 48");
                else
                    StartGoal(Goal::Pick, m_pickCursor,
                              Lang::Fill(TR("battle_bag.using_on", "Using {item} on {mon}...", "Battle Bag: what is happening. Max 60"),
                                         { { "item", snap.bagPageIndex < count ? snap.bagItems[snap.bagPageIndex].name : std::string("it") },
                                           { "mon", MonName(snap, m_pickCursor) } }), item);
            }
            if (pressed & (BattleKeys::Up | BattleKeys::Down))
                m_note.clear();
            return;
        }

        if (pressed & (BattleKeys::Left | BattleKeys::L | BattleKeys::Right | BattleKeys::R))
        {
            const s32 delta = (pressed & (BattleKeys::Left | BattleKeys::L)) ? -1 : 1;
            m_wantPocket = StepCursor(snap.bagPocket, BattlePocketCount, delta);
            StartGoal(Goal::Tab, m_wantPocket, "");
        }
        else if (pressed & (BattleKeys::Up | BattleKeys::Down))
        {
            m_bagCursor = StepCursor(m_bagCursor, count, (pressed & BattleKeys::Up) ? -1 : 1);
            if (m_bagCursor < m_bagTop)
                m_bagTop = m_bagCursor;
            else if (m_bagCursor >= m_bagTop + ShownBagRows())
                m_bagTop = (u8)(m_bagCursor - ShownBagRows() + 1);
            m_note.clear();
        }
        else if ((pressed & BattleKeys::A) && m_bagCursor < count)
        {
            const BattleBagItem &item = snap.bagItems[m_bagCursor];
            const std::string name = item.name.empty() ? std::string("it") : item.name;
            // With no room for another Pokémon the game ignores Use on a
            // ball without a word: the goal would end on the ball's page
            // with "The game didn't answer". Say why instead.
            // An Ether: the game then asks which move, a list this page can't show. The taps meant for the Pokemon
            // went on and could land on a move: refused before anything is tapped.
            if (AsksForMove(item.id))
                m_note = AskMoveNote(name);
            else if (IsBallItem(item.id) && snap.bagNoRoom)
                m_note = TR("battle_bag.full", "Your party and PC Boxes are full!", "Battle Bag note on a ball. Max 60");
            else
                StartGoal(Goal::Use, m_bagCursor, Lang::Fill(IsBallItem(item.id) ? TR("battle_bag.throwing", "Throwing {item}...", "Battle Bag: what is happening, a ball. Max 48")
                                                                    : TR("battle_bag.using", "Using {item}...", "Battle Bag: what is happening. Max 48"),
                                              { { "item", name } }), item.id);
        }
        else if (pressed & BattleKeys::B)
            StartGoal(Goal::BagBack, 0, "");
    }

    void BattleMenu::UpdateQuestion(const BattleSnapshot &, u32 pressed)
    {
        if (pressed & (BattleKeys::Up | BattleKeys::Down))
            m_cursor ^= 1;
        else if (pressed & BattleKeys::A)
            StartGoal(Goal::Answer, m_cursor, "");
    }

    // The switch prompt: Up / Down between the plates, A answers the highlighted one, B is Keep
    // Battling straight away (the game's own B does the same on its question).
    void BattleMenu::UpdateSwitchPrompt(const BattleSnapshot &, u32 pressed)
    {
        if (pressed & (BattleKeys::Up | BattleKeys::Down))
            m_cursor ^= 1;
        else if (pressed & BattleKeys::A)
            StartGoal(Goal::Answer, m_cursor & 1, "");
        else if (pressed & BattleKeys::B)
        {
            m_cursor = 1;
            StartGoal(Goal::Answer, 1, "");
        }
    }

    u32 BattleMenu::TapSwitchPrompt(s32 x, s32 y, const BattleSnapshot &snap)
    {
        if (m_page != BattlePage::SwitchPrompt || Busy())
            return 0;
        u8 cursor = m_cursor;
        const u32 keys = Screens::TapSwitchPrompt(x, y, cursor, BuildSwitchPromptText(snap.promptText, snap.foeNames),
                                                  SwitchPromptLook(snap.uiStyle));
        if (keys == BattleKeys::A)
            m_cursor = cursor;
        return keys;
    }

    void BattleMenu::UpdateTarget(const BattleSnapshot &snap, u32 pressed)
    {
        if (m_cursor >= 4 || !TargetSelectable(snap.targets[m_cursor], m_moveTarget)) m_cursor = FirstTarget(snap.targets, m_moveTarget);
        if (pressed & (BattleKeys::Left | BattleKeys::Up))
            m_cursor = NextTarget(snap.targets, m_cursor, -1, m_moveTarget);
        else if (pressed & (BattleKeys::Right | BattleKeys::Down))
            m_cursor = NextTarget(snap.targets, m_cursor, 1, m_moveTarget);
        else if ((pressed & BattleKeys::A) && m_cursor < 4 && TargetSelectable(snap.targets[m_cursor], m_moveTarget))
            StartGoal(Goal::Target, m_cursor, "");
        else if (pressed & BattleKeys::B)
            StartGoal(Goal::TargetBack, 0, "");
    }

    static u32 s_settleTest[2] = { 0, 0 };
    void BattleMenu::SetSettleForTest(u32 command, u32 moves)
    {
        s_settleTest[0] = command;
        s_settleTest[1] = moves;
    }

    BattleMenuOutput BattleMenu::Update(const BattleSnapshot &snap, u32 pressed)
    {
        const BattleMenuOutput out = UpdatePage(snap, pressed);
        // These pages are tracked before they get the keys, so a direction was only noticed a frame later:
        // the gold was on the new button at once, then back on the old one, and only then came over.
        const BattlePage page = ViewPage();
        if (page == m_trackPage && page != BattlePage::Party && page != BattlePage::Bag && TrackedCursor(snap) != m_trackCursor)
        {
            m_motion.from = m_trackCursor;
            m_motion.cursor = snap.nowMs;
            m_trackCursor = TrackedCursor(snap);
        }
        return out;
    }

    static const u32 DirectionKeys = BattleKeys::Up | BattleKeys::Down | BattleKeys::Left | BattleKeys::Right;

    // Where a direction goes from `cursor` on the move list as it is drawn (also while it is drawn ahead of the game's).
    u8 BattleMenu::MoveStep(const BattleSnapshot &snap, u8 cursor, u32 pressed) const
    {
        // Not for D/E: their plates are one column, and this diamond sent Down from the first
        // move to the third and Left to the fourth (a player's report).
        // By the page drawn, not the style: with Mega, Z-Power or Ultra Burst on offer they draw
        // the diamond too, and a tap there (its direction, then A) sent another move
        // (Thor, 21 Dec: Thunder Wave tapped, Psychic used).
        // (With the D / E card open too: Up and Down go to the next move, Left and Right do nothing.)
        const bool column = StyledPage();
        if (m_layout == BattleLayout::Bar && !m_description && UI::Record::HostActive() && !column)
        {
            // Stars Deluxe HUD: the moves are on a diamond (BattleMenuDraw.cpp), so a
            // direction goes straight to the move drawn there: up, right, down, left.
            const u8 target = (pressed & BattleKeys::Up) ? 0 : (pressed & BattleKeys::Right) ? 1
                            : (pressed & BattleKeys::Down) ? 2 : 3;
            return target < snap.moveCount ? target : cursor;
        }
        if (column && (pressed & (BattleKeys::Left | BattleKeys::Right)))
            // D/E: the four move plates are one column (BUILD-SPEC section 1
            // "Move plates"), so only Up / Down move; they fall through to the list walk below.
            return cursor;
        if (!column && m_layout == BattleLayout::Bar && !m_description && (pressed & (BattleKeys::Up | BattleKeys::Down)))
        {
            // Stars Deluxe: the bar layout shows the moves as a 2-column grid, so Up and
            // Down stay in the column (wrapping between its two rows) instead of walking
            // the list, which sent Down from the top right to the bottom left. (With a
            // move's description open there is no grid on screen: list order.)
            const u8 other = cursor < 2 ? cursor + 2 : cursor - 2;
            return other < snap.moveCount ? other : cursor;
        }
        if (pressed & BattleKeys::Up)
            return StepCursor(cursor, snap.moveCount, -1);
        if (pressed & BattleKeys::Down)
            return StepCursor(cursor, snap.moveCount, 1);
        if (m_layout == BattleLayout::Bar && (pressed & (BattleKeys::Left | BattleKeys::Right)))
        {
            // Horizontal movement stays in the grid row; an odd final
            // row with a single move stays put.
            const u8 adjacent = cursor ^ 1;
            return adjacent < snap.moveCount ? adjacent : cursor;
        }
        return cursor;
    }

    // A key on Fight's list before the game's own list can take it. The rule for every key here: what is sent is the row
    // that was drawn as chosen when A went down, or nothing. So the drawn cursor moves at once, A stands for the row it
    // is on (a direction after it is too late), B takes everything back (also what comes after it), and R counts for the
    // button that is still coming.
    void BattleMenu::EarlyKey(const BattleSnapshot &snap, u32 pressed, u8 &cursor)
    {
        const u32 keys = pressed & (DirectionKeys | BattleKeys::A | BattleKeys::B | BattleKeys::R);
        if (keys == 0)
        {
            if ((m_peekHeld != 0 || m_peekPower) && ++m_peekHeldAge > 120)
                DropEarlyKeys();
            return;
        }
        m_peekHeldAge = 0;
        if (keys & BattleKeys::B)
        {
            DropEarlyKeys();
            m_peekHeld = BattleKeys::B;
        }
        else if (m_peekHeld != 0) {}        // A: for the row it was on. B: back, whatever comes after it
        else if (keys & BattleKeys::R)
        {
            m_peekPower = !m_peekPower;
            m_peekHeld = 0;
        }
        else if (keys & DirectionKeys)
        {
            cursor = MoveStep(snap, cursor, keys);
            m_peekHeld = 0;
        }
        else if (cursor < snap.moveCount)
            m_peekHeld = BattleKeys::A;
    }

    BattleMenuOutput BattleMenu::UpdatePage(const BattleSnapshot &snap, u32 pressed)
    {
        BattleMenuOutput out;
        m_fast = snap.fastInput;
        m_cmdByteKnown = snap.readyCommand.set;
        m_asked = snap.choosing;
        m_nextAsked = snap.ownInBattle > 1 && m_asked > m_sentBy;
        BattlePage page = PageFor(snap, m_moveTarget);
        if (!snap.inBattle) { m_spread = false; m_zMode = false; m_moveTarget = TargetUnknown; m_moveType = 0xFF; m_moveId = 0; }
        if (page == BattlePage::Command)
            m_seenCommand = true;
        else if (!snap.inBattle)
            m_seenCommand = false;
        // Between the Pokémon list and a Pokémon's page the game shows no
        // screen, then its command menu, for a few frames: until a goal's
        // last tap is sent, the page stays through that.
        const bool steps = m_page == BattlePage::Party || m_page == BattlePage::Bag || m_page == BattlePage::Question
                           || m_page == BattlePage::Target || m_page == BattlePage::SwitchPrompt;
        if ((page == BattlePage::Hidden || page == BattlePage::Command
             || (page == BattlePage::Game && snap.menu == GameMenu::Other)) && steps && Busy() && !m_used && snap.inBattle
            && m_gapFrames < GapFrames)
        {
            m_gapFrames++;
            page = m_page;
        }
        else
            m_gapFrames = 0;
        // A page drawn ahead of the game's stays through the game's own transition (it shows
        // no menu, or a message, for a moment before its Bag or list is up).
        if (Peeking() && snap.inBattle && m_peekGap < GapFrames
            && (page == BattlePage::Hidden || (page == BattlePage::Game && snap.menu == GameMenu::Other)))
        {
            m_peekGap++;
            page = m_page;
        }
        else
            m_peekGap = 0;
        // The switch prompt stays while the same question is up, even on a frame its message text
        // isn't read (the text decides only which page comes up).
        if (page == BattlePage::Game && m_page == BattlePage::SwitchPrompt && snap.switchPromptOn
            && snap.menu == GameMenu::Question && snap.question == m_switchQuestion)
            page = BattlePage::SwitchPrompt;
        if (page == BattlePage::SwitchPrompt)
            m_switchQuestion = snap.question;
        if (snap.menu == GameMenu::Question)
            m_lastQuestion = m_questionThisTurn = snap.question;
        else if (!snap.inBattle || snap.menu == GameMenu::Command || snap.menu == GameMenu::Moves
                 || snap.menu == GameMenu::Bag)
            m_questionThisTurn = 0;
        // The command menu the move was sent from: the game leaves it up until the turn starts, a second and more. Counted
        // as the next turn's, an A more chose Fight there and its list stood over the attack (a player, Windows 0.2.1).
        // Two of ours: the second one's menu comes at once, that is no old one.
        const bool old = m_moveSent && !m_fast && page == BattlePage::Command && snap.inBattle && !snap.afterCatch
                         && snap.ownInBattle <= 1 && m_oldFrames < OldMenuFrames;
        m_oldFrames = !m_moveSent ? 0 : old ? m_oldFrames + 1 : m_oldFrames;
        if (old)
            page = BattlePage::Hidden;
        if (m_nextAsked && page == BattlePage::Command)
            m_sentHold = 0;                     // the second one's menu: no old one to wait out
        if (m_sentHold > 0)
        {
            if ((page == BattlePage::Command || page == BattlePage::Moves) && snap.inBattle && !snap.afterCatch)
                page = BattlePage::Hidden;
            m_sentHold--;
        }
        if (!snap.inBattle || (old && m_page == BattlePage::Hidden))
            m_sentHold = 0;
        // The item went if the Bag closed after our Use (or our choice of who gets it).
        // The Bag back without a command menu in between: the game only said why it can't.
        if (m_used && (m_goal == Goal::Use || m_goal == Goal::Pick) && snap.menu != GameMenu::Bag)
        {
            m_usedItem = m_goalItem;
            m_usedClosed = false;
            m_usedBy = snap.choosing;
        }
        else if (snap.menu == GameMenu::Command)
            m_usedClosed = true;
        else if (snap.menu == GameMenu::Bag && !m_usedClosed)
            m_usedItem = 0;
        if (snap.bagPick || !snap.inBattle)
            m_usedItem = 0;                     // it only asks who gets it
        if (!snap.inBattle)
        {
            m_lastItem = 0;
            m_lastUsed[0] = m_lastUsed[1] = LastUsed();
        }
        if (page != m_page || snap.afterCatch != m_afterCatch || (page == BattlePage::Game && snap.menu != m_menu))
            Enter(page, snap);
        m_menu = snap.menu;
        if (m_stable < 0xFFFF)
            m_stable++;
        m_hiddenFrames = m_page == BattlePage::Hidden && !old ? m_hiddenFrames + 1 : 0;
        // The game menu's arrival on this page, the kept press's gap, the
        // flicker guard and the "bar shown" mark for the timing log.
        m_timing.clock++;
        if (m_fast && (m_page == BattlePage::Command || m_page == BattlePage::Moves))
            m_arrival.Step(m_page == BattlePage::Command ? snap.readyCommand : snap.readyMoves, snap.readyByteValid, snap.readyByte,
                           m_page == BattlePage::Command ? CommandSettleFrames : MovesSettleFrames);
        if (m_kept.choice != nullptr && m_page == BattlePage::Hidden && ++m_kept.age > FastInput::KeepGapFrames)
            m_kept.Clear();
        if (!m_fast || !snap.inBattle)
        {
            m_kept.Clear();
            m_awaitReady = false;
        }
        if (m_fast && m_turnSent)
            m_awaitReady = true;
        if (m_awaitReady && m_page == BattlePage::Command && m_arrival.ready)
            m_awaitReady = false;
        {
            const bool shown = Visible();
            if (shown && !m_timing.shown)
            {
                m_timing.shown = true;
                m_timing.shownAt = m_timing.clock;
            }
            else if (!shown)
                m_timing.shown = false;
        }
        if (m_page == BattlePage::Bag && !snap.bagItemPage && !snap.bagPick && snap.bagItemCount > 0)
        {
            m_bagCached = true;
            m_bagCachePocket = snap.bagPocket;
            m_bagCacheCount = snap.bagItemCount;
            for (u8 i = 0; i < snap.bagItemCount && i < 64; i++)
            {
                m_bagCacheItems[i] = snap.bagItems[i];
                m_bagCacheItems[i].icon = nullptr;   // the icon cache may drop it meanwhile
            }
        }
        if (!snap.inBattle)
            m_bagCached = false;
        if (m_hiddenFrames >= TurnPlayedFrames || !snap.inBattle)
            m_turnSent = m_moveSent = false;
        if (m_page == BattlePage::Command && m_stable >= CommandSettleFrames) m_zMode = false;
        // Not on the second Pokemon's menu, nor back on the first one's: the turn has to have played.
        if (m_usedItem != 0 && m_page == BattlePage::Command && m_stable >= CommandSettleFrames && snap.choosing <= m_usedBy && !m_turnSent)
        {
            m_lastItem = m_usedItem;
            m_usedItem = 0;
        }
        const u32 sig = GameSignature(snap);
        if (sig != m_gameSig)
        {
            m_gameSig = sig;
            m_gameStable = 0;
        }
        else if (m_gameStable < 0xFFFF)
            m_gameStable++;

        // Button Mode L=A: L is A here too, and the game doesn't get it (it answered its own menu, which ours
        // covers). On the moves and in the Bag L keeps its own use.
        const u32 modeKeys = snap.lIsA ? BattleKeys::L : 0;
        if ((pressed & modeKeys) && ViewPage() != BattlePage::Moves && ViewPage() != BattlePage::Bag)
            pressed = (pressed & ~BattleKeys::L) | BattleKeys::A;
        // The lists are tracked once they have had the keys: their popup and pockets move from the first frame.
        const bool list = m_page == BattlePage::Party || m_page == BattlePage::Bag;
        if (!list) TrackMotion(snap, pressed);
        switch (m_page)
        {
        case BattlePage::Party:
        case BattlePage::Bag:
        case BattlePage::Question:
        case BattlePage::Target:
        case BattlePage::SwitchPrompt:
            out.capture = true;
            out.keys = (m_page == BattlePage::Bag ? BattleBagKeys : BattleMenuKeys) | modeKeys;
            if (!Busy() && !snap.actionRunning)
            {
                if (m_page == BattlePage::Party)
                    UpdateParty(snap, pressed);
                else if (m_page == BattlePage::Question)
                    UpdateQuestion(snap, pressed);
                else if (m_page == BattlePage::Target)
                    UpdateTarget(snap, pressed);
                else if (m_page == BattlePage::SwitchPrompt)
                    UpdateSwitchPrompt(snap, pressed);
            }
            if (m_page == BattlePage::Bag)
                UpdateBag(snap, pressed);
            Drive(snap, out);
            if (list) TrackMotion(snap, pressed);
            return out;
        case BattlePage::Command:
        case BattlePage::Moves:
            break;
        default:
            return out;
        }
        out.capture = true;
        // The move list is drawn (peeked) as soon as Fight is chosen, but the game's own list comes
        // up a moment later; a key pressed on the drawn list meanwhile was dropped, so a move took
        // two presses of A on a slower PC (tester, Windows beta.10). Then only the last key was kept and used on the row
        // the game's list opened on: Fight, Down, A within half a second used the first move, and an A alone another one
        // than the one drawn as chosen. Now the drawn list answers (EarlyKey) until the game's can.
        const bool ahead = m_page == BattlePage::Command && Peeking() && m_peek == BattlePage::Moves;
        out.keys = BattleMenuKeys | modeKeys | (m_page == BattlePage::Moves || ahead ? BattleKeys::L | BattleKeys::R : 0);
        if (ahead)
        {
            if (m_peekMoves != MovesDrawn(snap))
            {
                // Another Pokemon's moves than the ones drawn (doubles): no key so far was for these.
                DropEarlyKeys();
                m_peekMoves = MovesDrawn(snap);
                m_peekCursor = OpeningMove(snap);
            }
            else if (m_timing.shown && m_timing.shownAt != m_timing.clock)      // on the screen already (a press before the bar shows opens Fight)
                EarlyKey(snap, pressed, m_peekCursor);
        }
        else if (m_page == BattlePage::Moves)
        {
            if (m_unseen) pressed &= ~BattleKeys::A;
            m_unseen = false;
            // The game's list is up but its button is still on its way in: R waits for it here too.
            if ((pressed & BattleKeys::R) && m_queued == nullptr && !m_pending && snap.power == BattlePower::None
                && m_power == BattlePower::None && !m_zMode && !m_description && m_stable < PowerKeptFrames)
                m_early = true;
            if (m_early && m_queued == nullptr && !m_pending)
            {
                EarlyKey(snap, pressed, m_cursor);
                pressed = 0;
            }
        }

        if (m_page == BattlePage::Moves && m_zMode && !snap.actionRunning && !snap.zSlots
            && snap.power == BattlePower::Z && (m_zBackPending || m_queued == nullptr)) {
            m_zMode = false;
            m_zBackPending = false;
            m_power = BattlePower::None;
            m_powerSent = false;
            m_pending = false;
            m_note.clear();
        }
        // A move the game refuses (Torment, Disable, Taunt, Choice items, Assault Vest): it stays on
        // its move list and types the reason in its message window, which this menu covers. The
        // taps used to go on for 5 s and then said only "The game refused that move" (satoshimarius,
        // Totem Togedemaru's Skarmory knows Torment, beta.33). Stop at once and show its words.
        if (m_refused > 0 && (--m_refused == 0 || pressed != 0 || (snap.nowMs != 0 && snap.nowMs - m_refusedAt > BoxShowMs)))
            m_refused = 0;
        if (m_pending && m_page == BattlePage::Moves && m_turnSent)
        {
            m_refusing = !snap.promptText.empty() && (m_refusing > 0 || snap.promptText != m_sentText) ? m_refusing + 1 : 0;
            if (m_refusing > RefusedSettleFrames)
            {
                m_pending = false;
                m_refusing = 0;
                m_turnSent = false;
                m_refused = RefusedShowFrames;
                m_refusedAt = snap.nowMs;
                if (!UI::Record::HostActive())
                    m_note = snap.promptText;   // no HD message box there: the menu's own line
                if (snap.actionRunning)
                    out.action = "cancel";
                return out;
            }
        }
        // A Run the game refused (trapped) is known once its single tap has had its 90 frames.
        const bool runRefused = m_pendingRun && !snap.actionRunning && m_pendingFrames > 100;
        // A move's taps that ran out: the choice is the player's again at once.
        const bool gaveUp = m_page == BattlePage::Moves && m_turnSent && !snap.actionRunning && m_pendingFrames > 120;
        if (m_pending && (++m_pendingFrames > PendingFrames || runRefused || gaveUp))
        {
            // The action gave up (it logs why); let the player choose again.
            m_pending = false;
            m_peek = BattlePage::Hidden;
            DropEarlyKeys();
            // Still on the move list: the game refused the move (seen with
            // Disable; a Taunt or Encore would do the same). Elsewhere the
            // taps were lost.
            m_note = m_page == BattlePage::Moves ? std::string(TR("battle_note.refused", "The game refused that move, pick another", "Battle menu note. Max 48"))
                     : m_cursor == (u8)BattleCommand::Run ? std::string(TR("battle_note.no_escape", "You can't escape!", "Battle menu note. Max 48"))
                                                          : NoAnswer();
        }
        if (snap.actionRunning || m_pending)
            return out;
        // R turned the game's Mega / Ultra Burst off (below): no move goes until its tap is known to have run, as for the
        // tap that turned it on. A tap that never ran (no button at its first frame, the action refused) left the game's
        // toggle on: so is ours again, and the next move goes with it, as the game will use it.
        if (m_powerOff != BattlePower::None && m_page == BattlePage::Moves)
        {
            if (++m_powerWait < ListSettleFrames) return out;
            if (!snap.powerStepSucceeded)
            {
                m_power = m_powerOff;
                m_powerSent = true;
                m_powerStays = true;     // not the note below: that is for the tap turning it on
                m_note = NoAnswer();
            }
            m_powerOff = BattlePower::None;
        }
        // That R waits for the game: right after the refusal its message is still up (being typed, then shown), and a tap
        // meanwhile may be ignored while HD says off. It taps once the game's prompt is back (the one a move was sent from) or
        // the screen (its message and the signature) has stood still for StepSettleFrames. Nothing else goes meanwhile, so
        // no move goes with the toggle in doubt; R again keeps it on, as two presses would.
        if (m_page == BattlePage::Moves)
        {
            if (snap.promptText != m_promptSeen) { m_promptSeen = snap.promptText; m_promptStill = 0; }
            else if (m_promptStill < 0xFFFF) m_promptStill++;
        }
        const bool powerOffReady = snap.promptText == m_sentText || (m_promptStill >= StepSettleFrames && m_gameStable >= StepSettleFrames);
        if (m_powerOffHeld)
        {
            if (m_page != BattlePage::Moves || !m_powerSent || m_power == BattlePower::None || m_power == BattlePower::Z || m_zMode)
                m_powerOffHeld = false;
            else if (pressed & BattleKeys::R)
            {
                m_powerOffHeld = false;
                m_note.clear();
                return out;
            }
            else if (!powerOffReady)
                return out;
            else
            {
                m_powerOffHeld = false;
                pressed = BattleKeys::R;
            }
        }
        if (m_early && m_page == BattlePage::Moves && m_queued == nullptr)
        {
            // R on the list drawn ahead: Mega, Z-Power or Ultra Burst, once the game's button is seen.
            if (m_peekPower && snap.power == BattlePower::None && !(m_peekHeld & BattleKeys::B) && ++m_peekPowerWait <= PowerKeptFrames)
                return out;
            if (m_peekPower && snap.power != BattlePower::None)
                m_power = snap.power;
            else if (m_peekPower && (m_peekHeld & BattleKeys::A))
            {
                m_peekHeld = 0;     // the player wanted it with this move: not without
                m_note = NoAnswer();
            }
            pressed = m_peekHeld;
            DropEarlyKeys();
            m_early = false;
        }

        // The game's Z list, opened by hand on the bottom screen (without the host). With the
        // host drawing the Z list only opens through R (m_powerSent): the gold-bar probe gave a
        // false positive on a plain move list (soak 66: a Ghost move's row), which turned on Z
        // mode and refused the move.
        if (m_page == BattlePage::Moves && snap.zSlots && (m_powerSent || !UI::Record::HostActive())) {
            m_zMode = true;
            if (!m_powerSent) m_power = BattlePower::None; // also accept a manually opened Z list
        }
        if (m_page == BattlePage::Moves && !m_description && (pressed & BattleKeys::B) && m_zMode) {
            m_queued = nullptr;
            m_power = BattlePower::None;
            m_powerSent = false;
            m_zBackPending = true;
            m_pending = true;
            m_pendingFrames = 0;
            m_note.clear();
            out.action = "battle-z-back";
            return out;
        }
        if (m_page == BattlePage::Moves && m_powerSent && m_queued != nullptr && !m_powerStays)
        {
            if (++m_powerWait < ListSettleFrames) return out;
            if (!snap.powerStepSucceeded) {
                m_queued = nullptr;
                m_power = BattlePower::None;
                m_powerSent = false;
                m_zMode = snap.zSlots != 0;
                m_note = NoAnswer();
                return out;
            }
            if (m_power == BattlePower::Z) {
                if (!snap.zSlots) {
                    if (m_powerWait >= ZListNoticeFrames)
                        m_note = NoAnswer();
                    return out;
                }
                if (!(snap.zSlots & (1u << m_cursor))) {
                    m_queued = nullptr;
                    m_note = NoZMove();
                    return out;
                }
            }
            m_note.clear();
        }
        if (m_page == BattlePage::Moves && m_queued == nullptr && (!m_description || InfoCard()) && (pressed & BattleKeys::R))
        {
            if (m_zMode) m_note = TR("battle.power.z_back", "B Normal moves; base names", "Classic battle move list with Z-Power on: B goes back to the normal moves; the rows show the moves' own names. B is the button (keep it). Max 32");
            else if (m_powerSent && m_power != BattlePower::None && m_power != BattlePower::Z)
            {
                // The game has it on already: our tap went with a move it refused (Torment, Disable, Choice), and it stays
                // on its list with its toggle on (the next move isn't tapped again for it). Turned off here alone, the game
                // Mega Evolved anyway with HD saying off. Its toggle goes off with the tap that turned it on; with its button
                // not seen nothing is tapped and nothing changes, so HD still says what the game will do.
                if (snap.power != m_power)
                    m_note = NoAnswer();
                else if (!powerOffReady)
                    m_powerOffHeld = true;              // tapped once the game's message is done (above)
                else
                {
                    out.tap = "battle_moves.mega";      // Ultra Burst: Mega's spot
                    m_powerOff = m_power;
                    m_power = BattlePower::None;
                    m_powerSent = false;
                    m_powerStays = false;
                    m_powerWait = 0;
                    m_note.clear();
                }
            }
            else if (snap.power == BattlePower::None) {}   // R with no Z-Move or Mega to use: nothing, as in the game
            else {
                m_power = m_power == snap.power ? BattlePower::None : snap.power;
                m_note.clear();
            }
            return out;
        }
        if (m_page == BattlePage::Moves && m_queued == nullptr && (pressed & BattleKeys::L))
        {
            m_description = !m_description;
            return out;
        }
        if (m_description && (pressed & BattleKeys::B))
        {
            m_description = false;
            return out;
        }
        if (m_description)
            pressed &= ~BattleKeys::A; // reading cannot accidentally send a move
        if (m_queued == nullptr)
        {
            if (pressed & (BattleKeys::Up | BattleKeys::Down)
                || (m_layout == BattleLayout::Bar && (pressed & (BattleKeys::Left | BattleKeys::Right))))
                m_note.clear();
            if (m_page == BattlePage::Command && StyledBattle(snap) && snap.uiStyle == UiStyle::Honeycomb
                && (pressed & (BattleKeys::Up | BattleKeys::Down | BattleKeys::Left | BattleKeys::Right)))
            {
                // E: the hexes as they lie: POKeMON upper left of FIGHT, BAG lower left,
                // RUN right below it. It used D's map, where RUN is at the left and BAG below.
                enum : u8 { F = (u8)BattleCommand::Fight, B = (u8)BattleCommand::Bag, P = (u8)BattleCommand::Pokemon, R = (u8)BattleCommand::Run };
                const bool bag = BattleHasBag(snap.kind, snap.battleType);
                const int dir = (pressed & BattleKeys::Up) ? 0 : (pressed & BattleKeys::Down) ? 1 : (pressed & BattleKeys::Left) ? 2 : 3;
                static const u8 map[4][4] =   // [from][up, down, left, right]
                {
                    /* Fight   */ { P, R, B, F },
                    /* Bag     */ { P, R, B, F },
                    /* Pokemon */ { P, B, P, F },
                    /* Run     */ { F, R, B, R },
                };
                static const u8 noBag[4][4] = { { P, R, P, F }, { P, R, P, F }, { P, R, P, F }, { F, R, P, R } };
                m_cursor = (bag ? map : noBag)[m_cursor & 3][dir];
            }
            else if (m_page == BattlePage::Command && StyledBattle(snap)
                && (pressed & (BattleKeys::Up | BattleKeys::Down | BattleKeys::Left | BattleKeys::Right)))
            {
                // D/E: POKeMON above FIGHT, BAG below it, RUN at its lower left (BUILD-SPEC
                // section 1 "Commands"): Up / Down walk that column, Left goes to RUN, Right back to FIGHT.
                static const u8 column[3] = { (u8)BattleCommand::Pokemon, (u8)BattleCommand::Fight, (u8)BattleCommand::Bag };
                const int at = m_cursor == (u8)BattleCommand::Pokemon ? 0 : m_cursor == (u8)BattleCommand::Bag ? 2 : 1;
                u8 next = m_cursor;
                if (pressed & BattleKeys::Left) next = (u8)BattleCommand::Run;
                else if (pressed & BattleKeys::Right) next = (u8)BattleCommand::Fight;
                else if (m_cursor == (u8)BattleCommand::Run) next = (pressed & BattleKeys::Up) ? (u8)BattleCommand::Fight : m_cursor;
                else next = column[std::max(0, std::min(2, at + ((pressed & BattleKeys::Up) ? -1 : 1)))];
                if (BattleHasBag(snap.kind, snap.battleType) || next != (u8)BattleCommand::Bag)
                    m_cursor = next;
            }
            else if (m_page == BattlePage::Command && m_layout == BattleLayout::Bar && UI::Record::HostActive()
                && (pressed & (BattleKeys::Up | BattleKeys::Down | BattleKeys::Left | BattleKeys::Right)))
            {
                // Stars Deluxe: the commands as a 2 x 2 block (Fight Bag / Pokemon Run): the
                // d-pad moves by position.
                // A diamond (BattleMenuDraw.cpp): up Fight, right Bag, down Run, left Pokemon.
                const u8 next = (pressed & BattleKeys::Up) ? (u8)BattleCommand::Fight
                              : (pressed & BattleKeys::Right) ? (u8)BattleCommand::Bag
                              : (pressed & BattleKeys::Down) ? (u8)BattleCommand::Run : (u8)BattleCommand::Pokemon;
                if (next < (u8)BattleCommand::Count && (BattleHasBag(snap.kind, snap.battleType) || next != (u8)BattleCommand::Bag))
                    m_cursor = next;
            }
            else if (m_page == BattlePage::Command)
            {
                const u8 count = (u8)BattleCommand::Count;
                if (pressed & BattleKeys::Up
                    || (m_layout == BattleLayout::Bar && (pressed & BattleKeys::Left)))
                {
                    m_cursor = StepCursor(m_cursor, count, -1);
                    if (!BattleHasBag(snap.kind, snap.battleType) && m_cursor == (u8)BattleCommand::Bag)
                        m_cursor = StepCursor(m_cursor, count, -1);
                }
                else if (pressed & BattleKeys::Down
                         || (m_layout == BattleLayout::Bar && (pressed & BattleKeys::Right)))
                {
                    m_cursor = StepCursor(m_cursor, count, 1);
                    if (!BattleHasBag(snap.kind, snap.battleType) && m_cursor == (u8)BattleCommand::Bag)
                        m_cursor = StepCursor(m_cursor, count, 1);
                }
                else if ((pressed & BattleKeys::B) && snap.choosing == 1)
                    m_queued = CommandBack;
                else if (pressed & BattleKeys::A)
                {
                    if (m_cursor == (u8)BattleCommand::Run && snap.choosing == 1)
                        m_queued = CommandBack;
                    else if (m_cursor == (u8)BattleCommand::Run && !RunAllowed(snap.kind))
                        m_note = CantRun();
                    else if (m_cursor == (u8)BattleCommand::Bag && !BattleHasBag(snap.kind, snap.battleType))
                        m_note = snap.kind == BattleKind::Royal ? TR("battle_bag.no_royal", "No Bag in a Battle Royal", "Battle menu note when Bag is chosen. Max 48")
                                                                 : TR("battle_bag.no_items", "No items in this battle", "Battle menu note when Bag is chosen. Max 48");
                    else
                    {
                        m_queued = CommandActions[m_cursor];
                        if (m_cursor == (u8)BattleCommand::Fight && snap.moveCount > 0)
                        {
                            m_peek = BattlePage::Moves;
                            m_peekCursor = OpeningMove(snap);
                            m_peekMoves = MovesDrawn(snap);
                            DropEarlyKeys();  // only keys pressed after this Fight press are kept
                        }
                        else if (m_cursor == (u8)BattleCommand::Bag && m_bagCached && UI::Record::HostActive())
                        {
                            m_peek = BattlePage::Bag;
                            m_bagCursor = 0;
                            m_bagTop = 0;
                            m_wantPocket = -1;
                        }
                        else if (m_cursor == (u8)BattleCommand::Pokemon && snap.partyCount > 0 && UI::Record::HostActive())
                        {
                            // As the game's list will open: on the first Pokémon that could come in.
                            m_peek = BattlePage::Party;
                            m_forced = false;
                            m_popup = false;
                            m_summary = false;
                            m_peekCursor = FirstInReserve(snap);
                        }
                    }
                }
            }
            else
            {
                if (pressed & DirectionKeys)
                    m_cursor = MoveStep(snap, m_cursor, pressed);
                else if (pressed & BattleKeys::B)
                    m_queued = MoveBack;
                else if ((pressed & BattleKeys::A) && m_cursor < snap.moveCount)
                {
                    // A move without PP isn't sent while another has some;
                    // with none left the game uses Struggle whichever is tapped.
                    bool anyPp = false;
                    for (u8 i = 0; i < snap.moveCount; i++)
                        anyPp = anyPp || snap.moves[i].pp > 0;
                    const MoveRow &row = snap.moves[m_cursor];
                    if (m_zMode && !(snap.zSlots & (1u << m_cursor)))
                        m_note = snap.zSlots ? NoZMove() : NoAnswer();
                    else if (row.pp == 0 && anyPp)
                        m_note = Lang::Fill(TR("battle_note.no_pp", "{move} has no PP left", "Battle menu note. Max 32"), { { "move", row.name.empty() ? std::string("?") : row.name } });
                    else {
                        // Who it hits is in the move table; the short list of spread moves is for a move the table hasn't.
                        m_spread = row.target != TargetUnknown ? SpreadTarget(row.target) : row.spread;
                        m_moveTarget = row.target;
                        // As a Z-Move it has one target whatever the move has (Earthquake: Tectonic Rage), but for
                        // Clangorous Soulblaze (all foes) and Extreme Evoboost (itself). A status move keeps its own.
                        if ((m_zMode || m_power == BattlePower::Z) && (row.category == 1 || row.category == 2))
                        {
                            const u16 z = ZMoveFor(snap.choosing < snap.partyCount ? snap.party[snap.choosing].itemId : 0, row.move, row.type, row.category);
                            m_spread = z == 728;
                            m_moveTarget = z == 728 ? (u8)TargetAllFoes : z == 702 ? (u8)TargetSelf : (u8)TargetAdjacent;
                        }
                        m_queued = MoveActions[m_cursor];
                        m_lastMove = m_cursor;
                        m_moveType = row.type;
                        m_moveId = m_zMode || m_power == BattlePower::Z ? (u16)0 : row.move;
                        m_chosenMoves = MovesDrawn(snap);
                        m_lastUsed[snap.choosing & 1] = LastUsed{ m_chosenMoves, m_cursor };
                    }
                }
            }
        }

        const u32 test = s_settleTest[m_page == BattlePage::Command ? 0 : 1];
        const u32 settle = test != 0 ? test : m_page == BattlePage::Command ? CommandSettleFrames : MovesSettleFrames;
        if (m_queued != nullptr && !m_timing.pressed)
        {
            m_timing.pressed = true;
            m_timing.pressAt = m_timing.clock;
        }
        // fast_input sends on the game menu's arrival (its ready byte; the
        // still frames as the fallback) instead of always waiting the still frames.
        if (m_queued != nullptr && (m_fast ? m_arrival.ready : m_stable >= settle))
        {
            // The rows changed under a choice that was still waiting: it was not for these.
            if (m_page == BattlePage::Moves && m_queued != MoveBack && m_chosenMoves != MovesDrawn(snap))
            {
                m_queued = nullptr;
                m_power = BattlePower::None;
                return out;
            }
            if (m_page == BattlePage::Moves && m_queued != MoveBack && m_power != BattlePower::None && !m_powerSent)
            {
                // Kept over a gap in the game's menus: its button comes back a little after the list.
                if (m_powerKept && snap.power == BattlePower::None && ++m_powerWait <= PowerKeptFrames)
                    return out;
                m_powerKept = false;
                if (snap.power != m_power) {
                    m_queued = nullptr;
                    m_power = BattlePower::None;
                    m_note = NoAnswer();
                    return out;
                }
                out.tap = m_power == BattlePower::Z ? "battle_moves.z_power" : "battle_moves.mega";   // Ultra Burst: Mega's spot
                m_powerSent = true;
                m_powerStays = false;
                if (m_power == BattlePower::Z) m_zMode = true;
                m_powerWait = 0;
                return out;
            }
            if (m_page == BattlePage::Moves && m_zMode && m_queued != MoveBack) {
                if (!(snap.zSlots & (1u << m_cursor))) {
                    m_queued = nullptr;
                    m_note = NoZMove();
                    return out;
                }
                static const char *const zActions[] = {"battle-z-move1", "battle-z-move2", "battle-z-move3", "battle-z-move4"};
                m_queued = zActions[m_cursor];
            }
            out.action = m_queued;
            if (m_queued == CommandBack)
            {
                // The game stays on its command menu (now the first Pokemon's): nothing to
                // wait for, the snapshot's chooser follows. It takes the first one's item back.
                m_queued = nullptr;
                m_usedItem = 0;
                m_turnSent = false;      // the first one's choice is taken back
                return out;
            }
            if (m_page == BattlePage::Moves)
            {
                m_moveSent = m_queued != MoveBack;
                if (m_moveSent) m_sentBy = m_asked;     // not at the second one's Fight: m_moveSent is still the first one's
            }
            if (m_moveSent)
                m_turnSent = true;
            if (m_queued == CommandActions[(int)BattleCommand::Pokemon])
                m_sentPokemon = true;
            if (m_page == BattlePage::Command && m_queued == CommandActions[(int)BattleCommand::Run] && !RunAllowed(snap.kind)) {
                out.action = nullptr;
                m_note = CantRun();
                m_queued = nullptr;
                return out;
            }
            m_pendingRun = m_page == BattlePage::Command && m_queued == CommandActions[(int)BattleCommand::Run];
            m_queued = nullptr;
            m_pending = true;
            m_pendingFrames = 0;
            m_sentText = snap.promptText;
            m_refusing = 0;
            m_refused = 0;
            if (m_fastLog.size() < 16)
                m_fastLog.push_back(m_timing.Line(m_page == BattlePage::Command ? "command" : "moves", m_timing.clock, m_arrival.by, m_fast));
            m_timing.pressed = false;
        }
        return out;
    }

    bool BattleMenu::Visible(void) const
    {
        // Before the first command menu only the intro's objects come up.
        if (Prompt())
            return m_seenCommand && (m_forfeit || m_stable >= PromptShowFrames);
        // fast_input: after a choice went, the bar waits for the game's next
        // input-ready command menu (its byte), or without the byte for ReshowFrames in a row.
        if (m_fast && m_page == BattlePage::Command && m_awaitReady)
            return m_arrival.ready || (!m_cmdByteKnown && m_stable >= FastInput::ReshowFrames);
        return m_page != BattlePage::Hidden
               && (m_page != BattlePage::Command || m_stable >= (m_turnSent && !m_nextAsked ? ShowFrames : QuickShowFrames));
    }

    bool BattleMenu::Prompt(void) const
    {
        return m_page == BattlePage::Game && (m_menu == GameMenu::Other || m_menu == GameMenu::Question) && !m_fromGame
               && !m_afterCatch;
    }

    std::string BattleMenu::Status(const BattleSnapshot &snap) const
    {
        static const char *const pages[] = { "hidden", "command", "moves", "game", "party", "bag", "question", "target", "switch" };
        std::string out = std::string("battle-ui: page ") + pages[(int)m_page];
        if (m_page == BattlePage::Command)
            out += Format(", cursor %u of %u (", m_cursor, (unsigned)BattleCommand::Count)
                   + CommandLabel((BattleCommand)m_cursor) + ")";
        else if (m_page == BattlePage::Moves && m_cursor < snap.moveCount)
        {
            const MoveRow &row = snap.moves[m_cursor];
            out += Format(", cursor %u of %u (", m_cursor, snap.moveCount) + row.name + ", " + TypeName(row.type);
            const char *effect = EffectLabel(row.effect);
            out += std::string(effect[0] ? ", " : "") + effect + Format(", PP %u/%u)", row.pp, row.maxPp);
        }
        else if (m_page == BattlePage::Party)
        {
            out += Format(", cursor %u of %u", m_cursor, snap.partyCount);
            if (m_cursor < snap.partyCount)
            {
                const BattlePartyMon &mon = snap.party[m_cursor];
                out += " (" + mon.name + Format(" Lv%u %u/", mon.level, mon.hp) + Format("%u)", mon.maxHp);
            }
            if (m_forced)
                out += ", forced";
            if (m_popup)
                out += m_popupCursor == 0 ? ", menu Switch" : m_popupCursor == 1 && PopupEntries() == 3 ? ", menu Summary" : ", menu Cancel";
            if (SummaryOpen())
                out += ", summary";
        }
        else if (m_page == BattlePage::Bag)
        {
            out += std::string(", ") + BattlePocketName(snap.bagPocket);
            if (snap.bagPick)
                out += Format(", pick %u of %u", m_pickCursor, snap.partyCount)
                       + (m_pickCursor < snap.partyCount
                          ? " (" + snap.party[m_pickCursor].name
                            + Format(" %u/%u)", snap.party[m_pickCursor].hp, snap.party[m_pickCursor].maxHp)
                          : std::string());
            else
            {
                out += Format(", cursor %u of %u", m_bagCursor, snap.bagItemCount);
                if (m_bagCursor < snap.bagItemCount)
                    out += " (" + snap.bagItems[m_bagCursor].name + Format(" x%u)", snap.bagItems[m_bagCursor].count);
            }
            if (snap.bagItemPage)
                out += ", item page";
            if (snap.bagNoRoom)
                out += ", no room for a catch";
        }
        else if (m_page == BattlePage::Question)
            out += Format(", cursor %u (", m_cursor) + (m_cursor == 0 ? "Use next Pok\xC3\xA9mon)" : "Run)");
        else if (m_page == BattlePage::Target)
            out += Format(", cursor %u (", m_cursor) + TargetLabel(m_cursor) + Format("), vt %08X", snap.otherVtable);
        else if (m_page == BattlePage::SwitchPrompt)
            // The message ID is what the device probe needs (QuestionSwitchPokemon).
            out += Format(", cursor %u (", m_cursor) + (m_cursor == 0 ? "Switch)" : "Keep Battling)")
                   + Format(", message 0x%X", snap.question) + ", style " + UiStyleName(snap.uiStyle);
        else if (m_page == BattlePage::Game)
        {
            static const char *const menus[] = { "none", "command", "moves", "pokemon", "bag", "other",
                                                 "pokemon page", "question", "target" };
            out += snap.afterCatch ? std::string(", after catch") : std::string(", game ") + menus[(int)snap.menu];
            if (Prompt())
                out += Format(", prompt, vt %08X", snap.otherVtable) + (snap.menu == GameMenu::Question
                                                                         ? Format(", message 0x%X", snap.question)
                                                                         : std::string());
        }
        if (m_pending)
            out += ", sent";
        if (Busy())
            out += ", busy" + (m_busyText.empty() ? std::string() : ": " + m_busyText);
        if (!m_note.empty())
            out += ", note: " + m_note;
        return out;
    }
    // --- D/E motion clock and taps ---

    bool BattleRunAllowed(BattleKind kind) { return RunAllowed(kind); }

    // An app from before the slices (0.1.0-beta.39 and older) gets the Classic battle: without the slices the plates have no
    // gender sign, shiny star or caught mark, and the moves no type, category or Mega / Z button.
    bool StyledBattle(const BattleSnapshot &snap)
    {
        return snap.uiStyle != UiStyle::Current && UI::Record::HostDrawsSlices();
    }

    // The cursor the page shows: the Bag has two of its own (the Current dock doesn't use this clock).
    u8 BattleMenu::TrackedCursor(const BattleSnapshot &snap) const
    {
        if (ViewPage() != BattlePage::Bag || !PanelPage()) return Cursor();
        return snap.bagPick && !Peeking() ? m_pickCursor : m_bagCursor;
    }

    bool BattleMenu::InfoCard(void) const
    {
        return ViewPage() == BattlePage::Moves && StyledPage() && UI::Record::HostDrawsSlices() && (m_description || m_trackInfo || m_infoLeaving);
    }

    MoveInfoClock BattleMenu::InfoClock(const BattleSnapshot &snap) const
    {
        MoveInfoClock c;
        c.reduced = snap.reducedMotion;
        c.closed = m_description ? -1.f : 100.f;
        if (snap.nowMs == 0 || snap.motionOff) return c;
        const auto since = [&](u32 t) { return t == 0 ? 100.f : (float)(s32)(snap.nowMs - t) / 1000.f; };
        // A key of this frame is tracked with the next one: what it changed has just begun.
        c.shown = m_description && !m_trackInfo ? 0.f : since(m_motion.info);
        if (!m_description) c.closed = m_trackInfo ? 0.f : since(m_motion.infoEnd);
        const bool moved = TrackedCursor(snap) != m_trackCursor;
        c.cursor = Pressed(moved ? 0.f : since(m_motion.cursor));
        c.from = moved ? m_trackCursor : m_motion.from;
        return c;
    }

    void BattleMenu::TrackMotion(const BattleSnapshot &snap, u32 pressed)
    {
        const u32 now = snap.nowMs;
        const BattlePage page = ViewPage();
        const u8 pocket = Peeking() ? m_bagCachePocket : snap.bagPocket;
        m_style = snap.uiStyle;
        m_royal = snap.kind == BattleKind::Royal;
        m_words = !snap.promptText.empty();
        const bool powerOn = m_zMode || m_power != BattlePower::None;
        if (powerOn != m_powerWas) m_motion.power = now;
        m_powerWas = powerOn;
        // A note in the message box goes after a few seconds ("Can't run from a trainer" stayed up).
        if (m_note != m_noteSeen || (m_note.empty() && m_noteOld) || (pressed & BattleKeys::A))
        {
            m_noteSeen = m_note;
            m_noteAt = now;
            m_noteOld = false;
        }
        else if (!m_note.empty() && now != 0 && now - m_noteAt > BoxShowMs)
            m_noteOld = true;
        if (page != m_trackPage)
        {
            // FIGHT's press carries into the move page (its plates come in 0.29 s after it).
            const bool keepFight = page == BattlePage::Moves && m_motion.fight;
            m_motion.shown = now;
            m_motion.cursor = now;
            m_motion.from = -1;
            m_motion.pressed = false;
            if (!keepFight) m_motion.fight = false;
            m_motion.pocket = m_motion.pick = m_motion.popup = m_motion.info = m_motion.infoEnd = 0;
            m_trackInfo = false;
            m_trackSummary = false;
            m_trackPage = page;
            m_trackCursor = TrackedCursor(snap);
        }
        else if (page == BattlePage::Bag && (pocket != m_trackPocket || snap.bagPick != m_trackPick))
        {
            // Another list: its cursor doesn't come from a row of the last one.
            if (snap.bagPick != m_trackPick) m_motion.pick = now;
            else
            {
                m_motion.pocket = now;
                m_motion.dir = pocket == (m_trackPocket + 1) % BattlePocketCount ? 1 : -1;
            }
            m_motion.from = -1;
            m_trackCursor = TrackedCursor(snap);
        }
        else if (TrackedCursor(snap) != m_trackCursor)
        {
            m_motion.from = m_trackCursor;
            m_motion.cursor = now;
            m_trackCursor = TrackedCursor(snap);
        }
        // The helper for a question only shows once it has stayed (Visible): it comes in then.
        if (page == BattlePage::Game && !Visible()) m_motion.shown = now;
        const bool info = m_description && page == BattlePage::Moves;
        if (info && !m_trackInfo)
        {
            m_motion.info = now;
            m_motion.from = -1;
        }
        if (!info && m_trackInfo) m_motion.infoEnd = page == BattlePage::Moves ? now : 0;
        m_trackInfo = info;
        m_infoLeaving = !info && page == BattlePage::Moves && m_motion.infoEnd != 0 && !snap.motionOff && now - m_motion.infoEnd < 260;
        m_trackPocket = pocket;
        m_trackPick = snap.bagPick;
        if (page == BattlePage::Party && m_summary != m_trackSummary)
        {
            // In from the right, and the list again from the left.
            m_motion.pocket = now;
            m_motion.dir = m_summary ? 1 : -1;
            m_motion.from = -1;
        }
        m_trackSummary = m_summary;
        if (m_popup && !m_trackPopup) m_motion.popup = now;
        m_trackPopup = m_popup;
        // "Use next Pokemon?" asks again when the game didn't answer.
        if (page == BattlePage::Question && m_motion.pressed && !Busy() && now - m_motion.press > 300) m_motion.pressed = false;
        // The page went out with the press, but the choice didn't go (no PP, Run from a trainer) or
        // the game refused it: bring it back. The D/E move list stayed invisible until B.
        if (m_motion.pressed && (page == BattlePage::Command || page == BattlePage::Moves) && !Busy() && !m_pending
            && m_queued == nullptr && !Peeking() && !snap.actionRunning)
        {
            if (now - m_motion.press > 100)
                m_motion.shown = m_motion.cursor = now;
            m_motion.from = -1;
            m_motion.pressed = m_motion.fight = false;
        }
        // A press while the last action still runs is dropped (Update), and the second Pokemon's
        // "Back" (where Run is) stays on this page: neither sends the page out.
        if (Busy() || m_pending || m_motion.pressed || Peeking() || snap.actionRunning || (m_early && page == BattlePage::Moves)
            || (page == BattlePage::Command && snap.choosing == 1 && Cursor() == (u8)BattleCommand::Run))
            return;
        const bool a = (pressed & BattleKeys::A) != 0, b = (pressed & BattleKeys::B) != 0;
        if ((page == BattlePage::SwitchPrompt && (a || b)) || ((page == BattlePage::Target || page == BattlePage::Question) && a)
            || (page == BattlePage::Moves && a && !m_description && Cursor() < snap.moveCount)
            || (page == BattlePage::Command && a))
        {
            m_motion.pressed = true;
            m_motion.press = now;
            if (page == BattlePage::Command && Cursor() == (u8)BattleCommand::Fight)
            {
                m_motion.fight = true;
                m_motion.fightPress = now;
            }
        }
    }

    bool BattleMenu::Styled(void) const
    {
        return m_style != UiStyle::Current && UI::Record::HostDrawsSlices();
    }

    bool BattleMenu::StyledPage(void) const
    {
        if (!Styled()) return false;
        switch (ViewPage())
        {
        case BattlePage::Command: return true;
        case BattlePage::Moves:   return !m_description || UI::Record::HostDrawsSlices();
        case BattlePage::Target:  return true;
        case BattlePage::Question:
        case BattlePage::Game:
        case BattlePage::Party:
        case BattlePage::Bag:     return UI::Record::HostDrawsSlices();
        default:                  return false;
        }
    }

    float BattleMenu::Lift(void) const
    {
        return m_royal && ViewPage() == BattlePage::Moves && StyledPage() ? Hud::RoyalLift(SwitchPromptLook(m_style)) : 0.f;
    }

    bool BattleMenu::PanelPage(void) const
    {
        return (ViewPage() == BattlePage::Party || ViewPage() == BattlePage::Bag) && StyledPage();
    }

    BattlePanelView BattleMenu::PanelView(const BattleSnapshot &snap) const
    {
        BattlePanelView v;
        const bool bag = ViewPage() == BattlePage::Bag;
        v.kind = !bag ? BattlePanelView::Party : snap.bagPick ? BattlePanelView::Pick : BattlePanelView::Bag;
        v.honey = m_style == UiStyle::Honeycomb;
        v.scale = m_panelScale;
        v.snap = &snap;
        v.cursor = v.kind == BattlePanelView::Party ? Cursor() : v.kind == BattlePanelView::Pick ? m_pickCursor : m_bagCursor;
        v.top = m_bagTop;
        v.lastItem = m_lastItem;
        v.popup = !bag && m_popup ? m_popupCursor : -1;
        v.summary = !bag && m_summary;
        v.forced = m_forced;
        if (Peeking()) return v;
        v.wantPocket = m_wantPocket;
        v.busy = Busy();
        v.note = m_note;
        v.busyText = m_busyText;
        return v;
    }

    BattlePanelClock BattleMenu::PanelClock(const BattleSnapshot &snap) const
    {
        BattlePanelClock c;
        c.reduced = snap.reducedMotion;
        c.still = snap.nowMs == 0 || snap.motionOff;      // at rest
        if (c.still) return c;
        const auto since = [&](u32 t) { return t == 0 ? 100.f : (float)(s32)(snap.nowMs - t) / 1000.f; };
        c.shown = m_trackPage == ViewPage() ? since(m_motion.shown) : 0.f;    // drawn ahead of the game's: tracked next frame
        c.cursor = Pressed(since(m_motion.cursor));
        c.from = m_motion.from;
        c.pocket = since(m_motion.pocket);
        c.dir = m_motion.dir;
        c.pick = since(m_motion.pick);
        c.popup = since(m_motion.popup);
        return c;
    }

    u32 BattleMenu::TapStyled(s32 x, s32 y, const BattleSnapshot &snap)
    {
        // Nor while a press is still on its way to the game: the second tap of a double tap would be
        // the first one on the next page.
        if (!StyledBattle(snap) || !StyledPage() || Busy() || Peeking() || m_pending || m_queued != nullptr) return 0;
        if (m_page == BattlePage::Command)
        {
            const int i = Hud::CommandAt(x, y, SwitchPromptLook(m_style));
            if (i < 0) return 0;
            if (i == (int)BattleCommand::Bag && !BattleHasBag(snap.kind, snap.battleType)) return 0;
            m_cursor = (u8)i;
            return BattleKeys::A;
        }
        if (m_page == BattlePage::Moves)
        {
            if ((snap.power != BattlePower::None || m_power != BattlePower::None || m_zMode)
                && Hud::PowerAt(x, y, SwitchPromptLook(m_style)))
                return BattleKeys::R;
            const int i = Hud::MoveAt(x, y, snap.moveCount, SwitchPromptLook(m_style));
            if (i < 0) return 0;
            m_cursor = (u8)i;
            return m_description ? 0 : BattleKeys::A;     // while reading: its card, not the move
        }
        if (m_page == BattlePage::Question)
        {
            const int i = Hud::SwitchPlateAt(x, y, SwitchPromptLook(m_style));
            if (i < 0) return 0;
            m_cursor = (u8)i;
            return BattleKeys::A;
        }
        return 0;
    }
}
}
