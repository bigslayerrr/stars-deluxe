#pragma once

#include <string>

#include <CTRPluginFramework.hpp>

#include "InputCapture.hpp"

namespace OneScreen
{
    // A cursor on the top screen that stands in for the touch screen. Its
    // position is kept in bottom-screen coordinates (0-319, 0-239); while it is
    // "touching", the game's touch reader returns that point.

    // Hooks the game's touch sample reader at `touchReadAddress`. Returns false
    // (and leaves the game untouched) if the hook can't be applied.
    bool StartCursor(u32 touchReadAddress, std::string &report);

    // Per-frame input from the plugin thread: C-stick moves, ZL touches.
    void CursorUpdate(void);

    // Test controls (from the command file).
    void CursorMoveTo(u32 x, u32 y);
    void CursorSetTouching(bool touching);
    void CursorTap(u32 frames);             // the plugin's own press on a button of the game's: also while a screen hides the touch
    void CursorTapAsFinger(u32 frames);     // like a player's finger there ("tap N")
    // A finger drag on the touch screen from (x0,y0) to (x1,y1): pressed, held briefly, moved
    // over `frames` game frames, held, released. The cursor follows it.
    void CursorDrag(u32 x0, u32 y0, u32 x1, u32 y1, u32 frames);
    bool CursorDragging(void);

    // The cursor's position in bottom-screen coordinates; true while it is
    // touching. The panel draws it.
    bool CursorGet(u32 &x, u32 &y);

    // The game's latest touch read before capture masking (real or injected
    // touch); false if not touching. See InputCaptureBegin.
    bool CaptureRealTouch(u32 &x, u32 &y);
    void CursorTestFinger(u32 x, u32 y, u32 ms);    // test command "finger"

    // While true the game reads no touch (a screen hit-tests the taps itself; CaptureRealTouch
    // still sees them). A touch held when it ends stays hidden until lifted.
    // `owner`: a bit per screen (1 field choices, 2 battle menu, 4 field message box, 8 X menu, 16 field Party, 32 field Bag, 64 HD sub-screens: Ride Pager..., 128 move learning, 256 / 2048 title screen, 512 Pokedex, 1024 PC boxes, 4096 Rotom's boxes).
    void CursorHideTouch(u32 owner, bool hide);
    // main.cpp's scene check, each time it reads the scene; `newScene`: it has changed. The owners that hold the touch as the
    // scene changes are noted, but those few that don't belong to a scene (Cursor.cpp, HideStays); at the next check, a frame
    // later, those of them that haven't asked for it again since (CursorHideTouch(owner, true)) are let go. A screen of ours that
    // is still up never lets go, not even for a moment; one that went with its scene and didn't give the touch back can't keep
    // it from the game longer than a frame. A touch held then stays hidden until lifted.
    void CursorTouchSceneCheck(bool newScene);
    // A place on the game's touch screen that is ours (a button drawn over it): a touch that begins there never reaches the game,
    // until it is lifted. w 0: none. CaptureRealTouch still sees it.
    void CursorKeepOut(u32 x, u32 y, u32 w, u32 h);

    // While set, the game sees only touches that begin inside `area` (null: all), and the hand stays in it. For the map's
    // panel, which leaves a window onto the bottom screen. `area` must stay valid.
    void CursorLimitTouch(const TouchArea *area);

    // A touch (bottom-screen coordinates, the touch screen spanning the picture: host flag 8)
    // in the HD layers' 400 x 240 drawing space: 320 across is the picture's 400, and in
    // widescreen the layers are drawn squeezed about x 200 (WidescreenSqueeze), so the x is
    // spread back out.
    void TouchToLayer(u32 tx, u32 ty, float &x, float &y);

    // Touch from the action layer (Actions.hpp): while `touching`, the game
    // reads (x, y). Applied after capture, so it works while touch is captured.
    void CursorActionTouch(bool touching, u32 x, u32 y);

    // One line for the log: cursor position, touch state, and what the game's
    // touch reader last returned.
    std::string CursorStatus(void);
}
