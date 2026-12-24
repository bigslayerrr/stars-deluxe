#pragma once

// The invitation, the waits, the endings and the problems of online play in Alola Edge and Hau'oli Honeycomb
// (mockup: the design files). Pure code: tests/online_calls_styled_test.cpp. OnlinePlaza.cpp reads the game, shows them and
// takes their taps (Theme's prompt hits).

#include "Screens/OnlinePlaza.hpp"
#include "Screens/PlazaStyled.hpp"

namespace OneScreen
{
namespace Screens
{
    struct CallClock
    {
        PlazaClock page;        // since something of ours came up: the title, the dimming
        PlazaClock card;        // since this card did
    };
    // `behind`: the Plaza, dimmed under it; null: over the game (an ending) or on a page of its own.
    void DrawInviteStyled(UI::Canvas &canvas, const InviteView &view, const PlazaView *behind, bool honey, const CallClock &clock);
    void DrawWaitStyled(UI::Canvas &canvas, const WaitView &view, const PlazaView *behind, bool honey, const CallClock &clock);
    void DrawErrorStyled(UI::Canvas &canvas, const ErrorView &view, const PlazaView *behind, bool honey, const CallClock &clock);
    bool CallMoving(const CallClock &clock);
}
}
