// UI/Slices.hpp: the battle D slices, placed for the host.
#include "UI/Slices.hpp"
#include "UI/Record.hpp"

#include <algorithm>
#include <cstring>

namespace OneScreen
{
namespace UI
{
namespace Slices
{
    static const Info s_table[] = {
#include "UI/SliceTable.inc"
    };
    static constexpr int TableCount = (int)(sizeof(s_table) / sizeof(s_table[0]));

    int Count(void) { return TableCount; }
    const Info &At(int i) { return s_table[i < 0 ? 0 : i >= TableCount ? TableCount - 1 : i]; }

    const Info *Find(const char *name)
    {
        if (name == nullptr) return nullptr;
        int lo = 0, hi = TableCount - 1;
        while (lo <= hi)
        {
            const int mid = (lo + hi) / 2;
            const int c = std::strcmp(s_table[mid].name, name);
            if (c == 0) return &s_table[mid];
            if (c < 0) lo = mid + 1; else hi = mid - 1;
        }
        return nullptr;
    }

    bool On(const Canvas &canvas)
    {
        return canvas.Recording() && Record::HostDrawsSlices();
    }

    static u8 Alpha(float a)
    {
        return (u8)std::max(0.f, std::min(255.f, a * 255.f + 0.5f));
    }

    bool Draw(Canvas &canvas, const char *name, float x, float y, float alpha, float scale)
    {
        const Info *s = Find(name);
        if (s == nullptr || !On(canvas) || alpha <= 0.f) return false;
        // Scaled about the shape's centre (the PNG's margins scale with it).
        const float cx = x + s->shapeW * 0.5f, cy = y + s->shapeH * 0.5f;
        const float px = cx + (x + s->ox - cx) * scale, py = cy + (y + s->oy - cy) * scale;
        return canvas.DrawSlice(name, SX(px), SY(py), SX(s->pngW * scale), SY(s->pngH * scale),
                                Rect{ 0, 0, s->pngW, s->pngH }, Alpha(alpha));
    }

    bool DrawPart(Canvas &canvas, const char *name, float x, float y, const Rect &src, float alpha)
    {
        const Info *s = Find(name);
        if (s == nullptr || !On(canvas) || alpha <= 0.f || src.Empty()) return false;
        return canvas.DrawSlice(name, SX(x), SY(y), SX((float)src.w), SY((float)src.h), src, Alpha(alpha));
    }

    bool DrawStretched(Canvas &canvas, const char *name, float x, float y, float w, float h, float alpha)
    {
        const Info *s = Find(name);
        if (s == nullptr || !On(canvas) || alpha <= 0.f || w <= 0.f || h <= 0.f) return false;
        // The shape is the PNG less its offset margin: stretch that part onto the rect.
        const Rect src{ -std::min<s32>(0, s->ox), -std::min<s32>(0, s->oy), std::min(s->shapeW, s->pngW), std::min(s->shapeH, s->pngH) };
        return canvas.DrawSlice(name, SX(x), SY(y), SX(w), SY(h), src, Alpha(alpha));
    }

    bool DrawH3(Canvas &canvas, const char *name, float x, float y, float w, s32 capL, s32 capR, float alpha)
    {
        const Info *s = Find(name);
        if (s == nullptr || !On(canvas) || alpha <= 0.f) return false;
        const u8 a = Alpha(alpha);
        const float px = x + s->ox, py = y + s->oy;
        const float pw = w + (s->pngW - s->shapeW);   // the PNG's width at this shape width
        const s32 mid = s->pngW - capL - capR;
        if (mid <= 0 || pw < capL + capR) return Draw(canvas, name, x, y, alpha);
        canvas.DrawSlice(name, SX(px), SY(py), SX((float)capL), SY((float)s->pngH), Rect{ 0, 0, capL, s->pngH }, a);
        canvas.DrawSlice(name, SX(px + capL), SY(py), SX(pw - capL - capR), SY((float)s->pngH), Rect{ capL, 0, mid, s->pngH }, a);
        canvas.DrawSlice(name, SX(px + pw - capR), SY(py), SX((float)capR), SY((float)s->pngH),
                         Rect{ s->pngW - capR, 0, capR, s->pngH }, a);
        return true;
    }
}
}
}
