#pragma once

#include <cstdint>

// Stars Deluxe (owner, 13 Dec): a sprinkle of Pokémon Ultra Sun has in its data but not in its
// wild, plus every region's starters. "A fun sprinkle, not a full rewrite": each zone gets one
// extra land Pokémon and one extra water Pokémon of its own (always the same for that zone, so
// players can tell each other where to look), each turning up in about 1 in 20 wild battles;
// a starter turns up in about 1 in 100 land battles anywhere. No SOS allies, no Ultra Space,
// no future-generation Pokémon. The stage follows the level (a Lv 30 Pidgey is a Pidgeotto).
//
// No CTRPF dependency: tests/wild_extras_test.cpp checks the tables on the PC.
namespace OneScreen
{
    namespace WildExtras
    {
        enum class Kind : uint8_t { None, Zone, Water, Starter, Scan };

        struct Line
        {
            uint16_t base;
            uint16_t mid;
            uint8_t midLevel;
            uint16_t last;
            uint8_t lastLevel;
        };

        // `drawn`: the species the game picked (low 11 bits); `roll`: a random number 0..999;
        // `extra`: another random number (which starter). Returns the base species of the extra
        // Pokémon, or 0 to keep the game's.
        uint16_t Pick(uint16_t zone, uint16_t drawn, uint32_t roll, uint32_t extra, Kind &kind);
        // The stage of `base`'s line at `level`.
        uint16_t StageFor(uint16_t base, unsigned level);
        // True if `species` lives on the water (a surfing or fishing table).
        bool IsWater(uint16_t species);
        // The zone's own extra land and water Pokémon (for the log and tests).
        uint16_t ZoneLand(uint16_t zone);
        uint16_t ZoneWater(uint16_t zone);

        const Line *LandLines(unsigned &count);
        const Line *WaterLines(unsigned &count);
        const Line *StarterLines(unsigned &count);

        // Island Scan (owner, 13 Dec: "ALL Island Scan Pokemon as regular wild spawns"): the 28
        // Pokemon the game only gives through a QR Island Scan, in the wild at the game's own scan
        // spot (the area's key zone, Where ZoneAreaKey), as they are (no stage change), about
        // 1 in 20 battles there. Scatterbug's spot, Hau'oli City, has no wild grass: the next area,
        // Hau'oli Outskirts. Horsea and Spheal are on the water.
        struct ScanSpot
        {
            uint16_t zone;
            uint16_t species;
            bool water;
        };
        const ScanSpot *ScanSpots(unsigned &count);
        uint16_t ScanSpecies(uint16_t zone, bool water);   // 0: none there

        // Per 1000 wild battles.
        constexpr uint32_t ZoneRate = 50, StarterRate = 10, ScanRate = 50;
    }
}
