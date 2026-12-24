#pragma once

// What the rest of the plugin gives a screen for its taps, for the tests that build it whole: a finger, the panel, the buttons it
// presses. Included before it.

#include <CTRPluginFramework.hpp>
#include <vector>

#include "Buttons.hpp"
#include "Cursor.hpp"
#include "Panel.hpp"

namespace OneScreen
{
    inline PanelMode s_panel = PanelMode::Off;
    inline bool s_finger = false;
    inline float s_fingerX = 0.f, s_fingerY = 0.f;     // the layers' 400 x 240 space
    inline u32 s_hiddenBy = 0;
    inline std::vector<u32> s_pressed;
    PanelMode GetPanelMode(void) { return s_panel; }
    bool CaptureRealTouch(u32 &, u32 &) { return s_finger; }
    void TouchToLayer(u32, u32, float &x, float &y) { x = s_fingerX; y = s_fingerY; }
    void CursorHideTouch(u32 owner, bool hide) { s_hiddenBy = hide ? s_hiddenBy | owner : s_hiddenBy & ~owner; }
    void ButtonsPress(u32 keys, u32) { s_pressed.push_back(keys); }
}
