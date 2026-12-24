#pragma once

// Taking the Trainer Passport's photo (scene TrainerPhoto) in Alola Edge and Hau'oli Honeycomb (layout:
// the design files): the strip beside the game's picture of the player, the question whether to
// save, and the note that it is saved. Pure code: tests/ build it. PortraitPhoto.cpp reads the game's screen.

#include <string>
#include <vector>

#include "UI/Raster.hpp"
#include "UI/Theme.hpp"

namespace OneScreen
{
namespace Screens
{
    // Pose: turning and zooming. Aim: moving about in the photo's frame.
    enum class PhotoStep { None, Pose, Aim, Ask, Saved };

    struct PhotoView
    {
        PhotoStep step = PhotoStep::None;
        std::string text;               // the big button's, the question or the note: the game's words
        std::string yes, no;
        int cursor = -1;                // the game's: 0 yes, 1 no
        bool operator==(const PhotoView &o) const { return step == o.step && text == o.text && yes == o.yes && no == o.no && cursor == o.cursor; }
    };

    // The game's own lines for this screen (message file 34, from line 0).
    static constexpr size_t PhotoLines = 8;
    // What the screen shows, by those lines and never by the words themselves. `answers` and `cursor`: its Yes / No list.
    PhotoView PhotoViewOf(const std::vector<std::string> &shown, const std::vector<std::string> &lines, const std::vector<std::string> &answers, int cursor);

    // One visit to the scene: holds the view through the frames between two steps, and says when the corner window has to
    // come back because the step can't be read.
    class PhotoVisit
    {
    public:
        static constexpr int Hold = 20, GiveUp = 120;       // frames
        void Begin(void) { *this = PhotoVisit(); }
        // Every frame in the scene.
        void Frame(const PhotoView &read);
        const PhotoView &View(void) const { return m_view; }
        bool NeedsWindow(void) const { return m_missing >= GiveUp; }
        bool EverRead(void) const { return m_read; }
    private:
        PhotoView m_view;
        int m_missing = 0;
        bool m_read = false;
    };

    // Seconds since this view came, and since the big button's step changed; 99: long ago.
    struct PhotoClock { float shown = 99.f, stepped = 99.f; };
    bool PhotoMoving(const PhotoClock &clock);

    // Room for the strip beside the photo's frame; without it the corner window stays.
    bool PhotoStripFits(void);
    UI::Rect PhotoBox(void);
    // `was`: what the view took the place of; it fades out.
    void DrawPhoto(UI::Canvas &canvas, const PhotoView &view, const PhotoView &was, bool honey, const PhotoClock &clock = PhotoClock());
    // What a tap on the picture does: A or B on their buttons, an answer (0 yes, 1 no) in `answer`, or nothing.
    struct PhotoTap { bool button = false; UI::Theme::Button key = UI::Theme::Button::A; int answer = -1; };
    PhotoTap PhotoTapAt(const PhotoView &view, float x, float y);
}
}
