#pragma once

#include <cstdint>

namespace OneScreen
{
    // The game's scene manager: a table of scene objects, the oldest first, 0 behind the last. The game's own
    // table has room for 32 (the count stands in its heap block). Up to 0.2.3 most readers here looked at the
    // first 8 only; a nickname after a catch was seen 10 deep, and what lies on top was missed then.
    static const uint32_t SceneStackSlots = 32;
}
