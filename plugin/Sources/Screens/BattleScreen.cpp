#include "Screens/PartyMenu.hpp"
#include "UI/Theme.hpp"
#include "Widescreen.hpp"
#include "Panel.hpp"
#include "UI/Design.hpp"
#include "UI/Record.hpp"
#include "Cursor.hpp"
#include "CatchScenes.hpp"
#include "UI/IconService.hpp"
#include "Screens/BattleScreen.hpp"
#include "Screens/Keyboard.hpp"


#include <3ds.h>
#include <array>
#include <vector>

#include "ActionQueue.hpp"
#include "Actions.hpp"
#include "AutoPanel.hpp"
#include "Battle.hpp"
#include "BattlePowerProbe.hpp"
#include "Box.hpp"
#include "Buttons.hpp"
#include "Lang.hpp"
#include <algorithm>
#include "Party.hpp"
#include "PartyData.hpp"
#include "PerfGate.hpp"
#include "Settings.hpp"
#include "Screens/BattleMenu.hpp"
#include "Screens/BattleHud.hpp"
#include "Screens/BattlePanelStyled.hpp"
#include "Screens/ListDrag.hpp"
#include "Screens/PromptTaps.hpp"
#include "Screens/BattleSwitchPrompt.hpp"
#include "Screens/LevelUpStyled.hpp"
#include "Screens/LevelUpWho.hpp"
#include "Screens/CaughtStyled.hpp"
#include "Screens/StripStyled.hpp"
#include "Screens/BattleWire.hpp"
#include "Screens/Bag.hpp"
#include "Screens/MoveLearn.hpp"
#include "Screens/SubScreens.hpp"
#include "Screens/ZMoveText.hpp"
#include "UI/Assets.hpp"
#include "UI/Device.hpp"
#include "UI/Layer.hpp"
#include "UI/ScreenBuffer.hpp"

namespace OneScreen
{
    using namespace CTRPluginFramework;

    static_assert((u32)BattleMenu::Other == (u32)Screens::GameMenu::Other, "GameMenu mirrors BattleMenu");
    static_assert(Screens::BattleKeys::A == (u32)Key::A && Screens::BattleKeys::DDown == (u32)Key::DPadDown
                  && Screens::BattleKeys::CPadDown == (u32)Key::CPadDown, "battle menu key bits");

    static bool s_enabled = true;
    static bool s_layoutLog = false;
    static Screens::BattleMenu s_menu;
    static Screens::BattleSnapshot s_snap;
    static bool s_powerStepRunning = false, s_powerStepSucceeded = false;
    static u32 s_frames = 0;
    static u32 s_captured = 0;      // keys this screen asked InputCapture to hold
    static std::string s_status;    // last logged Status()

    // Names are looked up once per ID (decrypting a message line each time
    // would cost every frame).
    struct CachedName
    {
        u16 id;
        std::string name;
    };
    static std::vector<CachedName> s_moveNames, s_moveDescriptions, s_speciesNames, s_itemNames;

    // "Lv.100" on the plates and cards, with the word the other menus use ("Nv.", "N.").
    static std::string LevelText(u32 level)
    {
        std::string s = Lang::Fill(TR("mon.level", "Lv. {level}", "Level on plates and cards; {level} a number. Max 8"), { { "level", std::to_string(level) } });
        s.erase(std::remove(s.begin(), s.end(), ' '), s.end());
        return s;
    }

    // What the OSD callback draws, handed over under s_drawLock: the plugin
    // thread copies the menu and snapshot when what they show changes; the
    // callback re-renders the layer then and copies it every frame.
    static Mutex s_drawLock;
    static Screens::BattleMenu s_drawMenu;
    static Screens::BattleSnapshot s_drawSnap;
    static std::string s_drawKey;
    static volatile bool s_visible = false;
    static bool s_dirty = false;
    static UI::Layer s_layer;
    static UI::Rect s_layerArea = {};
    static UI::Layer s_infoLayer;
    static std::array<u8, 154 * 112 * 4> s_infoPixels;
    static std::string s_infoKey;
    // The D/E message flag (switch prompt, doubles target), its own layer so the host
    // doesn't dim the battle behind the menu. Host only, so it takes the info layer's slot and
    // pixels (that window is not drawn with the host on).
    static UI::Layer s_flagLayer;
    static UI::Rect s_flagArea = {};
    static std::string s_flagKey;
    static u16 s_caughtSpecies = 0;
    struct CaughtMark { u16 species = 0; bool caught = false; };
    static CaughtMark s_caughtMark[2];      // the first foe's plate, the second's (SOS), looked up once a battle and species
    static bool s_caught = false;
    static u32 s_infoFoe = 0; // last target identity; survives record reordering
    // A single step of the Pokémon list, Bag or question (one tap or press,
    // then a short wait); kept here while the action layer runs it.
    static ActionDef s_step = { nullptr, nullptr, {}, {} };
    static const char *const Owner = "battle";  // UI::ScreenBuffer

    static const std::string &Cached(std::vector<CachedName> &cache, u16 id, std::string (*lookup)(u16, const BattleState &),
                                     const BattleState &state)
    {
        for (const CachedName &entry : cache)
            if (entry.id == id)
                return entry.name;
        static const std::string none;
        const std::string name = lookup(id, state);
        if (name.empty())
            return none;    // not there yet (or never); try again next time
        if (cache.size() >= 64)
            cache.erase(cache.begin());
        cache.push_back({ id, name });
        return cache.back().name;
    }

    static std::string LookupMove(u16 move, const BattleState &state)
    {
        return MoveName(state, move);
    }

    static std::string LookupDescription(u16 move, const BattleState &)
    {
        return UI::AssetMoveDescription(move);
    }

    static std::string LookupSpecies(u16 species, const BattleState &)
    {
        return SpeciesName(species);
    }

    static std::string LookupItem(u16 item, const BattleState &)
    {
        return ItemName(item);
    }

    // Metadata follows the record pointer, not a battle-team/field-party index.
    // Decode battle-owned PokemonParam first; field-party fallback only accepts
    // an unambiguous identity match. Refresh at most once a second, immediately
    // on a record reorder/menu transition, and clear across battle boundaries.
    struct PartyExtra
    {
        u32 record = 0;
        bool valid = false;
        std::string nickname, item;
        u16 itemId = 0;
        u8 pokerus = 0;
        bool egg = false, shiny = false, hiddenAbility = false;
        u8 gender = 2;
        u8 form = 0;
        u16 stats[5] = {};      // Attack to Speed, 0 if not read
        // Illusion (Zorua, Zoroark): the Pokemon it shows as, while the record has one (viewSpecies 0
        // none). Only the plates use it; the party list shows the real one, as the game's does.
        u16 viewSpecies = 0;
        std::string viewName;
        u8 viewGender = 2, viewForm = 0;
        bool viewShiny = false;
    };
    static PartyExtra s_extra[6], s_foeExtra, s_foe2Extra;

    static PartyExtra ReadExtra(const BattleMon &battle, const Pk7 field[6])
    {
        PartyExtra extra;
        extra.record = battle.address;
        Pk7 mon = ReadPokemonParam(battle.pokemonParam);
        if (mon.form == Pk7Form::Invalid || mon.species != battle.species)
        {
            const int slot = MatchPartyIdentity(field, 6, battle.species, false, 0);
            if (slot < 0) return extra;
            mon = field[slot];
        }
        // If battle data supplies a PID, a field lookup must use that PID too.
        // Prefer the battle copy's item. (Not its condition: BattleMon::status is the battle's own.)
        const int slot = MatchPartyIdentity(field, 6, battle.species, true, mon.personality);
        const Pk7 &named = slot >= 0 ? field[slot] : mon;
        char nick[64];
        Utf16ToUtf8(named.nickname, 13, nick, sizeof(nick));
        extra.valid = true;
        extra.nickname = nick;
        extra.item = mon.heldItem ? ItemName(mon.heldItem) : std::string();
        extra.itemId = mon.heldItem;
        extra.pokerus = named.pokerus;
        extra.egg = mon.isEgg;
        extra.shiny = mon.shiny;
        extra.hiddenAbility = mon.hiddenAbility;
        extra.gender = mon.gender;
        extra.form = mon.altForm;
        for (int i = 0; i < 5; i++) extra.stats[i] = mon.calcValid ? mon.stats[i + 1] : 0;
        if (battle.fakeParam != 0)
        {
            const Pk7 fake = ReadPokemonParam(battle.fakeParam);
            if (fake.form != Pk7Form::Invalid && fake.species >= 1 && fake.species <= 807 && !fake.isEgg)
            {
                char shown[64];
                Utf16ToUtf8(fake.nickname, 13, shown, sizeof(shown));
                extra.viewSpecies = fake.species;
                extra.viewName = shown;
                extra.viewGender = fake.gender;
                extra.viewForm = fake.altForm;
                extra.viewShiny = fake.shiny;
            }
        }
        return extra;
    }

    // Illusion: the battle record of the Pokemon a disguised one shows as (the same
    // PokemonParam: the last one in its trainer's party), or null.
    static const BattleMon *DisguiseRecord(const BattleState &state, const BattleMon &mon)
    {
        if (mon.fakeParam == 0) return nullptr;
        for (const auto &client : state.clients)
            for (const BattleMon &record : client)
                if (record.address != 0 && record.pokemonParam == mon.fakeParam)
                    return &record;
        return nullptr;
    }

    static void ReadPartyExtra(u32 sceneManager, const BattleState &state)
    {
        const PartyState party = ReadParty(sceneManager);
        Pk7 field[6];
        if (party.valid)
            for (u32 i = 0; i < party.count && i < 6; i++) field[i] = party.slots[i].mon;
        for (u32 i = 0; i < 6; i++)
            s_extra[i] = i < state.partyCount[0] ? ReadExtra(state.party[i], field) : PartyExtra();
        // Never match a foe against the player's field party.
        const Pk7 empty[6] = {};
        s_foeExtra = ReadExtra(state.opponent, empty);
        s_foe2Extra = ReadExtra(state.clients[1][1], empty);   // doubles, SOS: the second foe
    }

    // --- Stars Deluxe: HD battler plates ---
    // With the host drawing, the game's own HP plates and ball rows are hidden
    // (Widescreen.cpp, SetHiddenPanes) and these replace them: name, level and an HP bar,
    // drawn from the battle state the plugin already reads. Slot 0 the player, 1 the foe.
    struct Plate
    {
        std::string name;
        u8 level = 0;
        u16 hp = 0, maxHp = 0;
        bool valid = false;
        u32 status = 0;         // raw status condition (0 none)
        u8 pokerus = 0;         // the player's side: PK7 0x2B (Theme::DrawPokerusMark)
        u8 gender = 2;          // 0 male, 1 female, 2 none
        bool shiny = false, caught = false, hiddenAbility = false;
        std::string types;      // foe only: "Normal / Flying"
        u8 typeIds[3] = { 0xFF, 0xFF, 0xFF };   // foe only: the same as type ids (0xFF none)
        std::string stages;     // stat changes, "" if none
        s8 stage[7] = {};       // the same as numbers, -6..6 (D / E's pills)
        u16 species = 0;        // for the icon
        u8 form = 0;
        bool egg = false;
        u16 icon = 0;           // icon index (UI/IconService), 0 none
        bool iconReady = false;
        s16 exp = -1;           // player: EXP to the next level, 0..1000; -1 none
        bool active = false;    // doubles: the player's Pokemon now choosing (outlined in gold)
        // D / E screens: the battle record it was read from, and what the game's text
        // calls it (the player's own: the nickname).
        u32 record = 0;
        std::string said;
    };
    // Test only ("marks <status> <pokerus> <flags>", main.cpp): 1 shiny, 2 Hidden Ability, 4 caught (foes),
    // 8 every stat changed, 10 two stats changed, 20 the status on foes too.
    static void ApplyPlateMarksTest(Plate &p, u32 flags, bool playerSide)
    {
        if (flags & 1) p.shiny = true;
        if (flags & 2) p.hiddenAbility = true;
        if ((flags & 4) && !playerSide) p.caught = true;
        if ((flags & 0x20) && !playerSide) { u8 none = 0; ApplyMarksTest(p.status, none); }
        for (int k = 0; k < 7; k++)
        {
            if (flags & 8) p.stage[k] = k % 2 ? -6 : 6;
            else if ((flags & 0x10) && k < 2) p.stage[k] = k ? 2 : -1;
        }
        if (flags & 0x18) p.stages = "test " + std::to_string(flags);
    }
    // Stars Deluxe: the player's party under the player's plate (as the game's ball row,
    // with icons and HP): in battle order, the active one first.
    struct Strip
    {
        u8 count = 0;
        u16 species[6] = {}, hp[6] = {}, maxHp[6] = {};
        u8 form[6] = {}, gender[6] = {};
        bool egg[6] = {};
        u16 icon[6] = {};
        bool ready[6] = {};
        u8 status[6] = {};      // the battle's condition (BattleMon::status), for the D / E rail
    };
    static Strip s_strip, s_drawStrip;
    // 0 player, 1 foe, 2 the player's second (doubles), 3 the foe's second (doubles, SOS).
    static constexpr int PlateCount = 4;
    static u16 s_shownHp[PlateCount] = {};   // the HP the plates draw (follows the game's bar)
    static Plate s_plates[PlateCount];  // plugin thread
    static bool s_catchQuestion = false;    // the after-catch question is drawn in HD
    static Plate s_drawPlates[PlateCount];  // under s_drawLock
    // the D / E HP plates, message flag and party rails ([battle] ui_style, host only). The
    // plugin thread reads (s_foeRail, s_foeTwo, s_mineTwo, s_draining); the rest is handed to the
    // OSD callback under s_drawLock with the plates.
    static Screens::Wire::RailMon s_foeRail[6];
    static int s_foeRailCount = 0;          // 0: the foe party is not known (Wire::FoeRailKnown)
    static bool s_foeTwo = false, s_mineTwo = false;   // a side takes the doubles plates
    static bool s_draining[PlateCount] = {};           // a plate's HP is draining now
    static u16 s_dropFrom[PlateCount] = {};            // ... from this HP (the lag bar)
    // the D / E lag bar follows down after the drain (Wire::LagHp): when this drain started
    // (osGetTime, 0 none) and the bar's HP now (0 none).
    static u64 s_lagMs[PlateCount] = {};
    static u16 s_lagHp[PlateCount] = {};
    static u64 s_hudInMs = 0;               // when the battle's HUD first came up (the plates' entrance)
    static u64 s_drawHudInMs = 0;
    static u64 s_drawFlagOutMs = 0;         // when the last message's flag went (its "message out"), 0 none
    static u64 s_flagMs = 0;                // when the newest message's flag came (osGetTime)
    static bool s_flagEnter = true;         // it slid in (the first message since none was up)
    static bool s_drawStyled = false;
    static UI::StyleD::Look s_drawLook = UI::StyleD::Look::D;
    static bool s_drawReduced = false, s_drawFoeTwo = false, s_drawMineTwo = false;
    // The foe's plates step aside, left of the D / E Bag or Pokemon list (Screens::BattlePanelSlide).
    static bool s_drawAside = false;
    static float s_drawAsideFrom = 0.f;
    static u64 s_drawAsideMs = 0;
    static float AsideNow(void)
    {
        const float since = s_drawAsideMs != 0 ? (float)(osGetTime() - s_drawAsideMs) / 1000.f : 100.f;
        return Screens::BattlePanelSlide(s_drawAside, since, s_drawAsideFrom, s_drawReduced);
    }
    static Screens::Wire::PlateData s_drawWire[PlateCount];
    static Screens::Wire::PlateData s_talkers[PlateCount], s_drawTalkers[PlateCount];   // whose message it is (Wire::KeepTalkers)
    static Screens::Hud::HpPlate s_drawMarksWas[PlateCount];    // the marks before the last change ...
    static u64 s_drawMarksMs[PlateCount] = {};                  // ... and when it was, 0 none
    static Screens::Hud::Ball s_drawFoeRail[6], s_drawMyRail[6];
    static int s_drawFoeRailCount = 0, s_drawMyRailCount = 0;
    static u64 s_drawFlagMs = 0;
    static bool s_drawFlagEnter = true;
    static Screens::Wire::PlateDraw s_plateDraw[PlateCount] = {};   // what each plate layer was set up for
    static UI::Rect s_msgArea = {};
    static std::string s_wireLog[3];         // test log (battle data), last of each kind
    static s8 s_targetPlate[4] = { -1, -1, -1, -1 };   // test log: the plate each doubles hex used
    static BattleTargetRef s_targetRef[4] = {};        // ... and its slot's battle record
    // Who stands in each target slot, for its icon where the HUD has no plate for it (a Battle Royal's three
    // foes: their discs stayed empty, 23 Dec).
    struct TargetFace { std::string name; u32 param = 0; u16 of = 0, species = 0; u8 form = 0, gender = 0; u16 icon = 0; bool ready = false; };
    static TargetFace s_targetFace[4];
    // Stars Deluxe: after a catch the game shows its Pokedex page and asks about a nickname
    // and where to send it; the caught Pokemon's plate (as it was in battle) shows at the top
    // left meanwhile, under a gold "Caught!" tag.
    static Plate s_lastFoe;                 // plugin thread: the foe's plate in the last battle
    // The second foe (an SOS ally): the caught one may be either. Both are forgotten when a battle
    // starts (a player, 14 Dec: a Totem Gumshoos catch showed the Espeon of an earlier battle).
    static Plate s_lastFoe2;
    static Plate s_drawCaught;              // under s_drawLock; valid while shown
    static bool s_caughtDirty = false;
    // D / E (Screens/CaughtStyled.hpp), under s_drawLock too: the card on its way out, when it came and went (osGetTime), the look.
    static Plate s_drawCaughtWas;
    static u64 s_caughtMs = 0, s_caughtGoneMs = 0;
    static bool s_caughtStyled = false, s_caughtReduced = false, s_caughtStill = false;
    static UI::StyleD::Look s_caughtLook = UI::StyleD::Look::D;
    // The level-up card (the game's Plt_Lv panel, drawn in HD): stat totals and gains (-1 none).
    struct LevelCard
    {
        bool valid = false; std::string name; u8 level = 0; int total[6] = {}, add[6] = {};
        int before[6] = {}, gain[6] = {}; bool totals = false, still = false;     // D / E (LevelUpStyled.hpp); Menu Motion Off
    };
    static LevelCard s_drawLevel;           // under s_drawLock
    // D / E: the card on its way out, and when it came, turned its page and went (osGetTime, 0 none).
    static LevelCard s_drawLevelWas;
    static u64 s_levelMs = 0, s_levelTurnMs = 0, s_levelGoneMs = 0;
    static bool s_levelDirty = false;
    static UI::Layer s_levelLayer;
    static constexpr UI::Rect LevelArea = { 236, 30, 156, 150 };
    static int s_catchChoices = 0;          // choices the after-catch question offers now
    static UI::Layer s_caughtLayer;
    static constexpr UI::Rect CaughtArea = { 8, 8, 196, 76 };
    static std::string s_plateKey;
    static bool s_platesDirty = false;
    static int s_panesHidden = 0;           // 0 none, 1 the plates, 2 a Royal's message plate only
    // The game's battle message, shown as a strip above the bottom edge (its own window
    // is hidden with the plates).
    static std::string s_msg[2], s_drawMsg[2];
    // Stars Deluxe: the last two messages as toasts, newest on top; the older one slides
    // down and dims. Side: 0 none, 1 the player's, 2 the foe's (named first in the text).
    struct Toast { std::string text; u8 side = 0; u16 icon = 0; u16 id = 0; std::string line[2]; };
    static Toast s_toasts[2], s_drawToasts[2];
    static u32 s_effectHidden = 0;   // frames the move marks were hidden (the game disagreed with the type chart)
    static bool s_introDone = false;
    // Stars Deluxe: cinematic moves. When a move is used ("X used Y!") the plates and the party
    // strip step aside so the animation plays on a clean screen; they come back as soon as an HP
    // value moves (the damage is still seen) or with the next command menu. A Z-Move (its
    // "Z-Power" / "full-force" lines) also hides the message toasts until its damage lands, or the next
    // message after its cut-scene.
    static bool s_cinema = false, s_zCinema = false, s_zFullForce = false;
    static std::string s_zEndedBy;   // test (battleui): the line that brought the text back after a Z-Move
    static std::string s_cinemaText;
    static u32 s_cinemaGauge = 0, s_cinemaFrames = 0;
    static bool s_cinemaToastsOff = false, s_cinemaMenuWas = false;
    static u32 s_cinemaReveal = 0;
    // Frames since an HP or EXP gauge last moved while the HUD was stepped aside, and the EXP
    // seen then: a new move line hides the HUD only once the bars have been still a moment
    // (tester, Mac: the HP drain and the EXP gain were never seen).
    static u32 s_cinemaStill = 1000;
    static s32 s_cinemaExp = -1;
    static const u32 CinemaSettle = 60;   // 1 s after the bars stop moving
    static u8 s_toastCount = 0, s_drawToastCount = 0;
    static u16 s_toastSeq = 0;
    static bool s_msgDirty = false;
    static UI::Layer s_msgLayer;
    // Stars Deluxe: shown as a toast at the top left, out of the middle of the battlefield
    // and clear of the foe's plate (from x 236), rewrapped to its width, up to three lines.
    static constexpr UI::Rect MsgArea = { 8, 8, 202, 108 };

    // Up to three lines; whatever is left joins the last one (DrawText then cuts it).
    static std::vector<std::string> WrapMessage(const std::string &text, s32 width)
    {
        namespace T = UI::Theme;
        std::vector<std::string> lines = T::WrapText(text, width, T::TextSize::Small, 64);
        if (lines.size() > 3)
        {
            for (size_t i = 3; i < lines.size(); i++) lines[2] += " " + lines[i];
            lines.resize(3);
        }
        return lines;
    }
    // Whether a message has anything to show: the game clears its box to spaces (or a
    // no-break space) between messages, and before the first one the box holds its layout
    // placeholder, full-width "１２３４５６７８…". An empty toast is only a coloured bar.
    static bool Inked(const std::string &text)
    {
        if (text.compare(0, 9, "\xEF\xBC\x91\xEF\xBC\x92\xEF\xBC\x93") == 0)
            return false;
        for (size_t i = 0; i < text.size(); i++)
        {
            const u8 c = (u8)text[i];
            if (c <= 0x20) continue;
            if (c == 0xC2 && i + 1 < text.size() && (u8)text[i + 1] == 0xA0) { i++; continue; }
            if (c == 0xE3 && i + 2 < text.size() && (u8)text[i + 1] == 0x80 && (u8)text[i + 2] == 0x80) { i += 2; continue; }
            return true;
        }
        return false;
    }
    static bool HasInk(const std::string &text)
    {
        // The game's command prompt ("What will Blastoise do?"): the HD commands ask that
        // already; as a message it stayed on screen through the turn (doubles).
        if (text.compare(0, 10, "What will ") == 0)
            return false;
        return Inked(text);
    }
    // The same prompt in any language: the lines the game's box held while its command menu was up
    // (the last seen; PublishPlates, plugin thread only). The words above are English only: in the
    // other languages the prompt stayed up as a message through the turn (picture review, German).
    // The two most recent (doubles ask for each in turn), not filed by who is choosing.
    static Screens::Wire::PromptMemory s_prompt;
    static bool GamePrompt(const std::string &line1, const std::string &line2)
    {
        return s_prompt.Has(line1, line2);   // only inked text is kept
    }
    // The player's Pokemon in battle (the first one, or two in doubles, of the battle-order party), as the
    // prompt names them: never an Egg, never one on the bench; under Illusion the name it shows as too.
    static void PromptMons(Screens::Wire::PromptMon out[2])
    {
        const int count = std::min<int>(std::min<int>(2, std::max<int>(1, s_snap.ownInBattle)), s_snap.partyCount);
        for (int i = 0; i < count; i++)
        {
            const PartyExtra &e = s_extra[i];
            if (!e.valid || e.egg) continue;
            out[i].name = e.nickname;
            if (e.viewSpecies != 0) out[i].shownAs = e.viewName;
        }
    }
    // Only the prompt is remembered, never the turn's last message still in the box: it stays the same
    // for a few frames with the command menu up, names one of the player's two Pokemon in battle, and
    // asks (ends in ? or the full-width ？ in every language), or names the one choosing and was not
    // already in the box before the menu opened (`sinceMenu`): a fond Pokemon's prompt ends in ! or .
    static bool IsPrompt(const std::string &line1, const std::string &line2, bool sinceMenu)
    {
        Screens::Wire::PromptMon mons[2];
        PromptMons(mons);
        const int chooser = s_snap.ownInBattle > 1 ? (s_snap.choosing & 1) : 0;
        return Screens::Wire::IsCommandPrompt(line1 + " " + line2, mons, 2, chooser, sinceMenu);
    }
    static std::string s_promptSeen[2];
    static int s_promptFrames = 0;
    // The text that stood steady in the box while the command menu was not up (the turn's last message):
    // text still there with the menu up was not written for it.
    static std::string s_boxBefore[2], s_boxSeen[2];
    static int s_boxFrames = 0;
    static constexpr int PromptSteady = 4;
    // A message to show: ink, and not the game's command prompt.
    static bool Shows(const std::string &line1, const std::string &line2, const std::string &all)
    {
        return HasInk(all) && !GamePrompt(line1, line2);
    }
    static UI::Layer s_plateLayer[PlateCount];
    static bool s_twoOwn = false;   // doubles with both Pokemon the player's (not Multi or Royal)
    static bool s_plateMinimal[PlateCount] = {};     // the area each layer was set up with
    static UI::Rect s_plateArea[PlateCount] = {};
    // Recording layers never write their buffer (the plates are only drawn while the host
    // draws), so all four share one; Setup only checks its size.
    // The foe's plate also carries its types and both plates their stat changes, so the
    // separate "Foe:" window is not needed in HD.
    // The player's plate carries a portrait and the party strip: wider and taller.
    // The foe's plates are a little wider than before: their icon takes the left end.
    // Slimmer since 17 Dec (owner: the HUD covered too much of the battle): the player's card is
    // drawn from the bottom of its area up (party strip, then the card), your second Pokemon's
    // plate grows up from its area's bottom, the foe's down from the top.
    static constexpr UI::Rect PlateArea[PlateCount] = { { 8, 152, 188, 82 }, { 224, 6, 168, 50 },
                                                        { 8, 110, 160, 50 }, { 224, 48, 168, 50 } };
    // A link battle: the game's MATCH TIME / MOVE TIME clock sits at the left (layer y ~120-168),
    // where your second plate goes; there it sits above the clock, under the message card.
    static constexpr UI::Rect LinkAllyArea = { 8, 60, 160, 50 };
    static volatile bool s_linkHud = false;

    // Test (`hudshare`): the panels each HUD layer drew last (plates 0-3, the message card 4), in
    // layer units, and the battle_size scale they were drawn at: the share of the screen they cover.
    static constexpr int HudLayers = PlateCount + 1;
    static UI::Rect s_hudRects[HudLayers][8];
    static u8 s_hudCount[HudLayers] = {};
    static float s_hudScale[HudLayers] = {};
    static int s_hudLayer = -1;      // the layer being drawn now (-1: the Caught! card and others)
    static void HudNote(const UI::Rect &r)
    {
        if (s_hudLayer >= 0 && s_hudLayer < HudLayers && s_hudCount[s_hudLayer] < 8)
            s_hudRects[s_hudLayer][s_hudCount[s_hudLayer]++] = r;
    }

    // [battle] battle_size = small: the layer drawn at 80 % toward its own screen corner (the
    // corner nearest its middle), so plates stay at the edges and nothing grows into the field.
    // Host-drawn layers only (OpScale); the plugin's own 1x drawing stays as it is.
    // Test / footage switch: the old full coloured type badges (`typebadges full|quiet`).
    static volatile bool s_fullTypeBadges = false;
    bool BattleScreenFullTypeBadges(void) { return s_fullTypeBadges; }
    void BattleScreenSetFullTypeBadges(bool on) { s_fullTypeBadges = on; s_platesDirty = true; }
    static constexpr float SmallBattleScale = 0.8f, ExtraSmallBattleScale = 0.65f;
    // The HUD's scale toward each corner: Small 80 %, Extra Small 65 % (owner, 4 Dec); 1 otherwise.
    static float BattleScale(void)
    {
        const BattleSize size = GetSettings().battleSize;
        return size == BattleSize::Small ? SmallBattleScale : size == BattleSize::ExtraSmall ? ExtraSmallBattleScale : 1.0f;
    }

    // Taps on the battle menu (phones, Mac; host flag 8): the game's touch screen spans the
    // picture there, so taps are hidden from the game (its Run button sat under our "Pokemon")
    // and, on the command and move diamond (BattleMenuDraw.cpp: up Fight / the first move, right
    // Bag, down Run, left Pokemon), a tap on a plate presses its direction and then A, as the
    // d-pad and A would; off the plates it does nothing. battle_size = small draws the layer at 80 %
    // toward its bottom-right corner: the tap is scaled back first.
    static bool s_battleTakesTaps = false;
    // The corner a small battle layer shrinks toward. Edge and Honeycomb on a slice host draw on
    // the whole 16:9 picture (OpWide), whose sides lie 40/3 px past the layer's: their bleeds
    // shrink toward the real screen edge, not the layer's (20 Dec).
    static float ScalePivotX(const UI::Rect &area, bool styled)
    {
        const float px = area.x + area.w / 2 < 200 ? (float)area.x : (float)area.Right();
        if (styled && UI::Record::HostDrawsSlices())
        {
            if (px <= 0.f) return -40.f / 3.f;
            if (px >= 400.f) return 400.f + 40.f / 3.f;
        }
        return px;
    }
    static float EdgeDock(bool styled, UI::StyleD::Look look, bool left);
    bool BattleScreenTakesTaps(void) { return s_battleTakesTaps; }
    // The button prompts the menu drew last ("B Back", "A Use"...), for taps and clicks (testers,
    // 5 Dec: some showed "B Back" but couldn't be clicked). Layer coordinates, before scaling.
    static Mutex s_promptLock;
    static std::vector<UI::Theme::PromptHit> s_battlePrompts;
    // The HD level-up card is up: a tap or click dismisses it, as A does (testers, 5 Dec).
    static volatile bool s_levelCardUp = false;
    static u32 BattleTapKeys(bool inBattle, Screens::BattlePage page, bool bar, bool description, const UI::Rect &area,
                             Screens::BattleMenu &menu, const Screens::BattleSnapshot &snap)
    {
        static bool s_was = false;
        static u32 s_pendingA = 0;
        static u8 s_pendingRow = 0;         // ... for this entry (a move: this one): the A is for what was tapped, or it doesn't go
        static u16 s_pendingMove = 0;       // 0 on the commands
        // The game's own bottom screen shown large (L + R twice): clicks and the cursor's ZL tap go
        // to it, as in the Pokedex. A player (beta.19, 13 Dec) could not press the game's Ultra
        // Burst button there, nor with the cursor, because battle hid every tap from the game.
        // The same for the corner panel on a page only the game has (where a caught Pokemon goes): it opens by itself there,
        // and a tap on the picture is a tap on that panel then.
        const bool gamePanel = page == Screens::BattlePage::Game && GetPanelMode() == PanelMode::Panel && !s_levelCardUp;
        const bool flag = UI::Record::HostActive() && UI::Record::HostTapsOnPicture()
                          && GetPanelMode() != PanelMode::Full && !gamePanel;
        const bool diamond = flag && inBattle && bar && !description
                             && (page == Screens::BattlePage::Command || page == Screens::BattlePage::Moves);
        const bool party = flag && inBattle && bar && page == Screens::BattlePage::Party;
        const bool bag = flag && inBattle && bar && page == Screens::BattlePage::Bag;
        const bool target = flag && inBattle && (bar || menu.StyledPage()) && page == Screens::BattlePage::Target;   // D / E: any layout
        // The switch prompt, and "Use next Pokemon?" in its window (Current look, a host without slices); any layout.
        const bool question = page == Screens::BattlePage::Question && !menu.StyledPage();
        const bool sw = flag && inBattle && (page == Screens::BattlePage::SwitchPrompt || question);
        // The D/E command and move pages take taps on their own buttons (any layout).
        const bool styled = flag && inBattle && (!description || menu.InfoCard()) && menu.StyledPage()
                            && (page == Screens::BattlePage::Command || page == Screens::BattlePage::Moves
                                || page == Screens::BattlePage::Question);
        // The D / E Bag and Pokemon list too. They find their own size (no scaling back below).
        const bool panel = flag && inBattle && menu.PanelPage()
                           && (page == Screens::BattlePage::Party || page == Screens::BattlePage::Bag);
        const bool level = flag && inBattle && s_levelCardUp;
        // The D / E helper over the game's own screens: its A and B chips go to the game.
        const bool helper = flag && inBattle && menu.HelperPage();
        static u32 s_helperWait = 0;        // the second tap of a double tap would answer the next question
        if (s_helperWait > 0) s_helperWait--;
        s_battleTakesTaps = diamond || party || bag || target || sw || styled || panel || level || helper;
        CursorHideTouch(2, flag && inBattle);
        u32 keys = 0;
        // The game has already gone on (the menu turns its page in this same frame): an A for the commands would answer in the Bag.
        const bool gone = snap.menu == Screens::GameMenu::Bag || snap.menu == Screens::GameMenu::Pokemon || snap.menu == Screens::GameMenu::PokemonPage
                          || snap.menu == Screens::GameMenu::Question || snap.menu == Screens::GameMenu::Target;
        if (s_pendingA > 0 && --s_pendingA == 0 && diamond && !gone && menu.Cursor() == s_pendingRow
            && s_pendingMove == (menu.ViewPage() == Screens::BattlePage::Moves ? snap.moves[s_pendingRow].move : 0))
            keys |= Screens::BattleKeys::A;
        u32 tx = 0, ty = 0;
        const bool touching = CaptureRealTouch(tx, ty);
        const bool began = touching && !s_was;
        s_was = touching;
        // The second tap of a double tap is not for what the first one opened: BAG, twice, was the Bag and then the ball under the
        // finger. The command and move pages have their own rule (TapStyled), and nobody has to wait there.
        static TapGuard s_guard;
        static bool s_late = false;         // the finger that is down landed too soon for this page
        // The command and move pages: the page drawn and the time of the last plate tap that went (see the plates below).
        static s32 s_plateView = -1;
        static u32 s_plateMs = 0;
        if (!flag || !inBattle) { s_guard.Forget(); s_plateView = -1; }
        const u32 nowMs = (u32)osGetTime();
        const bool settled = s_guard.Settled((u32)page | (snap.bagPick ? 256u : 0u) | (menu.PopupOpen() ? 512u : 0u) | (menu.SummaryOpen() ? 1024u : 0u),
                                             nowMs);
        // From the picture to the menu's own drawing, before its scaling.
        float ox = 0.f, oy = 0.f;
        const auto toMenu = [&](float x, float y) {
            ox = x; oy = y;
            if (BattleScale() < 1.0f && !panel)
            {
                const float px = ScalePivotX(area, s_drawStyled);   // the corner the drawing used, on every page
                const float py = (float)area.y + area.h / 2 < 120 ? (float)area.y : (float)area.Bottom();
                ox = px + (ox - px) / BattleScale();
                oy = py + (oy - py) / BattleScale();
            }
            oy += menu.Lift() / BattleScale();
            ox -= EdgeDock(styled || sw || (target && menu.StyledPage()), Screens::SwitchPromptLook(snap.uiStyle), false);
        };
        // The Bag's list: a tap comes when the finger is lifted, and a drag scrolls (ListDrag.hpp).
        static ListDrag s_bagDrag;
        const bool list = bag || (panel && page == Screens::BattlePage::Bag);
        bool tapped = began;
        float tapX, tapY;
        TouchToLayer(tx, ty, tapX, tapY);
        const ListDrag::Touch t = s_bagDrag.Step(list && !InputModalBlocks(), touching, tapX, tapY,
                                                 (u32)snap.bagPocket | (snap.bagPick ? 256u : 0u) | (u32)snap.bagItemCount << 9,
                                                 (u32)menu.BagCursor() | (u32)menu.BagTop() << 8);
        // Same count/cursor/pocket does not mean the same items. Remember exact
        // ordered IDs until lift; returning to a previous order does not re-arm it.
        static u16 bagDownIds[64] = {};
        static unsigned bagDownCount = 0, bagUpFrames = 0;
        static bool trackingBag = false, sameBag = false;
        if (t.began)
        {
            trackingBag = list && !snap.bagPick;
            sameBag = trackingBag && snap.bagItemCount <= 64;
            bagDownCount = snap.bagItemCount;
            if (sameBag)
                for (unsigned i = 0; i < bagDownCount; ++i) bagDownIds[i] = snap.bagItems[i].id;
        }
        if (trackingBag && sameBag)
        {
            sameBag = list && !snap.bagPick && snap.bagItemCount == bagDownCount;
            for (unsigned i = 0; sameBag && i < bagDownCount; ++i)
                sameBag = snap.bagItems[i].id == bagDownIds[i];
        }
        const bool allowBagLift = !trackingBag || sameBag;
        if (trackingBag)
        {
            bagUpFrames = touching ? 0u : bagUpFrames + 1u;
            if (!list || bagUpFrames >= ListDrag::LiftFrames) trackingBag = false;
        }
        // On the Bag's list by the drag's own reading of the finger: a touch lost for a frame is still the same one there.
        if (list ? t.began : began) s_late = page == Screens::BattlePage::Command || page == Screens::BattlePage::Moves ? gone : !settled;
        if (list)
        {
            if (t.began)
            {
                toMenu(tapX, tapY);
                UI::Theme::Button button;
                s_promptLock.Lock();
                const bool onPrompt = UI::Theme::HitPrompt(s_battlePrompts, (s32)ox, (s32)oy, button);
                s_promptLock.Unlock();
                if (!onPrompt) s_bagDrag.Rows(menu.DragPitch((s32)ox, (s32)oy, snap) * (panel ? 1.f : BattleScale()));
            }
            if (t.rows != 0 && !menu.DragBag(t.rows, snap)) s_bagDrag.AtEnd();
            tapped = t.tap && t.sure && allowBagLift;
            tapX = t.x; tapY = t.y;
        }
        // styled too: with a battle layout other than bar its taps were taken from the game but
        // never reached TapStyled, so a tap on a D/E move plate did nothing (a player's report).
        if (!(diamond || party || bag || target || sw || styled || panel || level || helper) || !tapped || s_late || s_pendingA > 0)
            return keys;
        if (helper)
        {
            float hx, hy;
            TouchToLayer(tx, ty, hx, hy);       // it finds its own size and side: nothing to scale back
            UI::Theme::Button button;
            s_promptLock.Lock();
            const bool onPrompt = UI::Theme::HitPrompt(s_battlePrompts, (s32)hx, (s32)hy, button);
            s_promptLock.Unlock();
            if (onPrompt && s_helperWait == 0 && (button == UI::Theme::Button::A || button == UI::Theme::Button::B))
            {
                OneScreen::ButtonsPress(button == UI::Theme::Button::A ? Key::A : Key::B, 4);
                s_helperWait = 20;
            }
            if (onPrompt) return keys;
        }
        if (level && !(diamond || party || bag || target || sw || styled || panel))
        {
            OneScreen::ButtonsPress(Key::A, 4);   // the game's own level-up panel: A closes it
            return keys;
        }
        toMenu(tapX, tapY);
        {
            // A drawn button prompt first: B Back, A Use, L / R... But on the command and move plates a drawn plate under
            // the finger is that plate: a prompt's few px of slack (HitPrompt) are not. B Back sits in the corner left of
            // the bottom move, and its slack took the near ends of the bottom and left moves (battle_taps_test PLATES).
            const bool platePage = diamond && !(party || bag || target || sw || styled || panel);
            const bool movesPage = menu.ViewPage() == Screens::BattlePage::Moves;
            const int plateAt = platePage ? Screens::BattleChoiceAt(movesPage, ox, oy) : -1;
            const bool onPlate = plateAt >= 0 && (movesPage ? plateAt < snap.moveCount : plateAt != 1 || BattleHasBag(snap.kind, snap.battleType));
            UI::Theme::Button button = UI::Theme::Button::A;
            s_promptLock.Lock();
            const bool onPrompt = !onPlate && UI::Theme::HitPrompt(s_battlePrompts, (s32)ox, (s32)oy, button);
            s_promptLock.Unlock();
            if (onPrompt)
            {
                using UI::Theme::Button;
                return keys | (button == Button::A ? Screens::BattleKeys::A : button == Button::B ? Screens::BattleKeys::B
                               : button == Button::L ? Screens::BattleKeys::L : button == Button::R ? Screens::BattleKeys::R
                               : button == Button::X ? (1u << 10) : button == Button::Y ? (1u << 11) : 0u);
            }
        }
        if (panel ? page == Screens::BattlePage::Party : party)
            return keys | menu.TapParty((s32)ox, (s32)oy, snap);
        if (panel || bag)
            return keys | menu.TapBag((s32)ox, (s32)oy, snap);
        if (target)
            return keys | menu.TapTarget((s32)ox, (s32)oy, snap);
        if (sw)
            return keys | (question ? menu.TapQuestion((s32)ox, (s32)oy, snap) : menu.TapSwitchPrompt((s32)ox, (s32)oy, snap));
        if (styled)
            return keys | menu.TapStyled((s32)ox, (s32)oy, snap);
        const bool moves = menu.ViewPage() == Screens::BattlePage::Moves;     // as drawn: the list is up before the game's
        if (moves ? !menu.RowsAsDrawn(snap) : menu.Peeking()) return keys;      // Peeking: the Bag or the Pokemon list is drawn already
        // The plate under the finger, by the rectangles the plates are drawn with (BattleMenuDraw.cpp BattleChoicePlate).
        // By the nearest direction from the cross's centre, the end of a wide plate was the plate beside it (the end of
        // the first move used the second), and empty corners and the "L Info" hint picked something too.
        // The second tap of a double tap on FIGHT: the moves are drawn already (they take taps, above) and the Fight plate
        // lies over the first, second and fourth moves, so it sent a move. A plate tap that turned the page holds the plates
        // for PlateTwiceMs (300 ms, the double-tap time Android counts); the same page (a tap that did nothing yet) still
        // takes the next one.
        static constexpr u32 PlateTwiceMs = 300;
        if (s_plateView >= 0 && s_plateView != (s32)menu.ViewPage() && nowMs - s_plateMs < PlateTwiceMs)
            return keys;
        const int at = Screens::BattleChoiceAt(moves, ox, oy);
        if (at < 0)
            return keys;
        // Nothing is drawn at a place without a move (one to three of them) or without a Bag: a tap there did no
        // direction, and its A used the move that was chosen.
        static const Screens::BattleCommand commands[] = { Screens::BattleCommand::Fight, Screens::BattleCommand::Bag,
                                                           Screens::BattleCommand::Run, Screens::BattleCommand::Pokemon };
        const u8 place = (u8)at;     // up, right, down, left
        if (moves ? place >= snap.moveCount : commands[place] == Screens::BattleCommand::Bag && !BattleHasBag(snap.kind, snap.battleType))
            return keys;
        s_pendingRow = moves ? place : (u8)commands[place];
        s_pendingMove = moves ? snap.moves[place].move : (u16)0;
        static const u32 toward[] = { Screens::BattleKeys::Up, Screens::BattleKeys::Right, Screens::BattleKeys::Down, Screens::BattleKeys::Left };
        keys |= toward[place];
        s_pendingA = 3;      // the direction first (it moves the cursor), A a few frames later
        s_plateView = (s32)menu.ViewPage();
        s_plateMs = nowMs;
        return keys;
    }
    // Edge's plates, moves, commands and messages bleed off the picture's sides. On one wider than 16:9
    // (Screen Shape Fill on a phone, 21:9) those lie further out: move the layer there (a player, S24
    // Ultra, saw the X menu's open side). Layer px, before Battle Size's scale. Honeycomb floats.
    static float EdgeDock(bool styled, UI::StyleD::Look look, bool left)
    {
        if (!styled || look != UI::StyleD::Look::D || !UI::Record::HostDrawsSlices()) return 0.f;
        return (left ? -1.f : 1.f) * UI::Design::Side() / 4.5f / BattleScale();
    }
    static void ScaleBattleLayer(UI::Canvas &canvas, const UI::Rect &area, float more = 1.0f)
    {
        const float scale = BattleScale() * more;
        if (!canvas.Recording() || scale >= 1.0f)
            return;
        const float px = ScalePivotX(area, s_drawStyled);
        const float py = area.y + area.h / 2 < 120 ? (float)area.y : (float)area.Bottom();
        UI::Record::Scale(canvas.RecordSlot(), scale, px, py);
    }
    // Plate i under the Bag or Pokemon page (`covered`). Bar's pages are docks on the right: only the foe's plates (also on the
    // right) go under them, the player's stay in view. Classic's and Rail's are the whole screen: no plate (the player's lay over
    // the Bag's hint row, Thor 25 Dec). The D / E panel (`panel`): every plate stays, the foe's step aside elsewhere.
    [[maybe_unused]] static bool PlateUnderPage(int i, bool covered, bool panel, BattleLayout layout)
    {
        return covered && !panel && (layout != BattleLayout::Bar || i == 1 || i == 3);
    }
    static constexpr u16 HpTag = 100, StripTag = 120, ExpTag = 130, HpMs = 750;
    // Battle HUD glass: lighter than menu surfaces, so the battlefield shows through.
    static constexpr UI::Color HudGlass = UI::Rgb(0x0E, 0x1B, 0x2E, 0xA8);

    // Stars Deluxe (4 Dec, owner: Alola-ify the battle UI, cohesive with the X menu): a plate's
    // glass deepens from navy to a deep lagoon, with a soft shine along its top and a faint
    // monstera leaf behind the Pokemon's icon, clipped to the plate (as on the X menu's buttons).
    static void AlolaGlass(UI::Canvas &canvas, const UI::Rect &r, s32 radius)
    {
        namespace T = UI::Theme;
        // Owner, 4 Dec: "more like Alola": the menus' bright lagoon, a hibiscus bleeding in at the
        // right end and a monstera leaf at the left, clipped to the plate, and a shine on top.
        if (!canvas.Gradient(r, radius, UI::Rgb(0x2A, 0xB3, 0xC9, 0xE8), UI::Rgb(0x16, 0x84, 0xBC, 0xEC), UI::Rgb(0x15, 0x4F, 0x99, 0xF0)))
        {
            canvas.FillRoundRect(r, radius, HudGlass);
            return;
        }
        const UI::Rect saved = canvas.GetClip();
        canvas.SetRoundClip(r, radius);
        const float h = (float)r.h;
        T::DrawHibiscus(canvas, r.Right() - h * 0.15f, r.y + h * 0.75f, h * 0.95f, 0.35f, UI::Rgb(0xFF, 0xFF, 0xFF, 0x48), UI::Rgb(0xFF, 0xFF, 0xFF, 0x3A));
        T::DrawMonstera(canvas, r.x - h * 0.10f, r.Bottom() + h * 0.10f, h * 0.95f, -0.85f, UI::Rgb(0xA6, 0xF4, 0xEA, 0x48), UI::Rgb(0, 0, 0, 0));
        canvas.FillRoundRect(UI::Rect{ r.x + radius / 2, r.y + 1, r.w - radius, std::max<s32>(3, r.h * 2 / 5) }, radius / 2, UI::Rgb(0xFF, 0xFF, 0xFF, 0x1C));
        canvas.SetClip(saved);
    }

    // The Pokemon's picture in a round medallion: a white ring, a deep sea centre with a shine.
    static void Medallion(UI::Canvas &canvas, float cx, float cy, float r)
    {
        namespace T = UI::Theme;
        T::FillCircle(canvas, cx, cy + 1.2f, r + 0.5f, UI::Rgb(0x05, 0x0C, 0x18, 0x70));
        T::FillCircle(canvas, cx, cy, r, UI::Rgb(0xFF, 0xFF, 0xFF, 0xF2));
        T::FillCircle(canvas, cx, cy, r - 2.0f, UI::Rgb(0x0E, 0x2E, 0x52));
        T::FillCircle(canvas, cx, cy - r * 0.18f, r - 4.5f, UI::Rgb(0x1B, 0x4E, 0x80));
    }

    // Stat changes as small chips ("SpA-6", "Atk+2"): blue for a rise, coral for a drop; a
    // grey "+N" when more than fit.
    static void DrawStageChips(UI::Canvas &canvas, const std::string &stages, const UI::Rect &r)
    {
        namespace T = UI::Theme;
        std::vector<std::string> tokens;
        size_t at = 0;
        while (at < stages.size())
        {
            size_t end = stages.find(' ', at);
            if (end == std::string::npos) end = stages.size();
            if (end > at) tokens.push_back(stages.substr(at, end - at));
            at = end + 1;
        }
        T::TextStyle text;
        text.size = T::TextSize::Small;
        text.color = T::WindowText;
        text.align = UI::Align::Center;
        s32 x = r.x;
        for (size_t i = 0; i < tokens.size(); i++)
        {
            const s32 w = T::MeasureText(tokens[i], T::TextSize::Small) + 8;
            const std::string more = "+" + std::to_string(tokens.size() - i);
            const s32 moreW = T::MeasureText(more, T::TextSize::Small) + 8;
            const bool last = i + 1 == tokens.size();
            if (x + w > r.Right() || (!last && x + w + 3 + moreW > r.Right()))
            {
                canvas.FillRoundRect(UI::Rect{ x, r.y, moreW, 13 }, 6, UI::Rgb(0x5A, 0x68, 0x80, 0xE0));
                T::DrawPillText(canvas, more, UI::Rect{ x, r.y, moreW, 13 }, text);
                return;
            }
            const bool drop = tokens[i].find('-') != std::string::npos;
            canvas.FillRoundRect(UI::Rect{ x, r.y, w, 13 }, 6, drop ? UI::Rgb(0xC8, 0x4B, 0x4B, 0xE6) : UI::Rgb(0x2E, 0x7D, 0xD1, 0xE6));
            T::DrawPillText(canvas, tokens[i], UI::Rect{ x, r.y, w, 13 }, text);
            x += w + 3;
        }
    }

    static s32 PlateHeight(const Plate &plate, bool player)
    {
        // A status chip under the name pushes the foe's type row down (it ran into the chip and
        // past the plate's edge, seen on the "Caught!" card for a sleeping Necrozma).
        const bool statusRow = !player && PartyStatusName(plate.status)[0] != 0 && !plate.types.empty();
        return (player || plate.types.empty() ? 25 : 36) + (statusRow ? 4 : 0) + (plate.stages.empty() ? 0 : 11);
    }

    static void DrawPlate(UI::Canvas &canvas, const Plate &plate, const UI::Rect &area, bool player)
    {
        namespace T = UI::Theme;
        // The player's plate grows upward from the bottom edge, the foe's downward.
        const s32 height = PlateHeight(plate, player);
        const UI::Rect r = { area.x, player ? area.Bottom() - height : area.y, area.w, height };
        HudNote(r);
        canvas.Shadow(r, 9);
        AlolaGlass(canvas, r, 9);
        canvas.StrokeRoundRect(r, 9, plate.active ? T::SunGold : UI::Rgb(0xFF, 0xFF, 0xFF, 0xB0), plate.active ? 2 : 1);
        // Stars Deluxe: the Pokemon's pixel icon at the left, in a round Alola medallion (beside
        // the name and the bar: the plate is only as tall as those two rows, plus the types).
        s32 left = r.x + 9;
        if (plate.iconReady)
            if (const UI::PokeIcon *icon = UI::Icons::Find(plate.icon))
            {
                const float mr = 11.0f, cx = r.x + 4 + mr, cy = r.y + 12.5f;
                Medallion(canvas, cx, cy, mr);
                UI::DrawPokeIconIn(canvas, *icon, UI::Rect{ (s32)cx - 14, (s32)cy - 11, 28, 21 }, 255);
                left = r.x + 30;
            }
        T::TextStyle name;
        name.size = T::TextSize::Small;
        name.color = T::WindowText;
        name.outline = UI::Rgb(0x08, 0x26, 0x46, 0xD0);   // white on the bright lagoon
        const std::string level = LevelText(plate.level);
        // The level as a gold chip, as on the player's card.
        const s32 lvW = T::MeasureText(level, T::TextSize::Small) + 10;
        const UI::Rect chip = { r.Right() - 7 - lvW, r.y + 2, lvW, 12 };
        canvas.FillRoundRect(chip, 6, T::SunGold);
        T::TextStyle lv = name;
        lv.align = UI::Align::Center;
        lv.color = UI::Rgb(0x0E, 0x1B, 0x2E);
        lv.outline = UI::Rgb(0, 0, 0, 0);
        T::DrawText(canvas, level, UI::Rect{ chip.x, chip.y - 1, chip.w, 14 }, lv);
        s32 x = left;
        if (plate.caught)   // the game's caught mark, as a small ball
        {
            canvas.FillRoundRect(UI::Rect{ x, r.y + 4, 8, 8 }, 4, T::Coral);
            canvas.FillRect(UI::Rect{ x, r.y + 7, 8, 2 }, T::WindowText);
            x += 11;
        }
        // The name first: the HA pill only when the whole name still fits ("Ty..." on a doubles
        // plate otherwise); gender and shiny always.
        const s32 nameRoom = chip.x - 4 - (plate.gender < 2 ? 14 : 0) - (plate.shiny ? 12 : 0) - x;
        const bool showHa = plate.hiddenAbility && T::MeasureText(plate.name, T::TextSize::Small) + 24 <= nameRoom;
        const s32 marks = (plate.gender < 2 ? 14 : 0) + (plate.shiny ? 12 : 0) + (showHa ? 22 : 0);
        // A long name in a small plate ("Blastoise" next to its gender and level) is shrunk to
        // fit, not cut short. (The HD font runs ~10% wider than this measure.)
        const s32 nameBox = chip.x - 4 - marks - x;
        T::TextStyle nameStyle = name;
        nameStyle.fit = T::MeasureText(plate.name, T::TextSize::Small) * 11 / 10 > nameBox;
        const s32 nameW = T::DrawText(canvas, plate.name, UI::Rect{ x, r.y + 1, nameBox, 14 }, nameStyle);
        x += nameW + 4;
        if (plate.gender < 2)
        {
            T::TextStyle g = name;
            g.color = plate.gender == 0 ? UI::Rgb(0x5A, 0xB4, 0xFF) : UI::Rgb(0xFF, 0x7A, 0xA8);
            x += T::DrawText(canvas, plate.gender == 0 ? "\xE2\x99\x82" : "\xE2\x99\x80", UI::Rect{ x, r.y + 1, 12, 14 }, g) + 3;
        }
        if (plate.shiny)
        {
            T::DrawShiny(canvas, x, r.y + 3);
            x += 12;
        }
        if (showHa)
        {
            // Its Hidden Ability, as a small pill (was a marker beside the commands).
            const UI::Rect pill = { x, r.y + 2, 20, 11 };
            canvas.FillRoundRect(pill, 4, T::AccentText);
            T::TextStyle ha;
            ha.size = T::TextSize::Small;
            ha.align = UI::Align::Center;
            ha.color = T::WindowLine;
            T::DrawPillText(canvas, "HA", pill, ha);
        }
        // A status condition takes the left end of the bar's row.
        const char *status = PartyStatusName(plate.status);
        s32 barX = left;
        // The status pill (letters inside, the game's colour), then the Pokérus mark.
        if (status[0] != 0)
            barX += T::DrawStatusPill(canvas, status, barX, r.y + 13) + 4;
        if (const s32 pk = T::DrawPokerusMark(canvas, plate.pokerus, barX, r.y + 13))
            barX += pk + 4;
        // Your side: the HP numbers at the right of the bar's row (they had a row of their own).
        const std::string hpText = std::to_string(plate.hp) + "/" + std::to_string(plate.maxHp);
        const s32 hpW = player ? T::MeasureText(hpText, T::TextSize::Small) * 11 / 10 + 2 : 0;
        const UI::Rect bar = { barX, r.y + 16, r.Right() - 9 - barX - (player ? hpW + 5 : 0), 5 };
        T::DrawHpBar(canvas, bar, plate.hp, plate.maxHp, (u16)(HpTag + (player ? 2 : 1)), HpMs);
        if (player)
        {
            T::TextStyle hp = name;
            hp.align = UI::Align::Right;
            T::DrawText(canvas, hpText, UI::Rect{ r.Right() - 9 - hpW, r.y + 11, hpW, 14 }, hp);
        }
        T::TextStyle note = name;
        note.color = UI::Rgb(0xB8, 0xC4, 0xD6);
        s32 y = r.y + (status[0] != 0 && !player ? 26 : 22);
        if (!player && !plate.types.empty())
        {
            // Stars Deluxe: the types, quietly: a small dot in the type's colour and the name in
            // the plate's muted text (full coloured plates made the battle screen busy, a TikTok
            // comment on 28 Nov). The names as plain text when the ids are not known.
            T::TextStyle typeText = note;
            typeText.size = T::TextSize::Small;
            const bool fullBadges = BattleScreenFullTypeBadges();
            s32 tx = left;
            int drawn = 0;
            for (int t = 0; t < 3; t++)
            {
                const u8 type = plate.typeIds[t];
                bool again = false;
                for (int k = 0; k < t; k++) again = again || plate.typeIds[k] == type;
                if (type >= 18 || again)
                    continue;
                const std::string typeName = Screens::TypeName(type);
                if (fullBadges)
                {   // the pre-28 Nov look, kept for before / after footage (`typebadges full`)
                    const UI::Rect plateRect = { tx, y + 1, 44, 12 };
                    T::DrawTypePlate(canvas, plateRect, type, typeName);
                    tx += plateRect.w + 3;
                    drawn++;
                    continue;
                }
                canvas.FillRoundRect(UI::Rect{ tx, y + 4, 6, 6 }, 3, T::TypeColor(type).light);
                const s32 w = T::MeasureText(typeName, T::TextSize::Small);
                T::DrawText(canvas, typeName, UI::Rect{ tx + 9, y - 1, w + 2, 14 }, typeText);
                tx += 9 + w + 9;
                drawn++;
            }
            if (drawn == 0)
                T::DrawText(canvas, plate.types, UI::Rect{ left, y, r.Right() - 10 - left, 13 }, note);
            y += 13;
        }
        else if (player)
            y = r.y + 23;
        if (!plate.stages.empty())
            DrawStageChips(canvas, plate.stages, UI::Rect{ left, y, r.Right() - 10 - left, 13 });
    }

    // Stars Deluxe: the player's Pokemon as a compact card (portrait, level, name, HP) with
    // the party strip under it, in the spirit of a modern HUD but in our navy and gold.
    static void DrawPlayerPlate(UI::Canvas &canvas, const Plate &plate, const Strip &strip, const UI::Rect &area)
    {
        namespace T = UI::Theme;
        // Slim since 17 Dec: name and level on one row, the HP bar with its numbers beside it and
        // the EXP line under it on the next; the party strip (when shown) at the area's bottom
        // with the card right above it, so nothing floats when the strip steps aside.
        const s32 cardH = 36 + (plate.stages.empty() ? 0 : 13);
        const s32 stripY = area.Bottom() - 24;
        const UI::Rect card = { area.x, (strip.count > 0 ? stripY - 4 : area.Bottom()) - cardH, area.w, cardH };
        HudNote(card);
        canvas.Shadow(card, 10);
        AlolaGlass(canvas, card, 10);
        canvas.StrokeRoundRect(card, 10, plate.active ? T::SunGold : UI::Rgb(0xFF, 0xFF, 0xFF, 0xB0), plate.active ? 2 : 1);
        // Portrait: the game's own icon, crisp pixels, in a round Alola medallion.
        const UI::Rect frame = { card.x + 3, card.y + 3, 30, 30 };
        const float cx = frame.x + frame.w / 2.0f, cy = frame.y + frame.h / 2.0f;
        Medallion(canvas, cx, cy, 14.0f);
        if (plate.iconReady)
            if (const UI::PokeIcon *icon = UI::Icons::Find(plate.icon))
                UI::DrawPokeIconIn(canvas, *icon, UI::Rect{ (s32)cx - 16, (s32)cy - 13, 32, 24 }, 255);
        const s32 x = frame.Right() + 5, right = card.Right() - 7;
        T::TextStyle name;
        name.size = T::TextSize::Small;
        name.color = T::WindowText;
        name.outline = UI::Rgb(0x08, 0x26, 0x46, 0xD0);   // white on the bright lagoon
        // Level chip, gold, at the right of the name row.
        const std::string level = LevelText(plate.level);
        const s32 lvW = T::MeasureText(level, T::TextSize::Small) + 10;
        const UI::Rect chip = { right - lvW, card.y + 3, lvW, 13 };
        canvas.FillRoundRect(chip, 6, T::SunGold);
        T::TextStyle lv = name;
        lv.color = UI::Rgb(0x0E, 0x1B, 0x2E);
        lv.align = UI::Align::Center;
        lv.outline = UI::Rgb(0, 0, 0, 0);
        T::DrawText(canvas, level, UI::Rect{ chip.x, chip.y - 1, chip.w, 14 }, lv);
        s32 nx = x;
        const s32 nameW = T::DrawText(canvas, plate.name, UI::Rect{ nx, card.y + 2, chip.x - 18 - nx, 15 }, name);
        nx += nameW + 3;
        if (plate.gender < 2)
        {
            T::TextStyle g = name;
            g.color = plate.gender == 0 ? UI::Rgb(0x5A, 0xB4, 0xFF) : UI::Rgb(0xFF, 0x7A, 0xA8);
            nx += T::DrawText(canvas, plate.gender == 0 ? "\xE2\x99\x82" : "\xE2\x99\x80", UI::Rect{ nx, card.y + 2, 12, 15 }, g) + 2;
        }
        if (plate.shiny)
            T::DrawShiny(canvas, nx, card.y + 4);
        // Status chip, then the HP bar (drains on the host) with the HP numbers at its right.
        const std::string hpText = std::to_string(plate.hp) + "/" + std::to_string(plate.maxHp);
        const s32 hpW = T::MeasureText(hpText, T::TextSize::Small) * 11 / 10 + 2;
        s32 barX = x;
        const char *status = PartyStatusName(plate.status);
        if (status[0] != 0)
            barX += T::DrawStatusPill(canvas, status, barX, card.y + 18) + 4;
        if (const s32 pk = T::DrawPokerusMark(canvas, plate.pokerus, barX, card.y + 18))
            barX += pk + 4;
        const s32 barW = right - hpW - 6 - barX;
        T::DrawHpBar(canvas, UI::Rect{ barX, card.y + 21, barW, 5 }, plate.hp, plate.maxHp, HpTag, HpMs);
        // EXP: a bright line under the HP bar, filling as the game's own gauge does (3 px: the
        // 2 px line was hard to see, a tester).
        if (plate.exp >= 0 && plate.level < 100)
        {
            const UI::Rect track = { barX, card.y + 28, barW, 3 };
            canvas.FillRect(track, UI::Rgb(0x05, 0x0C, 0x18, 0xE0));
            // Tagged: the bar fills smoothly as EXP comes in (the game fills it over a
            // second or so; this glides between the steps it reads).
            canvas.Tag(ExpTag, 400);
            canvas.FillRect(UI::Rect{ track.x, track.y, std::max<s32>(1, track.w * plate.exp / 1000), track.h }, UI::Rgb(0x3C, 0xC8, 0xFF));
        }
        T::TextStyle hp = name;
        hp.align = UI::Align::Right;
        // Counts down with the bar; a new id per Pokemon, so switching doesn't count across.
        canvas.TagNumber((u16)(400 + plate.species % 400), HpMs);
        T::DrawText(canvas, hpText, UI::Rect{ right - hpW, card.y + 16, hpW, 14 }, hp);
        if (!plate.stages.empty())
            DrawStageChips(canvas, plate.stages, UI::Rect{ x, card.y + 34, right - x, 13 });
        // The party strip: icon and HP per Pokemon, the active one framed in gold. No entries
        // means it is hidden ([battle] party_bar, or the HUD stepping aside): no empty outlines.
        for (int i = 0; i < 6 && strip.count > 0; i++)
        {
            const UI::Rect cell = { area.x + i * 31, stripY, 28, 24 };
            canvas.Group((u16)(60 + i));     // the strip comes in tile by tile
            if (i >= strip.count)
            {
                canvas.StrokeRoundRect(cell, 7, UI::Rgb(0xFF, 0xFF, 0xFF, 0x1C), 1);
                continue;
            }
            HudNote(cell);
            const bool fainted = strip.hp[i] == 0 && !strip.egg[i];
            // Small lagoon tiles, like the card above them.
            if (!canvas.Gradient(cell, 7, UI::Rgb(0x2A, 0xB3, 0xC9, 0xD8), UI::Rgb(0x16, 0x84, 0xBC, 0xE0), UI::Rgb(0x15, 0x4F, 0x99, 0xE8)))
                canvas.FillRoundRect(cell, 7, HudGlass);
            canvas.StrokeRoundRect(cell, 7, i == 0 ? T::SunGold : UI::Rgb(0xFF, 0xFF, 0xFF, 0x90), i == 0 ? 2 : 1);
            if (strip.ready[i])
                if (const UI::PokeIcon *icon = UI::Icons::Find(strip.icon[i]))
                    UI::DrawPokeIconIn(canvas, *icon, UI::Rect{ cell.x + 1, cell.y, 26, 20 }, fainted ? 90 : 255);
            // Fainted: an empty track (the tagged bar keeps a red sliver at 0 for its drain, which
            // read as "almost out" on a Pokémon that already fainted).
            if (!strip.egg[i])
                T::DrawHpBar(canvas, UI::Rect{ cell.x + 3, cell.Bottom() - 4, cell.w - 6, 3 }, strip.hp[i], strip.maxHp[i],
                             fainted ? (u16)0 : (u16)(StripTag + i), HpMs);
            canvas.Group(0);
        }
    }

    // [battle] battle_size = minimal: one slim strip per Pokemon (name, level, HP bar, a status
    // chip; HP numbers on your own side), no types, stat chips or party bar. The text stays
    // the HUD's Small size, the same as the Lv text on the full plates (readable on a 6" screen).
    // Yours stack up from the bottom-left corner, the foe's down from the top-right.
    // A Battle Royal keeps the game's own four corner bars and its score medallions: the full
    // player card covered the player's bar and the green medallion (seen on the Thor, 28 Nov), so
    // a Royal always uses the slim strip, whatever the size setting.
    static volatile bool s_royalHud = false;
    static bool MinimalHud(void) { return GetSettings().battleSize == BattleSize::Minimal || s_royalHud; }
    static constexpr s32 StripW = Screens::Wire::MinimalStripW;
    static constexpr UI::Rect MinimalArea[PlateCount] = { { 8, 204, StripW, 30 }, { 400 - 8 - StripW, 6, StripW, 24 },
                                                          { 8, 170, StripW, 30 }, { 400 - 8 - StripW, 34, StripW, 24 } };
    // In a Royal the strip stops short of the score medallion (bottom middle-left).
    static constexpr UI::Rect RoyalPlayerArea = { 8, 204, Screens::Wire::RoyalStripW, 30 };
    // ... and the message goes under the game's top-left bar: at the top it lay on that foe's name and
    // level (picture review). The bar ends at about y 209 of 1080 (measured on a Royal picture against
    // the flag's own height); the message's card starts 2 px (screen) under it.
    static constexpr float RoyalMsgTop = 209.f / 4.5f + 2.f;
    static UI::Rect PlateAreaFor(int i)
    {
        if (s_royalHud && i == 0) return RoyalPlayerArea;
        if (MinimalHud()) return MinimalArea[i];
        return i == 2 && s_linkHud ? LinkAllyArea : PlateArea[i];
    }

    static void DrawMinimalPlate(UI::Canvas &canvas, const Plate &plate, const UI::Rect &r, bool mine, u16 hpTag)
    {
        namespace T = UI::Theme;
        HudNote(r);
        canvas.Shadow(r, 8);
        AlolaGlass(canvas, r, 8);
        canvas.StrokeRoundRect(r, 8, plate.active ? T::SunGold : UI::Rgb(0xFF, 0xFF, 0xFF, 0xB0), plate.active ? 2 : 1);
        T::TextStyle name;
        name.size = T::TextSize::Small;
        name.color = T::WindowText;
        name.outline = UI::Rgb(0x08, 0x26, 0x46, 0xD0);   // white on the bright lagoon
        const s32 left = r.x + Screens::Wire::StripPad, right = r.Right() - Screens::Wire::StripPad;
        // Level at the right of the name row, in gold text (no chip: the strip stays slim).
        const std::string level = LevelText(plate.level);
        const s32 lvW = T::MeasureText(level, T::TextSize::Small) * 11 / 10 + 2;
        T::TextStyle lv = name;
        lv.color = T::SunGold;
        lv.align = UI::Align::Right;
        T::DrawText(canvas, level, UI::Rect{ right - lvW, r.y + 1, lvW, 14 }, lv);
        // A status condition as a chip right after the name, then Pokerus. The name keeps room for a
        // few letters: short of it (a Royal's strip, Lv.100, a status, Pokerus and a shiny left it -18
        // px) the Pokerus pill goes, then the status pill; a shiny keeps its star (shiny hunters rely on it).
        const char *status = PartyStatusName(plate.status);
        const s32 pkrs = T::PokerusMarkWidth(plate.pokerus);
        const Screens::Wire::StripNameRow row = Screens::Wire::StripNameLayout(
            right - left, lvW, status[0] != 0 ? T::StatusPillWidth(status) + 4 : 0, pkrs ? pkrs + 4 : 0, plate.shiny,
            T::MeasureText(plate.name, T::TextSize::Small) * 11 / 10, T::MeasureText("...", T::TextSize::Small) * 11 / 10);
        T::TextStyle nameStyle = name;
        nameStyle.fit = row.fit;    // shrunk while readable, else cut with "..." (the player card's way)
        // A cut name is cut to 10/11 of its box: the HD font draws it about 10 % wider than measured here.
        s32 nameW = row.textW > 0 ? std::min(row.textW, T::DrawText(canvas, plate.name, UI::Rect{ left, r.y + 1, row.textW, 14 }, nameStyle)) : 0;
        if (row.cut) nameW = std::min(row.nameBox, nameW * 11 / 10);   // where the HD text ends: the marks follow it
        if (plate.shiny)
        {
            T::DrawShiny(canvas, left + nameW + 3, r.y + 3);
            nameW += Screens::Wire::StripShinyW;
        }
        {
            s32 mx = left + nameW + 4;
            if (row.status)
                mx += T::DrawStatusPill(canvas, status, mx, r.y + 1) + 4;
            if (row.pokerus)
                T::DrawPokerusMark(canvas, plate.pokerus, mx, r.y + 1);
        }
        if (!mine)
        {
            T::DrawHpBar(canvas, UI::Rect{ left, r.y + 16, right - left, 4 }, plate.hp, plate.maxHp, hpTag, HpMs);
            return;
        }
        // Yours: the bar and the HP numbers beside it (they count down with the bar).
        const std::string hpText = std::to_string(plate.hp) + "/" + std::to_string(plate.maxHp);
        const s32 hpW = T::MeasureText(hpText, T::TextSize::Small) * 11 / 10 + 2;
        T::DrawHpBar(canvas, UI::Rect{ left, r.y + 20, right - hpW - 6 - left, 4 }, plate.hp, plate.maxHp, hpTag, HpMs);
        T::TextStyle hp = name;
        hp.align = UI::Align::Right;
        canvas.TagNumber((u16)(400 + plate.species % 400), HpMs);
        T::DrawText(canvas, hpText, UI::Rect{ right - hpW, r.y + 14, hpW, 14 }, hp);
    }

    // Game thread (OSD callback), top screen. Returns nothing: recording layers do not
    // write to the framebuffer.
    static void PresentPlates(const UI::Surface &fb)
    {
        if (!UI::Record::HostActive())
        {
            for (UI::Layer &layer : s_plateLayer) layer.Hide();
            s_levelLayer.Hide();
            s_msgLayer.Hide();
            s_caughtLayer.Hide();
            // A card on its way out goes with them: kept, it would have the top screen read
            // for black every frame in every scene until the host draws again. Under the lock
            // the plugin thread hands them over with; busy, the next frame.
            if (!s_drawLock.TryLock())
            {
                s_drawCaughtWas.valid = false;
                s_drawLevelWas.valid = false;
                s_drawLock.Unlock();
            }
            return;
        }
        if (!s_drawLock.TryLock())
        {
            // The "Caught!" plate sat on top of the nickname keyboard (its text field and
            // number row): it steps aside while the keyboard is up.
            const Plate &shownCaught = s_drawCaught.valid ? s_drawCaught : s_drawCaughtWas;
            Screens::CaughtView caughtView;
            Screens::CaughtClock caughtClock;
            const bool styledCaught = s_caughtStyled && UI::Record::HostDrawsSlices();
            if (styledCaught && shownCaught.valid)
            {
                const u64 now = osGetTime();
                caughtView.name = shownCaught.name;
                caughtView.level = shownCaught.level;
                caughtView.gender = shownCaught.gender;
                caughtView.hp = shownCaught.hp;
                caughtView.maxHp = shownCaught.maxHp;
                caughtView.icon = shownCaught.iconReady ? shownCaught.icon : 0;
                caughtView.types[0] = shownCaught.typeIds[0];
                caughtView.types[1] = shownCaught.typeIds[1];
                caughtView.status = shownCaught.status;
                caughtView.pokerus = shownCaught.pokerus;
                caughtView.shiny = shownCaught.shiny;
                caughtView.hiddenAbility = shownCaught.hiddenAbility;
                caughtView.before = shownCaught.caught;
                caughtView.scale = BattleScale();
                caughtClock.reduced = s_caughtReduced;
                if (!s_caughtStill) caughtClock.shown = (float)(now - s_caughtMs) / 1000.f;
                if (!s_drawCaught.valid) caughtClock.closed = s_caughtStill ? 100.f : (float)(now - s_caughtGoneMs) / 1000.f;
            }
            const bool caughtLeaves = styledCaught && !s_drawCaught.valid && s_drawCaughtWas.valid && caughtClock.closed < Screens::CaughtOut;
            if ((!s_drawCaught.valid && !caughtLeaves) || KeyboardShown())
            {
                s_caughtLayer.Hide();
                s_drawCaughtWas.valid = false;
            }
            else if (styledCaught)
            {
                const UI::Rect area = Screens::CaughtBox();
                static UI::Rect s_area = {};
                static bool s_moved = false;
                bool fresh = s_caughtDirty;
                if (!s_caughtLayer.Matches(fb) || area.x != s_area.x || area.y != s_area.y || area.w != s_area.w || area.h != s_area.h
                    || s_caughtLayer.Area().x != area.x)
                {
                    s_caughtLayer.Setup(fb, area, 0, nullptr, 0);
                    s_area = area;
                    fresh = true;
                }
                const bool moving = Screens::CaughtMoving(caughtClock);     // every frame, then once at rest
                if (fresh || moving || s_moved)
                {
                    UI::Canvas canvas = s_caughtLayer.Begin();
                    if (canvas.Recording())
                    {
                        UI::Icons::Lock();
                        Screens::DrawCaught(canvas, caughtView, s_caughtLook == UI::StyleD::Look::E, caughtClock);
                        UI::Icons::Unlock();
                    }
                }
                s_moved = moving;
                s_caughtLayer.Present(fb);
            }
            else
            {
                bool fresh = s_caughtDirty;
                if (!s_caughtLayer.Matches(fb) || s_caughtLayer.Area().x != CaughtArea.x)
                {
                    s_caughtLayer.Setup(fb, CaughtArea, 0, nullptr, 0);
                    fresh = true;
                }
                if (fresh)
                {
                    UI::Canvas canvas = s_caughtLayer.Begin();
                    if (canvas.Recording())
                    {
                        namespace T = UI::Theme;
                        const UI::Rect tag = { CaughtArea.x, CaughtArea.y, 74, 20 };
                        canvas.Group(70);
                        canvas.Shadow(tag, 10);
                        canvas.FillRoundRect(tag, 10, T::SunGold);
                        T::TextStyle text;
                        text.size = T::TextSize::Small;
                        text.color = UI::Rgb(0x0E, 0x1B, 0x2E);
                        text.align = UI::Align::Center;
                        const char *const caught = TR("battle.caught", "Caught!", "Gold tag under the Pok\xC3\xA9mon you just caught. Max 12");
                        T::DrawText(canvas, caught, UI::Rect{ tag.x, tag.y + 2, tag.w, 16 }, T::Fitted(text, caught, tag.w));
                        canvas.Group(71);
                        UI::Icons::Lock();
                        DrawPlate(canvas, s_drawCaught, UI::Rect{ CaughtArea.x, CaughtArea.y + 24, CaughtArea.w, 50 }, false);
                        UI::Icons::Unlock();
                        canvas.Group(0);
                    }
                }
                s_caughtLayer.Present(fb);
            }
            s_caughtDirty = false;
            const bool styledLevel = s_drawStyled && UI::Record::HostDrawsSlices();
            const LevelCard &shownLevel = s_drawLevel.valid ? s_drawLevel : s_drawLevelWas;
            Screens::LevelUpView levelView;
            Screens::LevelUpClock levelClock;
            if (styledLevel && shownLevel.valid)
            {
                const u64 now = osGetTime();
                const auto since = [&](u64 ms) { return ms != 0 ? (float)(now - ms) / 1000.f : 100.f; };
                levelView.name = shownLevel.name;
                levelView.level = shownLevel.level;
                levelView.totals = shownLevel.totals;
                levelView.scale = BattleScale();
                for (int i = 0; i < 6; i++) { levelView.before[i] = shownLevel.before[i]; levelView.gain[i] = shownLevel.gain[i]; }
                levelClock.reduced = s_drawReduced;
                if (!shownLevel.still) { levelClock.shown = since(s_levelMs); levelClock.turned = since(s_levelTurnMs); }
                if (!s_drawLevel.valid) levelClock.closed = shownLevel.still ? 100.f : since(s_levelGoneMs);
            }
            const bool leaving = styledLevel && !s_drawLevel.valid && s_drawLevelWas.valid && levelClock.closed < Screens::LevelUpOut;
            if (!s_drawLevel.valid && !leaving)
            {
                s_levelLayer.Hide();
                s_drawLevelWas.valid = false;
            }
            else if (styledLevel)
            {
                const bool honey = s_drawLook == UI::StyleD::Look::E;
                const UI::Rect area = Screens::LevelUpBox(honey);
                static UI::Rect s_area = {};
                static bool s_moved = false;
                bool fresh = s_levelDirty;
                if (!s_levelLayer.Matches(fb) || area.x != s_area.x || area.y != s_area.y || area.w != s_area.w || area.h != s_area.h)
                {
                    s_levelLayer.Setup(fb, area, 0, nullptr, 0);
                    s_area = area;
                    fresh = true;
                }
                const bool moving = Screens::LevelUpMoving(levelView, levelClock);     // every frame, then once at rest
                if (fresh || moving || s_moved)
                {
                    UI::Canvas canvas = s_levelLayer.Begin();
                    if (canvas.Recording()) Screens::DrawLevelUp(canvas, levelView, honey, levelClock);
                }
                s_moved = moving;
                s_levelLayer.Present(fb);
            }
            else
            {
                bool fresh = s_levelDirty;
                if (!s_levelLayer.Matches(fb) || s_levelLayer.Area().w != LevelArea.w)
                {
                    s_levelLayer.Setup(fb, LevelArea, 0, nullptr, 0);
                    fresh = true;
                }
                if (fresh)
                {
                    UI::Canvas canvas = s_levelLayer.Begin();
                    if (canvas.Recording())
                    {
                        namespace T = UI::Theme;
                        const UI::Rect r = LevelArea;
                        canvas.Shadow(r, 12);
                        canvas.FillRoundRect(r, 12, UI::Rgb(0x0E, 0x1B, 0x2E, 0xF0));
                        canvas.StrokeRoundRect(r, 12, T::SurfaceEdge, 1);
                        T::TextStyle head;
                        head.size = T::TextSize::Small;
                        head.color = T::WindowText;
                        T::DrawText(canvas, s_drawLevel.name, UI::Rect{ r.x + 12, r.y + 6, r.w - 70, 16 }, head);
                        const std::string lv = LevelText(s_drawLevel.level);
                        const s32 lvW = T::MeasureText(lv, T::TextSize::Small) + 10;
                        const UI::Rect chip = { r.Right() - 10 - lvW, r.y + 7, lvW, 14 };
                        canvas.FillRoundRect(chip, 7, T::SunGold);
                        T::TextStyle lvs = head;
                        lvs.align = UI::Align::Center;
                        lvs.color = UI::Rgb(0x0E, 0x1B, 0x2E);
                        T::DrawText(canvas, lv, UI::Rect{ chip.x, chip.y - 1, chip.w, 15 }, lvs);
                        canvas.FillRect(UI::Rect{ r.x + 10, r.y + 26, r.w - 20, 1 }, T::SurfaceEdge);
                        const char *const names[6] = { TR("mon.hp", "HP", "HP label, as the game abbreviates it. Max 3"),
                            TR("mon.stat.atk", "Attack", "Stat name, stats row. Max 12"), TR("mon.stat.def", "Defense", "Stat name, stats row. Max 12"),
                            TR("mon.stat.spa", "Sp. Atk", "Stat name, stats row. Max 12"), TR("mon.stat.spd", "Sp. Def", "Stat name, stats row. Max 12"),
                            TR("mon.stat.spe", "Speed", "Stat name, stats row. Max 12") };
                        const s32 pitch = 19;
                        for (int i = 0; i < 6; i++)
                        {
                            const s32 y = r.y + 31 + i * pitch;
                            if (i % 2 == 0)
                                canvas.FillRoundRect(UI::Rect{ r.x + 6, y - 1, r.w - 12, pitch - 1 }, 6, UI::Rgb(0xFF, 0xFF, 0xFF, 0x10));
                            T::TextStyle label;
                            label.size = T::TextSize::Small;
                            label.color = UI::Rgb(0xA8, 0xB6, 0xCC);
                            T::DrawText(canvas, names[i], UI::Rect{ r.x + 12, y, 70, 16 }, T::Fitted(label, names[i], 70));
                            T::TextStyle value = label;
                            value.color = T::WindowText;
                            value.align = UI::Align::Right;
                            const bool gains = s_drawLevel.add[i] >= 0;
                            T::DrawText(canvas, std::to_string(s_drawLevel.total[i]), UI::Rect{ r.x + 80, y, gains ? 30 : 64, 16 }, value);
                            if (gains)
                            {
                                T::TextStyle plus = value;
                                plus.color = s_drawLevel.add[i] > 0 ? UI::Rgb(0x6C, 0xE0, 0x8E) : UI::Rgb(0x8A, 0x96, 0xA8);
                                T::DrawText(canvas, "+" + std::to_string(s_drawLevel.add[i]), UI::Rect{ r.Right() - 48, y, 38, 16 }, plus);
                            }
                        }
                    }
                }
                s_levelLayer.Present(fb);
            }
            s_levelDirty = false;
            // The D / E plates' entrance (once a battle): every frame while it runs, then once at rest.
            Screens::Hud::Clock plateClock;
            plateClock.shown = s_drawStyled && s_drawHudInMs != 0 ? (float)(osGetTime() - s_drawHudInMs) / 1000.f : 100.f;
            plateClock.reduced = s_drawReduced;
            static bool s_platesMoved = false;
            const bool platesMoving = s_drawStyled && Screens::Hud::PlatesEntering(plateClock);
            const bool platesAnim = platesMoving || s_platesMoved;
            s_platesMoved = platesMoving;
            static float s_asideWas = 0.f;
            const float aside = s_drawStyled ? AsideNow() : 0.f;
            const bool asideMoved = aside != s_asideWas;
            s_asideWas = aside;
            for (int i = 0; i < PlateCount; i++)
            {
                if (!s_drawPlates[i].valid) { s_plateLayer[i].Hide(); s_hudCount[i] = 0; continue; }
                bool fresh = s_platesDirty;
                // The layer's area follows battle_size (minimal strips are smaller, elsewhere) and,
                // for your second plate, a link battle's clock.
                const bool minimal = MinimalHud();
                // [battle] ui_style D / E draws the mockups' plates (singles or doubles),
                // with the party rails; minimal and the Battle Royal keep their strips.
                namespace W = Screens::Wire;
                const bool foeSide = W::PlateIsFoe(i);
                const W::PlateDraw draw = W::PlateDrawFor(s_drawStyled, minimal, foeSide ? s_drawFoeTwo : s_drawMineTwo);
                const bool styledPlate = draw == W::PlateDraw::Single || draw == W::PlateDraw::Double;
                const int railCount = !W::RailWithPlate(i, draw) ? 0 : foeSide ? s_drawFoeRailCount : s_drawMyRailCount;
                // The slim strips in D / E. They stand at the picture's real edges, in their own size at every Battle Size.
                const bool styledStrip = minimal && s_drawStyled && UI::Record::HostDrawsSlices();
                const Screens::Strip strip = i == 0 && s_royalHud ? Screens::Strip::Royal : (Screens::Strip)i;
                Screens::StripClock stripClock;
                stripClock.shown = plateClock.shown;
                stripClock.reduced = plateClock.reduced;
                const UI::Rect own = styledStrip ? Screens::StripBox(strip) : styledPlate ? W::StyledPlateArea(i, draw, railCount > 0, s_drawLook) : PlateAreaFor(i);
                // Aside: the same plate further left, so its layer takes the picture's whole width.
                const bool beside = styledPlate && foeSide && aside > 0.f;
                const UI::Rect area = beside ? UI::Rect{ 0, own.y, 400, own.h } : own;
                const float size = beside ? 1.f + (Screens::BattlePanelPlateSize() - 1.f) * aside : 1.f;
                if ((styledStrip && platesAnim) || (styledPlate && (platesAnim || (foeSide && asideMoved)))) fresh = true;
                // Marks changing: every frame meanwhile, then once at rest.
                Screens::Hud::TrayMotion marks;
                static bool s_marksMoved[PlateCount] = {};
                if (styledPlate && s_drawMarksMs[i] != 0)
                {
                    marks.t = (float)(osGetTime() - s_drawMarksMs[i]) / 1000.f;
                    marks.was = &s_drawMarksWas[i];
                    marks.reduced = s_drawReduced;
                }
                const bool marksMoving = marks.was != nullptr && marks.t < Screens::Hud::TrayMotionTime;
                if (marksMoving || s_marksMoved[i]) fresh = true;
                s_marksMoved[i] = marksMoving;
                if (!s_plateLayer[i].Matches(fb) || s_plateMinimal[i] != minimal || s_plateArea[i].x != area.x
                    || s_plateArea[i].y != area.y || s_plateArea[i].w != area.w
                    || ((styledPlate || styledStrip) && s_plateArea[i].h != area.h) || s_plateDraw[i] != draw)
                {
                    s_plateLayer[i].Setup(fb, area, 0, nullptr, 0);
                    s_plateMinimal[i] = minimal;
                    s_plateArea[i] = area;
                    s_plateDraw[i] = draw;
                    fresh = true;
                }
                if (fresh)
                {
                    UI::Canvas canvas = s_plateLayer[i].Begin();
                    if (!styledStrip) ScaleBattleLayer(canvas, own, size);
                    if (canvas.Recording())
                    {
                        UI::Record::Dock(canvas.RecordSlot(), EdgeDock(styledPlate, s_drawLook, !foeSide));
                        UI::Icons::Lock();
                        s_hudCount[i] = 0;
                        s_hudScale[i] = styledStrip ? 1.0f : BattleScale() * size;
                        s_hudLayer = i;
                        if (styledStrip)
                        {
                            HudNote(area);
                            const Plate &p = s_drawPlates[i];
                            Screens::StripView v;
                            v.name = p.name;
                            v.level = p.level;
                            v.pokerus = p.pokerus;
                            v.hp = p.hp;
                            v.maxHp = p.maxHp;
                            v.lagHp = s_drawWire[i].lagHp;
                            v.status = p.status;
                            v.shiny = p.shiny;
                            v.active = p.active;
                            Screens::DrawStrip(canvas, strip, v, s_drawLook == UI::StyleD::Look::E, stripClock);
                        }
                        else if (minimal)
                            DrawMinimalPlate(canvas, s_drawPlates[i], area, i == 0 || i == 2,
                                             (u16)(HpTag + (i == 0 ? 0 : i == 2 ? 2 : 1)));
                        else if (styledPlate)
                        {
                            HudNote(own);
                            const Screens::Hud::HpPlate plate = W::HudPlate(s_drawWire[i]);
                            const Screens::Hud::Ball *rail = foeSide ? s_drawFoeRail : s_drawMyRail;
                            Screens::Hud::PlateMotion motion = Screens::Hud::PlateMotionAt(plateClock, foeSide, s_drawLook);
                            if (beside)
                            {
                                const float left = aside * Screens::BattlePanelShift(s_drawLook == UI::StyleD::Look::E, BattleScale(), size);
                                motion.dx -= left;
                                motion.railDx -= left;
                            }
                            // E's party gems: the strip's icons (once loaded) and HP, in party order.
                            Screens::Hud::PartyGem gems[6];
                            for (int k = 0; k < s_drawStrip.count && k < 6; k++)
                            {
                                gems[k].present = s_drawStrip.species[k] != 0;
                                gems[k].egg = s_drawStrip.egg[k];
                                gems[k].icon = s_drawStrip.ready[k] ? s_drawStrip.icon[k] : 0;
                                gems[k].hp = s_drawStrip.hp[k];
                                gems[k].maxHp = s_drawStrip.maxHp[k];
                            }
                            if (draw == W::PlateDraw::Double)
                                Screens::Hud::DrawDoublesPlate(canvas, plate, s_drawLook, foeSide, W::DoublesPlateRow[i], rail, railCount,
                                                               1.f, &motion, gems, marks);
                            else if (foeSide)
                                Screens::Hud::DrawFoePlate(canvas, plate, s_drawLook, rail, railCount, 1.f, &motion, marks);
                            else
                                Screens::Hud::DrawPlayerPlate(canvas, plate, s_drawLook, rail, railCount, 1.f, &motion, gems, marks);
                        }
                        else if (i == 0)
                            DrawPlayerPlate(canvas, s_drawPlates[0], s_drawStrip, area);
                        else
                            DrawPlate(canvas, s_drawPlates[i], area, i == 2);
                        s_hudLayer = -1;
                        UI::Icons::Unlock();
                    }
                }
                s_plateLayer[i].Present(fb);
            }
            s_platesDirty = false;

            const bool learnUp = MoveLearnHidesMessages();
            const bool message = s_drawToastCount > 0 && !learnUp;
            // The D / E flag's "message out" after the last message of a turn.
            Screens::Hud::Clock outClock;
            outClock.shown = s_drawFlagOutMs != 0 ? (float)(osGetTime() - s_drawFlagOutMs) / 1000.f : 100.f;
            outClock.reduced = s_drawReduced;
            const bool flagOut = !message && !learnUp && s_drawStyled && s_drawFlagOutMs != 0 && Screens::Hud::MessageOutMoving(outClock);
            if (!message && !flagOut)
            {
                s_msgLayer.Hide();
                s_hudCount[PlateCount] = 0;
            }
            else
            {
                bool fresh = s_msgDirty;
                // With ui_style D / E the message is the mockups' flag (§1 "Message flag"),
                // its layer as big as the widest flag may get (one or two lines).
                namespace W = Screens::Wire;
                // Always capped beside the foe's plate: the plates step aside and back during a turn,
                // and the flag should not change width with them.
                const bool foePlateUp = true;
                float trayLeft = 1920.f;        // the foes' marks, beside their plates
                if (s_drawStyled)
                    for (int i = 0; i < PlateCount; i++)
                        if (W::PlateIsFoe(i) && s_drawPlates[i].valid && s_drawWire[i].valid)
                            trayLeft = std::min(trayLeft, Screens::Hud::TrayLeft(W::HudPlate(s_drawWire[i]), s_drawLook, true,
                                                                                 s_drawFoeTwo ? W::DoublesPlateRow[i] : -1, s_drawFoeRailCount > 0));
                UI::Rect msgArea = MsgArea;
                if (s_drawStyled)
                {
                    Screens::Hud::Flag widest;
                    widest.lines = 2;
                    widest.W = Screens::Hud::FlagBesidePlateW;
                    msgArea = Screens::Hud::FlagBox(widest, s_drawLook);
                }
                // A Battle Royal: everything down by `royalDown` (screen px), the card's top (the flag's box has 4 px
                // round it) to RoyalMsgTop, the layer taller by as much.
                const float royalDown = s_royalHud ? std::max(0.f, RoyalMsgTop - (float)msgArea.y - (s_drawStyled ? 4.f : 0.f)) : 0.f;
                msgArea.h += (s32)std::ceil(royalDown);
                const auto royalNote = [royalDown](UI::Rect r) { r.y += (s32)std::lround(royalDown); return r; };
                Screens::Hud::Clock flagClock;
                flagClock.shown = s_drawStyled && s_drawFlagMs != 0 ? (float)(osGetTime() - s_drawFlagMs) / 1000.f : 100.f;
                flagClock.reduced = s_drawReduced;
                static bool s_flagMoved = false;
                const bool flagMoving = s_drawStyled && (flagOut || Screens::Hud::MessageFlagMoving(flagClock));
                if (flagMoving || s_flagMoved) fresh = true;   // every frame while it slides, then once at rest
                s_flagMoved = flagMoving;
                if (!s_msgLayer.Matches(fb) || msgArea.x != s_msgArea.x || msgArea.y != s_msgArea.y || msgArea.w != s_msgArea.w
                    || msgArea.h != s_msgArea.h)
                {
                    s_msgLayer.Setup(fb, msgArea, s_drawStyled ? 0 : 12, nullptr, 0);
                    s_msgArea = msgArea;
                    fresh = true;
                }
                if (fresh && s_drawStyled)
                {
                    UI::Canvas canvas = s_msgLayer.Begin();
                    ScaleBattleLayer(canvas, s_msgLayer.Area());
                    UI::Record::Dock(canvas.RecordSlot(), EdgeDock(true, s_drawLook, true));
                    if (royalDown > 0.f) UI::Record::Lift(canvas.RecordSlot(), royalDown / BattleScale());
                    if (canvas.Recording())
                    {
                        s_hudCount[PlateCount] = 0;
                        s_hudScale[PlateCount] = BattleScale();
                        const Toast &t = s_drawToasts[0];
                        const W::MessageFlag m = W::MessageRuns(t.line[0], t.line[1], s_drawTalkers);
                        if (m.lines > 0 && HasInk(t.text))
                        {
                            const u16 icon = m.speaker >= 0 ? s_drawTalkers[m.speaker].icon : 0;
                            const Screens::Hud::Flag f = W::LayoutMessageFlag(m, icon, s_drawLook, foePlateUp, trayLeft);
                            s_hudLayer = PlateCount;
                            HudNote(royalNote(Screens::Hud::FlagBox(f, s_drawLook)));
                            s_hudLayer = -1;
                            // The next message of a run swaps from the one before (§2 "next
                            // message"); the last one slides out (§2 "message out").
                            W::MessageFlag before;
                            if (!flagOut && !s_drawFlagEnter && s_drawToastCount > 1 && HasInk(s_drawToasts[1].text))
                                before = W::MessageRuns(s_drawToasts[1].line[0], s_drawToasts[1].line[1], s_drawTalkers);
                            if (flagOut)
                                Screens::Hud::DrawMessageOut(canvas, f, s_drawLook, outClock);
                            else if (before.lines > 0)
                            {
                                const u16 was = before.speaker >= 0 ? s_drawTalkers[before.speaker].icon : 0;
                                Screens::Hud::DrawMessageSwap(canvas, W::LayoutMessageFlag(before, was, s_drawLook, foePlateUp, trayLeft), f,
                                                              s_drawLook, flagClock);
                            }
                            else
                                Screens::Hud::DrawMessageFlag(canvas, f, s_drawLook, flagClock, s_drawFlagEnter);
                        }
                    }
                }
                else if (fresh)
                {
                    UI::Canvas canvas = s_msgLayer.Begin();
                    ScaleBattleLayer(canvas, s_msgLayer.Area());
                    if (royalDown > 0.f) UI::Record::Lift(canvas.RecordSlot(), royalDown / BattleScale());
                    if (canvas.Recording())
                    {
                        namespace T = UI::Theme;
                        UI::Icons::Lock();
                        s_hudCount[PlateCount] = 0;
                        s_hudScale[PlateCount] = BattleScale();
                        // One card since 17 Dec (owner: two stacked cards covered the field): the
                        // newest message only, as wide as its text, its side shown by the edge
                        // colour (the Pokemon's icon is on its plate already).
                        if (s_drawToastCount > 0 && HasInk(s_drawToasts[0].text))
                        {
                            const Toast &t = s_drawToasts[0];
                            const s32 textX = 14;
                            const std::vector<std::string> lines = WrapMessage(t.text, MsgArea.w - textX - 8);
                            const s32 n = (s32)lines.size();
                            s32 widest = 0;
                            for (const std::string &line : lines)
                                widest = std::max<s32>(widest, T::MeasureText(line, T::TextSize::Small) * 11 / 10);
                            const s32 h = n * 14 + 6;
                            const UI::Rect box = { MsgArea.x, MsgArea.y, std::min<s32>(MsgArea.w, textX + widest + 14), h };
                            // Seven tags a toast (box, edge, bar, icon, three lines), in the
                            // 300..539 range the toasts have always used.
                            const u16 tag = (u16)(300 + (t.id % 34) * 7);
                            s_hudLayer = PlateCount;
                            HudNote(royalNote(box));
                            s_hudLayer = -1;
                            canvas.Shadow(box, 9);
                            canvas.Tag(tag, 180);
                            canvas.FillRoundRect(box, 9, HudGlass);
                            canvas.Tag((u16)(tag + 1), 180);
                            canvas.StrokeRoundRect(box, 9, T::SurfaceEdge, 1);
                            // Edge colour by side: lagoon yours, coral the foe's, gold news.
                            const UI::Color edge = t.side == 1 ? T::Lagoon : t.side == 2 ? T::Coral : T::SunGold;
                            canvas.Tag((u16)(tag + 2), 180);
                            canvas.FillRoundRect(UI::Rect{ box.x + 5, box.y + 5, 3, box.h - 10 }, 1, edge);
                            T::TextStyle style;
                            style.size = T::TextSize::Small;
                            style.color = T::WindowText;
                            canvas.SetReveal(true);
                            // Every line the box was sized for: it stopped at two, so a third
                            // line never showed (beta.9: Kukui's catching tip lost "Ball at it!").
                            for (s32 i = 0; i < n && i < 3; i++)
                            {
                                canvas.Tag((u16)(tag + 4 + i), 180);
                                T::DrawText(canvas, lines[i], UI::Rect{ box.x + textX, box.y + 2 + i * 14, box.w - textX - 6, 16 }, style);
                            }
                            canvas.SetReveal(false);
                        }
                        UI::Icons::Unlock();
                    }
                }
                s_msgLayer.Present(fb);
            }
            s_msgDirty = false;
            s_drawLock.Unlock();
        }
    }

    // Plugin thread, every update: hand the plates over and hide or show the game's own.
    // Icon indices for the plates and the strip, a few decoded each frame.
    static void UpdateIcons(std::vector<std::string> &log)
    {
        u16 wanted[PlateCount + 6 + 4] = {};
        for (int i = 0; i < PlateCount; i++)
        {
            Plate &p = s_plates[i];
            p.icon = p.valid ? UI::Icons::Index(p.species, p.form, p.gender < 2 ? p.gender : 0, p.egg, log) : 0;
            wanted[i] = p.icon;
        }
        for (int i = 0; i < 6; i++)
        {
            s_strip.icon[i] = i < s_strip.count
                ? UI::Icons::Index(s_strip.species[i], s_strip.form[i], s_strip.gender[i] < 2 ? s_strip.gender[i] : 0, s_strip.egg[i], log)
                : 0;
            wanted[PlateCount + i] = s_strip.icon[i];
        }
        for (int i = 0; i < 4; i++)
        {
            TargetFace &t = s_targetFace[i];
            t.icon = t.species != 0 ? UI::Icons::Index(t.species, t.form, t.gender < 2 ? t.gender : 0, false, log) : 0;
            wanted[PlateCount + 6 + i] = t.icon;
        }
        UI::Icons::Load(wanted, PlateCount + 6 + 4, log);
        // The foe party's icons for the switch prompt's flag disc (only while it asks).
        if (!s_snap.foeIcons.empty())
            UI::Icons::Load(s_snap.foeIcons.data(), (u32)std::min<size_t>(6, s_snap.foeIcons.size()), log);
        UI::Icons::Lock();
        for (int i = 0; i < PlateCount; i++)
            s_plates[i].iconReady = UI::Icons::Find(s_plates[i].icon) != nullptr;
        for (int i = 0; i < 6; i++)
            s_strip.ready[i] = UI::Icons::Find(s_strip.icon[i]) != nullptr;
        for (TargetFace &t : s_targetFace)
            t.ready = t.icon != 0 && UI::Icons::Find(t.icon) != nullptr;
        UI::Icons::Unlock();
    }

    static void PublishPlates(bool inBattle, std::vector<std::string> &log)
    {
        if (inBattle && UI::Record::HostActive())
        {
            UpdateIcons(log);
            // The battle Pokemon list shows the same icons (battle order, as the strip).
            for (int i = 0; i < 6 && i < s_snap.partyCount; i++)
            {
                s_snap.party[i].icon = i < s_strip.count ? s_strip.icon[i] : 0;
                s_snap.party[i].iconReady = i < s_strip.count && s_strip.ready[i];
            }
        }
        static bool s_wasInBattle = false;
        if (inBattle && !s_wasInBattle)
        {
            s_lastFoe = Plate(); s_lastFoe2 = Plate();
            for (Screens::Wire::PlateData &t : s_talkers) t = Screens::Wire::PlateData();
            for (TargetFace &t : s_targetFace) t = TargetFace();
        }
        s_wasInBattle = inBattle;
        const bool on = inBattle && UI::Record::HostActive() && s_plates[0].valid;
        if (on && s_plates[1].valid)
            s_lastFoe = s_plates[1];
        if (on && s_plates[3].valid)
            s_lastFoe2 = s_plates[3];
        {
            // The caught card: while the after-catch questions are up in HD.
            // Not with the four-way "send it where?" list, which needs the room.
            const bool want = !inBattle && s_catchQuestion && s_lastFoe.valid && UI::Record::HostActive()
                              && s_catchChoices <= 2;
            if (want != s_drawCaught.valid || (want && s_drawCaught.name != s_lastFoe.name))
            {
                s_drawLock.Lock();
                if (want && !s_drawCaught.valid)
                {
                    s_caughtMs = osGetTime();
                    s_caughtStyled = GetSettings().uiStyle != UiStyle::Current;
                    s_caughtLook = Screens::SwitchPromptLook(GetSettings().uiStyle);
                    s_caughtReduced = GetSettings().reducedMotion;
                    s_caughtStill = GetSettings().menuMotion == 2;
                }
                if (!want) { s_drawCaughtWas = s_drawCaught; s_caughtGoneMs = osGetTime(); }
                s_drawCaught = want ? s_lastFoe : Plate();
                s_drawCaught.valid = want;
                // Stat stages end with the battle (a player: Atk+3 Def+3 Spe-3 on a caught
                // Slowpoke); a status condition stays on the caught Pokemon, so that is kept.
                s_drawCaught.stages.clear();
                s_caughtDirty = true;
                s_drawLock.Unlock();
                if (want)
                    log.push_back("battle-ui: caught card for " + s_lastFoe.name);
            }
        }
        {
            // The level-up panel: the game's own (Plt_Lv) hidden, an HD card in its place.
            LevelCard want;
            int total[6], add[6];
            const bool host = inBattle && UI::Record::HostActive();
            SetLevelUpHidden(host);
            static int s_lvBase[6] = {};
            static bool s_lvWas = false;
            // Whose panel it is: another one of ours than the first in battle can level up (doubles, Exp. Share).
            static std::string s_lvLine, s_lvName;      // the message under the panel, or the last one before it
            static u8 s_lvLevel = 0;
            std::string say1, say2;
            if (!host) s_lvLine.clear();
            else if (BattleMessageLines(say1, say2)) s_lvLine = say1 + " " + say2;
            if (host && s_plates[0].valid && BattleLevelUpStats(total, add))
            {
                // Two pages: the old values with the gains, then the new totals (the game fades the
                // gains out there): once the totals change, the gains go.
                if (!s_lvWas)
                    for (int i = 0; i < 6; i++) s_lvBase[i] = total[i];
                s_lvWas = true;
                bool totalsPage = false;
                for (int i = 0; i < 6; i++) totalsPage = totalsPage || total[i] != s_lvBase[i];
                if (totalsPage)
                    for (int i = 0; i < 6; i++) add[i] = -1;
                for (int i = 0; i < 6; i++)
                {
                    want.before[i] = s_lvBase[i];
                    want.gain[i] = totalsPage ? total[i] - s_lvBase[i] : add[i];
                }
                want.totals = totalsPage;
                want.still = GetSettings().menuMotion == 2;
                want.valid = true;
                LevelUpMon team[6];
                const int count = std::min<int>(s_snap.partyCount, 6);
                for (int i = 0; i < count; i++)
                {
                    team[i].name = s_snap.party[i].name;
                    team[i].level = s_snap.party[i].level;
                    team[i].stats[0] = s_snap.party[i].maxHp;
                    for (int k = 0; k < 5; k++) team[i].stats[k + 1] = s_extra[i].stats[k];
                }
                u8 level = 0;
                const int who = LevelUpWho(s_lvLine, team, count, s_lvBase, want.gain, level);
                if (who >= 0) { s_lvName = team[who].name; s_lvLevel = level; }
                else if (s_lvName.empty()) { s_lvName = s_plates[0].name; s_lvLevel = s_plates[0].level; }
                want.name = s_lvName;
                want.level = s_lvLevel;
                for (int i = 0; i < 6; i++) { want.total[i] = total[i]; want.add[i] = add[i]; }
            }
            if (!want.valid) { s_lvWas = false; s_lvName.clear(); }
            s_levelCardUp = want.valid;
            bool changed = want.valid != s_drawLevel.valid || want.name != s_drawLevel.name || want.level != s_drawLevel.level;
            for (int i = 0; i < 6 && !changed; i++)
                changed = want.total[i] != s_drawLevel.total[i] || want.add[i] != s_drawLevel.add[i];
            if (changed)
            {
                s_drawLock.Lock();
                const u64 now = osGetTime();
                if (want.valid && !s_drawLevel.valid) { s_levelMs = now; s_levelTurnMs = 0; }
                if (want.valid && want.totals && !(s_drawLevel.valid && s_drawLevel.totals)) s_levelTurnMs = now;
                if (!want.valid) { s_drawLevelWas = s_drawLevel; s_levelGoneMs = now; }
                s_drawLevel = want;
                s_levelDirty = true;
                s_drawLock.Unlock();
                if (want.valid && !s_drawLevel.name.empty())
                    log.push_back(Utils::Format("battle-ui: level-up card, %s Lv.%u", want.name.c_str(), (unsigned)want.level));
            }
        }
        // Full-screen pages (the Pokémon list, the Bag) cover the battle: no plates over them.
        const Screens::BattlePage page = s_menu.ViewPage();
        const bool learning = MoveLearnPanelUp();
        const bool covered = learning || (s_menu.Visible() && (page == Screens::BattlePage::Party || page == Screens::BattlePage::Bag));
        // ... but the D / E Bag and Pokemon list, a panel on the right: the foe's plates step aside, yours stay.
        const bool panel = covered && (learning || s_menu.PanelPage()) && !MinimalHud();
        // What is shown: nothing while covered. s_plates itself stays as read, so `on` (and
        // with it the hiding of the game's own plates) does not flicker.
        // The message: not while the native menu is up (its caption says the same thing).
        std::string lines[2];
        // Except the game's reason for refusing a move, and a D/E page's note (no line there).
        const bool noteBox = on && s_menu.Visible() && !s_menu.Refused() && s_menu.NoteInBox();
        const bool boxed = s_menu.Visible() && (s_menu.Refused() || noteBox);
        // The game's command prompt, whatever the language: what its box says while its command menu is up.
        if (!inBattle)
        {
            s_prompt.Clear();
            s_promptFrames = 0;
            s_boxBefore[0].clear(), s_boxBefore[1].clear();
            s_boxFrames = 0;
        }
        else if (s_snap.menu == Screens::GameMenu::Command && !s_menu.Refused())
        {
            s_boxFrames = 0;
            std::string a, b;
            if (BattleMessageLines(a, b) && Inked(a + b))
            {
                if (s_promptFrames > 0 && a == s_promptSeen[0] && b == s_promptSeen[1])
                    s_promptFrames = std::min(s_promptFrames + 1, PromptSteady);
                else
                    s_promptSeen[0] = a, s_promptSeen[1] = b, s_promptFrames = 1;
                const bool sinceMenu = a != s_boxBefore[0] || b != s_boxBefore[1];
                if (s_promptFrames >= PromptSteady && IsPrompt(a, b, sinceMenu)) s_prompt.Keep(a, b);
            }
            else
                s_promptFrames = 0;
        }
        else
        {
            s_promptFrames = 0;
            std::string a, b;
            if (BattleMessageLines(a, b) && Inked(a + b))
            {
                if (s_boxFrames > 0 && a == s_boxSeen[0] && b == s_boxSeen[1])
                    s_boxFrames = std::min(s_boxFrames + 1, PromptSteady);
                else
                    s_boxSeen[0] = a, s_boxSeen[1] = b, s_boxFrames = 1;
                if (s_boxFrames >= PromptSteady) s_boxBefore[0] = a, s_boxBefore[1] = b;
            }
            else
                s_boxFrames = 0;
        }
        if (!on || (s_menu.Visible() && !s_menu.Refused()) || !BattleMessageLines(lines[0], lines[1]))
            lines[0].clear(), lines[1].clear();
        if (noteBox)
            lines[0] = s_menu.Note();
        // The HUD enters with the first message (or the command menu), not during the
        // encounter flash, when there is no battlefield to put it over yet.
        if (!inBattle)
            s_introDone = false;
        else if (on && (s_menu.Visible() || (s_snap.kind == BattleKind::Wild && (HasInk(lines[0]) || HasInk(lines[1]))
                                                && !GamePrompt(lines[0], lines[1]))))
            s_introDone = true;   // a trainer's intro (its art, the send-out) stays clear: the plates wait for the commands
        {
            // The D / E plates' entrance runs once a battle, from when the HUD first comes up.
            static bool s_wasIntro = false;
            if (s_introDone && !s_wasIntro) s_hudInMs = osGetTime();
            s_wasIntro = s_introDone;
        }
        // The HP the plates show follows the game's own bar: the battle data has the new HP as soon
        // as the damage is worked out, before the move's animation, and the plates jumped there at
        // once (tester, Mac: "the hp bar decreases before the attack animation plays", "static
        // rather than animated"). A drop waits for that side's hidden bar in the game to start draining
        // (Wire::HpDropShows), then drains over about 0.6 s; healing shows at once. Any bar's move used to
        // do, and 4 s: the foe's HP fell with the player's, before the player's own move.
        {
            static u16 s_dispHp[PlateCount] = {};
            static u16 s_dispMax[PlateCount] = {};
            static std::string s_dispName[PlateCount];
            static u32 s_dropGauge[PlateCount] = {};
            static u32 s_dropWait[PlateCount] = {};
            for (int i = 0; i < PlateCount; i++)
            {
                const Plate &p = s_plates[i];
                if (!p.valid || !inBattle || p.maxHp == 0 || p.name != s_dispName[i] || p.maxHp != s_dispMax[i])
                {
                    s_dispHp[i] = p.hp; s_dispMax[i] = p.maxHp; s_dispName[i] = p.name;
                    s_draining[i] = false; s_dropWait[i] = 0;
                    s_lagMs[i] = 0;
                    continue;
                }
                if (p.hp >= s_dispHp[i])
                {
                    if (p.hp > s_dispHp[i]) s_lagMs[i] = 0;   // healed: no lag bar (it keeps following once drained)
                    s_dispHp[i] = p.hp;             // healing (or no change): at once
                    s_draining[i] = false; s_dropWait[i] = 0;
                    continue;
                }
                if (!s_draining[i])
                {
                    if (s_dropWait[i] == 0)
                        s_dropGauge[i] = BattleHpGaugeMoves(Screens::Wire::PlateIsFoe(i));
                    s_dropWait[i]++;
                    const bool foe = Screens::Wire::PlateIsFoe(i);
                    if (Screens::Wire::HpDropShows(BattleHpGaugeMoves(foe) != s_dropGauge[i], BattleHpGaugeSeen(foe),
                                                   s_dropWait[i], s_menu.Visible()))
                    {
                        s_draining[i] = true;
                        // The D / E lag bar holds here (or where it still is, following an
                        // earlier drain down), and follows down after the drain (Wire::LagHp).
                        s_dropFrom[i] = s_lagMs[i] != 0 && s_lagHp[i] > s_dispHp[i] ? s_lagHp[i] : s_dispHp[i];
                        s_lagMs[i] = osGetTime();
                    }
                }
                if (s_draining[i])
                {
                    const u16 step = (u16)(p.maxHp / 36 > 0 ? p.maxHp / 36 : 1);
                    s_dispHp[i] = s_dispHp[i] - p.hp > step ? (u16)(s_dispHp[i] - step) : p.hp;
                    if (s_dispHp[i] == p.hp) { s_draining[i] = false; s_dropWait[i] = 0; }
                }
            }
            for (int i = 0; i < PlateCount; i++)
                s_shownHp[i] = s_dispHp[i];
            // The lag bar's HP now (0 once it has reached the new HP).
            const u64 now = osGetTime();
            for (int i = 0; i < PlateCount; i++)
            {
                const float since = s_lagMs[i] != 0 ? (float)(now - s_lagMs[i]) / 1000.f : 100.f;
                const bool foe = Screens::Wire::PlateIsFoe(i);
                s_lagHp[i] = s_lagMs[i] != 0 ? Screens::Wire::LagHp(s_dropFrom[i], s_plates[i].hp, since, foe) : 0;
                if (s_lagMs[i] != 0 && !Screens::Wire::LagFollowing(since, foe)) s_lagMs[i] = 0;
            }
        }
        Plate shown[PlateCount];
        for (int i = 0; i < PlateCount; i++)
        {
            shown[i] = s_plates[i];
            if (shown[i].valid && shown[i].maxHp != 0)
                shown[i].hp = s_shownHp[i];
            if (!s_introDone) shown[i].valid = false;
            if (!on || PlateUnderPage(i, covered, panel, s_menu.Layout())) shown[i].valid = false;
            // The Switch / Cancel popup opens left of the party dock, where the player's plates
            // are (they drew over it, seen 28 Nov in a Battle Tree double): they step aside.
            if (s_menu.Visible() && s_menu.PopupOpen() && !panel && (i == 0 || i == 2)) shown[i].valid = false;
        }
        // Doubles: while a menu is up, the Pokemon choosing has its plate outlined in gold (the
        // first plate stayed the "big" one while the second chose, which read as the wrong one).
        if (s_twoOwn && s_menu.Visible() && shown[0].valid && shown[2].valid)
            (s_snap.choosing == 1 ? shown[2] : shown[0]).active = true;
        {
            const std::string all = lines[0] + " " + lines[1];
            const bool zLine = all.find("Z-Power") != std::string::npos || all.find("full-force") != std::string::npos;
            const bool usedLine = all.find(" used ") != std::string::npos;
            // The whole turn is the animations': from the moment the command menu closes (a move
            // was chosen) to the next command menu. When an HP gauge starts to drain, the HUD
            // shows ~2.5 s so the damage is seen, then steps aside again; a new move line (or a
            // Z-Move's) hides it at once.
            const bool menuNow = s_menu.Visible();
            if (!inBattle || !on || menuNow)
            {
                s_cinema = s_zCinema = false;
                s_cinemaText.clear();
                s_cinemaReveal = 0;
            }
            else
            {
                if (s_cinemaMenuWas && !s_cinema)
                {
                    s_cinema = true;
                    s_cinemaFrames = 0;
                    s_cinemaReveal = 0;
                    s_cinemaGauge = BattleHpGaugeMoves();
                }
                u16 expNow = 0;
                const s32 exp = BattleExpShare(expNow) ? (s32)expNow : -1;
                const bool expMoved = s_cinema && exp >= 0 && s_cinemaExp >= 0 && exp != s_cinemaExp;
                s_cinemaExp = exp;
                if ((usedLine || zLine) && all != s_cinemaText)
                {
                    s_cinema = true;
                    if (zLine) s_zCinema = true;
                    s_cinemaText = all;
                    s_cinemaFrames = 0;
                    // Still draining (or just done): the HUD stays until the bars have settled.
                    s_cinemaReveal = s_cinemaReveal > 0 && s_cinemaStill < CinemaSettle && !zLine
                        ? CinemaSettle - s_cinemaStill : 0;
                    s_cinemaGauge = BattleHpGaugeMoves();
                }
                else if (s_cinema && all.find("fainted") != std::string::npos && all != s_cinemaText)
                {
                    // "... fainted!" during the long faint animation: the HUD and the line come back
                    // (it was hidden once the turn ran past 70 frames; tester, Mac alpha.4).
                    s_cinemaText = all;
                    s_cinemaReveal = 150;
                    s_cinemaStill = 0;
                    s_zCinema = false;
                }
                else if (s_cinema && (BattleHpGaugeMoves() != s_cinemaGauge || expMoved))
                {
                    // An HP bar draining or the EXP bar filling: the HUD comes back to show it.
                    s_cinemaGauge = BattleHpGaugeMoves();
                    s_cinemaReveal = 150;
                    s_cinemaStill = 0;
                    s_zCinema = false;
                }
                if (zLine)
                    s_zFullForce = all.find("full-force") != std::string::npos;
                else if (s_zCinema && Shows(lines[0], lines[1], all))
                {
                    const UI::GameAssets *assets = UI::Assets();
                    if (Screens::AfterZCutscene(all, s_zFullForce, assets != nullptr ? &assets->moveNames : nullptr))
                    {
                        s_zCinema = false;
                        s_zEndedBy = Utils::Format("%s (full-force %d)", all.c_str(), s_zFullForce ? 1 : 0);
                    }
                }
            }
            s_cinemaMenuWas = menuNow && inBattle && on;
            if (s_cinema) s_cinemaFrames++;
            if (s_cinemaReveal > 0) s_cinemaReveal--;
            if (s_cinemaStill < 1000) s_cinemaStill++;
            const bool hideNow = s_cinema && s_cinemaReveal == 0;
            // Battle text is only cleared for a Z-Move's cut-scene. It used to go after 70 frames of
            // any turn, which also hid everything after a knockout (EXP, level up, "wants to learn
            // ... forget a move?") while the game waited for A on it: tester, Mac alpha.4, couldn't
            // learn a move.
            s_cinemaToastsOff = hideNow && s_zCinema;
            if (hideNow)
                for (int i = 0; i < PlateCount; i++) shown[i].valid = false;
        }
        const bool hideHud = s_cinema && s_cinemaReveal == 0;
        std::string key = hideHud ? (s_cinemaToastsOff ? "cinema-clear;" : "cinema;") : "";
        for (const Plate &plate : shown)
            key += plate.valid ? plate.name + Utils::Format("|%u|%u|%u|%lu|%u%u%u;", (unsigned)plate.level, (unsigned)plate.hp,
                                                            (unsigned)plate.maxHp, plate.status + ((u32)plate.pokerus << 8), (unsigned)plate.gender,
                                                            plate.shiny ? 1u : 0u, plate.caught ? 1u : 0u)
                                 + (plate.hiddenAbility ? "|HA" : "") + (plate.active ? "|A" : "")
                                 + plate.types + "|" + plate.stages + ";"
                               : std::string("-;");
        for (int i = 0; i < PlateCount; i++)
            key += Utils::Format("i%u%u", (unsigned)s_plates[i].icon, s_plates[i].iconReady ? 1u : 0u);
        {
            u16 share = 0;
            s_plates[0].exp = BattleExpShare(share) ? (s16)share : (s16)-1;
            shown[0].exp = on && (!covered || panel) ? s_plates[0].exp : (s16)-1;
            key += Utils::Format("e%d", (int)shown[0].exp);
        }
        for (int i = 0; i < s_strip.count; i++)
            key += Utils::Format("|%u.%u/%u.%u%s", (unsigned)s_strip.icon[i], (unsigned)s_strip.hp[i],
                                 (unsigned)s_strip.maxHp[i], s_strip.ready[i] ? 1u : 0u, s_strip.egg[i] ? "e" : "");
        // [battle] party_bar: always (default), menu (only while choosing a command) or off.
        const PartyBarMode partyBar = GetSettings().partyBar;
        // battle_size = minimal never shows it.
        const bool stripOn = !MinimalHud()
            && (partyBar == PartyBarMode::Always
                || (partyBar == PartyBarMode::Menu && s_menu.Visible() && s_menu.Page() == Screens::BattlePage::Command));
        key += stripOn ? "|S1" : "|S0";
        if (panel) key += "|aside";
        key += Utils::Format("|z%d%d", (int)GetSettings().battleSize, s_royalHud ? 1 : 0);
        key += s_fullTypeBadges ? "|B1" : "|B0";
        key += GetSettings().gameFont ? "|F1" : "|F0";      // Font: at once, not at the next change
        // [battle] ui_style D / E (host only): the mockups' plates, rails and message flag.
        namespace W = Screens::Wire;
        const bool styled = GetSettings().uiStyle != UiStyle::Current && UI::Record::HostDrawsSlices();   // an older app: Classic (StyledBattle)
        W::PlateData wire[PlateCount];
        Screens::Hud::Ball foeRail[6], myRail[6];
        int foeRailCount = 0, myRailCount = 0;
        if (styled)
        {
            for (int i = 0; i < PlateCount; i++)
            {
                const Plate &p = shown[i];
                wire[i].valid = p.valid;
                wire[i].record = p.record;
                wire[i].name = p.name;
                wire[i].said = p.said;
                wire[i].level = p.level;
                wire[i].gender = p.gender;
                wire[i].hp = p.hp;
                wire[i].maxHp = p.maxHp;
                wire[i].lagHp = s_lagHp[i] > p.hp ? s_lagHp[i] : 0;
                wire[i].exp = p.exp;
                wire[i].icon = s_plates[i].iconReady ? s_plates[i].icon : 0;
                wire[i].types[0] = p.typeIds[0];
                wire[i].types[1] = p.typeIds[1];
                wire[i].status = p.status;
                wire[i].pokerus = p.pokerus;
                wire[i].shiny = p.shiny;
                wire[i].hiddenAbility = p.hiddenAbility;
                wire[i].caught = p.caught;
                std::copy(p.stage, p.stage + 7, wire[i].stages);
            }
            if (stripOn && !hideHud)
            {
                W::RailMon mine[6];
                for (int i = 0; i < s_strip.count && i < 6; i++)
                {
                    mine[i].present = s_strip.species[i] != 0;
                    mine[i].egg = s_strip.egg[i];
                    mine[i].hp = s_strip.hp[i];
                    mine[i].maxHp = s_strip.maxHp[i];
                    mine[i].status = s_strip.status[i];
                }
                myRailCount = W::RailBalls(mine, s_strip.count, myRail);
                foeRailCount = W::FoeRailBalls(GetSettings().opponentParty, s_foeRail, s_foeRailCount, foeRail);   // opponent_party
            }
            key += Utils::Format("|D%u%u%u%u", (unsigned)GetSettings().uiStyle, GetSettings().reducedMotion ? 1u : 0u,
                                 s_foeTwo ? 1u : 0u, s_mineTwo ? 1u : 0u);
            key += Utils::Format("|h%u", (unsigned)(s_hudInMs & 0xFFFFFFFFu));   // the entrance clock
            for (int i = 0; i < PlateCount; i++)
                key += Utils::Format("|%u", (unsigned)wire[i].lagHp);
            key += "|r";
            for (int i = 0; i < myRailCount; i++) key += (char)('0' + (int)myRail[i]);
            key += "|f";
            for (int i = 0; i < foeRailCount; i++) key += (char)('0' + (int)foeRail[i]);
            // Test log for the device checks (STATUS: Needs a device check), only with ui_style D / E,
            // each line once when it changes: which record and plate each doubles hex reads, the foe
            // rail as read (with each record's team index, for the order), and the plates' layout.
            std::string lines3[3];
            if (s_menu.Visible() && s_menu.Page() == Screens::BattlePage::Target)
            {
                lines3[0] = "battle-27c: target hexes";
                for (int i = 0; i < 4; i++)
                {
                    const Screens::TargetSlot &t = s_snap.targets[i];
                    lines3[0] += Utils::Format(" [%d c%u r%u", i, (unsigned)s_targetRef[i].client, (unsigned)s_targetRef[i].record)
                                 + Utils::Format(" plate %d %u/", (int)s_targetPlate[i], (unsigned)t.hp)
                                 + Utils::Format("%u i%u \"", (unsigned)t.maxHp, (unsigned)t.icon) + t.name + "\"]";
                }
            }
            if (s_foeRailCount > 0)
            {
                lines3[1] = "battle-27c: foe rail";
                for (int i = 0; i < s_foeRailCount; i++)
                    lines3[1] += Utils::Format(" %u/%u", (unsigned)s_foeRail[i].hp, (unsigned)s_foeRail[i].maxHp)
                                 + Utils::Format(" st%u t%u", (unsigned)s_foeRail[i].status, (unsigned)s_foeRail[i].teamIndex);
            }
            lines3[2] = Utils::Format("battle-27c: plates foe %s, mine %s", s_foeTwo ? "doubles" : "singles", s_mineTwo ? "doubles" : "singles");
            for (int i = 0; i < PlateCount; i++)   // as read (not as shown: the plates step aside each turn)
                if (s_plates[i].valid)
                    lines3[2] += Utils::Format(" [%d row %d \"", i, W::DoublesPlateRow[i]) + s_plates[i].name + "\"]";
            for (int k = 0; k < 3; k++)
            {
                if (lines3[k] != s_wireLog[k] && !lines3[k].empty()) log.push_back(lines3[k]);
                s_wireLog[k] = lines3[k];
            }
        }
        // Out of battle (or the HUD off) no toast stays, even if the message text did not
        // change on the way out (a catch went to the Pokedex with the toasts still up).
        if (!on && (s_toastCount != 0 || s_drawToastCount != 0))
        {
            s_drawLock.Lock();
            s_toastCount = 0;
            s_drawToastCount = 0;
            s_drawFlagOutMs = 0;   // no "message out" leaving the battle: it goes at once, as before
            s_msgDirty = true;
            s_drawLock.Unlock();
        }
        const bool msgChanged = lines[0] != s_msg[0] || lines[1] != s_msg[1];
        if (styled && on)
        {
            // As read, not as shown: the plates step aside for a move and at a level-up.
            W::PlateData now[PlateCount];
            for (int i = 0; i < PlateCount; i++)
            {
                now[i].valid = s_plates[i].valid;
                now[i].name = s_plates[i].name;
                now[i].said = s_plates[i].said;
                now[i].icon = s_plates[i].iconReady ? s_plates[i].icon : 0;
            }
            // A Battle Royal's three foes have no plate of ours: the target slots say who they are (their messages
            // came with an empty disc).
            if (s_royalHud)
                for (int i = 0; i < 4; i++)
                {
                    // One place each (by whose it is), so a foe that fainted keeps its own until the next comes.
                    const int k = s_targetRef[i].client;
                    if (k <= 0 || k >= PlateCount || now[k].valid || s_targetFace[i].name.empty()) continue;
                    now[k].valid = true;
                    now[k].name = s_targetFace[i].name;
                    now[k].icon = s_targetFace[i].ready ? s_targetFace[i].icon : 0;
                }
            W::Talker mine[6];
            const int count = std::min<int>(s_snap.partyCount, 6);
            for (int i = 0; i < count; i++)
            {
                mine[i].name = s_snap.party[i].egg ? std::string() : s_snap.party[i].name;
                mine[i].icon = s_snap.party[i].iconReady ? s_snap.party[i].icon : 0;
            }
            W::KeepTalkers(s_talkers, now, mine, count, lines[0] + " " + lines[1]);
        }
        if (key != s_plateKey || msgChanged)
        {
            s_drawLock.Lock();
            const bool hadFlag = s_drawToastCount > 0;   // for the flag's "message out"
            for (int i = 0; i < PlateCount; i++) s_drawTalkers[i] = s_talkers[i];
            if (key != s_plateKey)
            {
                for (int i = 0; i < PlateCount; i++) s_drawPlates[i] = shown[i];
                s_drawStrip = s_strip;
                if (hideHud || !stripOn) s_drawStrip.count = 0;
                s_drawStyled = styled;
                s_drawLook = Screens::SwitchPromptLook(GetSettings().uiStyle);
                s_drawReduced = GetSettings().reducedMotion;
                if (panel != s_drawAside)
                {
                    s_drawAsideFrom = AsideNow();
                    s_drawAside = panel;
                    s_drawAsideMs = osGetTime();
                }
                s_drawFoeTwo = s_foeTwo;
                s_drawMineTwo = s_mineTwo;
                for (int i = 0; i < PlateCount; i++)
                {
                    // Marks that change on the same Pokemon's plate move (Hud::TrayMotion).
                    if (s_drawWire[i].valid && wire[i].valid && s_drawWire[i].record == wire[i].record
                        && !Screens::Hud::SameMarks(W::HudPlate(s_drawWire[i]), W::HudPlate(wire[i])))
                    {
                        s_drawMarksWas[i] = W::HudPlate(s_drawWire[i]);
                        s_drawMarksMs[i] = osGetTime();
                    }
                    else if (!wire[i].valid || s_drawWire[i].record != wire[i].record)
                        s_drawMarksMs[i] = 0;
                    s_drawWire[i] = wire[i];
                }
                for (int i = 0; i < 6; i++) { s_drawFoeRail[i] = foeRail[i]; s_drawMyRail[i] = myRail[i]; }
                s_drawFoeRailCount = foeRailCount;
                s_drawMyRailCount = myRailCount;
                s_drawHudInMs = s_hudInMs;
                s_drawToastCount = s_cinemaToastsOff ? 0 : s_toastCount;
                s_msgDirty = true;
                s_platesDirty = true;
            }
            if (msgChanged)
            {
                s_drawMsg[0] = s_msg[0] = lines[0];
                s_drawMsg[1] = s_msg[1] = lines[1];
                std::string all = lines[0];
                if (!lines[1].empty())
                    all += (all.empty() ? "" : " ") + lines[1];
                if (!on || (s_menu.Visible() && !boxed))
                    s_toastCount = 0;                     // a new turn: start over
                else if (Shows(lines[0], lines[1], all))
                {
                    Toast &top = s_toasts[0];
                    const bool continues = s_toastCount > 0
                        && (all.compare(0, top.text.size(), top.text) == 0 || top.text.compare(0, all.size(), all) == 0);
                    if (!continues)
                    {
                        // The D / E flag slides in with the first message since none was up;
                        // the next ones change its text (s_flagMs: the motion clock).
                        s_flagEnter = s_toastCount == 0;
                        s_flagMs = osGetTime();
                        s_toasts[1] = s_toasts[0];
                        s_toasts[0] = Toast();
                        s_toasts[0].id = ++s_toastSeq;
                        s_toastCount = (u8)std::min<int>(s_toastCount + 1, 2);
                    }
                    Toast &now = s_toasts[0];
                    now.text = all;
                    now.line[0] = lines[0];
                    now.line[1] = lines[1];
                    // Whose: the plate name that comes first in the text.
                    size_t best = std::string::npos;
                    now.side = 0;
                    now.icon = 0;
                    const int order[3] = { 0, 1, 3 };
                    for (int k : order)
                    {
                        const Plate &p = s_plates[k];
                        if (!p.valid || p.name.empty()) continue;
                        size_t at = all.find(p.name);
                        // While the game is still typing the name: the text so far starts it.
                        if (at == std::string::npos && all.size() < p.name.size() && p.name.compare(0, all.size(), all) == 0)
                            at = 0;
                        if (at != std::string::npos && at < best)
                        {
                            best = at;
                            now.side = k == 0 ? 1 : 2;
                            now.icon = p.icon;
                        }
                    }
                }
                for (int k = 0; k < 2; k++) s_drawToasts[k] = s_toasts[k];
                s_drawToastCount = s_cinemaToastsOff ? 0 : s_toastCount;
                s_drawFlagMs = s_flagMs;
                s_drawFlagEnter = s_flagEnter;
                s_msgDirty = true;
            }
            // The D / E flag slides out when a turn's messages end (the menu comes up); not for
            // the Z-Move cut-scene's hiding or leaving the battle, which hide it at once as before.
            if (s_drawToastCount > 0) s_drawFlagOutMs = 0;
            else if (hadFlag && styled && on && !s_cinemaToastsOff) s_drawFlagOutMs = osGetTime();
            s_drawLock.Unlock();
            s_plateKey = key;
        }
        // A Battle Royal keeps the game's own four corner HP bars (no HD foe plates there): only
        // its message plate is hidden. Hiding the plates' gauges too left those bars empty, a
        // frame with no HP in it (tester, Android beta.10).
        const int hideSet = !on ? 0 : s_royalHud ? 2 : 1;
        if (hideSet != s_panesHidden)
        {
            // The four battler plates (singles use RT and LB), their backs, and the ball rows.
            static const char *const names[] = { "HP_", "BG_HP_", "Ball_", "StarPlate_", "Gauge_0", "Gauge_Exp", "Plt_Msg" };
            static const char *const royal[] = { "Plt_Msg" };
            if (hideSet == 2)
                SetHiddenPanes(royal, 1);
            else
                SetHiddenPanes(names, hideSet == 1 ? 7 : 0);
            s_panesHidden = hideSet;
        }
    }

    static std::string s_allyDebug, s_allyLogged, s_zDebug;
    // D / E doubles target hexes: the plates as read now (HP as shown, icon once loaded),
    // matched to a target slot by the battle record both come from (Wire::TargetFromPlates).
    static const Screens::Wire::PlateData *WirePlates(void)
    {
        static Screens::Wire::PlateData out[PlateCount];
        for (int i = 0; i < PlateCount; i++)
        {
            const Plate &p = s_plates[i];
            out[i] = Screens::Wire::PlateData();
            out[i].valid = p.valid;
            out[i].record = p.record;
            out[i].name = p.name;
            out[i].said = p.said;
            out[i].hp = p.valid && p.maxHp != 0 ? s_shownHp[i] : p.hp;
            out[i].maxHp = p.maxHp;
            out[i].icon = p.iconReady ? p.icon : 0;
        }
        return out;
    }

    // fast_input's lines for the log (a bad ready byte, the discovery's
    // candidates), flushed with the menu's own in BattleScreenUpdate.
    static std::vector<std::string> s_fastLines;

    // fast_input. The ready bytes from the settings (parsed when they change),
    // the byte for the page the game is on, and the discovery: the first 0x300 bytes of the game's
    // command menu / move list object for 60 frames from its first frame, three times a battle
    // per page; the bytes that settle are logged as candidates for fast_ready_command / _moves.
    static void ReadFastInput(const BattleState &state, Screens::BattleSnapshot &snap)
    {
        namespace F = Screens::FastInput;
        static std::string s_text[2] = { "\x01", "\x01" };
        static F::ReadyByte s_byte[2];
        static std::vector<std::vector<u8>> s_frames;
        static u32 s_object = 0;
        static int s_page = -1, s_runs[2] = { 0, 0 };
        const Settings &cfg = GetSettings();
        const std::string *text[2] = { &cfg.fastReadyCommand, &cfg.fastReadyMoves };
        for (int i = 0; i < 2; i++)
            if (*text[i] != s_text[i])
            {
                s_text[i] = *text[i];
                if (!F::ParseReadyByte(s_text[i], s_byte[i]))
                {
                    s_byte[i] = F::ReadyByte();
                    s_fastLines.push_back(std::string("fast-input: can't read ") + (i ? "fast_ready_moves" : "fast_ready_command")
                                          + " '" + s_text[i] + "' (OFFSET=VALUE or OFFSET&MASK=VALUE, offset < 0x400)");
                }
            }
        snap.fastInput = cfg.fastInput;
        snap.readyCommand = s_byte[0];
        snap.readyMoves = s_byte[1];
        snap.readyByteValid = false;
        const int page = state.menu == BattleMenu::Command ? 0 : state.menu == BattleMenu::Moves ? 1 : -1;
        if (!cfg.fastInput || !state.valid)
        {
            s_runs[0] = s_runs[1] = 0;
            s_frames.clear();
            s_page = -1;
            return;
        }
        if (page >= 0 && state.menuObject != 0 && s_byte[page].set)
        {
            const u32 at = state.menuObject + s_byte[page].offset;
            u8 v = 0;
            if (Process::CheckAddress(at, MEMPERM_READ) && Process::Read8(at, v))
            {
                snap.readyByte = v;
                snap.readyByteValid = true;
            }
        }
        // Discovery.
        if (page != s_page || state.menuObject != s_object)
        {
            s_frames.clear();
            s_page = page;
            s_object = state.menuObject;
        }
        if (page < 0 || state.menuObject == 0 || s_runs[page] >= 3 || s_frames.size() >= 60) return;
        static const u32 Bytes = 0x300;
        if (!Process::CheckAddress(state.menuObject + Bytes - 1, MEMPERM_READ)) return;
        std::vector<u8> f(Bytes);
        for (u32 i = 0; i < Bytes; i += 4)
        {
            u32 w = 0;
            Process::Read32(state.menuObject + i, w);
            for (u32 k = 0; k < 4; k++) f[i + k] = (u8)(w >> (8 * k));
        }
        s_frames.push_back(std::move(f));
        if (s_frames.size() == 60)
        {
            s_runs[page]++;
            s_fastLines.push_back(F::CandidatesLine(page ? "moves" : "command", F::ReadyCandidates(s_frames)));
        }
    }

    // The game waits for a choice in its command menu or move list ([perf] battle_gate).
    static volatile bool s_gameMenuWaits = false;

    static void ReadSnapshot(u32 sceneManager)
    {
        Screens::BattleSnapshot snap;
        BattleState state = ReadBattle(sceneManager);
        s_gameMenuWaits = state.valid && (state.menu == BattleMenu::Command || state.menu == BattleMenu::Moves);
        PerfGate::NoteMenu(!state.valid ? PerfGate::LogMenu::Other : state.menu == BattleMenu::Command ? PerfGate::LogMenu::Command
                           : state.menu == BattleMenu::Moves ? PerfGate::LogMenu::Moves : PerfGate::LogMenu::Other);
        snap.inBattle = state.valid;
        if (!state.valid)
        {
            ActionMoveListUp(true, false);   // not readable: look for the button as before
            s_caughtSpecies = 0;
            s_caughtMark[0] = s_caughtMark[1] = CaughtMark();
            s_caught = false;
            s_infoFoe = 0;
            for (PartyExtra &extra : s_extra) extra = PartyExtra();
            s_foeExtra = PartyExtra();
            s_foe2Extra = PartyExtra();
            s_snap = snap;
            return;
        }
        snap.kind = state.kind;
        snap.battleType = state.battleType;
        snap.menu = (Screens::GameMenu)state.menu;
        // Doubles: which of our two Pokemon the game is asking. ReadBattle knows it only on the
        // move list (from the moves listed); on the command menu and the target page it said the
        // first, so the second got the first one's outline, "You", effectiveness and moves
        // (Battle Tree double, 8 Dec: Araquanid's target page marked Incineroar "You" and rated
        // Hobbes's Fire Punch). The game's own (hidden) message names it ("What will Araquanid
        // do?"); the answer holds through the move list and target page that follow.
        {
            static u8 s_chooser = 0;
            const bool twoOwn = state.battleFormat == 1 && state.kind != BattleKind::Royal
                                && state.partyCount[2] == 0 && state.partyCount[3] == 0;
            if (!twoOwn)
                s_chooser = 0;
            else if (state.menu == BattleMenu::Moves)
            {
                // By the moves listed; a list still filling, or both with the same moves, keeps the answer.
                const auto listed = [&](const BattleMon &m) {
                    for (u32 i = 0; i < 4 && i < state.listCount; i++)
                        if (m.moves[i] != state.listedMoves[i]) return false;
                    return m.address != 0 && state.listCount > 0;
                };
                const bool first = listed(state.clients[0][0]), second = state.choosing == 1 || listed(state.clients[0][1]);
                if (first != second) s_chooser = second ? 1 : 0;
            }
            else if (state.menu == BattleMenu::Command)
            {
                std::string l1, l2;
                if (BattleMessageLines(l1, l2))
                {
                    const std::string text = l1 + " " + l2;
                    int hit = -1, hits = 0;
                    for (int r = 0; r < 2; r++)
                    {
                        const BattleMon &m = state.clients[0][r];
                        const PartyExtra &e = s_extra[r];
                        if (m.address != 0 && e.valid && e.record == m.address
                            && Screens::Wire::NamesWhole(text, e.nickname))   // "Mew" is not in "Mewtwo"
                            hit = r, hits++;
                    }
                    if (hits == 1) s_chooser = (u8)hit;
                }
            }
            // Between Fight and the game's list there is no menu for a moment: the list drawn ahead stays the second's.
            const bool ahead = s_menu.Peeking() && s_menu.ViewPage() == Screens::BattlePage::Moves
                               && (state.menu == BattleMenu::None || state.menu == BattleMenu::Other);
            if (twoOwn && s_chooser == 1 && (state.menu == BattleMenu::Command || state.menu == BattleMenu::Target
                                             || state.menu == BattleMenu::Moves || ahead)
                && LiveBattleRecord(state.clients[0][1]))
            {
                state.player = state.clients[0][1];
                state.choosing = 1;
            }
        }
        // [perf] battle_gate: the list up, and which: the second Pokémon's list after the first's comes up afresh.
        ActionMoveListUp(state.menu == BattleMenu::Moves, true, state.menu == BattleMenu::Moves ? state.listAddress : 0,
                         state.menu == BattleMenu::Moves ? state.choosing : 0);
        // Ultra Burst's loose button probe counts only for Necrozma (Windows, 13 Dec).
        ActionSetBurstAllowed(state.player.species == 800);
        // The chooser's held item and the Moves menu's Z list, read from the
        // game, so the power-button probe needs fewer pixels (BattlePowerProbe.hpp).
        {
            const u8 c = state.choosing < 6 ? state.choosing : 0;
            const u16 held = c < state.partyCount[0] && s_extra[c].valid && s_extra[c].record == state.party[c].address
                             ? s_extra[c].itemId : 0;
            u8 moves = 0;
            while (moves < 4 && state.player.moves[moves] != 0) moves++;
            const bool listed = state.menu == BattleMenu::Moves && state.listAddress != 0;
            ActionSetPowerHint(MakePowerHint(state.player.species, held, listed, state.listZ, moves));
        }
        const u32 probes = ActionProbeFlags();
        if (state.menu == BattleMenu::Moves) {
            snap.zSlots = (u8)((probes & WorldBattleZSlotMask) >> 12);
            snap.power = (probes & WorldBattleMega) ? (ActionPowerIsBurst() ? BattlePower::Burst : BattlePower::Mega)
                       : (probes & WorldBattleZ) ? BattlePower::Z : BattlePower::None;
        }
        const auto info = [&](const BattleMon &mon) {
            Screens::BattlerInfo out;
            // Illusion: the name and types of the Pokemon it shows as, as the game shows them.
            const BattleMon *shown = DisguiseRecord(state, mon);
            u16 species = shown ? shown->species : mon.species;
            if (!shown && mon.fakeParam != 0)
            {
                const Pk7 fake = ReadPokemonParam(mon.fakeParam);
                if (fake.form != Pk7Form::Invalid && fake.species >= 1 && fake.species <= 807)
                    species = fake.species;
            }
            out.name = Cached(s_speciesNames, species, LookupSpecies, state);
            const bool unknownTypes = !shown && species != mon.species;
            for (u8 i = 0; i < 3; i++) out.types[i] = unknownTypes ? (u8)18 : (shown ? shown : &mon)->types[i];
            for (u8 i = 0; i < 7; i++) out.stages[i] = mon.stages[i];
            return out;
        };
        snap.playerInfo = info(state.player);
        {
            // The second battler on each side: in doubles, and the foe's ally in an SOS battle
            // (a wild battle whose foe side has a second live record). Trainer singles keep a
            // bench in record 1, so they never show one.
            const bool doubles = state.battleFormat == 1;
            // Multi battles (the Battle Tree's Multi, story tag battles): each side is two
            // trainers. The ally is the partner's (client 2) first record and the second foe the
            // other foe trainer's (client 3); record 1 of clients 0 and 1 is their bench (seen
            // 2026-11-28: the plate showed the player's benched Araquanid as the ally).
            const bool multi = doubles && state.kind != BattleKind::Royal
                               && (state.partyCount[2] != 0 || state.partyCount[3] != 0);
            const BattleMon &foe2 = multi && state.partyCount[3] != 0 ? state.clients[3][0] : state.clients[1][1];
            const BattleMon &mine2 = multi && state.partyCount[2] != 0 ? state.clients[2][0] : state.clients[0][1];
            bool showFoe2 = (doubles || state.kind == BattleKind::Wild) && LiveBattleRecord(foe2);
            const bool showMine2 = doubles && state.kind != BattleKind::Royal && LiveBattleRecord(mine2);
            // The D / E doubles plates on a side with two (doubles throughout; an SOS foe
            // side while its ally is up). The foe party rail: one trainer's party only.
            s_foeTwo = (doubles && state.kind != BattleKind::Royal) || showFoe2;
            s_mineTwo = doubles && state.kind != BattleKind::Royal;
            s_foeRailCount = 0;
            if (Screens::Wire::FoeRailKnown(state.kind, multi))
            {
                s_foeRailCount = std::min<int>(state.partyCount[1], 6);
                for (int r = 0; r < 6; r++)
                {
                    const BattleMon &m = state.clients[1][r];
                    Screens::Wire::RailMon &out = s_foeRail[r];
                    out = Screens::Wire::RailMon();
                    if (r >= s_foeRailCount) continue;
                    out.present = m.address != 0 && m.species >= 1 && m.species <= 807;
                    out.hp = m.hp;
                    out.maxHp = m.maxHp;
                    out.status = m.status;
                    out.teamIndex = m.partyIndex;
                }
            }
            s_twoOwn = doubles && !multi && state.kind != BattleKind::Royal;
            s_royalHud = state.kind == BattleKind::Royal;
            if (s_linkHud != state.link) { s_linkHud = state.link; s_platesDirty = true; }
            // The player's first plate is always its first active record (state.player can be the
            // second one, while it chooses a move in doubles).
            const BattleMon *mons[PlateCount] = { &state.clients[0][0], &state.opponent, &mine2, &foe2 };
            // The first foe fainted and its ally fights on (SOS): the ally takes the top plate.
            if (showFoe2 && !LiveBattleRecord(state.opponent))
            {
                mons[1] = &foe2;
                showFoe2 = false;
            }
            for (int i = 0; i < PlateCount; i++)
            {
                s_plates[i].name = info(*mons[i]).name;
                s_plates[i].level = mons[i]->level;
                s_plates[i].hp = mons[i]->hp;
                s_plates[i].maxHp = mons[i]->maxHp;
                s_plates[i].valid = mons[i]->address != 0 && mons[i]->maxHp != 0
                                    && (i < 2 || (i == 2 ? showMine2 : showFoe2));
                // A Battle Royal has three foes and the game keeps its own four HP bars up in the
                // corners: one HD foe plate would show only one of them, so it is left out.
                if (i == 1 && state.kind == BattleKind::Royal)
                    s_plates[i].valid = false;
                // A foe that fainted: its plate leaves once the HP bar has drained (the game's
                // box slides away then; ours stayed up, empty, until the fade). Counted from the HP
                // the plate draws (it follows the game's bar), not the battle data's, which is 0 as
                // soon as the damage is worked out: the plate left before the bar drained and a
                // knockout's drain was never seen (tester, Mac alpha.8, 3 Dec).
                static u16 s_zeroFrames[PlateCount] = {};
                s_zeroFrames[i] = s_plates[i].valid && mons[i]->hp == 0 && s_shownHp[i] == 0
                                  ? (u16)std::min(s_zeroFrames[i] + 1, 1000) : 0;
                if ((i == 1 || i == 3) && s_zeroFrames[i] > 45)
                    s_plates[i].valid = false;
                // The record's own extra (the second plates had none: no gender, shiny mark).
                static const PartyExtra none;
                const PartyExtra *found = &none;
                const PartyExtra *all[8] = { &s_extra[0], &s_foeExtra, &s_extra[1], &s_foe2Extra,
                                             &s_extra[2], &s_extra[3], &s_extra[4], &s_extra[5] };
                for (const PartyExtra *e : all)
                    if (e->valid && e->record == mons[i]->address && mons[i]->address != 0)
                    {
                        found = e;
                        break;
                    }
                const PartyExtra &extra = *found;
                const bool mine = extra.valid && extra.record == mons[i]->address;
                // The battle's own condition, foes too. The game copies the one a Pokemon comes in with into the
                // record when the battle starts, and writes it back to the Pokemon's data only when the form changes and
                // after the battle: in between that data still says PAR after a Paralyze Heal, and nothing when poisoned.
                s_plates[i].status = mons[i]->address != 0 ? mons[i]->status : 0;
                // Pokérus only on the player's side (the game never shows a foe's).
                const bool playerSide = i == 0 || i == 2;
                s_plates[i].pokerus = mine && playerSide ? extra.pokerus : 0;
                if (mine && playerSide) ApplyMarksTest(s_plates[i].status, s_plates[i].pokerus);
                s_plates[i].gender = mine ? extra.gender : 2;
                s_plates[i].shiny = mine && extra.shiny;
                s_plates[i].hiddenAbility = mine && extra.hiddenAbility;
                if (playerSide && mine && !extra.nickname.empty())      // the second of a double too
                    s_plates[i].name = extra.nickname;
                s_plates[i].types = i == 1 || i == 3 ? Screens::BattlerTypesText(mons[i]->types) : std::string();
                for (int t = 0; t < 3; t++)
                    s_plates[i].typeIds[t] = i == 1 || i == 3 ? mons[i]->types[t] : (u8)0xFF;
                s_plates[i].species = mons[i]->species;
                s_plates[i].record = mons[i]->address;
                s_plates[i].form = mine ? extra.form : 0;
                s_plates[i].egg = mine && extra.egg;
                s_plates[i].stages = Screens::StatStagesText(mons[i]->stages);
                for (int k = 0; k < 7; k++)
                    s_plates[i].stage[k] = mons[i]->stages[k] <= 12 ? (s8)((int)mons[i]->stages[k] - 6) : (s8)0;
                if (const u32 test = MarksTestFlags()) ApplyPlateMarksTest(s_plates[i], test, playerSide);
                // Illusion: the plate shows what the game shows, the Pokemon it is disguised as
                // (name, icon, gender, shiny; a foe's types), until the disguise breaks. It read
                // the real one (a player, beta.8: "Larp" and a Zorua icon over a Buneary), which
                // on a foe's Zoroark gave the trick away.
                if (mine && extra.viewSpecies != 0 && mons[i]->fakeParam != 0)
                {
                    s_plates[i].species = extra.viewSpecies;
                    s_plates[i].form = extra.viewForm;
                    s_plates[i].gender = extra.viewGender;
                    s_plates[i].shiny = extra.viewShiny;
                    s_plates[i].hiddenAbility = false;
                    s_plates[i].egg = false;
                    s_plates[i].name = playerSide && !extra.viewName.empty() ? extra.viewName
                                       : Cached(s_speciesNames, extra.viewSpecies, LookupSpecies, state);
                    if (i == 1 || i == 3)
                    {
                        const BattleMon *shown = DisguiseRecord(state, *mons[i]);
                        s_plates[i].types = shown ? Screens::BattlerTypesText(shown->types) : std::string();
                        for (int t = 0; t < 3; t++)
                            s_plates[i].typeIds[t] = shown ? shown->types[t] : (u8)0xFF;
                    }
                }
                // What the game's text calls it (the message flag's names): the player's own by
                // nickname, unless disguised (then as the plate shows the disguise).
                const bool disguised = mine && extra.viewSpecies != 0 && mons[i]->fakeParam != 0;
                s_plates[i].said = mine && playerSide && !disguised && !extra.nickname.empty() ? extra.nickname : s_plates[i].name;
            }
        }
        // The party strip, in battle order (slot 0 is the active one).
        {
            Strip strip;
            strip.count = (u8)std::min<u32>(state.partyCount[0], 6);
            for (int i = 0; i < strip.count; i++)
            {
                const BattleMon &mon = state.party[i];
                strip.species[i] = mon.species;
                strip.hp[i] = mon.hp;
                strip.maxHp[i] = mon.maxHp;
                strip.status[i] = mon.status;
                const bool mine = s_extra[i].valid && s_extra[i].record == mon.address;
                strip.form[i] = mine ? s_extra[i].form : 0;
                strip.gender[i] = mine ? s_extra[i].gender : 2;
                strip.egg[i] = mine && s_extra[i].egg;
                // Keep what was looked up already; UpdateIcons refreshes it.
                if (s_strip.species[i] == strip.species[i] && s_strip.form[i] == strip.form[i])
                {
                    strip.icon[i] = s_strip.icon[i];
                    strip.ready[i] = s_strip.ready[i];
                }
            }
            s_strip = strip;
        }
        // Target cursor is meaningful only on the target page. Keep its identity
        // for the next Command panel, then fall back if that foe has fainted.
        if (s_menu.Page() == Screens::BattlePage::Target) {
            const BattleTargetRef ref = TargetRecord(state.kind, s_menu.Cursor());
            const BattleMon &target = state.clients[ref.client][ref.record];
            if (ref.client == 1 && LiveBattleRecord(target)) s_infoFoe = target.address;
        }
        const u8 foeRecord = LiveFoeRecord(state.clients[1], s_infoFoe);
        const BattleMon foe = foeRecord < 6 ? state.clients[1][foeRecord] : BattleMon();
        s_infoFoe = foe.address;
        if (foe.address) snap.foeInfo = info(foe);
        // Read a caught bit once per active species; reset across battle boundaries.
        // Retry failed paths rather than caching a failed read as uncaught.
        if (state.kind == BattleKind::Wild) {
            // The save's Pokédex caught bit for a species (-1 if it can't be read now).
            const auto caughtOf = [](u16 species) -> int {
                if (species < 1 || species > 807) return -1;
                const auto read32 = [](u32 at) { u32 v = 0; Process::Read32(at, v); return v; };
                const u32 manager = read32(0x6A59C4);
                const u32 game = manager ? read32(manager + 0x24) : 0;
                const u32 save = game ? read32(game + 4) : 0;
                if (!save || read32(save) != 0x64F4A0 || read32(save + 0x23DC) != 0x64F550
                    || read32(save + 0x23E0) != 0x2F120F17)
                    return -1;
                u8 byte = 0;
                return Process::Read8(save + 0x23DC + 0x8C + CaughtByte(species), byte) ? (CaughtBit(species, byte) ? 1 : 0) : -1;
            };
            const u16 species = foe.species;
            if (s_caughtSpecies != species)
            {
                const int c = caughtOf(species);
                if (c >= 0)
                {
                    s_caught = c == 1;
                    s_caughtSpecies = species;
                }
            }
            snap.foeInfo.caught = s_caughtSpecies == species && s_caught;
            // The foes' plates each by the species they show: an SOS ally has its mark too (seen missing on the Thor: two
            // Pikipek, only the first marked), and the first foe's is not the one the target page's cursor stands on.
            for (const int i : { 1, 3 })
            {
                CaughtMark &mark = s_caughtMark[i == 3];
                const u16 shown = i == 1 || s_plates[i].valid ? s_plates[i].species : (u16)0;
                if (shown != 0 && mark.species != shown)
                {
                    const int c = caughtOf(shown);
                    if (c >= 0) mark = CaughtMark{ shown, c == 1 };
                }
                s_plates[i].caught = shown != 0 && mark.species == shown && mark.caught;
            }
            s_allyDebug = Utils::Format("ally plate valid %d species %u cached %u caught %d", (int)s_plates[3].valid,
                                        (unsigned)s_plates[3].species, (unsigned)s_caughtMark[1].species, (int)s_plates[3].caught);
        }
        // SOS verified; true-double second active slot still inferred.
        // Restrict choices to opponents; self/ally-target moves use the game.
        for (u8 i = 0; i < 4; i++) {
            const BattleTargetRef ref = TargetRecord(state.kind, i);
            const BattleMon &target = state.clients[ref.client][ref.record];
            // Our own Pokemon by their nicknames, as the game's target buttons ("Hobbes", not
            // "Incineroar"; Battle Tree double, 8 Dec).
            std::string name = info(target).name;   // Illusion: the disguise's name
            if (ref.client == 0 && target.address != 0)
                for (const PartyExtra &e : s_extra)
                    if (e.valid && e.record == target.address && !e.nickname.empty())
                    {
                        name = e.nickname;
                        break;
                    }
            snap.targets[i] = Screens::MakeTargetSlot(state.kind, state.battleFormat, i, target,
                name, state.choosing < 2 ? state.choosing : 0);
            if (state.kind == BattleKind::Unknown || (state.kind != BattleKind::Royal
                && (state.partyCount[2] != 0 || state.partyCount[3] != 0))) snap.targets[i].live = false;
            // The D / E hexes' gauge and icon, from the plate read from the same record (or
            // the record's own HP); only for those looks, so the stock page's snapshot is as before.
            if (GetSettings().uiStyle != UiStyle::Current && UI::Record::HostDrawsSlices() && snap.targets[i].live)
            {
                const Screens::Wire::TargetVitals v = Screens::Wire::TargetFromPlates(WirePlates(), target.address, target.hp, target.maxHp);
                snap.targets[i].hp = v.hp;
                snap.targets[i].maxHp = v.maxHp;
                TargetFace &face = s_targetFace[i];
                const BattleMon *shown = DisguiseRecord(state, target);
                const u32 param = v.icon != 0 ? 0 : shown ? shown->pokemonParam : target.fakeParam != 0 ? target.fakeParam : target.pokemonParam;
                // The next battle's Pokemon can lie at the same address: whose picture it is, is the species in the
                // battle's own record too (a second Battle Royal's targets showed the first one's Pokemon, 27 Dec).
                const u16 of = shown ? shown->species : target.species;
                if (param != face.param || of != face.of)
                {
                    face = TargetFace();
                    face.param = param;
                    face.of = of;
                    const Pk7 mon = param != 0 ? ReadPokemonParam(param) : Pk7();
                    if (param != 0 && mon.form != Pk7Form::Invalid && mon.species >= 1 && mon.species <= 807)
                    {
                        face.species = mon.species;
                        face.form = mon.altForm;
                        face.gender = mon.gender;
                    }
                }
                snap.targets[i].icon = v.icon != 0 ? v.icon : face.ready ? face.icon : 0;
                s_targetPlate[i] = (s8)v.plate;
            }
            else
                s_targetPlate[i] = -1;
            if (target.address == 0) s_targetFace[i] = TargetFace();
            else s_targetFace[i].name = name;
            s_targetRef[i] = ref;
        }
        snap.otherVtable = state.menu == BattleMenu::Other || state.menu == BattleMenu::Question
                           || state.menu == BattleMenu::Target ? state.menuVtable : 0;
        snap.question = state.question;
        // "Use next Pokemon?" often comes with the number of a message before it (0 right after a switch, 22 Dec; 0x50
        // after "But it failed!", 23 Dec). A question with two answers while ours has fainted in a wild battle and a foe
        // stands is that one; learning a move has its own number.
        if (state.menu == BattleMenu::Question && snap.question != Screens::QuestionForgetMove && state.kind == BattleKind::Wild
            && state.player.address != 0 && state.player.hp == 0 && state.opponent.address != 0
            && (state.opponent.hp != 0 || snap.question == 0
                || (state.clients[1][1].address != 0 && state.clients[1][1].hp != 0)))   // called for help
            snap.question = Screens::QuestionNextPokemon;
        // The switch prompt's setting, look, and the names its message may hold (the
        // foe's party as the battle data has it; only read here, nothing is written).
        // Drawn by the host only (the D / E kit is display-resolution art): without it, the game's screen.
        snap.switchPromptOn = GetSettings().switchPrompt && UI::Record::HostActive();
        snap.uiStyle = GetSettings().uiStyle;
        // The D/E motion clock and [display] menu_motion.
        snap.nowMs = (u32)osGetTime();
        if (snap.nowMs == 0) snap.nowMs = 1;
        snap.reducedMotion = GetSettings().reducedMotion;
        snap.motionOff = GetSettings().menuMotion == 2;
        ReadFastInput(state, snap);
        snap.foeNames.clear();
        snap.foeIcons.clear();
        if (snap.switchPromptOn && state.menu == BattleMenu::Question)
            for (u8 r = 0; r < 6 && r < state.partyCount[1]; r++)
                if (state.clients[1][r].address && state.clients[1][r].species >= 1 && state.clients[1][r].species <= 807)
                {
                    snap.foeNames.push_back(Cached(s_speciesNames, state.clients[1][r].species, LookupSpecies, state));
                    // The flag's disc shows the incoming Pokemon's own icon (the game's,
                    // through the icon service; nothing bundled). Form and gender not read here: 0.
                    snap.foeIcons.push_back(UI::Icons::Index(state.clients[1][r].species, 0, 0, false));
                }
        snap.gameCursor = state.cursor;
        snap.listCount = state.listCount;
        snap.activeName = Cached(s_speciesNames, state.player.species, LookupSpecies, state);
        snap.choosing = state.choosing < 6 ? state.choosing : 0;

        const BattleMon &mon = state.player;
        snap.moveCount = Screens::BuildMoveRows(snap.moves, mon.moves, mon.pp, mon.maxPp, state.moveType,
                                                state.moveEffect, state.menu == BattleMenu::Moves ? state.listCount : 0);
        for (u8 i = 0; i < snap.moveCount; i++)
        {
            Screens::MoveRow &row = snap.moves[i];
            row.spread = IsSpreadMove(row.move);
            row.name = Cached(s_moveNames, row.move, LookupMove, state);
            row.description = Cached(s_moveDescriptions, row.move, LookupDescription, state);
            // Details always come from the loaded move table; list type and
            // effectiveness still take precedence over the table's type.
            const UI::MoveInfo info = UI::AssetMove(row.move);
            if (info.valid)
            {
                if (row.type == 0xFF)
                    row.type = info.type;
                row.power = info.power;
                row.accuracy = info.accuracy;
                row.category = info.category;
                row.target = info.target;
            }
            if (row.type != 0xFF)
                row.typeName = UI::AssetTypeName(row.type);
        }
        // The game rates moves only against species it already knows; against a new one its
        // list still carries a value, which drew a plain ring on every move (brokenfate921,
        // 15 Dec: Peck on Makuhita). One foe only: when the game's mark on any damaging move
        // disagrees with the type chart, it isn't rating this foe, so no marks at all, as in
        // the game. (Abilities the chart doesn't know can hide them too: no mark beats a wrong one.)
        if (state.menu == BattleMenu::Moves && state.battleFormat != 1 && snap.foeInfo.types[0] < 18
            && !(state.kind == BattleKind::Wild && LiveBattleRecord(state.clients[1][1])))
        {
            bool disagree = false;
            for (u8 i = 0; i < snap.moveCount; i++)
            {
                const Screens::MoveRow &row = snap.moves[i];
                if (row.effect > 3 || row.type >= 18 || (row.category != 1 && row.category != 2))
                    continue;
                // (Freeze-Dry on Water is the game's "super effective", by its type alone it would not be.)
                if (Screens::MoveEffect(row.move, row.type, snap.foeInfo.types) != row.effect
                    && Screens::TypeEffect(row.type, snap.foeInfo.types) != row.effect)
                    disagree = true;
            }
            if (disagree)
            {
                for (u8 i = 0; i < snap.moveCount; i++)
                    snap.moves[i].effect = 0xFF;
                s_effectHidden++;
            }
        }

        // The battle party, battle order, with the party's nicknames.
        const bool lists = state.menu == BattleMenu::Pokemon || state.menu == BattleMenu::PokemonPage
                           || state.menu == BattleMenu::Bag;
        static bool listsBefore = false;
        static u32 extraFrames = 0;
        bool reordered = s_foeExtra.record != state.opponent.address;
        for (u8 i = 0; i < state.partyCount[0] && i < 6; i++)
            reordered = reordered || s_extra[i].record != state.party[i].address;
        if (reordered || (lists && !listsBefore) || ++extraFrames % 30 == 0)
            ReadPartyExtra(sceneManager, state);
        listsBefore = lists;
        snap.partyCount = state.partyCount[0] < 6 ? state.partyCount[0] : 6;
        for (u8 i = 0; i < snap.partyCount; i++)
        {
            const BattleMon &mon = state.party[i];
            Screens::BattlePartyMon &out = snap.party[i];
            out.species = Cached(s_speciesNames, mon.species, LookupSpecies, state);
            out.name = out.species;
            out.level = mon.level;
            out.hp = mon.hp;
            out.maxHp = mon.maxHp;
            out.type = mon.types[0];
            out.status = mon.hp != 0 ? mon.status : 0;      // the battle's own (see the plates)
            if (s_extra[i].record == mon.address && s_extra[i].valid)
            {
                const PartyExtra &extra = s_extra[i];
                if (!extra.nickname.empty())
                    out.name = extra.nickname;
                out.item = extra.item;
                out.itemId = extra.itemId;
                out.egg = extra.egg;
                out.shiny = extra.shiny;
                out.hiddenAbility = extra.hiddenAbility;
                out.gender = extra.gender;
            }
        }
        // The D / E Pokemon list's Summary, of the one under the cursor, once its menu is open.
        const u8 at = s_menu.Cursor();
        if ((s_menu.PopupOpen() || s_menu.SummaryOpen()) && s_menu.Page() == Screens::BattlePage::Party && s_menu.PanelPage()
            && at < snap.partyCount && !snap.party[at].egg)
        {
            const BattleMon &one = state.party[at];
            Screens::BattleSummary &sum = snap.summary;
            sum.slot = at;
            for (int i = 0; i < 2; i++) sum.types[i] = one.types[i] < 18 ? one.types[i] : 0xFF;
            sum.ability = UI::AssetAbilityName(one.ability);
            for (int i = 0; i < 4; i++)
            {
                if (one.moves[i] == 0) continue;
                Screens::BattleSummary::Move &move = sum.moves[i];
                move.id = one.moves[i];
                move.name = Cached(s_moveNames, one.moves[i], LookupMove, state);
                move.pp = one.pp[i];
                move.maxPp = one.maxPp[i];
                const UI::MoveInfo info = UI::AssetMove(one.moves[i]);
                if (info.valid)
                {
                    move.type = info.type;
                    move.category = info.category;
                }
            }
            if (s_extra[at].record == one.address && s_extra[at].valid)
                for (int i = 0; i < 5; i++) sum.stats[i] = s_extra[at].stats[i];
        }
        snap.ownInBattle = s_twoOwn ? 2 : 1;

        if (snap.partyCount > 0)
        {
            snap.activeShiny = snap.party[0].shiny;
            snap.activeHiddenAbility = snap.party[0].hiddenAbility;
        }
        snap.foeShiny = s_foeExtra.shiny;
        snap.foeHiddenAbility = s_foeExtra.hiddenAbility;

        // The Z list's gold rows are found by a pixel probe; a gold-ish row (a Fire move's
        // orange) gave false positives without the host (Mac, Hala's grand trial: Fire Fang
        // marked "Z" with a Normalium Z, Z mode on). Keep only slots whose move the held
        // crystal can power, which the game's real Z list always is.
        if (snap.zSlots)
        {
            // The game's own move list says which slots have a Z-Move; use it when it is there.
            // The held crystal was the only check before, and when its read failed (no item
            // found for the chooser) every lit row was dropped: the menu waited for Z rows that
            // never came, then gave up (a player, beta.14, Arcanine with Firium Z: Fire Fang and
            // Flame Charge, broken after a double battle, even in singles).
            const u16 crystal = snap.choosing < snap.partyCount ? snap.party[snap.choosing].itemId : 0;
            const bool listed = state.menu == BattleMenu::Moves && state.listAddress != 0;
            u8 keep = 0;
            for (u8 i = 0; i < snap.moveCount && i < 4; i++)
                if ((snap.zSlots & (1u << i))
                    && (listed ? (state.listZ & (1u << i)) != 0
                               : crystal != 0 && Screens::ZCrystalMatches(crystal, snap.moves[i].move, snap.moves[i].type)))
                    keep |= (u8)(1u << i);
            static u8 s_dropLogged = 0xFF;
            if (keep != snap.zSlots && s_dropLogged != snap.zSlots)
                s_zDebug = (Utils::Format("battle-ui: Z rows %X kept %X (list %X, listed %d, crystal %u, chooser %u)",
                                         snap.zSlots, keep, state.listZ, listed ? 1 : 0, crystal, snap.choosing));
            s_dropLogged = keep != snap.zSlots ? snap.zSlots : 0xFF;
            snap.zSlots = keep;
        }

        // Looked up once per opening of the Bag (up to 960 Pokémon to decode
        // when the boxes are full): nothing is caught while it is open.
        static bool bagOpen = false, bagNoRoom = false;
        if (state.menu != BattleMenu::Bag)
            bagOpen = false;
        else if (!bagOpen)
        {
            bagOpen = true;
            bagNoRoom = state.partyCount[0] >= 6 && BoxesFull(ReadBoxStorage());
        }
        if (state.menu == BattleMenu::Bag)
        {
            snap.bagNoRoom = bagNoRoom;
            snap.bagPocket = state.bagPocket;
            snap.bagItemPage = state.bagItemPage;
            snap.bagPick = state.bagPick;
            snap.bagPickCursor = state.bagPickCursor;
            snap.bagPageIndex = state.bagPageIndex;
            snap.bagItemCount = state.bagItemCount;
            for (u8 i = 0; i < state.bagItemCount; i++)
            {
                snap.bagItems[i].id = state.bagItems[i].item;
                snap.bagItems[i].count = state.bagItems[i].count;
                snap.bagItems[i].name = Cached(s_itemNames, state.bagItems[i].item, LookupItem, state);
            }
        }
        s_snap = snap;
    }

    static void SetCapture(u32 keys)
    {
        if (keys == s_captured)
            return;
        if (keys != 0)
            InputCaptureBegin(keys, true, false);
        else
            InputCaptureEnd();
        s_captured = keys;
    }

    void BattleScreenUpdate(u32 sceneManager, const std::string &scene, std::vector<std::string> &log)
    {
        if (!s_zDebug.empty())
        {
            log.push_back(s_zDebug);
            s_zDebug.clear();
        }
        if (s_allyDebug != s_allyLogged)
        {
            s_allyLogged = s_allyDebug;
            log.push_back("battle-ui: " + s_allyDebug);
        }
        s_frames++;
        if (s_layoutLog)
        {
            const BattleLayout layout = s_menu.Layout();
            log.push_back(std::string("battle-ui: layout ") + (layout == BattleLayout::Bar ? "bar"
                          : layout == BattleLayout::Rail ? "rail" : "classic"));
            s_layoutLog = false;
        }
        // A catch ends in the Pokédex scene (Zukan) with the nickname
        // question; the helper stays up there until the next scene. After an evolution the
        // catch's Pokédex comes later (CatchScenes.hpp) and counts once its question shows.
        static CatchScenes catchScenes;
        catchScenes.Enter(scene);
        bool afterCatch = catchScenes.afterCatch;
        const bool afterEvolution = catchScenes.afterEvolution;
        // A gift Pokémon (Type: Null, an egg...) registers the same way, straight from the field.
        if (scene == SceneDex && AutoPanelDexRegistration())
            afterCatch = true;
        const bool inBattle = s_enabled && scene == SceneBattle;
        if (inBattle && s_frames % 2 == 0)
            ReadSnapshot(sceneManager);
        else if (inBattle)
            // The clock of the D / E motions, every frame. It only came with the snapshot, every second
            // frame: the battle menus moved at half the battle's 30 frames, and a press showed late.
            s_snap.nowMs = std::max<u32>(1, (u32)osGetTime());
        if (!inBattle)
        {
            s_gameMenuWaits = false;
            PerfGate::NoteMenu(PerfGate::LogMenu::Other);
            // Back in the field the battle is over: its foe is no "Caught!" card any more. A
            // catch reaches its Pokedex questions without the field (Battle -> Zukan, maybe via
            // an evolution or a summary); a gift or a QR scan comes from the field and showed the
            // last battle's foe as caught (a player, beta.25: a QR Ash-cap Pikachu got a card
            // with the earlier wild battle's Pokemon).
            if (scene == SceneField)
            {
                s_lastFoe = Plate();
                s_lastFoe2 = Plate();
            }
            s_caughtSpecies = 0;
            s_caughtMark[0] = s_caughtMark[1] = CaughtMark();
            s_caught = false;
            s_infoFoe = 0;
            for (PartyExtra &extra : s_extra) extra = PartyExtra();
            s_foeExtra = PartyExtra();
            s_foe2Extra = PartyExtra();
            s_snap = Screens::BattleSnapshot();
            // As ReadSnapshot: without them the page after a catch was the Current one.
            s_snap.uiStyle = GetSettings().uiStyle;
            s_snap.nowMs = std::max<u32>(1, (u32)osGetTime());
            s_snap.reducedMotion = GetSettings().reducedMotion;
            s_snap.motionOff = GetSettings().menuMotion == 2;
            s_snap.afterCatch = s_enabled && afterCatch && scene == SceneDex;
            // Stars Deluxe: once the game asks its question (nickname?) and the host draws, the
            // HD dialogue box and choice panel show it (Dialogue.cpp, FieldChoice.cpp): the
            // helper and the bottom-screen window stay off.
            std::string l1, l2, who;
            std::vector<std::string> labels;
            int cursor = -1;
            // Latched from the first question until the after-catch scene ends, so the messages
            // that follow ("... has been sent to a Box!") stay in HD too.
            s_catchQuestion = (s_snap.afterCatch || (s_enabled && afterEvolution && scene == SceneDex))
                              && UI::Record::HostActive()
                              && (s_catchQuestion || (FieldDialogueLines(l1, l2, who) && ButtonChoices(labels, cursor)));
            if (s_catchQuestion)
                s_snap.afterCatch = false;
            // A nickname given on the keyboard: the card still said the species ("Lillipup" after
            // naming it "Pup", Thor). The game's next line names it (English, the supported
            // language; elsewhere the card keeps the species).
            // The game's question names the caught Pokémon ("Would you like to give Gumshoos a
            // nickname?"): the card is the foe of that name (either foe of an SOS battle), or none.
            if (s_catchQuestion && (s_lastFoe.valid || s_lastFoe2.valid) && FieldDialogueLines(l1, l2, who))
            {
                static const std::string pre = "Would you like to give ", post = " a nickname?";
                const std::string q = l2.empty() ? l1 : l1 + " " + l2;
                if (q.size() > pre.size() + post.size() && q.compare(0, pre.size(), pre) == 0
                    && q.compare(q.size() - post.size(), post.size(), post) == 0)
                {
                    const std::string name = q.substr(pre.size(), q.size() - pre.size() - post.size());
                    if (!(s_lastFoe.valid && s_lastFoe.name == name))
                    {
                        if (s_lastFoe2.valid && s_lastFoe2.name == name)
                        {
                            log.push_back("battle-ui: caught card is the second foe, " + name);
                            s_lastFoe = s_lastFoe2;
                        }
                        else if (s_lastFoe.valid)
                        {
                            log.push_back("battle-ui: caught card dropped (" + s_lastFoe.name + " is not " + name + ")");
                            s_lastFoe = Plate();
                        }
                        s_lastFoe2 = Plate();
                    }
                }
            }
            if (s_catchQuestion && s_lastFoe.valid && FieldDialogueLines(l1, l2, who))
            {
                static const std::string pre = "Where do you want to send ", post = " to?";
                if (l1.size() > pre.size() + post.size() && l1.compare(0, pre.size(), pre) == 0
                    && l1.compare(l1.size() - post.size(), post.size(), post) == 0)
                {
                    const std::string name = l1.substr(pre.size(), l1.size() - pre.size() - post.size());
                    if (name != s_lastFoe.name && name.size() <= 24)
                    {
                        log.push_back("battle-ui: caught card name " + s_lastFoe.name + " -> " + name);
                        s_lastFoe.name = name;
                    }
                }
            }
            // How many choices the game offers now: the card stays clear of a long list.
            s_catchChoices = s_catchQuestion && ButtonChoices(labels, cursor) ? (int)labels.size() : 0;
        }
        else
            s_catchQuestion = false;
        s_snap.actionRunning = ActionRunning();
        s_snap.lIsA = GameLIsA();
        if (s_powerStepRunning && !s_snap.actionRunning) {
            s_powerStepSucceeded = ActionSucceeded();
            s_powerStepRunning = false;
        }
        s_snap.powerStepSucceeded = s_powerStepSucceeded;
        s_snap.panelKey = KeysToString(GetSettings().panelKey);
        {
            std::string l1, l2;
            s_snap.promptText = BattleMessageLines(l1, l2) ? l1 + (l2.empty() ? "" : " " + l2) : std::string();
        }
        PublishPlates(inBattle && s_snap.inBattle, log);

        // A Pokémon wants a fifth move: the move-learning screen takes it,
        // and the "the game asks" helper stays away.
        // Stars Deluxe: outside battle (a TM or a Rare Candy) the forget screen is its own scene.
        const bool teachScene = s_enabled && scene == "WazaOshie";
        const u32 pressed = inBattle || teachScene ? CaptureRealPressed() : 0;
        const MoveLearnFrame learn = MoveLearnUpdate(sceneManager, inBattle || teachScene, pressed, BattleScale(), log);
        {
            // There the HD page replaces the game's screen, shown large by default: the panel
            // goes off while the page is up (and AutoPanel decides again at the next scene).
            static bool teachPanelOff = false;
            if (teachScene && learn.asked && GetPanelMode() != PanelMode::Off)
            {
                SetPanelMode(PanelMode::Off);
                AutoPanelManualOverride();
                teachPanelOff = true;
                log.push_back("move-learn: teaching page up, panel off");
            }
            else if (!teachScene)
                teachPanelOff = false;
        }
        if (learn.asked && (s_snap.menu == Screens::GameMenu::Other || s_snap.menu == Screens::GameMenu::Question))
        {
            s_snap.menu = Screens::GameMenu::None;
            s_snap.otherVtable = 0;
        }

        s_menu.SetPanelScale(BattleScale());
        const Screens::BattlePage before = s_menu.Page();
        const u32 beforeFrames = s_menu.Stable();
        const u32 tapKeys = BattleTapKeys(inBattle && s_snap.inBattle, s_menu.Page(),
                                          s_menu.Layout() == BattleLayout::Bar, s_menu.DescriptionOpen(), s_menu.Area(),
                                          s_menu, s_snap);
        // One A in the Bag's list uses the item or throws the ball: not the A that opened the Bag, pressed twice.
        u32 menuKeys = pressed;
        {
            static KeyGuard s_keyGuard;
            const bool settled = s_keyGuard.Settled((u32)s_menu.Page(), ((pressed | CaptureRealHeld()) & Screens::BattleKeys::A) != 0, (u32)osGetTime());
            if (!settled && s_menu.Page() == Screens::BattlePage::Bag) menuKeys &= ~(u32)Screens::BattleKeys::A;
        }
        const Screens::BattleMenuOutput out = s_menu.Update(s_snap, menuKeys | tapKeys);
        {
            // [perf] battle_gate: R (or the chip that stands for it) and a new touch may change the Mega / Z / Burst
            // button; its probe reads every frame for a while (PerfGate::PowerSettleFrames).
            static bool s_touchWas = false;
            u32 tx = 0, ty = 0;
            const bool touch = inBattle && CaptureRealTouch(tx, ty);
            // Back on the list from the move details (L / B, no touch) as well.
            static bool s_detailsWas = false;
            const bool details = inBattle && s_menu.DescriptionOpen();
            if (inBattle && (((pressed | tapKeys) & Screens::BattleKeys::R) || (touch && !s_touchWas) || (s_detailsWas && !details)))
                ActionPowerInput();
            s_touchWas = touch;
            s_detailsWas = details;
        }
        // fast_input's device-test lines (timing per choice, flashed menus,
        // ready-byte candidates).
        for (std::string &line : s_menu.TakeFastLog()) log.push_back(std::move(line));
        for (std::string &line : s_fastLines) log.push_back(std::move(line));
        s_fastLines.clear();
        // Item icons for the Bag's shown rows (the field Bag's cache; one loads per frame). The D / E panel
        // has the balls' too, and while it asks "on which?" the item in question.
        const bool panel = s_menu.PanelPage();
        const u8 at = s_snap.bagPick ? s_snap.bagPageIndex : s_menu.BagCursor();
        if (s_snap.menu == Screens::GameMenu::Bag && (panel || !s_snap.bagPick) && s_snap.bagItemCount > 0)
        {
            u16 ids[Screens::BattleMenu::StyledBagRows];
            const u8 top = s_snap.bagPick ? at : s_menu.BagTop(), rows = s_snap.bagPick ? 1 : s_menu.ShownBagRows();
            int n = 0;
            for (u8 i = top; i < top + rows && i < s_snap.bagItemCount; i++)
                if (panel || !Screens::IsBallItem(s_snap.bagItems[i].id))
                    ids[n++] = s_snap.bagItems[i].id;
            BagWantIcons(ids, n);
            for (u8 i = top; i < top + rows && i < s_snap.bagItemCount; i++)
                s_snap.bagItems[i].icon = BagItemIcon(s_snap.bagItems[i].id);
            // The highlighted item's description (tester, beta.10: the battle Bag said nothing
            // about what an item does).
            s_snap.bagDescription = at < s_snap.bagItemCount ? BagItemDescription(s_snap.bagItems[at].id) : std::string();
        }
        else
            s_snap.bagDescription.clear();
        // The panel's Pokemon list shows what the one under the cursor holds.
        for (Screens::BattlePartyMon &mon : s_snap.party) mon.itemIcon = nullptr;
        if (panel && s_menu.ViewPage() == Screens::BattlePage::Party && s_menu.Cursor() < s_snap.partyCount
            && s_snap.party[s_menu.Cursor()].itemId != 0)
        {
            const u16 id = s_snap.party[s_menu.Cursor()].itemId;
            BagWantIcons(&id, 1);
            s_snap.party[s_menu.Cursor()].itemIcon = BagItemIcon(id);
        }
        if (before == Screens::BattlePage::Command && s_menu.Page() != before && beforeFrames < 120)
            log.push_back(Utils::Format("battle-ui: the game's command menu went after %lu frames", beforeFrames));

        // Logged as the player sees it: the command bar isn't shown during
        // the game's brief command-menu flashes (BattleMenu::ShowFrames).
        const std::string status = s_menu.Visible() ? s_menu.Status(s_snap) : "battle-ui: page hidden";
        if (status != s_status)
        {
            s_status = status;
            log.push_back(status);
        }
        if (out.action != nullptr)
        {
            if (s_menu.Refused())
                log.push_back("battle-ui: the game refused the move: " + s_snap.promptText);
            else
                log.push_back(std::string("battle-ui: chose ") + out.action);
            if (!ActionCommand(out.action, sceneManager, log))
                log.push_back(std::string("battle-ui: no action ") + out.action);
        }
        else if (out.tap != nullptr || out.press != 0)
        {
            // One step of the Pokémon list, Bag or question: the menu looks
            // at the game again once it is done.
            s_step.name = "battle-step";
            s_step.summary = "battle: one tap or press for the native menu";
            s_step.needs = InScene(SceneBattle);
            s_step.steps.clear();
            if (out.tap != nullptr)
                s_step.steps.push_back(std::string(out.tap) == "battle_moves.mega" ? StepBattlePower(false)
                    : std::string(out.tap) == "battle_moves.z_power" ? StepBattlePower(true) : StepTap(out.tap));
            else
                s_step.steps.push_back(StepPress(out.press));
            s_step.steps.push_back(StepWait(10));
            log.push_back(std::string("battle-ui: step ") + (out.tap != nullptr ? out.tap : "press B"));
            const bool power = out.tap && (std::string(out.tap) == "battle_moves.mega"
                                          || std::string(out.tap) == "battle_moves.z_power");
            if (power) s_powerStepSucceeded = false;
            const bool started = ActionStart(s_step, sceneManager, log);
            if (power) s_powerStepRunning = started;
            if (!started) log.push_back("battle-ui: step refused");
        }

        // An action captures everything while it runs and then restores the
        // request it found (ours), so only change ours between actions.
        if (!ActionRunning())
        {
            // The forfeit question's A is the game's: it counts once nobody has pressed it for 0.4 s since the question came.
            static KeyHold s_forfeitHold;
            const u32 aKeys = KeysOfA(GameLIsA());
            const bool wait = s_menu.Forfeit() && s_forfeitHold.Keep(1, ((pressed | CaptureRealHeld()) & aKeys) != 0, (u32)osGetTime());
            SetCapture(out.capture ? out.keys : wait ? aKeys : learn.capture);
        }

        // Stars Deluxe: a game screen the native menu does not know (the choice of where a
        // caught Pokémon goes, a Pokédex page, any other question) is on the bottom screen
        // only. When the host presents that screen itself, in HD, show it as a corner panel
        // for as long as the question is up, so nothing has to be answered blind.
        {
            static bool panelForGame = false;
            // Not in the Pokédex scene after a catch: its registration animation and page are
            // on the top screen, and its nickname question and keyboard are drawn in HD; the
            // panel only covered the "REGISTERED!" banner (owner's-save playtest, 29 Nov).
            const bool unknown = UI::Record::HostActive() && s_menu.Visible()
                                 && s_menu.Page() == Screens::BattlePage::Game && scene != SceneDex;
            AutoPanelSetBattleGamePage(unknown);   // with [panel] auto = on, AutoPanel decides
            PanelSetBattleCovered(UI::Record::HostActive() && s_menu.Visible()
                                  && s_menu.Page() != Screens::BattlePage::Game
                                  && s_menu.Page() != Screens::BattlePage::Hidden);
            if (unknown && !panelForGame && GetPanelMode() == PanelMode::Off)
            {
                SetPanelMode(PanelMode::Panel);
                panelForGame = true;
                log.push_back("battle-ui: game screen without a native page -> " + PanelStatus());
            }
            else if (!unknown && panelForGame)
            {
                if (GetPanelMode() == PanelMode::Panel)
                    SetPanelMode(PanelMode::Off);
                panelForGame = false;
            }
        }

        const bool visible = s_menu.Visible();
        const std::string key = visible ? s_menu.DrawKey(s_snap) + Utils::Format("|z%d", (int)GetSettings().battleSize)
                                        : std::string();
        if (visible != s_visible)
            log.push_back(UI::ScreenBuffer::HeapLog(visible ? "battle shown" : "battle hidden"));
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
    }

    // The game's own picture is black (a fade: the battle ending, a switch to another
    // screen): 12 samples over the screen, all dark. The HUD then steps aside; it stayed on
    // the black after a battle ("gained 10 Exp. Points!", the fainted foe's plate).
    static bool GameScreenBlack(const UI::Surface &fb)
    {
        if (fb.origin == nullptr || fb.width < 16 || fb.height < 16)
            return false;
        for (int iy = 1; iy <= 3; iy++)
            for (int ix = 1; ix <= 4; ix++)
            {
                const s32 x = fb.width * ix / 5, y = fb.height * iy / 4;
                u8 r, g, b;
                UI::ReadPixel(fb.origin + x * fb.stepX + y * fb.stepY, fb.format, r, g, b);
                if (r > 14 || g > 14 || b > 14)
                    return false;
            }
        return true;
    }

    // [perf] black_check = gated: does this callback draw anything of the battle HUD?
    // Flags read without the lock (a frame late at worst); nothing in it, no need to know
    // whether the game's picture is black.
    static bool AnyBattleLayerWanted(void)
    {
        if (s_visible || s_drawCaught.valid || s_drawCaughtWas.valid || s_drawLevel.valid || s_drawLevelWas.valid || s_drawToastCount > 0)
            return true;
        for (int i = 0; i < PlateCount; i++)
            if (s_drawPlates[i].valid)
                return true;
        // The message flag on its way out (PresentPlates' flagOut) outlives its message.
        return s_drawStyled && s_drawFlagOutMs != 0 && osGetTime() - s_drawFlagOutMs < 1000;
    }

    bool BattleScreenOnScreen(const Screen &screen)
    {
        const bool learnDrew = MoveLearnOnScreen(screen);
        if (!screen.IsTop)
            return learnDrew;
        static PerfGate::BlackWatch s_black;
        // This runs in every scene (Panel.cpp PanelCallback): the read below downloaded the top
        // screen from the GPU every frame in the field too (docs/PERF.md). Gated, it reads only
        // while a battle layer is wanted.
        const bool gated = (PerfGate::Get() & PerfGate::BlackGate) != 0;
        const bool calm = s_gameMenuWaits && (PerfGate::Get() & PerfGate::BattleGate) != 0;
        static PerfGate::ReadPace s_blackPace;
        if (s_black.Due(gated, !gated || AnyBattleLayerWanted(), calm)
            && (!gated || s_blackPace.Due(osGetTime(), s_black.Gap())))
        {
            PerfGate::CountFadeRead();
            s_black.Note(GameScreenBlack(SurfaceFromScreen(screen)));
        }
        // Not presented: the host lets a layer go once it is not presented for 150 ms, and
        // shows it again as it was when presenting resumes. (Hide() here made the layers come
        // back as black boxes: they were presented again without being set up.)
        if (s_black.StepAside() && UI::Record::HostActive())
            return learnDrew;
        PresentPlates(SurfaceFromScreen(screen));
        if (!s_visible)
        {
            s_layer.Hide();
            s_infoLayer.Hide();
            s_flagLayer.Hide();     // it kept its host slot after the battle
            UI::ScreenBuffer::GiveBack(Owner);
            return learnDrew;
        }
        bool infoDrew = false;
        bool fresh = false;
        u8 *pixels = UI::ScreenBuffer::Borrow(Owner, fresh);
        if (pixels == nullptr)
        {
            s_layer.Hide();
            s_infoLayer.Hide();
            s_flagLayer.Hide();
            return learnDrew;
        }
        if (fresh)
            s_layerArea = UI::Rect{};   // set up again before anything is presented
        UiInitFont();
        const UI::Surface fb = SurfaceFromScreen(screen);

        // Never wait for the plugin thread here (this is the game's frame):
        // if it is handing over a new state, show the old one this frame.
        if (!s_drawLock.TryLock())
        {
            if (s_visible)
            {
                const UI::Rect area = s_drawMenu.Area();
                if (!s_layer.Matches(fb) || area.x != s_layerArea.x || area.y != s_layerArea.y
                    || area.w != s_layerArea.w || area.h != s_layerArea.h)
                {
                    s_layer.SetupHiRes(fb, area, s_drawMenu.Radius(), UI::MenuSlot, pixels, UI::ScreenBuffer::Bytes);
                    s_layerArea = area;
                    s_dirty = true;
                }
                if (s_dirty)
                {
                    UI::Canvas canvas = s_layer.Begin();
                    // The panel and the Game helper find their own size and the picture's real edge.
                    const bool own = s_drawMenu.PanelPage() || s_drawMenu.HelperPage();
                    if (!own) ScaleBattleLayer(canvas, area);
                    // The other pages all lie at the right: commands, moves, targets, the switch prompt's plates.
                    if (!own)
                        UI::Record::Dock(canvas.RecordSlot(), EdgeDock(s_drawMenu.StyledPage() || s_drawMenu.ViewPage() == Screens::BattlePage::SwitchPrompt,
                                                                       Screens::SwitchPromptLook(s_drawSnap.uiStyle), false));
                    UI::Record::Lift(canvas.RecordSlot(), -s_drawMenu.Lift() / BattleScale());
                    std::vector<UI::Theme::PromptHit> hits;
                    UI::Theme::CapturePrompts(&hits);
                    s_drawMenu.Draw(canvas, s_drawSnap);
                    UI::Theme::CapturePrompts(nullptr);
                    s_promptLock.Lock();
                    s_battlePrompts = hits;
                    s_promptLock.Unlock();
                    s_dirty = false;
                }
            }
            // In HD the plates carry what this window says.
            const bool infoVisible = s_drawMenu.ViewPage() == Screens::BattlePage::Command && !s_drawSnap.foeInfo.name.empty()
                                     && !UI::Record::HostActive();
            if (infoVisible) {
                const UI::Rect area = Screens::BattleInfoArea(s_drawMenu.Layout());
                const std::string key = Screens::BattleInfoKey(s_drawSnap);
                if (!s_infoLayer.Matches(fb)) {
                    s_infoLayer.SetupHiRes(fb, area, 8, UI::BadgeSlot, s_infoPixels.data(), s_infoPixels.size());
                    s_infoKey.clear();
                }
                if (key != s_infoKey) {
                    UI::Canvas infoCanvas = s_infoLayer.Begin();
                    Screens::DrawBattleInfo(infoCanvas, s_drawSnap, s_drawMenu.Layout());
                    s_infoKey = key;
                }
                infoDrew = s_infoLayer.Present(fb);
            } else {
                s_infoLayer.Hide();
                s_infoKey.clear();
            }
            const UI::Rect flagArea = s_visible && !infoVisible ? s_drawMenu.FlagArea(s_drawSnap) : UI::Rect{};
            if (flagArea.w > 0 && (size_t)flagArea.w * flagArea.h * 4 <= s_infoPixels.size())
            {
                if (!s_flagLayer.Matches(fb) || flagArea.x != s_flagArea.x || flagArea.y != s_flagArea.y
                    || flagArea.w != s_flagArea.w || flagArea.h != s_flagArea.h)
                {
                    s_flagLayer.SetupHiRes(fb, flagArea, 0, UI::BadgeSlot, s_infoPixels.data(), s_infoPixels.size());
                    s_flagArea = flagArea;
                    s_flagKey.clear();
                }
                const std::string key = s_drawMenu.FlagKey(s_drawSnap) + Utils::Format("|z%d", (int)GetSettings().battleSize);
                if (key != s_flagKey)
                {
                    UI::Canvas flagCanvas = s_flagLayer.Begin();
                    ScaleBattleLayer(flagCanvas, flagArea);   // the question too, toward its own corner
                    UI::Record::Dock(flagCanvas.RecordSlot(), EdgeDock(true, Screens::SwitchPromptLook(s_drawSnap.uiStyle), true));
                    s_drawMenu.DrawFlag(flagCanvas, s_drawSnap);
                    s_flagKey = key;
                }
                infoDrew = s_flagLayer.Present(fb) || infoDrew;
            }
            else if (s_flagArea.w > 0)
            {
                s_flagLayer.Hide();
                s_flagArea = UI::Rect{};
                s_flagKey.clear();
            }
            s_drawLock.Unlock();
        }
        // True only if the CPU wrote to the frame (see UI::Layer::Present).
        const bool battleDrew = s_layerArea.w > 0 && s_visible && s_layer.Present(fb);
        return learnDrew | battleDrew | infoDrew;
    }

    // The panels as drawn, each scaled by its layer's battle_size (toward a corner: the area
    // shrinks by the scale squared), against the 400 x 240 top screen the HUD is laid out on
    // (shown stretched to the 16:9 screen, which keeps the shares). Rounded corners count as
    // square, the same way before and after.
    std::string BattleScreenHudShare(void)
    {
        float plates = 0, card = 0;
        int panels = 0;
        std::string out = "hudshare:";
        for (int l = 0; l < HudLayers; l++)
        {
            float sum = 0;
            for (int k = 0; k < s_hudCount[l]; k++)
            {
                const UI::Rect &r = s_hudRects[l][k];
                sum += (float)r.w * r.h;
                out += Utils::Format(" %c%d[%ld,%ld %ldx%ld]", l == PlateCount ? 'm' : 'p', l, r.x, r.y, r.w, r.h);
                panels++;
            }
            sum *= s_hudScale[l] * s_hudScale[l];
            (l == PlateCount ? card : plates) += sum;
        }
        out += Utils::Format("\n  plates %.1f%%, message card %.1f%%, total %.1f%% of the screen (%d panels, size %s)",
                             plates * 100.0f / 96000.0f, card * 100.0f / 96000.0f, (plates + card) * 100.0f / 96000.0f, panels,
                             BattleSizeName(GetSettings().battleSize));
        return out;
    }

    void BattleScreenSettleForTest(u32 command, u32 moves) { Screens::BattleMenu::SetSettleForTest(command, moves); }

    void BattleScreenSetEnabled(bool enabled)
    {
        s_enabled = enabled;
        AutoPanelSetNativeBattle(enabled);
    }

    void BattleScreenSetLayout(BattleLayout layout)
    {
        s_menu.SetLayout(layout);
        s_layoutLog = true;
        // DrawKey hands the updated menu to the OSD callback on the next
        // update; its existing area comparison rebuilds the layer there.
    }

    BattleLayout BattleScreenLayout(void)
    {
        return s_menu.Layout();
    }

    bool BattleScreenCatchQuestion(void) { return s_catchQuestion; }

    bool BattleScreenAfterCatch(void)
    {
        return s_snap.afterCatch;
    }

    bool BattleScreenEnabled(void)
    {
        return s_enabled;
    }

    // Test: what each HD plate shows (name, species/form for the icon, level, HP, stat changes,
    // the foe's types), and the newest message toast.
    std::string BattlePlatesStatus(void)
    {
        std::string out = "plates:";
        for (int i = 0; i < PlateCount; i++)
        {
            const Plate &p = s_plates[i];
            if (!p.valid) continue;
            out += Utils::Format("\n  %d \"%s\" sp %u form %u L%u hp %u/%u st %lu", i, p.name.c_str(), p.species, p.form,
                                 p.level, p.hp, p.maxHp, p.status);
            if (!p.stages.empty()) out += " stages [" + p.stages + "]";
            if (!p.types.empty()) out += " types [" + p.types + "]";
        }
        if (s_toastCount > 0)
            out += "\n  toast \"" + s_toasts[0].text + "\"";
        if (s_effectHidden != 0)
            out += Utils::Format("\n  effectiveness marks hidden (game disagreed with the type chart) %lu frames", (unsigned long)s_effectHidden);
        // What the D / E screens were last fed (ui_style alola_edge / honeycomb).
        for (const std::string &line : s_wireLog)
            if (!line.empty()) out += "\n  " + line;
        return out;
    }

    std::string BattleScreenStatus(void)
    {
        return std::string("battle-ui: ") + (s_enabled ? "on" : "off") + Utils::Format(", capture %08lX; ", s_captured)
               + s_menu.Status(s_snap).substr(11) + "; " + MoveLearnStatus()
               + Utils::Format("; cinema %d reveal %lu frames %lu toasts-off %d gauge %lu (moves %lu) exp %ld still %lu",
                               s_cinema ? 1 : 0, s_cinemaReveal, s_cinemaFrames, s_cinemaToastsOff ? 1 : 0,
                               s_cinemaGauge, BattleHpGaugeMoves(), (long)s_cinemaExp, s_cinemaStill)
               + "; z text back on \"" + s_zEndedBy + "\"" + BattleGaugeDebug();
    }
}
