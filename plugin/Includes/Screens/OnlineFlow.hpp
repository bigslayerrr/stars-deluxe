#pragma once

// Stars Deluxe: the game's own prompts in a link flow (gate 18 Dec,
// gaps 1-5, 11, 16): the Plaza's X / Y menus, the guest list, a question's Yes /
// No, NBR's buttons, the battle video question, notices and messages. Read from the layout
// (OnlineNativeRead, OnlinePlaza.cpp), shown as our card (DrawOnlineNativeCard); a list keeps
// its own cursor and A taps the game's button, B goes to the game. Also START on 05 (the link
// pick screen) taps the game's Confirm.

#include <string>

#include "Screens/OnlineBattle.hpp"
#include "Screens/OnlinePlaza.hpp"

namespace CTRPluginFramework { class Screen; }

namespace OneScreen
{
    enum class NativeKind : unsigned char { None, Notice, PlazaMenu, Guests, Question, Video, Nbr, Message };

    // What the card shows for the panes read now, and where A taps for each choice (bottom-screen
    // touch, 0-319 / 0-239). `scene`: the game's scene ("Battle" shows no message card).
    // Where a choice goes to the game: a tap on its button, or one of the game's own keys. The team pick's "You'll battle with
    // your Party. Is it OK?" takes no taps (eight spots tried on the device, 23 Dec): A is its Yes, B its No.
    // Closed: a Plaza menu entry that goes on the Internet (IsInternetChoice): A on it opens nothing, the card says why.
    enum class NativeAnswer : unsigned char { Tap, KeyA, KeyB, Closed };
    struct NativePrompt
    {
        NativeKind kind = NativeKind::None;
        OnlineNativeCardView card;
        int tapX[8] = {}, tapY[8] = {};
        NativeAnswer answer[8] = {};
    };
    // A message that only asks to wait (no prompt, no chip), in any of the game's languages.
    bool IsWaitMessage(const std::string &message);
    // A Plaza menu entry that goes on the Internet, as the game's English names them: GTS and Wonder Trade. Other languages (and
    // the Battle Spot): false, and the scene check (OnlineInternetScene) catches them where they ask in that scene.
    bool IsInternetChoice(const std::string &text);
    // What the card says where the Internet was asked for: its heading and its line under it.
    std::string InternetClosedTitle(void);
    std::string InternetClosedBody(void);
    // `link`: the link the player started on the Plaza (OnlineNotedMode), whose title stands over the guest list it opens.
    NativePrompt BuildNativePrompt(const OnlineNativeText &text, const std::string &scene, OnlineMode link = OnlineMode::None);
    // A layout pane's centre (centre 0, up +y) as a touch.
    void NativeTouch(float x, float y, int &tx, int &ty);

    // Link Trade, choosing from the party (07): our page draws it in two columns (0 2 4 on the left, 1 3 5 on the right), the game
    // has it as one list (Down from 0 is 1, Right goes into the box; device, 23 Dec). A move of ours on the drawing, from party slot
    // `slot`, as the game's presses: `steps` Down (> 0) or Up (< 0) through its list, or `own`: the key itself (Right from the right
    // column: into the box, as before). Neither: nothing that way (Up from the top row, Down from the bottom one, Left from the left
    // column).
    enum class PartyDir : unsigned char { Up, Down, Left, Right };
    struct TradePartyMove { int steps = 0; bool own = false; };
    TradePartyMove TradePartyStep(int slot, PartyDir dir);

#ifdef __3DS__
    void OnlineFlowUpdate(const std::string &scene);                    // plugin thread, every frame
    bool OnlineFlowOnScreen(const CTRPluginFramework::Screen &screen);  // OSD callback
    bool OnlineFlowTakesTaps(void);     // its answers and hints take taps (phones, Mac)
    // The link pick screen's Confirm, as START there does: a tap on the game's own button.
    void OnlineFlowConfirmTeam(void);
    // The game's text read shows the Plaza's quit question (a question with no buttons read, in
    // the Plaza field): the quit view, where its pixel check missed (Android tester, 19 Dec).
    bool OnlineFlowPlazaQuitAsked(void);
    // Console: `online native` (what the card would show now).
    std::string OnlineFlowStatus(void);
#endif
    // The game said something in the trade box (a message or question) since the last clear.
    // Outside __3DS__: OnlineTrade.cpp calls it and the host tests build it whole.
    bool OnlineFlowBoxNotice(void);
    void OnlineFlowClearBoxNotice(void);
    void OnlineFlowNoteBoxNotice(void);
    bool OnlineFlowShown(void);         // its card is up
    // One of both offers' answers, as X, Y or B there: 1 Check Yours, 2 Check Partner's, 3 Cancel (taps on the game's buttons).
    void OnlineFlowTradeAnswer(int answer);
    bool OnlineFlowOverOffer(void);     // the page about one Pokemon lies over both offers
    std::string OnlineFlowTakeLog(void);    // a line for the log since the last call ("" none)
}
