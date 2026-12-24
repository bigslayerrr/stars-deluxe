#pragma once
// Tolerant screen checks. The plugin reads the game's framebuffer as the
// emulator hands it back: at a higher internal resolution that is a downscaled copy of the
// scaled render, and with texture filtering the game's own UI is smoothed before that, so a
// pixel on an edge or a thin glyph no longer has the colour measured at 1x (Retroid tester,
// 19 Dec: the Plaza's quit view, measured on its Quit pill's edges, was never seen).
//
// A tolerant check asks "is the target colour within `tol` anywhere in a small window around
// the point" (radius 1-2 px at 1x), and several points can be "k of n". With radius 0 and the
// old tolerance it is exactly the old single-pixel test.
#include "Screens/NativeScreen.hpp"

namespace OneScreen
{
namespace Match
{
    // Where pixels come from: the device's framebuffer (Actions.cpp), a host test's image, or a
    // capture's point samples. read() returns false where there is no pixel (off the screen, or
    // a point a capture didn't sample).
    struct Source
    {
        const void *ctx;
        bool (*read)(const void *ctx, s32 x, s32 y, Sample &out);
    };

    struct Want
    {
        s16 x, y;
        Sample target;
    };

    bool Near(const Sample &s, const Sample &target, int tol);
    // The pixel at (x, y), or any pixel within `radius` of it (a square window), is within tol.
    bool NearAt(const Source &src, s32 x, s32 y, const Sample &target, int tol, int radius);
    // A colour range instead of a target: lo <= pixel <= hi per channel, at (x, y) or within
    // radius. For a thin dark line, which blurs toward its surroundings rather than around its
    // own colour.
    bool InRangeAt(const Source &src, s32 x, s32 y, const Sample &lo, const Sample &hi, int radius);
    // How many of the points match (NearAt each).
    int CountNear(const Source &src, const Want *w, int n, int tol, int radius);
    // The exact pixel (radius 0), black where there is none: the old sampling.
    Sample At(const Source &src, s32 x, s32 y);

    // A Source over point samples (a capture, or the glue's sample buffer): only the listed
    // points have pixels.
    struct PointSamples
    {
        const SamplePoint *points;
        const Sample *samples;
        u32 count;
    };
    Source FromPoints(const PointSamples &p);

    // A Source over windows read around sample points (SubScreens: the OSD
    // reads a (2r+1)^2 window per point, the plugin thread decodes from them). pixels holds
    // count windows, each row-major from (x - r, y - r). A pixel in two windows reads from the
    // first.
    struct Windows
    {
        const SamplePoint *points;
        const Sample *pixels;
        u32 count;
        int radius;
    };
    Source FromWindows(const Windows &w);
    constexpr int MaxWindowRadius = 2;
    constexpr u32 WindowPixels(int radius) { return (u32)((2 * radius + 1) * (2 * radius + 1)); }

    // A Source over a packed RGB888 image (host tests).
    struct Image
    {
        s32 width, height;
        const u8 *rgb;   // width * height * 3, row-major
    };
    Source FromImage(const Image &img);
}
}
