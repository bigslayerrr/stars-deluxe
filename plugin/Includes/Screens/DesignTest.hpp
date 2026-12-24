#pragma once
#include <string>
#include <CTRPluginFramework.hpp>

namespace OneScreen
{
    // `design test on|off`: a still of Style D parts (header, dock, plates, chips, text styles)
    // drawn with UI/Design, to check the host's OpAsset / OpText2 / OpWide against the mockups.
    bool DesignTestCommand(const std::string &line, std::string &out);
    bool DesignTestOnScreen(const CTRPluginFramework::Screen &screen);
}
