#pragma once

// Host stand-in for the bits of libctrpf the online screens use, so tests can build
// Screens/OnlineBattle.cpp on the PC (tests/online_battle_draw_test.cpp). Nothing here touches
// a 3DS: game memory reads fail, the mutex is a no-op.
#include <3ds/types.h>

#include <cstdio>
#include <string>

// libctru's clock (ms), which the real CTRPluginFramework.hpp brings in: OnlineTrade.cpp's 09
// handshake bar (Job 26) times its phases with it. Host builds see a clock that stands still unless a test moves s_stubMs
// (the double-tap guards, Screens/PromptTaps.hpp, wait for a page to stand 0.4 s).
inline u64 s_stubMs = 0;
inline u64 osGetTime(void) { return s_stubMs; }

namespace CTRPluginFramework
{
    class Mutex
    {
    public:
        void Lock(void) {}
        bool TryLock(void) { return true; }
        void Unlock(void) {}
    };

    struct Process
    {
        static bool Read8(u32, u8 &) { return false; }
        static bool Read16(u32, u16 &) { return false; }
        static bool Read32(u32, u32 &) { return false; }
    };

    // Reads the SD card's lang/ folder from this repo's own (tests/lang_table_test.cpp); nothing else opens.
    class File
    {
        std::FILE *f = nullptr;
    public:
        enum { READ = 1, SUCCESS = 0 };
        ~File(void) { Close(); }
        static int Open(File &out, const std::string &path, int)
        {
            const size_t at = path.rfind("/lang/");
            if (at == std::string::npos) return -1;
            out.f = std::fopen((".." + path.substr(at)).c_str(), "rb");
            return out.f != nullptr ? (int)SUCCESS : -1;
        }
        u32 GetSize(void) const { std::fseek(f, 0, SEEK_END); const long n = std::ftell(f); std::fseek(f, 0, SEEK_SET); return (u32)n; }
        int Read(void *to, u32 n) const { return std::fread(to, 1, n, f) == n ? 0 : -1; }
        void Close(void) { if (f != nullptr) std::fclose(f); f = nullptr; }
    };

    class Screen
    {
    public:
        bool IsTop = true;
    };
}
