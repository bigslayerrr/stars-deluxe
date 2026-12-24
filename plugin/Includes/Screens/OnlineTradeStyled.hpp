#pragma once

// The link trade's pages in Alola Edge and Hau'oli Honeycomb (mockup: the design files): the Pokemon to offer,
// both offers, the yes, the trade on its way, the evolution. Pure code: tests/online_trade_styled_test.cpp. OnlineTrade.cpp reads
// the game, shows them and takes their taps (Theme's prompt hits; on the offers' page each answer is its button).

#include "Screens/OnlineBattleStyled.hpp"
#include "Screens/OnlineTrade.hpp"

namespace OneScreen
{
namespace Screens
{
    // The clock's cursor is the box's (BoxData.hpp: 0-29 the box, 30-35 the party) or the offer's answer; its window the question.
    void DrawTradeBoxStyled(UI::Canvas &canvas, const TradeBoxView &view, bool honey, const LinkClock &clock);
    void DrawOfferStyled(UI::Canvas &canvas, const TradeOfferView &view, bool honey, const LinkClock &clock);
    // `behind`: the offer, dimmed under the card (nullptr: the title alone).
    void DrawTradeConfirmStyled(UI::Canvas &canvas, const TradeConfirmView &view, const TradeOfferView *behind, bool honey, const LinkClock &clock);
    void DrawTradeSendStyled(UI::Canvas &canvas, const TradeSendView &view, bool honey, const LinkClock &clock);
    void DrawTradeEvolutionStyled(UI::Canvas &canvas, const TradeSendView &view, bool honey, const LinkClock &clock);
}
}
