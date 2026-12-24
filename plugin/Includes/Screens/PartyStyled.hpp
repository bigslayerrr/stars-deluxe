#pragma once

// The Party in Alola Edge (D) and Hau'oli Honeycomb (E): the list with its card,
// the A menu, Move, the item list, the game's questions, messages, eggs and marks.
// From the design files, "Party", and BUILD-SPEC-party-states.md. It draws PartyMenu.hpp's PartyView, and only that:
// cursor, pages, actions and keys stay PartyMenuState's. Everything PartyLookFor turns down is
// drawn by DrawParty as before. Pure code: tests/party_styled_test.cpp builds it.

#include "Screens/MenuRest.hpp"
#include "Screens/PartyMenu.hpp"
#include "Settings.hpp"

namespace OneScreen
{
    // Which look draws this view. `slices`: the host draws our slices (Record::HostDrawsSlices).
    // `why` (optional) gets the reason for PartyLook::Current, for the log.
    PartyLook PartyLookFor(const PartyView &view, UiStyle style, bool slices, const char **why = nullptr);

    // The item card in the gap between the item list and the party (Give / Use item; mockups
    // 13-item-card): the A menu's panel with the item's disc, name and
    // description. Shown while the list is open and its pocket has items; it takes no taps.
    struct PartyItemCard
    {
        bool on = false;
        PartyBagItem item;          // the one under the cursor (its count stays on the row)
        PartyPocket pocket = PartyPocket::Medicine;
        PartyItemFacts facts;       // the item's own; none (id 0) when the view's are another item's
    };
    PartyItemCard PartyItemCardOf(const PartyView &view);

    // Seconds since things happened, as Hud::Clock (100: long ago).
    struct PartyClock
    {
        float shown = 100.f;        // the list came up
        float cursor = 100.f;       // the cursor moved
        int   from = -1;            // from this row
        float close = -1.f;         // B was pressed (-1: no)
        float menu = 100.f;         // the A menu opened
        float menuClose = -1.f;     // it closed (-1: no): it leaves as it was, on this row and entry
        int   menuRow = -1, menuPick = 0;
        float card = 100.f;         // the item card came (PartyItemCardOf), with the A menu's timing
        float cardClose = -1.f;     // it went (-1: no): it leaves as it was, showing `cardWas`
        PartyItemCard cardWas;
        bool  still = false;        // Menu Motion Reduced / Off: everything at rest
        MenuRest rest;                // nobody has pressed anything for a while (MenuRest.hpp)
    };
    // Any motion still running (draw every frame until false).
    bool PartyStyledMoving(PartyLook look, const PartyClock &clock);
    // B's close gives up (the list comes back: the game didn't take the B) only while the game still shows its Party.
    // Once it has left, in the loading gap back to the field (over 1.2 s into Festival Plaza), the list stays gone.
    inline bool PartyCloseGivesUp(unsigned long long sinceMs, bool gameLeft) { return !gameLeft && sinceMs >= 1200; }

    void DrawPartyStyled(UI::Canvas &canvas, const PartyView &view, const PartyClock &clock);
    // Row `pos` for taps, in the layer's own px (the layer is the whole picture, PartyStyledArea).
    UI::Rect PartyStyledRowRect(PartyLook look, int pos);
    // The A menu's entry under (x, y), or -1; and entry `i`'s place.
    int PartyStyledOptionAt(const PartyView &view, int x, int y);
    int PartyStyledItemAt(const PartyView &view, int x, int y);
    static const int PartyStyledItemRows = 6, PartyStyledItemsBefore = PartyStyledItemRows / 2;
    static constexpr float PartyStyledItemPitch = 90.f * 240.f / 1080.f;
    UI::Rect PartyStyledOptionRect(const PartyView &view, int i);
    static constexpr UI::Rect PartyStyledArea = { 0, 0, 400, 240 };
}
