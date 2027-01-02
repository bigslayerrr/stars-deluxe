#pragma once

#include <string>
#include <vector>

#include <3ds/types.h>

#include "UI/Raster.hpp"

// Stars Deluxe: the Battle Tree / link battle team select (scene TeamSelect),
// "Please select a Battle Team". The game turns a carousel of the party and the six Battle Box
// teams with L / R (or left / right); this draws it on one screen: the team in the middle as a
// card, the teams either side of it as stubs (with a dot per Pokémon), where it is in the ring,
// and how many of its Pokémon the mode takes ("3/3", "2/4", "6/6").
//
// Moved out of BattleTree.cpp (file-local TeamView / DrawTeam) so the host tests can draw it.
// SD_TEAM_CAROUSEL 0 draws the old card (no stubs, no count, no slide), for comparison.
#ifndef SD_TEAM_CAROUSEL
#define SD_TEAM_CAROUSEL 1
#endif

namespace OneScreen
{
    struct TeamMon
    {
        u16 species = 0, icon = 0;
        bool iconReady = false, shiny = false, egg = false;
        u8 gender = 2, type = 0xFF;      // type: its first one (the new looks' plates)
        std::string name, level;
    };
    // Which team a slot is, for reading it by place and not by name: a Battle Box team (0..5),
    // the party, or unknown.
    enum : int { AnyTeam = -2, PartyTeam = -1 };

    // One card of the game's list, in its order. Device (d30, 19 Dec): a straight list that stops at
    // both ends: "Scan a QR Code", the party, then only the Battle Box teams that have Pokémon.
    struct TeamSlot
    {
        std::string name;           // as the game shows it; empty: an unset team ("?????")
        int count = 0;              // Pokémon in it
        bool qr = false;            // the "Scan a QR Code" card (the game shows no name for it)
        int box = AnyTeam;
        bool operator==(const TeamSlot &o) const { return name == o.name && count == o.count && qr == o.qr && box == o.box; }
    };
    struct TeamView
    {
        bool on = false;
        std::string facility, team, message;
        bool unset = false;        // a team slot with no team ("?????")
        bool qr = false;           // the "Scan a QR Code" card
        TeamMon mons[6];
        int count = 0;
        std::vector<TeamSlot> ring;     // empty: not known (no stubs, no position dots)
        int index = -1;                 // the middle team's place in `ring`, -1 unknown
        int need = 0;                   // Pokémon the mode takes (TeamNeed); 0 unknown
        std::string ask1, ask2;            // the question after A, with Yes / No
        std::vector<std::string> choices;
        int choice = -1;
        bool operator!=(const TeamView &o) const
        {
            if (ask1 != o.ask1 || ask2 != o.ask2 || choices != o.choices || choice != o.choice) return true;
            if (on != o.on || facility != o.facility || team != o.team || message != o.message || unset != o.unset || qr != o.qr
                || count != o.count || ring != o.ring || index != o.index || need != o.need) return true;
            for (int i = 0; i < count; i++)
                if (mons[i].species != o.mons[i].species || mons[i].name != o.mons[i].name || mons[i].level != o.mons[i].level
                    || mons[i].iconReady != o.mons[i].iconReady || mons[i].gender != o.mons[i].gender
                    || mons[i].shiny != o.mons[i].shiny || mons[i].type != o.mons[i].type) return true;
            return false;
        }
    };

    // Pokémon the mode takes, from the rules' text (the format's name, any game language):
    // single 3, double 4, multi 2, battle royal 3; anything else 6 (the whole team).
    int TeamNeed(const std::string &rules);
    // The count chip: "{count}/{need}" with count capped at need ("3/3" for a team of 6 in a
    // single battle, "2/4" for a team of 2 in a double).
    std::string TeamCountText(int count, int need);
    // The middle team's place by its name alone, where the game's own number for it can't be read
    // (BattleTree.cpp, GamePlace): the one team of that name; digits only are the QR card (the
    // game leaves its layout's placeholder there); any other name not in the list: unknown, -1; for a name several share (unset teams), the one next to `prev` in the direction last
    // turned (`dir` -1 left / L, +1 right / R, 0 unknown: the nearer, forward on a tie). `partyWord`:
    // the game's word for the party isn't known yet and the card shows Pokémon, so a name not in the
    // list is the party, in any language (the QR card shows none, and only digits).
    int TeamRingStep(const std::vector<TeamSlot> &ring, int prev, const std::string &name, bool unset, int dir, bool partyWord = false);

    // Which of the team's Pokémon each pick tile shows (`of`, -1 none): the one at the tile's own
    // place when the names agree, else one with that name no other tile has yet. By name alone two
    // Pokémon with one name both got the first one's icon, gender and shiny star.
    void PickMatch(const std::string tiles[6], const std::string team[6], int teamCount, int of[6]);

    // Draws the screen into `area` (400 x 240 on the HD layer; 320 x 240 fits too). `slide`:
    // -1..1 of a card's width, the middle card's content coming in from that side (0 at rest).
    void DrawTeamSelect(UI::Canvas &canvas, const TeamView &t, const UI::Rect &area, float slide = 0.f);
}
