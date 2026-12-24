#pragma once

// The move's card (L in move select) in Alola Edge (D) and Hau'oli Honeycomb (E): its name, type, category,
// power, accuracy and description, over the four plates. From the approved mockup (the design files, section 1).
// The keys stay BattleMenu.cpp's. Pure code: tests/move_info_styled_test.cpp.

#include "Screens/BattleMenu.hpp"

namespace OneScreen
{
namespace Screens
{
    struct MoveInfoClock
    {
        float shown = 100.f, closed = -1.f;     // seconds since L opened it, since it was closed (-1: open)
        float cursor = 100.f;                   // since the cursor moved, `from` a move (-1: none)
        int from = -1;
        bool reduced = false;
    };

    // How far it is in, 0 to 1 (the hints below it change with it).
    float MoveInfoIn(const MoveInfoClock &clock);
    bool MoveInfoMoving(const MoveInfoClock &clock);
    // Before the plates: it draws on the whole picture, they are stretched to it.
    void DrawMoveInfo(UI::Canvas &canvas, const BattleSnapshot &snap, u8 cursor, bool honey, const MoveInfoClock &clock);
    UI::Rect MoveInfoBox(bool honey);
}
}
