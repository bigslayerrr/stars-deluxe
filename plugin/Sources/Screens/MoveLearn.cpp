#include "SceneStack.hpp"
#include "Screens/MoveLearn.hpp"
#include "UI/Record.hpp"
#include "Cursor.hpp"
#include "Panel.hpp"

#include <3ds.h>

#include "ActionQueue.hpp"
#include "Actions.hpp"
#include "Battle.hpp"
#include "Buttons.hpp"
#include "MoveData.hpp"
#include "Party.hpp"
#include "BoxData.hpp"
#include "Scene.hpp"
#include "Settings.hpp"
#include "Screens/MoveLearnMenu.hpp"
#include "Screens/PromptTaps.hpp"
#include "Screens/SubScreens.hpp"
#include "UI/Assets.hpp"
#include "UI/Device.hpp"
#include "UI/IconService.hpp"
#include "SpeciesData.hpp"
#include "UI/Layer.hpp"
#include "UI/Theme.hpp"
#include "UI/ScreenBuffer.hpp"
#include "Widescreen.hpp"

#include <algorithm>
#include <map>

namespace OneScreen
{
    using namespace CTRPluginFramework;

    // Found and checked as described in docs/MOVE-LEARN.md (USUM v1.2).
    // The question: a two-entry list object of the Battle CRO on top of the
    // scene stack; the message it answers sits in the battle view's message
    // work (view +0x230 -> +0x100: u32 ?, u16 message, u16 ?, u32 args...).
    static const u32 VtAsk = 0x10B3B0;          // Battle CRO
    static const u32 AskCount = 0xB0;           // u32, 2
    static const u32 ViewMessage = 0x230, MessageParam = 0x100;
    static const u16 MessageForget = 0x2F;      // "Should an old move be forgotten and replaced with X?"
    // The forget screen: WazaOshie CRO object, somewhere on the stack.
    static const u32 VtWaza = 0x76D0;           // WazaOshie CRO
    static const u32 WazaParam = 0xB0;          // -> u8 party index +1, u16 new move +8
    static const u32 WazaPage = 0xB5;           // u8 1 while a move's page (Forget / Give up) is up
    static const u32 ParamPokeId = 0x01, ParamMove = 0x08;
    // +4: a PokemonParam of the learning Pokémon (a copy after an evolution). The byte at +1 is
    // its party slot only when the
    // Bag (TM, Rare Candy) opened the screen; after an evolution it read 0 and the page showed
    // the first party member's moves (Manaphy's while Kakuna learned Harden).
    static const u32 ParamMon = 0x04, ParamCopyIndex = 0x02;
    // Battler record: the party index it came from.
    static const u32 MonPokeId = 0x19;
    static const u32 SceneView = 0x94, ManagerSlots = SceneStackSlots;
    static const u16 MoveCount = 729;

    static u8 Read8(u32 address)
    {
        u8 v = 0;
        Process::Read8(address, v);
        return v;
    }

    static u16 Read16(u32 address)
    {
        u16 v = 0;
        Process::Read16(address, v);
        return v;
    }

    static u32 Read32(u32 address)
    {
        u32 v = 0;
        if (address != 0)
            Process::Read32(address, v);
        return v;
    }

    struct LearnRead
    {
        Screens::LearnStage stage = Screens::LearnStage::None;
        u8 pokeId = 0xFF;
        u32 monParam = 0;   // WazaOshie param +4: a party copy (after an evolution), 0 if not read
        u8 copyIndex = 0xFF;  // param +2: the learner's index in that copy
        u16 newMove = 0;
        // Stars Deluxe: outside battle (a TM or a Rare Candy from the Bag) the forget screen is
        // a scene of its own (WazaOshie) and pokeId is the field party slot.
        bool field = false;
    };

    // What of the move learning the bottom screen shows, from the scene
    // stack; cheap enough for every frame.
    static LearnRead ReadLearn(u32 sceneManager)
    {
        LearnRead out;
        const u32 manager = Read32(sceneManager);
        const u32 scene = Read32(manager);
        const u32 battle = scene ? CroModuleOf(Read32(scene)) : 0;
        const std::string sceneName = battle ? CroModuleName(battle) : std::string();
        const bool field = sceneName == "WazaOshie";
        if (!field && sceneName != "Battle")
            return out;
        u32 top = 0, waza = 0;
        for (u32 i = 0; i < ManagerSlots; i++)
        {
            const u32 object = Read32(manager + i * 4);
            if (object == 0)
                break;
            top = object;
            const u32 vtable = Read32(object);
            const u32 module = CroModuleOf(vtable);
            if (module != 0 && (field || module != battle) && vtable == module + VtWaza
                && CroModuleName(module) == "WazaOshie")
                waza = object;
        }
        if (waza != 0)
        {
            const u32 param = Read32(waza + WazaParam);
            const u16 move = param ? Read16(param + ParamMove) : 0;
            if (move == 0 || move >= MoveCount)
                return out;
            out.stage = Read8(waza + WazaPage) == 1 ? Screens::LearnStage::Confirm : Screens::LearnStage::List;
            out.pokeId = Read8(param + ParamPokeId);
            out.monParam = Read32(param + ParamMon);
            out.copyIndex = Read8(param + ParamCopyIndex);
            out.newMove = move;
            out.field = field;
            return out;
        }
        if (field)
            return out;             // the field has no Ask stage (the Bag or evolution asked)
        if (top == 0 || Read32(top) != battle + VtAsk || Read32(top + AskCount) != 2)
            return out;
        const u32 message = Read32(Read32(scene + SceneView) + ViewMessage);
        if (message == 0 || !Process::CheckAddress(message + MessageParam, MEMPERM_READ)
            || Read16(message + MessageParam + 4) != MessageForget)
            return out;
        const u32 pokeId = Read32(message + MessageParam + 8), move = Read32(message + MessageParam + 12);
        if (pokeId >= 6 || move == 0 || move >= MoveCount)
            return out;
        out.stage = Screens::LearnStage::Ask;
        out.pokeId = (u8)pokeId;
        out.newMove = (u16)move;
        return out;
    }

    u32 MoveLearnWorldFlags(u32 sceneManager)
    {
        switch (ReadLearn(sceneManager).stage)
        {
        case Screens::LearnStage::Ask:     return WorldLearnAsk;
        case Screens::LearnStage::List:    return WorldLearnList;
        case Screens::LearnStage::Confirm: return WorldLearnConfirm;
        default:                           return 0;
        }
    }

    // --- Move data from the game's RomFS (read once) ---

    static std::vector<MoveInfo> s_moveData;
    static bool s_moveDataTried = false;

    static void LoadMoveData(std::vector<std::string> &log)
    {
        if (s_moveDataTried)
            return;
        s_moveDataTried = true;
        static const u32 lowPath[3] = { 0, 0, 0 };
        const FS_Path archive = { PATH_EMPTY, 1, "" };
        const FS_Path file = { PATH_BINARY, sizeof(lowPath), lowPath };
        Handle handle = 0;
        const Result res = FSUSER_OpenFileDirectly(&handle, ARCHIVE_ROMFS, archive, file, FS_OPEN_READ, 0);
        if (R_FAILED(res))
        {
            log.push_back(Utils::Format("move-learn: move data: can't open the RomFS (0x%08lX)", (u32)res));
            return;
        }
        const RomfsRead read = [handle](uint64_t offset, void *dst, u32 size) {
            u32 got = 0;
            return R_SUCCEEDED(FSFILE_Read(handle, &got, offset, dst, size)) && got == size;
        };
        std::string error;
        const bool ok = ReadMoveData(read, s_moveData, error);
        FSFILE_Close(handle);
        if (!ok)
        {
            s_moveData.clear();
            log.push_back("move-learn: " + error);
        }
        else
            log.push_back(Utils::Format("move-learn: move data: %u moves from %s", s_moveData.size(), MoveDataGarc));
    }

    // --- Who learns, from the learnsets (beta.29 tester report) ---
    // In battle the game's question and forget screen named the Pokémon on the field (or the one
    // before it) while another one learned the move through the EXP Share (Mudbray learning Double
    // Kick showed Pinsir). The one whose level-up moves teach the new move at its level now is
    // the learner (PickLearner); -1 when no one's do, and then the game's own pointers stand.
    // LearnerUnclear when more than one learns it now (two of a kind levelling up together): the pointers may name either, or a third,
    // and the row picked on one's moves is the row forgotten on the other's. Then our page stays away and the game asks itself.
    static bool s_unclear = false;
    static std::map<u32, std::vector<LevelMove>> s_learnsets;     // species | form << 16, as they are in the game's file

    static std::vector<LevelMove> Taught(u16 species, u8 form, std::vector<LevelMove> moves)
    {
        (void)species; (void)form;
        return moves;
    }

    static int PickFromLearnsets(u32 sceneManager, u16 move, std::vector<std::string> &log)
    {
        const BattleState state = ReadBattle(sceneManager);
        if (!state.valid || move == 0) return -1;
        Handle handle = 0;
        bool opened = false, failed = false;
        std::vector<LearnCandidate> party;
        std::string line;
        for (u32 slot = 0; slot < 6 && slot < state.partyCount[0]; slot++)
        {
            const BattleMon &mon = state.party[slot];
            if (mon.address == 0 || mon.species == 0 || mon.partyIndex > 5) continue;
            u8 form = 0;
            if (mon.pokemonParam != 0)
            {
                const Pk7 param = ReadPokemonParam(mon.pokemonParam);
                if (param.form != Pk7Form::Invalid && param.species == mon.species) form = param.altForm;
            }
            const u32 key = mon.species | ((u32)form << 16);
            auto it = s_learnsets.find(key);
            if (it == s_learnsets.end() && !failed)
            {
                if (!opened)
                {
                    static const u32 lowPath[3] = { 0, 0, 0 };
                    const FS_Path archive = { PATH_EMPTY, 1, "" };
                    const FS_Path file = { PATH_BINARY, sizeof(lowPath), lowPath };
                    opened = R_SUCCEEDED(FSUSER_OpenFileDirectly(&handle, ARCHIVE_ROMFS, archive, file, FS_OPEN_READ, 0));
                    failed = !opened;
                }
                std::vector<LevelMove> moves;
                if (opened)
                {
                    const RomfsRead read = [handle](uint64_t offset, void *dst, u32 size) {
                        u32 got = 0;
                        return R_SUCCEEDED(FSFILE_Read(handle, &got, offset, dst, size)) && got == size;
                    };
                    std::string error;
                    if (!ReadLearnset(read, mon.species, form, moves, error))
                        log.push_back(Utils::Format("move-learn: learnset %u/%u: ", mon.species, form) + error);
                }
                it = s_learnsets.emplace(key, moves).first;
            }
            LearnCandidate c;
            c.id = mon.partyIndex;
            c.level = mon.level;
            for (int i = 0; i < 4; i++) c.moves[i] = mon.moves[i];
            c.learnLevel = it != s_learnsets.end() ? LearnLevel(Taught(mon.species, form, it->second), move, mon.level) : 0;
            party.push_back(c);
            line += Utils::Format(" %u:%u L%u@%u", c.id, mon.species, c.level, c.learnLevel);
        }
        if (opened) FSFILE_Close(handle);
        const int pick = PickLearner(party, move);
        log.push_back(Utils::Format("move-learn: learnsets for move %u:", move) + line + Utils::Format(" -> %d", pick));
        return pick;
    }

    // Console `learnset SPECIES [FORM]`: its level-up moves, read the way PickFromLearnsets does.
    std::string MoveLearnLearnsetForTest(u16 species, u8 form)
    {
        static const u32 lowPath[3] = { 0, 0, 0 };
        const FS_Path archive = { PATH_EMPTY, 1, "" };
        const FS_Path file = { PATH_BINARY, sizeof(lowPath), lowPath };
        Handle handle = 0;
        if (R_FAILED(FSUSER_OpenFileDirectly(&handle, ARCHIVE_ROMFS, archive, file, FS_OPEN_READ, 0)))
            return "learnset: can't open the RomFS";
        const RomfsRead read = [handle](uint64_t offset, void *dst, u32 size) {
            u32 got = 0;
            return R_SUCCEEDED(FSFILE_Read(handle, &got, offset, dst, size)) && got == size;
        };
        std::vector<LevelMove> moves;
        std::string error;
        const bool ok = ReadLearnset(read, species, form, moves, error);
        FSFILE_Close(handle);
        if (!ok) return "learnset: " + error;
        std::string out = Utils::Format("learnset %u/%u:", species, form);
        for (const LevelMove &m : moves) out += Utils::Format(" %u@%u", m.move, m.level);
        return out;
    }

    // --- The screen ---

    static Screens::MoveLearnMenu s_menu;
    static Screens::LearnSnapshot s_snap;
    static std::string s_status;
    static bool s_acting = false;   // our action was started and hasn't ended yet

    static Mutex s_drawLock;
    static Screens::MoveLearnMenu s_drawMenu;
    static Screens::LearnSnapshot s_drawSnap;
    static std::string s_drawKey;
    static volatile bool s_visible = false;
    static bool s_dirty = false;
    static UI::Layer s_layer;
    static UI::Rect s_layerArea = {};
    static bool s_drawnGameFont = false;    // the game font was loaded when last drawn
    static const char *const Owner = "movelearn";   // UI::ScreenBuffer

    static Screens::LearnMove MakeMove(const std::string &name, u16 move, u8 pp, u8 maxPp)
    {
        Screens::LearnMove out;
        out.move = move;
        out.name = name;
        out.pp = pp;
        out.maxPp = maxPp;
        if (move < s_moveData.size() && s_moveData[move].known)
        {
            const MoveInfo &info = s_moveData[move];
            out.type = info.type;
            out.category = info.category;
            out.power = info.power;
            out.accuracy = info.accuracy;
        }
        return out;
    }

    // The learner's party slot from the forget screen's PokemonParam (+4), -1 if it isn't found.
    // +4 points at a party (pml::PokeParty: six PokemonParam pointers, then the count at +0x18)
    // holding the learner alone (count 1) or the whole party (then +2 is the learner's index).
    // The learner is found in the real party by its encryption constant (fixed for life) and
    // species. The byte at +1 is the slot only when the Bag opened the screen: after an evolution
    // it read 0 (Manaphy's moves while Kakuna learned Harden), and in battle too (tester, alpha.9:
    // Buneary's moves while Popplio, switched in, learned Icy Wind).
    static int LearnerSlot(const LearnRead &read, const PartyState &party, std::vector<std::string> &log)
    {
        if (read.monParam == 0 || !party.valid)
            return -1;
        const u32 count = Read32(read.monParam + 0x18);
        const u32 at = count == 1 ? 0 : read.copyIndex;
        const u32 copyMon = at < 6 && count >= 1 && count <= 6 ? Read32(read.monParam + 4u * at) : 0;
        const Pk7 learner = copyMon != 0 ? ReadPokemonParam(copyMon) : Pk7();
        int found = -1;
        for (u8 i = 0; learner.form != Pk7Form::Invalid && i < party.count; i++)
            if (party.slots[i].mon.encryptionConstant == learner.encryptionConstant
                && party.slots[i].mon.species == learner.species)
            {
                found = i;
                break;
            }
        // The copy may be from before an evolution (another species): the encryption constant
        // alone, if exactly one party member has it.
        if (found < 0 && learner.form != Pk7Form::Invalid && learner.encryptionConstant != 0)
        {
            int matches = 0;
            for (u8 i = 0; i < party.count; i++)
                if (party.slots[i].mon.encryptionConstant == learner.encryptionConstant)
                {
                    found = i;
                    matches++;
                }
            if (matches != 1)
                found = -1;
        }
        log.push_back(Utils::Format("move-learn: %s param count %lu, entry %lu: %s, party %d (slot byte %u)",
                                    read.field ? "field" : "battle", (unsigned long)count, (unsigned long)at,
                                    learner.form != Pk7Form::Invalid ? SpeciesName(learner.species).c_str() : "?",
                                    found, (unsigned)read.pokeId));
        return found;
    }

    // The snapshot is rebuilt only when what the game asks about changes
    // (names cost a message decrypt each).
    static void ReadSnapshot(u32 sceneManager, const LearnRead &read, std::vector<std::string> &log)
    {
        static u8 lastPokeId = 0xFF;
        static u16 lastMove = 0;
        static u8 lastLearner = 0xFF;   // the slot the snapshot is about
        static u32 lastParam = 0;       // the forget screen's param last resolved
        // The battle's question names the learner from its own message: the most reliable read.
        static u8 askLearner = 0xFF;
        static u16 askMove = 0;
        static u16 pickMove = 0;        // the move the learnsets were asked about
        static int pick = -1;           // their answer (a battle-team index), -1 not clear
        s_snap.stage = read.stage;
        if (read.stage == Screens::LearnStage::None)
        {
            lastPokeId = 0xFF;
            lastMove = 0;
            lastLearner = 0xFF;
            lastParam = 0;
            askLearner = 0xFF;
            askMove = 0;
            pickMove = 0;
            pick = -1;
            s_unclear = false;
            return;
        }
        if (read.stage == Screens::LearnStage::Ask)
        {
            askLearner = read.pokeId;
            askMove = read.newMove;
        }
        // Who learns: the Ask question names it (battle); the forget screen by its PokemonParam,
        // the slot byte only if that finds nothing (see LearnerSlot).
        u8 learner = read.pokeId;
        bool sure = read.stage == Screens::LearnStage::Ask;
        // In battle the question's id is a battle-team index (the record's +0x19), which isn't
        // the field-party slot once the order changed (a switch); LearnerSlot gives a field slot.
        bool fieldSlot = read.field;
        if (read.stage != Screens::LearnStage::Ask && read.monParam != 0)
        {
            static int s_paramSlot = -1;
            if (read.monParam != lastParam)
            {
                s_paramSlot = LearnerSlot(read, ReadParty(sceneManager), log);
                // Not found: maybe a slot read while the game was writing it. Asked again for a second (not in battle, where the
                // question names the learner), before the slot byte counts: that one is 0 after an evolution.
                static u32 s_tries = 0, s_triedParam = 0;
                if (s_triedParam != read.monParam) { s_triedParam = read.monParam; s_tries = 0; }
                if (s_paramSlot >= 0 || !read.field || ++s_tries >= 60) lastParam = read.monParam;
            }
            if (s_paramSlot >= 0)
            {
                learner = (u8)s_paramSlot;
                sure = true;
                fieldSlot = true;
            }
        }
        // In battle the question came first and named the learner: keep it. The forget screen's
        // copy pointed at the Pokemon in battle instead (tester, beta.19: Pichu's moves while
        // Malamar learned Psywave, likely through the EXP Share).
        if (!read.field && read.stage != Screens::LearnStage::Ask && askMove == read.newMove && askLearner < 6)
        {
            static u16 s_loggedMove = 0;
            if (learner != askLearner && s_loggedMove != read.newMove)
            {
                s_loggedMove = read.newMove;
                log.push_back(Utils::Format("move-learn: forget screen points at party %u, the question named %u: kept %u",
                                            learner, askLearner, askLearner));
            }
            learner = askLearner;
            sure = true;
            fieldSlot = false;
        }
        // The learnsets name the learner more surely than either pointer (see PickFromLearnsets).
        if (!read.field && read.newMove != 0)
        {
            if (pickMove != read.newMove)
            {
                pickMove = read.newMove;
                pick = PickFromLearnsets(sceneManager, read.newMove, log);
                s_unclear = pick == LearnerUnclear;
                if (s_unclear) log.push_back("move-learn: more than one could be learning it: the game's own screen");
            }
            if (s_unclear)
            {
                s_snap.stage = Screens::LearnStage::None;
                return;
            }
            if (pick >= 0)
            {
                if (learner != (u8)pick || fieldSlot)
                {
                    static u16 s_pickLogged = 0;
                    if (s_pickLogged != read.newMove)
                    {
                        s_pickLogged = read.newMove;
                        log.push_back(Utils::Format("move-learn: the game pointed at %s %u, the learnsets name %d: kept %d",
                                                    fieldSlot ? "field slot" : "team", learner, pick, pick));
                    }
                }
                learner = (u8)pick;
                sure = true;
                fieldSlot = false;
            }
        }
        // One learning (question, list, confirmation) is about one Pokémon: keep it until the
        // stage goes back to None. In battle the id read at the confirmation step pointed at
        // another party member ("Forget Thunder Wave? Pikachu learns Sing." while Aria was
        // learning Sing), so a changed id alone no longer rebuilds the snapshot; a learner found
        // by its PokemonParam does.
        if (read.newMove == lastMove && !s_snap.monName.empty() && (!sure || learner == lastLearner))
        {
            if (read.pokeId != lastPokeId)
                log.push_back(Utils::Format("move-learn: id %u -> %u mid-learning, kept %s", lastPokeId, read.pokeId,
                                            s_snap.monName.c_str()));
            lastPokeId = read.pokeId;
            return;
        }
        LoadMoveData(log);
        Screens::LearnSnapshot snap;
        snap.stage = read.stage;
        snap.panelKey = s_snap.panelKey;
        std::string newName;
        if (read.field)
        {
            // Outside battle: the field party, and names from the game's assets.
            const PartyState party = ReadParty(sceneManager);
            const u8 slot = learner;
            if (party.valid && slot < party.count && party.slots[slot].mon.form != Pk7Form::Invalid)
            {
                const Pk7 &mon = party.slots[slot].mon;
                snap.field = true;
                snap.level = mon.level;
                u8 types[2] = { 0, 0 };
                SpeciesTypes(mon.species, mon.altForm, types);
                snap.monType = types[0];
                snap.icon = UI::Icons::Index(mon.species, mon.altForm, mon.gender < 2 ? mon.gender : 0, mon.isEgg, log);
                // Its nickname, as the game's own messages say it ("Zap", not "Pikachu").
                snap.monName = BoxMonLabel(mon);
                if (snap.monName.empty())
                    snap.monName = SpeciesName(mon.species);
                for (u8 i = 0; i < 4 && mon.moves[i] != 0; i++)
                {
                    const u16 m = mon.moves[i];
                    const u8 base = m < s_moveData.size() ? s_moveData[m].pp : 0;
                    snap.moves[snap.moveCount++] = MakeMove(UI::AssetMoveName(m), m, mon.pp[i],
                                                            (u8)(base * (5 + mon.ppUps[i]) / 5));
                }
            }
            newName = UI::AssetMoveName(read.newMove);
        }
        else
        {
            const BattleState state = ReadBattle(sceneManager);
            // A field slot is found in the battle team by its encryption constant (fixed for
            // life): its battle-team index differs after a switch (tester, beta.19: Pichu, sent
            // out, shown while Malamar in party slot 1 learned Psywave).
            u32 wantEc = 0;
            if (fieldSlot)
            {
                const PartyState party = ReadParty(sceneManager);
                if (party.valid && learner < party.count && party.slots[learner].mon.form != Pk7Form::Invalid)
                    wantEc = party.slots[learner].mon.encryptionConstant;
            }
            for (int pass = 0; pass < 2 && snap.monName.empty(); pass++)
            {
            // Pass 2: the id as a battle-team index, if the constant found no one.
            if (pass == 1)
            {
                if (!fieldSlot)
                    break;
                fieldSlot = false;
            }
            for (u32 slot = 0; slot < 6 && slot < state.partyCount[0]; slot++)
            {
                const BattleMon &mon = state.party[slot];
                if (mon.address == 0)
                    continue;
                const Pk7 param = mon.pokemonParam != 0 ? ReadPokemonParam(mon.pokemonParam) : Pk7();
                if (fieldSlot ? (wantEc == 0 || param.form == Pk7Form::Invalid || param.encryptionConstant != wantEc)
                              : Read8(mon.address + MonPokeId) != learner)
                    continue;
                snap.monName = SpeciesName(mon.species);
                snap.level = mon.level;
                snap.monType = mon.types[0];
                snap.icon = param.form != Pk7Form::Invalid && param.species == mon.species
                    ? UI::Icons::Index(param.species, param.altForm, param.gender < 2 ? param.gender : 0, false, log)
                    : UI::Icons::Index(mon.species, 0, 0, false, log);
                // Its nickname, as the battle's own messages say it (its own PokemonParam).
                if (param.form != Pk7Form::Invalid && param.species == mon.species)
                {
                    const std::string nick = BoxMonLabel(param);
                    if (!nick.empty())
                        snap.monName = nick;
                }
                for (u8 i = 0; i < 4 && mon.moves[i] != 0; i++)
                    snap.moves[snap.moveCount++] = MakeMove(MoveName(state, mon.moves[i]), mon.moves[i], mon.pp[i],
                                                            mon.maxPp[i]);
                break;
            }
            }
            newName = MoveName(state, read.newMove);
        }
        const u8 pp = read.newMove < s_moveData.size() ? s_moveData[read.newMove].pp : 0;
        snap.newMove = MakeMove(newName, read.newMove, pp, pp);
        {
            // Descriptions for the card (the game's own text, message file 117), in battle too.
            snap.newDescription = UI::AssetMoveDescription(read.newMove);
            for (u8 i = 0; i < snap.moveCount && i < 4; i++)
                snap.cursorDescriptions[i] = UI::AssetMoveDescription(snap.moves[i].move);
            snap.cursorDescriptions[4] = snap.newDescription;
        }
        s_snap = snap;
        lastPokeId = read.pokeId;
        lastMove = read.newMove;
        lastLearner = learner;
        std::string moves;
        for (u8 i = 0; i < snap.moveCount; i++)
            moves += (i ? ", " : "") + snap.moves[i].name;
        log.push_back(Utils::Format("move-learn: party %u ", learner) + (snap.monName.empty() ? "?" : snap.monName)
                      + " wants " + snap.newMove.name + Utils::Format(" (%u); knows ", read.newMove) + moves);
    }

    static bool s_takesTaps = false;
    static Mutex s_promptLock;                          // the button hints as last drawn (for taps)
    static std::vector<UI::Theme::PromptHit> s_prompts;
    bool MoveLearnTakesTaps(void) { return s_takesTaps; }

    MoveLearnFrame MoveLearnUpdate(u32 sceneManager, bool inBattle, u32 pressed, float scale, std::vector<std::string> &log)
    {
        MoveLearnFrame frame;
        // Read every 2 frames, like the battle menu.
        static u32 frames = 0;
        static LearnRead s_read;
        if (!inBattle)
            s_read = LearnRead();
        else if (frames++ % 2 == 0 || s_acting)
            s_read = ReadLearn(sceneManager);
        s_snap.panelKey = KeysToString(GetSettings().panelKey);
        ReadSnapshot(sceneManager, s_read, log);
        const LearnRead read = s_unclear ? LearnRead() : s_read;
        // Alola Edge / Honeycomb: the look, the motion's clock, the Pokemon's icon (one loads per frame).
        s_snap.uiStyle = GetSettings().uiStyle;
        s_snap.reducedMotion = GetSettings().reducedMotion;
        s_snap.nowMs = GetSettings().menuMotion == 2 ? 0 : std::max<u32>(1, (u32)osGetTime());
        s_snap.scale = read.field || s_snap.field ? 1.f : scale;
        if (s_menu.Styled() && s_menu.Visible() && s_snap.icon != 0)
        {
            UI::Icons::Load(&s_snap.icon, 1, log);
            UI::Icons::Lock();
            s_snap.iconReady = UI::Icons::Find(s_snap.icon) != nullptr;
            UI::Icons::Unlock();
        }
        const bool running = ActionRunning();
        s_snap.actionRunning = running;

        // Outside battle, A pressed quickly through an evolution can take the game's own list to
        // its "Forget this move?" page before the HD page shows: the HD page only starts on the
        // list, so the screen stayed empty. Send the game back to its list (B, as its
        // "Return to the move-selection screen") and the HD page takes over from there.
        {
            static u32 s_confirmFrames = 0;
            if (read.field && read.stage == Screens::LearnStage::Confirm && !s_menu.Visible() && !s_acting && !running)
            {
                if (++s_confirmFrames % 45 == 0)
                {
                    ButtonsPress(Key::B, 3);
                    log.push_back("move-learn: the game was on its confirm page before the HD page: back to its list");
                }
            }
            else
                s_confirmFrames = 0;
        }

        if (s_acting && !running)
        {
            // The action's last step waits for the game to leave all three
            // screens; still on one means it gave up.
            s_acting = false;
            const bool ok = read.stage == Screens::LearnStage::None;
            s_menu.ActionDone(ok);
            if (ok)
                log.push_back("move-learn: done, " + s_menu.Result());
        }

        // Taps (phones, Mac; host flag 8): the list and the question take them (MoveLearnMenu::Tap);
        // touch is kept from the game meanwhile (owner 128) and the host's block lifted.
        u32 tapKeys = 0;
        {
            static bool s_was = false;
            const bool page = s_menu.Page() == Screens::LearnPage::Choose || s_menu.Page() == Screens::LearnPage::Confirm;
            s_takesTaps = inBattle && page && UI::Record::HostTapsOnPicture() && GetPanelMode() != PanelMode::Full;   // Full: the game's own screen takes them, as in BattleScreen
            CursorHideTouch(128, s_takesTaps);
            u32 tx = 0, ty = 0;
            const bool touching = CaptureRealTouch(tx, ty);
            // The check forgets a move for good. The second tap of a double tap on the move (or on its hint) is not its answer, in
            // any look: a tap in the check's first 0.4 s is for nothing. The list's own taps are as they were.
            static TapGuard s_guard;
            if (!s_takesTaps) s_guard.Forget();
            const bool settled = s_guard.Settled((u32)s_menu.Page() | (u32)s_menu.Cursor() << 8, (u32)osGetTime())
                                 || s_menu.Page() != Screens::LearnPage::Confirm;
            if (touching && !s_was && s_takesTaps && !running && settled)
            {
                float fx, fy;
                TouchToLayer(tx, ty, fx, fy);
                // A drawn button hint first: A or B.
                UI::Theme::Button button;
                s_promptLock.Lock();
                const bool onPrompt = s_menu.Styled() && UI::Theme::HitPrompt(s_prompts, (s32)fx, (s32)fy, button);
                s_promptLock.Unlock();
                tapKeys = !onPrompt ? s_menu.Tap((s32)fx, (s32)fy, s_snap)
                          : button == UI::Theme::Button::A && s_menu.HintTooSoon() ? 0u
                          : button == UI::Theme::Button::A ? Screens::LearnKeys::A : button == UI::Theme::Button::B ? Screens::LearnKeys::B : 0u;
                if (tapKeys)
                    log.push_back("move-learn: tap");
            }
            s_was = touching;
        }
        // The same for the keys: with A pressed quickly through the messages the first move was gone before anybody saw the list.
        u32 learnKeys = inBattle ? Screens::LearnPressed(pressed, GameLIsA()) : 0;
        {
            static KeyGuard s_keyGuard;
            const bool a = ((learnKeys | Screens::LearnPressed(CaptureRealHeld(), GameLIsA())) & Screens::LearnKeys::A) != 0;
            if (inBattle && !s_keyGuard.Settled((u32)s_menu.Page(), a, (u32)osGetTime())) learnKeys &= ~Screens::LearnKeys::A;
        }
        Screens::LearnOutput out = s_menu.Update(s_snap, inBattle ? learnKeys | tapKeys : 0);
        const std::string status = s_menu.Status(s_snap);
        if (status != s_status)
        {
            s_status = status;
            log.push_back(status);
        }
        if (out.action != nullptr && read.field)
            out.action = Screens::MoveLearnFieldAction(out.action);
        if (out.action != nullptr)
        {
            log.push_back(std::string("move-learn: chose ") + out.action->name);
            if (ActionStart(*out.action, sceneManager, log))
                s_acting = true;
            else
                s_menu.ActionDone(false);
        }

        // In battle the result page went with a timer only (4 s), so with several level-ups in a
        // row it stayed over the next ones ("Rowlet did not learn Peck." under "Rowlet grew to
        // Lv. 10!", a player's many-levels test). The game says the result itself next; once its
        // message has changed twice since our page came up (the question, then the result), the
        // game has moved on and so does the page.
        {
            static bool s_doneWatch = false;
            static int s_doneChanges = 0;
            static std::string s_doneMsg, s_askedMsg;
            if (s_menu.PanelUp())
            {
                // Alola Edge / Honeycomb: the message flag is hidden behind the panel, and the result
                // stands in its place. The game's next message takes it back at once.
                std::string l1, l2;
                s_askedMsg = BattleMessageLines(l1, l2) ? l1 + "\n" + l2 : std::string();
            }
            if (s_menu.Page() == Screens::LearnPage::Done && inBattle && s_menu.Styled() && !s_snap.field)
            {
                std::string l1, l2;
                if (BattleMessageLines(l1, l2) && !(l1 + l2).empty() && l1 + "\n" + l2 != s_askedMsg)
                {
                    s_menu.DismissDone();
                    log.push_back("move-learn: result flag closed, the game went on (" + l1 + ")");
                }
            }
            else if (s_menu.Page() == Screens::LearnPage::Done && inBattle)
            {
                std::string l1, l2;
                const std::string msg = BattleMessageLines(l1, l2) ? l1 + "\n" + l2 : std::string();
                if (!s_doneWatch)
                {
                    s_doneWatch = true;
                    s_doneChanges = 0;
                    s_doneMsg = msg;
                }
                else if (!msg.empty() && msg != s_doneMsg)
                {
                    s_doneMsg = msg;
                    if (++s_doneChanges >= 2)
                    {
                        s_menu.DismissDone();
                        log.push_back("move-learn: result page closed, the game went on (" + l1 + ")");
                    }
                }
            }
            else
                s_doneWatch = false;
        }

        // The result page after a TM / Rare Candy: gone once the Bag (a main-program scene) or the
        // field is back.
        if (s_menu.Page() == Screens::LearnPage::Done && !inBattle)
        {
            const std::string scene = SceneModule(sceneManager);
            if (scene.compare(0, 5, "main:") == 0 || scene == SceneField)
            {
                s_menu.DismissDone();
                log.push_back("move-learn: result page closed, " + scene + " is back");
            }
        }
        frame.asked = read.stage != Screens::LearnStage::None || s_menu.Visible();
        frame.capture = out.capture ? Screens::LearnCaptureKeys : out.holdA ? KeysOfA(GameLIsA()) : 0;

        const bool visible = s_menu.Visible();
        const std::string key = visible ? s_menu.DrawKey(s_snap) : std::string();
        if (visible && !s_visible)
            UI::RequestAssets();   // the game's font and icons; normally loaded at the first field already
        if (visible != s_visible)
            log.push_back(UI::ScreenBuffer::HeapLog(visible ? "movelearn shown" : "movelearn hidden"));
        if (key != s_drawKey || visible != s_visible)

        {
            s_drawLock.Lock();
            s_drawMenu = s_menu;
            s_drawSnap = s_snap;
            s_drawKey = key;
            s_dirty = true;
            s_visible = visible;
            s_drawLock.Unlock();
        }
        return frame;
    }

    bool MoveLearnPanelUp(void) { return s_visible && s_menu.PanelUp() && !s_snap.field; }
    bool MoveLearnHidesMessages(void) { return s_visible && s_drawMenu.Styled(); }

    bool MoveLearnOnScreen(const Screen &screen)
    {
        if (!screen.IsTop)
            return false;
        if (!s_visible)
        {
            s_layer.Hide();
            UI::ScreenBuffer::GiveBack(Owner);
            return false;
        }
        bool fresh = false;
        u8 *pixels = UI::ScreenBuffer::Borrow(Owner, fresh);
        if (pixels == nullptr)
        {
            s_layer.Hide();
            return false;
        }
        if (fresh)
            s_layerArea = UI::Rect{};   // set up again before anything is presented
        UiInitFont();
        const UI::Surface fb = SurfaceFromScreen(screen);
        // Never wait for the plugin thread here (this is the game's frame).
        // CTRPF: TryLock() is true on failure.
        if (!s_drawLock.TryLock())
        {
            if (s_visible)
            {
                const UI::Rect area = s_drawMenu.Area();
                if (!s_layer.Matches(fb) || area.x != s_layerArea.x || area.y != s_layerArea.y
                    || area.w != s_layerArea.w || area.h != s_layerArea.h)
                {
                    s_layer.SetupHiRes(fb, area, s_drawMenu.Styled() ? 0 : UI::Theme::WindowRadius, UI::MoveLearnSlot, pixels, UI::ScreenBuffer::Bytes);

                    s_layerArea = area;
                    s_dirty = true;
                }
                // Also once the game's font and icons have loaded.
                const bool gameFont = UI::Theme::UsingGameFont();
                // Alola Edge / Honeycomb: every frame while something moves, then once at rest.
                static bool s_moved = false;
                if (s_drawSnap.nowMs != 0) s_drawSnap.nowMs = std::max<u32>(1, (u32)osGetTime());
                const bool moving = s_drawMenu.Moving(s_drawSnap);
                if (s_dirty || gameFont != s_drawnGameFont || moving || s_moved)
                {
                    s_moved = moving;
                    UI::Canvas canvas = s_layer.Begin();
                    std::vector<UI::Theme::PromptHit> hits;
                    if (s_drawMenu.Styled()) UI::Theme::CapturePrompts(&hits);
                    // The result flag is as big as the battle's own, shrunk toward the same corner (BattleScreen.cpp ScalePivotX).
                    if (s_drawMenu.Styled() && s_drawMenu.Page() == Screens::LearnPage::Done && canvas.Recording() && s_drawSnap.scale < 1.f)
                        UI::Record::Scale(canvas.RecordSlot(), s_drawSnap.scale, area.x <= 0 ? -40.f / 3.f : (float)area.x, (float)area.y);
                    s_drawMenu.Draw(canvas, s_drawSnap);
                    if (s_drawMenu.Styled()) UI::Theme::CapturePrompts(nullptr);
                    s_promptLock.Lock();
                    s_prompts = hits;
                    s_promptLock.Unlock();
                    s_dirty = false;
                    s_drawnGameFont = gameFont;
                }
            }
            s_drawLock.Unlock();
        }
        return s_layerArea.w > 0 && s_visible && s_layer.Present(fb);
    }

    std::string MoveLearnStatus(void)
    {
        return s_menu.Status(s_snap) + (s_moveData.empty() ? ", no move data yet" : "");
    }
}
