// Who is learning a move in battle (MoveData.hpp PickLearner, beta.29 tester report: the forget
// screen showed the Pokémon on the field, or the one before, while another one learned).
#include <cstdio>
#include <vector>

#include "MoveData.hpp"

using namespace OneScreen;

static LearnCandidate C(u8 id, u16 level, u16 a, u16 b, u16 c, u16 d, u16 learnLevel)
{
    LearnCandidate x;
    x.id = id;
    x.level = level;
    x.moves[0] = a; x.moves[1] = b; x.moves[2] = c; x.moves[3] = d;
    x.learnLevel = learnLevel;
    return x;
}

int main()
{
    int fails = 0;
    auto check = [&](bool ok, const char *what) { if (!ok) { std::printf("FAIL: %s\n", what); fails++; } };

    // The report: Pinsir (id 2) on the field, Mudbray (id 0, Exp. Share) learns Double Kick (24) at its level.
    {
        const std::vector<LearnCandidate> party = {
            C(2, 35, 317, 280, 404, 206, 0),     // Pinsir: doesn't learn it
            C(1, 38, 492, 95, 94, 115, 0),       // Malamar
            C(0, 17, 189, 23, 0, 0, 17),         // Mudbray with 2 moves: learns it without asking
            C(4, 20, 1, 2, 3, 4, 0),
        };
        check(PickLearner(party, 24) == -1, "no one with four moves learns it");
        std::vector<LearnCandidate> full = party;
        full[2] = C(0, 17, 189, 23, 34, 523, 17);
        check(PickLearner(full, 24) == 0, "Mudbray, not the Pinsir on the field");
    }
    // Two learn it at their level now: not sure.
    {
        const std::vector<LearnCandidate> party = { C(0, 20, 1, 2, 3, 4, 20), C(1, 20, 5, 6, 7, 8, 20) };
        check(PickLearner(party, 99) == LearnerUnclear, "two at their level");
    }
    // Two that could have learned it earlier, none at its level: not sure either.
    {
        const std::vector<LearnCandidate> party = { C(0, 22, 1, 2, 3, 4, 20), C(1, 23, 5, 6, 7, 8, 20) };
        check(PickLearner(party, 99) == LearnerUnclear, "two past their level");
    }
    // One at its level beats one that could have learned it earlier.
    {
        const std::vector<LearnCandidate> party = { C(0, 25, 1, 2, 3, 4, 20), C(1, 30, 5, 6, 7, 8, 30) };
        check(PickLearner(party, 99) == 1, "exact level wins");
    }
    // Already knows it: never the learner.
    {
        const std::vector<LearnCandidate> party = { C(0, 30, 99, 2, 3, 4, 30), C(1, 31, 5, 6, 7, 8, 28) };
        check(PickLearner(party, 99) == 1, "knows it already");
    }
    // Learnset parsing, form index, learn level.
    {
        const std::vector<u8> entry = { 1, 0, 1, 0, 24, 0, 17, 0, 0x7F, 0, 30, 0, 0xFF, 0xFF, 0xFF, 0xFF, 9, 0, 9, 0 };
        std::vector<LevelMove> moves;
        check(ParseLearnset(entry, moves) && moves.size() == 3 && moves[1].move == 24 && moves[1].level == 17, "parse");
        check(LearnLevel(moves, 24, 18) == 17 && LearnLevel(moves, 24, 16) == 0 && LearnLevel(moves, 127, 30) == 30, "learn level");
        std::vector<u8> personal(0x54, 0);
        personal[0x1C] = 0x20; personal[0x1D] = 0x03;   // first form at 800
        personal[0x20] = 3;
        check(LearnsetIndex(19, 0, personal) == 19 && LearnsetIndex(19, 1, personal) == 800 && LearnsetIndex(19, 2, personal) == 801
              && LearnsetIndex(19, 3, personal) == 19, "form index");
    }
    if (fails == 0) std::printf("learner_pick_test: ok\n");
    return fails == 0 ? 0 : 1;
}
