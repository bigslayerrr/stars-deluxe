#pragma once

#include <cstdint>

namespace OneScreen
{
    // The game's scene manager: a table of scene objects, the oldest first, 0 behind the last. The game's own
    // table has room for 32 (the count stands in its heap block). Up to 0.2.3 most readers here looked at the
    // first 8 only; a nickname after a catch was seen 10 deep, and what lies on top was missed then.
    static const uint32_t SceneStackSlots = 32;

    // The open battle menu on that table: what lies on top, but the Bag itself wherever it lies. The battle Bag
    // puts its parts above its frame (read in the game: frame 8th, party column 10th, an item's page 11th).
    struct BattleMenuTop
    {
        uint32_t object = 0;
        bool bag = false;

        void Add(uint32_t next, bool bagFrame)
        {
            if (bag && !bagFrame)
                return;
            object = next;
            bag = bagFrame;
        }
    };
}
