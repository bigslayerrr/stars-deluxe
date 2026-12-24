#pragma once

// What the game's own tables say about a Pokémon: its species' types, growth rate and base stats (the personal table), its
// level from its EXP, and its nature's name. Read from game memory (SpeciesData.cpp); LevelForExp and ExpProgress are pure.

#include <string>

#include "PartyData.hpp"

namespace OneScreen
{
    // A Pokémon's two types from the game's personal table (form-aware); false if unreadable.
    bool SpeciesTypes(u16 species, u8 form, u8 types[2]);
    // A stored Pokémon's level from its EXP and its species' growth rate (the game's personal
    // table, +0x15); 0 when the table can't be read. LevelForExp is the pure part.
    int SpeciesLevel(u16 species, u8 form, u32 exp);
    int LevelForExp(u8 growth, u32 exp);
    // The same table's growth rate (0-5; 0xFF: can't be read), and how far `exp` is into `level`:
    // the points left to the next one (0 at level 100) and the part done, 0..1. Pure.
    u8 SpeciesGrowth(u16 species, u8 form);
    // Its base stats, in display order (HP, Atk, Def, SpA, SpD, Spe); false if unreadable.
    bool SpeciesBase(u16 species, u8 form, u8 base[6]);
    void ExpProgress(u8 growth, int level, u32 exp, u32 &toNext, float &frac);

    // Line `line` of the summary's word file `dat` (Party.hpp: SummaryNatureDat, ...) from the resident message cache when it
    // holds the file; empty otherwise.
    std::string CachedLine(u32 dat, u32 line);
    // The nature's name, the game's own while its summary text is loaded.
    std::string NatureName(u8 nature);
}
