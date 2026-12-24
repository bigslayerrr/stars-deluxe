#pragma once
// Stars Deluxe: the game's Pokemon icons (a/0/6/2) for screens other than the PC, which keeps
// its own larger cache (Screens/Boxes.cpp). Small: enough for a battle (six of the player's,
// the foes). The archive and icon table are opened on first use and kept.
#include <string>
#include <vector>

#include "UI/PokeIcons.hpp"

namespace OneScreen
{
namespace UI
{
namespace Icons
{
    // Plugin thread. 0 if the icon can't be found (archive not open yet or no such form).
    u16 Index(u16 species, u8 form, u8 gender, bool egg, std::vector<std::string> &log);
    u16 Index(u16 species, u8 form, u8 gender, bool egg);
    // Load the icons of `wanted` and say whether each is ready (ready[i] for wanted[i]).
    bool LoadAndCheck(const u16 *wanted, bool *ready, u32 count, std::vector<std::string> &log);
    // Plugin thread: decode a few of `wanted` (0 skipped) that aren't in yet. True when any
    // new icon came in (a screen showing them redraws).
    bool Load(const u16 *wanted, u32 count, std::vector<std::string> &log);
    // Drawing threads, between Lock and Unlock: the icon if it is decoded, else nullptr.
    void Lock(void);
    void Unlock(void);
    const PokeIcon *Find(u16 index);
    // Room for `count` icons (10 by default; at most MaxIcons). Plugin thread. A
    // screen that shows more (a trade box: 30 + party + card) asks while it shows and
    // gives the room back (Reserve(0)) once nothing of it can still be on screen.
    static constexpr u32 DefaultIcons = 10, MaxIcons = 40;
    void Reserve(u32 count);
    // Decode cost, for the icons status command (svcGetSystemTick ticks; 0 on the host).
    struct Stats { u32 capacity, size, decoded, failed; uint64_t ticksTotal, ticksWorstFrame; };
    Stats GetStats(void);
}
}
}
