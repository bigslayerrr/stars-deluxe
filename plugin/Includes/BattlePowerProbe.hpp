#pragma once
// The move screen's Mega / Z / Ultra Burst button, read from game state
// where the game has it and from tolerant pixel checks otherwise.
//
// Game state used:
//   - Z: the Moves menu's own list (BattleState.listZ, Battle.cpp entry +8) says which slots
//     have a Z-Move. When it is there it is the Z rows, so the gold-row pixel probe is no
//     longer needed for them. The Z button itself still has to be seen (whether the list
//     clears after the Z-Move is used is not verified), but with a listed Z-Move it counts at
//     4 of 8 windowed points instead of 6.
//   - Mega / Ultra Burst: the chooser's held item (a Mega Stone; Necrozma holding
//     Ultranecrozium Z). The item read can fail (it reads 0), so the item only relaxes the
//     button check and never blocks it.
// With [display] tolerant_checks = off this is exactly the old 1x probe (BattleRules.hpp).
#include "BattleRules.hpp"
#include "ScreenMatch.hpp"

namespace OneScreen
{
    struct BattlePowerHint
    {
        bool megaStone = false;   // the chooser holds a Mega Stone
        bool burstReady = false;  // the chooser is Necrozma holding Ultranecrozium Z
        bool zListed = false;     // the Moves menu's list was read
        u8 zMask = 0;             // its Z-Move slots (bit per slot)
    };

    bool IsMegaStone(u16 item);
    constexpr u16 UltranecroziumZ = 923;
    BattlePowerHint MakePowerHint(u16 species, u16 item, bool listed, u8 listZ, u8 moveCount);

    struct BattlePowerRead
    {
        BattlePower power = BattlePower::None;   // this frame, before the hold in Actions.cpp
        bool zStrong = false;    // the Z button clearly seen (starts the 30-frame Z hold)
        u8 zRows = 0;            // the Z list's rows (Moves menu)
        bool zRowsFromState = false;
        unsigned megaScore = 0, zScore = 0, burstScore = 0;   // for the probe report
        BattlePowerPixel pixels[16] = {}, burst[12] = {};     // the exact pixels, as before
    };

    // previous: the last frame's candidate (Z's shine frames keep it). burstAllowed: the
    // player's battler is Necrozma (the old loose shape, kept as it was).
    BattlePowerRead ReadBattlePower(const Match::Source &src, const BattlePowerHint &hint, bool tolerant,
                                    BattlePower previous, bool burstAllowed);
}
