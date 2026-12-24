#pragma once
// "B Close" on the Rotom map. The map is the game's bottom screen, shown large and centred by the host (panel 3: the map
// open sets PanelSetCenterLarge, main.cpp); a finger beside it reaches nothing and one on it is the game's, so there was no way out
// without a button. The chip therefore stands on the map, and the game doesn't get a touch that begins there (Cursor.hpp,
// CursorKeepOut). Map.cpp shows it and takes the tap (Tap, below). Classic: our chip, at the map's top right. Alola Edge and
// Honeycomb: the styled map's own "B (key) Close" hint is the chip (Screens/MapStyled.hpp, MapHintY: centred at y 340, clear of
// the compass, the flower and the window), so only its place is used here; Map.cpp draws nothing more.
#include <algorithm>
#include <cmath>

#include "Lang.hpp"
#include "Screens/ListDrag.hpp"
#include "Screens/MapStyled.hpp"
#include "UI/Design.hpp"
#include "UI/PlateKit.hpp"
#include "UI/Theme.hpp"

namespace OneScreen
{
    namespace MapCloseTap
    {
        namespace DZ = UI::Design;
        // The host's rectangle for panel 3, in design px of the picture (1080 high): 4/5 of its height, 4:3, 1/27 in from the top,
        // in the middle across (the app's (384, 40) at every width, as Screens/MapStyled.hpp's MapTouch).
        static constexpr float PanelW = 1152.f, PanelH = 864.f, PanelIn = 40.f, Inside = 16.f;
        inline float PanelLeft(void) { return (DZ::PictureLeft() + DZ::PictureRight() - PanelW) / 2.f; }

        inline std::string Label(void) { return TR("prompt.close", "Close", "Button hint beside B: close this menu. Max 10"); }
        struct Box { float x, y, w, h; };
        // Design px. `hintW`: the styled hint's width (Screens::MapHintWidth for the map key); 0: the plain "B Close" chip's.
        inline Box Place(bool styled, float hintW = 0.f)
        {
            if (styled)
            {
                const float w = hintW > 0.f ? hintW : UI::Plate::ChipWidth(Label());
                return Box{ std::round(Screens::MapHintMid - w / 2.f), Screens::MapHintY, w, Screens::MapHintH };
            }
            const float w = (float)UI::Theme::PromptWidth(UI::Theme::Button::B, Label(), UI::Theme::TextSize::Small) * DZ::Scale;
            return Box{ PanelLeft() + PanelW - Inside - w, PanelIn + Inside, w, (float)UI::Theme::PromptHeight * DZ::Scale };
        }
        inline UI::Rect LayerBox(bool styled)
        {
            const Box b = Place(styled);
            return DZ::LayerRect(b.x - 6.f, b.y - 6.f, b.w + 12.f, b.h + 12.f);
        }
        inline void Draw(UI::Canvas &canvas, bool styled)
        {
            const Box b = Place(styled);
            if (styled)
            {
                DZ::Begin(canvas);
                UI::Plate::Pen(canvas).Chip(b.x, b.y, UI::Theme::Button::B, Label());
            }
            else
                UI::Theme::DrawButtonPrompt(canvas, (UI::s32)(DZ::Sx(b.x) + 0.5f), (UI::s32)(DZ::Sy(b.y) + 0.5f), UI::Theme::Button::B, Label(), UI::Theme::TextSize::Small);
        }
        // Where the chip is on the game's touch screen (320 x 240), a finger's width around it included.
        inline UI::Rect OnTouchScreen(bool styled, float hintW = 0.f)
        {
            static constexpr float Finger = 14.f;       // design px
            const Box b = Place(styled, hintW);
            const float kx = 320.f / PanelW, ky = 240.f / PanelH;
            const float x0 = (b.x - Finger - PanelLeft()) * kx, y0 = (b.y - Finger - PanelIn) * ky;
            const float x1 = (b.x + b.w + Finger - PanelLeft()) * kx, y1 = (b.y + b.h + Finger - PanelIn) * ky;
            UI::Rect r;
            r.x = std::max<UI::s32>(0, (UI::s32)x0);
            r.y = std::max<UI::s32>(0, (UI::s32)y0);
            r.w = std::min<UI::s32>(320, (UI::s32)(x1 + 1.f)) - r.x;
            r.h = std::min<UI::s32>(240, (UI::s32)(y1 + 1.f)) - r.y;
            return r;
        }

        // A tap on the chip, read once a frame from the game's touch before masking (CaptureRealTouch): a finger that lands on
        // OnTouchScreen and is lifted on it, as the lists take a tap (ListDrag): no touch for LiftFrames is a lift, a shorter gap
        // a bad reading. A finger already down when the chip comes up, or one that lands beside it, never counts.
        class Tap
        {
        public:
            // `up`: the chip is shown. True once, at the lift.
            bool Step(bool up, bool touching, int x, int y, const UI::Rect &r)
            {
                if (up && !m_up) Reset();           // just shown: a finger still down isn't for it
                m_up = up;
                if (!up && m_state == Down) m_state = Dead;
                if (!touching)
                {
                    if (m_state == Idle || ++m_gap < ListDrag::LiftFrames) return false;
                    const bool tap = up && m_state == Down && m_in;
                    m_state = Idle;
                    m_gap = 0;
                    return tap;
                }
                m_gap = 0;
                m_in = x >= r.x && y >= r.y && x < r.Right() && y < r.Bottom();
                if (m_state == Idle) m_state = up && m_in ? Down : Dead;
                return false;
            }
            // A finger still down now isn't a tap.
            void Reset(void) { m_state = Dead; m_gap = ListDrag::LiftFrames - 1; }

        private:
            enum State { Idle, Down, Dead } m_state = Idle;
            int m_gap = 0;
            bool m_in = false, m_up = false;
        };
    }
}
