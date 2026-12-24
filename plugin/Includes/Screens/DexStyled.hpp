#pragma once

// The Pokedex in Alola Edge (D) and Hau'oli Honeycomb (E): which Pokedex, the Alola list, an
// island's Pokedex, an entry with its cards, the search. From the design files (BUILD-SPEC.md, COMMON.md
// and SPEC.md, the flowers). It draws what Screens/Pokedex.cpp, DexEntry.cpp and DexSearch.cpp read from
// the game, and only that. ui_style current is drawn as before. Pure code: tests/dex_styled_test.cpp builds it.

#include <string>
#include <vector>

#include "Screens/MenuRest.hpp"
#include "Screens/PokedexList.hpp"
#include "Settings.hpp"

namespace OneScreen
{
    // Which look draws the Pokedex. `slices`: the host draws our slices (Record::HostDrawsSlices).
    PartyLook DexLookFor(UiStyle style, bool slices);

    // Seconds since things happened, as PartyClock (100: long ago).
    struct DexClock
    {
        float shown = 100.f;                    // this screen came up
        float cursor = 100.f; int from = -1;    // the cursor left row `from`
        float info = 100.f;                     // R hid the entry's cards, or brought them back
        bool  still = false;                    // Menu Motion Reduced / Off: everything at rest
        MenuRest rest;                // nobody has pressed anything for a while (MenuRest.hpp)
    };
    // Any motion still running (draw every frame until false).
    bool DexStyledMoving(const DexView &view, const DexClock &clock);
    void DrawDexStyled(UI::Canvas &canvas, const DexView &view, const DexClock &clock);
    // A tap at (x, y), in the layer's own px (the whole picture): a row, or a chip as the keys it stands for.
    DexTap DexStyledHitTest(const DexView &view, int x, int y);

    // The entry's two cards at the right, in the game's own words. No text and "?????": not caught.
    struct DexCards
    {
        PartyLook look = PartyLook::Current;
        std::string category, height, weight, text;
        bool hidden = false;                    // R: on their way out, then gone
    };
    bool DexCardsMoving(const DexCards &cards, const DexClock &clock);
    void DrawDexCards(UI::Canvas &canvas, const DexCards &cards, const DexClock &clock);

    // The search: its form, a choice for one of its rows, or the game's question.
    struct DexForm
    {
        enum Mode : u8 { Form, Choice, Ask } mode = Form;
        struct Row { std::string label, value; u8 type = 0xFF; };   // Choice, Ask: `value` only
        PartyLook look = PartyLook::Current;
        std::string title, ask[2];
        std::vector<Row> rows;                  // what the game shows, seven at most
        int cursor = -1;                        // in `rows`
        bool operator==(const DexForm &o) const;
    };
    bool DexFormMoving(const DexForm &form, const DexClock &clock);
    void DrawDexForm(UI::Canvas &canvas, const DexForm &form, const DexClock &clock);
    DexTap DexFormHitTest(const DexForm &form, int x, int y);
}
