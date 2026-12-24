// A link battle's rules, team, ready and play-again pages in Alola Edge and Hau'oli Honeycomb
// (Screens/OnlineBattleStyled.cpp). Every state in both looks, both fonts and six languages, names up to the widest, eight picture
// shapes, all of the motion, the taps (online_styled_kit.hpp).
#include "online_styled_kit.hpp"
#include "Screens/OnlineBattleStyled.hpp"

using Screens::LinkClock;
using UI::Theme::Button;

// The page `t` seconds after it came, a window over it with it.
static LinkClock Clock(float t, bool reduced, bool still, bool window = false)
{
    LinkClock c;
    c.shown = t;
    if (window) c.window = t;
    c.reduced = reduced;
    c.still = still;
    if (still) c.shown = c.window = 99.f;
    return c;
}
static const std::string Wide(12, 'W');

static OnlineMon Mon(const char *name, u16 icon, int level, u8 type, u8 gender)
{
    OnlineMon m;
    m.name = name; m.icon = icon; m.iconReady = true; m.level = level; m.type = type; m.gender = gender;
    return m;
}
static void Team(OnlineMon team[6], bool wide = false)
{
    team[0] = Mon("Hoxogun", 1, 20, 11, 0);
    team[1] = Mon("Torracat", 2, 19, 9, 1);
    team[2] = Mon("Brionne", 3, 18, 10, 1);
    team[3] = Mon("Charjabug", 4, 18, 6, 0);
    team[4] = Mon("Noibat", 5, 16, 2, 1);
    team[5] = Mon("Yungoos", 6, 15, 0, 0);
    if (wide) for (int i = 0; i < 6; i++) { team[i].name = Wide; team[i].level = 100; team[i].shiny = true; team[i].gender = (u8)(i % 2); }
}
static bool Eq(const Box &a, float x, float y, float w, float h) { return Same(a, Spot(x, y, w, h)); }
// The whole layout at 16:9, before the narrow pictures scale it.
static bool Full(void) { return UI::Design::Fit() >= 1.f; }

static OnlineRulesView Rules(int rows, int cursor)
{
    OnlineRulesView view;
    RegulationView &v = view.v;
    v.type = "Single Battle"; v.rule = "Normal Rules";
    const char *heads[5] = { "No. of Pok\xC3\xA9mon:", "Pok\xC3\xA9mon level:", "Special Pok\xC3\xA9mon:", "Same Pok\xC3\xA9mon:", "Same items:" };
    const char *values[5] = { "3 to 6", "Set all to Lv. 50", "Permitted", "Not permitted", "Not permitted" };
    for (int i = 0; i < 5; i++) { v.heads[i] = heads[i]; v.contents[i] = values[i]; }
    v.description = "All Pok\xC3\xA9mon will be set to Lv. 50.";
    const char *main[6] = { "Normal Rules", "Flat Rules", "No Restrictions", "Championship Rules", "Fifth Rules", "Sixth Rules" };
    for (int i = 0; i < rows; i++) { v.rowTop[i] = v.type; v.rowMain[i] = main[i]; }
    v.rows = rows; v.cursor = cursor;
    view.partner = "Kai"; view.partnerRank = "22";
    Team(view.team);
    view.teamCount = 6;
    return view;
}
static OnlineTeamView Pick(void)
{
    OnlineTeamView view;
    Team(view.mons);
    const char *labels[6] = { "1st", "2nd", "", "3rd", "", "" };
    for (int i = 0; i < 6; i++)
    {
        PickTileView &t = view.v.tiles[i];
        t.shown = true; t.name = view.mons[i].name; t.level = std::to_string(view.mons[i].level); t.label = labels[i];
    }
    view.v.count = 6; view.v.cursor = 3; view.v.picked = "3 / 6"; view.v.confirmReady = true;
    view.partner = "Kai"; view.partnerRank = "22";
    view.ruleType = "Single Battle"; view.ruleName = "Normal Rules";
    view.ruleChips[0] = "Lv. 50"; view.ruleChips[1] = "3 to 6 Pok\xC3\xA9mon";
    view.allowed = "3 to 6"; view.timeLeft = "01:27";
    return view;
}

static std::vector<State> States(void)
{
    std::vector<State> out;
    const auto two = [](const std::vector<Op> &ops) {
        return s_hits.size() == 2 && TapOn(ops, Button::A, T("online.ok", "OK")) && TapOn(ops, Button::B, T("online.back", "Back"));
    };
    // --- The rules ---
    const auto rules = [&](const std::string &name, const OnlineRulesView &v, bool info = true) {
        const bool window = !v.choices.empty();
        out.push_back({ name, [v, info, window](UI::Canvas &c, bool honey, float t, bool reduced, bool still) {
            const LinkClock clock = Clock(t, reduced, still, window);
            Screens::DrawRulesStyled(c, v, info, honey, clock);
            return Screens::LinkMoving(clock);
        }, [v, info, window, two](const std::vector<Op> &ops, bool honey) {
            if (window)
            {
                for (const std::string &c : v.choices) CHECK(Says(ops, c));
                CHECK(Says(ops, v.ask.empty() ? v.v.rule : v.ask) && two(ops));
                return;
            }
            const std::string partner = v.partner.empty() ? T("online.partner_title", "Your partner") : v.partner;
            CHECK(Says(ops, partner) && Says(ops, OnlineModeTitle(OnlineMode::Battle)) && Says(ops, T("online.rules.waiting", "Waiting for your rules")));
            CHECK(Says(ops, T("online.rules.myself", "Decide myself")) && Says(ops, Lang::Fill(T("online.rules.let", "Let {name} decide"), { { "name", partner } })));
            CHECK(Says(ops, Lang::Fill(T("online.rules.note", "{name} sees your rules first and can still say no."), { { "name", partner } })));
            // The cursor's row is always there and is the gold one.
            CHECK(Says(ops, v.v.rowMain[v.v.cursor]) && Has(Plate(ops, honey ? "hc_o_entry_sel" : "o_entry_sel")));
            for (int i = 0; i < 5; i++) if (!v.v.heads[i].empty()) CHECK(Says(ops, v.v.contents[i]));
            CHECK(TapOn(ops, Button::A, T("online.choose", "Choose")) && TapOn(ops, Button::B, T("online.back", "Back")));
            CHECK(TapOn(ops, Button::Y, T("online.rules.info", "Info")) == info && s_hits.size() == (info ? 3u : 2u));
            int icons = 0, eggs = 0;
            for (const Op &o : ops) { icons += o.kind == Op::Image; eggs += o.s == "p_egg_62"; }
            CHECK(icons + eggs == v.teamCount);
            if (Full() && UI::Design::PictureLeft() == 0.f) CHECK(Eq(Plate(ops, honey ? "hc_o_player" : "o_player"), 48.f, 158.f, 640.f, 138.f));
        } });
    };
    rules("rules", Rules(3, 0));
    rules("rules-noinfo", Rules(3, 2), false);
    rules("rules-scrolled", Rules(6, 5));
    {
        OnlineRulesView v = Rules(4, 1);
        v.v.type = "Double Battle"; v.v.contents[1] = "Up to Lv. 100"; v.team[2].egg = true; v.partnerRank.clear();
        rules("rules-double", v);
        v.partner.clear();
        rules("rules-nobody", v);
        v = Rules(4, 3);
        v.partner = Wide; v.partnerRank = "999";
        v.v.type = "Wettbewerbs-Gruppenkampf"; v.v.rule = "Normale Regeln der Meisterklasse Alola";
        for (int i = 0; i < 4; i++) { v.v.rowTop[i] = v.v.type; v.v.rowMain[i] = v.v.rule; }
        for (int i = 0; i < 5; i++) v.v.contents[i] = "Alle werden auf Level 50 gesetzt";
        v.v.description = "Alle Pok\xC3\xA9mon werden f\xC3\xBCr diesen Kampf auf Level 50 gesetzt und bekommen ihre Attacken danach wieder zur\xC3\xBC" "ck.";
        Team(v.team, true);
        rules("rules-wide", v);
        v.v.heads[0].clear(); v.v.heads[4].clear(); v.teamCount = 0;
        rules("rules-few", v);
        v = Rules(3, 0);
        v.choices = { "Confirm", "Info", "Back" }; v.choice = 0;
        rules("rules-menu", v);
        v.choices = { "Yes", "No" }; v.choice = 1; v.ask = "Would you like to stop choosing the rules?";
        rules("rules-ask", v);
    }

    // --- The team ---
    const auto team = [&](const std::string &name, const OnlineTeamView &v) {
        const bool menu = !v.v.menuMessage.empty(), window = menu || !v.ask1.empty();
        out.push_back({ name, [v, window](UI::Canvas &c, bool honey, float t, bool reduced, bool still) {
            const LinkClock clock = Clock(t, reduced, still, window);
            Screens::DrawTeamStyled(c, v, honey, clock);
            return Screens::LinkMoving(clock);
        }, [v, menu, window, two](const std::vector<Op> &ops, bool honey) {
            if (window)
            {
                for (const std::string &c : menu ? v.v.menu : v.choices) CHECK(Says(ops, c));
                CHECK(Says(ops, menu ? v.v.menuMessage : v.ask1) && Says(ops, menu ? "" : v.ask2) && two(ops));
                return;
            }
            // "with Kai" and the tiles' order tags ("3rd") don't touch: 8 px apart at least (Thor, 2026-12-23).
            {
                const auto chip = [&](const std::string &text) {
                    // The smallest fill around the text: its chip.
                    Box best = { 0, 0, 0, 0 };
                    for (const Op &t : ops)
                        if (t.kind == Op::Text && t.s == text)
                            for (const Op &o : ops)
                                if (o.kind == Op::Fill && In(t.b, o.b) && (!Has(best) || (o.b.x1 - o.b.x0) * (o.b.y1 - o.b.y0) < (best.x1 - best.x0) * (best.y1 - best.y0)))
                                    best = o.b;
                    return best;
                };
                // In the language that is on, as OnlineParts::With writes it.
                const Box with = v.partner.empty() ? Box{ 0, 0, 0, 0 } : chip(Lang::Fill(T("online.with", "with {name}"), { { "name", v.partner } }));
                CHECK(v.partner.empty() || Has(with));
                for (const PickTileView &t : v.v.tiles)
                {
                    if (t.label.empty()) continue;
                    const Box tag = chip(t.label);
                    if (Has(tag) && Has(with)) CHECK(!Meet(with, tag, -8.f));
                }
            }
            int chosen = 0;
            for (int i = 0; i < 6; i++)
                if (v.v.tiles[i].shown)
                {
                    CHECK(Says(ops, v.mons[i].name.empty() ? v.v.tiles[i].name : v.mons[i].name) && Says(ops, v.v.tiles[i].label));
                    chosen += !v.v.tiles[i].label.empty();
                }
            CHECK(Says(ops, Lang::Fill(T("online.team.chosen_of", "{count} of {total} chosen"), { { "count", std::to_string(chosen) }, { "total", std::to_string(v.v.count) } })));
            CHECK(v.allowed.empty() || Says(ops, Lang::Fill(T("online.team.allowed", "{count} allowed"), { { "count", v.allowed } })));
            CHECK(v.timeLeft.empty() || Says(ops, Lang::Fill(T("online.team.time", "Time left {time}"), { { "time", v.timeLeft } })));
            for (const std::string &c : v.ruleChips) CHECK(Says(ops, c));
            // Confirm: gold and to be tapped once the game takes it; START is always in the hints.
            const std::string look = honey ? "hc_t_entry_" : "t_entry_";
            CHECK(Has(Plate(ops, look + (v.v.confirmReady ? "gold" : "off"))) && !Has(Plate(ops, look + (v.v.confirmReady ? "off" : "gold"))));
            CHECK(Has(Plate(ops, look + (v.v.confirmReady ? "gold_sel" : "off_sel"))) == (v.v.cursor == 6));
            CHECK(TapOn(ops, Button::Start, T("online.team.confirm", "Confirm")));
            CHECK(TapOn(ops, Button::A, T("online.choose", "Choose")) && TapOn(ops, Button::B, T("online.back", "Back")) && s_hits.size() == (v.v.confirmReady ? 4u : 3u));
        } });
    };
    team("team", Pick());
    {
        OnlineTeamView v = Pick();
        v.v.cursor = 6;
        team("team-confirm", v);
        v.v.confirmReady = false; v.v.cursor = 2; v.timeLeft.clear(); v.allowed.clear();
        for (PickTileView &t : v.v.tiles) t.label.clear();
        v.ruleType.clear(); v.ruleName.clear(); for (std::string &c : v.ruleChips) c.clear();
        team("team-theirs", v);
        v.v.tiles[2].shown = v.v.tiles[4].shown = v.v.tiles[5].shown = false; v.v.count = 3; v.v.cursor = 0; v.partner.clear(); v.partnerRank.clear();
        for (int i = 0; i < 6; i++) if (v.v.tiles[i].shown) v.v.tiles[i].level = "50";
        v.mons[0] = v.mons[1] = OnlineMon();
        team("team-few", v);
        v = Pick();
        v.v.cursor = 6; v.v.confirmReady = false;
        team("team-notyet", v);
        v = Pick();
        Team(v.mons, true);
        v.partner = Wide; v.partnerRank = "999"; v.ruleName = "Normale Regeln der Meisterklasse"; v.ruleType = "Wettbewerbs-Gruppenkampf";
        v.ruleChips[0] = "Alle auf Lv. 50 gesetzt"; v.ruleChips[1] = "3 bis 6 Pok\xC3\xA9mon"; v.ruleChips[2] = "Gleiche Items verboten";
        for (int i = 0; i < 6; i++) v.v.tiles[i].label = "Sechstes";
        team("team-wide", v);
        v = Pick();
        v.v.menuMessage = "What would you like to do with Charjabug?"; v.v.menuItem = "Cell Battery"; v.v.menu = { "Enter", "Summary", "Back" }; v.v.menuCursor = 1;
        team("team-menu", v);
        v.v.menuItem.clear();
        team("team-menu-bare", v);
        v = Pick();
        v.ask1 = "Your team has been chosen."; v.ask2 = "Is it OK?"; v.choices = { "Yes", "No" }; v.choice = 0;
        team("team-ask", v);
    }

    // --- Ready ---
    const auto ready = [&](const std::string &name, const std::string &left, const std::string &right, const std::string &terms, int count, int level) {
        OnlineReadyView v;
        v.left = left; v.right = right; v.rules = terms; v.count = count; v.level = level;
        out.push_back({ name, [v](UI::Canvas &c, bool honey, float t, bool reduced, bool still) {
            const LinkClock clock = Clock(t, reduced, still);
            Screens::DrawReadyStyled(c, v, honey, clock);
            return Screens::LinkMoving(clock);
        }, [v](const std::vector<Op> &ops, bool honey) {
            CHECK(Says(ops, v.left) && Says(ops, v.right) && Says(ops, v.rules) && Says(ops, "VS") && s_hits.empty());
            for (const std::string &who : { v.left, v.right }) CHECK(Says(ops, Lang::Fill(T("online.ready.is_ready", "{name} is ready"), { { "name", who } })));
            int balls = 0;
            for (const Op &o : ops) balls += o.s == "t_ball_38";
            CHECK(balls == 2 * v.count);
            // The game's picture stays: no ground, no dimming.
            CHECK(FrontOf(ops) == 0);
            CHECK(Has(Plate(ops, honey ? "hc_o_ready_me" : "o_ready_me")) && Has(Plate(ops, honey ? "hc_o_ready_other" : "o_ready_other")));
        } });
    };
    ready("ready", "Elio", "Kai", "Single Battle \xC2\xB7 Normal Rules", 3, 50);
    ready("ready-plain", "Elio", "Kai", "", 0, 0);
    ready("ready-level", "Elio", "Kai", "", 0, 50);
    ready("ready-wide", Wide, Wide, "Wettbewerbs-Gruppenkampf \xC2\xB7 Normale Regeln der Klasse 9", 6, 100);

    // --- Play again? ---
    OnlineAgainView v;
    v.options[0] = "Play with the same rules"; v.options[1] = "Play with different rules";
    v.partner = "Kai"; v.rules = "Single Battle \xC2\xB7 Normal Rules";
    const auto again = [&](const std::string &name, const std::vector<LinkResult> &results) {
        v.series.Reset("Kai");
        for (LinkResult r : results) v.series.Add(r);
        const OnlineAgainView a = v;
        const bool window = !a.cancelQuestion.empty();
        out.push_back({ name, [a, window](UI::Canvas &c, bool honey, float t, bool reduced, bool still) {
            const LinkClock clock = Clock(t, reduced, still, window);
            Screens::DrawAgainStyled(c, a, honey, clock);
            return Screens::LinkMoving(clock);
        }, [a, window, two](const std::vector<Op> &ops, bool honey) {
            const std::string partner = a.partner.empty() ? T("online.partner_title", "Your partner") : a.partner;
            bool ground = false;
            for (const Op &o : ops) ground = ground || o.s.find("f_back") != std::string::npos;
            CHECK(ground);      // a page of its own: nothing of the game's list behind
            if (window)
            {
                CHECK(Says(ops, a.cancelQuestion) && two(ops) && Has(Plate(ops, honey ? "hc_o_ask_stop" : "o_ask_stop")));
                CHECK(Says(ops, Lang::Fill(T("online.cancel.body", "You and {name} stop playing and go back to the Plaza. Nothing is lost."), { { "name", partner } })));
                return;
            }
            CHECK(Says(ops, a.question.empty() ? T("online.again.title", "Would you like to keep playing?") : a.question) && Says(ops, a.options[0]) && Says(ops, a.options[1]));
            std::string sub = Lang::Fill(T("online.again.sub", "Link Battle with {name}"), { { "name", partner } });
            if (a.series.Known())
                sub += " \xC2\xB7 " + Lang::Fill(a.series.Lead() > 0 ? T("online.again.series_won", "you won {score}") : a.series.Lead() < 0 ? T("online.again.series_lost", "you lost {score}")
                                                 : T("online.again.series_tied", "tied {score}"), { { "score", a.series.Score() } });
            CHECK(Says(ops, sub));
            CHECK(Says(ops, T("online.again.cant", "Can\xE2\x80\x99t participate")) == a.cant);
            CHECK(Has(Plate(ops, honey ? "hc_o_entry_off" : "o_entry_off")) == a.cant && Has(Plate(ops, honey ? "hc_o_entry_sel" : "o_entry_sel")));
            CHECK(TapOn(ops, Button::A, T("online.choose", "Choose")) && TapOn(ops, Button::B, T("online.again.stop", "Stop playing")) && s_hits.size() == 2);
        } });
    };
    const LinkResult W = LinkResult::Won, L = LinkResult::Lost;
    again("again", { W, L, W, W });
    again("again-lost", { L, W, L });
    again("again-tied", { L, W });
    again("again-unsure", { L, W, LinkResult::Unknown });
    v.cursor = 1;
    v.cant = true;
    again("again-cant", { W });
    v.cant = false; v.cursor = 0;
    v.cancelQuestion = "Would you like to cancel the battle?"; v.cancelChoices = { "Yes", "No" }; v.cancelCursor = 1;
    again("cancel", { W });
    v.partner = Wide;
    v.cancelQuestion = "M\xC3\xB6" "chtest du den gemeinsamen Kampf an dieser Stelle wirklich ganz abbrechen?"; v.cancelChoices = { "Ja, abbrechen", "Nein, weiterspielen" };
    again("cancel-wide", { W });
    v.cancelQuestion.clear(); v.cancelChoices.clear();
    v.question = "M\xC3\xB6" "chtest du noch einen weiteren Kampf bestreiten?";
    v.options[0] = "Mit denselben Regeln weiterspielen"; v.options[1] = "Mit anderen Regeln weiterspielen";
    v.rules = "Wettbewerbs-Gruppenkampf \xC2\xB7 Normale Regeln der Meisterklasse"; v.cant = true; v.cursor = 1;
    again("again-wide", { W, W, W, W, W, W, W, W, W, W, W, L });
    v.partner.clear(); v.rules.clear(); v.cant = false;
    again("again-nobody", {});
    return out;
}

// The cursor's way, and a window coming over a page at rest.
static std::vector<State> Moving(void)
{
    std::vector<State> out;
    const auto none = [](const std::vector<Op> &, bool) {};
    const auto clock = [](float t, bool reduced, bool still, int from, bool window) {
        LinkClock c;
        c.reduced = reduced; c.still = still;
        if (still) return c;
        if (window) c.window = t; else { c.moved = t; c.from = from; }
        return c;
    };
    out.push_back({ "rules-cursor", [clock](UI::Canvas &c, bool honey, float t, bool r, bool s) { const LinkClock k = clock(t, r, s, 0, false); Screens::DrawRulesStyled(c, Rules(3, 1), true, honey, k); return Screens::LinkMoving(k); }, none });
    out.push_back({ "team-cursor", [clock](UI::Canvas &c, bool honey, float t, bool r, bool s) { const LinkClock k = clock(t, r, s, 6, false); Screens::DrawTeamStyled(c, Pick(), honey, k); return Screens::LinkMoving(k); }, none });
    out.push_back({ "team-window", [clock](UI::Canvas &c, bool honey, float t, bool r, bool s) {
        const LinkClock k = clock(t, r, s, 0, true);
        OnlineTeamView v = Pick();
        v.ask1 = "Your team has been chosen."; v.ask2 = "Is it OK?"; v.choices = { "Yes", "No" }; v.choice = 0;
        Screens::DrawTeamStyled(c, v, honey, k);
        return Screens::LinkMoving(k);
    }, none });
    return out;
}

static void More(void)
{
    // Another cursor: the pages never have two golds at rest.
    for (int honey = 0; honey < 2; honey++)
        for (int at = 0; at < 6; at++)
        {
            const std::vector<Op> ops = Ops([&](UI::Canvas &c) { Screens::DrawRulesStyled(c, Rules(6, at), true, honey != 0, LinkClock()); });
            const Box b = Plate(ops, honey ? "hc_o_entry_sel" : "o_entry_sel");
            CHECK(Has(b) && b.x1 - b.x0 < 480.f);
        }
    // Without the host's slices (an older app) nothing is drawn: the caller shows its other look.
    UI::Record::BlockForTest().hostFlags = UI::Record::HostDraws;
    CHECK(Ops([&](UI::Canvas &c) { Screens::DrawTeamStyled(c, Pick(), false, LinkClock()); }).empty());
    UI::Record::BlockForTest().hostFlags = UI::Record::HostDraws | UI::Record::HostSlices;
}

int main(int argc, char **argv)
{
    return Run(argc, argv, "online_battle_styled_test", States, Moving,
               { { "rules", .12f }, { "team", .15f }, { "team", .3f }, { "ready", .28f }, { "again", .15f } }, "o_", 37, More);
}
