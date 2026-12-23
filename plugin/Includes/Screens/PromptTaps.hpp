#pragma once
// One screen's guard against double taps. `question`: what the screen is asking right now, any number that changes
// with it. A tap in the first 0.4 s of a new question is for nothing: it is the second half of a double tap on the last one, and with
// the answers in the same place it would answer. The same class as the newer line's Screens/PromptTaps.hpp (TapGuard only).
#include <cstdint>
#include <string>

namespace OneScreen
{
    class TapGuard
    {
    public:
        static constexpr std::uint32_t FreshMs = 400;
        // Every frame, also without a tap. True: a tap may answer.
        bool Settled(std::uint32_t question, std::uint32_t ms)
        {
            if (question != m_question || !m_seen) { m_question = question; m_since = ms; m_seen = true; }
            return ms - m_since >= FreshMs;
        }
        // The screen is gone: the same question is a new one when it comes back.
        void Forget(void) { m_seen = false; }

        static std::uint32_t Of(const std::string &text, std::uint32_t seed = 2166136261u)
        {
            for (const char c : text) seed = (seed ^ (std::uint8_t)c) * 16777619u;
            return (seed ^ 10u) * 16777619u;
        }

    private:
        std::uint32_t m_question = 0, m_since = 0;
        bool m_seen = false;
    };
}
