#pragma once

// The Trainer Passport in Alola Edge and Hau'oli Honeycomb (layout: the design files'
// BUILD-SPEC.md). Pure code: tests/ build it. TrainerPassport.cpp reads the pages and turns them.

#include "Screens/TrainerPassport.hpp"

namespace OneScreen
{
namespace Screens
{
    struct PassportView
    {
        const PassportData *data = nullptr;
        int page = -1;                  // 0-based; -1: not readable
        bool read = false;              // the page's stamp has been read (not while it turns)
        bool earned = false;
        bool photo = false;             // the window onto the game's photo is open
        bool canTake = false;           // A takes a new one: its hint
    };
    // Seconds since the page came up and since its stamp was read; 99: long ago (Menu Motion Off gives only that).
    // `photo`: since the window opened.
    struct PassportClock { float shown = 99.f, stamped = 99.f, photo = 99.f; bool reduced = false; };

    // 359, not 400: the apps darken the game's picture behind layers of 360 and more, and its photo shows through ours. What
    // is drawn past the layer still shows.
    static constexpr UI::Rect PassportStyledArea = { 0, 0, 359, 240 };
    void DrawPassportStyled(UI::Canvas &canvas, const PassportView &view, bool honey, const PassportClock &clock = PassportClock());
    bool PassportStyledMoving(const PassportClock &clock);
    // The window opens when the card has come in: the game's photo can't slide with it.
    bool PassportPhotoMayOpen(const PassportClock &clock);
    // Where the photo's middle belongs: the game's 2D units from the picture's centre, x to the right, y up.
    void PassportPhotoPlace(bool honey, float &x, float &y);
    // The arrow under a tap at (x, y) of the layer: -1 left, 1 right, 0 none.
    int PassportStyledTap(float x, float y, int page, bool honey);
}
}
