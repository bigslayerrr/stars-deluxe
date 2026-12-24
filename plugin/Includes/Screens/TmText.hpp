#pragma once

// A TM's row text, "TM04 Calm Mind", as the Bag's rows have it (BagStyled.cpp) and the Party's Use item
// rows in Alola Edge / Honeycomb (PartyStyled.cpp, BUILD-SPEC party-states "TM rows"). Pure: the move's
// data and name from the game's tables (UI::GetGameAssets), sizes from the font.

#include <string>

#include "Screens/MenuParts.hpp"
#include "UI/GameAssets.hpp"
#include "UI/PlateKit.hpp"

namespace OneScreen
{
namespace TmText
{
    // Move `move` as a TM row shows it: move 0 (none) until its data and name are in.
    struct TmInfo { u16 move = 0; UI::MoveInfo info; std::string name; };
    inline TmInfo TmMoveInfo(u16 move)
    {
        TmInfo t;
        const UI::GameAssets *assets = move != 0 ? UI::GetGameAssets() : nullptr;
        if (assets == nullptr) return t;
        t.info = assets->Move(move);
        t.name = assets->MoveName(move);
        if (t.info.valid && t.info.type < 18 && !t.name.empty()) t.move = move;
        return t;
    }

    // "TM43" / "MT43"; a long one (Korean, Chinese) keeps its number only, as the Current list's.
    inline std::string TmNumber(const std::string &label)
    {
        if (UI::Plate::TextWidth(label, MenuParts::O2(22.f)) <= 84.f) return label;
        size_t d = label.size();
        while (d > 0 && label[d - 1] >= '0' && label[d - 1] <= '9') d--;
        return d < label.size() ? label.substr(d) : label;
    }

    // The number and the move's name shrink together until number + 12 + name fit `room`: `big` (the
    // name) a pixel at a time down to `least`, `small` (the number) keeping its share of it. Both come
    // in at their full sizes.
    inline void TmShrink(const std::string &number, const std::string &name, UI::Plate::Font &big, UI::Plate::Font &small, float room, float least)
    {
        const float full = big.size, part = small.size;
        for (;; big.size -= 1.f)
        {
            small.size = big.size * part / full;
            if (big.size <= least || UI::Plate::TextWidth(number, small) + 12.f + UI::Plate::TextWidth(name, big) <= room) break;
        }
    }
}
}
