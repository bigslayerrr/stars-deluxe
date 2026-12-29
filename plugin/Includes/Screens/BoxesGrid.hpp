#pragma once

// The native PC boxes (P2-6): the actions that drive the game's Box screen,
// what A / L / R do where, and drawing. Pure C++ (no CTRPF), so tests/ can
// build it on the PC; Screens/Boxes.cpp runs it in the plugin. See
// docs/BOXES.md.

#include <string>
#include <vector>

#include "ActionQueue.hpp"
#include "BoxData.hpp"
#include "Screens/PartyMenu.hpp"
#include "UI/PokeIcons.hpp"
#include "UI/Raster.hpp"

namespace OneScreen
{
    // Layout button tapped for a cursor index: "box.slot_N" (0-29) or
    // "box.party_N" (30-35); nullptr for anything else.
    const char *BoxesSlotButton(u32 cursor);

    // Pick up the Pokémon at `cursor`: tap its slot (the game opens its slot
    // menu), tap Move; done when the game holds it. Starts with the Box
    // screen idle.
    // `pickUp`, the game's way of picking up as read (Box.hpp). Blue (1): a tap on the slot picks it up without a menu, so only
    // the slot is tapped, never again (a second tap would put it down) and never Move. Green (2): a tap only starts marking an
    // area, so START makes the arrow red first. Red or not read (0, -1): as above.
    const ActionDef &BoxesPickAction(u32 cursor, int pickUp = -1);
    // Drop the held Pokémon at `cursor` (a Pokémon already there swaps
    // places); done when the Box screen is idle again.
    const ActionDef &BoxesDropAction(u32 cursor);
    // Stars Deluxe: open the game's menu for the Pokemon at `cursor` (Move, Summary, Held
    // Item, Marking, Release) and leave it up for the player.
    const ActionDef &BoxesMenuAction(u32 cursor, int pickUp = -1);
    // Previous / next box: tap the arrow next to the box name. Works with or
    // without a held Pokémon.
    const ActionDef &BoxesTurnAction(bool next);
    const ActionDef &BoxesJumpAction(bool next);

    // What a key does on the Box screen.
    enum class BoxesCommand : u8 { None, Pick, Drop, PrevBox, NextBox, Details, Menu };
    // `occupied`: a Pokémon is at the cursor (box or party).
    BoxesCommand BoxesCommandFor(u32 key, BoxMode mode, u32 cursor, bool occupied);
    // HID key bits (same values as CTRPF's Key::) the screen takes for itself.
    static const u32 BoxesKeyA = 1u << 0;
    static const u32 BoxesKeyR = 1u << 8;
    static const u32 BoxesKeyL = 1u << 9;
    static const u32 BoxesKeyX = 1u << 10;
    static const u32 BoxesKeyY = 1u << 11;
    static const u32 BoxesKeyB = 1u << 1;

    // Alola Edge and Hau'oli Honeycomb (Screens/BoxesStyled.hpp) show more of a Pokemon than its name.
    static const u8 BoxTypeNone = 0xFF, BoxTypeEgg = 0xFE;      // BoxesView::slotTypes: empty, an Egg
    struct BoxMon
    {
        bool known = false, egg = false, shiny = false;
        std::string name, nature, ability, item, trainer;       // item empty: holds none
        int  level = 0;
        u8   gender = 2, types[2] = { 0xFF, 0xFF }, ball = 0;
        u16  icon = 0, species = 0;
        int  natureUp = -1, natureDown = -1;                    // display order; -1: a neutral nature
        u8   best = 0;                                          // bit per stat: the Judge's best word
        bool operator==(const BoxMon &o) const;
        bool operator!=(const BoxMon &o) const { return !(*this == o); }
    };
    // What the game asks or says over the boxes, in its own words.
    struct BoxCard
    {
        enum Kind : u8 { None, Menu, Ask, Message, Marking } kind = None;
        std::string text;
        std::vector<std::string> entries;
        int  cursor = -1;                   // an entry; Marking: 0-5 the marks, 6 Confirm, 7 Cancel
        bool above = false, below = false;  // the game's list goes on
        u8   marks[6] = {};                 // 0 off, 1 blue, 2 red
        bool operator==(const BoxCard &o) const;
        bool operator!=(const BoxCard &o) const { return !(*this == o); }
    };

    // What the native screen shows.
    struct BoxesView
    {
        std::string boxName;
        u32 tray = 0, unlocked = 1;
        std::string slots[BoxSlots];        // labels; empty = no Pokémon
        std::string party[BoxPartySlots];
        u8 slotBalls[BoxSlots] = {};        // Poké Ball per Pokémon (Pk7::ball; 0 = none drawn)
        u8 partyBalls[BoxPartySlots] = {};
        bool slotShiny[BoxSlots] = {}, partyShiny[BoxPartySlots] = {};
        // The game's box icon per Pokémon (UI/PokeIcons.hpp, index in
        // a/0/6/2); 0 = none (icon 0 is the game's "no Pokémon" ball).
        u16 slotIcons[BoxSlots] = {}, partyIcons[BoxPartySlots] = {};
        u32 cursor = 0;                     // the game's cursor (BoxData.hpp)
        BoxMode mode = BoxMode::Idle;
        std::string held;                   // carrying: what (empty: unknown)
        u8 heldBall = 0;
        u16 heldIcon = 0;
        int heldTray = -1, heldIndex = -1;  // carrying: where it came from (cursor index)
        std::string busy;                   // an action is running: what it does
        // Stars Deluxe: the HD box picker (A on "Box List"), instead of the game's own list.
        bool picker = false;
        int pickCursor = 0;
        int counts[32] = {};                // Pokémon per box, -1 while still being counted
        std::string boxNames[32];
        int jumpTo = -1;                    // turning boxes towards this one

        // Only for the two looks (Current ignores all of it):
        PartyLook look = PartyLook::Current;
        u8  slotTypes[BoxSlots] = {}, partyTypes[BoxPartySlots] = {};   // the first type, or BoxType*
        bool slotItem[BoxSlots] = {};       // holds an item
        BoxMon at, moving;                  // the Pokemon at the cursor; the one carried
        std::string say;                    // `busy` in the player's language
        bool waiting = false;               // the game's own screen is busy for a while already
        int turning = 0;                    // on the way to the previous (-1) or next (1) box
        bool details = false;               // the game's details page is up
        BoxCard card;
        int pickTop = 0;                    // the Box List's first row in view
        u8  wall = BoxNoWallpaper;          // the box's wallpaper (its number, not its picture)
        u8  walls[32];                      // the same per box, for the Box List
        BoxesView(void) { for (u8 &w : walls) w = BoxNoWallpaper; }
        u16 pickIcons[BoxSlots] = {};       // the icons inside the box under the list's cursor
        u32 drawn = 0;                      // font, assets, motion: a change draws again
    };

    // Screen area (top screen) and corner radius; cells by cursor index
    // (0-35 slots and party, 36 the box name). Drawn like the game's Box
    // screen (docs/BOXES.md): grass wallpaper, the name tab between blue
    // arrows, the party as list rows, the orange frame on the cursor.
    static constexpr UI::Rect BoxesArea = { 8, 6, 384, 228 };
    static constexpr int BoxesRadius = 12;
    UI::Rect BoxesCellRect(u32 index);
    // A tap on the HD Box screen (layer coordinates; phones and the Mac). Cell: index 0-35;
    // Key: the HID key bit of the prompt tapped (outside the picker: B); PickTile: the box.
    // Entry, More, Less: on a card of the two looks (BoxesStyledHitTest).
    struct BoxesHit
    {
        enum Kind : u8 { None, Cell, Name, PrevBox, NextBox, BoxList, Key, PickTile, Entry, More, Less } kind = None;
        int index = 0;
    };
    BoxesHit BoxesHitTest(const BoxesView &view, int x, int y);
    UI::Rect BoxDetailsPromptRect(void);    // "Y Boxes" on the Current look's Details card
    // The footer line: hints, or what is happening.
    std::string BoxesFooter(const BoxesView &view);
    // Each Pokémon's box icon comes from `icons` (nullptr, or an icon not
    // decoded yet: the name alone).
    void DrawBoxes(UI::Canvas &canvas, const BoxesView &view, const UI::PokeIconCache *icons = nullptr);

    // Details: the native screen steps aside so the game's own top screen
    // (the Pokémon at its cursor) shows; only this badge stays.
    static constexpr UI::Rect BoxesBadgeArea = { 296, 4, 100, 22 };
    void DrawBoxesBadge(UI::Canvas &canvas);
}
