#pragma once

// Move learning in Alola Edge (D) and Hau'oli Honeycomb (E): the battle Bag's panel with the four
// moves, the new one and "Don't learn"; the check beside it; the result as a message flag. Outside battle (a TM, a Rare
// Candy) the same over the menus' backdrop with the Pokemon at the left. From the approved mockups (the design
// files' pieces.js). Pages, keys and what the game is told stay MoveLearnMenu.cpp's. Pure code: tests/move_learn_styled_test.cpp.

#include "Screens/MoveLearnMenu.hpp"

namespace OneScreen
{
namespace Screens
{
    struct LearnView
    {
        LearnPage page = LearnPage::Hidden;
        bool honey = false;
        float scale = 1.f;              // [battle] battle_size, as the battle Bag's panel; 1 outside battle
        const LearnSnapshot *snap = nullptr;
        u8 cursor = 0;                  // 0-3, LearnSkipRow
        std::string note;
        std::string mon, oldMove, newMove;  // the result: who, the move forgotten ("": the new one wasn't learned)
    };

    // Seconds since things happened (100: long ago).
    struct LearnClock
    {
        float shown = 100.f, cursor = 100.f, ask = 100.f, done = 100.f;
        int from = -1;                  // the cursor came from here
        bool still = false, reduced = false;
    };

    void DrawMoveLearn(UI::Canvas &canvas, const LearnView &view, const LearnClock &clock);
    bool MoveLearnMoving(const LearnClock &clock);      // draw again next frame
    // What a tap at (x, y) of the layer is on: 0-3 a move, LearnSkipRow; on the check 0 its answer. -1: nothing.
    int MoveLearnHitTest(const LearnView &view, UI::s32 x, UI::s32 y);
    // The layer's area for the page.
    UI::Rect MoveLearnBox(LearnPage page, bool field, bool honey, float scale);
}
}
