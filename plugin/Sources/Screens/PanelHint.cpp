#include "Screens/PanelHint.hpp"

#include "AutoPanel.hpp"
#include "Buttons.hpp"
#include "Cursor.hpp"
#include "Panel.hpp"
#include "Screens/PromptTaps.hpp"
#include "UI/Record.hpp"
#include "UI/Theme.hpp"

namespace OneScreen
{
    using namespace CTRPluginFramework;

    static const u32 Owner = 1u << 26;          // CursorHideTouch
    static bool s_takes = false;
    bool PanelHintTakesTaps(void) { return s_takes; }

    void PanelHintUpdate(bool allowed, std::vector<std::string> &log)
    {
        static TapGuard s_guard;
        static bool s_was = false;
        static u32 s_after = 0;                 // frames the game still gets no touch: the window may come up under a double tap
        const bool can = allowed && UI::Record::HostTapsOnPicture() && GetPanelMode() == PanelMode::Off && !InputModalBlocks();
        UI::Rect at{ 0, 0, 0, 0 };
        s_takes = can && UI::Record::PanelLine(UI::Theme::FormatPromptText("L+R"), at);
        if (s_takes) s_after = 24;
        else if (s_after > 0) s_after--;
        CursorHideTouch(Owner, s_takes || s_after > 0);
        u32 tx = 0, ty = 0;
        const bool touching = CaptureRealTouch(tx, ty), began = touching && !s_was;
        s_was = touching;
        if (!s_takes) { s_guard.Forget(); return; }
        // A line that has just come up isn't what the finger was for.
        const bool settled = s_guard.Settled((u32)(at.x & 0xFFFF) | (u32)at.y << 16, (u32)osGetTime());
        if (!settled || !began) return;
        float fx, fy;
        TouchToLayer(tx, ty, fx, fy);
        if (fx < (float)at.x || fx >= (float)at.Right() || fy < (float)at.y || fy >= (float)at.Bottom()) return;
        CyclePanelMode();
        AutoPanelManualOverride();
        log.push_back("panel: opened by a tap on its L+R line");
    }
}
