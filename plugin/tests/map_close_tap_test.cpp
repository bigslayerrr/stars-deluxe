// "B Close" on the Rotom map, on every picture shape: on the host's panel, and the place kept from the
// game is where the chip is drawn. The touch hook's KeptOut is cut from Cursor.cpp. Then the tap Map.cpp reads (MapCloseTap::Tap).
#include "taps_host.hpp"

#include "Screens/MapCloseTap.hpp"
#include "UI/Layer.hpp"

using namespace OneScreen;
#include "build/map_keep.inc"

// The tap, as Map.cpp steps it once a frame: `frames` frames of a finger at (x, y) (x < 0: none), the taps seen.
static int Steps(MapCloseTap::Tap &tap, const UI::Rect &r, bool up, int frames, int x, int y)
{
    int taps = 0;
    for (int i = 0; i < frames; i++)
        taps += tap.Step(up, x >= 0, x < 0 ? 0 : x, x < 0 ? 0 : y, r) ? 1 : 0;
    return taps;
}

static void TapChecks(void)
{
    const int Lift = ListDrag::LiftFrames;
    for (bool styled : { false, true })
    {
        s_where = styled ? "tap, styled" : "tap, Current";
        const UI::Rect r = MapCloseTap::OnTouchScreen(styled);
        const int ix = r.x + r.w / 2, iy = r.y + r.h / 2, ox = 20, oy = 200;
        {   // Begun and lifted on it: one tap, at the lift.
            MapCloseTap::Tap t;
            CHECK(Steps(t, r, true, 4, -1, 0) == 0);
            CHECK(Steps(t, r, true, 5, ix, iy) == 0);
            CHECK(Steps(t, r, true, Lift - 1, -1, 0) == 0);
            CHECK(Steps(t, r, true, 1, -1, 0) == 1);
            CHECK(Steps(t, r, true, 10, -1, 0) == 0);
            // A gap shorter than a lift is a bad reading, not a second tap.
            CHECK(Steps(t, r, true, 3, ix, iy) + Steps(t, r, true, Lift - 1, -1, 0) + Steps(t, r, true, 3, ix, iy) == 0);
            CHECK(Steps(t, r, true, Lift, -1, 0) == 1);
        }
        {   // Begun beside it, lifted on it; begun on it, lifted beside it: none. Off and back on: begun and lifted on it.
            MapCloseTap::Tap t;
            CHECK(Steps(t, r, true, 4, -1, 0) == 0);
            CHECK(Steps(t, r, true, 3, ox, oy) + Steps(t, r, true, 3, ix, iy) + Steps(t, r, true, Lift, -1, 0) == 0);
            CHECK(Steps(t, r, true, 3, ix, iy) + Steps(t, r, true, 3, ox, oy) + Steps(t, r, true, Lift, -1, 0) == 0);
            CHECK(Steps(t, r, true, 3, ix, iy) + Steps(t, r, true, 3, ox, oy) + Steps(t, r, true, 3, ix, iy) + Steps(t, r, true, Lift, -1, 0) == 1);
            CHECK(Steps(t, r, true, 3, r.x - 1, iy) + Steps(t, r, true, Lift, -1, 0) == 0);
            CHECK(Steps(t, r, true, 3, r.x, r.y) + Steps(t, r, true, Lift, -1, 0) == 1);
        }
        {   // A finger already down when the chip comes up (the X menu's tile, a hand resting there) isn't one; the next is.
            MapCloseTap::Tap t;
            CHECK(Steps(t, r, false, 5, ix, iy) + Steps(t, r, true, 5, ix, iy) + Steps(t, r, true, Lift, -1, 0) == 0);
            CHECK(Steps(t, r, true, 2, ix, iy) + Steps(t, r, true, Lift, -1, 0) == 1);
        }
        {   // Nor one that lands in the frame it comes up.
            MapCloseTap::Tap t;
            CHECK(Steps(t, r, false, 5, -1, 0) + Steps(t, r, true, 3, ix, iy) + Steps(t, r, true, Lift, -1, 0) == 0);
        }
        {   // Nor one the chip went away under, nor one while it isn't up.
            MapCloseTap::Tap t;
            CHECK(Steps(t, r, true, 4, -1, 0) + Steps(t, r, true, 3, ix, iy) + Steps(t, r, false, 1, ix, iy) + Steps(t, r, false, Lift, -1, 0) == 0);
            CHECK(Steps(t, r, false, 3, ix, iy) + Steps(t, r, false, Lift, -1, 0) == 0);
        }
    }
}

int main()
{
    UI::Record::Init();
    HostFlags(Touching);
    s_stubBusy = false;
    for (int look = 0; look < 3; look++)
        for (float aspect : { 5.f / 3.f, 1.6f, 16.f / 9.f, 2.f, 20.f / 9.f, 21.f / 9.f })
        {
            Look(look, 0);
            s_where += ", " + std::to_string(aspect);
            UI::Design::SetPictureAspect(aspect);
            // The host (native.cpp apply_panel, stars_overlay.cpp): from the picture's rectangle, 1080 high.
            // The map open makes it panel 3 (main.cpp, PanelSetCenterLarge): in the middle across.
            const float w = 1080.f * aspect, bh = 1080.f * 4.f / 5.f, bw = bh * 4.f / 3.f, margin = 40.f, bx = (w - bw) / 2.f, by = margin;
            const bool styled = look != 0;
            const UI::Surface fb = SurfaceFromScreen(CTRPluginFramework::Screen());
            UI::Layer layer;
            layer.Setup(fb, MapCloseTap::LayerBox(styled), 0, nullptr, 0);
            std::vector<UI::Theme::PromptHit> hits;
            UI::Theme::CapturePrompts(&hits);
            { UI::Canvas canvas = layer.Begin(); CHECK(canvas.Recording()); MapCloseTap::Draw(canvas, styled); }
            UI::Theme::CapturePrompts(nullptr);
            layer.Present(fb);
            CHECK(hits.size() == 1 && hits[0].button == Btn::B);
            if (hits.empty()) continue;
            // Layer px to picture px, then to the panel's 320 x 240, as the host does it.
            const UI::Rect h = hits[0].r, k = MapCloseTap::OnTouchScreen(styled);
            const auto px = [&](float x) { return (x + UI::Design::Left) * 4.5f - UI::Design::PictureLeft(); };
            const float x0 = px((float)h.x), x1 = px((float)h.Right()), y0 = (float)h.y * 4.5f, y1 = (float)h.Bottom() * 4.5f;
            CHECK(x0 >= bx && x1 <= bx + bw && y0 >= by && y1 <= by + bh);
            const float tx0 = (x0 - bx) / bw * 320.f, tx1 = (x1 - bx) / bw * 320.f, ty0 = (y0 - by) / bh * 240.f, ty1 = (y1 - by) / bh * 240.f;
            CHECK(tx0 >= (float)k.x - 0.5f && ty0 >= (float)k.y - 0.5f && tx1 <= (float)k.Right() + 0.5f && ty1 <= (float)k.Bottom() + 0.5f);
            CHECK(k.w < 130 && k.h < 40 && k.Right() <= 320 && k.y >= 0);
            if (styled)     // the styled hint's place: centred, above the map's window (which takes the game's taps)
                CHECK(k.x + k.w / 2 >= 159 && k.x + k.w / 2 <= 161 && k.Bottom() <= (int)Screens::MapTouch.y);
            else            // Classic: the map's top right
                CHECK(k.x >= 190);
            if (aspect == 16.f / 9.f) std::printf("  look %d: %d,%d %dx%d of 320x240\n", look, k.x, k.y, k.w, k.h);
            // The hook: begun on it, kept until lifted, wherever it goes; begun beside it, the game's.
            s_keepAt = (u32)k.x | (u32)k.y << 16; s_keepSize = (u32)k.w | (u32)k.h << 16;
            const u32 mx = (u32)(k.x + k.w / 2), my = (u32)(k.y + k.h / 2);
            CHECK(KeptOut(true, mx, my) && KeptOut(true, 20, 200) && !KeptOut(false, 0, 0));
            CHECK(!KeptOut(true, 20, 200) && !KeptOut(true, mx, my) && !KeptOut(false, 0, 0));
            s_keepSize = 0;
            CHECK(!KeptOut(true, mx, my) && !KeptOut(false, 0, 0));
        }
    TapChecks();
    std::printf("map_close_tap_test: %d checks, %d failed\n", s_checks, s_failures);
    return s_failures != 0;
}
