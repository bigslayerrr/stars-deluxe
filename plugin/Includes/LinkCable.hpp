#pragma once

#include <string>

#include "UI/GameAssets.hpp"

namespace CTRPluginFramework { class Screen; }

namespace OneScreen
{
    // Stars Deluxe (owner, 11 Dec): the Link Cable. One item, bought once in the Poké Mart and
    // never used up, that evolves every Pokémon that evolves by trading, without a trade partner
    // or a held item. It lives in an unused item slot (120, "???"); the plugin gives that slot its
    // data, name, description, pocket and icon in memory. No game file is changed or shipped.
    constexpr unsigned LinkCableItem = 120;

    // Installs the hooks (item data, text, evolution check, "use up", the use step). Startup.
    bool StartLinkCable(std::string &report);
    // Plugin thread, once per frame: the Bag pocket, the Poké Mart lists, the Clamperl choice.
    std::string LinkCableFrame(unsigned sceneManager);
    // The "What will Clamperl become?" card is up and has the keys (plugin thread).
    bool LinkCableAsking(void);
    bool LinkCableTakesTaps(void);     // its answers take taps (phones, Mac), only in the new looks
    // The player went back from the question to the Bag since the last call: nothing was used, nothing to say about it.
    bool LinkCableBackedOut(void);
    // OSD callback: the Clamperl choice card.
    bool LinkCableOnScreen(const CTRPluginFramework::Screen &screen);
    std::string LinkCableStatus(void);
    std::string LinkCableGive(void);   // test only

    // For the plugin's own screens (HD Bag, Party, Battle), which read names, descriptions and
    // icons themselves rather than through the game's text lookup.
    std::string LinkCableName(void);
    std::string LinkCableDescription(void);
    const UI::Image &LinkCableImage(void);
}
