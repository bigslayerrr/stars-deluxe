#pragma once

#include <string>

#include <3ds/types.h>

namespace CTRPluginFramework { class Screen; }

namespace OneScreen
{
    // How the bottom screen is shown on the top screen.
    enum class PanelMode : u8
    {
        Off,    // top screen untouched
        Panel,  // bottom screen at 1/2 or 2/3 size in a corner of the top screen (settings: size, corner)
        Full,   // bottom screen at full size, centered over the top screen
    };

    // The large window (Full) centred instead of at the right edge (host panel value 3).
    void PanelSetCenterLarge(bool on);
    // The flying map in Alola Edge and Honeycomb: a little smaller, at the top right, for our frame round it (host panel
    // value 4). An app that doesn't know the place keeps showing it centred.
    void PanelSetFlyingMap(bool on);
    // Poké Pelago: the large window at the right a little smaller, so it ends above Mohn's speech bubble (host panel
    // value 5). An app that doesn't know the place keeps showing it as before (2).
    void PanelSetPelago(bool on);

    // With a host, from an OSD callback on the top screen that runs before the panel's: what its panel shows this frame
    // (0 nothing, 1 corner, 2 large at the right, 3 large and centred, 4 the flying map, 5 Poké Pelago), and
    // telling the host now instead of later in the frame. For a drawing that has to come and go with it. `centred`: a
    // large page is the centred one.
    u8   PanelHostDecide(bool centred);
    void PanelHostSend(void);
    // Before it, on the top screen: the flying map's frame goes in the same frame as the game's picture turns black.
    void PanelNoteTop(const CTRPluginFramework::Screen &screen);

    // Registers the OSD callback that copies the bottom screen onto the top.
    // `displayTransfer` and `textureCopy` are the game's gx library calls
    // (Offsets::gxDisplayTransfer / gxTextureCopy) forwarded to LayerGpu.
    // Panel/full composition keeps the original GPU paths at squeeze <= 1;
    // widescreen uses the CPU (zero panel GX). textureCopy also serves the
    // one-command native rectangle copy below.
    void StartPanel(PanelMode initial, u32 displayTransfer, u32 textureCopy);

    // Copies the rect (x, y, w, h) of the bottom screen's last frame to
    // (dx, dy) on the top screen with GPU TextureCopy, for a native
    // screen to show part of the hidden bottom screen (Screens/Map.cpp). The
    // destination uses the same widescreen column squeeze as UI::Layer. Call
    // from an OSD callback on the top screen. Framebuffer lines are screen
    // columns, so each column's run must be whole 16-byte units at 8-byte
    // aligned addresses: h a multiple of 16, and y and dy multiples of 8 from
    // the end of the line (with 240-px lines: y + h and dy + h multiples of
    // 8). False, with nothing copied, if that doesn't hold or the GPU path
    // isn't available.
    // With squeeze k > 1, the caller must make the game draw the bottom
    // picture squeezed by k about the bottom column that lands on top x=200.
    // Copies 1:1 with exactly one TextureCopy.
    bool PanelCopyBottomRect(const CTRPluginFramework::Screen &top, u32 x, u32 y, u32 w, u32 h, u32 dx, u32 dy);

    PanelMode GetPanelMode(void);
    // How many times the player cycled the panel by hand (L+R, Mac F9): tells their doing from an
    // automatic panel.
    u32       PanelCycles(void);
    void      SetPanelMode(PanelMode mode);
    // An HD battle page (commands, moves, party, bag, target) covers the corner: the small
    // panel is not drawn under it. The full view (L + R twice) still is.
    void      PanelSetBattleCovered(bool covered);
    void      CyclePanelMode(void);

    // One-line summary of what the panel has seen so far (frame counts and
    // framebuffer formats), for the boot log.
    std::string PanelStatus(void);
    unsigned long PanelTopFrames(void);   // pictures the game has shown on the top screen
    // The plugin menu is opening: the game's bottom screen leaves the picture until the game
    // runs again (CTRPF draws its own pane on the bottom screen, which covered the menu while a
    // full-size bottom screen such as Pokemon Refresh was up; tester).
    void PanelPluginMenuOpening(void);

    // Frame timing for the `perf` command (off by default). Enabling starts a
    // new window; each report covers the window since the last report or
    // enable: emulated time (svcGetSystemTick), top and bottom frames seen,
    // and the mean and max time spent copying the bottom screen and drawing
    // the panel.
    void        PanelPerfSetEnabled(bool enabled);
    std::string PanelPerfReport(void);
}
