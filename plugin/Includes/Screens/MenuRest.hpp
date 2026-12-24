#pragma once

#include <algorithm>
#include <cmath>

// Ours: leave a menu alone for a minute and a small picture comes up behind its panel, blinks now and then, and
// is gone at the first input, which does what it always does. Alola Edge and Honeycomb: Bag, PC, Pokedex, Party.
namespace OneScreen
{
    struct MenuRest
    {
        float idle = 0.f;           // seconds without any input
        float gone = 100.f;         // seconds since the input that sent it away
        float had = 0.f;            // how far up it was then, 0-1
    };
    static constexpr float RestAfter = 60.f, RestRise = 0.45f, RestDuck = 0.12f, RestBlinkEvery = 5.f, RestBlinkAt = 2.f, RestBlinkFor = 0.15f;

    // How far up, 0-1. `still` (Menu Motion Reduced / Off): there or not there.
    inline float RestUp(const MenuRest &c, bool still)
    {
        if (c.idle >= RestAfter)
        {
            const float t = still ? 1.f : std::min(1.f, (c.idle - RestAfter) / RestRise);
            return 1.f - (1.f - t) * (1.f - t) * (1.f - t);
        }
        return still ? 0.f : c.had * std::max(0.f, 1.f - c.gone / RestDuck);
    }
    inline bool RestBlinks(const MenuRest &c, bool still)
    {
        const float t = std::fmod(c.idle - RestAfter, RestBlinkEvery);
        return !still && c.idle >= RestAfter && t >= RestBlinkAt && t < RestBlinkAt + RestBlinkFor;
    }
    // Whether the picture may change now (draw this frame; and once more after it ends). At rest: a few
    // frames every five seconds. `still`: only as it comes and goes.
    inline bool RestMoving(const MenuRest &c, bool still)
    {
        if (c.idle < RestAfter) return c.had > 0.f && c.gone < RestDuck + 0.1f;
        if (c.idle < RestAfter + RestRise + 0.1f) return true;
        const float t = std::fmod(c.idle - RestAfter, RestBlinkEvery);
        return !still && t >= RestBlinkAt - 0.05f && t < RestBlinkAt + RestBlinkFor + 0.1f;
    }

    // Plugin thread, every frame: whether a key, the stick or the screen is touched.
    void MenuRestFrame(bool input);
    // Any thread.
    MenuRest MenuRestNow(void);
}
