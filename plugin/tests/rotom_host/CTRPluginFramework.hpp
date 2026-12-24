#pragma once
// Host stand-in (rotom_field_test): the framework's names Screens/RotomPrompt.cpp uses. The test holds the game's memory,
// the clock and the keys.
#include <3ds.h>

#include <cstdio>
#include <string>
#include <vector>

extern u64 g_hostMs;
inline u64 osGetTime(void) { return g_hostMs; }
bool HostRead(u32 address, void *to, u32 size);
extern u32 g_hostPressed;
enum { MEMPERM_READ = 1 };

namespace CTRPluginFramework
{
    enum Key : u32 { A = KEY_A, B = KEY_B, Select = KEY_SELECT, Start = KEY_START, DPadRight = KEY_DRIGHT, DPadLeft = KEY_DLEFT,
                     DPadUp = KEY_DUP, DPadDown = KEY_DDOWN, R = KEY_R, L = KEY_L, X = KEY_X, Y = KEY_Y };
    struct Mutex { void Lock(void) {} bool TryLock(void) { return false; } void Unlock(void) {} };
    class Screen { public: bool IsTop = true; };
    struct Process
    {
        static bool Read8(u32 a, u8 &v) { return HostRead(a, &v, 1); }
        static bool Read16(u32 a, u16 &v) { return HostRead(a, &v, 2); }
        static bool Read32(u32 a, u32 &v) { return HostRead(a, &v, 4); }
        static bool CheckAddress(u32 a, u32) { u8 v; return HostRead(a, &v, 1); }
    };
    struct Controller { static bool IsKeysPressed(u32 keys) { return (g_hostPressed & keys) == keys; } };
    struct OSD
    {
        static bool (*s_draw)(const Screen &);
        static int Run(bool (*draw)(const Screen &)) { s_draw = draw; return 0; }
    };
    struct Utils
    {
        template <class... T> static std::string Format(const char *fmt, T... args)
        {
            char buf[2048];
            std::snprintf(buf, sizeof(buf), fmt, args...);
            return buf;
        }
    };
}
