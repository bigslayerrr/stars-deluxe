#pragma once

// Move data (type, category, power, accuracy, PP) from the game's own RomFS,
// so the plugin ships none of it: GARC `a/0/1/1` (Ultra Sun; the v1.2 update
// doesn't replace it) has one entry, a "WD" pack of 729 records of 0x28
// bytes, one per move ID (docs/MOVE-LEARN.md). Pure, with no CTRPF
// dependency, so tests/ can build it on the PC.

#include <string>
#include <vector>

#include "RomfsText.hpp"

namespace OneScreen
{
    // GARC path and entry of the move data.
    extern const char *const MoveDataGarc;  // "a/0/1/1"

    struct MoveInfo
    {
        bool known = false;
        u8 type = 0xFF;      // 0 Normal ... 17 Fairy
        u8 category = 0xFF;  // 0 status, 1 physical, 2 special
        u8 power = 0;        // 0 for status moves (and a few with varying power)
        u8 accuracy = 0;     // 101 = never misses
        u8 pp = 0;           // base PP
    };

    // Splits a "WD" pack (the GARC entry) into one MoveInfo per record.
    bool ParseMovePack(const std::vector<u8> &pack, std::vector<MoveInfo> &moves, std::string &error);

    // Reads and parses the pack from a RomFS image.
    bool ReadMoveData(const RomfsRead &read, std::vector<MoveInfo> &moves, std::string &error);

    // "Physical", "Special", "Status", or "?".
    const char *MoveCategoryName(u8 category);

    // --- Level-up learnsets (move-learn: who is learning, beta.29 tester report) ---
    // GARC `a/0/1/3`: one entry per species (forms after them), {u16 move, u16 level} pairs ended
    // by a 0xFFFF move. A form's entry: the personal table (`a/0/1/7`, one 0x54-byte entry per
    // species) has its first alternate form's index at +0x1C and the form count at +0x20.
    extern const char *const LearnsetGarc;  // "a/0/1/3"
    extern const char *const PersonalGarc;  // "a/0/1/7"

    struct LevelMove { u16 move = 0; u16 level = 0; };

    bool ParseLearnset(const std::vector<u8> &entry, std::vector<LevelMove> &moves);
    // The learnset entry of `form` (0 = the species' own entry) from a personal entry.
    u32 LearnsetIndex(u16 species, u8 form, const std::vector<u8> &personal);
    // Reads species + form's level-up moves from a RomFS image.
    bool ReadLearnset(const RomfsRead &read, u16 species, u8 form, std::vector<LevelMove> &moves, std::string &error);
    // The level `moves` teaches `move` at: the highest one not above `level`, 0 if none.
    u16 LearnLevel(const std::vector<LevelMove> &moves, u16 move, u16 level);

    // A party member in battle, for PickLearner: its battle-team id, level, moves and the level
    // its learnset teaches the new move at (LearnLevel, 0 = never).
    struct LearnCandidate { u8 id = 0xFF; u16 level = 0; u16 moves[4] = {}; u16 learnLevel = 0; };
    // Who is learning `move`: a Pokémon with four moves, none of them `move`, whose learnset
    // teaches it at its level now; else, if no one has it at exactly its level, the only one that
    // learns it by its level. -1 if no one, LearnerUnclear if more than one: two of the same species, say.
    static constexpr int LearnerUnclear = -2;
    int PickLearner(const std::vector<LearnCandidate> &party, u16 move);
}
