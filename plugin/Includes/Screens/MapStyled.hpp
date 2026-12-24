#pragma once
// The walking map in Alola Edge and Hau'oli Honeycomb: the panel over the game's own live map, with
// the place, the island and the compass, from the approved mockup (the design files). The map in its
// window is not ours: the app shows the game's bottom screen there, large and centred (host panel value 3). Map.cpp
// shows the two together, reads the field and keeps the keys. Pure code: tests/map_styled_test.cpp builds it.
#include "InputCapture.hpp"
#include "Screens/MapView.hpp"
#include "UI/Raster.hpp"

namespace OneScreen
{
namespace Screens
{
    // The panel's see-through window on the 1080p picture: x, y, width, height. Nothing is drawn over it.
    static constexpr float MapOpening[4] = { 512.f, 412.f, 896.f, 450.f };
    // The same window on the game's bottom screen, which the app draws at (384, 40), 3.6 times as large.
    static constexpr TouchArea MapTouch = { 36, 104, 248, 124 };

    void DrawMapStyled(UI::Canvas &canvas, const MapView &v, bool honey);
    // The "B (key) Close" hint: 46 high at y 340 with its middle on the picture's (x 960 at every width), between the island
    // row (ends by y 322) and the window (from y 412). It is also the tap that closes the map (MapCloseTap, Map.cpp).
    static constexpr float MapHintY = 340.f, MapHintMid = 960.f, MapHintH = 46.f;
    float MapHintWidth(const char *key);
    // The flying map (Charizard, and a tap on the walking map): our frame round the game's own, which the app shows at the
    // top right (host panel value 4), 1008 x 756 at (868, 44), 44 px from the picture's right edge at every width.
    static constexpr float FlyingMap[4] = { 868.f, 44.f, 1008.f, 756.f };
    void DrawFlyingMapStyled(UI::Canvas &canvas, bool honey);
    UI::Rect FlyingMapStyledBox(void);
    // Whether the two are drawn alike: a step or a small turn isn't a change.
    bool MapDrawnSame(const MapView &a, const MapView &b);
    // The compass arrow's picture for a facing (0 south, 90 east): 0 north, 6 east, 12 south, 18 west.
    int MapNeedle(int yaw);
    // The layer: the same at every picture width.
    UI::Rect MapStyledBox(void);
}
}
