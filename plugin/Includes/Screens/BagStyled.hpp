#pragma once

// The Bag in Alola Edge (D) and Hau'oli Honeycomb (E): the party on the left, a pocket's
// list and the item's card on the right; the item menu, "which Pokemon?", a Rare Candy's level-up and selling.
// From the design files (BUILD-SPEC.md, COMMON.md and SPEC.md, the flowers). It draws BagList.hpp's
// BagView, and only that: pockets, cursor, commands and keys stay Bag.cpp's. ui_style current is DrawBag's as
// before. Pure code: tests/bag_styled_test.cpp builds it.

#include "Screens/MenuRest.hpp"
#include "Screens/BagList.hpp"
#include "Settings.hpp"

namespace OneScreen
{
    // Which look draws the Bag. `slices`: the host draws our slices (Record::HostDrawsSlices).
    PartyLook BagLookFor(UiStyle style, bool slices);

    // List rows of these two looks (the Current look has BagListRows).
    static const int BagStyledRows = 8;

    // Seconds since things happened, as PartyClock (100: long ago).
    struct BagClock
    {
        struct Move { float t = 100.f; int from = -1; };    // a cursor left `from`
        float shown = 100.f;        // the Bag came up
        Move  cursor, menu, pick;   // list (item index), menu entry, party plate
        float out = 100.f, in = 100.f;  // another pocket was asked for and its rows aren't there yet (the old ones leave) / its rows came
        int   dir = 1;              // to the right (R) or the left (-1)
        float asked = 100.f;        // the item menu opened
        float hp = 100.f;           // HP changed, from these
        int   hpFrom[6] = {};
        float say = 100.f;          // the result line came
        float card = 100.f;         // the level-up or sell card came
        bool  still = false;        // Menu Motion Reduced / Off: everything at rest
        MenuRest rest;                // nobody has pressed anything for a while (MenuRest.hpp)
    };
    // Ours: in about one empty pocket of twenty a small picture rests in the flowers. Decided once each time an empty
    // pocket opens, and it stays while that pocket does. Nothing to press, nothing saved.
    struct BagExtra
    {
        int tab = -1;               // the empty pocket it was decided for; -1: none
        bool here = false;
        bool Look(int openTab, bool empty, u32 random)
        {
            const int now = empty ? openTab : -1;
            if (now != tab) here = now >= 0 && random % 20 == 0;
            tab = now;
            return here;
        }
    };
    // Any motion still running (draw every frame until false).
    bool BagStyledMoving(PartyLook look, const BagClock &clock);

    void DrawBagStyled(UI::Canvas &canvas, const BagView &view, const BagClock &clock);

    // What lies under a tap at (x, y), in the layer's own px (the whole picture).
    float BagStyledPitch(void);         // from row to row, layer px
    BagHit BagStyledHitTest(const BagView &view, int x, int y);

    // What a choice did, in the player's language. `ok`: it worked (a tick goes before it).
    std::string BagResultSay(const BagResult &r, bool &ok);
    // A command that needs the game's own screen; and a choice that couldn't be carried out.
    std::string BagUnreadSay(u8 command);
    std::string BagFailedSay(void);
    // The item heals HP when used on a Pokemon in the field.
    bool BagHealsHp(u16 item);
    // The game's word on a party plate says yes ("Able!"), not "Unable!" or "Learned!".
    bool BagAbleYes(const std::string &word);
}
