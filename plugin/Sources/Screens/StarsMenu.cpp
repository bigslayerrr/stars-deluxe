#include "Screens/StarsMenu.hpp"

#include <3ds.h>

#include "Buttons.hpp"
#include "Cursor.hpp"
#include "InputCapture.hpp"
#include "Lang.hpp"
#include "Screens/ListDrag.hpp"
#include "Screens/SettingsMenuView.hpp"
#include "Settings.hpp"
#include "UI/Device.hpp"
#include "UI/Layer.hpp"
#include "UI/Record.hpp"
#include "UI/Theme.hpp"

namespace OneScreen
{
    using namespace CTRPluginFramework;
    namespace SM = SettingsMenu;

    static constexpr UI::Rect Area = { 0, 0, 400, 240 };
    static constexpr u32 TouchOwner = 1u << 24;   // CursorHideTouch (KisekaeScreen has 1 << 23; it shared 8192 with the shop, which cleared it every frame)
    static constexpr u32 KeyUp = KEY_DUP | KEY_CPAD_UP, KeyDown = KEY_DDOWN | KEY_CPAD_DOWN;
    static constexpr u32 KeyLeft = KEY_DLEFT | KEY_CPAD_LEFT, KeyRight = KEY_DRIGHT | KEY_CPAD_RIGHT;

    static bool s_open = false, s_dirty = true;
    static ListDrag s_drag;
    static int s_pendingQuick = -1;
    // Select opens this menu (on the plugin menu's own key check) and closes it (here, from the frame's new presses). The two
    // look at different moments, so the press that opened it was often still a new one here and closed it at once.
    static constexpr int OwnPressFrames = 10;
    static constexpr u32 OwnCloseMs = 150;
    static int s_ownPress = 0;                      // above 0: Select is still the press that opened the menu
    static bool s_ownSeen = false;                  // that press has been seen down here
    static u32 s_selectClosedMs = 0;                // when Select last closed it (0: not since the last opening)
    static UI::Layer s_layer;
    static constexpr u32 ResetRestMs = 450;
    static bool s_resetAsked = false;               // Quick Reset Now was pressed or tapped once, and nothing else since
    static u32 s_resetAskMs = 0;                    // when it last was
    static SM::View s_view;
    // The footer's chips as last drawn (drawing thread writes, StarsMenuFrame reads).
    static Mutex s_hitLock;
    static std::vector<UI::Theme::PromptHit> s_hits;

    static bool AndroidShape(void) { return UI::Record::HostOffersShape(); }

    // The values and lists from the settings in use (after every change: a setter may adjust more).
    static void Refresh(void)
    {
        const Settings &s = GetSettings();
        s_view.look = UI::MenuKit::FromSetting((u8)s.uiStyle);
        s_view.motion = s.menuMotion > 2 ? 0 : s.menuMotion;   // 0 full, 1 reduced, 2 off
        const std::vector<SM::Tab> tabs = SM::Tabs(SM::Menu::Stars);
        s_view.items = SM::Items(SM::Menu::Stars, tabs[s_view.st.tab], AndroidShape());
        for (int r = 0; r < (int)SM::Row::Count; r++) s_view.values[r] = SM::Get(s, (SM::Row)r);
        const int lang = SM::LanguageIndex(s.language);
        s_view.language = lang < 0 ? 0 : lang;
        s_view.saveCombo = s.saveKey ? KeysToString(s.saveKey) : "";
        s_view.pcCombo = s.pcKey ? KeysToString(s.pcKey) : "";
        s_view.photoCombo = s.photoKey ? KeysToString(s.photoKey) : "";
        s_dirty = true;
    }

    static void Close(void)
    {
        s_open = false;
        s_layer.Hide();
        CursorHideTouch(TouchOwner, false);
        InputModalClose();
    }

    static bool OnReset(void)
    {
        return SM::Tabs(SM::Menu::Stars)[(size_t)s_view.st.tab] == SM::Tab::Quick && s_view.st.sel == (int)SM::Quick::ResetNow;
    }

    // Quick Reset Now drops all since the last save, and there is no question after it. So its first A or tap only asks (the help
    // card says so), and the next one does it, unless it comes right behind the last: a double press or tap.
    static bool ResetConfirmed(void)
    {
        const u32 now = (u32)osGetTime();
        const bool sure = s_resetAsked && now - s_resetAskMs > ResetRestMs;
        s_resetAsked = !sure;
        s_resetAskMs = now;
        return sure;
    }

    void StarsMenuOpen(bool bySelect)
    {
        if (s_open || !SD_SETTINGS_MENU) return;
        // The other way round: the press that closed it doesn't open it again.
        if (bySelect && s_selectClosedMs != 0 && (u32)osGetTime() - s_selectClosedMs < OwnCloseMs) return;
        s_selectClosedMs = 0;
        s_ownPress = bySelect ? OwnPressFrames : 0;
        s_ownSeen = false;
        s_open = true;
        s_resetAsked = false;
        s_drag.Reset();
        s_view = SM::View();
        s_view.st.menu = SM::Menu::Stars;
        s_view.st.tab = 0;
        s_view.openS = s_view.cursorS = 0.f;   // the entrance plays from here
        Refresh();
        SM::EnterTab(s_view.st, s_view.items);
        InputModalOpen();   // whatever is under this screen gets nothing until it closes
        CursorHideTouch(TouchOwner, true);
    }

    bool StarsMenuShowing(void) { return s_open; }

    static std::string Apply(const SM::Result &r)
    {
        switch (r.did)
        {
        case SM::Did::Nothing: return "";
        case SM::Did::Moved: s_dirty = true; return "";
        case SM::Did::TabChanged: Refresh(); SM::EnterTab(s_view.st, s_view.items); return "";
        case SM::Did::Close: Close(); return "stars menu: closed";
        case SM::Did::Changed:
            if (SM::g_apply) SM::g_apply(r.row, r.value);
            Refresh();
            return std::string("stars menu: ") + SM::Def(r.row).id + " -> " + SM::Def(r.row).values[r.value];
        case SM::Did::Picked:
        {
            const SM::Tab tab = SM::Tabs(SM::Menu::Stars)[s_view.st.tab];
            if (tab == SM::Tab::Language)
            {
                if (SM::g_language) SM::g_language(r.value);
                Refresh();
                return std::string("stars menu: language ") + (r.value == 0 ? "auto" : SM::LanguageCode(r.value));
            }
            const SM::Quick q = (SM::Quick)r.value;
            // Bottom Screen: the window stays away under this menu where taps are on the picture (Panel.cpp), so there the menu
            // closes and it can be seen. Elsewhere it turns up behind the menu, as many times as it is pressed.
            if ((q == SM::Quick::Bottom && !UI::Record::HostTapsOnPicture()) || q == SM::Quick::File)
            {
                if (SM::g_quick) SM::g_quick(r.value);
                Refresh();
            }
            else
            {
                s_pendingQuick = r.value;   // runs once the screen has closed and input is the game's again
                Close();
            }
            return std::string("stars menu: ") + SM::QuickId(q);
        }
        }
        return "";
    }

    std::string StarsMenuFrame(void)
    {
        // No HD host (real 3DS, or the app stopped drawing): closed here, on the plugin thread. Closed from the drawing thread
        // it raced the other screens' changes to the touch mask and could leave the game without touch.
        if (s_open && !UI::Record::HostActive()) { Close(); return "stars menu: closed (no app)"; }
        if (!s_open)
        {
            if (s_pendingQuick >= 0)
            {
                const int tile = s_pendingQuick;
                s_pendingQuick = -1;
                if (SM::g_quick) SM::g_quick(tile);
            }
            return "";
        }
        const InputModalScope mine;     // this screen's own reads of the pad and the touch
        const u32 pressed = CaptureRealPressed();
        const SM::Geometry g = SM::ListGeometry(s_view.look);
        // Menu Motion clocks (one call per frame; TODO(device): check the Thor calls this at 60 Hz).
        s_view.openS += 1.f / 60;
        s_view.cursorS += 1.f / 60;
        const int selBefore = s_view.st.sel, tabBefore = s_view.st.tab;
        std::string log;
        auto press = [&](SM::Key key) {
            const std::string line = Apply(SM::Press(s_view.st, key, s_view.items, s_view.values, g));
            if (!line.empty()) log += (log.empty() ? "" : "\n") + line;
        };
        const auto pressA = [&] { if (!OnReset() || ResetConfirmed()) press(SM::Key::A); };
        if (s_ownPress > 0)
        {
            const bool held = (CaptureRealHeld() & KEY_SELECT) != 0;
            s_ownSeen = s_ownSeen || held;
            s_ownPress = held ? OwnPressFrames : s_ownSeen && !(pressed & KEY_SELECT) ? 0 : s_ownPress - 1;
        }
        else if (pressed & KEY_SELECT) { Close(); s_selectClosedMs = (u32)osGetTime() | 1; return "stars menu: closed (Select)"; }
        if (pressed & KeyUp) press(SM::Key::Up);
        else if (pressed & KeyDown) press(SM::Key::Down);
        else if (pressed & KeyLeft) press(SM::Key::Left);
        else if (pressed & KeyRight) press(SM::Key::Right);
        else if (pressed & KEY_L) press(SM::Key::L);
        else if (pressed & KEY_R) press(SM::Key::R);
        else if (pressed & KEY_A) pressA();
        else if (pressed & KEY_B) press(SM::Key::B);
        if (!s_open) return log;
        // A tap: tabs, rows (the ◀ ▶ halves of the value box change it), tiles, languages, the footer's
        // chips. Only where taps land on the picture: on a handheld with a second screen the touch is on
        // that screen, over nothing of this menu (it pressed whatever was at the same spot up here).
        u32 tx = 0, ty = 0;
        const bool touching = CaptureRealTouch(tx, ty);
        float x = 0.0f, y = 0.0f;
        TouchToLayer(tx, ty, x, y);
        const ListDrag::Touch t = s_drag.Step(UI::Record::HostTapsOnPicture(), touching, x, y, (u32)s_view.st.tab);
        if (t.began)
        {
            const SM::Hit::Kind on = SM::HitTest(s_view, (int)x, (int)y).kind;
            UI::Theme::Button button;
            s_hitLock.Lock();
            const bool chip = UI::Theme::HitPrompt(s_hits, (s32)x, (s32)y, button);
            s_hitLock.Unlock();
            const SM::Tab tab = SM::Tabs(SM::Menu::Stars)[(size_t)s_view.st.tab];
            if (!chip && on != SM::Hit::Tab && tab != SM::Tab::Quick && tab != SM::Tab::Language) s_drag.Rows(SM::DragPitch(s_view.look));
        }
        if (t.rows != 0)
        {
            if (SM::ScrollBy(s_view.st, s_view.items, t.rows, g)) s_dirty = true;
            else s_drag.AtEnd();
        }
        if (t.tap)
        {
            x = t.x; y = t.y;
            const SM::Hit h = SM::HitTest(s_view, (int)x, (int)y);
            switch (h.kind)
            {
            case SM::Hit::Tab:
                if (h.index != s_view.st.tab)
                {
                    s_view.st.tab = h.index;
                    Apply(SM::Result{ SM::Did::TabChanged });
                }
                break;
            case SM::Hit::Entry:
                s_view.st.sel = h.index;
                s_view.st.first = SM::Scroll(s_view.items, s_view.st.first, h.index, g);
                s_dirty = true;
                break;
            case SM::Hit::ValueLeft:
            case SM::Hit::ValueRight:
                s_view.st.sel = h.index;
                press(h.kind == SM::Hit::ValueLeft ? SM::Key::Left : SM::Key::Right);
                s_dirty = true;
                break;
            case SM::Hit::Tile:
                s_view.st.sel = h.index;
                pressA();
                s_dirty = true;
                break;
            case SM::Hit::Language:
                s_view.st.sel = h.index;
                press(SM::Key::A);
                s_dirty = true;
                break;
            default:
            {
                s_hitLock.Lock();
                const std::vector<UI::Theme::PromptHit> hits = s_hits;
                s_hitLock.Unlock();
                UI::Theme::Button button;
                if (!UI::Theme::HitPrompt(hits, (s32)x, (s32)y, button)) break;
                if (button == UI::Theme::Button::A) pressA();
                else if (button == UI::Theme::Button::B) press(SM::Key::B);
                else if (button == UI::Theme::Button::L)
                {
                    // Category: the next tab, from the last one back to the first.
                    s_view.st.tab = (s_view.st.tab + 1) % (int)SM::Tabs(SM::Menu::Stars).size();
                    Apply(SM::Result{ SM::Did::TabChanged });
                }
                s_dirty = true;
                break;
            }
            }
        }
        if (!OnReset()) s_resetAsked = false;
        if (s_open && (s_view.st.sel != selBefore || s_view.st.tab != tabBefore)) s_view.cursorS = 0.f;
        if (SM::Animating(s_view)) s_dirty = true;
        return log;
    }

    bool StarsMenuOnScreen(const Screen &screen)
    {
        if (!screen.IsTop || !s_open) return false;
        if (!UI::Record::HostActive())
        {
            // No HD host (real 3DS): this screen needs it; StarsMenuFrame closes it on the plugin thread.
            s_layer.Hide();
            return false;
        }
        const UI::Surface fb = SurfaceFromScreen(screen);
        if (!s_layer.Matches(fb))
        {
            s_layer.Setup(fb, Area, 0, nullptr, 0);
            s_dirty = true;
        }
        if (s_dirty)
        {
            UI::Canvas canvas = s_layer.Begin();
            if (canvas.Recording())
            {
                std::vector<UI::Theme::PromptHit> hits;
                UI::Theme::CapturePrompts(&hits);
                SM::Draw(canvas, s_view);
                UI::Theme::CapturePrompts(nullptr);
                s_hitLock.Lock();
                s_hits.swap(hits);
                s_hitLock.Unlock();
            }
            s_dirty = false;
        }
        s_layer.SetLevel(2);
        s_layer.Present(fb);
        return false;
    }
}
