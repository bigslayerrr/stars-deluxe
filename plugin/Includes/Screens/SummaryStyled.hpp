#pragma once

// The Party's Summary in Alola Edge (D) and Hau'oli Honeycomb (E): the Pokemon on the
// left, three pages on the right (L/R: Info, Stats, Moves).
// From the design files, "Summary". It draws PartyMenu.hpp's SummaryView, and only that: the
// page, the move cursor and the keys are PartyScreen.cpp's. ui_style current is DrawSummary's as before.
// Pure code: tests/summary_styled_test.cpp builds it.

#include "Screens/PartyMenu.hpp"
#include "Settings.hpp"

namespace OneScreen
{
    // Which look draws the Summary. `slices`: the host draws our slices (Record::HostDrawsSlices).
    PartyLook SummaryLookFor(UiStyle style, bool slices);

    enum : u8 { SummaryInfo, SummaryStats, SummaryMoves, SummaryPages };

    // Seconds since things happened, as PartyClock (100: long ago).
    struct SummaryClock
    {
        float shown = 100.f;        // the Summary came up
        float page = 100.f;         // L/R turned the page
        int   fromPage = -1;        // from this one
        float move = 100.f;         // the move cursor went on
        int   fromMove = -1;        // from this row
        float mon = 100.f;          // another Pokemon came
        float close = -1.f;         // B was pressed (-1: no)
        bool  still = false;        // Menu Motion Reduced / Off: everything at rest
    };
    // Any motion still running (draw every frame until false).
    // `model`: SummaryView's.
    bool SummaryStyledMoving(PartyLook look, const SummaryClock &clock, bool model = false);

    // Where SummaryView::model's window lies: the box around its opening, in px of the 1920 x 1080 picture.
    // The game's model has to stand in it. False: this look has none.
    bool SummaryModelArea(PartyLook look, float &x, float &y, float &w, float &h);

    void DrawSummaryStyled(UI::Canvas &canvas, const SummaryView &view, const SummaryClock &clock);

    // The move the Moves page shows: `cursor`, or the nearest one there is; -1: no moves.
    int SummaryMoveAt(const SummaryView &view, int cursor);
    // One step up (-1) or down (1) from there, wrapping.
    int SummaryMoveStep(const SummaryView &view, int cursor, int step);

    // What lies under a tap at (x, y), in the layer's own px (the whole picture): a tab or, on the Moves
    // page, a move; -1: neither. An Egg and "?" have no tabs.
    int SummaryTabAt(const SummaryView &view, int x, int y);
    int SummaryMoveUnder(const SummaryView &view, int x, int y);
}
