#pragma once

// The Stars menu (Select) as an HD screen, styles D / E (SettingsMenuView). Built
// only with SD_SETTINGS_MENU=1 (Makefile; default 0 keeps the CTRPF menu as it is). With it, Select
// opens this screen instead of the CTRPF menu (main.cpp OnMenuOpening returns false): input is
// captured while it shows (InputCaptureBegin, as the Clamperl choice in LinkCable.cpp), the game
// keeps running behind the darkened field, B or Select closes it.

#include <string>
#include <CTRPluginFramework.hpp>
#include "SettingsMenu.hpp"

namespace OneScreen
{
    // bySelect: the Select press that opened it is still held; it doesn't close the menu again.
    void StarsMenuOpen(bool bySelect = false);
    bool StarsMenuShowing(void);
    // Once a frame from the main loop: input, then what changed for the log (empty: nothing).
    std::string StarsMenuFrame(void);
    // OSD callback (Panel.cpp, with the other overlays): draws it on the top screen.
    bool StarsMenuOnScreen(const CTRPluginFramework::Screen &screen);
}
