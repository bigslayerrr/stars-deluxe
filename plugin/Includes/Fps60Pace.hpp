#pragma once
#include <cstdint>

namespace OneScreen
{
    // 60 FPS Field when the app can't keep up. With 60 on, every step is half as long. If the emulated processor is too
    // slow for 60 pictures a second (100 % CPU clock: 30 on an AYN Thor too), the game walks at half speed, smoothly and
    // with the app at full speed (tester, 25 Dec). So the pictures are counted in the console's own time: six seconds in a
    // row far below 60, and the field goes back to 30 until the setting is switched off and on again. The first seconds
    // after 60 starts, or after a break, don't count: a Mali-G720 at 200 % needs a moment to reach 60 (29, 37, then 60).
    struct Fps60Pace
    {
        static const uint32_t WindowMs = 1000, Slow = 45, Windows = 6, Settle = 4;   // pictures a second; windows in a row, and left out first

        uint64_t from = 0;
        uint32_t count = 0, slowRun = 0, lastRate = 0, settled = 0;
        bool started = false;

        void Reset(void) { *this = Fps60Pace(); }

        // `pictures`: the top screen's running count. True once the field has been too slow for 60 long enough.
        bool TooSlow(uint64_t nowMs, uint32_t pictures)
        {
            // Not called for a while (a menu, a door) or the clock jumped: it settles again.
            if (!started || nowMs < from || nowMs - from > 2 * WindowMs)
            {
                started = true;
                slowRun = settled = 0;
                from = nowMs;
                count = pictures;
                return false;
            }
            const uint32_t ms = (uint32_t)(nowMs - from);
            if (ms < WindowMs)
                return false;
            lastRate = (pictures - count) * 1000 / ms;
            if (settled < Settle) settled++;
            else slowRun = lastRate < Slow ? slowRun + 1 : 0;
            from = nowMs;
            count = pictures;
            return slowRun >= Windows;
        }
    };
}
