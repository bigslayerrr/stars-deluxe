#pragma once

// The Festival Plaza in Alola Edge and Hau'oli Honeycomb (mockup: the design files): whether
// one of the looks is on, and its clock. Pure code: tests/plaza_styled_test.cpp.

#include <string>
#include <vector>

// Its panel and its "leave?" question: OnlinePlaza.cpp reads the Plaza and shows the panel, FestivalPlaza.cpp has its keys
// and taps, OnlineFlow.cpp the question.
#include "Screens/OnlinePlaza.hpp"

namespace OneScreen
{
namespace Screens
{
    // One of the two looks is on, and the host draws their slices.
    bool PlazaIsStyled(void);
    bool PlazaIsHoney(void);
    // Changes with the look, the font and the picture's shape.
    UI::u32 PlazaLookKey(void);

    // Seconds since it came up. still: Menu Motion Off. (Going is the host's: it fades a layer out itself.)
    struct PlazaClock { float shown = 99.f; bool reduced = false, still = false; };
    PlazaClock PlazaClockAt(UI::u32 now, UI::u32 shownAt);     // milliseconds, and the settings' motion

    // Also takes its taps (Theme's prompt hits) on a canvas that isn't recording. view.held: no keys, hints or taps.
    void DrawPlazaStyled(UI::Canvas &canvas, const PlazaView &view, bool honey, const PlazaClock &clock);
    // The same under a card of the online pages (OnlineCallsStyled.hpp), which dims it: no title, flowers, hints or taps.
    void DrawPlazaBehind(UI::Canvas &canvas, const PlazaView &view, bool honey);
    bool PlazaMoving(const PlazaView &view, const PlazaClock &clock);

    struct PlazaQuitView
    {
        std::string text, answers[2];       // the game's question; Leave, Stay
        int cursor = 1;
    };
    struct PlazaQuitClock
    {
        PlazaClock window;
        float moved = 99.f;                 // since the cursor went from `from`
        int from = -1;
    };
    // `plates`: where the two answers are, for taps (may be null).
    void DrawPlazaQuit(UI::Canvas &canvas, const PlazaQuitView &view, bool honey, const PlazaQuitClock &clock, std::vector<UI::Rect> *plates);
    bool PlazaQuitMoving(const PlazaQuitClock &clock);
}
}
