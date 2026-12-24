#pragma once

// The battle Bag, "use it on which?" and the battle Pokemon list in Alola Edge (D) and Hau'oli Honeycomb (E),
// one panel on the picture's right side, the battle in view beside it. From the approved
// mockups (the design files). It draws what BattleMenu holds: pages, cursors, notes and goals stay
// BattleMenu.cpp's. ui_style current keeps its own docks. Pure code: tests/battle_panel_styled_test.cpp builds it.

#include <string>

#include "Screens/BattleMenu.hpp"

namespace OneScreen
{
namespace Screens
{
    struct BattlePanelView
    {
        enum Kind : u8 { Bag, Pick, Party };
        Kind kind = Bag;
        bool honey = false;
        float scale = 1.f;              // [battle] battle_size: toward the picture's right edge and the panel's top, where the foe's plates are
        const BattleSnapshot *snap = nullptr;
        int cursor = 0, top = 0;        // an item (Bag) or a Pokemon; the first shown item
        int wantPocket = -1;            // being opened (-1: none)
        u16 lastItem = 0;               // Bag: the item used last in this battle, 0 none
        int popup = -1;                 // Party: the Switch / Summary / Cancel entry chosen (-1: not open)
        bool summary = false;           // Party: the Summary of the one under the cursor, in the list's place
        bool forced = false;            // Party: one has to be sent out
        bool busy = false;              // a choice is on its way
        std::string note, busyText;
    };

    // Seconds since things happened (100: long ago).
    struct BattlePanelClock
    {
        float shown = 100.f, cursor = 100.f;
        int from = -1;                  // the cursor came from here
        float pocket = 100.f;           // another pocket's list (or the Summary, or the list again) came up,
        int dir = 1;                    // from the right (1) or the left (-1)
        float pick = 100.f;             // the Bag asked "on which?", or went back to the list
        float popup = 100.f;
        bool still = false, reduced = false;
    };

    void DrawBattlePanel(UI::Canvas &canvas, const BattlePanelView &view, const BattlePanelClock &clock);
    bool BattlePanelMoving(const BattlePanelClock &clock);

    // What a tap at (x, y), in layer px, is on. (The button hints answer through Theme's prompt hits.)
    struct BattlePanelTap { enum Kind : u8 { None, Row, Pocket, Option } kind = None; int index = 0; };
    float BattlePanelPitch(float scale);     // the Bag's rows, layer px
    BattlePanelTap BattlePanelHitTest(const BattlePanelView &view, s32 x, s32 y);
    // The panel and its popup, for the layer.
    UI::Rect BattlePanelBox(float scale);

    // The HP plates while the panel is up: the foe's step aside to its left. 0 away, 1 aside: `since` seconds
    // after it opened or closed, when they were at `from`.
    float BattlePanelSlide(bool open, float since, float from, bool still);
    // Their size then (smaller where the picture is narrower than 16:9), and how far, in their own px.
    float BattlePanelPlateSize(void);
    float BattlePanelShift(bool honey, float scale, float size);
}
}
