#pragma once

// Battle Video in Alola Edge and Hau'oli Honeycomb (mockup: the design files). Pure code:
// tests/video_styled_test.cpp. BattleVideo.cpp reads the game's screen and presses its button.

#include "Screens/BattleVideo.hpp"

namespace OneScreen
{
namespace Screens
{
    struct VideoView
    {
        VideoState state = VideoState::Unknown;
        const std::string *title = nullptr;                 // the game's title and explanation. No lines: the slim bar under
        const std::vector<std::string> *lines = nullptr;    // the game's own page
        bool opening = false;                               // A was pressed: the recorder is on its way
        bool wasOpening = false;                            // the same just before the recorder turned out empty
    };
    // Seconds. shown: since it came; opened: since A; changed: since Empty took Intro's place; wait: the three dots' own
    // time. still: Menu Motion Off. (Going is the host's: it fades a layer out itself.)
    struct VideoClock { float shown = 99.f, opened = 99.f, changed = 99.f, wait = 0.f; bool reduced = false, still = false; };

    inline bool VideoIsPage(const VideoView &v)
    {
        return (v.state == VideoState::Intro || v.state == VideoState::Empty) && v.lines != nullptr && !v.lines->empty();
    }
    bool VideoMoving(const VideoView &view, const VideoClock &clock);
    // Which of the dots is gold: all that changes while it waits in Reduced.
    int VideoDot(const VideoClock &clock);
    void DrawVideo(UI::Canvas &canvas, const VideoView &view, bool honey, const VideoClock &clock);
    UI::Rect VideoBox(const VideoView &view);
    // Whether (x, y) of the layer is on the gold bar.
    bool VideoOnBar(float x, float y, const VideoView &view, bool honey);
}
}
