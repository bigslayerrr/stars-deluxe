#pragma once

// Stars Deluxe: the HD screens' entrance, as the mockups' motion pages play it
// (the mockups' BUILD-SPEC.md §4). One entrance per element group when its screen
// appears; nothing loops.
//
//   start   = 50 ms + the group's delay, duration 420 ms, easing outCubic p = 1 - (1 - t)^3
//   offset  = from 140 px right (Right) / left (Left), 60 px below (Below) / above (Above), to 0
//             (mockup px, 1920 x 1080)
//   opacity = min(1, 1.5 p)
//
// The plugin only describes it: each group's tag carries one byte (the OpTag pad, byte 7, always
// 0 before) with where the group comes from and its delay; each page's tag one byte with how the
// screen replaces the one before. The HD host plays it (emulator/stars-deluxe.patch,
// StarsOverlayView.kt). A host that doesn't know the bytes ignores them and plays its own short
// slide, as before.
//
// Menu Motion (Settings::menuMotion) picks what is sent:
//   Full     the groups' entrances, the screen replaced at once (PageEnter)
//   Reduced  no group entrances; the screen cross-fades in place (PageFade): no travel
//   Off      no motion at all: no group entrances, the screen swaps
//            at once (PageInstant), and no fade either. An updated host shows and hides a
//            layer whose page byte is PageInstant at once, without its open fade; so under Off
//            the styled screens and the X menu's opening card (LayerPageByte) come and go at
//            once. Reduced keeps the fade.
//
// Pure (no plugin or host state), so the host tests check the timing and the bytes.

#include <cstdint>

namespace OneScreen
{
namespace UI
{
namespace Entrance
{
    enum class From : uint8_t { Legacy = 0, Right = 1, Left = 2, Below = 3, Above = 4, Still = 5 };   // Still: it only fades in (every host moves 1-4 alone)
    enum class Motion : uint8_t { Full = 0, Reduced = 1, Off = 2 };      // Settings::menuMotion
    // The page tag's byte. Legacy: the host's own cross-fade with a slide.
    enum PageMode : uint8_t { PageLegacy = 0, PageEnter = 1, PageFade = 2, PageInstant = 3 };
    // Settings::menuMotion (0 full, 1 reduced, 2 off; anything else: full) as a Motion.
    constexpr Motion MotionOf(uint8_t menuMotion)
    {
        return menuMotion == 1 ? Motion::Reduced : menuMotion == 2 ? Motion::Off : Motion::Full;
    }

    constexpr uint32_t StartMs = 50, DurationMs = 420, StepMs = 20, MaxSteps = 31;
    constexpr float TravelX = 140.f, TravelY = 60.f;    // mockup px

    // The group byte: bits 0-2 where from, bits 3-7 the delay in 20 ms steps (0-620 ms, rounded).
    constexpr uint8_t Pack(From from, uint32_t delayMs)
    {
        return (uint8_t)((uint8_t)from | (((delayMs + StepMs / 2) / StepMs > MaxSteps ? MaxSteps : (delayMs + StepMs / 2) / StepMs) << 3));
    }
    constexpr From FromOf(uint8_t packed) { return (From)(packed & 7); }
    constexpr uint32_t DelayOf(uint8_t packed) { return (uint32_t)(packed >> 3) * StepMs; }
    // When the group is fully in, from its screen's (or its modal's) first frame.
    constexpr uint32_t EndOf(uint8_t packed) { return StartMs + DelayOf(packed) + DurationMs; }

    // Where a group is `ms` after it appeared: its offset (mockup px) and opacity.
    struct Frame { float dx, dy, alpha; };
    inline Frame At(uint8_t packed, uint32_t ms)
    {
        const uint32_t start = StartMs + DelayOf(packed);
        float t = ms <= start ? 0.f : (float)(ms - start) / DurationMs;
        if (t > 1.f) t = 1.f;
        const float u = 1.f - t, p = 1.f - u * u * u, left = 1.f - p;
        Frame f{ 0.f, 0.f, 1.5f * p > 1.f ? 1.f : 1.5f * p };
        switch (FromOf(packed))
        {
        case From::Right: f.dx = TravelX * left; break;
        case From::Left:  f.dx = -TravelX * left; break;
        case From::Below: f.dy = TravelY * left; break;
        case From::Above: f.dy = -TravelY * left; break;
        case From::Still: break;
        default: f.alpha = 1.f; break;      // Legacy: the host's own (not described here)
        }
        return f;
    }

    // What the plugin sends for a group under `motion`: the group byte, or -1 for no group at
    // all (Reduced, Off: the elements just come with the page).
    constexpr int GroupByte(Motion motion, From from, uint32_t delayMs)
    {
        return motion == Motion::Full ? (int)Pack(from, delayMs) : -1;
    }
    constexpr uint8_t PageByte(Motion motion)
    {
        return motion == Motion::Full ? PageEnter : motion == Motion::Reduced ? PageFade : PageInstant;
    }
    // For a layer that has no pages of its own (the X menu's opening card, Screens/XMenu.cpp):
    // the page byte to send so the host shows it at once (Off: PageInstant), or -1 for no page
    // tag at all, so the host's own open fade stays (Full, Reduced: Reduced's plain fade).
    constexpr int LayerPageByte(Motion motion)
    {
        return motion == Motion::Off ? (int)PageInstant : -1;
    }
}
}
}
