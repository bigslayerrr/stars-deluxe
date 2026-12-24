#include "Screens/Dialogue.hpp"

#include <array>

#include <3ds.h>

#include "ActionQueue.hpp"
#include "Screens/NoticeStyled.hpp"
#include "Settings.hpp"
#include "UI/Device.hpp"
#include "UI/Layer.hpp"
#include "UI/Record.hpp"
#include "UI/StyleD.hpp"
#include "UI/Theme.hpp"
#include "Widescreen.hpp"

namespace OneScreen
{
    using namespace CTRPluginFramework;
    namespace T = UI::Theme;

    // Stars Deluxe: the game announces a new area with a wide wave banner across the bottom
    // of the top screen. Here it becomes a small tag at the top left, out of the way of the
    // player and of the dialogue box: a gold marker, the place name, and (when the game
    // gives two lines) the second line under it in the secondary colour.
    struct Place { std::string line1, line2; };
    static Place s_place, s_draw;       // plugin thread; under s_lock
    static Mutex s_lock;
    static bool s_dirty = false;
    static bool s_hidden = false;
    static UI::Layer s_layer;
    static constexpr UI::Rect Area = { 10, 10, 200, 46 };
    static bool s_layerStyled = false;      // whose box the layer has
    static volatile bool s_inField = false;

    // Alola Edge and Hau'oli Honeycomb (Screens/NoticeStyled.hpp). The drawing thread's own; times in osGetTime, 0: not running.
    // It keeps the name for the 0.22 s the tag takes to leave after the game stopped drawing its banner.
    static Screens::PlaceView s_view;
    static u64 s_shownMs = 0, s_leaveMs = 0;

    static void StyledPlace(const UI::Surface &fb, const Place &now, bool honey)
    {
        namespace S = Screens;
        const UI::Entrance::Motion motion = UI::StyleD::CurrentMotion();
        const bool still = motion == UI::Entrance::Motion::Off;
        const u64 ms = osGetTime();
        static u32 s_key = 0;
        static bool s_drawn = false;
        if (!now.line1.empty())
        {
            if (s_view.line1 != now.line1 || s_leaveMs != 0) { s_shownMs = ms; s_drawn = false; }
            if (s_view.line2 != now.line2) s_drawn = false;
            s_view = { now.line1, now.line2 };
            s_leaveMs = 0;
        }
        else if (!s_view.line1.empty() && s_leaveMs == 0) s_leaveMs = ms;

        S::PlaceClock clock;
        const auto since = [&](u64 from) { return ms > from ? (float)(ms - from) / 1000.f : 0.f; };
        clock.reduced = motion != UI::Entrance::Motion::Full;
        if (!still) clock.shown = since(s_shownMs);
        // A menu or a battle over the field: gone at once.
        if (s_leaveMs != 0) clock.leaving = still || !s_inField ? 100.f : since(s_leaveMs);
        if (s_view.line1.empty() || S::PlaceGone(clock))
        {
            s_view = S::PlaceView();
            s_leaveMs = 0;
            s_layer.Hide();
            return;
        }
        const u32 key = UI::Design::FontEpoch() * 2u + (honey ? 1u : 0u);
        const bool moving = S::PlaceMoving(clock);
        bool redraw = moving || !s_drawn || key != s_key;
        const UI::Rect box = S::PlaceBox(), had = s_layer.Area();
        if (!s_layerStyled || !s_layer.Matches(fb) || had.x != box.x || had.y != box.y || had.w != box.w || had.h != box.h)
        {
            s_layer.Setup(fb, box, 0, nullptr, 0);
            s_layerStyled = redraw = true;
        }
        if (redraw)
        {
            UI::Canvas canvas = s_layer.Begin();
            if (canvas.Recording()) S::DrawPlace(canvas, s_view, honey, clock);
            s_drawn = !moving;              // once more at rest
            s_key = key;
        }
        s_layer.Present(fb);
    }

    void PlaceBannerUpdate(const std::string &scene)
    {
        const bool host = UI::Record::HostActive() && scene == SceneField;
        Place now;
        s_inField = host;
        if (!host || !PlaceBannerLines(now.line1, now.line2))
            now = Place();
        if (now.line1 != s_place.line1 || now.line2 != s_place.line2)
        {
            s_lock.Lock();
            s_draw = s_place = now;
            s_dirty = true;
            s_lock.Unlock();
        }
        if (host != s_hidden)
        {
            SetPlaceBannerHidden(host);
            s_hidden = host;
        }
    }

    bool PlaceBannerOnScreen(const Screen &screen)
    {
        if (!screen.IsTop)
            return false;
        if (!UI::Record::HostActive())
        {
            s_layer.Hide();
            return false;
        }
        if (!s_lock.TryLock())
        {
            if (GetSettings().uiStyle != UiStyle::Current && UI::Record::HostDrawsSlices())
                StyledPlace(SurfaceFromScreen(screen), s_draw, GetSettings().uiStyle == UiStyle::Honeycomb);
            else if (s_draw.line1.empty())
                s_layer.Hide();
            else
            {
                const UI::Surface fb = SurfaceFromScreen(screen);
                bool fresh = s_dirty;
                if (s_layerStyled || !s_layer.Matches(fb))
                {
                    s_layer.Setup(fb, Area, 0, nullptr, 0);
                    s_layerStyled = false;
                    fresh = true;
                }
                if (fresh)
                {
                    UI::Canvas canvas = s_layer.Begin();
                    if (canvas.Recording())
                    {
                        const bool two = !s_draw.line2.empty();
                        s32 w = T::MeasureText(s_draw.line1, T::TextSize::Small);
                        if (two)
                            w = std::max<s32>(w, T::MeasureText(s_draw.line2, T::TextSize::Small));
                        w = std::min<s32>(w + 46, Area.w);
                        const UI::Rect box = { Area.x, Area.y, w, two ? 44 : 26 };
                        canvas.Shadow(box, 13);
                        canvas.FillRoundRect(box, 13, UI::Rgb(0x0E, 0x1B, 0x2E, 0xB0));
                        canvas.StrokeRoundRect(box, 13, T::SurfaceEdge, 1);
                        // Marker: a gold diamond with a navy centre.
                        const float cx = (float)box.x + 16, cy = (float)box.y + 13;
                        canvas.FillTriangle(cx - 6, cy, cx, cy - 6, cx + 6, cy, T::SunGold);
                        canvas.FillTriangle(cx - 6, cy, cx, cy + 6, cx + 6, cy, T::SunGold);
                        canvas.FillRect(UI::Rect{ (s32)cx - 1, (s32)cy - 1, 3, 3 }, T::SurfaceFill);
                        T::TextStyle text;
                        text.size = T::TextSize::Small;
                        text.color = T::WindowText;
                        T::DrawText(canvas, s_draw.line1, UI::Rect{ box.x + 30, box.y + 5, box.w - 40, 16 }, text);
                        if (two)
                        {
                            text.color = T::Lagoon;
                            T::DrawText(canvas, s_draw.line2, UI::Rect{ box.x + 30, box.y + 23, box.w - 40, 16 }, text);
                        }
                    }
                }
                s_layer.Present(fb);
            }
            s_dirty = false;
            s_lock.Unlock();
        }
        return false;
    }
}
