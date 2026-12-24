#pragma once
// The game's text box in Alola Edge and Hau'oli Honeycomb. Dialogue.cpp says what is in it.
#include <string>
#include <vector>

#include "UI/IconService.hpp"
#include "UI/Raster.hpp"

namespace OneScreen
{
namespace Screens
{
    struct TalkView
    {
        std::string line1, line2, name;
        std::vector<std::string> flow;  // instead of the two lines: a long text, laid out by TalkFit
        float flowSize = 44.f;
        UI::Color tag, ink;             // the speaker's colours (UI/SpeakerColors.hpp)
        bool choosing = false;          // a list waits: no "press A"
        bool rotom = false;             // Rotom stands at the box's corner: the name makes room
        int rotomIn = 0;                // layer px Rotom stands further right, where the picture's side would cut it
    };
    struct TalkClock
    {
        float shown = 100.f;            // seconds since the box came up
        int letters = 1 << 20;          // typed so far, both lines together
        float waiting = 0.f;            // seconds, for the arrow's bobbing; 0: it stands still
        bool reduced = false;
    };

    // The letters appear one after another, by the host's own rules for the box it types out (these looks' text isn't
    // typed there): more of the same text goes on, and a line that moved up from the bottom one is not typed again.
    class TalkTyping
    {
    public:
        // Letters to show now. `perSecond` 0: all at once.
        int Step(const std::string &line1, const std::string &line2, u32 nowMs, int perSecond);
        static int PerSecond(u8 speed);         // Record::TextSpeed

    private:
        std::string m_text, m_last;
        u32 m_start = 0;
    };
    int TalkLetters(const std::string &text);

    // A whole text of any length in the box (Rotom's own chats): one to four lines, smaller the more there are. The game's
    // line breaks don't count. `room`: 1080p px, at most the box's own 1352.
    void TalkFit(TalkView &v, const std::string &text, float room);
    inline constexpr float TalkTop = 846.f;                     // the box's top, 1080p px
    float TalkLineMid(int lines, int i);                        // line `i`'s middle, from TalkTop
    float TalkLineWidth(const TalkView &v, int i);

    void DrawTalk(UI::Canvas &canvas, const TalkView &v, bool honey, const TalkClock &c);
    bool TalkMoving(const TalkView &v, const TalkClock &c);     // the arrow's bobbing isn't counted
    int TalkBob(float waiting);                                 // the arrow's height now, 1080p px
    UI::Rect TalkBox(bool rotom);
    // The box itself on the 400 x 240 layer: for taps, and Rotom's place at its corner.
    UI::Rect TalkPlate(void);
}
}
