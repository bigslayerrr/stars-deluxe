#pragma once
// "(L+R shows it)" by tap: a line of ours that names L+R does what L+R does when it is tapped. No screen has to
// do anything for it: the lines are found where all drawn text passes through (UI/Record.hpp, PanelLine).
#include <string>
#include <vector>

namespace OneScreen
{
    // Every frame. `allowed`: L+R would open the bottom screen now (not the game's own L / R, no quick save).
    void PanelHintUpdate(bool allowed, std::vector<std::string> &log);
    bool PanelHintTakesTaps(void);
}
