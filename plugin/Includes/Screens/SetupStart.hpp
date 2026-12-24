#pragma once
// When the first-time setup comes up (BUILD-SPEC.md "When it shows"). Pure code: tests/setup_styled_test.cpp builds it.
//
//   Whether: while the settings file has no mark ([display] setup_shown = on). It is written after Play or Skip.
//   Where:   with a save on the title, before "Press Start"; without one over the game's first box (NewGameBox).
//            The places are in SetupScreen.cpp (SetupStartFrame); this only decides from them.
#include "UI/Raster.hpp"

namespace OneScreen
{
namespace Screens
{
    struct SetupMoment
    {
        bool marked = false;        // the settings file has the mark
        bool host = false;          // the app draws, with the pictures
        bool title = false;         // our title is up and waits for Start; nobody has pressed it
        enum Save : UI::u8 { Unknown, None, There } save = Unknown;
        bool newGame = false;       // no save: the first box after the game's language screens is up
        bool up = false;            // it is up already
    };

    // Open now. Never where it isn't sure: on the title without a save the game is about to show its language screen.
    inline bool SetupOpens(const SetupMoment &m)
    {
        if (m.marked || m.up || !m.host) return false;
        return m.save == SetupMoment::There ? m.title : m.save == SetupMoment::None && m.newGame;
    }

    // Waits for the game's own font before the first page, if the player uses it: at most 2 s. Then the setup opens in
    // Nunito, and the font comes in with the next page.
    class SetupFontWait
    {
    public:
        static constexpr UI::u32 MaxMs = 2000;
        void Start(bool wanted, UI::u32 ms) { m_waiting = wanted; m_since = ms; m_late = false; }
        // Every frame while Waiting. True: the first page can come.
        bool Step(bool loaded, UI::u32 ms)
        {
            if (!m_waiting) return true;
            if (!loaded && ms - m_since < MaxMs) return false;
            m_waiting = false;
            m_late = !loaded;
            return true;
        }
        bool Waiting(void) const { return m_waiting; }
        bool Late(void) const { return m_late; }        // opened without it: keep Nunito to the next page
        void Turned(void) { m_late = false; }

    private:
        UI::u32 m_since = 0;
        bool m_waiting = false, m_late = false;
    };

    // A new player's moment: after the game's language screen the sea shows for about three seconds, then the first box
    // comes up ("Your settings have been saved.") and waits for A. Asks for no words: they are in the game's language.
    class NewGameBox
    {
    public:
        // Every frame. `box`: a message of the game is on screen. True while it is that first one.
        bool Step(bool languageScreen, bool ended, bool box)
        {
            if (languageScreen) m_at = Waiting;
            else if (ended) m_at = Off;                         // the title or the field: this wasn't the start of a game
            else if (m_at == Waiting && box) m_at = Up;
            else if (m_at == Up && !box) m_at = Off;            // answered: never in the middle of the story
            return m_at == Up;
        }

    private:
        enum { Off, Waiting, Up } m_at = Off;
    };

    // Over the game (not over our title) the app's sky can't fade: it is under all layers, there or not there. So the setup
    // fades through the night's colour: over the game, then the sky and the first page come out of it. Leaving a page that
    // lies on the sky it is the same way round; the other pages cover the sky, and just fade away.
    class SetupVeil
    {
    public:
        static constexpr float In = 0.25f, Out = 0.2f, Half = 0.125f;
        void Open(bool overGame, bool still) { m_over = overGame; m_t = 0.f; m_at = overGame && !still ? Coming : Rest; }
        void Leave(bool onSky, bool still) { if (!m_over) return; m_t = 0.f; m_at = still || !onSky ? Gone : Closing; }
        void Step(float dt)
        {
            m_t += dt;
            if (m_at == Coming && m_t >= In) { m_at = Clearing; m_t = 0.f; }
            else if (m_at == Clearing && m_t >= Out) m_at = Rest;
            else if (m_at == Closing && m_t >= Half) { m_at = Gone; m_t = 0.f; m_shows = true; }
        }
        // How strongly the night's colour covers the picture.
        float Level(void) const
        {
            const auto up = [this](float length) { return m_t >= length ? 1.f : m_t / length; };
            return m_at == Coming ? up(In) : m_at == Clearing ? 1.f - up(Out) : m_at == Closing ? up(Half) : m_at == Gone && m_shows ? 1.f - up(Half) : 0.f;
        }
        bool Before(void) const { return m_at == Coming; }                      // no page yet, and no input
        bool Sky(void) const { return m_at != Coming && m_at != Gone; }          // the sky is up; the game's own things are not
        bool Moving(void) const { return Level() > 0.f || m_at == Coming || m_at == Closing; }

    private:
        enum { Coming, Clearing, Rest, Closing, Gone } m_at = Rest;
        float m_t = 0.f;
        bool m_over = false, m_shows = false;
    };

    // The game gets its input back only when every button is up and no finger is down: neither the press that closed the
    // setup nor one held since then starts the game.
    class LetGo
    {
    public:
        void Start(void) { m_on = true; }
        bool On(void) const { return m_on; }
        // Every frame. True once, when all is up.
        bool Step(UI::u32 held, bool touching)
        {
            if (!m_on || held != 0 || touching) return false;
            m_on = false;
            return true;
        }

    private:
        bool m_on = false;
    };
}
}
