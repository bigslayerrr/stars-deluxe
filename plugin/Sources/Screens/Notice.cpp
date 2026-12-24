#include "Screens/Notice.hpp"

#include <algorithm>

#include <3ds.h>
#include <CTRPluginFramework.hpp>

#include "Screens/NoticeStyled.hpp"
#include "Settings.hpp"
#include "UI/Device.hpp"
#include "UI/Layer.hpp"
#include "UI/Record.hpp"
#include "UI/StyleD.hpp"
#include "UI/Theme.hpp"
#include "Screens/XMenuGrid.hpp"

namespace OneScreen
{
    using namespace CTRPluginFramework;
    namespace T = UI::Theme;

    struct Notice { std::string text; NoticeKind kind = NoticeKind::Done; unsigned frames = 0; unsigned seq = 0; };
    static Notice s_next;               // set by ShowNotice, under s_lock
    static Notice s_shown;              // the drawing thread's copy
    static Mutex s_lock;
    static UI::Layer s_layer;
    static unsigned s_seq = 0, s_drawnSeq = 0;
    static constexpr UI::Rect Area = ClassicNoticeArea;   // the pill sits at its right end

    void ShowNotice(const std::string &text, NoticeKind kind, unsigned frames)
    {
        if (!UI::Record::HostActive())
        {
            OSD::Notify(text);
            return;
        }
        s_lock.Lock();
        s_next.text = text;
        s_next.kind = kind;
        s_next.frames = frames;
        s_next.seq = ++s_seq;
        s_lock.Unlock();
    }

    // Alola Edge and Hau'oli Honeycomb (Screens/NoticeStyled.hpp). The drawing thread's own; times in osGetTime, 0: not running.
    struct Styled
    {
        Screens::NoticeView view, before;
        u64 shownMs = 0, changedMs = 0, leaveMs = 0;
        bool drawn = false;                 // a picture of `view` is in the layer
        u32 key = 0;                        // what it was drawn with
        void Clear(void) { view = before = Screens::NoticeView(); shownMs = changedMs = leaveMs = 0; drawn = false; }
    };
    static Styled s_styled;
    static bool s_layerStyled = false;      // whose box the layer has

    static float Since(u64 ms, u64 now) { return now > ms ? (float)(now - ms) / 1000.f : 0.f; }

    static volatile bool s_showing = false;
    bool NoticeShowing(void) { return s_showing || s_next.seq != s_shown.seq; }

    // `fresh`: s_shown is new. False once it is off the screen.
    static bool StyledNotice(const UI::Surface &fb, bool fresh, bool up, bool besideMenu, bool honey)
    {
        namespace S = Screens;
        const UI::Entrance::Motion motion = UI::StyleD::CurrentMotion();
        const bool still = motion == UI::Entrance::Motion::Off;
        const u64 now = osGetTime();
        Styled &n = s_styled;
        if (fresh && up)
        {
            // In the last one's place while that stands there, else from the side.
            const bool inPlace = !n.view.text.empty() && n.leaveMs == 0;
            if (inPlace) { n.before = n.view; n.changedMs = now; }
            else { n.before = S::NoticeView(); n.changedMs = 0; n.shownMs = now; }
            n.view = { s_shown.text, s_shown.kind };
            n.leaveMs = 0;
            n.drawn = false;
        }
        if (n.view.text.empty()) { s_layer.Hide(); return false; }
        if (!up && n.leaveMs == 0) n.leaveMs = now;

        S::NoticeClock clock;
        clock.reduced = motion != UI::Entrance::Motion::Full;
        clock.turn = Since(n.shownMs, now);
        if (!still)
        {
            clock.shown = Since(n.shownMs, now);
            if (n.changedMs != 0) clock.changed = Since(n.changedMs, now);
        }
        if (n.leaveMs != 0) clock.leaving = still ? 100.f : Since(n.leaveMs, now);
        if (S::NoticeGone(clock)) { n.Clear(); s_layer.Hide(); return false; }

        const u32 key = UI::Design::FontEpoch() * 8u + (besideMenu ? 1u : 0u) + (honey ? 2u : 0u);
        const bool moving = S::NoticeMoving(n.view, clock);
        bool redraw = moving || !n.drawn || key != n.key;
        const UI::Rect box = S::NoticeBox();
        const UI::Rect had = s_layer.Area();
        if (!s_layerStyled || !s_layer.Matches(fb) || had.x != box.x || had.y != box.y || had.w != box.w || had.h != box.h)
        {
            s_layer.Setup(fb, box, 0, nullptr, 0);
            s_layerStyled = redraw = true;
        }
        if (redraw)
        {
            UI::Canvas canvas = s_layer.Begin();
            if (canvas.Recording()) S::DrawNotice(canvas, n.view, n.before.text.empty() ? nullptr : &n.before, besideMenu, honey, clock);
            n.drawn = !moving;          // once more at rest
            n.key = key;
        }
        s_layer.SetLevel(1);
        s_layer.Present(fb);
        return true;
    }

    bool NoticeOnScreen(const Screen &screen)
    {
        if (!screen.IsTop)
            return false;
        if (!UI::Record::HostActive())
        {
            s_styled.Clear();
            s_layer.Hide();
            return false;
        }
        s_lock.Lock();
        const bool fresh = s_next.seq != s_shown.seq;
        if (fresh)
            s_shown = s_next;
        s_lock.Unlock();
        const bool up = s_shown.frames != 0 && !s_shown.text.empty();
        if (GetSettings().uiStyle != UiStyle::Current && UI::Record::HostDrawsSlices())
        {
            if (up) s_shown.frames--;
            s_showing = StyledNotice(SurfaceFromScreen(screen), fresh, up, XMenuShownNow() && XMenuDocked(), GetSettings().uiStyle == UiStyle::Honeycomb);
            s_drawnSeq = 0;
            return false;
        }
        s_styled.Clear();
        s_showing = up;
        if (!s_showing)
        {
            s_layer.Hide();
            return false;
        }
        s_shown.frames--;
        const UI::Surface fb = SurfaceFromScreen(screen);
        static bool s_wasBesideMenu = false;
        const bool besideMenu = XMenuShownNow() && XMenuDocked();
        bool redraw = fresh || s_drawnSeq != s_shown.seq || besideMenu != s_wasBesideMenu;
        s_wasBesideMenu = besideMenu;
        if (s_layerStyled || !s_layer.Matches(fb))
        {
            s_layer.Setup(fb, Area, 0, nullptr, 0);
            s_layerStyled = false;
            redraw = true;
        }
        if (redraw)
        {
            UI::Canvas canvas = s_layer.Begin();
            if (canvas.Recording())
            {
                // With the X menu's dock up (after saving from it), left of the dock instead of
                // over its first row, and inside the layer: a long line is cut at its end, not its start.
                const s32 right = XMenuShownNow() && XMenuDocked() ? XMenuActiveArea().x - 6 : Area.Right();
                const UI::Rect box = ClassicNoticeBox(T::MeasureText(s_shown.text, T::TextSize::Small), right);
                canvas.Shadow(box, 13);
                canvas.FillRoundRect(box, 13, UI::Rgb(0x0E, 0x1B, 0x2E, 0xC8));
                canvas.StrokeRoundRect(box, 13, T::SurfaceEdge, 1);
                // A dot: gold while it works, lagoon when done, coral for a problem.
                const UI::Color dot = s_shown.kind == NoticeKind::Busy ? T::SunGold
                                      : s_shown.kind == NoticeKind::Done ? T::Lagoon : T::Coral;
                canvas.FillRoundRect(UI::Rect{ box.x + 10, box.y + 8, 10, 10 }, 5, dot);
                T::TextStyle text;
                text.size = T::TextSize::Small;
                text.color = T::WindowText;
                T::DrawText(canvas, s_shown.text, UI::Rect{ box.x + 26, box.y + 5, box.w - 34, 16 }, text);
            }
            s_drawnSeq = s_shown.seq;
        }
        s_layer.SetLevel(1);
        s_layer.Present(fb);
        return false;
    }
}
