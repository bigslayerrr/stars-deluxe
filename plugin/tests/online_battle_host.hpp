#pragma once

// What the rest of the plugin gives Screens/OnlineBattle.cpp for its taps, for the tests that build it whole: a finger, the
// panel, the buttons it presses (tap_host.hpp). Included before it.

#include <CTRPluginFramework.hpp>
#include <vector>

#include "tap_host.hpp"
#include "online_host_keys.hpp"

namespace OneScreen
{
    // Declared for the 3DS only (Screens/OnlinePlaza.hpp, OnlineFlow.hpp).
    inline bool s_plazaUp = false;
    inline int s_confirmTaps = 0;
    bool OnlinePlazaShown(void) { return s_plazaUp; }
    void OnlineFlowConfirmTeam(void) { s_confirmTaps++; }
    inline bool s_flowUp = false;
    inline std::vector<int> s_tradeAnswers;
    bool OnlineFlowShown(void) { return s_flowUp; }
    void OnlineFlowTradeAnswer(int answer) { s_tradeAnswers.push_back(answer); }
}
