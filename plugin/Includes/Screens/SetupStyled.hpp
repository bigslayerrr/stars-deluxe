#pragma once
// The first-time setup in Alola Edge, Hau'oli Honeycomb and Classic, from the approved mockup
// (the design files): six short pages, one question each. This only draws, and says what
// lies under a finger. Screens/FirstSetup.hpp holds the pages and the settings. Pure code: tests/setup_styled_test.cpp
// builds it.
#include <string>

#include "UI/Raster.hpp"

namespace OneScreen
{
namespace Screens
{
    enum class SetupPage : UI::u8 { Hello, Look, Font, Size, Shape, Done, Count };
    // The options, in the order they stand on their page.
    enum SetupLook { SetupEdge, SetupHoney, SetupClassic };

    struct SetupView
    {
        SetupPage page = SetupPage::Hello, before = SetupPage::Hello;   // before: the page the turn came from
        bool back = false;                  // the turn went back
        bool shapes = false;                // there is a page for the picture's shape
        int at[(int)SetupPage::Count] = {}; // the option under the cursor on each page. Look, font: what is drawn, too
        int from = -1;                      // the cursor came from this option (-1: it didn't move)
        int lookBefore = SetupEdge;         // the look that was drawn before
        bool gameFont = true;               // the game's own font is loaded
        std::string follows;                // the language "Follow the game" gives, in its own name; empty: not known
    };
    // Seconds since things happened (100: long ago).
    struct SetupClock
    {
        float turned = 100.f, moved = 100.f, restyled = 100.f;
        float font = 100.f;                 // since the game's font came
        float leaving = -1.f;               // since Skip or Play; negative: still up
        bool reduced = false, still = false;    // Menu Motion Reduced; Off
    };
    constexpr float SetupLeaveTime = 0.25f, SetupLookTime = 0.25f;

    // `veil`: how strongly the night's colour lies over it (SetupVeil). `page` false: only that.
    void DrawSetup(UI::Canvas &canvas, const SetupView &v, const SetupClock &c, float veil = 0.f, bool page = true);
    bool SetupOnSky(const SetupView &v, const SetupClock &c);   // the app's sky shows behind the page
    bool SetupMoving(const SetupView &v, const SetupClock &c);
    int SetupOptions(SetupPage page);       // how many options a page has

    struct SetupHit { enum Kind : UI::u8 { None, Option, Back, Next, Skip } kind = None; int option = -1; };
    // What takes a tap at a layer px: everything 8 design px beyond its drawing.
    SetupHit SetupHitAt(const SetupView &v, float x, float y);
    // The layer. The lists run on over the picture's sides; at 360 px and more the apps would darken the sky behind it.
    UI::Rect SetupBox(void);
}
}
