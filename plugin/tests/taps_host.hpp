#pragma once
// What the tap tests share: the 3DS build's keys, a picture to draw on, the finger, the keys a screen
// pressed. The test includes the screen's .cpp whole and plays the game itself.
#include <cstdio>
#include <string>
#include <vector>

#include <3ds.h>
#include <CTRPluginFramework.hpp>

#include "Buttons.hpp"
#include "Cursor.hpp"
#include "Panel.hpp"
#include "Settings.hpp"
#include "UI/Device.hpp"
#include "UI/Record.hpp"
#include "UI/ScreenBuffer.hpp"
#include "UI/Theme.hpp"

namespace CTRPluginFramework
{
    enum Key : u32 { A = KEY_A, B = KEY_B, X = KEY_X, Y = KEY_Y, L = KEY_L, R = KEY_R, DPadUp = KEY_DUP, DPadDown = KEY_DDOWN, DPadLeft = KEY_DLEFT, DPadRight = KEY_DRIGHT };
}

static std::vector<u8> s_pixels(400 * 240 * 3, 0), s_buffer(OneScreen::UI::ScreenBuffer::Bytes, 0);
static bool s_finger = false;
static float s_fx = 0.f, s_fy = 0.f;
static u32 s_hiddenBy = 0;                      // who keeps the touch from the game
static OneScreen::PanelMode s_mode = OneScreen::PanelMode::Off;
static std::vector<u32> s_pressed;              // keys for the game

namespace OneScreen
{
    bool InputModalBlocks(void) { return false; }
    PanelMode GetPanelMode(void) { return s_mode; }
    void CursorHideTouch(u32 owner, bool hide) { s_hiddenBy = hide ? s_hiddenBy | owner : s_hiddenBy & ~owner; }
    bool CaptureRealTouch(u32 &, u32 &) { return s_finger; }
    void TouchToLayer(u32, u32, float &x, float &y) { x = s_fx; y = s_fy; }
    void ButtonsPress(u32 keys, u32) { s_pressed.push_back(keys); }
    UI::Surface SurfaceFromScreen(const CTRPluginFramework::Screen &) { return UI::Surface{ s_pixels.data(), 3, 400 * 3, UI::PixelFormat::BGR8, 400, 240 }; }
    u8 *UI::ScreenBuffer::Borrow(const char *, bool &fresh) { fresh = false; return s_buffer.data(); }
    void UI::ScreenBuffer::GiveBack(const char *) {}
}
using Btn = OneScreen::UI::Theme::Button;

static int s_failures = 0, s_checks = 0;
static std::string s_where;
#define CHECK(c) do { s_checks++; if (!(c)) { if (s_failures < 20) std::printf("FAIL %s:%d: %s (%s)\n", __FILE__, __LINE__, #c, s_where.c_str()); s_failures++; } } while (0)

static constexpr u32 Touching = OneScreen::UI::Record::HostDraws | OneScreen::UI::Record::HostSlices | OneScreen::UI::Record::HostTouchSpansPicture;
static void HostFlags(u32 flags) { OneScreen::UI::Record::BlockForTest().hostFlags = flags; }
static void Look(int look, int motion)          // 0 Current, 1 Alola Edge, 2 Honeycomb
{
    using namespace OneScreen;
    Settings st = GetSettings();
    st.uiStyle = look == 0 ? UiStyle::Current : look == 1 ? UiStyle::AlolaEdge : UiStyle::Honeycomb;
    st.menuMotion = (u8)motion; st.reducedMotion = motion != 0;
    SetSettings(st);
    s_where = "look " + std::to_string(look) + ", motion " + std::to_string(motion);
}
[[maybe_unused]] static void To(const OneScreen::UI::Rect &r) { s_fx = (float)r.x + (float)r.w / 2.f; s_fy = (float)r.y + (float)r.h / 2.f; }
