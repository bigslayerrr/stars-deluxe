#pragma once

// Draws the redesigned X menu > Options and Stars menu (Select) from the model in
// SettingsMenu.hpp, in style D or E (StyleD.hpp MenuKit), on the 400 x 240 one-screen canvas. Layout
// and strings follow the owner-approved mockups (the design files): header, L / R
// category tabs, the list on the left, the help card on the right (inside the 60/1860 safe area),
// controller chips along the bottom and the touch hint at the bottom right.

#include "SettingsMenu.hpp"
#include "UI/StyleD.hpp"
#include <string>
#include <vector>

namespace OneScreen
{
namespace SettingsMenu
{
    struct View
    {
        UI::MenuKit::Look look = UI::MenuKit::Look::D;
        State st;
        std::vector<Item> items;        // the current tab's list (Items())
        int values[RowCount];           // each row's value (Get; the game's rows from its screen, -1 unknown)
        int language = 0;               // the Language tab's current choice (LanguageIndex)
        std::string saveCombo;          // Quick tab: "R + Y"; empty: none set
        std::string pcCombo, photoCombo;
        bool confirm = false;           // Options: the game's "make these changes?" is up
        int confirmChoice = 0;          // 0 Yes, 1 No
        // style D only: Menu Motion (0 Full, 1 Reduced, 2 Off) and two clocks in
        // seconds, since the menu opened and since the cursor (or tab) last moved. The defaults draw
        // the settled menu.
        uint8_t motion = 0;
        float openS = 10.f, cursorS = 10.f;
        View() { for (int &v : values) v = -1; }
    };

    // The list's geometry in mockup pixels (the view scales them): Geometry() matches the drawing.
    // D (Edge Bloom) and E lay the list out differently.
    Geometry ListGeometry(UI::MenuKit::Look look);
    // From row to row in layer px, for a finger's drag (ListDrag.hpp).
    inline float DragPitch(UI::MenuKit::Look look) { return (float)ListGeometry(look).rowH * 240.f / 1080.f; }

    // True while an entrance or the cursor bloom is still moving (the caller redraws each frame).
    bool Animating(const View &v);

    void Draw(UI::Canvas &canvas, const View &v);

    // Taps (400 x 240 canvas): which tab, list entry, value arrow, Quick tile or language was hit.
    // While the question is up (View::confirm) only its answers: Answer, 0 Yes / 1 No.
    struct Hit
    {
        enum Kind : uint8_t { None, Tab, Entry, ValueLeft, ValueRight, Tile, Language, Answer } kind = None;
        int index = -1;
    };
    Hit HitTest(const View &v, int x, int y);

    // Strings (TR keys settings.*; the game's rows and our older rows reuse options.row.*).
    std::string RowLabel(Row row);
    std::string RowHelp(Row row);
    std::string ValueText(Row row, int value);   // -1: "Custom"
    std::string TabText(Tab tab);
}
}
