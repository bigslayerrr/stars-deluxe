#pragma once

// The level-up card in Alola Edge (D) and Hau'oli Honeycomb (E), over the game's own panel: the old stats
// with what they gain, then the new ones. From the approved mockup (the design files, section 3). BattleScreen.cpp
// reads the numbers and says when the pages turn. Pure code: tests/level_up_styled_test.cpp.

#include "UI/Raster.hpp"
#include <string>

namespace OneScreen
{
namespace Screens
{
    struct LevelUpView
    {
        std::string name;
        UI::u8 level = 0;
        // HP, Attack, Defense, Sp. Atk, Sp. Def, Speed: before, and the gain (-1: not known, no pill).
        int before[6] = {}, gain[6] = {};
        bool totals = false;                // the second page
        float scale = 1.f;                  // Battle Size; it shrinks toward the picture's edge
    };
    struct LevelUpClock
    {
        float shown = 100.f, turned = 100.f, closed = -1.f;     // seconds: up, on the second page, gone (-1: not)
        bool reduced = false;
    };
    static constexpr float LevelUpOut = 0.22f;

    bool LevelUpMoving(const LevelUpView &view, const LevelUpClock &clock);
    void DrawLevelUp(UI::Canvas &canvas, const LevelUpView &view, bool honey, const LevelUpClock &clock);
    UI::Rect LevelUpBox(bool honey);
}
}
