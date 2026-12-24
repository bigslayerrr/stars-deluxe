#pragma once

// A motion that a button starts is drawn one frame in. At its very start the first drawing after the
// press looks just like the one before it, so the two new looks answered a frame later than Classic.

namespace OneScreen
{
    constexpr float PressLead = 1.f / 30.f;     // a frame of the battle and the menus
    inline float Pressed(float seconds) { return seconds + PressLead; }
}
