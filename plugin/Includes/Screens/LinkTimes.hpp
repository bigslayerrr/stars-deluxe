#pragma once

// When the parts of a page or a message of the game's changed (osGetTime), and the clock its drawing takes: LinkCable.cpp and
// each of the other screens drawn over the game's have one, used under their own lock.

#include "Screens/CardKit.hpp"
#include "Screens/PlazaStyled.hpp"

namespace OneScreen
{
    class LinkTimes
    {
    public:
        // What is up: the page (0 none), where its cursor stands (-1 nowhere), a window over it with its own cursor. `words`:
        // where one window can follow another, a number that changes with what it says.
        struct Shown { int page = 0, cursor = -1, choice = -1; bool window = false; UI::u32 words = 0; };

        void See(const Shown &now, UI::u32 ms)
        {
            if (now.page != m_seen.page)
            {
                m_shown = m_window = ms;
                m_from = m_choiceFrom = -1;
            }
            else
            {
                if (now.cursor != m_seen.cursor) { m_moved = ms; m_from = now.cursor < 0 ? -1 : m_seen.cursor; }
                if (now.window != m_seen.window || now.words != m_seen.words) { m_window = ms; m_choiceFrom = -1; }
                else if (now.choice != m_seen.choice) { m_chosen = ms; m_choiceFrom = now.choice < 0 ? -1 : m_seen.choice; }
            }
            m_seen = now;
        }
        Screens::LinkClock Clock(UI::u32 ms) const
        {
            const Screens::PlazaClock page = Screens::PlazaClockAt(ms, m_shown);
            const auto since = [ms](UI::u32 at) { return (float)(ms - at) / 1000.f; };
            Screens::LinkClock c;
            c.reduced = page.reduced;
            c.still = page.still;
            if (c.still) return c;
            c.shown = page.shown;
            c.moved = since(m_moved);   c.from = m_from;
            if (m_seen.window) c.window = since(m_window);
            c.chosen = since(m_chosen); c.choiceFrom = m_choiceFrom;
            return c;
        }
        // Once a picture: whether it has to be drawn again. Something moves (and once more after that), or the look changed.
        bool Again(bool styled, const Screens::LinkClock &clock)
        {
            const UI::u32 look = styled ? Screens::PlazaLookKey() : 0;
            const bool moving = styled && Screens::LinkMoving(clock), again = moving || m_moving || look != m_look;
            m_moving = moving;
            m_look = look;
            return again;
        }

    private:
        Shown m_seen;
        UI::u32 m_shown = 0, m_moved = 0, m_window = 0, m_chosen = 0, m_look = 0;
        int m_from = -1, m_choiceFrom = -1;
        bool m_moving = false;
    };
}
