#pragma once
// Host stand-in (probe_stale_test): the framework's names Actions.cpp uses. The test owns the
// bottom screen's framebuffer and calls the OSD callback Actions registers, as the game's present does.
#include <3ds.h>

#include <cstdarg>
#include <cstdio>
#include <string>

// libctru's names and values (global, as in its gsp headers).
enum GSPFormat { GSP_RGBA8_OES = 0, GSP_BGR8_OES = 1, GSP_RGB565_OES = 2, GSP_RGB5_A1_OES = 3, GSP_RGBA4_OES = 4 };

namespace CTRPluginFramework
{
    using ::GSPFormat;
    enum Key : u32 { A = KEY_A, B = KEY_B, Select = KEY_SELECT, Start = KEY_START, DPadRight = KEY_DRIGHT, DPadLeft = KEY_DLEFT,
                     DPadUp = KEY_DUP, DPadDown = KEY_DDOWN, R = KEY_R, L = KEY_L, X = KEY_X, Y = KEY_Y };
    struct Mutex
    {
        void Lock(void) {}
        bool TryLock(void) { return false; }   // libctru's: 0 (false) is "got it"
        void Unlock(void) {}
    };
    // A BGR8 picture, row-major; GetLayout (Framebuffer.hpp) steps by the addresses this gives.
    class Screen
    {
    public:
        bool IsTop = true;
        u32 Format = GSP_BGR8_OES;
        u8 *pixels = nullptr;
        u32 width = 320;
        u8 *GetFramebuffer(u32 x, u32 y) const { return pixels + (y * width + x) * 3; }
    };
    struct OSD
    {
        static inline bool (*s_callback)(const Screen &) = nullptr;
        static int Run(bool (*callback)(const Screen &)) { s_callback = callback; return 0; }
    };
    namespace Utils
    {
        inline std::string Format(const char *fmt, ...)
        {
            char buf[2048];
            va_list ap;
            va_start(ap, fmt);
            std::vsnprintf(buf, sizeof(buf), fmt, ap);
            va_end(ap);
            return buf;
        }
    }
}
