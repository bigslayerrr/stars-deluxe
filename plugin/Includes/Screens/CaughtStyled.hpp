#pragma once

// The Caught! card in Alola Edge (D) and Hau'oli Honeycomb (E): while the game asks for a nickname, the caught
// Pokemon's plate stands where it stood in battle, with a gold tag under it. From the approved mockup (the design files,
// section 4). Pure code: tests/caught_styled_test.cpp.

#include "UI/Raster.hpp"
#include <string>

namespace OneScreen
{
namespace Screens
{
    struct CaughtView
    {
        std::string name;
        UI::u8 level = 0, gender = 2;       // 0 male, 1 female, 2 none
        UI::u16 hp = 0, maxHp = 0, icon = 0;
        UI::u8 types[2] = { 0xFF, 0xFF };   // Honeycomb's pills
        UI::u32 status = 0;                 // as the game numbers it, 0 none
        UI::u8 pokerus = 0;
        bool shiny = false, hiddenAbility = false, before = false;      // before: this species was caught before
        float scale = 1.f;                  // Battle Size
    };
    struct CaughtClock { float shown = 100.f, closed = -1.f; bool reduced = false; };
    static constexpr float CaughtOut = 0.25f;

    bool CaughtMoving(const CaughtClock &clock);
    void DrawCaught(UI::Canvas &canvas, const CaughtView &view, bool honey, const CaughtClock &clock);
    UI::Rect CaughtBox(void);
}
}
