#pragma once

// Poké Pelago's button hints in Alola Edge and Hau'oli Honeycomb (mockup: the design files). The game
// draws its isles, Mohn and his menus. Pure code: tests/plaza_styled_test.cpp. Pelago.cpp reads the game and has the keys.

#include "Screens/Pelago.hpp"

namespace OneScreen
{
namespace Screens
{
    // Seconds. shown: since these hints came up; stepped: since L (step -1) or R (1). still: Menu Motion Off.
    struct PelagoClock { float shown = 99.f, stepped = 99.f; int step = 0; bool reduced = false, still = false; };

    void DrawPelago(UI::Canvas &canvas, PelagoView view, bool honey, const PelagoClock &clock);
    bool PelagoMoving(PelagoView view, const PelagoClock &clock);
    UI::Rect PelagoBox(PelagoView view);
}
}
