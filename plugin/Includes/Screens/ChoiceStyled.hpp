#pragma once
// The field's choice list (Yes / No, Buy / Sell, the PC's menu...) and the money window in Alola Edge and Hau'oli
// Honeycomb. FieldChoice.cpp says what is in them; the game keeps the input.
#include <string>
#include <vector>

#include "UI/PlateKit.hpp"
#include "UI/Raster.hpp"

namespace OneScreen
{
namespace Screens
{
    struct ChoiceView
    {
        std::vector<std::string> labels;
        int cursor = -1;                    // -1: none
        bool above = false, below = false;  // a long list goes on there
        bool shop = false;                  // the shop's place, at the left
    };
    struct ChoiceClock
    {
        float shown = 100.f;                // seconds since the list came up
        float moved = 100.f;                // since the cursor left `from`
        int from = -1;
        bool reduced = false;
    };
    // Where the rows are at rest, on the 400 x 240 layer (for taps).
    struct ChoiceRows { float x = 0.f, y = 0.f, w = 0.f, pitch = 0.f; };

    void DrawChoices(UI::Canvas &canvas, const ChoiceView &v, bool honey, const ChoiceClock &c);
    bool ChoicesMoving(const ChoiceView &v, const ChoiceClock &c);
    ChoiceRows ChoiceRowsFor(const ChoiceView &v, bool honey);
    UI::Rect ChoiceBox(bool shop);

    // The list's panel, `tall` rows high (1 to 9); the shop's buy page stands on it too. Edge's width: in steps of 60.
    void ListPanel(const UI::Plate::Pen &pen, int tall, float x, float y, float w, bool honey);

    void DrawMoneyWindow(UI::Canvas &canvas, const std::string &money, bool honey);
    UI::Rect MoneyWindowBox(void);
}
}
