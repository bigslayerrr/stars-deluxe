#pragma once
// Taps on a screen's drawn button hints, one object per screen. `question`: what the screen is asking right now, any number
// that changes with it. A tap in the first 0.4 s of a new question is for nothing: it is the second half of a double tap on
// the last one, and with the hints in the same place it would answer.
#include <string>
#include <vector>

#include "UI/Theme.hpp"

namespace OneScreen
{
    class TapGuard
    {
    public:
        static constexpr UI::u32 FreshMs = 400;
        // Every frame, also without a tap. True: a tap may answer.
        bool Settled(UI::u32 question, UI::u32 ms)
        {
            if (question != m_question || !m_seen) { m_question = question; m_since = ms; m_seen = true; }
            return ms - m_since >= FreshMs;
        }
        // The screen is gone: the same question is a new one when it comes back.
        void Forget(void) { m_seen = false; }

        static UI::u32 Of(const std::string &text, UI::u32 seed = 2166136261u)
        {
            for (const char c : text) seed = (seed ^ (UI::u8)c) * 16777619u;
            return (seed ^ 10u) * 16777619u;
        }

    private:
        UI::u32 m_question = 0, m_since = 0;
        bool m_seen = false;
    };

    // The same for A where it loses something for good (a move, an item): somebody who presses A quickly through the
    // messages is still pressing when the question comes. A counts only once nobody has pressed or held it for 0.4 s since then;
    // a wait from the question alone lets the next quick press through. Directions and B are never held back.
    class KeyGuard
    {
    public:
        // Every frame the question is up. `a`: A is down (pressed this frame, or held). True: this frame's A may answer.
        bool Settled(UI::u32 question, bool a, UI::u32 ms)
        {
            if (question != m_question || !m_seen || ms - m_last > AwayMs) { m_question = question; m_quiet = ms; m_seen = true; }
            m_last = ms;
            const bool settled = ms - m_quiet >= TapGuard::FreshMs;
            if (a) m_quiet = ms;
            return settled;
        }

    private:
        static constexpr UI::u32 AwayMs = 250;      // not asked for this long: the screen was away, and is a new question
        UI::u32 m_question = 0, m_quiet = 0, m_last = 0;
        bool m_seen = false;
    };

    // The keys that are A for the player (HID bits): L too with the game's L = A (GameLIsA).
    inline UI::u32 KeysOfA(bool lIsA) { return lIsA ? 1u | 1u << 9 : 1u; }

    // KeyGuard where the game itself takes the answer: whether KeysOfA are to be kept from it.
    class KeyHold
    {
    public:
        // Every frame the question is up. A press that counted goes on to its end: the game may read it a frame late.
        bool Keep(UI::u32 question, bool a, UI::u32 ms)
        {
            const bool settled = m_guard.Settled(question, a, ms);
            m_let = a && (settled || (m_let && question == m_question));
            m_question = question;
            return !settled && !m_let;
        }

    private:
        KeyGuard m_guard;
        UI::u32 m_question = 0;
        bool m_let = false;
    };

    class PromptTaps
    {
    public:
        // Every frame. `up`: the screen is there and may take taps. True: `out` was tapped.
        bool Step(bool up, bool touching, float x, float y, const std::vector<UI::Theme::PromptHit> &hits, UI::u32 question, UI::u32 ms,
                  UI::Theme::Button &out)
        {
            const bool began = touching && !m_touching;
            m_touching = touching;
            m_tap = false;
            if (!up) { m_guard.Forget(); return false; }
            m_tap = m_guard.Settled(question, ms) && began;
            return m_tap && UI::Theme::HitPrompt(hits, (UI::s32)x, (UI::s32)y, out);
        }
        // The last Step had a tap that may answer, wherever it landed: for the rows a screen has beside its hints.
        bool Tapped(void) const { return m_tap; }

    private:
        TapGuard m_guard;
        bool m_touching = false, m_tap = false;
    };
}
