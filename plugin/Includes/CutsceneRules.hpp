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

        // What moves while a scene goes on. A press of A on a message is not in it: the skip presses again and again.
        struct Mark
        {
            uint32_t calls = 0;      // natives called by all scripts
            uint32_t script = 0;     // the running script's object
            uint32_t message = 0;    // the message window's function (0: none up)
            uint32_t wait = 0;       // the wait function that is up (0: none)
            bool operator==(const Mark &o) const { return calls == o.calls && script == o.script && message == o.message && wait == o.wait; }
        };

        // The safety net for a skipped scene that no longer moves. Only the time the skip itself is running counts, and
        // of one pass at most MostPassMs (the app in the background, a long load). True once, when nothing in the
        // Mark has changed for LimitMs: the skip then lets go. Nothing here touches the scene.
        struct StuckWatch
        {
            static constexpr uint32_t LimitMs = 20000, MostPassMs = 200;
            Mark last;
            uint64_t before = 0;
            uint32_t stillMs = 0;
            bool on = false;

            bool Update(bool skipping, const Mark &mark, uint64_t nowMs)
            {
                const uint64_t passed = nowMs - before;
                before = nowMs;
                if (!skipping || !on || !(mark == last))
                {
                    on = skipping;
                    last = mark;
                    stillMs = 0;
                    return false;
                }
                stillMs += passed < MostPassMs ? (uint32_t)passed : MostPassMs;
                if (stillMs < LimitMs) return false;
                on = false;
                stillMs = 0;
                return true;
            }
        };
    }
}
