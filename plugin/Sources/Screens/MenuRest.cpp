#include "Screens/MenuRest.hpp"

#include <3ds.h>

namespace OneScreen
{
    // Low 32 bits of osGetTime (one word each: read by the drawing threads without a lock).
    static volatile u32 s_lastInput = 0, s_goneAt = 0, s_had = 0;      // s_had: 0-1000
    static volatile bool s_on = false;

    static MenuRest At(u32 now)
    {
        MenuRest c;
        if (!s_on) return c;
        const s32 idle = (s32)(now - s_lastInput), gone = (s32)(now - s_goneAt);
        c.idle = idle > 0 ? (float)idle / 1000.f : 0.f;
        c.had = (float)s_had / 1000.f;
        c.gone = gone >= 0 ? (float)gone / 1000.f : 0.f;
        return c;
    }

    void MenuRestFrame(bool input)
    {
        const u32 now = (u32)osGetTime();
        if (s_on && !input) return;
        const float up = RestUp(At(now), false);
        if (s_on && (s32)(now - s_lastInput) >= (s32)(RestAfter * 1000.f))
        {
            s_goneAt = now;
            s_had = (u32)(up * 1000.f);
        }
        else if ((s32)(now - s_goneAt) > 1000) s_had = 0;
        s_lastInput = now;
        s_on = true;
    }

    MenuRest MenuRestNow(void) { return At((u32)osGetTime()); }
}
