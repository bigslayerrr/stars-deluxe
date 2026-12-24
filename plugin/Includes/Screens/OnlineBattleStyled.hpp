#pragma once

// The link battle's pages in Alola Edge and Hau'oli Honeycomb (mockup: the design files): the rules, the
// team, ready, play again. Pure code: tests/online_battle_styled_test.cpp. OnlineBattle.cpp reads the game, shows them and takes
// their taps (Theme's prompt hits; START on the team page is Confirm).

#include "Screens/CardKit.hpp"
#include "Screens/OnlineBattle.hpp"

namespace OneScreen
{
namespace Screens
{
    // `info`: Y shows the rules' details.
    void DrawRulesStyled(UI::Canvas &canvas, const OnlineRulesView &view, bool info, bool honey, const LinkClock &clock);
    void DrawTeamStyled(UI::Canvas &canvas, const OnlineTeamView &view, bool honey, const LinkClock &clock);
    void DrawReadyStyled(UI::Canvas &canvas, const OnlineReadyView &view, bool honey, const LinkClock &clock);
    void DrawAgainStyled(UI::Canvas &canvas, const OnlineAgainView &view, bool honey, const LinkClock &clock);
}
}
