// What the plugin writes into the game's own memory by itself, on the shipped lines (cut.py) and a small stand-in for the game:
//   REFRESH   Screens/XMenu.cpp: the day counter of Pokémon Refresh, one byte of the save, found through the game's pointers.
#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <map>
#include <string>
#include <vector>

typedef uint8_t u8;
typedef uint16_t u16;
typedef uint32_t u32;
typedef int32_t s32;

static int s_fail = 0, s_checks = 0;
#define CHECK(c) do { s_checks++; if (!(c)) { s_fail++; std::printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #c); } } while (0)

// The game's memory: what isn't in it can't be read or written.
static std::map<u32, u8> s_mem;
static std::vector<u32> s_written;
static void Put(u32 at, u32 value, int size = 4) { for (int i = 0; i < size; i++) s_mem[at + i] = (u8)(value >> (i * 8)); }
static u32 Get(u32 at) { u32 v = 0; for (int i = 3; i >= 0; i--) v = v << 8 | s_mem[at + i]; return v; }

static constexpr int MEMPERM_READ = 1;
struct Process
{
    static bool CheckAddress(u32 at, int) { return s_mem.count(at) != 0; }
    static bool Read8(u32 at, u8 &v) { if (!s_mem.count(at)) return false; v = s_mem[at]; return true; }
    static bool Read32(u32 at, u32 &v) { if (!s_mem.count(at) || !s_mem.count(at + 3)) return false; v = Get(at); return true; }
    static bool Write8(u32 at, u8 v) { s_written.push_back(at); if (!s_mem.count(at)) return false; s_mem[at] = v; return true; }
    static bool Write32(u32 at, u32 v) { s_written.push_back(at); if (!s_mem.count(at)) return false; Put(at, v); return true; }
};
namespace Utils
{
    static std::string Format(const char *f, ...) { char b[256]; va_list a; va_start(a, f); std::vsnprintf(b, sizeof(b), f, a); va_end(a); return b; }
}

namespace Refresh
{
    static const char *EntryName(int index) { return index == 1 ? "pokemon_refresh" : "bag"; }
#include "build/xmenu_misc.inc"
    static void Open(int index, std::vector<std::string> &log)
    {
#include "build/xmenu_refresh.inc"
    }

    static constexpr u32 Manager = 0x30001000, Data = 0x30002000, MiscAt = 0x38E0, Days = 0x127;
    static void Game(u32 save, u8 days)
    {
        s_mem.clear();
        s_written.clear();
        Put(0x6A59C4, Manager);
        Put(Manager + 0x24, Data);
        Put(Data + 4, save);
        for (u32 at = 0; at < 0x6000; at++) s_mem[save + at] = 0x77;     // every other byte of the save is something of the player's
        Put(save, 0x64F4A0);
        Put(save + MiscAt, 0x64F384);
        Put(save + MiscAt + 8, 123456);
        s_mem[save + MiscAt + Days] = days;
    }
    static size_t Opened(int index = 1) { std::vector<std::string> log; s_written.clear(); Open(index, log); CHECK(log.size() == s_written.size()); return s_written.size(); }

    static void Test(void)
    {
        // Where the save is in every run so far, and somewhere else.
        for (u32 save : { 0x33011928u, 0x33022930u })
        {
            Game(save, 6);
            CHECK(Opened() == 1 && s_written[0] == save + MiscAt + Days && s_mem[save + MiscAt + Days] == 0);
            u32 money = 0;
            CHECK(ReadMoney(money) && money == 123456);
            Game(save, 4);
            CHECK(Opened() == 0 && s_mem[save + MiscAt + Days] == 4);
            Game(save, 200);
            CHECK(Opened(0) == 0);                      // another entry of the menu
        }
        CHECK(0x33011928u + MiscAt + Days == 0x3301532Fu);
        // The save somewhere else: the byte at the old fixed address stays.
        Game(0x33010000u, 6);
        CHECK(Opened() == 1 && s_mem[0x3301532F] == 0x77);
        // Anything that doesn't check out: nothing is written.
        for (int broken = 0; broken < 6; broken++)
        {
            const u32 save = 0x33011928;
            Game(save, 6);
            if (broken == 0) s_mem.erase(0x6A59C4);
            if (broken == 1) Put(0x6A59C4, 0);
            if (broken == 2) Put(Manager + 0x24, 0);
            if (broken == 3) Put(Data + 4, 0x12345678);
            if (broken == 4) Put(save, 0x64F4A4);
            if (broken == 5) Put(save + MiscAt, 0);
            u32 money = 0;
            CHECK(Opened() == 0 && !ReadMoney(money));
        }
    }
}

int main(int argc, char **argv)
{
    const auto part = [&](const char *name) { if (argc < 2) return true; for (int i = 1; i < argc; i++) if (!std::strcmp(argv[i], name)) return true; return false; };
    if (part("REFRESH")) Refresh::Test();
    std::printf("save_writes_test: %d checks, %d failed\n", s_checks, s_fail);
    return s_fail != 0;
}
