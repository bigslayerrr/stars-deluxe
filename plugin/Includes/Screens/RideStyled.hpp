#pragma once
// The Ride Pager in Alola Edge and Hau'oli Honeycomb: the panel at the right with a plate per ride,
// from the approved mockup (the design files). RidePager.cpp reads the list and keeps the
// keys; this only draws. Pure code: tests/ride_styled_test.cpp builds it.
#include <string>
#include <vector>

#include "UI/Raster.hpp"

namespace OneScreen
{
namespace Screens
{
    struct RideRow
    {
        std::string name, line;             // the ride's name; what it does, or why it can't be called
        UI::u8 type = 0;                        // its Pokemon's
        UI::u16 icon = 0;                       // 0: none, or not loaded yet
        bool usable = false;
        bool ridden = false;                // keeps its colour, also where the player can't get down
        bool refused = false;               // A was pressed on it: the line in yellow
        bool plus = false;                  // the game's "+" (registered)
    };
    struct RideView
    {
        std::string title, riding, ask;     // ask: the A hint
        bool can = true;                    // A does something: else its hint is faint
        std::vector<RideRow> rows;
        int cursor = 0;
    };
    // Seconds since things happened (100: long ago).
    struct RideClock
    {
        float shown = 100.f, moved = 100.f;
        int from = -1;                      // the cursor came from here
        bool reduced = false, still = false;    // still: Menu Motion Off
    };

    void DrawRides(UI::Canvas &canvas, const RideView &v, bool honey, const RideClock &c);
    bool RidesMoving(const RideView &v, const RideClock &c);
    // Row `i`'s plate, for taps, and the layer that holds it all.
    UI::Rect RideRowBox(int i, bool honey);
    UI::Rect RideBox(void);

    // A ride as the game numbers it (0 to 6): its Pokemon and that one's type. Any other: 0, Normal.
    UI::u16 RideSpecies(unsigned id);
    UI::u8 RideType(unsigned id);
}
}
