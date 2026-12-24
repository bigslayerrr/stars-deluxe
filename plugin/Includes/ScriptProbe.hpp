#pragma once

#include <string>

namespace OneScreen
{
    // Debug research probe for the cut-scene skip (ScriptProbe.cpp): "scriptprobe on|off|clear|
    // natives", or no argument for the wait callbacks seen. Nothing is hooked until "on".
    std::string ScriptProbeCommand(const std::string &args);
}
