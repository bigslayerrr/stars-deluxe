// The invitation, the waits, the endings and the problems of online play in Alola Edge and Hau'oli Honeycomb
// (Screens/OnlineCallsStyled.cpp). Every state in both looks, both fonts and six languages, names up to the widest, eight picture
// shapes, all of the motion, the taps (online_styled_kit.hpp).
#include "online_styled_kit.hpp"
#include "Screens/OnlineCallsStyled.hpp"

using Screens::CallClock;
using UI::Theme::Button;

static CallClock Clock(float t, bool reduced, bool still)
{
    CallClock c;
    c.page.shown = c.card.shown = t;
    c.page.reduced = c.card.reduced = reduced;
    c.page.still = c.card.still = still;
    return c;
}
static const std::string Wide(12, 'W');

static std::vector<State> States(void)
{
    std::vector<State> out;
    static PlazaView behind;
    behind = SamplePlaza();
    // --- The invitation ---
    const auto invite = [&](const std::string &name, const std::string &who, OnlineMode mode, int left, int total, const std::string &detail, bool all = false) {
        InviteView v;
        v.on = v.canJoin = true;
        v.inviter = who; v.mode = mode; v.left = left; v.total = total; v.detail = detail;
        v.canDecline = v.canBlock = all;
        out.push_back({ name, [v](UI::Canvas &c, bool honey, float t, bool reduced, bool still) {
            Screens::DrawInviteStyled(c, v, &behind, honey, Clock(t, reduced, still));
            return Screens::CallMoving(Clock(t, reduced, still));
        }, [v](const std::vector<Op> &ops, bool honey) {
            CHECK(Has(Plate(ops, honey ? "hc_o_card_invite" : "o_card_invite")) || UI::Design::Fit() < 1.f);
            CHECK(Says(ops, OnlineModeTitle(v.mode)) && Says(ops, v.detail));
            CHECK((Find(ops, std::to_string(std::max(0, v.left))) != nullptr) == (v.left >= 0));
            CHECK(TapOn(ops, Button::Y, T("online.invite.join", "Join")));
            CHECK((HitOf(Button::B) != nullptr) == v.canDecline && (HitOf(Button::X) != nullptr) == v.canBlock && s_hits.size() == (v.canDecline ? 3u : 1u));
            // The ring: gold, red from 30 % down.
            int gold = 0, red = 0;
            for (const Op &o : Front(ops)) if (o.kind == Op::Line) { gold += (o.colour & 0xFFFFFF) == 0x3FD2FF; red += (o.colour & 0xFFFFFF) == 0x5A5AFF; }
            const bool late = v.left >= 0 && v.left * 10 <= v.total * 3;
            CHECK(v.left <= 0 ? gold + red == 0 : late ? red > 0 && gold == 0 : gold > 0 && red == 0);
        } });
    };
    invite("invite", "Kai", OnlineMode::Trade, 42, 60, Lang::Fill(T("online.rank", "Rank {rank}"), { { "rank", "22" } }));
    invite("invite-late", "Kai", OnlineMode::Battle, 9, 60, "");
    invite("invite-full", "Kai", OnlineMode::Battle, 60, 60, "");
    invite("invite-over", "Kai", OnlineMode::Battle, 0, 60, "");
    invite("invite-plain", "Kai", OnlineMode::Battle, -1, 0, "");
    invite("invite-wide", Wide, OnlineMode::Trade, 188, 188, Wide + " \xC2\xB7 " + Wide);
    invite("invite-more", "Kai", OnlineMode::Trade, 5, 60, "", true);

    // --- Waits and endings ---
    const auto wait = [&](const std::string &name, WaitKind kind, OnlineMode mode, const std::string &who, const std::string &rules, float progress, bool plaza, bool cancel = false) {
        WaitView v;
        v.on = true;
        v.kind = kind; v.mode = mode; v.partner = who; v.rules = rules; v.progress = progress; v.canCancel = cancel;
        const PlazaView *under = plaza ? &behind : nullptr;
        out.push_back({ name, [v, under](UI::Canvas &c, bool honey, float t, bool reduced, bool still) {
            Screens::DrawWaitStyled(c, v, under, honey, Clock(t, reduced, still));
            return Screens::CallMoving(Clock(t, reduced, still));
        }, [v, under](const std::vector<Op> &ops, bool) {
            const OnlineSteps s = OnlineWaitSteps(v);
            CHECK(Says(ops, s.title) && Says(ops, s.sub));
            for (const OnlineStep &one : s.steps) CHECK(Says(ops, one.text));
            CHECK(Says(ops, v.partner.empty() ? "" : Lang::Fill(T("online.with", "with {name}"), { { "name", v.partner } })));
            CHECK(s.ending == Says(ops, T("online.ending.note", "No button needed: this closes by itself.")));
            CHECK(s_hits.size() == (v.canCancel && !s.ending ? 1u : 0u));
            int ticks = 0;
            for (const Op &o : ops) ticks += o.s.find("tick_") != std::string::npos;
            CHECK(ticks == (int)s.steps.size());
            // On a page of its own nothing of the game is behind.
            bool ground = false;
            for (const Op &o : ops) ground = ground || o.s.find("f_back") != std::string::npos;
            CHECK(ground == (under == nullptr && !s.ending));
        } });
    };
    const std::string rules = "Single Battle \xC2\xB7 Normal Rules";
    wait("wait-asking", WaitKind::Requesting, OnlineMode::Battle, "Kai", "", .45f, true);
    wait("wait-connecting", WaitKind::Connecting, OnlineMode::Trade, "Kai", "", .3f, true);
    wait("wait-communicating", WaitKind::Communicating, OnlineMode::Trade, "Kai", "", .7f, false);
    wait("wait-sending", WaitKind::SendingRules, OnlineMode::Battle, "Kai", rules, .3f, false);
    wait("wait-deciding", WaitKind::PartnerDeciding, OnlineMode::Battle, "Kai", "", .5f, false);
    wait("wait-waiting", WaitKind::Waiting, OnlineMode::Battle, "Kai", rules, .6f, false);
    wait("wait-nobody", WaitKind::Communicating, OnlineMode::None, "", "", 0.f, false);
    wait("wait-cancel", WaitKind::Requesting, OnlineMode::Battle, "Kai", "", 1.f, true, true);
    wait("ending", WaitKind::PartnerStopped, OnlineMode::Battle, "Kai", "", .55f, false);
    wait("ending-own", WaitKind::Ending, OnlineMode::Battle, "Kai", "", .55f, true);
    wait("ending-nobody", WaitKind::PartnerStopped, OnlineMode::None, "", "", .55f, false);
    int n = 0;
    for (WaitKind kind : { WaitKind::Requesting, WaitKind::Connecting, WaitKind::Communicating, WaitKind::SendingRules, WaitKind::PartnerDeciding, WaitKind::Waiting, WaitKind::PartnerStopped })
        wait("wait-wide-" + std::to_string(n++), kind, OnlineMode::Battle, Wide, "Wettbewerbs-Gruppenkampf \xC2\xB7 Normale Regeln der Klasse 9", 2.f, false);

    // --- Problems ---
    const auto error = [&](const std::string &name, ErrorKind kind, OnlineMode mode, const std::string &who, bool safe, bool retry, bool plaza) {
        ErrorView v;
        v.on = true;
        v.kind = kind; v.mode = mode; v.partner = who; v.safe = safe; v.askRetry = retry;
        const PlazaView *under = plaza ? &behind : nullptr;
        out.push_back({ name, [v, under](UI::Canvas &c, bool honey, float t, bool reduced, bool still) {
            Screens::DrawErrorStyled(c, v, under, honey, Clock(t, reduced, still));
            return Screens::CallMoving(Clock(t, reduced, still));
        }, [v](const std::vector<Op> &ops, bool) {
            const OnlineProblem p = OnlineErrorTexts(v);
            CHECK(Says(ops, p.title) && Says(ops, p.sub) && Says(ops, p.body));
            CHECK(v.safe == Says(ops, T("online.error.safe", "Your Pok\xC3\xA9mon are safe. Nothing was traded.")));
            // Both answers and both hints; a plain message has the one way back, on A.
            const std::string back = T("online.error.back", "Back to the Plaza");
            CHECK(s_hits.size() == (v.askRetry ? 4u : 2u));
            CHECK(TapOn(ops, v.askRetry ? Button::B : Button::A, back));
            if (v.askRetry)
                CHECK(TapOn(ops, Button::A, T("online.error.retry", "Try again")) && TapOn(ops, Button::A, T("online.choose", "Choose")) && TapOn(ops, Button::B, T("online.back", "Back")));
            else
                CHECK(TapOn(ops, Button::A, T("online.ok", "OK")) && HitOf(Button::B) == nullptr);
        } });
    };
    error("lost", ErrorKind::Lost, OnlineMode::Battle, "Kai", true, true, false);
    error("lost-back", ErrorKind::Lost, OnlineMode::Trade, "", true, false, false);
    error("lost-check", ErrorKind::Lost, OnlineMode::Trade, "Kai", false, false, true);
    error("lost-retry", ErrorKind::Lost, OnlineMode::Battle, "Kai", false, true, false);
    error("lost-wide", ErrorKind::Lost, OnlineMode::Trade, Wide, true, true, true);
    error("declined", ErrorKind::Declined, OnlineMode::Battle, "Kai", false, false, true);
    error("declined-wide", ErrorKind::Declined, OnlineMode::Battle, Wide, false, false, true);
    error("declined-nobody", ErrorKind::Declined, OnlineMode::None, "", true, false, true);
    return out;
}

// Another card while one is up: the title stands still, only the card comes in. Off, and at rest: nothing.
static void Change(void)
{
    WaitView v = SampleWait(WaitKind::Connecting, .5f);
    CallClock c;
    c.card.shown = 0.1f;
    CHECK(Screens::CallMoving(c));
    const auto head = [&](const CallClock &clock) { return Find(Ops([&](UI::Canvas &cv) { Screens::DrawWaitStyled(cv, v, nullptr, false, clock); }), OnlineModeTitle(v.mode))->b.y0; };
    CHECK(std::fabs(head(c) - head(CallClock())) < 0.1f);
    c.card.still = c.page.still = true;
    CHECK(!Screens::CallMoving(c) && !Screens::CallMoving(CallClock()));
    // Nothing to say: nothing is drawn.
    v.kind = WaitKind::None;
    CHECK(OnlineWaitSteps(v).steps.empty() && Ops([&](UI::Canvas &cv) { Screens::DrawWaitStyled(cv, v, nullptr, false, CallClock()); }).empty());
}

int main(int argc, char **argv)
{
    return Run(argc, argv, "online_calls_styled_test", States, [] { return std::vector<State>(); },
               { { "invite", .12f }, { "invite", .25f }, { "wait-connecting", .15f }, { "lost", .2f } }, "o_", 15, Change);
}
