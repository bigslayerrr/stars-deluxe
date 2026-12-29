// The game's own messages, questions and lists and the Link Cable's question in Alola Edge and Hau'oli Honeycomb
// (Screens/GameMessageStyled.cpp). What OnlineFlow.cpp makes of the game's text, in both looks, both fonts and six languages, up to
// the longest, eight picture shapes, all of the motion, the taps (online_styled_kit.hpp).
#include "online_styled_kit.hpp"
#include "Screens/GameMessageStyled.hpp"
#include "Screens/OnlineFlow.hpp"
#include "online_notice_samples.hpp"

using Screens::LinkClock;
using UI::Theme::Button;

static LinkClock Clock(float t, bool reduced, bool still)
{
    LinkClock c;
    c.shown = c.window = still ? 99.f : t;
    c.reduced = reduced;
    c.still = still;
    return c;
}
static const std::string Wide(12, 'W');
static std::vector<UI::Rect> s_plates;

static std::vector<OnlineNativeButton> Buttons(const std::vector<std::string> &texts)
{
    std::vector<OnlineNativeButton> out;
    for (const std::string &t : texts) out.push_back({ t, 0.f, 0.f });
    return out;
}

static std::vector<State> States(void)
{
    std::vector<State> out;
    const auto card = [&](const std::string &name, const OnlineNativeCardView &v, OnlineMode mode, size_t hits) {
        out.push_back({ name, [v](UI::Canvas &c, bool honey, float t, bool reduced, bool still) {
            const LinkClock clock = Clock(t, reduced, still);
            s_plates.clear();
            Screens::DrawGameMessageStyled(c, v, honey, clock, &s_plates);
            return Screens::LinkMoving(clock);
        }, [v, mode, hits](const std::vector<Op> &ops, bool honey) {
            CHECK(v.mode == mode && Says(ops, mode == OnlineMode::None ? T("online.festival_plaza", "Festival Plaza") : OnlineModeTitle(mode)));
            CHECK(Says(ops, v.title.empty() || v.emptyList ? v.body : v.title));
            for (const std::string &c : v.choices) CHECK(Says(ops, c));
            CHECK(s_hits.size() == hits && s_plates.size() == v.choices.size());
            // The answers' tap areas: one after the other, none on another, big enough for a finger.
            for (size_t i = 0; i < s_plates.size(); i++)
            {
                CHECK(s_plates[i].h >= 9 && s_plates[i].w >= 60);
                for (size_t j = i + 1; j < s_plates.size(); j++) CHECK(s_plates[i].Bottom() <= s_plates[j].y + 1 || s_plates[i].Right() <= s_plates[j].x + 1);
            }
            int golds = 0;
            for (const Op &o : ops) golds += o.s.find("bloom_60") != std::string::npos;
            CHECK(golds == !v.choices.empty());
            // Its window is there, and high enough for all of it.
            std::string panel;
            for (const Op &o : ops) if (o.s.find("bl_talk_list_") != std::string::npos) panel = o.s;
            CHECK(!panel.empty() && (panel.compare(0, 3, "hc_") == 0) == honey && Has(Plate(ops, panel)));
        } });
    };
    OnlineNativeText t;
    const auto message = [&](const std::string &name, const std::string &text, const std::string &scene, OnlineMode mode, size_t hits) {
        t = OnlineNativeText();
        t.block = text;
        card(name, BuildNativePrompt(t, scene).card, mode, hits);
    };
    message("message", "That guest is busy right now. Please try again in a little while.", "FieldRo", OnlineMode::None, 1);
    message("message-short", "OK!", "FieldRo", OnlineMode::None, 1);
    message("message-wait", "Communicating... Please wait.", "FieldRo", OnlineMode::None, 0);
    message("message-ask", "Would you like to save a Battle Video?", "NBR", OnlineMode::Battle, 2);
    message("message-trade", "Your communication partner has ended the trade.", "Box", OnlineMode::Trade, 1);
    message("message-stopped", "Kai stopped playing, so the battle is over.", "TeamSelect", OnlineMode::Battle, 1);
    message("message-lines", "The other player\nhas ended the\nconnection.", "FieldRo", OnlineMode::None, 1);
    t = OnlineNativeText();
    t.notice = "Attention! If you turn the game off while you are connected, the other player has to wait and the battle does not count. Please end the connection first.";
    card("message-long", BuildNativePrompt(t, "FieldRo").card, OnlineMode::None, 1);
    t.notice += " " + t.notice + " " + t.notice;
    card("message-longest", BuildNativePrompt(t, "FieldRo").card, OnlineMode::None, 1);
    // The trade's notice as long and in as many lines as in the game's longest language and in Japanese, as the reader gives
    // it, under Link Trade.
    for (const NoticeSamples::Sample &sample : NoticeSamples::All())
    {
        t = OnlineNativeText();
        t.notice = NoticeSamples::Body(sample);
        card(std::string("notice-") + sample.name, BuildNativePrompt(t, "P2PTrade").card, OnlineMode::Trade, 1);
    }

    const std::string who = "Who do you want to play with?";
    t = OnlineNativeText();
    t.block = "Would you like to save a Battle Video?";
    t.commands = Buttons({ "Yes", "No" });
    card("two-answers", BuildNativePrompt(t, "NBR").card, OnlineMode::Battle, 2);
    t.block = Wide + " " + Wide + " " + Wide + " m\xC3\xB6" "chte mit dir k\xC3\xA4mpfen. Willst du die Herausforderung annehmen und jetzt k\xC3\xA4mpfen?";
    t.commands = Buttons({ "Herausforderung annehmen", "Herausforderung ablehnen" });
    card("two-answers-wide", BuildNativePrompt(t, "NBR").card, OnlineMode::Battle, 2);
    t = OnlineNativeText();
    t.msgC = who; t.plazaC = Buttons({ "Look for players", "Guests", "Friends", "Back" });
    OnlineNativeCardView menu = BuildNativePrompt(t, "FieldRo").card;
    menu.cursor = 1;
    card("plaza-menu", menu, OnlineMode::None, 2);
    for (int n = 3; n <= 8; n++)
    {
        t = OnlineNativeText();
        const std::vector<std::string> names = { "Kai", "Mika", "Ravi", "Ana", "Tomas", "Lio", "Noa", "Pia" };
        t.guests = Buttons(std::vector<std::string>(names.begin(), names.begin() + n));
        OnlineNativeCardView v = BuildNativePrompt(t, "FieldRo").card;
        v.cursor = 2;
        card("guests-" + std::to_string(n), v, OnlineMode::None, 2);
        t.guests = Buttons(std::vector<std::string>(n, Wide + " " + Wide + " " + Wide));
        v = BuildNativePrompt(t, "FieldRo").card;
        v.title = who + " " + who + " " + who;
        v.cursor = n - 1;
        card("list-wide-" + std::to_string(n), v, OnlineMode::None, 2);
    }
    t = OnlineNativeText();
    t.guests = Buttons({ "Kai" });
    card("guests-1", BuildNativePrompt(t, "FieldRo").card, OnlineMode::None, 2);
    t = OnlineNativeText();
    t.noGuests = true;
    card("guests-0", BuildNativePrompt(t, "JoinFestaPlayerListSelect", OnlineMode::Trade).card, OnlineMode::Trade, 1);
    t = OnlineNativeText();
    t.block = "What would you like to do?"; t.nbr = Buttons({ "Let the battle begin!", "Check the rules", "Back" });
    card("lobby", BuildNativePrompt(t, "NBR").card, OnlineMode::Battle, 2);

    const auto cable = [&](const std::string &name, const Screens::CableQuestion &q) {
        out.push_back({ name, [q](UI::Canvas &c, bool honey, float at, bool reduced, bool still) {
            const LinkClock clock = Clock(at, reduced, still);
            s_plates.clear();
            Screens::DrawCableQuestionStyled(c, q, honey, clock, &s_plates);
            return Screens::LinkMoving(clock);
        }, [q](const std::vector<Op> &ops, bool) {
            CHECK(Says(ops, q.text) && Says(ops, q.answers[0]) && Says(ops, q.answers[1]) && s_plates.size() == 2);
            CHECK(s_hits.size() == 2 && TapOn(ops, Button::A, T("online.choose", "Choose")) && TapOn(ops, Button::B, T("online.back", "Back")));
        } });
    };
    cable("cable", { "What will Clamperl become?", { "Huntail", "Gorebyss" }, 0 });
    cable("cable-wide", { "Zu welchem Pok\xC3\xA9mon soll " + Wide + " werden?", { Wide, Wide }, 1 });
    return out;
}

static std::vector<State> Moving(void)
{
    std::vector<State> out;
    out.push_back({ "answer", [](UI::Canvas &c, bool honey, float t, bool r, bool s) {
        LinkClock k;
        k.reduced = r; k.still = s;
        if (!s) { k.chosen = t; k.choiceFrom = 0; }
        OnlineNativeCardView v;
        v.title = "Who do you want to play with?"; v.choices = { "Look for players", "Guests", "Friends", "Back" }; v.cursor = 2;
        Screens::DrawGameMessageStyled(c, v, honey, k, nullptr);
        return Screens::LinkMoving(k);
    }, [](const std::vector<Op> &, bool) {} });
    // The next message: only its window comes up again.
    out.push_back({ "next", [](UI::Canvas &c, bool honey, float t, bool r, bool s) {
        LinkClock k;
        k.reduced = r; k.still = s;
        if (!s) k.window = t;
        OnlineNativeCardView v;
        v.body = "That guest is busy right now."; v.okChip = true;
        Screens::DrawGameMessageStyled(c, v, honey, k, nullptr);
        return Screens::LinkMoving(k);
    }, [](const std::vector<Op> &, bool) {} });
    return out;
}

static void More(void)
{
    UI::Record::BlockForTest().hostFlags = UI::Record::HostDraws;
    OnlineNativeCardView v;
    v.body = "OK!";
    CHECK(Ops([&](UI::Canvas &c) { Screens::DrawGameMessageStyled(c, v, false, LinkClock(), nullptr); }).empty());
    UI::Record::BlockForTest().hostFlags = UI::Record::HostDraws | UI::Record::HostSlices;
}

int main(int argc, char **argv)
{
    return Run(argc, argv, "game_message_styled_test", States, Moving,
               { { "message", .15f }, { "plaza-menu", .15f }, { "lobby", .15f }, { "cable", .15f } }, "o_", 5, More);
}
