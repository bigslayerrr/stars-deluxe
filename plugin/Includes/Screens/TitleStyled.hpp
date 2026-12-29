#pragma once
// The title menu in Alola Edge and Hau'oli Honeycomb: the save's card, the two entries, the button
// hints, from the approved mockup (the design files). The sky and the logo behind are the app's.
// TitleScreen.cpp reads the game's menu and keeps the keys; this only draws. Pure code: tests/title_styled_test.cpp
// builds it.
#include <string>

#include "UI/Raster.hpp"

namespace OneScreen
{
namespace Screens
{
    struct TitleView
    {
        std::string proceed, player, place;         // "Continue"; no player: no card
        std::string dexLabel, dex, timeLabel, time; // no dex: only the play time
        std::string entries[2];                     // Mystery Gift, Live Competition; empty: left out
        int cursor = 0;                             // 0 the card, 1 and 2 the entries
    };
    // Seconds since things happened (100: long ago).
    struct TitleClock
    {
        float shown = 100.f, moved = 100.f;
        int from = -1;                              // the cursor came from here
        bool reduced = false, still = false;        // Menu Motion Reduced; Off
    };

    // The layout's own stand-in text (digits only, full width or not): the game hasn't filled in its menu. It never does
    // for its question whether the save is deleted (Up + B + X on the title), which stands over the empty layout.
    bool TitleStandIn(const std::string &text);
    void DrawTitleMenu(UI::Canvas &canvas, const TitleView &v, bool honey, const TitleClock &c);
    bool TitleMenuMoving(const TitleClock &c);
    // What is drawn as chosen: the game's cursor's place; -1 (nothing) if that isn't drawn. Never another one: A is the
    // game's, and it takes what its own cursor stands on.
    int TitleChosen(const TitleView &v);
    // The card or entry at a layer px, 4 design px around each included; -1: none.
    int TitleHit(const TitleView &v, bool honey, float x, float y);
    // The layer: the same at every picture width, away from the version number and the fine print.
    UI::Rect TitleMenuBox(void);
}
}
