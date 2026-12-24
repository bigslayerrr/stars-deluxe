#pragma once

// What the Party and the Summary draw the same way in Alola Edge and Hau'oli Honeycomb:
// a Pokemon's status, name line, sprite and Pokerus mark. Defined in Screens/PartyStyled.cpp.

#include <string>

#include "Screens/PartyMenu.hpp"
#include "UI/PlateKit.hpp"

namespace OneScreen
{
namespace PartyParts
{
    // No battle data to show: an Egg, or a Pokemon that couldn't be read ("?").
    bool Blank(const PartyMonView &m);
    bool Fainted(const PartyMonView &m);
    u8 FirstType(const PartyMonView &m);
    float HpFrac(const PartyMonView &m);

    struct StatusLook { std::string word; UI::Color fill; };    // word empty: nothing wrong
    StatusLook StatusOf(const PartyMonView &m);

    // Name in a line `line` tall, then the gender glyph and the shiny star, all centred in it. The name takes `room`
    // (the spec's), less where the level (from `levelX` on) leaves less: "Nv.100" is wider than "Lv.42".
    void NameLine(const UI::Plate::Pen &pen, const PartyMonView &m, float x, float top, float line, UI::Plate::Font f, float room, float least,
                  float levelX, UI::Color ink, bool honey, float gap);
    void Sprite(const UI::Plate::Pen &pen, const PartyMonView &m, float cx, float cy, float height, float drop = 0.f);

    // Pokerus: the pill while it spreads, a pink dot once it is over (Theme::DrawPokerusMark). `h`: the status pill's.
    float PokerusWidth(u8 pokerus, float h = 28.f);     // 0: never had it
    void Pokerus(const UI::Plate::Pen &pen, u8 pokerus, float x, float y, float h = 28.f);

    // How close an Egg is to hatching, from its cycles left (as the summary says it).
    std::string HatchText(u8 cycles);
}
}
