#pragma once

// Stars Deluxe: the link trade's card picker, pure so a fake partner can drive
// it on the PC (tests/link_trade_test.cpp). OnlineTrade.cpp reads the game's trade layout each
// frame into a TradeIn and shows the card PickTrade returns; the game's own screen is under it.
//
// SD_LINK_TRADE_FIX (Screens/OnlineTrade.cpp, default 1): the 09 "confirming" card only right after
// the 08 offer. Before it, a pair of offers from a trade that was cancelled, declined or cut off
// stayed "live": back in the trade box, any prompt of the game's without a list (its "Choose a
// Pokémon" line, a partner's message) showed "Trading X for Y, {partner} is confirming" for a trade
// nobody had agreed to. The player can't lose a Pokémon to it (the game decides), but it says a trade
// is going through when it isn't.

#include <cstdint>

namespace OneScreen
{
    namespace LinkTrade
    {
        enum class TradeScreen : uint8_t { None, Box, Offer, Confirm, Send, Evolve };

        // What the trade layout shows this frame.
        struct TradeIn
        {
            bool boxScene = false;    // the scene is "Box" (the link trade box)
            bool offerList = false;   // the partner's offer is named and the game's four answers are up (08)
            int choice = -1;          // 08's cursor (0 Trade, 1 Check Yours, 2 Check Partner's, 3 Cancel)
            bool asked = false;       // the game's question line holds text
            bool list = false;        // a choice list is up
            bool notice = false;      // a game notice is up (an error, "the trade was cancelled")
            bool boxActive = false;   // the box view itself reads (cursor, tray)
            bool evolving = false;    // "... is evolving!" (11)
            bool demo = false;        // the trade scene or its demo text (10)
        };

        // Their card on 08, from one frame to the next (TheirCardStep).
        struct TheirCardState
        {
            bool up = false;       // 08 was up last frame
            uint32_t since = 0;    // frames since their Pokémon was last looked up
        };

        struct TradeState
        {
            TheirCardState theirs;
            bool havePair = false;            // both offers known (08 was shown)
            bool traded = false;              // the trade scene was shown for that pair
            TradeScreen last = TradeScreen::None;
            uint32_t sinceOffer = 0xFFFFFFFFu;   // frames since 08 was last shown
            int offerChoice = -1;                // 08's cursor when it was last shown
        };

        // "Trade" on 08 to the game's "Communicating..." is a few frames of neither; anything past
        // this is not that answer.
        constexpr uint32_t ConfirmAfterOffer = 30;

        inline TradeScreen PickTrade(const TradeIn &in, TradeState &st, bool fix)
        {
            if (st.sinceOffer != 0xFFFFFFFFu) st.sinceOffer++;
            TradeScreen out = TradeScreen::None;
            // The answer to 08 was "Trade" (its cursor on the first answer as the list closed),
            // a moment ago; or it is the same 09 going on.
            const bool fresh = !fix || st.last == TradeScreen::Confirm
                            || (st.sinceOffer <= ConfirmAfterOffer && st.offerChoice == 0);
            if (in.boxScene && in.offerList)
            {
                st.havePair = true;
                st.traded = false;
                st.sinceOffer = 0;
                st.offerChoice = in.choice;
                out = TradeScreen::Offer;
            }
            else if (st.havePair && !st.traded && in.boxScene && in.asked && !in.list && !in.notice && fresh)
                out = TradeScreen::Confirm;
            else if (in.boxActive)
            {
                if (st.traded) st.havePair = st.traded = false;   // back in the box after a trade
                out = TradeScreen::Box;
            }
            else if (st.havePair && in.evolving)
            {
                st.traded = true;
                out = TradeScreen::Evolve;
            }
            else if (st.havePair && in.demo)
            {
                st.traded = true;
                out = TradeScreen::Send;
            }
            if (fix && in.notice && !st.traded) st.sinceOffer = 0xFFFFFFFFu;   // a notice ends the answer
            st.last = out;
            return out;
        }

        // What to do about the partner's card this frame. It used to be replaced only
        // when the name on screen changed, so a second Pikachu, in the same session or the next trade,
        // was shown with the first one's nature, ability, item, moves and shiny star.
        //   StartOver: a new card (name and species only), then look their Pokémon up;
        //   LookUp:    look it up; a different PID replaces the card;
        //   Keep:      nothing to do.
        // An offer that opens always starts over. While it is up it is looked up again four times a
        // second, for a name on screen that was ahead of the game's own copy of the Pokémon.
        enum class TheirCard : uint8_t { Keep, LookUp, StartOver };
        constexpr uint32_t LookUpEvery = 15;

        // `offer`: 08 is up; `sameName`: its name is the card's; `complete`: the card has its details.
        // `fix` false: as before.
        inline TheirCard TheirCardStep(TheirCardState &st, bool offer, bool sameName, bool complete, bool fix)
        {
            const bool opened = offer && !st.up;
            st.up = offer;
            if (!offer) return TheirCard::Keep;
            st.since++;
            if (!sameName || (fix && opened))
            {
                st.since = 0;
                return TheirCard::StartOver;
            }
            if (!complete || (fix && st.since >= LookUpEvery))
            {
                st.since = 0;
                return TheirCard::LookUp;
            }
            return TheirCard::Keep;
        }

        // The field again: the link trade is over.
        inline void TradeLeft(TradeState &st) { st = TradeState(); }
    }
}
