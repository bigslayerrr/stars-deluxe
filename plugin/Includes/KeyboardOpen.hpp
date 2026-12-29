#pragma once

#include <cstdint>

namespace OneScreen
{
    // The name keyboard while it opens: the game takes A for its own keys before ours are up, so one press too
    // many after "Yes" used to type into the name.

    // From the moment the game has built its keyboard until it is up, the player's keys are held back. Never
    // longer than MaxFrames for one keyboard: if it does not come up, the keys go to the game again. A keyboard
    // that has been up once (its object stays after OK) holds nothing.
    struct KeyboardBuildHold
    {
        static const int MaxFrames = 150;

        bool Update(uint32_t keyboard, bool active)
        {
            if (keyboard != m_keyboard)
            {
                m_keyboard = keyboard;
                m_held = 0;
                m_done = false;
            }
            if (keyboard == 0)
                return false;
            if (active)
                m_done = true;
            if (m_done || m_held >= MaxFrames)
                return false;
            m_held++;
            return true;
        }

    private:
        uint32_t m_keyboard = 0;
        int m_held = 0;
        bool m_done = false;
    };

    // Our keyboard just came up: A presses that still belong to the question before it type nothing. A counts
    // once it has been left alone for QuietMs (slow presses, one a second, are left over too), after any other key
    // or a tap on a key, at the latest after MaxMs.
    struct KeyboardQuietStart
    {
        static const uint32_t QuietMs = 1300, MaxMs = 5000;

        void Open(uint32_t nowMs) { m_open = true; m_openedAt = m_lastA = nowMs; }
        void Done(void) { m_open = false; }

        // Each frame the keyboard shows; true: this frame's A press is the player's word.
        bool TakesA(uint32_t nowMs, bool heldA, bool otherPressed)
        {
            if (!m_open)
                return true;
            if (otherPressed || nowMs - m_lastA >= QuietMs || nowMs - m_openedAt >= MaxMs)
            {
                m_open = false;
                return true;
            }
            if (heldA)
                m_lastA = nowMs;
            return false;
        }

    private:
        bool m_open = false;
        uint32_t m_openedAt = 0, m_lastA = 0;
    };
}
