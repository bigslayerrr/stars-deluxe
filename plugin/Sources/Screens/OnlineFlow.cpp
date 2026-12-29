#include "Screens/OnlineFlow.hpp"

#include <algorithm>
#include <string>
#include <vector>

#include "Lang.hpp"

#ifdef __3DS__
#include <CTRPluginFramework.hpp>

#include "Buttons.hpp"
#include "InputCapture.hpp"
#include "Cursor.hpp"
#include "LinkGuard.hpp"
#include "Panel.hpp"
#include "Screens/Dialogue.hpp"
#include "Screens/FestivalPlaza.hpp"
#include "Screens/OnlineTrade.hpp"
#include "Screens/GameMessageStyled.hpp"
#include "Screens/LinkTimes.hpp"
#include "Screens/PlazaStyled.hpp"
#include "Screens/PromptTaps.hpp"
#include "Screens/SubScreens.hpp"
#include "UI/Device.hpp"
#include "UI/Record.hpp"
#include "UI/SplitLayer.hpp"
#include "UI/Theme.hpp"
#endif

namespace OneScreen
{
    void NativeTouch(float x, float y, int &tx, int &ty)
    {
        tx = std::max(0, std::min(319, (int)(160.f + x + 0.5f)));
        ty = std::max(0, std::min(239, (int)(120.f - y + 0.5f)));
    }

    // The message window's text: the one block, else its two lines.
    static std::string Message(const OnlineNativeText &t)
    {
        if (!t.block.empty()) return t.block;
        if (t.line1a.empty()) return t.line1b;
        return t.line1b.empty() ? t.line1a : t.line1a + " " + t.line1b;
    }

    static bool EndsWith(const std::string &s, const char *tail);

    // `word` in `s`, not as a part of a longer word.
    static bool HasWord(const std::string &s, const std::string &word)
    {
        const auto letter = [](unsigned char c) { return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c >= 0x80; };
        for (size_t at = s.find(word); at != std::string::npos; at = s.find(word, at + 1))
            if ((at == 0 || !letter((unsigned char)s[at - 1]))
                && (at + word.size() == s.size() || !letter((unsigned char)s[at + word.size()])))
                return true;
        return false;
    }

    // Whether a message only asks to wait: it has no prompt then, so no "A OK" chip.
    // It ends in dots, or its last sentence asks to wait in one of the game's languages. (Only
    // English was known, so elsewhere a chip that did nothing was drawn.) The words are the usual
    // ways to ask it, not the game's own lines, which weren't available: a wait worded otherwise
    // keeps the chip, as before.
    bool IsWaitMessage(const std::string &message)
    {
        std::string m = message;
        while (!m.empty() && (m.back() == ' ' || m.back() == '\n')) m.pop_back();
        if (EndsWith(m, "...") || EndsWith(m, "…") || EndsWith(m, "wait.") || EndsWith(m, "wait")) return true;

        while (!m.empty() && (m.back() == '.' || m.back() == '!')) m.pop_back();
        std::string last = m;
        for (const char *stop : { ".", "!", "?", "\n", "…", "。" })
        {
            const size_t at = last.rfind(stop);
            if (at != std::string::npos && at + std::string(stop).size() < last.size()) last = last.substr(at + std::string(stop).size());
        }
        for (char &c : last)
            if (c >= 'A' && c <= 'Z') c = (char)(c - 'A' + 'a');
        // "Kai te espera" and "Kai wartet" say who waits; asking for it takes a second word too.
        static const char *const ask[] = { "favor", "momento", "bitte", "moment", "attimo", "prego", "veuillez", "instant" };
        static const char *const wait[] = { "espera", "espere", "esperar", "aguarda", "aguarde", "warten", "warte", "attendi",
                                            "attendere", "attendete", "patienter", "attendre" };
        bool asks = false, waits = HasWord(last, "patientez");
        for (const char *w : ask) asks |= HasWord(last, w);
        if (asks)
            for (const char *w : wait) waits |= HasWord(last, w);
        for (const char *w : { "お待ち", "おまち", "待って", "まって", "기다려", "请稍", "請稍" })
            waits |= last.find(w) != std::string::npos;
        return waits;
    }

    static bool EndsWith(const std::string &s, const char *tail)
    {
        const size_t n = std::char_traits<char>::length(tail);
        return s.size() >= n && s.compare(s.size() - n, n, tail) == 0;
    }

    bool IsInternetChoice(const std::string &text)
    {
        // The Plaza's Trade menu: Link Trade / GTS / Wonder Trade (as the menus were first seen). The Battle menu's Battle Spot
        // and Download Rules still open: where they ask for the Internet in its scene, the card says the same there.
        // English names; "GTS" is the same in German (Link-Tausch / GTS / Wundertausch), so it's caught there too. A name not
        // caught here (Wundertausch) goes on to the Connection scene, whose card says the same.
        return HasWord(text, "GTS") || text.find("Wonder Trade") != std::string::npos;
    }

    std::string InternetClosedTitle(void)
    {
        return TR("online.internet.title", "This needed Nintendo's servers.",
                  "Online: the heading where the game wants the Internet (GTS, Wonder Trade, Battle Spot). Max 34");
    }

    std::string InternetClosedBody(void)
    {
        return TR("online.internet.body", "They have closed. Link Trade and Link Battle with friends still work.",
                  "Online: the line under online.internet.title. Max 80");
    }

    TradePartyMove TradePartyStep(int slot, PartyDir dir)
    {
        TradePartyMove m;
        if (slot < 0 || slot > 5) return m;
        const bool right = slot % 2 == 1;
        switch (dir)
        {
        case PartyDir::Up:    if (slot >= 2) m.steps = -2; break;
        case PartyDir::Down:  if (slot <= 3) m.steps = 2; break;
        case PartyDir::Left:  if (right) m.steps = -1; break;
        case PartyDir::Right: if (right) m.own = true; else m.steps = 1; break;
        }
        return m;
    }

    static void List(NativePrompt &p, const std::vector<OnlineNativeButton> &buttons)
    {
        p.card.choices.clear();
        for (size_t i = 0; i < buttons.size() && i < 8; i++)
        {
            p.card.choices.push_back(buttons[i].text);
            NativeTouch(buttons[i].x, buttons[i].y, p.tapX[i], p.tapY[i]);
        }
    }

    // The guest list's own scene, for Link Battle and Link Trade alike (device, 24 Dec). Only there can our empty page come up:
    // other pages may have rows with the same names.
    static const char *const GuestListScene = "JoinFestaPlayerListSelect";

    NativePrompt BuildNativePrompt(const OnlineNativeText &t, const std::string &scene, OnlineMode link)
    {
        NativePrompt p;
        const std::string message = Message(t);
        if (OnlineInternetScene(scene))
        {
            // On the way to the Internet (GTS, Wonder Trade): its questions, its "Connecting. Please stand by..." and whatever it
            // says when it gives up. Nobody can be on the other side: no link title over it (the scene's default said Link
            // Battle), and what it asks is answered No (its No button, else its B), so nothing is saved for a wait that can't end.
            const bool asks = t.commands.size() >= 2 || EndsWith(message, "?") || EndsWith(message, "\xEF\xBC\x9F");
            if (!asks && message.empty() && t.notice.empty()) return p;
            p.card.title = InternetClosedTitle();
            p.card.body = InternetClosedBody();
            if (asks)
            {
                p.kind = NativeKind::Question;
                p.card.choices = { TR("online.back", "Back", "Online screens: B prompt. Max 14") };
                p.card.cursor = 0;
                if (t.commands.size() >= 2) NativeTouch(t.commands[1].x, t.commands[1].y, p.tapX[0], p.tapY[0]);   // No, under Yes
                else p.answer[0] = NativeAnswer::KeyB;
            }
            else
            {
                p.kind = NativeKind::Message;
                p.card.okChip = !t.notice.empty() || !IsWaitMessage(message);   // A is still the game's
            }
            return p;
        }
        // In order: a notice covers everything; the Plaza menus and the guest list are the
        // Plaza's own; a question's buttons; NBR's; a message alone last.
        if (!t.notice.empty())
        {
            p.kind = NativeKind::Notice;
            p.card.body = t.notice;
            p.card.okChip = true;
        }
        else if (!t.plazaC.empty() || !t.plazaB.empty())
        {
            const bool c = !t.plazaC.empty();
            p.kind = NativeKind::PlazaMenu;
            p.card.title = c ? t.msgC : t.msgB;
            List(p, c ? t.plazaC : t.plazaB);
            for (size_t i = 0; i < p.card.choices.size(); i++)
                if (IsInternetChoice(p.card.choices[i])) p.answer[i] = NativeAnswer::Closed;
        }
        else if (!t.video.empty())
        {
            p.kind = NativeKind::Video;
            p.card.title = message;
            List(p, t.video);
        }
        else if (t.commands.size() >= 2)
        {
            p.kind = NativeKind::Question;
            p.card.title = message;
            List(p, t.commands);
        }
        else if (!t.guests.empty())
        {
            p.kind = NativeKind::Guests;
            p.card.title = TR("online.flow.guests", "Guests in your Plaza", "Online: the guest list's heading. Max 30");
            List(p, t.guests);
        }
        else if (t.nbr.size() >= 2 && !message.empty() && scene == "TeamSelect")
        {
            // The team pick's own "You'll battle with your Team 1. Is it OK?" Yes / No
            // (ButtonS_00 / 01 there too). The game takes its buttons there, not taps on them.
            p.kind = NativeKind::Question;
            p.card.title = message;
            List(p, t.nbr);
            p.answer[0] = NativeAnswer::KeyA;
            p.answer[1] = NativeAnswer::KeyB;
        }
        else if (scene == "TeamSelect" && (EndsWith(message, "?") || EndsWith(message, "\xEF\xBC\x9F")))
        {
            // That question with its Yes / No gone: answered (after No the game is back at its team list, which
            // shows; the window keeps the old line). Nothing of ours.
        }
        else if (!t.nbr.empty() && scene == "NBR")
        {
            p.kind = NativeKind::Nbr;
            p.card.title = message;
            List(p, t.nbr);
        }
        else if (t.noGuests && message.empty() && scene == GuestListScene)
        {
            // Nobody in the guest list yet: the same page, a line instead of the names. The game fills its list only as the page opens (seen: 60 s with a guest there).
            p.kind = NativeKind::Guests;
            p.card.title = TR("online.flow.guests", "Guests in your Plaza", "Online: the guest list's heading. Max 30");
            p.card.body = TR("online.flow.no_guests", "Nobody is here yet. Go back and look again to see new guests.",
                             "Online: the guest list with nobody in it. Max 80");
            p.card.emptyList = true;
        }
        else if (!message.empty() && scene != "Battle")
        {
            // A wait ("Communicating... Please wait.") has no prompt; anything else waits for A.
            p.kind = NativeKind::Message;
            p.card.body = message;
            const bool asks = EndsWith(message, "?") || EndsWith(message, "\xEF\xBC\x9F");   // ? or full-width ？
            p.card.yesNoChips = asks;
            p.card.okChip = !asks && !IsWaitMessage(message);
        }
        if (!p.card.choices.empty()) p.card.cursor = 0;
        // Alola Edge / Honeycomb: whose title stands over it; the lobby is a page of its own. The guest list is the Plaza's, for
        // the link the player started there: its scene says nothing about which (after Y "Link Trade" it said Link Battle, the
        // default of a scene that isn't the field or the box; device, 23 Dec). The trade's and the battle's own scenes say
        // which; any other scene the link known (the Plaza's Battle / Trade, the invite, a wait line naming it), else Battle.
        // The game's "Attention!" notice (Message_L10) only comes before a trade: the game's other notices of that kind are
        // the GTS's and Mystery Gift's (neither in a link), and in a link the pane is in the trade's layout alone (device dumps
        // 09, 11; none in a battle's). Before a trade it said Link Battle (device, 24 Dec); the invited player may have no
        // mode noted, and a mode noted earlier may be another link's.
        const bool tradeScene = scene == "Box" || scene == "P2PTrade" || scene == "Evolution" || scene == "Zukan";
        const bool battleScene = scene == "NBR" || scene == "RegulationSelect" || scene == "TeamSelect" || scene == "Battle";
        if (p.kind == NativeKind::Guests) p.card.mode = link;
        else if (scene.compare(0, 5, "Field") == 0) p.card.mode = OnlineMode::None;
        else if (p.kind == NativeKind::Notice || tradeScene) p.card.mode = OnlineMode::Trade;
        else if (battleScene) p.card.mode = OnlineMode::Battle;
        else p.card.mode = link != OnlineMode::None ? link : OnlineMode::Battle;
        p.card.page = p.kind == NativeKind::Nbr;
        return p;
    }

    static volatile bool s_boxNotice = false;
    bool OnlineFlowBoxNotice(void) { return s_boxNotice; }
    void OnlineFlowClearBoxNotice(void) { s_boxNotice = false; }
    void OnlineFlowNoteBoxNotice(void) { s_boxNotice = true; }

#ifdef __3DS__
    using namespace CTRPluginFramework;

    static Mutex s_lock;
    static bool s_dirty = false;
    static UI::SplitLayer s_layer;
    static NativePrompt s_now;              // plugin thread
    static OnlineNativeCardView s_draw;     // under s_lock
    static bool s_drawOn = false;           // under s_lock
    static LinkTimes s_times;               // under s_lock: Alola Edge / Honeycomb
    // The drawn card's tap areas (layer space): its chips and its choice plates, in order.
    static std::vector<UI::Theme::PromptHit> s_hits;   // under s_lock
    static std::vector<UI::Rect> s_plates;              // under s_lock
    static volatile bool s_plazaQuitAsked = false;     // OnlineFlowPlazaQuitAsked
    static constexpr u32 TouchOwner = 1u << 16;         // CursorHideTouch (OnlinePlaza has 1 << 15)
    static volatile bool s_shown = false, s_takesTaps = false;
    static bool s_capturing = false;
    static int s_cursor = 0;
    static bool s_closedAsked = false;      // an Internet entry was chosen on the menu up now (NativeAnswer::Closed)
    static NativeKind s_kind = NativeKind::None;
    static std::vector<std::string> s_choices;
    static u32 s_tapHold = 0;               // frames the card stays down after a tap
    static s32 s_stickWas = 0;
    static u32 s_sendKey = 0;               // the game's own key for the answer given (NativeAnswer), once A is up

    static constexpr u32 ListKeys = KEY_A | KEY_DUP | KEY_DDOWN;

    static u32 s_capKeys = 0;
    static bool s_checking = false;         // 08's X / Y opened the game's status page
    static bool s_checkSeen = false;        // ... and the HD details page has shown it
    static u32 s_checkWait = 0;             // frames until it has to be up: no A meanwhile, the game's cursor stands on Trade
    static bool s_overOffer = false;        // the page about one Pokemon is up over 08, however it was opened
    static u32 s_offerAgo = 1000;           // frames since 08 was up
    static u32 s_pageAgo = 1000;            // frames since such a page was readable
    static std::string s_logLine;           // OnlineFlowTakeLog

    bool OnlineFlowOverOffer(void) { return s_overOffer; }

    // Begun or ended only when the set changes. Never touch: A taps the game's button.
    static void Capture(u32 keys, bool stick)
    {
        if (keys == s_capKeys) return;
        s_capKeys = keys;
        if (keys == 0)
        {
            if (s_capturing) InputCaptureEnd(CaptureOnlineFlow);
            s_capturing = false;
            return;
        }
        InputCaptureBegin(keys, stick, false, CaptureOnlineFlow);
        s_capturing = true;
    }

    // With the game's L = A, L is also half of L + R (the game's own screen): it counts as A when it is let go without R.
    struct LAsA
    {
        bool down = false, clean = false;
        // Every frame. `may`: an A pressed now would count. True: L was let go, and counts.
        bool Step(bool on, u32 held, bool may)
        {
            const bool l = on && (held & KEY_L) != 0;
            if (l && !down) clean = may;
            if (l && (held & KEY_R)) clean = false;
            const bool out = on && down && !l && clean;
            down = l;
            return out;
        }
    };

    static void Tap(int x, int y)
    {
        CursorHideTouch(TouchOwner, false);   // the card's own tap must reach the game
        CursorMoveTo((u32)x, (u32)y);
        CursorTap(4);
    }

    // 07, Link Trade, the party: a move of ours (TradePartyStep) as the game's presses, one at a time, each once the game's cursor has
    // taken the last one (20 frames on without that: no more blind ones). They go through the action layer (Buttons.hpp), past our
    // capture of the D-pad, which keeps the player's own presses from the game. True while a move is under way.
    static constexpr u32 PartyKeys = KEY_DUP | KEY_DDOWN | KEY_DLEFT | KEY_DRIGHT;
    static int s_partyLeft = 0;             // presses still to give: Down (> 0) or Up (< 0)
    static u32 s_partyOwn = 0;              // or this key as it is, once
    static u32 s_partyHeld = 0;             // frames the press under way stays down
    static int s_partyFrom = -1;            // the slot that press left, until the game's cursor moves off it
    static u32 s_partyWait = 0;
    static s32 s_partyStickWas = 0;
    static bool PartyPresses(int slot)
    {
        if (s_partyHeld > 0)
        {
            if (--s_partyHeld == 0) ButtonsActionSet(0);
            return true;
        }
        if (s_partyFrom >= 0)
        {
            if (slot == s_partyFrom && ++s_partyWait < 20) return true;
            if (slot == s_partyFrom) { s_partyLeft = 0; s_partyOwn = 0; }
            s_partyFrom = -1;
        }
        if (slot < 0) { s_partyLeft = 0; s_partyOwn = 0; }
        if (s_partyLeft == 0 && s_partyOwn == 0) return false;
        u32 key = s_partyOwn;
        if (key != 0) s_partyOwn = 0;
        else
        {
            key = s_partyLeft > 0 ? (u32)KEY_DDOWN : (u32)KEY_DUP;
            s_partyLeft += s_partyLeft > 0 ? -1 : 1;
        }
        ButtonsActionSet(key);
        s_partyHeld = 2;
        s_partyFrom = slot;
        s_partyWait = 0;
        return true;
    }

    void OnlineFlowConfirmTeam(void)
    {
        // 05's Confirm (Parts_OK, the pick screen's bottom right; gate 18 Dec).
        Tap(238, 223);
        s_tapHold = 20;
    }

    void OnlineFlowTradeAnswer(int answer)
    {
        // 08's game buttons are touch only (Command_01..03, right column; gate 18 Dec).
        if (answer < 1 || answer > 3) return;
        OnlineTradeFreeTouch();     // 08 keeps every touch from the game while it takes taps itself: X, Y and B did nothing
        Tap(295, 79 + 28 * answer);
        s_tapHold = 20;
        if (answer < 3) { s_checking = true; s_checkSeen = false; }
        s_checkWait = answer < 3 ? 60 : 0;
    }

    std::string OnlineFlowTakeLog(void)
    {
        std::string out;
        out.swap(s_logLine);
        return out;
    }

    void OnlineFlowUpdate(const std::string &scene)
    {
        NativePrompt p;
        OnlineNativeText text;
        // The page about one Pokemon over 08: from X / Y, a tap, or A on the game's own cursor. The game's answers may read as gone
        // for a moment before it comes, and the page itself for a moment while it's up: half a second and 10 frames are let pass.
        // The box, or 08 again without the page, ends it at once.
        const bool detailsUp = OnlineTradeBoxActive() && BoxDetailsShown();
        s_offerAgo = OnlineTradeOfferShown() ? 0 : std::min<u32>(s_offerAgo + 1, 1000);
        s_pageAgo = detailsUp ? 0 : std::min<u32>(s_pageAgo + 1, 1000);
        const bool overOffer = (detailsUp || !OnlineTradeShown()) && (s_overOffer || s_offerAgo <= 30 || s_checkWait > 0) && s_pageAgo <= 10;
        if (overOffer) s_checking = detailsUp;
        else if (s_overOffer) s_checking = s_checkSeen = false;     // over, however it ended: the next Summary's B is its own
        if (overOffer != s_overOffer)
        {
            char line[96];
            std::snprintf(line, sizeof(line), "online: the page over both offers %s, %u frames after the offers", overOffer ? "up" : "gone", (unsigned)s_offerAgo);
            s_logLine = line;
        }
        s_overOffer = overOffer;
        if (s_checkWait > 0) s_checkWait--;

        // The same under the page about one Pokemon: 08 is away there, and the game's own question came up as a card over the page.
        const bool tradeBox = detailsUp || s_overOffer || (OnlineTradeShown() && scene == "Box");
        const bool ours = OnlineBattleShown() || (OnlineTradeShown() && !tradeBox) || OnlinePlazaShown();
        // An answer the game takes as a key: pressed once the player's A is up. Until then the end of our capture still hides A
        // from the game (MaskPadSamples), a press of ours with it. The card stays down meanwhile, so nothing takes A back.
        if (s_sendKey != 0)
        {
            if ((CaptureRealHeld() & KEY_A) == 0)
            {
                ButtonsPress(s_sendKey, 4);
                s_sendKey = 0;
                s_tapHold = 20;
            }
            else if (s_tapHold < 2)
                s_tapHold = 2;
        }
        if (OnlineSessionActive() && OnlineNativeRead(text) && !ours && s_tapHold == 0)
        {
            p = BuildNativePrompt(text, scene, OnlineNotedMode());
            if (tradeBox && p.kind == NativeKind::Message && (p.card.okChip || p.card.yesNoChips)) s_boxNotice = true;
            if (tradeBox && (p.kind != NativeKind::Message || !p.card.okChip)) p = NativePrompt();
        }
        if (s_tapHold > 0) s_tapHold--;
        // The game's "The battle will end because somebody ended communication." names nobody:
        // say who (English game text only; other languages keep the game's words).
        if (p.kind == NativeKind::Message && p.card.body.find("somebody ended communication") != std::string::npos)
        {
            const std::string who = OnlinePartner();
            if (!who.empty())
                p.card.body = Lang::Fill(TR("online.flow.partner_ended", "{name} stopped playing, so the battle is over.",
                                            "Online: the partner left the battle lobby. Max 70"), { { "name", who } });
        }
        // The Plaza's quit view: a message and one Quit button, X cancels (B does nothing). Found
        // by its pixels or, where those missed (an Android handheld: the card stayed a
        // message whose A / B the game ignores, so nobody could leave), by the text read alone:
        // in the Plaza field the only question without buttons is this one.
        const bool quitAsked = p.kind == NativeKind::Message && scene == "FieldRo" && p.card.yesNoChips;
        s_plazaQuitAsked = quitAsked;
        const bool plazaQuit = p.kind == NativeKind::Message && scene == "FieldRo" && (FestivalPlazaQuitShown() || quitAsked);
        if (plazaQuit)
        {
            p.kind = NativeKind::Question;
            p.card.title = p.card.body;
            p.card.body.clear();
            p.card.okChip = p.card.yesNoChips = false;
            p.card.choices = { TR("online.plaza.leave", "Leave the Plaza", "Plaza quit question: the leave answer. Max 20"),
                               TR("online.plaza.stay", "Stay", "Plaza quit question: the stay answer. Max 20") };
            p.tapX[0] = 160; p.tapY[0] = 118;
            p.card.plazaQuit = true;
        }

        // A new list starts at its top; the same list keeps its cursor.
        if (p.kind != s_kind || p.card.choices != s_choices)
        {
            s_cursor = plazaQuit ? 1 : 0;   // Stay: X is easy to hit by mistake
            s_closedAsked = false;
        }
        s_kind = p.kind;
        s_choices = p.card.choices;
        // GTS or Wonder Trade was chosen here: the menu stays, its question says why, until the menu goes.
        if (s_closedAsked) { p.card.title = InternetClosedTitle(); p.card.body = InternetClosedBody(); }
        const int n = (int)p.card.choices.size();

        u32 want = 0;
        bool stick = false;
        const bool lIsA = GameLIsA();
        const u32 aKeys = KeysOfA(lIsA);
        const u32 nowMs = (u32)osGetTime();
        // What is asked. A counts once nobody has pressed it for 0.4 s since it came up (KeyGuard): entry 0 is mostly "Yes".
        u32 asked = TapGuard::Of(p.card.title, TapGuard::Of(p.card.body, (u32)p.kind));
        for (const std::string &c : p.card.choices) asked = TapGuard::Of(c, asked);
        static KeyGuard s_cardGuard, s_lGuard;
        static LAsA s_cardL, s_offerL;
        const u32 heldNow = CaptureRealHeld() | CaptureRealPressed();
        const bool cardA = n > 0 && s_cardGuard.Settled(asked, (heldNow & aKeys) != 0, nowMs);
        const bool cardL = s_cardL.Step(lIsA && n > 0, heldNow, cardA);
        // Two choices side by side (no body: ChoiceModal) also step with left / right.
        const bool sideBySide = n == 2 && p.card.body.empty();
        // The Plaza's menus and guest list close on the game's touch Back (bottom left), not B.
        const bool plazaBack = p.kind == NativeKind::PlazaMenu || p.kind == NativeKind::Guests || plazaQuit;
        if (n > 0)
        {
            want = ListKeys | (sideBySide ? (u32)(KEY_DLEFT | KEY_DRIGHT) : 0u) | (plazaBack ? (u32)KEY_B : 0u);
            stick = true;
        }
        else if (p.card.emptyList)
        {
            // As under the names: A and the D-pad are ours, for nothing here (they went to the game's page behind it), and the
            // game's page closes on its touch Back.
            want = ListKeys | KEY_B;
            stick = true;
        }
        else if (OnlineTeamPickShown())
            want = KEY_START;
        else if (OnlineTradeOfferShown())
        {
            want = KEY_B | KEY_X | KEY_Y;
            // The game's cursor starts on Trade: the A that offered ours, pressed once more, said yes to a Pokémon only just shown,
            // or to the one the partner had just changed theirs for.
            static KeyHold s_offerHold;
            if (s_offerHold.Keep(OnlineTradeOfferKey(), (heldNow & KEY_A) != 0, nowMs)) want |= KEY_A;
            // L is never the game's here: let go without R, it is the game's A.
            if (lIsA) want |= KEY_L;
            const bool lMay = s_lGuard.Settled(OnlineTradeOfferKey(), (heldNow & KEY_L) != 0, nowMs) && !(want & KEY_A) && s_checkWait == 0;
            if (s_offerL.Step(lIsA, heldNow, lMay) && !(want & KEY_A)) ButtonsPress(KEY_A, 4);
            if (s_checkWait > 0) want |= aKeys;
        }
        else if (s_overOffer && !p.card.okChip && !OnlinePlazaShown())     // a card of ours (the connection was lost): its A closes it
        {
            // The game's four answers are still there below, with its cursor on one of them: only our B counts, as Cancel's tap.
            want = KEY_B | KEY_X | KEY_Y | PartyKeys | aKeys;
            stick = true;
        }
        else if (s_checkWait > 0 && !p.card.okChip && !OnlinePlazaShown())
            want = aKeys;       // 08 went before the page came
        // 07 with the game's cursor in the party (or a move of ours on its way there): the D-pad and the circle pad are ours.
        const int partySlot = OnlineTradePartySlot();
        if (want != 0 || p.kind != NativeKind::None) { s_partyLeft = 0; s_partyOwn = 0; }   // something else came up: no more presses
        const bool partyBusy = PartyPresses(partySlot);
        const bool party = want == 0 && p.kind == NativeKind::None && (partySlot >= 0 || partyBusy);
        if (party)
        {
            // No A before the game's cursor is where 07 shows it going: it offered the Pokémon on the way.
            want = PartyKeys | (partyBusy ? aKeys : 0u);
            stick = true;
        }
        if (s_checking && BoxDetailsShown()) s_checkSeen = true;
        if (!OnlineTradeBoxActive() || (s_checkSeen && OnlineTradeOfferShown())) s_checking = s_checkSeen = false;
        // Taps on the card where taps land on the picture (phones without a second screen,
        // Mac): a plate picks that choice, a chip is its button. They used to fall through to
        // the game's hidden touch screen: on the Plaza's quit card, "Leave the Plaza" missed the
        // game's Quit button and the empty card above the plates hit it (tester, 19 Dec).
        s_lock.Lock();
        const std::vector<UI::Theme::PromptHit> hits = s_drawOn ? s_hits : std::vector<UI::Theme::PromptHit>();
        const std::vector<UI::Rect> plates = s_drawOn ? s_plates : std::vector<UI::Rect>();
        s_lock.Unlock();
        // Not while the game's own screen is up (L + R): a finger there is the game's.
        const bool takes = p.kind != NativeKind::None && (!hits.empty() || !plates.empty()) && UI::Record::HostTapsOnPicture()
                           && GetPanelMode() == PanelMode::Off;
        // The page about one Pokemon: a finger on the picture fell through to the game's list below it ("Trade" lies under the
        // model). It is ours there, and the drawn Back is B.
        const bool pageTaps = detailsUp && p.kind == NativeKind::None && !OnlinePlazaShown() && UI::Record::HostTapsOnPicture()
                              && GetPanelMode() == PanelMode::Off;
        s_takesTaps = takes || pageTaps;    // told, or a device with a second screen keeps a finger on the picture to itself
        CursorHideTouch(TouchOwner, takes || (pageTaps && s_tapHold == 0));
        bool tapBack = false;
        {
            // Answers when the finger lifts, as on the cards: a touch still down would hide our own tap below.
            static bool s_pageWas = false, s_onBack = false;
            static u32 s_pageSince = 0;
            u32 tx = 0, ty = 0;
            const bool touching = CaptureRealTouch(tx, ty);
            if (!pageTaps) { s_pageSince = (u32)osGetTime(); s_onBack = false; }
            else if (touching && !s_pageWas && (u32)osGetTime() - s_pageSince >= TapGuard::FreshMs)
            {
                float fx, fy;
                TouchToLayer(tx, ty, fx, fy);
                s_onBack = fx >= 12.f && fx < 102.f && fy >= 200.f && fy < 230.f;    // the corner all looks draw it in
            }
            else if (!touching && s_pageWas) { tapBack = s_onBack; s_onBack = false; }
            s_pageWas = touching;
        }
        if (tapBack && !s_checking) ButtonsPress(KEY_B, 3);     // a Summary: the game's own way back
        // What the touch went down on counts when it lifts: the finger is off the screen by
        // then, so the game's own button tapped below isn't hidden as a held touch.
        u32 tapKeys = 0;
        int tapChoice = -1;
        {
            static bool s_touchWas = false;
            static int s_downChoice = -1;
            static u32 s_downKeys = 0, s_downAsked = 0;
            // The second tap of a double tap never answers what came up after the first.
            static TapGuard s_guard;
            const bool settled = takes && s_guard.Settled(asked, (u32)osGetTime());
            if (!takes) s_guard.Forget();
            u32 tx = 0, ty = 0;
            const bool touching = CaptureRealTouch(tx, ty);
            if (!takes)
            {
                s_downChoice = -1;
                s_downKeys = 0;
            }
            else if (touching && !s_touchWas && settled)
            {
                s_downAsked = asked;
                float fx, fy;
                TouchToLayer(tx, ty, fx, fy);
                s_downChoice = -1;
                s_downKeys = 0;
                for (int i = 0; i < (int)plates.size() && i < n; i++)
                    if (fx >= plates[i].x && fx < plates[i].Right() && fy >= plates[i].y && fy < plates[i].Bottom())
                        s_downChoice = i;
                UI::Theme::Button b;
                if (s_downChoice < 0 && UI::Theme::HitPrompt(hits, (s32)fx, (s32)fy, b))
                    s_downKeys = b == UI::Theme::Button::A ? (u32)KEY_A : b == UI::Theme::Button::B ? (u32)KEY_B : 0u;
            }
            else if (!touching && s_touchWas)
            {
                // Held until something else was asked: for nothing.
                if (asked == s_downAsked) { tapChoice = s_downChoice; tapKeys = s_downKeys; }
                s_downChoice = -1;
                s_downKeys = 0;
            }
            s_touchWas = touching;
        }
        // A card with no list (a message's OK chip): the game takes the button itself.
        if (n == 0 && tapKeys != 0 && !p.card.emptyList) ButtonsPress(tapKeys, 3);
        // Nor does a question's list keep B: a tap on Back is the game's B there (it did nothing).
        else if (n > 0 && !plazaBack && (tapKeys & KEY_B)) ButtonsPress(KEY_B, 3);

        Capture(want, stick);

        if (want != 0)
        {
            u32 pressed = CaptureRealPressed();
            if (n > 0)
            {
                if (!cardA) pressed &= ~(u32)KEY_A;
                if (cardL) pressed |= KEY_A;
                if (tapChoice >= 0) { s_cursor = tapChoice; pressed |= KEY_A; }
                pressed |= tapKeys;
            }
            if (n > 0)
            {
                s32 sx = 0, sy = 0;
                CaptureRealStick(sx, sy);
                s32 dir = sy > 80 ? -1 : sy < -80 ? 1 : 0;   // up is +y
                if (sideBySide && dir == 0) dir = sx < -80 ? -1 : sx > 80 ? 1 : 0;
                const bool stickStep = dir != 0 && dir != s_stickWas;
                s_stickWas = dir;
                const u32 back = KEY_DUP | (sideBySide ? (u32)KEY_DLEFT : 0u);
                const u32 next = KEY_DDOWN | (sideBySide ? (u32)KEY_DRIGHT : 0u);
                if ((pressed & back) || (stickStep && dir < 0)) s_cursor = (s_cursor + n - 1) % n;
                if ((pressed & next) || (stickStep && dir > 0)) s_cursor = (s_cursor + 1) % n;
                if (plazaQuit && ((pressed & KEY_B) || ((pressed & KEY_A) && s_cursor == 1)))
                {
                    ButtonsPress(KEY_X, 4);   // the game's cancel here
                    s_tapHold = 20;
                    Capture(0, false);
                }
                else if (plazaBack && (pressed & KEY_B))
                {
                    Tap(20, 226);
                    s_tapHold = 20;
                    Capture(0, false);
                }
                else if ((pressed & KEY_A) && p.answer[s_cursor] == NativeAnswer::Closed)
                {
                    // Nothing for the game: it would ask to go on the Internet, save, and wait for nobody.
                    s_closedAsked = true;
                    p.card.title = InternetClosedTitle();
                    p.card.body = InternetClosedBody();
                }
                else if (pressed & KEY_A)
                {
                    const NativeAnswer a = p.answer[s_cursor];
                    if (a == NativeAnswer::Tap) Tap(p.tapX[s_cursor], p.tapY[s_cursor]);
                    else s_sendKey = a == NativeAnswer::KeyA ? (u32)KEY_A : (u32)KEY_B;
                    s_tapHold = 20;
                    Capture(0, false);
                }
            }
            else if (p.card.emptyList)
            {
                if ((pressed | tapKeys) & KEY_B)
                {
                    Tap(20, 226);
                    s_tapHold = 20;
                    Capture(0, false);
                }
            }
            else if (party)
            {
                // The circle pad as one direction, its stronger axis (up is +y); a new one only, one move a push as a press.
                s32 sx = 0, sy = 0;
                CaptureRealStick(sx, sy);
                const s32 ax = sx < 0 ? -sx : sx, ay = sy < 0 ? -sy : sy;
                const s32 dir = std::max(ax, ay) <= 80 ? 0 : ay >= ax ? (sy > 0 ? 1 : 2) : (sx < 0 ? 3 : 4);
                const bool stickStep = dir != 0 && dir != s_partyStickWas;
                s_partyStickWas = dir;
                u32 key = (pressed & KEY_DUP) ? (u32)KEY_DUP : (pressed & KEY_DDOWN) ? (u32)KEY_DDOWN
                        : (pressed & KEY_DLEFT) ? (u32)KEY_DLEFT : (pressed & KEY_DRIGHT) ? (u32)KEY_DRIGHT : 0u;
                if (key == 0 && stickStep) key = dir == 1 ? (u32)KEY_DUP : dir == 2 ? (u32)KEY_DDOWN : dir == 3 ? (u32)KEY_DLEFT : (u32)KEY_DRIGHT;
                if (key != 0 && !partyBusy && partySlot >= 0)
                {
                    const TradePartyMove m = TradePartyStep(partySlot, key == KEY_DUP ? PartyDir::Up : key == KEY_DDOWN ? PartyDir::Down
                                                                       : key == KEY_DLEFT ? PartyDir::Left : PartyDir::Right);
                    s_partyLeft = m.steps;
                    s_partyOwn = m.own ? key : 0u;
                    if (PartyPresses(partySlot)) Capture(want | aKeys, stick);      // the first press at once
                }
            }
            else if (OnlineTradeOfferShown())
            {
                OnlineFlowTradeAnswer((pressed & KEY_X) ? 1 : (pressed & KEY_Y) ? 2 : (pressed & KEY_B) ? 3 : 0);
            }
            else if (s_checking && (tapBack || (pressed & KEY_B)))
            {
                // The status page keeps 08's four buttons; only Cancel leaves it (the offer is
                // withdrawn: the box again).
                Tap(295, 163);
                s_tapHold = 20;
                s_checking = s_checkSeen = false;
            }
            else if (pressed & KEY_START)
            {
                OnlineFlowConfirmTeam();
            }
        }
        if (n > 0) p.card.cursor = s_cursor;
        s_now = p;

        const bool on = p.kind != NativeKind::None && s_tapHold == 0;
        s_lock.Lock();
        {
            LinkTimes::Shown shown;
            shown.page = on ? 1 : 0;
            shown.window = on;
            shown.words = TapGuard::Of(p.card.title, TapGuard::Of(p.card.body, (u32)p.kind));
            for (const std::string &c : p.card.choices) shown.words = TapGuard::Of(c, shown.words);
            shown.choice = p.card.cursor;
            s_times.See(shown, (u32)osGetTime());
        }
        if (on != s_drawOn || (on && p.card != s_draw))
        {
            s_draw = p.card;
            s_drawOn = on;
            s_dirty = true;
        }
        s_lock.Unlock();
        s_shown = on;
    }

    bool OnlineFlowShown(void) { return s_shown; }
    bool OnlineFlowTakesTaps(void) { return s_takesTaps; }
    bool OnlineFlowPlazaQuitAsked(void) { return s_plazaQuitAsked; }

    // Alola Edge / Honeycomb: when the Plaza's question came up, and when its cursor moved. Drawing thread.
    static u32 s_quitAt = 0, s_quitMovedAt = 0;
    static int s_quitCursor = -1, s_quitFrom = -1;      // -1: not up
    static Screens::PlazaQuitClock QuitClock(int cursor)
    {
        const u32 now = (u32)osGetTime();
        if (s_quitCursor < 0) { s_quitAt = now; s_quitFrom = -1; }
        else if (cursor != s_quitCursor) { s_quitFrom = s_quitCursor; s_quitMovedAt = now; }
        s_quitCursor = cursor;
        Screens::PlazaQuitClock c;
        c.window = Screens::PlazaClockAt(now, s_quitAt);
        c.moved = Screens::PlazaClockAt(now, s_quitMovedAt).shown;
        c.from = s_quitFrom;
        return c;
    }

    bool OnlineFlowOnScreen(const Screen &screen)
    {
        if (!screen.IsTop) return false;
        if (!UI::Record::HostActive())
        {
            s_layer.Hide();
            return false;
        }
        if (!s_lock.TryLock())      // CTRPF: TryLock() returns false when it got the lock
        {
            const bool quit = s_drawOn && s_draw.plazaQuit && s_draw.choices.size() == 2 && Screens::PlazaIsStyled();
            if (!quit) s_quitCursor = -1;
            if (!s_drawOn)
                s_layer.Hide();
            else
            {
                const UI::Surface fb = SurfaceFromScreen(screen);
                s_layer.wide = true;
                // Both halves lay out the whole card; the first one's taps are kept.
                std::vector<UI::Theme::PromptHit> hits;
                std::vector<UI::Rect> plates;
                bool drew = false;
                Screens::PlazaQuitClock clock;
                if (quit) clock = QuitClock(s_draw.cursor);
                // Once more after the last moving frame, and when the look changes.
                static u32 s_lookKey = 0;
                static bool s_moved = false;
                const bool moving = quit && Screens::PlazaQuitMoving(clock);
                const u32 look = Screens::PlazaIsStyled() ? Screens::PlazaLookKey() : 0;
                const bool styled = !quit && Screens::PlazaIsStyled();
                const Screens::LinkClock card = styled ? s_times.Clock((u32)osGetTime()) : Screens::LinkClock();
                const bool again = s_times.Again(styled, card);
                const bool fresh = s_dirty || moving || s_moved || again || (look != s_lookKey && s_draw.plazaQuit);
                s_moved = moving;
                s_lookKey = look;
                s_layer.Present(fb, fresh, 1, [&](UI::Canvas &canvas, int i) {
                    UI::Theme::CapturePrompts(i == 0 ? &hits : nullptr);
                    CaptureNativeChoiceHits(i == 0 ? &plates : nullptr);
                    if (quit)
                        Screens::DrawPlazaQuit(canvas, { s_draw.title, { s_draw.choices[0], s_draw.choices[1] }, s_draw.cursor }, Screens::PlazaIsHoney(), clock, i == 0 ? &plates : nullptr);
                    else if (styled)
                        Screens::DrawGameMessageStyled(canvas, s_draw, Screens::PlazaIsHoney(), card, i == 0 ? &plates : nullptr);
                    else
                        DrawOnlineNativeCard(canvas, s_draw);
                    UI::Theme::CapturePrompts(nullptr);
                    CaptureNativeChoiceHits(nullptr);
                    if (i == 0) drew = true;
                });
                if (drew) { s_hits = hits; s_plates = plates; }
            }
            s_dirty = false;
            s_lock.Unlock();
        }
        return false;
    }

    std::string OnlineFlowStatus(void)
    {
        static const char *const kinds[] = { "none", "notice", "plaza-menu", "guests", "question", "video", "nbr", "message" };
        const NativePrompt p = s_now;
        std::string out = std::string("native: ") + kinds[(int)p.kind] + ", title '" + p.card.title + "', body '" + p.card.body + "'";
        for (size_t i = 0; i < p.card.choices.size(); i++)
            out += Utils::Format("\n  %s%s -> tap %d,%d", (int)i == p.card.cursor ? "> " : "  ", p.card.choices[i].c_str(), p.tapX[i], p.tapY[i]);
        return out;
    }
#endif
}
