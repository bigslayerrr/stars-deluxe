#pragma once
// The Poké Mart's buy page in Alola Edge and Hau'oli Honeycomb. ShopScreen.cpp says what is on it; the
// text box and Yes / No over it are TalkStyled's and ChoiceStyled's.
#include <string>
#include <vector>

#include "UI/Raster.hpp"

namespace OneScreen
{
namespace Screens
{
    struct ShopView
    {
        std::vector<std::string> names, prices;     // the rows in sight, at most seven
        int cursor = -1;
        std::string money, inBag, description, amount, total;
        bool above = false, below = false;          // more items there
        bool asking = false;                        // Yes / No is up: it stands where the amount does
        bool talking = false;                       // the text box is up: it stands where the description does
    };
    bool ShopAmountUp(const ShopView &v);
    bool ShopCardUp(const ShopView &v);

    // Seconds since each part came up.
    struct ShopClock
    {
        float page = 100.f, card = 100.f, amount = 100.f;
        float moved = 100.f;                        // since the cursor left row `from`
        int from = -1;
        bool reduced = false;
    };

    // The list with the money, and the description under it.
    void DrawShopPage(UI::Canvas &canvas, const ShopView &v, bool honey, const ShopClock &c);
    void DrawShopAmount(UI::Canvas &canvas, const ShopView &v, bool honey, const ShopClock &c);
    bool ShopPageMoving(const ShopView &v, const ShopClock &c);
    bool ShopAmountMoving(const ShopView &v, const ShopClock &c);
    UI::Rect ShopPageBox(void);
    UI::Rect ShopAmountBox(void);

    // "B Back" at the top left, where nothing of the shop is: for taps, the only way out without a button.
    void DrawShopBack(UI::Canvas &canvas);
    UI::Rect ShopBackBox(void);

    // What a tap at (x, y) on the 400 x 240 layer does.
    enum class ShopTap { None, Row, Up, Down, Ok };
    ShopTap ShopTapAt(const ShopView &v, bool honey, float x, float y, int &row);
}
}
