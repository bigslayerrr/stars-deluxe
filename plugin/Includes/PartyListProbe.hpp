#pragma once
// The game's Party screen: is its plain list up (no menu, message or move mode)? Read from the bottom screen.
// Pure, host-tested (tests/screen_match_test.cpp).
#include "ScreenMatch.hpp"

namespace OneScreen
{
    // The bottom bar's B button (blue, with its peach "B" badge). A slot menu dims it, move mode and
    // messages cover the bar with a text box. The Y and X buttons the probe used to check only appear once
    // the player has a Bag and two Pokemon: a new game's party (one Rowlet, tester) never matched, so the
    // HD Party took no taps or buttons. Colours from screenshots with one and six Pokemon and with a slot
    // menu open.
    static const Match::Want PartyListPoints[] =
    {
        { 5, 226, { 90, 182, 255 } },
        { 20, 232, { 74, 182, 255 } },
        { 30, 215, { 252, 219, 180 } },
    };

    // The game's dark text box over the bottom bar ("Which Pokemon do you want to move?", "Where do
    // you want to move it to?", other messages): the B button above stays visible under it, so
    // the B probe alone took move mode for the plain list. The party-swap action then never saw
    // move mode start, retried, tapped Move again and cancelled it ("The move didn't work",
    // testers on beta.21+, Windows and Android). Spots above the text line; two of
    // three must match, so a long message's letters can't hide it. Colours from the move-mode
    // screenshots (both prompts); the plain list is light blue/white there.
    static const Match::Want PartyTextBoxPoints[] =
    {
        { 150, 220, { 52, 53, 31 } },
        { 240, 220, { 54, 53, 31 } },
        { 300, 222, { 55, 53, 33 } },
    };
    static const int PartyListTolerance = 40;

    // tolerant: a pixel around each point counts too. The Anime4K texture filter darkens the button's lower
    // edge at (20, 232) by 55 (2x) to 68 (4x): the list was never seen and the HD Party took no button at
    // all (tester, Android). One pixel beside it the colour is within 2.
    inline bool PartyListAt(const Match::Source &src, bool tolerant)
    {
        const int radius = tolerant ? 1 : 0;
        return Match::CountNear(src, PartyListPoints, 3, PartyListTolerance, radius) == 3
            && Match::CountNear(src, PartyTextBoxPoints, 3, PartyListTolerance, radius) < 2;
    }
}
