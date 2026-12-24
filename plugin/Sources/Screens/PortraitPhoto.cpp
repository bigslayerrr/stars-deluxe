#include "Screens/Dialogue.hpp"

#include <algorithm>
#include <vector>

#include "AutoPanel.hpp"
#include "Buttons.hpp"
#include "Cursor.hpp"
#include "Panel.hpp"
#include "Screens/AnswerTap.hpp"
#include "Screens/PortraitPhotoStyled.hpp"
#include "Screens/PromptTaps.hpp"
#include "Settings.hpp"
#include "UI/Assets.hpp"
#include "UI/Design.hpp"
#include "UI/Device.hpp"
#include "UI/GameAssets.hpp"
#include "UI/Layer.hpp"
#include "UI/Record.hpp"
#include "UI/ScreenBuffer.hpp"
#include "UI/Theme.hpp"
#include "Widescreen.hpp"

// Taking the Trainer Passport's photo (Screens/PortraitPhotoStyled.hpp). The game's own screen keeps running: every button
// goes to it, and the step, the question and its cursor are read from it.
namespace OneScreen
{
    using namespace CTRPluginFramework;
    using Screens::PhotoStep;
    using Screens::PhotoView;

    static constexpr const char *ScenePhoto = "TrainerPhoto";
    static constexpr const char *Owner = "portrait-photo";
    static constexpr u32 TouchOwner = 1u << 19;     // CursorHideTouch (BattleTree has 1 << 18)

    static Mutex s_lock;
    static PhotoView s_draw, s_was;                 // under s_lock
    static u32 s_shownMs = 0, s_stepMs = 0;         // under s_lock (osGetTime)
    static bool s_dirty = false;                    // under s_lock
    static volatile bool s_up = false;              // something of ours shows, or fades out
    static bool s_takesTaps = false;
    static bool s_broken = false;                   // a whole visit went by without a step that could be read
    static Screens::PhotoVisit s_visit;
    static AnswerTap s_answer;

    static bool CanDraw(void)
    {
        return UI::Record::HostActive() && GetSettings().uiStyle != UiStyle::Current && UI::Record::HostDrawsSlices() && Screens::PhotoStripFits();
    }
    static std::vector<std::string> GameLines(void)
    {
        const UI::GameAssets *assets = UI::GetGameAssets();
        return assets != nullptr ? assets->photoLines : std::vector<std::string>();
    }
    bool PortraitPhotoWorks(void) { return !s_broken && CanDraw() && !GameLines().empty(); }
    bool PortraitPhotoTakesTaps(void) { return s_takesTaps; }

    static void Show(const PhotoView &now)
    {
        s_lock.Lock();
        if (!(now == s_draw))
        {
            const auto strip = [](const PhotoView &v) { return v.step == PhotoStep::Pose || v.step == PhotoStep::Aim; };
            const u32 ms = (u32)osGetTime();
            if (now.step != s_draw.step)
            {
                s_was = s_draw;
                if (strip(now) && strip(s_draw)) s_stepMs = ms;
                else s_shownMs = ms;
            }
            s_draw = now;
            s_dirty = true;
        }
        s_lock.Unlock();
    }

    // The gold button is A, Back is B; an answer moves the game's cursor there first.
    static void Taps(bool on, const PhotoView &v)
    {
        static TapGuard s_guard;
        static bool s_touched = false;
        static u32 s_after = 0;
        const bool take = on && UI::Record::HostTapsOnPicture() && GetPanelMode() == PanelMode::Off;
        if (take) s_after = 12;
        else if (s_after > 0) s_after--;
        s_takesTaps = take;
        CursorHideTouch(TouchOwner, take || s_after > 0);
        u32 tx = 0, ty = 0;
        const bool touching = CaptureRealTouch(tx, ty), began = touching && !s_touched;
        s_touched = touching;
        if (!take) { s_guard.Forget(); s_answer.Cancel(); return; }
        const bool settled = s_guard.Settled(TapGuard::Of(v.text, (u32)v.step + 1), (u32)osGetTime());
        if (s_answer.Active())
        {
            PressAnswer(s_answer.Step(v.step == PhotoStep::Ask, v.cursor, 2));
            return;
        }
        if (!settled || !began) return;
        float x = 0.f, y = 0.f;
        TouchToLayer(tx, ty, x, y);
        const Screens::PhotoTap tap = Screens::PhotoTapAt(v, x, y);
        if (tap.answer >= 0) s_answer.Start(tap.answer, true);
        else if (tap.button) ButtonsPress(tap.key == UI::Theme::Button::A ? (u32)Key::A : (u32)Key::B, 3);
    }

    void PortraitPhotoUpdate(const std::string &scene, std::vector<std::string> &log)
    {
        static bool s_in = false;
        const bool in = scene == ScenePhoto && CanDraw() && !GameLines().empty();
        SetPhotoScreenCapture(in);
        if (in != s_in)
        {
            if (!in && !s_visit.EverRead() && s_visit.NeedsWindow()) s_broken = true;
            s_visit.Begin();
            s_in = in;
        }
        if (!in)
        {
            // Goes with the scene.
            AutoPanelSetPhoto(false);
            s_lock.Lock();
            s_draw = s_was = PhotoView();
            s_lock.Unlock();
            s_up = false;
            Taps(false, PhotoView());
            return;
        }
        UI::RequestAssets();
        std::vector<std::string> shown, answers;
        int cursor = -1;
        PhotoScreenTexts(shown);
        if (!FieldChoices(answers, cursor)) ButtonChoices(answers, cursor);
        const bool was = s_visit.NeedsWindow();
        const PhotoStep before = s_visit.View().step;
        s_visit.Frame(Screens::PhotoViewOf(shown, GameLines(), answers, cursor));
        const bool window = s_visit.NeedsWindow();
        if (window && !was)
        {
            // What the game showed instead, to find out why.
            std::string line = "photo screen: no step to read, the corner window is back. Texts:";
            for (const std::string &s : shown) line += " \"" + s + "\"";
            line += " answers:";
            for (const std::string &s : answers) line += " \"" + s + "\"";
            log.push_back(line + " cursor " + std::to_string(cursor));
        }
        const PhotoView &v = s_visit.View();
        if (v.step != before) log.push_back("photo screen: step " + std::to_string((int)v.step));
        AutoPanelSetPhoto(!window);
        Show(v);
        s_up = true;
        Taps(v.step != PhotoStep::None && v.step != PhotoStep::Saved, v);
    }

    bool PortraitPhotoOnScreen(const Screen &screen)
    {
        static UI::Layer s_layer;
        if (!screen.IsTop) return false;
        if (!s_up)
        {
            s_layer.Hide();
            UI::ScreenBuffer::GiveBack(Owner);
            return false;
        }
        if (s_lock.TryLock()) return false;     // busy: the next frame
        bool fresh = false;
        u8 *pixels = UI::ScreenBuffer::Borrow(Owner, fresh);
        if (pixels != nullptr)
        {
            static u32 s_look = 0;
            static bool s_moved = false;
            const UI::Surface fb = SurfaceFromScreen(screen);
            Screens::PhotoClock clock;
            if (GetSettings().menuMotion != 2)
            {
                const u32 now = (u32)osGetTime();
                clock.shown = (float)(now - s_shownMs) / 1000.f;
                clock.stepped = (float)(now - s_stepMs) / 1000.f;
            }
            const bool moving = Screens::PhotoMoving(clock);
            const u32 look = (u32)GetSettings().uiStyle | UI::Design::FontEpoch() << 3 | (u32)(UI::Design::PictureLeft() * 8.f + 8000.f) << 12
                             | (UI::Theme::UsingGameFont() ? 4u : 0u);
            const bool set = fresh || look != s_look || !s_layer.Matches(fb);
            if (s_draw.step == PhotoStep::None && !moving) s_layer.Hide();
            else if (!set || s_layer.Setup(fb, Screens::PhotoBox(), 0, pixels, UI::ScreenBuffer::Bytes))
            {
                if (set || s_dirty || moving || s_moved)
                {
                    UI::Canvas canvas = s_layer.Begin();
                    if (canvas.Recording()) Screens::DrawPhoto(canvas, s_draw, s_was, GetSettings().uiStyle == UiStyle::Honeycomb, clock);
                }
                s_layer.Present(fb);
                s_look = look;
            }
            s_moved = moving;
            s_dirty = false;
        }
        s_lock.Unlock();
        return false;
    }
}
