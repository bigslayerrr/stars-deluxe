#pragma once

// The battle's helper while the game's own bottom screen takes the buttons, in Alola Edge (D) and Hau'oli Honeycomb (E):
// a bar on the corner window like a tab, or a card where there is no window yet. From the approved mockup
// (the design files, section 6). Pure code: tests/game_helper_styled_test.cpp.

#include "UI/Raster.hpp"
#include <string>

namespace OneScreen
{
namespace Screens
{
    enum class GameHelper : UI::u8
    {
        Screen,     // a game screen: the bar with every key
        Question,   // the game's question, its words in the message flag: the bar with up / down and A
        Asks,       // a question without its words: a card
        Caught,     // after a catch, before the game's question: a card
    };
    struct GameHelperClock { float shown = 100.f; bool reduced = false; };

    bool GameHelperMoving(const GameHelperClock &clock);
    // `panelKey`: the panel_key setting as text ("L+R"). `scale`: Battle Size, for the cards (the window under the bar keeps its size).
    void DrawGameHelper(UI::Canvas &canvas, GameHelper what, const std::string &panelKey, bool honey, float scale, const GameHelperClock &clock);
    UI::Rect GameHelperBox(GameHelper what);
}
}
