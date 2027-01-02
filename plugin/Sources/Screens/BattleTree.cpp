#include "Screens/BattleTree.hpp"
#include "Buttons.hpp"
#include "Cursor.hpp"
#include "Panel.hpp"
#include "Screens/PromptTaps.hpp"

#include <cstring>
#include <string>
#include <vector>

#include <3ds.h>

#include "AutoPanel.hpp"
#include "Box.hpp"
#include "Lang.hpp"
#include "Party.hpp"
#include "SceneStack.hpp"
#include "SpeciesData.hpp"
#include "LinkGuard.hpp"
#include "Screens/OnlineBattle.hpp"
#include "Screens/OnlineTrade.hpp"
#include "Screens/TeamSelect.hpp"
#include "Screens/TreeStyled.hpp"
#include "Screens/Dialogue.hpp"
#include "Screens/OnlineFlow.hpp"
#include "Screens/OnlinePlaza.hpp"
#include "Settings.hpp"
#include "UI/Design.hpp"
#include "UI/IconService.hpp"
#include "UI/PokeIcons.hpp"
#include "UI/Device.hpp"
#include "UI/Layer.hpp"
#include "UI/Layout.hpp"
#include "UI/Record.hpp"
#include "UI/Theme.hpp"
#include "Widescreen.hpp"

namespace OneScreen
{
    using namespace CTRPluginFramework;
    namespace T = UI::Theme;

    // The game's format select puts the rules of the highlighted format on its top screen and
    // the format buttons on its touch screen, which showed as a window over the rules (owner:
    // Battle Tree menus in HD before launch). Here both are one screen: the formats at the left,
    // the rules card at the right. The game's cursor and keys stay as they are; this follows it.
    struct TreeView
    {
        bool on = false;
        RegulationView v;
        // The game's question after A ("Confirm / Info / Back"), also on its touch screen.
        std::vector<std::string> choices;
        int choice = -1;
        bool operator!=(const TreeView &o) const
        {
            if (choices != o.choices || choice != o.choice) return true;
            if (on != o.on || v.type != o.v.type || v.rule != o.v.rule || v.description != o.v.description
                || v.rows != o.v.rows || v.cursor != o.v.cursor) return true;
            for (int i = 0; i < 5; i++)
                if (v.heads[i] != o.v.heads[i] || v.contents[i] != o.v.contents[i]) return true;
            for (int i = 0; i < v.rows; i++)
                if (v.rowTop[i] != o.v.rowTop[i] || v.rowMain[i] != o.v.rowMain[i]) return true;
            return false;
        }
    };
    // The team select (Screens/TeamSelect.hpp, the view and its draw).
    static TeamView s_teamNow, s_teamDraw;
    // The facility, from the format select (the Battle Royal uses the same screens):
    // "Battle Tree" or "Battle Royal", and whether its formats are ranks. Only the player who
    // picks a link battle's rules sees that screen: the other one's pick screen says "Link
    // Battle" (it said "Battle Tree" there, 17 Dec). Back to that when a
    // link lobby opens and at each battle, so an earlier format never names a later screen.
    static const char *const LinkTitle = "Link Battle";
    static std::string s_facility = LinkTitle;
    static bool s_ranks = false;
    static TreeView s_now, s_draw;
    static Mutex s_lock;
    static bool s_dirty = false;
    static UI::Layer s_layer;
    static std::string s_lastScene;
    static bool s_rulesPicked = false;      // a format was picked since the field (see BattleTreeUpdate)
    // Stars Deluxe: a link battle (NBR lobby until the field) draws the style D online screens
    // (Screens/OnlineBattle.cpp, mockups 04-06): this file's rules and pick screens step aside.
    // The team screen (TeamSelect) keeps this look in both.
    static LinkFlow s_link;
    static constexpr UI::Rect Area = { 0, 0, 400, 240 };
    static constexpr u32 TouchOwner = 1u << 18;     // CursorHideTouch (SetupScreen has 1 << 17)
    static std::vector<T::PromptHit> s_hits;        // the button hints as drawn, under s_lock
    static volatile bool s_takesTaps = false;

    // --- Alola Edge / Honeycomb (TreeStyled.cpp) ---

    static bool Styled(void) { return GetSettings().uiStyle != UiStyle::Current && UI::Record::HostDrawsSlices(); }

    // Under s_lock, as the views: what the drawing was last told, and when each part of it changed (osGetTime).
    struct TreeSeen { int screen = 0, cursor = -1, choice = -1, team = -1, in = 0; bool window = false; };  // screen: 1 formats, 2 team, 3 pick
    static TreeSeen s_seen;
    static u32 s_shownMs = 0, s_movedMs = 0, s_windowMs = 0, s_chosenMs = 0, s_turnedMs = 0, s_popMs = 0;
    static int s_movedFrom = -1, s_chosenFrom = -1, s_turnedTo = 1, s_popTile = -1, s_menuTile = -1;
    static bool s_turned = false;
    static TeamView s_before;               // the team that was in the middle, while the next one comes
    static std::string s_format;            // the format picked last, as its row says it
    static u8 s_types[6];                   // the chosen team's, with s_mons

    static void Seen(const TreeSeen &now)
    {
        const u32 ms = (u32)osGetTime();
        if (now.screen != s_seen.screen)
        {
            s_shownMs = s_windowMs = ms;
            s_movedFrom = s_chosenFrom = s_popTile = -1;
            s_turned = false;
        }
        else
        {
            if (now.cursor != s_seen.cursor) { s_movedMs = ms; s_movedFrom = now.cursor < 0 ? -1 : s_seen.cursor; }
            if (now.window != s_seen.window) { s_windowMs = ms; s_chosenFrom = -1; }
            else if (now.choice != s_seen.choice) { s_chosenMs = ms; s_chosenFrom = now.choice < 0 ? -1 : s_seen.choice; }
        }
        s_seen = now;
    }

    static Screens::TreeClock StyledClock(void)
    {
        Screens::TreeClock c;
        c.reduced = GetSettings().reducedMotion;
        if (GetSettings().menuMotion == 2) return c;
        const u32 now = (u32)osGetTime();
        const auto since = [now](u32 ms) { return (float)(now - ms) / 1000.f; };
        c.shown = since(s_shownMs);
        c.moved = since(s_movedMs);   c.from = s_movedFrom;
        if (s_seen.window) c.window = since(s_windowMs);
        c.chosen = since(s_chosenMs); c.choiceFrom = s_chosenFrom;
        if (s_turned) c.turned = since(s_turnedMs);
        c.dir = s_turnedTo;
        if (s_popTile >= 0) c.pop = since(s_popMs);
        c.popTile = s_popTile;
        return c;
    }

    static Screens::TreeKind KindOf(const std::string &facility)
    {
        return facility == LinkTitle ? Screens::TreeKind::Link : Screens::TreeRoyal(facility) ? Screens::TreeKind::Royal : Screens::TreeKind::Tree;
    }
    static std::string TitleOf(const std::string &facility)
    {
        return facility == LinkTitle ? std::string(TR("online.link_battle", "Link Battle", "Online mode name. Max 16")) : facility;
    }

    static std::string Nick(const Pk7 &mon)
    {
        std::string out;
        for (int i = 0; i < 13 && mon.nickname[i] != 0; i++)
        {
            const u16 c = mon.nickname[i];
            if (c < 0x80) out += (char)c;
            else if (c < 0x800) { out += (char)(0xC0 | (c >> 6)); out += (char)(0x80 | (c & 0x3F)); }
            else { out += (char)(0xE0 | (c >> 12)); out += (char)(0x80 | ((c >> 6) & 0x3F)); out += (char)(0x80 | (c & 0x3F)); }
        }
        return out.empty() ? SpeciesName(mon.species) : out;
    }

    // A Battle Box team's name as the game's card shows it (UTF-8, as TeamSelectRead).
    static std::string BoxTeamName(u32 data, int team)
    {
        u16 units[12] = {};
        for (int i = 0; i < 11; i++)
        {
            u16 c = 0;
            Process::Read16(data + 0x440 + team * 0x16 + i * 2, c);
            units[i] = c;
        }
        char text[12 * 12];
        Utf16ToUtf8(units, 11, text, sizeof(text));
        return text;
    }

    // The six of the team named `team`: the party, or a Battle Box team (Savedata::BOX data:
    // names at 0x440, 0x16 bytes each; slots at 0x4C4, 6 x u16 per team, box << 8 | slot).
    // `box`: the Battle Box team (0..5) when the list's place says which, PartyTeam for the party,
    // AnyTeam to go by the name alone. Two teams can have one name.
    static int ReadTeam(const std::string &team, int box, u32 sceneManager, Pk7 out[6])
    {
        int n = 0;
        if (box == PartyTeam || (box == AnyTeam && team == "Party"))
        {
            const PartyState party = ReadParty(sceneManager);
            for (int i = 0; party.valid && i < party.count && i < 6; i++)
                if (party.slots[i].mon.species != 0) out[n++] = party.slots[i].mon;
            return n;
        }
        const BoxStorage storage = ReadBoxStorage();
        if (!storage.valid) return 0;
        const u32 data = storage.layout + 4;
        for (int t = 0; t < 6; t++)
        {
            if (box != AnyTeam && t != box) continue;
            if (box == AnyTeam && BoxTeamName(data, t) != team) continue;
            for (int k = 0; k < 6; k++)
            {
                u16 v = 0xFFFF;
                Process::Read16(data + 0x4C4 + t * 12 + k * 2, v);
                if (v == 0xFFFF) continue;
                const Pk7 mon = ReadBoxMon(storage, v >> 8, v & 0xFF);
                if (mon.species != 0) out[n++] = mon;
            }
            return n;
        }
        return 0;
    }

    // The chosen team's six (read on the team select, used again on the pick screen).
    static std::string s_readFor;
    static int s_readBox = AnyTeam;
    static Pk7 s_mons[6];
    static int s_count = 0;

    // The pick screen: which of the team go in (the game's tiles, in its two columns).
    struct PickDraw
    {
        bool on = false;
        PickView v;
        u16 icon[6] = {};
        bool iconReady[6] = {};
        bool shiny[6] = {}, egg[6] = {};
        u8 gender[6] = { 2, 2, 2, 2, 2, 2 }, type[6] = { 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF };
        std::vector<int> order;                 // the tiles that go in, first to last
        std::string ask1, ask2;
        std::vector<std::string> choices;
        int choice = -1;
        bool operator!=(const PickDraw &o) const
        {
            if (on != o.on || v.count != o.v.count || v.cursor != o.v.cursor || v.picked != o.v.picked
                || v.confirmReady != o.v.confirmReady || ask1 != o.ask1 || ask2 != o.ask2 || choices != o.choices
                || choice != o.choice || v.menuMessage != o.v.menuMessage || v.menuItem != o.v.menuItem || v.menu != o.v.menu
                || v.menuCursor != o.v.menuCursor || order != o.order) return true;
            for (int i = 0; i < 6; i++)
                if (v.tiles[i].name != o.v.tiles[i].name || v.tiles[i].level != o.v.tiles[i].level || v.tiles[i].hp != o.v.tiles[i].hp
                    || v.tiles[i].label != o.v.tiles[i].label || iconReady[i] != o.iconReady[i] || type[i] != o.type[i]) return true;
            return false;
        }
    };
    static PickDraw s_pickNow, s_pickDraw;
    static Screens::PickPlaces s_places;

    static void SeePick(const PickDraw &now)
    {
        TreeSeen seen;
        seen.screen = 3;
        seen.window = !now.v.menuMessage.empty() || !now.ask1.empty();
        if (now.v.cursor >= 0) s_menuTile = now.v.cursor < 6 ? now.v.cursor : -1;
        seen.cursor = !now.v.menuMessage.empty() ? s_menuTile : now.v.cursor;       // a tile's menu: the game's cursor is in it
        seen.choice = !now.v.menuMessage.empty() ? now.v.menuCursor : now.choice;
        seen.in = (int)now.order.size();
        if (s_seen.screen == 3 && seen.in == s_seen.in + 1)
        {
            s_popTile = now.order.back();
            s_popMs = (u32)osGetTime();
        }
        Seen(seen);
    }

    static void UpdatePick(const std::string &scene)
    {
        PickDraw now;
        if (UI::Record::HostActive() && scene == "main:006481A0" && !s_link.Link() && PickScreenRead(now.v))
        {
            now.on = true;
            u16 wanted[6] = {};
            std::string tiles[6], team[6];
            int of[6];
            for (int i = 0; i < 6; i++)
                if (now.v.tiles[i].shown) tiles[i] = now.v.tiles[i].name;
            for (int k = 0; k < s_count; k++) team[k] = Nick(s_mons[k]);
            PickMatch(tiles, team, s_count, of);
            for (int i = 0; i < 6; i++)
            {
                if (!now.v.tiles[i].shown) continue;
                if (of[i] >= 0)
                {
                    const Pk7 &m = s_mons[of[i]];
                    now.icon[i] = UI::Icons::Index(m.species, m.altForm, m.gender < 2 ? m.gender : 0, m.isEgg);
                    now.egg[i] = m.isEgg;
                    now.shiny[i] = !m.isEgg && m.shiny;
                    now.gender[i] = m.isEgg ? (u8)2 : m.gender;
                    now.type[i] = s_types[of[i]];
                }
                wanted[i] = now.icon[i];
            }
            s_places.Update(now.v);
            now.order = s_places.Order();
            std::vector<std::string> ignored;
            UI::Icons::LoadAndCheck(wanted, now.iconReady, 6, ignored);
            if (TeamSelectQuestion(now.ask1, now.ask2) && !(ButtonChoices(now.choices, now.choice) && !now.choices.empty()))
            {
                now.choices.clear();
                now.choice = -1;
            }
        }
        if (now != s_pickNow)
        {
            s_lock.Lock();
            if (now.on) SeePick(now);
            s_pickDraw = s_pickNow = now;
            s_dirty = true;
            s_lock.Unlock();
        }
    }

#if SD_TEAM_CAROUSEL
    // The game's list, read once per visit. Device (d30, 19 Dec): "Scan a QR Code", the party, then
    // the Battle Box teams that have Pokemon, in the save's order; left / right stop at both ends.
    static std::vector<TeamSlot> ReadRing(u32 sceneManager)
    {
        std::vector<TeamSlot> ring;
        TeamSlot qr;
        qr.qr = true;
        ring.push_back(qr);
        TeamSlot party;
        party.name = TR("pc.party", "Party", "PC: heading over the party's column. Max 10");   // until the game's own word was seen
        party.box = PartyTeam;
        Pk7 mons[6];
        party.count = ReadTeam("Party", PartyTeam, sceneManager, mons);
        ring.push_back(party);
        const BoxStorage storage = ReadBoxStorage();
        if (!storage.valid) return std::vector<TeamSlot>();
        const u32 data = storage.layout + 4;
        for (int t = 0; t < 6; t++)
        {
            TeamSlot slot;
            slot.box = t;
            slot.name = BoxTeamName(data, t);
            for (int k = 0; k < 6; k++)
            {
                u16 v = 0xFFFF;
                Process::Read16(data + 0x4C4 + t * 12 + k * 2, v);
                if (v != 0xFFFF && ReadBoxMon(storage, v >> 8, v & 0xFF).species != 0) slot.count++;
            }
            if (slot.count > 0) ring.push_back(slot);       // the game skips empty teams
        }
        return ring;
    }
    // The game's own number of the card in the middle, in any language: 0 the QR card, 1 the party, then the teams. Its page
    // list (an object of the main code) has the number of cards and the place, a float that runs while the list turns.
    // Names can't say it: two teams share one, a team is called "Party", and on the QR card the last team's name can
    // still be read. -1: no such list, or one of another length than ours.
    static int GamePlace(u32 sceneManager, int cards)
    {
        static const u32 VtPageList = 0x00647920, ListCards = 0x98, ListPlace = 0xA0;
        u32 manager = 0;
        if (!Process::Read32(sceneManager, manager) || manager == 0) return -1;
        for (u32 i = 0; i < SceneStackSlots; i++)
        {
            u32 object = 0, vt = 0, count = 0, bits = 0;
            if (!Process::Read32(manager + 4 * i, object) || object == 0) break;
            if (!Process::Read32(object, vt) || vt != VtPageList) continue;
            if (!Process::Read32(object + ListCards, count) || !Process::Read32(object + ListPlace, bits)) continue;
            float place = -1.f;
            std::memcpy(&place, &bits, 4);
            if ((int)count != cards || !(place > -0.5f && place < cards - 0.5f)) continue;
            return (int)(place + 0.5f);
        }
        return -1;
    }
    static std::vector<TeamSlot> s_ring;
    static bool s_ringRead = false;
    static bool s_partyNamed = false;           // the party's card was seen: s_ring has the game's own word for it
    static int s_ringIndex = -1, s_turnDir = 0;
    static u32 s_turnKeys = 0;
    static std::string s_ruleText;              // the format picked last on RegulationSelect
    // The slide: the middle card's content comes in from the side it was turned to.
    static u64 s_slideStart = 0;
    static float s_slideFrom = 0.f;
    static constexpr u32 SlideMs = 180;
#endif

    static void SeeTeam(const TeamView &now)
    {
        TreeSeen seen;
        seen.screen = 2;
        seen.team = now.index;
        seen.window = !now.ask1.empty();
        seen.choice = now.choice;
        if (s_seen.screen == 2 && s_seen.team >= 0 && now.index >= 0 && now.index != s_seen.team)
        {
            s_before = s_teamDraw;
            s_turnedTo = now.index > s_seen.team ? 1 : -1;      // the list doesn't go round
            s_turnedMs = (u32)osGetTime();
            s_turned = true;
        }
        Seen(seen);
    }

    static void UpdateTeam(const std::string &scene, u32 sceneManager)
    {
        TeamView now;
        std::string levels[6];
#if SD_TEAM_CAROUSEL
        if (scene != "TeamSelect" && OnlinePreview().compare(0, 4, "tsel") != 0)
        {
            s_ringRead = false;
            s_ringIndex = -1;
            s_turnDir = 0;
        }
        else
        {
            // The last way the carousel was turned (L / left back, R / right on).
            const u32 keys = InputModalBlocks() ? 0 : Controller::GetKeysDown();
            const u32 pressed = keys & ~s_turnKeys;
            s_turnKeys = keys;
            if (pressed & (Key::L | Key::DPadLeft | Key::CPadLeft)) s_turnDir = -1;
            else if (pressed & (Key::R | Key::DPadRight | Key::CPadRight)) s_turnDir = 1;
        }
#endif
#if SD_TEAM_CAROUSEL
        // `online preview tsel` / `tselq`: a sample team select that turns every 1.5 s (so the slide
        // shows), and the same with the game's question on top.
        const std::string &preview = OnlinePreview();
        if (UI::Record::HostActive() && (preview == "tsel" || preview == "tselq"))
        {
            static u32 frames = 0;
            static const char *const names[6] = { "Maximilianus", "Fletchinder", "Crabominable", "Kommo-o", "Mimikyu", "Pikachu" };
            static const u16 species[6] = { 9, 662, 740, 784, 778, 25 };
            static const std::vector<TeamSlot> ring = { { "", 0, true }, { "Party", 6 }, { "Team 1", 6 }, { "Team 2", 4 },
                                                        { "Team 3", 2 }, { "Team 6", 1 } };
            const int index = preview == "tselq" ? 2 : (int)(frames++ / 90 % ring.size());
            now.on = true;
            now.facility = "Battle Tree";
            now.ring = ring;
            now.index = index;
            now.qr = ring[index].qr;
            now.unset = false;
            now.team = now.qr ? "12345" : ring[index].name;
            now.count = ring[index].count;
            now.need = index % 2 ? 3 : 4;
            u16 wanted[6] = {};
            for (int i = 0; i < now.count; i++)
            {
                TeamMon &m = now.mons[i];
                m.species = species[i];
                m.name = names[i];
                m.level = i == 0 ? "100" : "50";
                m.gender = (u8)(i % 3);
                m.shiny = i == 2;
                static const u8 types[6] = { 10, 9, 1, 15, 7, 12 };
                m.type = types[i];
                m.icon = UI::Icons::Index(species[i], 0, m.gender < 2 ? m.gender : 0, false);
                wanted[i] = m.icon;
            }
            bool ready[6] = {};
            std::vector<std::string> ignored;
            UI::Icons::LoadAndCheck(wanted, ready, 6, ignored);
            for (int i = 0; i < now.count; i++) now.mons[i].iconReady = ready[i];
            if (preview == "tselq")
            {
                now.ask1 = "You'll battle with your Team 1.";
                now.ask2 = "Is it OK?";
                now.choices = { "Yes", "No" };
                now.choice = 0;
            }
            if (s_ringIndex >= 0 && index != s_ringIndex)
            {
                const int n = (int)ring.size(), fwd = ((index - s_ringIndex) % n + n) % n;
                s_lock.Lock();
                s_slideFrom = fwd <= n / 2 ? 1.f : -1.f;
                s_slideStart = svcGetSystemTick();
                s_lock.Unlock();
            }
            s_ringIndex = index;
        }
        else
#endif
        if (UI::Record::HostActive() && scene == "TeamSelect" && TeamSelectRead(now.team, levels, now.message))
        {
            now.on = true;
            now.facility = s_facility;
            now.unset = now.team.find("??") != std::string::npos;
#if SD_TEAM_CAROUSEL
            if (!s_ringRead)
            {
                s_ring = ReadRing(sceneManager);
                s_ringRead = true;
                s_partyNamed = false;
            }
            bool mons = false;
            for (const std::string &level : levels) mons = mons || !level.empty();
            const int place = GamePlace(sceneManager, (int)s_ring.size());
            const int index = place >= 0 ? place : TeamRingStep(s_ring, s_ringIndex, now.team, now.unset, s_turnDir, mons && !s_partyNamed);
            if (index >= 0 && s_ring[index].box == PartyTeam)
            {
                // The name just read can still be the card's before: another team's, or the placeholder.
                bool own = place < 0 || (!s_partyNamed && mons && !now.unset && now.team.find_first_not_of("0123456789") != std::string::npos);
                for (const TeamSlot &slot : s_ring) own = own && (place < 0 || slot.box == PartyTeam || slot.name != now.team);
                if (own)
                {
                    s_ring[index].name = now.team;
                    s_partyNamed = true;
                }
            }
            if (place >= 0 && !s_ring[place].name.empty())
            {
                now.team = s_ring[place].name;
                now.unset = false;
            }
            if (index >= 0 && s_ringIndex >= 0 && index != s_ringIndex)
            {
                const int n = (int)s_ring.size(), fwd = ((index - s_ringIndex) % n + n) % n;
                s_lock.Lock();
                s_slideFrom = fwd <= n / 2 ? 1.f : -1.f;
                s_slideStart = svcGetSystemTick();
                s_lock.Unlock();
            }
            s_ringIndex = index;
            now.ring = s_ring;
            now.index = index;
            now.qr = index >= 0 && index < (int)s_ring.size() && s_ring[index].qr;
            if (now.qr) now.unset = false;
            RegulationView rules;
            if (s_link.Link()) now.need = OnlineLastRules(rules) ? TeamNeed(rules.type + " " + rules.rule) : 6;
            else now.need = TeamNeed(s_facility + " " + s_ruleText);
#endif
            int box = AnyTeam;
#if SD_TEAM_CAROUSEL
            if (index >= 0 && index < (int)s_ring.size()) box = s_ring[index].box;
#endif
            if (now.qr) s_count = 0, s_readFor.clear();
            else if (now.team != s_readFor || box != s_readBox)
            {
                s_count = now.unset ? 0 : ReadTeam(now.team, box, sceneManager, s_mons);
                for (int i = 0; i < s_count; i++)
                {
                    u8 types[2] = { 0xFF, 0xFF };
                    s_types[i] = !s_mons[i].isEgg && SpeciesTypes(s_mons[i].species, s_mons[i].altForm, types) ? types[0] : (u8)0xFF;
                }
                s_readFor = now.team;
                s_readBox = box;
            }
            now.count = s_count;
            u16 wanted[6] = {};
            for (int i = 0; i < s_count; i++)
            {
                TeamMon &m = now.mons[i];
                m.species = s_mons[i].species;
                // An Egg says nothing about who is in it, as in the game.
                m.egg = s_mons[i].isEgg;
                m.gender = m.egg ? (u8)2 : s_mons[i].gender;
                m.shiny = !m.egg && s_mons[i].shiny;
                m.type = s_types[i];
                m.name = Nick(s_mons[i]);
                m.level = levels[i];
                m.icon = UI::Icons::Index(s_mons[i].species, s_mons[i].altForm, s_mons[i].gender < 2 ? s_mons[i].gender : 0, s_mons[i].isEgg);
                wanted[i] = m.icon;
            }
            bool ready[6] = {};
            std::vector<std::string> ignored;
            UI::Icons::LoadAndCheck(wanted, ready, 6, ignored);
            for (int i = 0; i < s_count; i++) now.mons[i].iconReady = ready[i];
            if (TeamSelectQuestion(now.ask1, now.ask2) && !(ButtonChoices(now.choices, now.choice) && !now.choices.empty()))
            {
                now.choices.clear();
                now.choice = -1;
            }
        }
        else if (scene != "main:006481A0")
            s_readFor.clear();          // kept for the pick screen that follows
        if (now != s_teamNow)
        {
            s_lock.Lock();
            if (now.on) SeeTeam(now);
            s_teamDraw = s_teamNow = now;
            s_dirty = true;
            s_lock.Unlock();
        }
    }

    static void Taps(void);

    void BattleTreeUpdate(const std::string &scene, u32 sceneManager)
    {
        s_link.Scene(scene);
        UpdateTeam(scene, sceneManager);
        UpdatePick(scene);
        if (scene != s_lastScene)
        {
            if (scene == "RegulationSelect")
                RegulationSelectReset();     // no rules from an earlier visit
            // A link battle's lobby (NBR) opening, unless the inviter just picked the rules
            // there (NBR > RegulationSelect > NBR, maybe with a blank scene between). The Battle
            // Tree passes the field between its format and team screens, so the field only
            // forgets that rules were picked; it doesn't reset the title.
            if (scene == "RegulationSelect")
                s_rulesPicked = true;
            else if (scene == "FieldRo")
                s_rulesPicked = false;
            if (scene == "Battle" || (scene == "NBR" && !s_rulesPicked))
            {
                s_rulesPicked = false;
                s_lock.Lock();
                s_facility = LinkTitle;
                s_ranks = false;
                s_lock.Unlock();
            }
            s_lastScene = scene;
        }
        TreeView now;
        if (UI::Record::HostActive() && scene == "RegulationSelect" && !s_link.Link())
            now.on = RegulationSelectRead(now.v);
#if SD_TEAM_CAROUSEL
        if (now.on && now.v.cursor >= 0 && now.v.cursor < now.v.rows)
            s_ruleText = now.v.rowMain[now.v.cursor] + " " + now.v.rule;
#endif
        if (now.on && !(FieldChoices(now.choices, now.choice) && !now.choices.empty()))
        {
            now.choices.clear();
            now.choice = -1;
        }
        if (!now.on)
            now = TreeView();
        else if (!now.v.type.empty())
        {
            const bool ranks = now.v.rule.find("Rank") != std::string::npos;
            if (now.v.type != s_facility || ranks != s_ranks)
            {
                s_lock.Lock();
                s_facility = now.v.type;
                s_ranks = ranks;
                s_lock.Unlock();
            }
        }
        if (now.on && now.v.cursor >= 0 && now.v.cursor < now.v.rows && now.v.rowMain[now.v.cursor] != s_format)
        {
            s_lock.Lock();
            s_format = now.v.rowMain[now.v.cursor];
            s_lock.Unlock();
        }
        if (!now.on && !s_teamNow.on && !s_pickNow.on) s_seen.screen = 0;       // the next one comes in anew
        if (now != s_now)
        {
            s_lock.Lock();
            if (now.on)
            {
                TreeSeen seen;
                seen.screen = 1;
                seen.cursor = now.v.cursor;
                seen.window = !now.choices.empty();
                seen.choice = now.choice;
                Seen(seen);
            }
            s_draw = s_now = now;
            s_dirty = true;
            s_lock.Unlock();
        }
        const bool online = OnlineBattleUpdate(scene, sceneManager, s_link.Link(), s_mons, s_count);
        // The online cards (invite, wait, error: OnlinePlaza) replace the game's bottom screen too,
        // so its panel stays off under them (Thor, 17 Dec: both showed).
        // In a session the Plaza's field never shows the X menu panel: our hub replaces it, and on
        // the way back from a link (black fade, hub not up yet) the panel flashed over the black.
        const bool sessionField = OnlineSessionActive() && (scene.empty() || scene == "FieldRo");
        AutoPanelSetNativeScreen(now.on || s_teamNow.on || s_pickNow.on || online || OnlineTradeShown() || OnlinePlazaShown()
                                 || OnlineFlowShown() || (OnlineTradeBoxActive() && BoxDetailsShown()) || sessionField);
        Taps();
    }

    // What the player is asked: the screen, and the window over it.
    static u32 QuestionNow(void)
    {
        const std::vector<std::string> *choices = s_pickNow.on ? &s_pickNow.choices : s_teamNow.on ? &s_teamNow.choices : &s_now.choices;
        u32 key = s_pickNow.on ? 3 : s_teamNow.on ? 2 : 1;
        if (s_pickNow.on) key = TapGuard::Of(s_pickNow.v.menuMessage, key);
        key = TapGuard::Of(s_pickNow.on ? s_pickNow.ask1 : s_teamNow.ask1, key);        // its words come before its answers
        for (const std::string &c : *choices) key = TapGuard::Of(c, key);
        return key;
    }

    // Taps on the button hints (phones, Mac): as if the button were pressed. The game does the rest, the screen follows it.
    static void Taps(void)
    {
        static PromptTaps s_taps;
        s_lock.Lock();
        const std::vector<T::PromptHit> hits = BattleTreeShown() ? s_hits : std::vector<T::PromptHit>();
        s_lock.Unlock();
        // Nor under a link's own message or question (OnlineFlow), which covers our hints: "A" below it said Yes unseen.
        s_takesTaps = !hits.empty() && GetPanelMode() == PanelMode::Off && !OnlinePlazaShown() && !OnlineFlowShown() && UI::Record::HostTapsOnPicture();
        CursorHideTouch(TouchOwner, s_takesTaps);
        u32 tx = 0, ty = 0;
        const bool touching = CaptureRealTouch(tx, ty);
        float x = 0.f, y = 0.f;
        if (touching) TouchToLayer(tx, ty, x, y);
        T::Button b;
        if (!s_taps.Step(s_takesTaps, touching, x, y, hits, QuestionNow(), (u32)osGetTime(), b)) return;
        // A again before the game's question can be read would answer it: the guard only knows what is up already.
        static u32 s_lastA = 0;
        if (b == T::Button::A)
        {
            if ((u32)osGetTime() - s_lastA < TapGuard::FreshMs) return;
            s_lastA = (u32)osGetTime();
        }
        const u32 key = b == T::Button::A ? (u32)Key::A : b == T::Button::B ? (u32)Key::B : b == T::Button::Y ? (u32)Key::Y
                      : b == T::Button::L ? (u32)Key::L : b == T::Button::R ? (u32)Key::R : 0u;
        if (key != 0) ButtonsPress(key, 3);
    }
    bool BattleTreeTakesTaps(void) { return s_takesTaps; }

    bool BattleTreeShown(void) { return s_now.on || s_teamNow.on || s_pickNow.on; }

    static void DrawQuestion(UI::Canvas &canvas, const std::string &ask1, const std::string &ask2,
                             const std::vector<std::string> &choices, int choice, u16 tag)
    {
        canvas.FillRect(Area, UI::Rgb(0x04, 0x0A, 0x16, 0x90));
        const s32 n = (s32)choices.size();
        const s32 h = 54 + n * 28;
        const UI::Rect card = { 90, (240 - 30 - h) / 2 + 8, 220, h };
        T::DrawSurface(canvas, card, 12);
        T::TextStyle q;
        q.color = T::WindowText;
        q.align = UI::Align::Center;
        T::DrawText(canvas, ask1, UI::Rect{ card.x + 8, card.y + 8, card.w - 16, 20 }, q);
        T::DrawText(canvas, ask2, UI::Rect{ card.x + 8, card.y + 26, card.w - 16, 20 }, q);
        for (s32 i = 0; i < n; i++)
        {
            const UI::Rect r = { card.x + 30, card.y + 50 + i * 28, card.w - 60, 24 };
            canvas.FillRoundRect(r, 9, T::SurfaceRaised);
            canvas.StrokeRoundRect(r, 9, T::SurfaceEdge, 1);
            if (i == choice)
            {
                canvas.Tag(tag, 110);
                canvas.StrokeRoundRect(UI::Inset(r, -1), 10, T::SunGold, 2);
            }
            T::TextStyle text;
            text.color = T::WindowText;
            text.align = UI::Align::Center;
            T::DrawText(canvas, choices[i], UI::Rect{ r.x + 4, r.y + 2, r.w - 8, 20 }, text);
        }
    }

    static void DrawPick(UI::Canvas &canvas, const PickDraw &p)
    {
        canvas.FillRect(Area, UI::Rgb(0x0E, 0x1B, 0x2E));
        T::TextStyle brand;
        brand.color = T::WindowText;
        T::DrawText(canvas, s_facility, UI::Rect{ 16, 10, 200, 20 }, brand);
        T::TextStyle head;
        head.size = T::TextSize::Small;
        head.color = UI::Rgb(0xA8, 0xB6, 0xCC);
        T::DrawText(canvas, "CHOOSE WHO TAKES PART", UI::Rect{ 16, 32, 260, 16 }, head);
        for (int i = 0; i < 6; i++)
        {
            const PickTileView &t = p.v.tiles[i];
            if (!t.shown) continue;
            const UI::Rect r = { 16 + (i / 3) * 186, 52 + (i % 3) * 50, 180, 44 };
            const bool picked = !t.label.empty();
            canvas.Group((u16)(150 + i));
            canvas.FillRoundRect(r, 10, picked ? UI::Rgb(0x2A, 0x40, 0x66, 0xF0) : T::SurfaceRaised);
            canvas.StrokeRoundRect(r, 10, T::SurfaceEdge, 1);
            if (i == p.v.cursor)
            {
                canvas.Tag(643, 110);
                canvas.StrokeRoundRect(UI::Inset(r, -1), 11, T::SunGold, 2);
            }
            if (p.iconReady[i])
            {
                UI::Icons::Lock();
                if (const UI::PokeIcon *icon = UI::Icons::Find(p.icon[i]))
                    UI::DrawPokeIcon(canvas, *icon, r.x + 2, r.y + (r.h - UI::PokeIconH) / 2);
                UI::Icons::Unlock();
            }
            T::TextStyle name;
            name.color = p.shiny[i] ? T::SunGold : T::WindowText;
            T::DrawText(canvas, t.name, UI::Rect{ r.x + 44, r.y + 4, 96, 20 }, name);
            T::TextStyle small;
            small.size = T::TextSize::Small;
            small.color = UI::Rgb(0xB8, 0xC4, 0xD6);
            std::string line = t.level.empty() ? std::string() : "Lv. " + t.level;
            if (p.gender[i] < 2) line += p.gender[i] == 0 ? "  \xE2\x99\x82" : "  \xE2\x99\x80";
            if (!t.hp.empty()) line += "   HP " + t.hp;
            T::DrawText(canvas, line, UI::Rect{ r.x + 44, r.y + 24, r.w - 50, 16 }, small);
            if (picked)
            {
                // The order it goes in ("First", "Second"...): a gold pill at the right.
                const s32 w = T::PromptWidth(T::Button::A, t.label) - 10;
                const UI::Rect pill = { r.Right() - 8 - w, r.y + 6, w, 16 };
                canvas.FillRoundRect(pill, 8, T::SunGold);
                T::TextStyle tag;
                tag.size = T::TextSize::Small;
                tag.color = UI::Rgb(0x1A, 0x14, 0x05);
                tag.align = UI::Align::Center;
                T::DrawText(canvas, t.label, UI::Rect{ pill.x, pill.y, pill.w, 16 }, tag);
            }
        }
        canvas.Group(0);
        // The count and Confirm, as on the game's bar.
        T::TextStyle count;
        count.color = T::WindowText;
        T::DrawText(canvas, p.v.picked, UI::Rect{ 16, 206, 60, 20 }, count);
        const UI::Rect ok = { 280, 204, 106, 26 };
        canvas.FillRoundRect(ok, 10, p.v.confirmReady ? T::SunGold : UI::Rgb(0x2A, 0x36, 0x4A, 0xF0));
        if (p.v.cursor == 6)
            canvas.StrokeRoundRect(UI::Inset(ok, -2), 12, T::WindowText, 2);
        T::TextStyle okText;
        okText.color = p.v.confirmReady ? UI::Rgb(0x1A, 0x14, 0x05) : UI::Rgb(0x7A, 0x88, 0x9C);
        okText.align = UI::Align::Center;
        T::DrawText(canvas, "Confirm", UI::Rect{ ok.x, ok.y + 3, ok.w, 20 }, okText);
        if (!p.v.menuMessage.empty())
        {
            // A tile's menu: its message, the held item, then Enter / Summary / Back.
            canvas.FillRect(Area, UI::Rgb(0x04, 0x0A, 0x16, 0x90));
            const std::vector<std::string> lines = T::WrapText(p.v.menuMessage, 196, T::TextSize::Body, 2);
            const s32 n = (s32)p.v.menu.size();
            const s32 h = 14 + (s32)lines.size() * 19 + (p.v.menuItem.empty() ? 0 : 20) + 6 + n * 28;
            const UI::Rect card = { 90, (240 - 30 - h) / 2 + 8, 220, h };
            T::DrawSurface(canvas, card, 12);
            s32 y = card.y + 8;
            T::TextStyle q;
            q.color = T::WindowText;
            q.align = UI::Align::Center;
            for (const std::string &line : lines) { T::DrawText(canvas, line, UI::Rect{ card.x + 8, y, card.w - 16, 20 }, q); y += 19; }
            if (!p.v.menuItem.empty())
            {
                T::TextStyle item;
                item.size = T::TextSize::Small;
                item.color = T::SunGold;
                item.align = UI::Align::Center;
                T::DrawText(canvas, "Holding " + p.v.menuItem, UI::Rect{ card.x + 8, y + 1, card.w - 16, 16 }, item);
                y += 20;
            }
            y += 6;
            for (s32 i = 0; i < n; i++)
            {
                const UI::Rect r = { card.x + 30, y + i * 28, card.w - 60, 24 };
                canvas.FillRoundRect(r, 9, T::SurfaceRaised);
                canvas.StrokeRoundRect(r, 9, T::SurfaceEdge, 1);
                if (i == p.v.menuCursor)
                {
                    canvas.Tag(645, 110);
                    canvas.StrokeRoundRect(UI::Inset(r, -1), 10, T::SunGold, 2);
                }
                T::TextStyle text;
                text.color = T::WindowText;
                text.align = UI::Align::Center;
                T::DrawText(canvas, p.v.menu[i], UI::Rect{ r.x + 4, r.y + 2, r.w - 8, 20 }, text);
            }
            return;
        }
        if (!p.ask1.empty())
        {
            DrawQuestion(canvas, p.ask1, p.ask2, p.choices, p.choice, 644);
            return;
        }
        s32 px = 70;
        px += T::DrawButtonPrompt(canvas, px, 206, T::Button::A, "Choose") + 6;
        T::DrawButtonPrompt(canvas, px, 206, T::Button::B, "Back");
    }

    static void DrawFormats(UI::Canvas &canvas, const RegulationView &v, const UI::Rect &area)
    {
        T::TextStyle head;
        head.size = T::TextSize::Small;
        head.color = UI::Rgb(0xA8, 0xB6, 0xCC);
        T::DrawText(canvas, s_ranks ? "CHOOSE A RANK" : "CHOOSE A FORMAT", UI::Rect{ area.x + 4, area.y, area.w, 16 }, head);
        s32 y = area.y + 22;
        for (int i = 0; i < v.rows; i++)
        {
            const UI::Rect r = { area.x, y, area.w, 40 };
            canvas.Group((u16)(140 + i));
            canvas.FillRoundRect(r, 10, T::SurfaceRaised);
            canvas.StrokeRoundRect(r, 10, T::SurfaceEdge, 1);
            if (i == v.cursor)
            {
                canvas.Tag(640, 110);       // the gold frame glides to the next format
                canvas.StrokeRoundRect(UI::Inset(r, -1), 11, T::SunGold, 2);
            }
            T::TextStyle top;
            top.size = T::TextSize::Small;
            top.color = UI::Rgb(0xB8, 0xC4, 0xD6);
            T::DrawText(canvas, v.rowTop[i], UI::Rect{ r.x + 12, r.y + 4, r.w - 20, 16 }, top);
            T::TextStyle main;
            main.color = T::WindowText;
            T::DrawText(canvas, v.rowMain[i], UI::Rect{ r.x + 12, r.y + 18, r.w - 20, 20 }, main);
            y += 46;
        }
        canvas.Group(0);
    }

    static void DrawRules(UI::Canvas &canvas, const RegulationView &v, const UI::Rect &card)
    {
        canvas.FillRoundRect(card, 12, T::SurfaceRaised);
        canvas.StrokeRoundRect(card, 12, T::SurfaceEdge, 1);
        T::TextStyle kicker;
        kicker.size = T::TextSize::Small;
        kicker.color = T::SunGold;
        T::DrawText(canvas, v.type, UI::Rect{ card.x + 12, card.y + 8, card.w - 24, 16 }, kicker);
        T::TextStyle title;
        title.color = T::WindowText;
        T::DrawText(canvas, v.rule, UI::Rect{ card.x + 12, card.y + 22, card.w - 24, 20 }, title);
        canvas.FillRect(UI::Rect{ card.x + 12, card.y + 46, card.w - 24, 1 }, T::SurfaceEdge);
        s32 y = card.y + 52;
        for (int i = 0; i < 5; i++)
        {
            if (v.heads[i].empty()) continue;
            T::TextStyle label;
            label.size = T::TextSize::Small;
            label.color = UI::Rgb(0xA8, 0xB6, 0xCC);
            std::string h = v.heads[i];
            if (!h.empty() && h.back() == ':') h.pop_back();
            T::DrawText(canvas, h, UI::Rect{ card.x + 12, y, 110, 16 }, label);
            T::TextStyle value;
            value.size = T::TextSize::Small;
            value.color = T::WindowText;
            value.align = UI::Align::Right;
            T::DrawText(canvas, v.contents[i], UI::Rect{ card.x + 110, y, card.w - 122, 16 }, value);
            y += 17;
        }
        if (!v.description.empty())
        {
            y += 4;
            canvas.FillRect(UI::Rect{ card.x + 12, y, card.w - 24, 1 }, T::SurfaceEdge);
            y += 6;
            T::TextStyle desc;
            desc.size = T::TextSize::Small;
            desc.color = UI::Rgb(0xD8, 0xE0, 0xEC);
            for (const std::string &line : T::WrapText(v.description, card.w - 24, T::TextSize::Small, 4))
            {
                T::DrawText(canvas, line, UI::Rect{ card.x + 12, y, card.w - 24, 16 }, desc);
                y += 15;
            }
        }
    }

    static void Draw(UI::Canvas &canvas, const TreeView &s)
    {
        canvas.FillRect(Area, UI::Rgb(0x0E, 0x1B, 0x2E));
        T::TextStyle brand;
        brand.color = T::WindowText;
        T::DrawText(canvas, s_facility, UI::Rect{ 16, 10, 200, 20 }, brand);
        DrawFormats(canvas, s.v, UI::Rect{ 14, 36, 164, 170 });
        DrawRules(canvas, s.v, UI::Rect{ 190, 36, 196, 192 });
        if (!s.choices.empty())
        {
            // The question: a small card over the rules, the rest dimmed.
            canvas.FillRect(Area, UI::Rgb(0x04, 0x0A, 0x16, 0x90));
            const s32 n = (s32)s.choices.size(), h = 14 + n * 28;
            const UI::Rect card = { 236, 228 - 30 - h, 150, h };
            T::DrawSurface(canvas, card, 12);
            for (s32 i = 0; i < n; i++)
            {
                const UI::Rect r = { card.x + 8, card.y + 7 + i * 28, card.w - 16, 24 };
                canvas.FillRoundRect(r, 9, T::SurfaceRaised);
                canvas.StrokeRoundRect(r, 9, T::SurfaceEdge, 1);
                if (i == s.choice)
                {
                    canvas.Tag(641, 110);
                    canvas.StrokeRoundRect(UI::Inset(r, -1), 10, T::SunGold, 2);
                }
                T::TextStyle text;
                text.color = T::WindowText;
                text.align = UI::Align::Center;
                T::DrawText(canvas, s.choices[i], UI::Rect{ r.x + 4, r.y + 2, r.w - 8, 20 }, text);
            }
        }
        const s32 py = Area.Bottom() - 8 - T::PromptHeight;
        s32 px = 16;
        px += T::DrawButtonPrompt(canvas, px, py, T::Button::A, "Choose") + 6;
        px += T::DrawButtonPrompt(canvas, px, py, T::Button::B, "Back") + 6;
    }

    // Under s_lock.
    static void DrawStyled(UI::Canvas &canvas, const Screens::TreeClock &clock)
    {
        const bool honey = GetSettings().uiStyle == UiStyle::Honeycomb;
        if (s_pickDraw.on)
        {
            const PickDraw &p = s_pickDraw;
            Screens::TreePickView v;
            v.title = TitleOf(s_facility); v.format = s_format; v.kind = KindOf(s_facility);
            v.v = p.v; v.tile = s_menuTile; v.order = p.order;
            v.need = Screens::PickNeed(p.v.picked, TeamNeed(s_facility + " " + s_format));
            for (int i = 0; i < 6; i++)
                v.icon[i] = p.icon[i], v.iconReady[i] = p.iconReady[i], v.shiny[i] = p.shiny[i], v.egg[i] = p.egg[i], v.gender[i] = p.gender[i], v.type[i] = p.type[i];
            v.ask1 = p.ask1; v.ask2 = p.ask2; v.choices = p.choices; v.choice = p.choice;
            Screens::DrawTreePick(canvas, v, honey, clock);
        }
        else if (s_teamDraw.on)
            Screens::DrawTreeTeam(canvas, s_teamDraw, KindOf(s_teamDraw.facility), TitleOf(s_teamDraw.facility), honey, clock, s_turned ? &s_before : nullptr);
        else
        {
            Screens::TreeFormatsView v;
            v.title = TitleOf(s_facility); v.kind = KindOf(s_facility);
            v.v = s_draw.v; v.choices = s_draw.choices; v.choice = s_draw.choice;
            Screens::DrawTreeFormats(canvas, v, honey, clock);
        }
    }

    bool BattleTreeOnScreen(const Screen &screen)
    {
        if (!screen.IsTop)
            return false;
        // The online screens' own layers (host only), presented after this one: on top.
        struct Online
        {
            const Screen &screen;
            ~Online() { OnlineBattleOnScreen(screen); OnlineTradeOnScreen(screen); }
        } online{ screen };
        if (!UI::Record::HostActive())
        {
            s_layer.Hide();
            return false;
        }
        if (!s_lock.TryLock())
        {
            if (!s_draw.on && !s_teamDraw.on && !s_pickDraw.on)
                s_layer.Hide();
            else
            {
                const UI::Surface fb = SurfaceFromScreen(screen);
                bool fresh = s_dirty;
                // The new looks: every frame while something moves, once more at rest, and after a change of look or font.
                static int s_drawnAs = -1;
                static u32 s_drawnFont = 0;
                static bool s_moving = false;
                const bool styled = Styled();
                const Screens::TreeClock clock = styled ? StyledClock() : Screens::TreeClock();
                const int as = styled ? (int)GetSettings().uiStyle : 0;
                const bool moving = styled && Screens::TreeMoving(clock);
                if (as != s_drawnAs || (styled && UI::Design::FontEpoch() != s_drawnFont) || moving || s_moving) fresh = true;
                s_drawnAs = as;
                s_drawnFont = UI::Design::FontEpoch();
                s_moving = moving;
                float slide = 0.f;
#if SD_TEAM_CAROUSEL
                if (!styled && s_teamDraw.on && s_slideStart != 0)
                {
                    const float t = (float)((svcGetSystemTick() - s_slideStart) / CPU_TICKS_PER_MSEC) / (float)SlideMs;
                    if (t >= 1.f) s_slideStart = 0, fresh = true;
                    else
                    {
                        const float u = 1.f - t;
                        slide = s_slideFrom * u * u * u;       // outCubic
                        fresh = true;                          // every frame until it lands
                    }
                }
#endif
                if (!s_layer.Matches(fb))
                {
                    s_layer.Setup(fb, Area, 0, nullptr, 0);
                    fresh = true;
                }
                if (fresh)
                {
                    UI::Canvas canvas = s_layer.Begin();
                    if (canvas.Recording())
                    {
                        s_hits.clear();
                        T::CapturePrompts(&s_hits);
                        if (styled) DrawStyled(canvas, clock);
                        else if (s_pickDraw.on) DrawPick(canvas, s_pickDraw);
                        else if (s_teamDraw.on) DrawTeamSelect(canvas, s_teamDraw, Area, slide);
                        else Draw(canvas, s_draw);
                        T::CapturePrompts(nullptr);
                    }
                }
                s_layer.Present(fb);
            }
            s_dirty = false;
            s_lock.Unlock();
        }
        return false;
    }
}
