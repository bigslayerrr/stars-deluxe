#pragma once

// The battle's slim HP strips in Alola Edge (D) and Hau'oli Honeycomb (E): Battle Size Minimal, and your own in
// a Battle Royal. From the approved mockup (the design files, section 7). Pure code: tests/strip_styled_test.cpp.

#include "UI/Raster.hpp"
#include <string>

namespace OneScreen
{
namespace Screens
{
    using UI::u8; using UI::u16; using UI::u32;

    // Yours at the bottom left (Own the lowest, Own2 above it), the foe's at the top right, yours in a Battle Royal.
    enum class Strip : u8 { Own, Foe, Own2, Foe2, Royal };

    struct StripView
    {
        std::string name;
        u8 level = 0, pokerus = 0;
        u16 hp = 0, maxHp = 0, lagHp = 0;   // lagHp: the white bar's while HP drains, 0 none (Wire::LagHp)
        u32 status = 0;                     // as the game numbers it, 0 none
        bool shiny = false, active = false; // active: this one chooses now (doubles)
    };
    // Seconds since the battle's HUD came up.
    struct StripClock { float shown = 100.f; bool reduced = false; };

    bool StripsMoving(const StripClock &clock);
    void DrawStrip(UI::Canvas &canvas, Strip which, const StripView &view, bool honey, const StripClock &clock);
    UI::Rect StripBox(Strip which);
}
}
