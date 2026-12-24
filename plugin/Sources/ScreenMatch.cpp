#include "ScreenMatch.hpp"

namespace OneScreen
{
namespace Match
{
    bool Near(const Sample &s, const Sample &t, int tol)
    {
        return (int)s.r >= (int)t.r - tol && (int)s.r <= (int)t.r + tol
            && (int)s.g >= (int)t.g - tol && (int)s.g <= (int)t.g + tol
            && (int)s.b >= (int)t.b - tol && (int)s.b <= (int)t.b + tol;
    }

    bool NearAt(const Source &src, s32 x, s32 y, const Sample &target, int tol, int radius)
    {
        Sample s;
        if (src.read(src.ctx, x, y, s) && Near(s, target, tol)) return true;
        for (int dy = -radius; dy <= radius; dy++)
            for (int dx = -radius; dx <= radius; dx++)
                if ((dx || dy) && src.read(src.ctx, x + dx, y + dy, s) && Near(s, target, tol))
                    return true;
        return false;
    }

    bool InRangeAt(const Source &src, s32 x, s32 y, const Sample &lo, const Sample &hi, int radius)
    {
        for (int dy = -radius; dy <= radius; dy++)
            for (int dx = -radius; dx <= radius; dx++)
            {
                Sample s;
                if (src.read(src.ctx, x + dx, y + dy, s) && s.r >= lo.r && s.r <= hi.r && s.g >= lo.g && s.g <= hi.g
                    && s.b >= lo.b && s.b <= hi.b)
                    return true;
            }
        return false;
    }

    int CountNear(const Source &src, const Want *w, int n, int tol, int radius)
    {
        int hits = 0;
        for (int i = 0; i < n; i++)
            hits += NearAt(src, w[i].x, w[i].y, w[i].target, tol, radius) ? 1 : 0;
        return hits;
    }

    Sample At(const Source &src, s32 x, s32 y)
    {
        Sample s = { 0, 0, 0 };
        if (!src.read(src.ctx, x, y, s)) s = { 0, 0, 0 };
        return s;
    }

    static bool ReadPoints(const void *ctx, s32 x, s32 y, Sample &out)
    {
        const PointSamples &p = *(const PointSamples *)ctx;
        for (u32 i = 0; i < p.count; i++)
            if (p.points[i].x == x && p.points[i].y == y)
            {
                out = p.samples[i];
                return true;
            }
        return false;
    }

    Source FromPoints(const PointSamples &p)
    {
        return Source{ &p, ReadPoints };
    }

    static bool ReadWindows(const void *ctx, s32 x, s32 y, Sample &out)
    {
        const Windows &w = *(const Windows *)ctx;
        const int side = 2 * w.radius + 1;
        for (u32 i = 0; i < w.count; i++)
        {
            const s32 dx = x - (w.points[i].x - w.radius), dy = y - (w.points[i].y - w.radius);
            if (dx >= 0 && dy >= 0 && dx < side && dy < side)
            {
                out = w.pixels[(size_t)i * side * side + dy * side + dx];
                return true;
            }
        }
        return false;
    }

    Source FromWindows(const Windows &w)
    {
        return Source{ &w, ReadWindows };
    }

    static bool ReadImage(const void *ctx, s32 x, s32 y, Sample &out)
    {
        const Image &img = *(const Image *)ctx;
        if (x < 0 || y < 0 || x >= img.width || y >= img.height) return false;
        const u8 *p = img.rgb + ((size_t)y * img.width + x) * 3;
        out = { p[0], p[1], p[2] };
        return true;
    }

    Source FromImage(const Image &img)
    {
        return Source{ &img, ReadImage };
    }
}
}
