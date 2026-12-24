#pragma once

namespace OneScreen
{
namespace Screens
{
    // Seconds since the screen came up, the cursor moved (from `from`), the window came up, its cursor moved (from
    // `choiceFrom`), the team was turned (`dir` 1: to the next one), and a Pokemon went in (tile `popTile`).
    // 99: long ago; Menu Motion Off gives only that.
    struct TreeClock
    {
        float shown = 99.f, moved = 99.f, window = 99.f, chosen = 99.f, turned = 99.f, pop = 99.f;
        int from = -1, choiceFrom = -1, dir = 1, popTile = -1;
        bool reduced = false;
    };
}
}
