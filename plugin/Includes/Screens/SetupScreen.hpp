#pragma once
// The first-time setup in the game: the pad, the touch, the settings and the layers for
// Screens/FirstSetup.hpp (pages) and Screens/SetupStyled.hpp (drawing).
// When it comes up: Screens/SetupStart.hpp. main.cpp remembers that it was there ([display] setup_shown). Needs SD_SETTINGS_MENU=1 (its setters save the
// settings) and an app that draws the lists.
#include <string>

#include <CTRPluginFramework.hpp>

namespace OneScreen
{
    // Comes up on its first page. `shapes`: with the page for the picture's shape (Android with a screen wider than 16:9).
    // False: it can't be shown here, or it is up already.
    bool SetupScreenOpen(bool shapes);
    // Opens it when its moment has come (Screens/SetupStart.hpp). Once a frame, before SetupScreenFrame. `marked`: the
    // settings file has the mark. `title`: TitleScreenWaits(). A line for the log.
    std::string SetupStartFrame(const std::string &scene, bool marked, bool title);
    // It takes all input: from its opening until it has gone and every button is up again.
    bool SetupScreenUp(void);
    // The sky is up over the game: the game's text box isn't drawn (it would stand in the sky).
    bool SetupScreenHidesGame(void);
    // True once after it has gone by Play or by Skip. Not when the app went away under it: nothing was answered then.
    bool SetupScreenDone(void);
    // Once a frame from the main loop, after ButtonsUpdate: input, clocks. A line for the log (empty: nothing).
    std::string SetupScreenFrame(void);
    // OSD callback (Panel.cpp, after TitleScreenOnScreen).
    bool SetupScreenOnScreen(const CTRPluginFramework::Screen &screen);
}
