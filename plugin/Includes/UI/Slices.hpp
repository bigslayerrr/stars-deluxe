#pragma once

// The battle D slices: UI-only PNGs from the battle mockups (plugin/art/ui, bundled by
// the host as stars-ui/<name>.png; tools/ui_slices.py). The host draws them at display resolution
// by name (Record::OpSlice); the plugin only places them. Placement follows the mockups' BUILD-SPEC
// (BUILD-SPEC §1): a slice's shape has its top-left at the layout point (x, y), and its PNG
// is drawn at (x + ox, y + oy), png_w x png_h, all in 1080p pixels, which map to the 400 x 240
// top screen as StyleD::MX / MY do (x / 4.8, y / 4.5).
//
// Only while recording for a host that sets HostSlices; otherwise every call returns false and the
// screens draw their kit look (UI/StyleD.hpp) instead.

#include "UI/Raster.hpp"

namespace OneScreen
{
namespace UI
{
namespace Slices
{
    struct Info
    {
        const char *name;
        s32 shapeW, shapeH, ox, oy, pngW, pngH;
    };
    // The generated table (SliceTable.inc), or nullptr.
    const Info *Find(const char *name);
    int Count(void);
    const Info &At(int i);   // 0 .. Count() - 1, sorted by name

    // 1080p pixels to the 400 x 240 screen.
    constexpr float SX(float v) { return v * 400.f / 1920.f; }
    constexpr float SY(float v) { return v * 240.f / 1080.f; }

    // Whether this canvas draws slices (recording for a host that draws OpSlice).
    bool On(const Canvas &canvas);

    // `name` with its shape's top-left at (x, y) (1080p), scaled by `scale` about the shape's
    // centre, at `alpha` (0..1). False if not drawn.
    bool Draw(Canvas &canvas, const char *name, float x, float y, float alpha = 1.f, float scale = 1.f);
    // Part of the PNG (`src` in its pixels) with that part's top-left at (x, y) (1080p): flag tiles.
    bool DrawPart(Canvas &canvas, const char *name, float x, float y, const Rect &src, float alpha = 1.f);
    // `stretch` slices (gauge fills): the shape stretched onto (x, y, w, h).
    bool DrawStretched(Canvas &canvas, const char *name, float x, float y, float w, float h, float alpha = 1.f);
    // `h3` slices (the chip): left and right caps 1:1, the middle stretched so the shape is `w` wide.
    bool DrawH3(Canvas &canvas, const char *name, float x, float y, float w, s32 capL, s32 capR, float alpha = 1.f);
}
}
}
