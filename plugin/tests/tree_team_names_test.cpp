// Battle Tree, team select: which card is it? The game says it with the card's name alone. A Battle Box team with an accent in its
// name, and the party in any language but English, must not be taken for the "Scan a QR Code" card. Shipped lines of
// Screens/BattleTree.cpp (cut.py): the teams' names and six, the list, and the step to the card in the middle; TeamRingStep is
// Screens/TeamSelect.cpp's. Stand-in: the save.
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <map>
#include <string>
#include <vector>

#include "Box.hpp"
#include "Party.hpp"
#include "SceneStack.hpp"
#include "Screens/TeamSelect.hpp"

static int s_failures = 0, s_checks = 0;
#define CHECK(c) do { s_checks++; if (!(c)) { if (s_failures < 20) std::printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #c); s_failures++; } } while (0)

static std::map<u32, u16> g_mem;
static OneScreen::PartyState g_party;
namespace Process
{
    static bool Read16(u32 at, u16 &v) { auto it = g_mem.find(at); if (it != g_mem.end()) v = it->second; return it != g_mem.end(); }
    static bool Read32(u32 at, u32 &v) { u16 lo = 0, hi = 0; if (!Read16(at, lo) || !Read16(at + 2, hi)) return false; v = (u32)hi << 16 | lo; return true; }
}
static void Put32(u32 at, u32 v) { g_mem[at] = (u16)v; g_mem[at + 2] = (u16)(v >> 16); }
#define TR(key, english, note) english

namespace OneScreen
{
    PartyState ReadParty(u32) { return g_party; }
    BoxStorage ReadBoxStorage(void) { BoxStorage s = {}; s.valid = true; s.layout = 0x1000 - 4; return s; }
    Pk7 ReadBoxMon(const BoxStorage &, u32 box, u32 slot) { Pk7 m; m.species = (u16)(100 + box * 30 + slot); return m; }
#include "build/tree_team_find.inc"
#include "build/tree_team_names.inc"
#include "build/tree_team_ring.inc"

    // The game's table of open pages with its page list on it, as read on the device.
    static const u32 Manager = 0x8000, Table = 0x8100, Other = 0x8200, List = 0x8400;
    static void Place(float place, int cards, bool there = true)
    {
        u32 bits;
        std::memcpy(&bits, &place, 4);
        Put32(Manager, Table);
        Put32(Table, Other); Put32(Other, 0x006EC408);
        Put32(Table + 4, there ? List : 0); Put32(Table + 8, 0);
        Put32(List, 0x00647920); Put32(List + 0x98, (u32)cards); Put32(List + 0xA0, bits);
    }

    // One reading of the page: the card's name and the levels on it. The place in the list; -1: not known.
    static int Card(const std::string &team, int shown, int dir)
    {
        const u32 sceneManager = Manager;
        std::string levels[6];
        for (int i = 0; i < shown; i++) levels[i] = "50";
        TeamView now;
        now.team = team;
        now.unset = now.team.find("??") != std::string::npos;
        s_turnDir = dir;
#include "build/tree_team_step.inc"
        s_ringIndex = index;
        return index;
    }
}
using namespace OneScreen;

static void Name(int team, const std::vector<u16> &units)
{
    for (int i = 0; i < 11; i++) g_mem[0x1000 + 0x440 + team * 0x16 + i * 2] = i < (int)units.size() ? units[i] : 0;
    for (int k = 0; k < 6; k++) g_mem[0x1000 + 0x4C4 + team * 12 + k * 2] = units.empty() ? 0xFFFF : (u16)(team << 8 | k);
}
static void Open(void) { s_ringRead = false; s_ringIndex = -1; (void)s_turnKeys; (void)s_ruleText; }

int main()
{
    g_party.valid = true;
    g_party.count = 3;
    for (int i = 0; i < 3; i++) g_party.slots[i].mon.species = (u16)(1 + i);
    Name(0, { 'T', 'e', 'a', 'm', ' ', '1' });
    Name(1, { 0xC9, 'q', 'u', 'i', 'p', 'e' });                         // Équipe
    Name(2, { 0x30C1, 0x30FC, 0x30E0 });                                // three katakana
    Name(3, {});                                                        // empty: the game skips it
    Name(4, { 0xC8, 'q', 'u', 'i', 'p', 'e' });                         // Èquipe: with "?" it was the same name as team 1
    Name(5, { 'A', 'B', 'C', 'D', 'E', 'F', 'G', 'H', 'I', 'J', 0xE9 });  // all eleven, an accent last
    const char *const box[] = { "Team 1", "\xC3\x89quipe", "\xE3\x83\x81\xE3\x83\xBC\xE3\x83\xA0", "\xC3\x88quipe", "ABCDEFGHIJ\xC3\xA9" };
    const int of[] = { 0, 1, 2, 4, 5 };

    for (const char *party : { "Party", "Equipo", "\xC3\x89quipe actuelle", "\xE6\x89\x8B\xE6\x8C\x81\xE3\x81\xA1", "Team 7" })
    {
        // From the party to the right, to the end and all the way back.
        Open();
        CHECK(Card(party, 3, 0) == 1);
        CHECK(s_ring.size() == 7 && s_ring[1].name == party && s_ring[1].count == 3);
        for (int i = 0; i < 5; i++)
        {
            CHECK(Card(box[i], 6, 1) == 2 + i);
            CHECK(s_ring[2 + i].box == of[i] && s_ring[2 + i].count == 6);
        }
        for (int i = 3; i >= 0; i--) CHECK(Card(box[i], 6, -1) == 2 + i);
        CHECK(Card(party, 3, -1) == 1);
        // On to the QR card: its placeholder, while the party's levels are still the last ones read (TeamSelectRead keeps them 20).
        for (int n = 0; n < 20; n++) CHECK(Card("12345", 3, -1) == 0);
        CHECK(Card("12345", 0, -1) == 0);
        CHECK(Card("QR", 3, -1) == -1);                                 // another name nobody has: unknown, not the QR card
        CHECK(Card(party, 0, 1) == 1);                                  // the name is enough now, no level needed
        // Opened on the QR card, then the party.
        Open();
        CHECK(Card("12345", 0, 0) == 0);
        CHECK(Card("12345", 3, 0) == 0);                                // digits only: never the party
        CHECK(Card(party, 3, 1) == 1);
        // Opened on a team of the Battle Box, then left to the party.
        Open();
        CHECK(Card(box[1], 6, 0) == 3);
        CHECK(Card(box[0], 6, -1) == 2);
        CHECK(Card(party, 3, -1) == 1);
        // An unset team never gets the party's place.
        CHECK(Card("?????", 0, 1) != 1);
    }
    // With the game's own number of the card: in every language, whatever name can be read at the time.
    Name(0, { 0xC9, 'l', 'i', 't', 'e' });                              // two teams of one name
    Name(1, { 'P', 'a', 'r', 't', 'y' });                               // a team called as the English party
    Name(2, { 0xC9, 'l', 'i', 't', 'e' });
    for (const char *party : { "Party", "\xC3\x89quipe", "\xE6\x89\x8B\xE6\x8C\x81\xE3\x81\xA1", "AVVENTURA" })
    {
        const char *const read[] = { "ABCDEFGHIJ\xC3\xA9", party, "\xC3\x89lite", "Party", "\xC3\x89lite", "\xC3\x88quipe", "ABCDEFGHIJ\xC3\xA9" };
        for (int stale : { 0, 1 })
        {
            Open();
            for (int i : { 2, 3, 4, 5, 6, 6, 5, 4, 3, 2, 1, 0, 0, 1, 2 })
            {
                Place((float)i, 7);
                if (stale != 0) CHECK(Card(read[(i + 1) % 7], 3, 0) == i);      // the card before's name is still there
                CHECK(Card(read[i], i == 0 ? 0 : 3, 0) == i);
                CHECK(i == 1 || i == 0 || s_ring[i].name == read[i]);
            }
            CHECK(s_ring.size() == 7 && s_ring[1].name == (std::string(party) == "AVVENTURA" || std::string(party) != "Party" ? party : "Party") && s_ring[1].box == PartyTeam);
        }
        // While it turns: the nearer card.
        Place(1.4f, 7); CHECK(Card(party, 3, 1) == 1);
        Place(1.6f, 7); CHECK(Card(party, 3, 1) == 2);
        // A list of another length, a place outside it, no list, no table: by name, and never the QR card for a name nobody has.
        for (int bad = 0; bad < 6; bad++)
        {
            Place(bad == 1 ? 7.f : bad == 2 ? -1.f : bad == 3 ? NAN : 0.f, bad == 0 ? 6 : 7, bad != 4);
            if (bad == 5) Put32(Manager, 0);
            CHECK(Card("\xC3\x88quipe", 6, 0) == 5);
            CHECK(Card("Somebody", 0, 0) == -1);
            CHECK(Card("12345", 0, 0) == 0);
        }
    }
    Put32(Manager, 0);
    Name(0, { 'T', 'e', 'a', 'm', ' ', '1' });
    Name(1, { 0xC9, 'q', 'u', 'i', 'p', 'e' });
    Name(2, { 0x30C1, 0x30FC, 0x30E0 });
    // By the name alone (no list): the right six.
    for (int i = 0; i < 5; i++)
    {
        Pk7 out[6];
        CHECK(ReadTeam(box[i], AnyTeam, 0, out) == 6 && out[0].species == 100 + of[i] * 30);
        CHECK(ReadTeam("", of[i], 0, out) == 6 && out[5].species == 105 + of[i] * 30);
    }
    Pk7 out[6];
    CHECK(ReadTeam("?quipe", AnyTeam, 0, out) == 0);
    CHECK(ReadTeam("Equipo", PartyTeam, 0, out) == 3 && out[2].species == 3);
    std::printf("tree_team_names_test: %d checks, %d failed\n", s_checks, s_failures);
    return s_failures != 0;
}
