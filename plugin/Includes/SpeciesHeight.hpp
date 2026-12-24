#pragma once

#include <3ds/types.h>

namespace OneScreen
{
    // Each species' height in decimetres (index = National Dex number, 0 unused), the
    // published Pokedex figure (public data, PokeAPI's pokemon.csv, default forms). Used to keep
    // a following Pokemon a sensible size beside the player.
    static const u8 SpeciesHeightDm[808] =
    {
        0, 7, 10, 20, 6, 11, 17, 5, 10, 16, 3, 7, 11, 3, 6, 10, 3, 11, 15, 3,
        7, 3, 12, 20, 35, 4, 8, 6, 10, 4, 8, 13, 5, 9, 14, 6, 13, 6, 11, 5,
        10, 8, 16, 5, 8, 12, 3, 10, 10, 15, 2, 7, 4, 10, 8, 17, 5, 10, 7, 19,
        6, 10, 13, 9, 13, 15, 8, 15, 16, 7, 10, 17, 9, 16, 4, 10, 14, 10, 17, 12,
        16, 3, 10, 8, 14, 18, 11, 17, 9, 12, 3, 15, 13, 16, 15, 88, 10, 16, 4, 13,
        5, 12, 4, 20, 4, 10, 15, 14, 12, 6, 12, 10, 19, 11, 10, 22, 4, 12, 6, 13,
        8, 11, 13, 15, 14, 11, 13, 15, 14, 9, 65, 25, 3, 3, 10, 8, 9, 8, 4, 10,
        5, 13, 18, 21, 17, 16, 20, 18, 40, 22, 20, 4, 9, 12, 18, 5, 9, 17, 6, 11,
        23, 8, 18, 7, 16, 10, 14, 5, 11, 18, 5, 12, 3, 3, 3, 3, 6, 2, 15, 6,
        8, 14, 4, 4, 8, 12, 11, 4, 6, 8, 8, 3, 8, 12, 4, 14, 9, 10, 5, 20,
        7, 5, 13, 15, 6, 12, 15, 11, 92, 6, 14, 5, 18, 6, 15, 9, 6, 18, 7, 8,
        4, 11, 6, 6, 9, 9, 21, 17, 6, 14, 18, 5, 11, 6, 14, 12, 7, 14, 4, 6,
        7, 12, 15, 19, 21, 20, 6, 12, 20, 52, 38, 6, 5, 9, 17, 4, 9, 19, 4, 7,
        15, 5, 10, 4, 5, 3, 6, 10, 7, 12, 5, 12, 15, 5, 10, 13, 3, 7, 6, 12,
        4, 8, 16, 5, 8, 4, 12, 8, 14, 20, 5, 8, 8, 6, 10, 15, 10, 23, 2, 10,
        6, 11, 5, 6, 4, 9, 21, 6, 13, 6, 15, 4, 4, 7, 6, 3, 4, 17, 8, 18,
        20, 145, 7, 19, 5, 7, 9, 11, 7, 11, 20, 4, 13, 4, 11, 13, 27, 10, 12, 4,
        9, 6, 11, 5, 15, 10, 15, 7, 15, 6, 62, 3, 10, 6, 11, 8, 16, 20, 6, 12,
        6, 7, 15, 8, 11, 14, 4, 17, 18, 10, 6, 6, 11, 15, 6, 12, 16, 17, 18, 19,
        14, 20, 45, 35, 70, 3, 17, 4, 11, 22, 5, 9, 12, 4, 8, 17, 3, 6, 12, 5,
        10, 3, 10, 5, 9, 14, 2, 9, 9, 16, 5, 13, 2, 5, 9, 3, 12, 4, 7, 11,
        4, 5, 3, 9, 12, 4, 12, 4, 12, 9, 9, 5, 10, 2, 4, 10, 5, 13, 5, 6,
        6, 5, 10, 7, 14, 19, 6, 7, 12, 8, 20, 8, 13, 7, 13, 14, 4, 12, 10, 10,
        22, 11, 12, 17, 24, 20, 18, 16, 15, 19, 10, 8, 20, 25, 9, 16, 14, 22, 13, 3,
        3, 3, 3, 54, 42, 17, 37, 45, 15, 4, 3, 15, 2, 32, 4, 6, 8, 33, 5, 10,
        16, 5, 8, 15, 5, 11, 4, 9, 12, 4, 11, 6, 11, 6, 10, 6, 10, 6, 11, 3,
        6, 12, 8, 16, 4, 9, 17, 4, 9, 3, 7, 11, 6, 12, 14, 5, 8, 15, 13, 14,
        3, 5, 12, 4, 12, 25, 3, 7, 5, 11, 10, 7, 10, 15, 6, 13, 10, 3, 14, 6,
        11, 14, 5, 17, 7, 12, 5, 14, 6, 19, 7, 16, 4, 5, 4, 7, 15, 3, 6, 10,
        5, 13, 4, 11, 13, 6, 19, 4, 5, 10, 2, 6, 12, 22, 12, 1, 8, 6, 10, 3,
        6, 6, 2, 12, 21, 5, 10, 3, 6, 10, 6, 10, 18, 5, 26, 11, 4, 8, 7, 9,
        14, 16, 10, 28, 5, 16, 16, 5, 15, 5, 12, 14, 3, 8, 14, 18, 11, 16, 21, 19,
        20, 15, 15, 32, 29, 15, 30, 14, 6, 15, 4, 7, 16, 4, 10, 15, 3, 6, 15, 4,
        10, 3, 7, 12, 3, 3, 12, 6, 15, 1, 2, 11, 9, 17, 6, 21, 12, 3, 6, 8,
        8, 17, 2, 8, 4, 8, 4, 15, 5, 13, 5, 18, 5, 13, 5, 10, 8, 25, 13, 27,
        10, 8, 2, 3, 3, 8, 20, 2, 4, 15, 4, 9, 10, 20, 5, 15, 30, 58, 50, 7,
        5, 17, 3, 7, 16, 4, 7, 18, 4, 6, 18, 3, 6, 11, 4, 7, 4, 5, 15, 6,
        17, 6, 1, 2, 5, 8, 2, 4, 7, 10, 25, 3, 18, 3, 9, 2, 10, 6, 12, 5,
        21, 3, 7, 12, 1, 15, 20, 5, 20, 5, 13, 3, 19, 23, 3, 4, 20, 3, 2, 9,
        30, 39, 6, 12, 16, 18, 12, 19, 13, 2, 1, 34, 40, 12, 24, 18, 38, 92, 3, 55,
        24, 10, 7, 6, 36, 55, 18, 15,
    };

    inline float SpeciesHeightM(u32 species)
    {
        return species > 0 && species < 808 ? SpeciesHeightDm[species] * 0.1f : 1.0f;
    }

#ifndef SD_FOLLOW_FORMS
#define SD_FOLLOW_FORMS 0
#endif

    // Forms a player can lead with whose published height is not their
    // species' (the table above has default forms only). Game form numbers. Alolan Exeggutor was
    // sized as a 2 m Exeggutor and only the box cap held it; Zygarde 10% as a 5 m Zygarde 50%
    // (shown 0.4 m tall); Hoopa Unbound as 0.5 m Confined. Same public data as the table.
    struct FormHeight { u16 species; u8 form; u8 dm; };
    static const FormHeight FormHeightsDm[] =
    {
        { 26, 1, 7 },   { 27, 1, 7 },   { 28, 1, 12 },  { 53, 1, 11 },  { 76, 1, 17 },   // Alolan Raichu, Sandshrew, Sandslash, Persian, Golem
        { 88, 1, 7 },   { 89, 1, 10 },  { 103, 1, 109 },                                  // Alolan Grimer, Muk, Exeggutor
        { 487, 1, 69 }, { 492, 1, 4 },                                                    // Giratina Origin, Shaymin Sky
        { 641, 1, 14 }, { 642, 1, 30 }, { 645, 1, 13 },                                   // Tornadus, Thundurus, Landorus Therian
        { 646, 1, 36 }, { 646, 2, 33 },                                                   // Kyurem White, Black
        { 710, 1, 3 },  { 710, 2, 5 },  { 710, 3, 8 },                                    // Pumpkaboo Small, Large, Super
        { 711, 1, 7 },  { 711, 2, 11 }, { 711, 3, 17 },                                   // Gourgeist Small, Large, Super
        { 718, 1, 12 }, { 718, 2, 12 },                                                   // Zygarde 10% (both abilities)
        { 720, 1, 65 },                                                                   // Hoopa Unbound
        { 745, 1, 11 },                                                                   // Lycanroc Midnight
        { 800, 1, 38 }, { 800, 2, 42 },                                                   // Necrozma Dusk Mane, Dawn Wings
    };

    // The height to size a follower by: its form's own when SD_FOLLOW_FORMS and listed above.
    inline float SpeciesFormHeightM(u32 species, u32 form)
    {
#if SD_FOLLOW_FORMS
        for (const FormHeight &f : FormHeightsDm)
            if (f.species == species && f.form == form)
                return f.dm * 0.1f;
#else
        (void)form;
#endif
        return SpeciesHeightM(species);
    }
}
