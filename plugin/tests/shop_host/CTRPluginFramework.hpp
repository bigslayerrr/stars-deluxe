#pragma once
// Host stand-in (shop_money_test): the framework's names the field screens use. The test sets the
// clock and says when a lock is busy.
#include <3ds.h>

#include <cstdio>
#include <string>
#include <vector>

extern u64 g_hostMs;
inline u64 osGetTime(void) { return g_hostMs; }

namespace CTRPluginFramework
{
    enum Key : u32 { A = KEY_A, B = KEY_B, Select = KEY_SELECT, Start = KEY_START, DPadRight = KEY_DRIGHT, DPadLeft = KEY_DLEFT,
                     DPadUp = KEY_DUP, DPadDown = KEY_DDOWN, R = KEY_R, L = KEY_L, X = KEY_X, Y = KEY_Y };
    struct Mutex
    {
        static bool (*s_busy)(void);
        void Lock(void) {}
        bool TryLock(void) { return s_busy != nullptr && s_busy(); }    // libctru's: 0 (false) is "got it"
        void Unlock(void) {}
    };
    struct Screen { bool IsTop = true; };
    struct Utils
    {
        template <class... T> static std::string Format(const char *fmt, T... args)
        {
            char buf[512];
            std::snprintf(buf, sizeof(buf), fmt, args...);
            return buf;
        }
    };
}
