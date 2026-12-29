#pragma once

// The PC boxes in Alola Edge (D) and Hau'oli Honeycomb (E): the box and the party on the
// right, the Pokemon at the cursor on the left; the game's menu, questions, messages and Marking as cards over
// them; the Box List; the details page (Y). From the design files (BUILD-SPEC.md, COMMON.md and SPEC.md, the
// flowers). It draws BoxesGrid.hpp's BoxesView, and only that: what a key does stays Screens/Boxes.cpp's.
// ui_style current is DrawBoxes' as before. Pure code: tests/boxes_styled_test.cpp builds it.

#include <string>

#include "Screens/MenuRest.hpp"
#include "Screens/BoxesGrid.hpp"
#include "Settings.hpp"

namespace OneScreen
{
    // Which look draws the PC. `slices`: the host draws our slices (Record::HostDrawsSlices).
    PartyLook BoxesLookFor(UiStyle style, bool slices);

    // The Box List of these two looks: four tiles to a row, five rows in view.
    static const int BoxListColumns = 4, BoxListRows = 5;
    // The first row in view, moved no further than the cursor needs. `count`: the boxes there are.
    int BoxListTop(int top, int cursor, int count);
    // Icons the cache must hold while the Box List is open (30 of the box looked at besides the usual ones).
    static const u32 BoxListIcons = 72;

    // Seconds since things happened, as PartyClock (100: long ago).
    struct BoxesClock
    {
        struct Move { float t = 100.f; int from = -1; };    // a cursor left `from`
        float shown = 100.f;            // the PC came up
        Move  cursor;                   // cursor index (0-38)
        Move  entry, list;              // a card's entry; the Box List's tile
        Move  wall;                     // another box came up: the field was `from`'s
        float out = 100.f, in = 100.f;  // another box was asked for / the game shows it (100: no slide)
        int   dir = 1;                  // the next (1) or the previous one (-1)
        float lift = 100.f;             // a Pokemon was picked up
        float card = 100.f;             // a card came up
        bool  still = false;            // Menu Motion Reduced / Off: everything at rest
        MenuRest rest;                // nobody has pressed anything for a while (MenuRest.hpp)
    };
    // Any motion still running (draw every frame until false).
    bool BoxesStyledMoving(PartyLook look, const BoxesClock &clock);

    // Icons come from `icons`, as in DrawBoxes; the caller holds its lock.
    void DrawBoxesStyled(UI::Canvas &canvas, const BoxesView &view, const BoxesClock &clock, const UI::PokeIconCache *icons);

    // A tap at (x, y), in the layer's own px (the whole picture). On a card: Entry (its index, or the
    // Marking field), More and Less (one step along a list that goes on); keys as BoxesHitTest.
    BoxesHit BoxesStyledHitTest(const BoxesView &view, int x, int y);

    // Dragging the Box List with a finger: a row for every row's height. Pure.
    struct BoxListDrag
    {
        bool down = false, moved = false;
        bool wait = false;      // the finger that opened the list is still on it: nothing until it lifts
        int  x = 0, y = 0, top = 0;
        // Each frame. True when a finger was lifted without dragging: a tap at (x, y). `rows`: the rows
        // to show instead (-1: leave them).
        bool Step(bool touching, int tx, int ty, int pickTop, int count, int &rows);
    };

    // What a busy PC is doing, in the player's language.
    enum class BoxBusy : u8 { Pick, Drop, Menu };
    std::string BoxBusySay(BoxBusy what, const std::string &mon);

    // The details page (Y): the game's own texts, over the game's 3D model at the top right.
    struct BoxPage
    {
        PartyLook look = PartyLook::Current;
        std::string name, level, dex, species, ot, hp, hpMax, stats[5], nature, ability, item, moves[4];
        std::string judge[6];           // display order; all empty: the moves show instead
        u8   best = 0;                  // bit per stat, as BoxMon::best
        u8   gender = 2;
        int  natureUp = -1, natureDown = -1;
        bool national = false;          // dex is the National number: this one has none in Alola
        bool trade = false;             // a link trade's page: B leaves it
        bool offer = false;             // ... over both offers: B is the game's Cancel there, it takes the offer back
    };
    bool BoxPageMoving(PartyLook look, float shown, bool still);
    void DrawBoxPage(UI::Canvas &canvas, const BoxPage &page, float shown, bool still);
}
