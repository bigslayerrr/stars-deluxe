#pragma once

// Host stand-in for the bits of libctrpf the screens use, so tests can build whole screens
// on the PC. Nothing here touches a 3DS: game memory reads fail, the mutex is a no-op.
#include <3ds/types.h>

#include <cstdio>
#include <string>

// libctru's clock (ms), which the real CTRPluginFramework.hpp brings in: the screens' timed bars
// and motion take it. Host builds see a clock that stands still, unless a test sets it.
inline u64 s_stubMs = 0;
inline u64 osGetTime(void) { return s_stubMs; }
inline bool s_stubBusy = true;      // what TryLock gives (0: it's ours): a test that draws a frame sets it to false

namespace CTRPluginFramework
{
    class Mutex
    {
    public:
        void Lock(void) {}
        bool TryLock(void) { return s_stubBusy; }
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
