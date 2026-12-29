#pragma once

#include <cstdint>

namespace OneScreen
{
namespace UI
{
    // Whether GpuQuad follows the game's command lists (its walk of every list, about 70,000 words a
    // frame in the field). The walk exists to put the game's GPU state back after a draw of our own, so
    // it is only needed while something is drawn that way: a screen filter, a world's tint, the edge
    // fade, or a hi-res layer while the host doesn't draw the layers. Plain C++ (tests/shadow_gate_test.cpp).
    //
    // Once a frame, at the game's top-screen copy: Frame(wanted, missing). `missing`: how many of the
    // registers our draw touches, that the game had written before, it has not written again since the
    // walk started again. True when the state is known and our list may be drawn.
    struct ShadowGate
    {
        static constexpr uint32_t LingerFrames = 60;   // keeps following this long after the last use
        static constexpr uint32_t WarmFrames = 4;      // at least this many whole frames before a draw
        static constexpr uint32_t MaxWarmFrames = 30;  // then what is still missing keeps its last known value

        bool following = true;      // from boot on, until nothing has used it for LingerFrames
        bool warm = true;
        uint32_t idle = 0, frames = 0;
        uint32_t stops = 0, starts = 0, late = 0, lateMissing = 0;   // for `gpuquad status`

        bool Frame(bool wanted, uint32_t missing)
        {
            if (!wanted)
            {
                if (following && ++idle >= LingerFrames)
                {
                    following = warm = false;
                    stops++;
                }
                return false;
            }
            idle = 0;
            if (!following)
            {
                following = true;       // the lists after this copy are the first ones seen again
                frames = 0;
                starts++;
                return false;
            }
            if (warm)
                return true;
            frames++;
            if (frames < WarmFrames || (missing != 0 && frames < MaxWarmFrames))
                return false;
            if (missing != 0) { late++; lateMissing = missing; }
            return warm = true;
        }
    };
}
}
