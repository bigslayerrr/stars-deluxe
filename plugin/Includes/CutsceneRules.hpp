#pragma once
// Rules of the cut-scene skip that need no game: tested in tests/cutscene_rules_test.cpp.
#include <cstdint>

namespace OneScreen
{
    namespace CutsceneRules
    {
        // One step of a field script, as the skip sees it when the step is over.
        struct Step
        {
            int32_t result = 0;          // what the script's Exec gave back
            uint16_t state = 0;          // the script object's AMX state (+0x88)
            uint16_t waiting = 0;        // a wait function is up (+0x8A)
            uint32_t count = 0;          // frames left to sleep (+0x84)
            bool pausing = false;        // the script is in a row of Waits (or in one the skip cut)
            bool lastWasWait = false;    // the last thing it called is Wait
            uint32_t callsBefore = 0;    // natives called by all scripts before this step
            uint32_t callsAfter = 0;     // and after it
        };
        constexpr int32_t Asleep = 12;   // AMX_ERR_SLEEP

        // A pause may count on within the same frame only when this very step ended in a Wait. A script also goes to
        // sleep without calling anything, for the game to act first: a trainer battle starts after such a sleep. Run
        // on from there, the script was past the battle before it began: what it set up for the scene after it (people's
        // motions) was lost with the field, and a result was read that didn't exist yet (Gladion, Route 5: Hau
        // frozen and the scene never over, or a game over after a win).
        inline bool PauseGoesOn(const Step &s)
        {
            return s.result == Asleep && s.state == Asleep && s.waiting == 0 && s.count == 0
                && s.pausing && s.lastWasWait && s.callsAfter != s.callsBefore;
        }
    }
}
