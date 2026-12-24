#include "WildExtras.hpp"

namespace OneScreen
{
    namespace WildExtras
    {
        namespace
        {
            // Land Pokémon from Kanto to Kalos that Ultra Sun has no wild slot for (picked by
            // hand; legendaries, fossils and trade-only lines left out). Level-up evolutions only:
            // a line that evolves by a stone, trade or friendship stays at its first stage.
            const Line Land[] = {
                { 16, 17, 18, 18, 36 },     // Pidgey, Pidgeotto, Pidgeot
                { 23, 24, 22, 0, 0 },       // Ekans, Arbok
                { 29, 30, 16, 0, 0 },       // Nidoran F, Nidorina
                { 32, 33, 16, 0, 0 },       // Nidoran M, Nidorino
                { 48, 49, 31, 0, 0 },       // Venonat, Venomoth
                { 77, 78, 40, 0, 0 },       // Ponyta, Rapidash
                { 84, 85, 31, 0, 0 },       // Doduo, Dodrio
                { 100, 101, 30, 0, 0 },     // Voltorb, Electrode
                { 109, 110, 35, 0, 0 },     // Koffing, Weezing
                { 111, 112, 42, 0, 0 },     // Rhyhorn, Rhydon
                { 114, 0, 0, 0, 0 },        // Tangela
                { 161, 162, 15, 0, 0 },     // Sentret, Furret
                { 163, 164, 20, 0, 0 },     // Hoothoot, Noctowl
                { 179, 180, 15, 181, 30 },  // Mareep, Flaaffy, Ampharos
                { 187, 188, 18, 189, 27 },  // Hoppip, Skiploom, Jumpluff
                { 191, 0, 0, 0, 0 },        // Sunkern
                { 193, 0, 0, 0, 0 },        // Yanma
                { 204, 205, 31, 0, 0 },     // Pineco, Forretress
                { 216, 217, 30, 0, 0 },     // Teddiursa, Ursaring
                { 220, 221, 33, 0, 0 },     // Swinub, Piloswine
                { 231, 232, 25, 0, 0 },     // Phanpy, Donphan
                { 234, 0, 0, 0, 0 },        // Stantler
                { 261, 262, 18, 0, 0 },     // Poochyena, Mightyena
                { 263, 264, 20, 0, 0 },     // Zigzagoon, Linoone
                { 265, 266, 7, 267, 10 },   // Wurmple, Silcoon, Beautifly
                { 273, 274, 14, 0, 0 },     // Seedot, Nuzleaf
                { 276, 277, 22, 0, 0 },     // Taillow, Swellow
                { 285, 286, 23, 0, 0 },     // Shroomish, Breloom
                { 287, 288, 18, 289, 36 },  // Slakoth, Vigoroth, Slaking
                { 293, 294, 20, 295, 40 },  // Whismur, Loudred, Exploud
                { 300, 0, 0, 0, 0 },        // Skitty
                { 304, 305, 32, 306, 42 },  // Aron, Lairon, Aggron
                { 307, 308, 37, 0, 0 },     // Meditite, Medicham
                { 311, 0, 0, 0, 0 },        // Plusle
                { 312, 0, 0, 0, 0 },        // Minun
                { 322, 323, 33, 0, 0 },     // Numel, Camerupt
                { 325, 326, 32, 0, 0 },     // Spoink, Grumpig
                { 335, 0, 0, 0, 0 },        // Zangoose
                { 336, 0, 0, 0, 0 },        // Seviper
                { 353, 354, 37, 0, 0 },     // Shuppet, Banette
                { 355, 356, 37, 0, 0 },     // Duskull, Dusclops
                { 396, 397, 14, 398, 34 },  // Starly, Staravia, Staraptor
                { 399, 400, 15, 0, 0 },     // Bidoof, Bibarel
                { 401, 402, 10, 0, 0 },     // Kricketot, Kricketune
                { 403, 404, 15, 405, 30 },  // Shinx, Luxio, Luxray
                { 412, 0, 0, 0, 0 },        // Burmy
                { 415, 0, 0, 0, 0 },        // Combee
                { 417, 0, 0, 0, 0 },        // Pachirisu
                { 420, 421, 25, 0, 0 },     // Cherubi, Cherrim
                { 427, 0, 0, 0, 0 },        // Buneary
                { 431, 432, 38, 0, 0 },     // Glameow, Purugly
                { 434, 435, 34, 0, 0 },     // Stunky, Skuntank
                { 449, 450, 34, 0, 0 },     // Hippopotas, Hippowdon
                { 453, 454, 37, 0, 0 },     // Croagunk, Toxicroak
                { 459, 460, 40, 0, 0 },     // Snover, Abomasnow
                { 504, 505, 20, 0, 0 },     // Patrat, Watchog
                { 519, 520, 21, 521, 32 },  // Pidove, Tranquill, Unfezant
                { 522, 523, 27, 0, 0 },     // Blitzle, Zebstrika
                { 527, 0, 0, 0, 0 },        // Woobat
                { 529, 530, 31, 0, 0 },     // Drilbur, Excadrill
                { 540, 541, 20, 0, 0 },     // Sewaddle, Swadloon
                { 543, 544, 22, 545, 30 },  // Venipede, Whirlipede, Scolipede
                { 554, 555, 35, 0, 0 },     // Darumaka, Darmanitan
                { 556, 0, 0, 0, 0 },        // Maractus
                { 557, 558, 34, 0, 0 },     // Dwebble, Crustle
                { 559, 560, 39, 0, 0 },     // Scraggy, Scrafty
                { 562, 563, 34, 0, 0 },     // Yamask, Cofagrigus
                { 570, 571, 30, 0, 0 },     // Zorua, Zoroark
                { 572, 0, 0, 0, 0 },        // Minccino
                { 574, 575, 32, 576, 41 },  // Gothita, Gothorita, Gothitelle
                { 577, 578, 32, 579, 41 },  // Solosis, Duosion, Reuniclus
                { 585, 586, 34, 0, 0 },     // Deerling, Sawsbuck
                { 595, 596, 36, 0, 0 },     // Joltik, Galvantula
                { 597, 598, 40, 0, 0 },     // Ferroseed, Ferrothorn
                { 599, 600, 38, 601, 49 },  // Klink, Klang, Klinklang
                { 602, 603, 39, 0, 0 },     // Tynamo, Eelektrik
                { 607, 608, 41, 0, 0 },     // Litwick, Lampent
                { 610, 611, 38, 612, 48 },  // Axew, Fraxure, Haxorus
                { 613, 614, 37, 0, 0 },     // Cubchoo, Beartic
                { 619, 620, 50, 0, 0 },     // Mienfoo, Mienshao
                { 621, 0, 0, 0, 0 },        // Druddigon
                { 631, 0, 0, 0, 0 },        // Heatmor
                { 632, 0, 0, 0, 0 },        // Durant
                { 659, 660, 20, 0, 0 },     // Bunnelby, Diggersby
                { 664, 665, 9, 666, 12 },   // Scatterbug, Spewpa, Vivillon
                { 667, 668, 35, 0, 0 },     // Litleo, Pyroar
                { 669, 670, 19, 0, 0 },     // Flabebe, Floette
                { 672, 673, 32, 0, 0 },     // Skiddo, Gogoat
                { 674, 0, 0, 0, 0 },        // Pancham
                { 676, 0, 0, 0, 0 },        // Furfrou
                { 677, 0, 0, 0, 0 },        // Espurr (Meowstic's look follows its gender)
                { 679, 680, 35, 0, 0 },     // Honedge, Doublade
                { 682, 0, 0, 0, 0 },        // Spritzee
                { 684, 0, 0, 0, 0 },        // Swirlix
                { 686, 687, 30, 0, 0 },     // Inkay, Malamar
                { 694, 0, 0, 0, 0 },        // Helioptile
                { 702, 0, 0, 0, 0 },        // Dedenne
            };

            // On the water (surfing and fishing tables).
            const Line Water[] = {
                { 86, 87, 34, 0, 0 },       // Seel, Dewgong
                { 98, 99, 28, 0, 0 },       // Krabby, Kingler
                { 116, 117, 32, 0, 0 },     // Horsea, Seadra
                { 194, 195, 20, 0, 0 },     // Wooper, Quagsire
                { 211, 0, 0, 0, 0 },        // Qwilfish
                { 270, 271, 14, 0, 0 },     // Lotad, Lombre
                { 341, 342, 30, 0, 0 },     // Corphish, Crawdaunt
                { 363, 364, 32, 365, 44 },  // Spheal, Sealeo, Walrein
                { 418, 419, 26, 0, 0 },     // Buizel, Floatzel
                { 535, 536, 25, 537, 36 },  // Tympole, Palpitoad, Seismitoad
                { 580, 581, 35, 0, 0 },     // Ducklett, Swanna
                { 688, 689, 39, 0, 0 },     // Binacle, Barbaracle
            };

            // Every region's starters, Alola's included (the two the player didn't pick).
            const Line Starters[] = {
                { 1, 2, 16, 3, 32 },        // Bulbasaur
                { 4, 5, 16, 6, 36 },        // Charmander
                { 7, 8, 16, 9, 36 },        // Squirtle
                { 152, 153, 16, 154, 32 },  // Chikorita
                { 155, 156, 14, 157, 36 },  // Cyndaquil
                { 158, 159, 18, 160, 30 },  // Totodile
                { 252, 253, 16, 254, 36 },  // Treecko
                { 255, 256, 16, 257, 36 },  // Torchic
                { 258, 259, 16, 260, 36 },  // Mudkip
                { 387, 388, 18, 389, 32 },  // Turtwig
                { 390, 391, 14, 392, 36 },  // Chimchar
                { 393, 394, 16, 395, 36 },  // Piplup
                { 495, 496, 17, 497, 36 },  // Snivy
                { 498, 499, 17, 500, 36 },  // Tepig
                { 501, 502, 17, 503, 36 },  // Oshawott
                { 650, 651, 16, 652, 36 },  // Chespin
                { 653, 654, 16, 655, 36 },  // Fennekin
                { 656, 657, 16, 658, 36 },  // Froakie
                { 722, 723, 17, 724, 34 },  // Rowlet
                { 725, 726, 17, 727, 34 },  // Litten
                { 728, 729, 17, 730, 34 },  // Popplio
            };

            // Species Ultra Sun puts in its surfing and fishing tables.
            const uint16_t WaterSpecies[] = {
                54, 55, 60, 61, 72, 73, 90, 91, 118, 119, 120, 121, 129, 130, 170, 171, 222, 223, 224,
                226, 278, 279, 318, 319, 320, 321, 339, 340, 349, 366, 369, 370, 456, 457, 458, 592,
                593, 690, 692, 746, 747, 771, 779, 781,
            };

            // Island Scan spots (Serebii's USUM table), by the
            // area's key zone: the lowest zone with that place name.
            const ScanSpot Scan[] = {
                // Melemele
                { 6, 4, false },      // Charmander, Route 3 (Sunday)
                { 30, 7, false },     // Squirtle, Seaward Cave (Monday)
                { 26, 95, false },    // Onix, Ten Carat Hill (Tuesday)
                { 8, 116, true },     // Horsea, Kala'e Bay (Wednesday)
                { 0, 664, false },    // Scatterbug, Hau'oli City -> Hau'oli Outskirts (Thursday)
                { 7, 1, false },      // Bulbasaur, Route 2 (Friday)
                { 28, 607, false },   // Litwick, Hau'oli Cemetery (Saturday)
                // Akala
                { 82, 280, false },   // Ralts, Route 6
                { 83, 363, true },    // Spheal, Route 7
                { 84, 256, false },   // Combusken, Route 8
                { 98, 679, false },   // Honedge, Akala Outskirts
                { 80, 15, false },    // Beedrill, Route 4
                { 81, 253, false },   // Grovyle, Route 5
                { 102, 259, false },  // Marshtomp, Brooklet Hill
                // Ula'ula
                { 188, 111, false },  // Rhyhorn, Blush Mountain
                { 168, 220, false },  // Swinub, Tapu Village
                { 171, 394, false },  // Prinplup, Route 16
                { 185, 388, false },  // Grotle, Ula'ula Meadow
                { 164, 18, false },   // Pidgeot, Route 10
                { 165, 391, false },  // Monferno, Route 11
                { 187, 610, false },  // Axew, Mount Hokulani
                // Poni
                { 267, 604, false },  // Eelektross, Poni Grove
                { 268, 306, false },  // Aggron, Poni Plains
                { 270, 479, false },  // Rotom, Poni Gauntlet
                { 273, 542, false },  // Leavanny, Poni Meadow
                { 290, 652, false },  // Chesnaught, Exeggutor Island
                { 264, 658, false },  // Greninja, Poni Wilds
                { 265, 655, false },  // Delphox, Ancient Poni Path
            };

            template <typename T, unsigned N> constexpr unsigned Count(const T (&)[N]) { return N; }

            uint32_t Hash(uint32_t x)
            {
                x ^= x >> 16;
                x *= 0x7FEB352Du;
                x ^= x >> 15;
                x *= 0x846CA68Bu;
                x ^= x >> 16;
                return x;
            }

            const Line *Find(uint16_t base)
            {
                for (const Line &l : Land) if (l.base == base) return &l;
                for (const Line &l : Water) if (l.base == base) return &l;
                for (const Line &l : Starters) if (l.base == base) return &l;
                return nullptr;
            }
        }

        bool IsWater(uint16_t species)
        {
            for (uint16_t s : WaterSpecies)
                if (s == species) return true;
            return false;
        }

        uint16_t ZoneLand(uint16_t zone) { return Land[Hash(zone * 2u + 1u) % Count(Land)].base; }
        uint16_t ZoneWater(uint16_t zone) { return Water[Hash(zone * 2u + 2u) % Count(Water)].base; }

        uint16_t Pick(uint16_t zone, uint16_t drawn, uint32_t roll, uint32_t extra, Kind &kind)
        {
            kind = Kind::None;
            const bool water = IsWater(drawn & 0x7FF);
            if (roll < ZoneRate)
            {
                kind = water ? Kind::Water : Kind::Zone;
                return water ? ZoneWater(zone) : ZoneLand(zone);
            }
            if (!water && roll < ZoneRate + StarterRate)
            {
                kind = Kind::Starter;
                return Starters[extra % Count(Starters)].base;
            }
            if (roll >= ZoneRate + StarterRate && roll < ZoneRate + StarterRate + ScanRate)
            {
                const uint16_t scan = ScanSpecies(zone, water);
                if (scan != 0)
                    kind = Kind::Scan;
                return scan;
            }
            return 0;
        }

        uint16_t ScanSpecies(uint16_t zone, bool water)
        {
            for (const ScanSpot &spot : Scan)
                if (spot.zone == zone && spot.water == water)
                    return spot.species;
            return 0;
        }

        const ScanSpot *ScanSpots(unsigned &count) { count = Count(Scan); return Scan; }

        uint16_t StageFor(uint16_t base, unsigned level)
        {
            const Line *l = Find(base);
            if (l == nullptr) return base;
            if (l->last != 0 && level >= l->lastLevel) return l->last;
            if (l->mid != 0 && level >= l->midLevel) return l->mid;
            return base;
        }

        const Line *LandLines(unsigned &count) { count = Count(Land); return Land; }
        const Line *WaterLines(unsigned &count) { count = Count(Water); return Water; }
        const Line *StarterLines(unsigned &count) { count = Count(Starters); return Starters; }
    }
}
