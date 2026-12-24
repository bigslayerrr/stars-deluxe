#pragma once
// The name keyboard in Alola Edge and Hau'oli Honeycomb: a page over the whole picture. The keys, what
// they type and the cursor's way round them stay KeyboardGrid.cpp's; this only draws them and says which one a tap hits.
#include "Screens/KeyboardGrid.hpp"

namespace OneScreen
{
namespace Screens
{
    struct KeyboardClock
    {
        float shown = 100.f;                // seconds since the keyboard came up
        float moved = 100.f;                // since the cursor left `from`
        int from = -1;
        bool reduced = false;
    };
    // The whole layer: the page draws past its sides on a wide picture (OpWide), a layer may not reach there.
    static constexpr UI::Rect KeyboardStyledArea = { 0, 0, 400, 240 };

    void DrawKeyboardStyled(UI::Canvas &canvas, const KeyboardView &view, bool honey, const KeyboardClock &clock);
    bool KeyboardStyledMoving(const KeyboardClock &clock);
    // The key under a tap on the 400 x 240 layer, or the nearest one no more than 9 mockup px away; -1 none.
    int KeyboardStyledTap(float x, float y);
}
}
