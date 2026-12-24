#pragma once

// The Link Cable's question in Alola Edge and Hau'oli Honeycomb, in the window of the game's own messages.
// Pure code: tests/cable_question_test.cpp. LinkCable.cpp shows it and takes its taps.

#include <string>
#include <vector>

#include "Screens/CardKit.hpp"
#include "UI/Raster.hpp"
// Also the game's own messages, questions and lists (mockup: the design files, "The game's own messages"): OnlineFlow.cpp
// shows them and takes their taps. Both: tests/game_message_styled_test.cpp.
#include "Screens/OnlineBattleStyled.hpp"

namespace OneScreen
{
namespace Screens
{
    // clock.window / chosen: since these words, and the cursor among the answers. `plates`: gets the answers as tap areas, in order.
    void DrawGameMessageStyled(UI::Canvas &canvas, const OnlineNativeCardView &view, bool honey, const LinkClock &clock, std::vector<UI::Rect> *plates);

    struct CableQuestion { std::string text, answers[2]; int cursor = 0; };
    void DrawCableQuestionStyled(UI::Canvas &canvas, const CableQuestion &view, bool honey, const LinkClock &clock, std::vector<UI::Rect> *plates);
}
}
