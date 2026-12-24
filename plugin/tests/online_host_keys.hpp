#pragma once

// What OnlineBattle.cpp and OnlineTrade.cpp take from headers that only the 3DS build opens, for the tests that build either as a
// file of its own (-include).
#include <CTRPluginFramework.hpp>
#include <string>

namespace CTRPluginFramework
{
    enum Key : u32 { A = 1u << 0, B = 1u << 1, Start = 1u << 3, DPadUp = 1u << 6, DPadDown = 1u << 7, R = 1u << 8, L = 1u << 9, X = 1u << 10, Y = 1u << 11 };
}
namespace OneScreen
{
    bool FestivalPlazaDetected(u32, const std::string &);
    void OnlineFlowConfirmTeam(void);
}
