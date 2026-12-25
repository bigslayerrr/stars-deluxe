// The game's own prompts in a link flow as our card (Screens/OnlineFlow.cpp, gate 18 Dec): which
// prompt wins, the choices top first, and where A taps.
#include <cassert>
#include <cstdio>
#include <string>

#include "Screens/OnlineFlow.hpp"

using namespace OneScreen;

static OnlineNativeButton B(const char *text, float x, float y) { return OnlineNativeButton{ text, x, y }; }

int main()
{
    int fails = 0;
    auto check = [&](bool ok, const char *what) { if (!ok) { std::printf("FAIL: %s\n", what); fails++; } };

    // Nothing up: no card.
    {
        OnlineNativeText t;
        check(BuildNativePrompt(t, "FieldRo").kind == NativeKind::None, "empty -> none");
    }
    // The Plaza's Y menu (MessageC_00 + ButtonC_00..03): its question, buttons top first, taps.
    {
        OnlineNativeText t;
        t.msgC = "What would you like to do?";
        t.plazaC = { B("Link Battle", -2, 52), B("Link Trade", -2, 4), B("Battle Spot", -2, -44), B("Cancel", -2, -92) };
        t.block = "stale";
        const NativePrompt p = BuildNativePrompt(t, "FieldRo");
        check(p.kind == NativeKind::PlazaMenu, "plaza menu kind");
        check(p.card.title == t.msgC, "plaza menu title");
        check(p.card.choices.size() == 4 && p.card.choices[3] == "Cancel", "plaza menu choices");
        check(p.card.cursor == 0, "plaza menu cursor");
        check(p.tapX[0] == 158 && p.tapY[0] == 68 && p.tapY[3] == 212, "plaza menu taps");
    }
    // A notice beats everything; it waits for A.
    {
        OnlineNativeText t;
        t.notice = "Attention! The trade will be cancelled if you go back.";
        t.plazaB = { B("Yes", 0, 0) };
        const NativePrompt p = BuildNativePrompt(t, "Box");
        check(p.kind == NativeKind::Notice && p.card.okChip && p.card.choices.empty(), "notice");
    }
    // A question with Yes / No: the message window's two lines as its title.
    {
        OnlineNativeText t;
        t.line1a = "Do you want to stop";
        t.line1b = "communicating?";
        t.commands = { B("Yes", 0, 20), B("No", 0, -28) };
        const NativePrompt p = BuildNativePrompt(t, "FieldRo");
        check(p.kind == NativeKind::Question && p.card.title == "Do you want to stop communicating?", "question");
        check(p.card.choices.size() == 2 && p.tapY[1] == 148, "question taps");
    }
    // NBR's buttons only in NBR; a wait message has no A chip, a notice-like one has.
    {
        OnlineNativeText t;
        t.nbr = { B("Let the battle begin!", 0, -63), B("Participating team: Team 1", 0, -20) };
        check(BuildNativePrompt(t, "NBR").kind == NativeKind::Nbr, "nbr in NBR");
        check(BuildNativePrompt(t, "FieldRo").kind == NativeKind::None, "nbr elsewhere");
        OnlineNativeText q;
        q.line1a = "You’ll battle with your Team 1.";
        q.line1b = "Is it OK?";
        q.nbr = { B("Yes", 0, 30), B("No", 0, -29) };
        const NativePrompt pq = BuildNativePrompt(q, "TeamSelect");
        check(pq.kind == NativeKind::Question && pq.card.choices.size() == 2 && pq.card.choices[0] == "Yes", "team pick yes/no");
        check(pq.answer[0] == NativeAnswer::KeyA && pq.answer[1] == NativeAnswer::KeyB, "team pick: the game's A / B, not taps");
        check(BuildNativePrompt(t, "NBR").answer[0] == NativeAnswer::Tap, "elsewhere a tap");
        {
            // After No: the line stays in the window, its Yes / No are gone. The team list shows.
            OnlineNativeText left = q;
            left.nbr.clear();
            check(BuildNativePrompt(left, "TeamSelect").kind == NativeKind::None, "team pick question answered: no card");
            left.line1b = "Is it OK\xEF\xBC\x9F";
            check(BuildNativePrompt(left, "TeamSelect").kind == NativeKind::None, "full-width question mark too");
            check(BuildNativePrompt(left, "NBR").kind == NativeKind::Message, "a question message elsewhere stays");
        }
        q.line1a.clear(); q.line1b.clear();
        check(BuildNativePrompt(q, "TeamSelect").kind == NativeKind::None, "team pick buttons alone");
        OnlineNativeText w;
        w.block = "Communicating... Please wait...";
        const NativePrompt pw = BuildNativePrompt(w, "FieldRo");
        check(pw.kind == NativeKind::Message && !pw.card.okChip, "wait message");
        w.block = "Who decides the rules will be selected. Please wait.";
        check(!BuildNativePrompt(w, "NBR").card.okChip, "please wait has no A chip");
        w.block = "Would you like to quit playing in Festival Plaza?";
        const NativePrompt pqm = BuildNativePrompt(w, "FieldRo");
        check(pqm.card.yesNoChips && !pqm.card.okChip, "a question message gets Yes / No chips");
        w.block = "Kai turned down your invitation.";
        check(BuildNativePrompt(w, "FieldRo").card.okChip, "message with A");
        check(BuildNativePrompt(w, "Battle").kind == NativeKind::None, "no message card in battle");
        // Waits in the game's other languages (our wording, not the game's) have no
        // chip; what needs an A keeps it, also when it is about someone waiting.
        for (const char *s : { "Comunicando… Espera un momento, por favor.", "Conectando. Por favor, espera.", "Bitte warten.",
                               "Verbindung wird hergestellt. Bitte einen Moment warten.", "Comunicazione in corso. Attendi un attimo.",
                               "Attendere prego.", "Communication en cours. Veuillez patienter.", "Patientez un instant.", "通信中です。しばらくお待ちください。",
                               "통신 중입니다. 잠시만 기다려 주세요.", "正在通信。请稍候。", "正在通訊。請稍候。", "Verbindung wird aufgebaut…" })
        {
            w.block = s;
            check(!BuildNativePrompt(w, "FieldRo").card.okChip, s);
        }
        for (const char *s : { "Kai ha rechazado la invitación.", "Kai te espera en la plaza.", "Kai wartet auf dich.",
                               "Bitte warte. Kai hat abgelehnt.", "Kai ti aspetta.", "Kai vous attend.", "Der Moment ist da!",
                               "Se ha cortado la comunicación.", "通信が切れました。" })
        {
            w.block = s;
            check(BuildNativePrompt(w, "FieldRo").card.okChip, s);
        }
    }
    // The guest list (no menu up): rows top first.
    {
        OnlineNativeText t;
        t.guests = { B("Kai", -102, 60), B("Mo", -102, 20) };
        const NativePrompt p = BuildNativePrompt(t, "FieldRo");
        check(p.kind == NativeKind::Guests && p.card.choices.size() == 2 && p.tapX[0] == 58, "guests");
        // Its title is the link the player started on the Plaza, whatever the scene (Y "Link Trade" said Link Battle).
        check(BuildNativePrompt(t, "main:006E5B9C", OnlineMode::Trade).card.mode == OnlineMode::Trade, "guests: link trade");
        check(BuildNativePrompt(t, "main:006E5B9C", OnlineMode::Battle).card.mode == OnlineMode::Battle, "guests: link battle");
        check(BuildNativePrompt(t, "main:006E5B9C").card.mode == OnlineMode::None, "guests: no link known, the Plaza's");
        OnlineNativeText q;
        q.block = "Save a Battle Video?";
        q.commands = { B("Yes", 0, 20), B("No", 0, -28) };
        check(BuildNativePrompt(q, "NBR", OnlineMode::Trade).card.mode == OnlineMode::Battle, "the rest as before");
    }
    // Nobody in it. Still our page, with a line instead of the names; whatever else the game shows goes first, and never over
    // the Plaza itself or a later page of the link.
    {
        OnlineNativeText t;
        t.noGuests = true;
        const NativePrompt p = BuildNativePrompt(t, "JoinFestaPlayerListSelect", OnlineMode::Trade);
        check(p.kind == NativeKind::Guests && p.card.choices.empty() && p.card.emptyList && !p.card.body.empty(), "no guests: ours");
        check(!p.card.title.empty() && p.card.mode == OnlineMode::Trade && !p.card.okChip && !p.card.yesNoChips, "no guests: title, no answers");
        // Party, Bag, Summary, a page we don't know and no scene at all: never.
        for (const char *s : { "FieldRo", "Box", "NBR", "RegulationSelect", "TeamSelect", "main:006481A0", "Battle", "P2PTrade", "Zukan",
                               "main:00647FCC", "main:006488C8", "Status", "SomePage", "" })
            check(BuildNativePrompt(t, s).kind == NativeKind::None, s);
        // As OnlineNativeRead has it: a name on the list, so not nobody.
        t.noGuests = false; t.guests = { B("Kai", -102, 60) };
        check(!BuildNativePrompt(t, "").card.emptyList && BuildNativePrompt(t, "").card.choices.size() == 1, "a name: the list");
        t.guests.clear(); t.noGuests = true;
        t.block = "Communicating... Please wait.";
        check(BuildNativePrompt(t, "JoinFestaPlayerListSelect").kind == NativeKind::Message, "a message goes first");
        t.block.clear(); t.msgC = "What would you like to do?"; t.plazaC = { B("Link Battle", 0, 52), B("Cancel", 0, -92) };
        check(BuildNativePrompt(t, "JoinFestaPlayerListSelect").kind == NativeKind::PlazaMenu, "the menu goes first");
        check(BuildNativePrompt(OnlineNativeText(), "").kind == NativeKind::None, "no list, nothing of ours");
    }
    // The empty list as read: its rows laid out for a while with no name on them.
    {
        GuestPage g;
        u32 tick = 100;
        const auto run = [&](int ticks, bool rows, bool name) {
            for (int i = 0; i < ticks; i++) { tick++; if (rows) { g.Row(false, tick); g.Row(true, tick); } if (name) g.Name(tick); } };
        check(!g.Up(tick) && !g.Nobody(tick), "never seen");
        run(10, true, false);
        check(g.Up(tick) && !g.Nobody(tick), "just up: the names may still come");
        run(15, true, false);
        check(g.Nobody(tick), "up for a while: nobody");
        run(1, true, true);
        check(!g.Nobody(tick), "somebody came");
        run(19, true, false);
        check(!g.Nobody(tick), "a name gone for a moment");
        run(5, true, false);
        check(g.Nobody(tick), "everybody left");
        run(11, false, false);
        check(!g.Up(tick) && !g.Nobody(tick), "the page closed");
        run(10, true, false);
        check(!g.Nobody(tick), "opened again: from the start");
        GuestPage half;
        for (u32 i = 1; i < 60; i++) half.Row(false, i);
        check(!half.Nobody(59), "one row alone isn't the list");
    }
    // Link Trade's party: our two columns (0 2 4 | 1 3 5) as steps through the game's one list.
    {
        struct Case { int slot; PartyDir dir; int steps; bool own; };
        const Case cases[] = {
            { 0, PartyDir::Down, 2, false }, { 3, PartyDir::Down, 2, false }, { 4, PartyDir::Down, 0, false }, { 5, PartyDir::Down, 0, false },
            { 2, PartyDir::Up, -2, false }, { 5, PartyDir::Up, -2, false }, { 0, PartyDir::Up, 0, false }, { 1, PartyDir::Up, 0, false },
            { 0, PartyDir::Right, 1, false }, { 4, PartyDir::Right, 1, false }, { 1, PartyDir::Right, 0, true }, { 5, PartyDir::Right, 0, true },
            { 3, PartyDir::Left, -1, false }, { 2, PartyDir::Left, 0, false }, { -1, PartyDir::Down, 0, false }, { 6, PartyDir::Up, 0, false } };
        for (const Case &c : cases)
        {
            const TradePartyMove m = TradePartyStep(c.slot, c.dir);
            check(m.steps == c.steps && m.own == c.own, "trade party step");
        }
    }
    // Touch clamps to the screen.
    {
        int x = 0, y = 0;
        NativeTouch(500.f, -500.f, x, y);
        check(x == 319 && y == 239, "touch clamp");
    }
    if (fails == 0) std::printf("online_flow_test: ok\n");
    return fails == 0 ? 0 : 1;
}
