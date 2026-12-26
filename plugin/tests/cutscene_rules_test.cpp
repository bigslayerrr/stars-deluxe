// CutsceneRules.hpp: when a pausing script may run on in the same frame of a skipped cut-scene.
#include "../Includes/CutsceneRules.hpp"
#include <cstdio>
#include <vector>

using namespace OneScreen::CutsceneRules;

static int s_checks = 0, s_failed = 0;
#define CHECK(x) do { s_checks++; if (!(x)) { s_failed++; std::printf("FAILED line %d: %s\n", __LINE__, #x); } } while (0)

namespace
{
    enum What { Wait, OwnSleep, Load, WaitFunc, End };   // what a script does up to its next sleep

    // Runs a made-up script the way the skip does: up to 64 steps a frame. Returns the frame each entry ran in.
    std::vector<int> Play(const std::vector<What> &script)
    {
        std::vector<int> at(script.size(), -1);
        uint32_t calls = 0, waits = 0;
        bool lastWasWait = false;
        size_t pc = 0;
        for (int frame = 0; frame < 1000 && pc < script.size(); frame++)
            for (int n = 0; n < 64 && pc < script.size(); n++)
            {
                Step s;
                s.callsBefore = calls;
                s.result = Asleep; s.state = Asleep;
                while (pc < script.size() && script[pc] == Load) { calls++; lastWasWait = false; waits = 0; at[pc++] = frame; }
                if (pc >= script.size()) break;
                const What w = script[pc];
                at[pc++] = frame;
                if (w == End) return at;
                if (w == Wait) { calls++; waits = lastWasWait ? waits + 1 : 1; lastWasWait = true; }
                if (w == WaitFunc) { calls++; s.waiting = 1; lastWasWait = false; waits = 0; }
                s.callsAfter = calls;
                s.lastWasWait = lastWasWait;
                s.pausing = waits >= 2;
                if (!PauseGoesOn(s)) break;
            }
        return at;
    }
}

int main()
{
    // A pause of 15 frames takes the first Wait's frame and one more.
    std::vector<What> pause(15, Wait);
    pause.push_back(End);
    CHECK(Play(pause).back() == 1);

    // The Gladion scene: a pause, the script's own sleep (the battle starts), then the motions for the scene after it.
    // They may load only after the game has had its frame.
    std::vector<What> battle(15, Wait);
    battle.push_back(OwnSleep);
    battle.push_back(Load);
    battle.push_back(End);
    const std::vector<int> at = Play(battle);
    CHECK(at[16] == at[15] + 1);
    CHECK(at[14] == 1);

    // Two of its own sleeps in a row each get a frame; the pause after them is short again.
    std::vector<What> two = { Wait, Wait, Wait, OwnSleep, OwnSleep, Load, Wait, Wait, Wait, Wait, End };
    const std::vector<int> t = Play(two);
    CHECK(t[4] == t[3] + 1);
    CHECK(t[5] == t[4] + 1);
    CHECK(t[10] <= t[5] + 2);

    // One thing missing at a time.
    Step ok;
    ok.result = Asleep; ok.state = Asleep; ok.pausing = true; ok.lastWasWait = true; ok.callsBefore = 7; ok.callsAfter = 8;
    CHECK(PauseGoesOn(ok));
    Step s = ok; s.result = -1; CHECK(!PauseGoesOn(s));
    s = ok; s.state = 0; CHECK(!PauseGoesOn(s));
    s = ok; s.waiting = 1; CHECK(!PauseGoesOn(s));
    s = ok; s.count = 1; CHECK(!PauseGoesOn(s));
    s = ok; s.pausing = false; CHECK(!PauseGoesOn(s));
    s = ok; s.lastWasWait = false; CHECK(!PauseGoesOn(s));
    s = ok; s.callsAfter = s.callsBefore; CHECK(!PauseGoesOn(s));
    // The counter of calls may wrap round.
    s = ok; s.callsBefore = 0xFFFFFFFFu; s.callsAfter = 0; CHECK(PauseGoesOn(s));

    std::printf("cutscene_rules_test: %d checks, %d failed\n", s_checks, s_failed);
    return s_failed != 0;
}
