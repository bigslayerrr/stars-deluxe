// The link trade's pages in Alola Edge and Hau'oli Honeycomb (Screens/OnlineTradeStyled.cpp). Every state in both
// looks, both fonts and six languages, names up to the widest, eight picture shapes, all of the motion, the taps
// (online_styled_kit.hpp).
#include "online_styled_kit.hpp"
#include "Screens/OnlineTradeStyled.hpp"

using Screens::LinkClock;
using UI::Theme::Button;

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
static const std::string Wide(12, 'W'), Dash = "\xE2\x80\x94";

static OnlineMonCard Charjabug(void)
{
    OnlineMonCard c;
    c.mon.name = "Charjabug"; c.mon.level = 18; c.mon.gender = 0; c.mon.type = 6; c.mon.icon = 4; c.mon.iconReady = true; c.species = 737;
    c.types[0] = 6; c.types[1] = 12; c.nature = "Calm"; c.ability = "Battery"; c.item = "None"; c.ot = "Elio";
    const char *moves[4] = { "Bug Bite", "Spark", "Mud-Slap", "Acrobatics" };
    const u8 types[4] = { 6, 12, 4, 2 };
    for (int i = 0; i < 4; i++) { c.moves[i] = moves[i]; c.moveTypes[i] = types[i]; }
    return c;
}
static OnlineMonCard Machoke(void)
{
    OnlineMonCard c;
    c.mon.name = "Machoke"; c.mon.level = 31; c.mon.gender = 0; c.mon.type = 1; c.mon.icon = 2; c.mon.iconReady = true; c.species = 67;
    c.types[0] = 1; c.nature = "Brave"; c.ability = "Guts"; c.item = "None"; c.ot = "Kai"; c.evolvesTo = "Machamp";
    const char *moves[4] = { "Karate Chop", "Revenge", "Rock Slide", "Bulk Up" };
    const u8 types[4] = { 1, 1, 5, 1 };
    for (int i = 0; i < 4; i++) { c.moves[i] = moves[i]; c.moveTypes[i] = types[i]; }
    return c;
}
// Every field as long as it gets.
static OnlineMonCard Widest(void)
{
    OnlineMonCard c = Machoke();
    c.mon.name = c.ot = c.evolvesTo = Wide; c.mon.level = 100; c.mon.shiny = true; c.mon.gender = 1;
    c.types[1] = 13;
    c.nature = "Hitzig"; c.ability = "Regenerationsmacht"; c.item = "\xC3\x9C" "berschussenergie-Speicher";
    for (std::string &m : c.moves) m = "Bl\xC3\xBCtenwirbel-Tanz";
    return c;
}
static OnlineMonCard Egg(void)
{
    OnlineMonCard c;
    c.mon.name = "Egg"; c.mon.egg = true; c.mon.icon = 6; c.mon.iconReady = true;
    return c;
}

static TradeBoxView Party(void)
{
    TradeBoxView v;
    v.boxName = "Box 1";
    const char *names[6] = { "Hoxogun", "Torracat", "Brionne", "Charjabug", "Noibat", "Yungoos" };
    const int levels[6] = { 20, 19, 18, 18, 16, 15 };
    const u8 types[6] = { 11, 9, 10, 6, 2, 0 };
    for (int i = 0; i < 6; i++)
    {
        OnlineMon &m = v.party[i];
        m.name = names[i]; m.level = levels[i]; m.type = types[i]; m.gender = (u8)(i == 1 || i == 2 || i == 4); m.icon = (u16)(i + 1); m.iconReady = true;
    }
    v.party[4].shiny = true;
    v.cursor = BoxSlots + 3;
    v.haveCard = true;
    v.card = Charjabug();
    v.partner = "Kai"; v.partnerStatus = "Kai is choosing what to offer";
    for (u32 i = 0; i < BoxSlots; i++)
    {
        v.slotType[i] = i == 12 || i == 15 || i == 20 || i == 21 || i > 24 ? 0xFF : (u8)(i * 7 % 18);
        v.slotIcon[i] = (u16)(1 + i % 6);
        v.slotReady[i] = true;
    }
    v.slotMark[6] = v.slotMark[17] = BoxMarkShiny;
    v.slotMark[24] = BoxMarkEgg;
    return v;
}
static TradeOfferView Offer(void)
{
    TradeOfferView v;
    v.mine = Charjabug(); v.theirs = Machoke();
    v.partner = "Kai"; v.partnerReady = true;
    v.choices = { "Trade", "Check Yours", "Check Partner\xE2\x80\x99s", "Cancel" };
    v.choice = 0;
    return v;
}

// All that is known of a Pokemon is on its card, a dash where nothing is.
static void CardSays(const std::vector<Op> &ops, const OnlineMonCard &c)
{
    CHECK(Says(ops, c.mon.egg ? T("mon.egg", "Egg") : c.mon.name));
    int dashes = 0;
    for (const Op &o : ops) dashes += o.kind == Op::Text && o.s == Dash;
    if (c.mon.egg) { CHECK(dashes >= 4); return; }
    for (const std::string *s : { &c.nature, &c.ability, &c.item, &c.ot }) { if (s->empty()) CHECK(dashes > 0); else CHECK(Says(ops, *s)); }
    for (const std::string &m : c.moves) CHECK(Says(ops, m));
    if (!c.evolvesTo.empty()) CHECK(Says(ops, Lang::Fill(T("online.offer.evolves", "Evolves when traded \xE2\x86\x92 {name}"), { { "name", c.evolvesTo } })));
}

static std::vector<State> States(void)
{
    std::vector<State> out;
    const auto box = [&](const std::string &name, const TradeBoxView &v) {
        const bool window = !v.choices.empty();
        out.push_back({ name, [v, window](UI::Canvas &c, bool honey, float t, bool reduced, bool still) {
            const LinkClock clock = Clock(t, reduced, still, window);
            Screens::DrawTradeBoxStyled(c, v, honey, clock);
            return Screens::LinkMoving(clock);
        }, [v, window](const std::vector<Op> &ops, bool honey) {
            const std::string own = honey ? "hc_o_" : "o_";
            if (window)
            {
                for (const std::string &c : v.choices) CHECK(Says(ops, c));
                CHECK(Says(ops, v.ask) && s_hits.size() == 2 && TapOn(ops, Button::A, T("online.ok", "OK")) && TapOn(ops, Button::B, T("online.back", "Back")));
                return;
            }
            const bool inBox = v.cursor < BoxSlots;
            CHECK(Says(ops, OnlineModeTitle(OnlineMode::Trade)) && Says(ops, v.partnerStatus) && Says(ops, T("online.tpick.party", "Party")) && Says(ops, v.boxName));
            if (v.haveCard) { CardSays(ops, v.card); CHECK(Says(ops, UI::Theme::Upper(T("online.tpick.choice", "YOUR CHOICE")))); }
            CHECK(Has(Plate(ops, own + "card_mon_640")) == v.haveCard);
            // A, Y, B and the shoulders, which turn the boxes.
            CHECK(s_hits.size() == 5 && TapOn(ops, Button::A, T("online.tpick.offer", "Offer this Pok\xC3\xA9mon")) && TapOn(ops, Button::Y, T("online.tpick.summary", "Summary"))
                  && TapOn(ops, Button::B, T("online.cancel", "Cancel")) && HitOf(Button::L) != nullptr && HitOf(Button::R) != nullptr);
            int icons = 0, want = v.haveCard && v.card.mon.iconReady && !v.card.mon.egg, free = 0, freeWant = 0;
            for (const Op &o : ops) { icons += o.kind == Op::Image; free += o.s == own + "free"; }
            if (inBox) for (u32 i = 0; i < BoxSlots; i++) want += v.slotType[i] != 0xFF && v.slotReady[i] && v.slotIcon[i] != 0;
            else for (const OnlineMon &m : v.party) { want += !m.name.empty() && m.iconReady; freeWant += m.name.empty(); if (!m.name.empty()) CHECK(Says(ops, m.name)); }
            CHECK(icons == want && free == freeWant);
        } });
    };
    TradeBoxView v = Party();
    box("tpick", v);
    v.party[4] = v.party[5] = OnlineMon(); v.cursor = BoxSlots + 5; v.haveCard = false; v.card = OnlineMonCard(); v.partnerStatus.clear();
    box("tpick-empty", v);
    v = Party(); v.cursor = 6;
    box("tpick-box", v);
    v.cursor = 24; v.card = Egg();
    for (u32 i = 10; i < BoxSlots; i++) v.slotReady[i] = false;
    box("tpick-loading", v);
    v = Party(); v.partner.clear();
    box("tpick-nobody", v);
    v = Party(); v.partner = Wide; v.card = Widest(); v.boxName = "Kampfkandidaten"; v.partnerStatus = "Ich tausche mein " + Wide + " bei dir ein, wenn du m\xC3\xB6" "chtest!";
    for (OnlineMon &m : v.party) { m.name = Wide; m.level = 100; m.gender = 1; m.shiny = true; }
    box("tpick-wide", v);
    v = Party(); v.choices = { "Offer for trade", "Summary", "Back" }; v.choice = 0;
    box("tpick-menu", v);
    v.choices = { "Yes", "No" }; v.choice = 1; v.ask = "Would you like to quit the Pok\xC3\xA9mon trade?";
    box("tpick-ask", v);
    v.haveCard = false; v.ask.clear();
    box("tpick-bare", v);

    const auto offer = [&](const std::string &name, const TradeOfferView &o) {
        out.push_back({ name, [o](UI::Canvas &c, bool honey, float t, bool reduced, bool still) {
            const LinkClock clock = Clock(t, reduced, still);
            Screens::DrawOfferStyled(c, o, honey, clock);
            return Screens::LinkMoving(clock);
        }, [o](const std::vector<Op> &ops, bool honey) {
            const std::string partner = o.partner.empty() ? T("online.partner_title", "Your partner") : o.partner, own = honey ? "hc_o_" : "o_";
            CardSays(ops, o.mine); CardSays(ops, o.theirs);
            CHECK(Says(ops, UI::Theme::Upper(T("online.offer.you", "YOU OFFER"))) && Says(ops, UI::Theme::Upper(Lang::Fill(T("online.offer.they", "{name} offers"), { { "name", partner } }))));
            CHECK(Says(ops, Lang::Fill(T("online.offer.ready", "{name} is ready"), { { "name", partner } })) == o.partnerReady);
            static const Button faces[4] = { Button::A, Button::X, Button::Y, Button::B };
            CHECK(s_hits.size() == o.choices.size());
            for (size_t i = 0; i < o.choices.size(); i++) CHECK(Says(ops, o.choices[i]) && HitOf(faces[i]) != nullptr);
            CHECK(Has(Plate(ops, own + "answer_sel")) == (o.choice >= 0 && !o.choices.empty()) && Has(Plate(ops, own + "swap")));
        } });
    };
    TradeOfferView o = Offer();
    offer("offer", o);
    o.choice = 1; o.theirs.evolvesTo.clear();
    offer("offer-theirs", o);
    o.choice = 3; o.theirs = Egg();
    offer("offer-cancel", o);
    o = Offer(); o.choices.clear(); o.partnerReady = false;
    offer("offer-wait", o);
    // What the layout alone tells: a name, a level, types.
    o = Offer(); o.partner.clear();
    o.theirs = OnlineMonCard(); o.theirs.mon.name = "Kai's best"; o.theirs.mon.level = 40;
    offer("offer-little", o);
    o = Offer(); o.partner = Wide; o.mine = o.theirs = Widest();
    o.choices = { "Tauschen", "Dein Pok\xC3\xA9mon pr\xC3\xBC" "fen", "Pok\xC3\xA9mon des Partners pr\xC3\xBC" "fen", "Abbrechen" };
    offer("offer-wide", o);

    const auto confirm = [&](const std::string &name, const TradeConfirmView &f, const TradeOfferView *behind) {
        const TradeOfferView back = behind != nullptr ? *behind : TradeOfferView();
        const bool with = behind != nullptr;
        out.push_back({ name, [f, back, with](UI::Canvas &c, bool honey, float t, bool reduced, bool still) {
            const LinkClock clock = Clock(t, reduced, still);
            Screens::DrawTradeConfirmStyled(c, f, with ? &back : nullptr, honey, clock);
            return Screens::LinkMoving(clock);
        }, [f](const std::vector<Op> &ops, bool) {
            CHECK(Says(ops, Lang::Fill(T("online.tconfirm.title", "Trade {mine} for {theirs}?"), { { "mine", f.mine }, { "theirs", f.theirs } })));
            CHECK(Says(ops, T("online.tconfirm.yes", "You said yes")) && Says(ops, T("online.tconfirm.starts", "The trade starts")));
            CHECK(s_hits.size() == 1 && TapOn(ops, Button::B, T("online.tconfirm.cancel", "Cancel the trade")));
        } });
    };
    const TradeOfferView back = Offer();
    confirm("confirm", TradeConfirmView{ "Charjabug", "Machoke", "Machamp", "Kai", Handshake::Sent, 15 }, &back);
    confirm("confirm-starts", TradeConfirmView{ "Charjabug", "Machoke", "", "Kai", Handshake::Confirmed, 80 }, &back);
    confirm("confirm-alone", TradeConfirmView{ "Charjabug", "Machoke", "", "", Handshake::Sent, 40 }, nullptr);
    confirm("confirm-wide", TradeConfirmView{ Wide, Wide, Wide, Wide, Handshake::Sent, 60 }, &back);

    const auto over = [&](const std::string &name, const TradeSendView &s, bool evolution) {
        out.push_back({ name, [s, evolution](UI::Canvas &c, bool honey, float t, bool reduced, bool still) {
            const LinkClock clock = Clock(t, reduced, still);
            if (evolution) Screens::DrawTradeEvolutionStyled(c, s, honey, clock); else Screens::DrawTradeSendStyled(c, s, honey, clock);
            return Screens::LinkMoving(clock);
        }, [s, evolution](const std::vector<Op> &ops, bool) {
            CHECK(FrontOf(ops) == 0 && s_hits.empty());       // over the game's own picture, and the game keeps its touch screen
            const std::string partner = s.partner.empty() ? T("online.partner_title", "Your partner") : s.partner;
            if (!evolution) { CHECK(Says(ops, s.mine.name) && Says(ops, s.theirs.name)); return; }
            CHECK(Says(ops, Lang::Fill(T("online.tevo.title", "What? {mon} is evolving!"), { { "mon", s.theirs.name } })));
            CHECK(Says(ops, Lang::Fill(T("online.tevo.arrived", "{mon} arrived from {name}"), { { "mon", s.theirs.name }, { "name", partner } })));
            if (!s.evolvesTo.empty()) CHECK(Says(ops, Lang::Fill(T("online.tevo.sub", "Traded from {name} \xC2\xB7 it evolves into {evo}"), { { "name", partner }, { "evo", s.evolvesTo } })));
        } });
    };
    TradeSendView s{ Charjabug().mon, Machoke().mon, "Kai", "Machamp" };
    over("send", s, false); over("evolution", s, true);
    s.evolvesTo.clear();
    over("evolution-plain", s, true);
    s.partner = s.mine.name = s.theirs.name = s.evolvesTo = Wide;
    over("send-wide", s, false); over("evolution-wide", s, true);
    s.partner.clear();
    over("send-nobody", s, false);
    return out;
}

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
    out.push_back({ "party-cursor", [clock](UI::Canvas &c, bool honey, float t, bool r, bool s) { const LinkClock k = clock(t, r, s, BoxSlots, false); Screens::DrawTradeBoxStyled(c, Party(), honey, k); return Screens::LinkMoving(k); }, none });
    out.push_back({ "offer-cursor", [clock](UI::Canvas &c, bool honey, float t, bool r, bool s) { const LinkClock k = clock(t, r, s, 2, false); Screens::DrawOfferStyled(c, Offer(), honey, k); return Screens::LinkMoving(k); }, none });
    out.push_back({ "party-window", [clock](UI::Canvas &c, bool honey, float t, bool r, bool s) {
        const LinkClock k = clock(t, r, s, 0, true);
        TradeBoxView v = Party();
        v.choices = { "Offer for trade", "Summary", "Back" }; v.choice = 0;
        Screens::DrawTradeBoxStyled(c, v, honey, k);
        return Screens::LinkMoving(k);
    }, none });
    return out;
}

static void More(void)
{
    // One gold place at rest, wherever the cursor is; none outside the party and the box.
    for (int honey = 0; honey < 2; honey++)
        for (u32 at = 0; at <= BoxSlots + BoxPartySlots; at++)
        {
            TradeBoxView v = Party();
            v.cursor = at;
            const std::vector<Op> ops = Ops([&](UI::Canvas &c) { Screens::DrawTradeBoxStyled(c, v, honey != 0, LinkClock()); });
            int rings = 0, blooms = 0;
            for (const Op &o : ops) { rings += o.s == (honey ? "hc_t_mon_ring" : "t_mon_ring"); blooms += o.s.find("bloom_") != std::string::npos; }
            CHECK(blooms == (at < BoxSlots + BoxPartySlots) && (rings > 0) == (at >= BoxSlots && at < BoxSlots + BoxPartySlots));
        }
    UI::Record::BlockForTest().hostFlags = UI::Record::HostDraws;
    CHECK(Ops([&](UI::Canvas &c) { Screens::DrawOfferStyled(c, Offer(), false, LinkClock()); }).empty());
    UI::Record::BlockForTest().hostFlags = UI::Record::HostDraws | UI::Record::HostSlices;
}

int main(int argc, char **argv)
{
    return Run(argc, argv, "online_trade_styled_test", States, Moving,
               { { "tpick", .15f }, { "tpick-menu", .08f }, { "offer", .3f }, { "confirm", .15f }, { "send", .2f }, { "evolution", .2f } }, "o_", 55, More);
}
