#pragma once
// Synthetic screens drawn at the game's 1x layout, rendered the way an emulator
// does at a higher internal resolution, optionally texture-filtered, and read back at 1x (box or
// bilinear), plus RGB565 and a darker GPU. Shared by screen_match_test and scaled_checks_test.
#include "ScreenMatch.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <string>
#include <vector>

namespace Scaled
{
using namespace OneScreen;

// --- The pipeline ----------------------------------------------------------------------------

struct Rect { int x0, y0, x1, y1; Sample c; };   // inclusive, at 1x

struct Img
{
    int w = 0, h = 0;
    std::vector<float> px;   // r, g, b
    Img(int W, int H) : w(W), h(H), px((size_t)W * H * 3, 0.f) {}
    float *At(int x, int y) { return &px[((size_t)y * w + x) * 3]; }
};

// The game's screen drawn at scale n (each 1x pixel an n x n block: what the GPU rasterises).
static Img Render(int w, int h, Sample bg, const std::vector<Rect> &rects, int n)
{
    Img img(w * n, h * n);
    for (int y = 0; y < img.h; y++)
        for (int x = 0; x < img.w; x++)
        {
            Sample c = bg;
            for (const Rect &r : rects)
                if (x / n >= r.x0 && x / n <= r.x1 && y / n >= r.y0 && y / n <= r.y1) c = r.c;
            float *p = img.At(x, y);
            p[0] = c.r; p[1] = c.g; p[2] = c.b;
        }
    return img;
}

// A linear texture filter on the UI: each edge is smoothed over about one 1x pixel (a box of
// n + 1 scaled pixels).
static Img Filter(const Img &in, int n)
{
    Img out(in.w, in.h);
    const int r = (n + 1) / 2;
    for (int y = 0; y < in.h; y++)
        for (int x = 0; x < in.w; x++)
        {
            float s[3] = { 0, 0, 0 };
            int k = 0;
            for (int dy = -r; dy <= r; dy++)
                for (int dx = -r; dx <= r; dx++)
                {
                    const int xx = std::min(in.w - 1, std::max(0, x + dx)), yy = std::min(in.h - 1, std::max(0, y + dy));
                    const float *p = const_cast<Img &>(in).At(xx, yy);
                    s[0] += p[0]; s[1] += p[1]; s[2] += p[2]; k++;
                }
            float *o = out.At(x, y);
            o[0] = s[0] / k; o[1] = s[1] / k; o[2] = s[2] / k;
        }
    return out;
}

enum class Down { Box, Bilinear };

// Back to 1x as the plugin reads it: box average, or bilinear at a slightly shifted centre (a
// blit that doesn't land on block centres: half a scaled pixel off).
static std::vector<u8> Downscale(const Img &in, int n, Down mode, int w, int h, bool rgb565, float gain)
{
    std::vector<u8> out((size_t)w * h * 3);
    Img &src = const_cast<Img &>(in);
    for (int y = 0; y < h; y++)
        for (int x = 0; x < w; x++)
        {
            float c[3] = { 0, 0, 0 };
            if (mode == Down::Box || n == 1)
            {
                for (int dy = 0; dy < n; dy++)
                    for (int dx = 0; dx < n; dx++)
                        for (int i = 0; i < 3; i++) c[i] += src.At(x * n + dx, y * n + dy)[i];
                for (float &v : c) v /= (float)(n * n);
            }
            else
            {
                const float fx = x * n + 0.5f * n - 0.5f + 0.5f, fy = y * n + 0.5f * n - 0.5f + 0.5f;
                const int x0 = std::min(src.w - 2, (int)std::floor(fx)), y0 = std::min(src.h - 2, (int)std::floor(fy));
                const float ax = fx - x0, ay = fy - y0;
                for (int i = 0; i < 3; i++)
                    c[i] = (src.At(x0, y0)[i] * (1 - ax) + src.At(x0 + 1, y0)[i] * ax) * (1 - ay)
                         + (src.At(x0, y0 + 1)[i] * (1 - ax) + src.At(x0 + 1, y0 + 1)[i] * ax) * ay;
            }
            for (int i = 0; i < 3; i++)
            {
                int v = (int)std::lround(c[i] * gain);
                v = std::min(255, std::max(0, v));
                if (rgb565)
                {
                    const int bits = i == 1 ? 6 : 5, levels = (1 << bits) - 1;
                    v = (int)std::lround(std::lround(v * levels / 255.f) * 255.f / levels);
                }
                out[((size_t)y * w + x) * 3 + i] = (u8)v;
            }
        }
    return out;
}

struct Variant
{
    int n;
    bool filter;
    Down down;
    bool rgb565;
    float gain;
    std::string Name() const
    {
        char b[80];
        std::snprintf(b, sizeof b, "%dx%s%s%s%s", n, filter ? " linear-filter" : "",
                      n > 1 ? (down == Down::Box ? " box" : " bilinear") : "", rgb565 ? " rgb565" : "",
                      gain < 1.f ? " darker" : "");
        return b;
    }
};

static std::vector<Variant> Variants()
{
    std::vector<Variant> v;
    for (int n : { 1, 2, 3 })
        for (bool f : { false, true })
            for (Down d : { Down::Box, Down::Bilinear })
            {
                if (n == 1 && d == Down::Bilinear) continue;
                v.push_back({ n, f, d, false, 1.f });
            }
    v.push_back({ 3, true, Down::Bilinear, true, 1.f });
    v.push_back({ 2, true, Down::Box, false, 0.9f });   // a GPU that shades the UI ~10% darker
    v.push_back({ 1, false, Down::Box, true, 1.f });
    return v;
}

struct Screen1x
{
    std::vector<u8> rgb;
    Match::Image img;
    Match::Source src;
};

static Screen1x Make(int w, int h, Sample bg, const std::vector<Rect> &rects, const Variant &v)
{
    Img big = Render(w, h, bg, rects, v.n);
    if (v.filter) big = Filter(big, v.n);
    Screen1x s;
    s.rgb = Downscale(big, v.n, v.down, w, h, v.rgb565, v.gain);
    s.img = Match::Image{ w, h, s.rgb.data() };
    s.src = Match::FromImage(s.img);
    return s;
}

}
