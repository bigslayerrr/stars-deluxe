#pragma once

#include <string>

#include "UI/Raster.hpp"

namespace CTRPluginFramework { class Screen; }

namespace OneScreen
{
    // Stars Deluxe: short notices ("Saving...", "Saved") as an HD glass pill at the top right
    // of the top screen while the host draws; the plugin framework's pixel OSD otherwise.
    // Any thread. A new notice replaces the one showing.
    enum class NoticeKind { Busy, Done, Problem };
    void ShowNotice(const std::string &text, NoticeKind kind = NoticeKind::Done, unsigned frames = 120);
    bool NoticeOnScreen(const CTRPluginFramework::Screen &screen);   // OSD callback
    // A notice is up (or about to be): the top right is taken (Rotom's badge waits).
    bool NoticeShowing(void);

    // Classic: the notice's layer at the top right, clear of the place tag (top left) and the dialogue box (bottom).
    constexpr UI::Rect ClassicNoticeArea = { 8, 8, 388, 28 };
    // Classic: the box for a text `textW` px wide (Theme::MeasureText, Small) whose right end is at `right` (the
    // layer's, or beside the X menu's dock that dock's left - 6). As wide as the text needs (+36: the dot and the
    // ends), but never past the layer's left edge: the text, from box.x + 26 in box.w - 34, is cut with "..." at its
    // end, never at its start.
    inline UI::Rect ClassicNoticeBox(UI::s32 textW, UI::s32 right)
    {
        UI::s32 w = textW + 36;
        if (w > ClassicNoticeArea.w) w = ClassicNoticeArea.w;
        if (w > right - ClassicNoticeArea.x) w = right - ClassicNoticeArea.x;
        return UI::Rect{ right - w, ClassicNoticeArea.y, w, 26 };
    }
}
