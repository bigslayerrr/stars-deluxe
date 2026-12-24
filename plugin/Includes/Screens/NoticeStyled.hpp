#pragma once

// The small notice at the top right and the place tag at the top left in Alola Edge (D) and Hau'oli Honeycomb (E).
// From the approved mockup (the design files). Pure code: tests/notice_styled_test.cpp.

#include "Screens/Notice.hpp"
#include "UI/Raster.hpp"
#include <string>

namespace OneScreen
{
namespace Screens
{
    struct NoticeView { std::string text; NoticeKind kind = NoticeKind::Done; };
    // Seconds. shown: since it came; changed: since it took another one's place where that stood (-1: it didn't);
    // leaving: since it began to go (-1: it stays); turn: the sun's own time.
    struct NoticeClock { float shown = 100.f, changed = -1.f, leaving = -1.f, turn = 0.f; bool reduced = false; };

    bool NoticeMoving(const NoticeView &view, const NoticeClock &clock);
    bool NoticeGone(const NoticeClock &clock);
    // `before`: the one it takes the place of while clock.changed runs, or null. besideMenu: left of the X menu.
    void DrawNotice(UI::Canvas &canvas, const NoticeView &view, const NoticeView *before, bool besideMenu, bool honey, const NoticeClock &clock);
    UI::Rect NoticeBox(void);

    struct PlaceView { std::string line1, line2; };     // line2 may be empty
    struct PlaceClock { float shown = 100.f, leaving = -1.f; bool reduced = false; };

    bool PlaceMoving(const PlaceClock &clock);
    bool PlaceGone(const PlaceClock &clock);
    void DrawPlace(UI::Canvas &canvas, const PlaceView &view, bool honey, const PlaceClock &clock);
    UI::Rect PlaceBox(void);
}
}
