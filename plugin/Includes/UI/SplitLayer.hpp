#pragma once

// A full-screen drawing on two half-height layers. The host treats any layer of 360 x 200 or
// more as a modal menu and puts a nearly opaque scrim behind it, which hid the Plaza and the
// game's own 3D scenes (trade, VS intro) under our screens (Thor, 17 Dec). Each half
// lays out the whole drawing, clipped to its half, so prompt hits stay complete when captured
// from the first half only.

#include "UI/Layer.hpp"
#include "UI/Raster.hpp"
#include "UI/Design.hpp"

namespace OneScreen
{
    namespace UI
    {
        struct SplitLayer
        {
            Layer half[2];
            // Design-grid screens (UI/Design.hpp): each half starts its list with OpWide instead
            // of a clip, so it may draw across the whole picture; the layer still clips top and bottom.
            bool wide = false;
            u32 fontEpoch = 0;   // Design::FontEpoch() of the last drawing (a Font change redraws)

            static Rect Half(int i)
            {
                return i == 0 ? Rect{ 0, 0, ScreenW, ScreenH / 2 } : Rect{ 0, ScreenH / 2, ScreenW, ScreenH - ScreenH / 2 };
            }

            void Hide(void)
            {
                for (Layer &l : half) l.Hide();
            }

            // draw(canvas, i): draws the whole screen (the canvas is clipped to half i). `level`
            // > 0 puts both halves over other layers.
            template <typename F>
            void Present(const Surface &fb, bool fresh, int level, F draw)
            {
                if (wide && fontEpoch != Design::FontEpoch())
                {
                    fontEpoch = Design::FontEpoch();
                    fresh = true;
                }
                for (int i = 0; i < 2; i++)
                {
                    bool redraw = fresh;
                    if (!half[i].Matches(fb))
                    {
                        half[i].Setup(fb, Half(i), 0, nullptr, 0);
                        if (level > 0) half[i].SetLevel(level);
                        redraw = true;
                    }
                    if (redraw)
                    {
                        Canvas canvas = half[i].Begin();
                        if (canvas.Recording())
                        {
                            if (wide)
                                Design::Begin(canvas);
                            else
                                canvas.SetClip(Half(i));
                            draw(canvas, i);
                            if (!wide)
                                canvas.ResetClip();
                        }
                    }
                    half[i].Present(fb);
                }
            }
        };
    }
}
