#pragma once

namespace CTRPluginFramework { class Screen; }

namespace OneScreen
{
    // Stars Deluxe: the cut-scene skip UI (CutsceneSkip.hpp), in the "Alola Edge" (D, default) or
    // "Hau'oli Honeycomb" (E) style ("skip tune style d|e"). Top right of the top screen: a plate
    // with "CUTSCENE / Hold to skip" and the Y badge, whose gold ring fills over the 0.6 s hold; it
    // tucks to the badge after 3.5 s. While a span is skipped, a cover in two 400x120 halves (each
    // under the host's 360x200 modal-scrim size) wipes in (D: slanted striped bands; E: hex cells),
    // with a centre card ("Skipping ahead", lines and scenes, B Stop skipping). It wipes out when the
    // skip ends, wipes back when B stops it, and fades on a choice or a stall lift; never a hard cut.
    // Then a toast: "Skipped" with the time saved, "Skip stopped", or "Skip paused" for a choice.
    // Scenes that can't be skipped show nothing. Reduced motion uses fades only. Only while the host
    // draws (HD); nothing with the plugin framework's pixel OSD.
    bool SkipHintOnScreen(const CTRPluginFramework::Screen &screen);   // OSD callback

    // Plugin thread, every frame: the cover's "Stop skipping" was tapped.
    bool SkipStopTapped(void);

    // Set by CutsceneSkip.cpp (plugin thread): the cover should be up now.
    bool CutsceneSkipCoverWanted(void);
}
