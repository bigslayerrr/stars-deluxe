#pragma once
#include <cstdint>

namespace OneScreen
{
    // 60 FPS Field when the app can't keep up. With 60 on, every step is half as long. If the emulated processor is too
    // slow for 60 pictures a second (100 % CPU clock: 30 on an AYN Thor too), the game walks at half speed, smoothly and
    // with the app at full speed (tester, 25 Dec). So the pictures are counted in the console's own time: six seconds in a
    // row far below 60, and the field goes back to 30 until the setting is switched off and on again. The first seconds
    // after 60 starts, or after a break, don't count: a Mali-G720 at 200 % needs a moment to reach 60 (29, 37, then 60).
    // That misses two kinds of slow. A phone that hangs at 45 to 55; and one where the app itself is too slow: the console's
    // clock then runs slower with it, so the pictures still look like 60 here. The app says so (Record.hpp HostRunsSlow, a
    // second below 92 % speed without new shaders). Those seconds add up; every good one takes three away, so a loading
    // hitch or a short busy moment never gets there. They also add up across menus and doors.
    struct Fps60Pace
    {
        static const uint32_t WindowMs = 1000, Slow = 45, Windows = 6, Settle = 4;   // pictures a second; windows in a row, and left out first
        static const uint32_t Smooth = 55, LateWindows = 20, GoodOne = 3;         // the slow kinds that add up

        uint64_t from = 0;
        uint32_t count = 0, slowRun = 0, lastRate = 0, settled = 0;
        uint32_t late = 0;
        bool started = false, hostWasSlow = false;   // hostWasSlow: at the end the app was too slow, not the console

        void Reset(void) { *this = Fps60Pace(); }

        // `pictures`: the top screen's running count. True once the field has been too slow for 60 long enough.
        bool TooSlow(uint64_t nowMs, uint32_t pictures, bool hostSlow = false)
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
            else
            {
                slowRun = lastRate < Slow ? slowRun + 1 : 0;
                if (lastRate < Smooth || hostSlow) late++;
                else late = late > GoodOne ? late - GoodOne : 0;
                hostWasSlow = hostSlow && lastRate >= Smooth;
            }
            from = nowMs;
            count = pictures;
            return slowRun >= Windows || late >= LateWindows;
        }
    };
}
