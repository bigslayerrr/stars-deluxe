#include "Screens/OnlineTradeStyled.hpp"

#include "Screens/OnlinePageParts.hpp"
#include "UI/GameAssets.hpp"

namespace OneScreen
{
namespace Screens
{
    using namespace OnlinePage;
    using OnlineParts::Hints;

    static Mon MonOf(const OnlineMon &m)
    {
        Mon mon;
        mon.name = m.egg ? std::string(TR("mon.egg", "Egg", "Name shown for an Egg. Max 10")) : m.name;
        mon.icon = m.icon; mon.ready = m.iconReady; mon.type = m.type; mon.egg = m.egg;
        if (m.egg) return mon;
        if (m.level > 0) mon.level = std::to_string(m.level);
        mon.gender = m.gender; mon.shiny = m.shiny;
        return mon;
    }

    // --- A Pokemon's card, 700 high: 640 wide on the box page, 830 in the offers ---

    static void BigPortrait(const Pen &pen, const Tone &k, const Mon &m, float x, float y, float size)
    {
        char name[40];
        std::snprintf(name, sizeof(name), k.honey ? "hc_p_gem_%s_230" : "p_portrait_%s_210", TypeOf(m));
        const float down = k.honey ? size * 0.06f : 0.f;
        pen.At(x, y + down).Scaled(size / (k.honey ? 230.f : 210.f), 0.f, 0.f).Slice(name, 0.f, 0.f);
        if (m.ready) pen.Icon(m.icon, x + size / 2.f, y + size / 2.f, size * (k.honey ? 0.62f : 0.72f), false);
    }

    static void MonCard(const Pen &pen, const Tone &k, float x, float y, float w, const OnlineMonCard &card, const std::string &label, bool red, const std::string &ready)
    {
        const bool wide = w > 700.f, egg = card.mon.egg;
        const Mon mon = MonOf(card.mon);
        pen.Slice(O(k, wide ? "card_mon_830" : "card_mon_640").c_str(), x, y);
        Flower(pen, k, "line_right", x + w - 330.f, y + 400.f);
        Flower(pen, k, "corner", x + w - 88.f, y - 62.f);
        {
            const std::string text = UI::Theme::Upper(label);
            const Font f = P::Fit(Font{ 24.f, 1000, false, 2.2f, 2.f, 1.f }, text, w - 220.f, 15.f);
            pen.H3(O(k, red ? "tag_red" : "tag").c_str(), x + 28.f, y - 26.f, std::max(300.f, std::round(P::TextWidth(text, f) + 110.f)), 24.f, k.honey ? 30.f : 24.f);
            Mid(pen, text, x + 74.f, y + 2.f, f, White, k.ink);
        }

        if (egg) pen.At(x + 66.f, y + 46.f).Scaled(k.honey ? 0.95f : 190.f / 210.f, 0.f, 0.f).Slice(k.honey ? "hc_p_egg_200" : "p_egg_210", 0.f, 0.f);
        else BigPortrait(pen, k, mon, x + 44.f, y + 44.f, 204.f);
        const UI::GameAssets *assets = !egg && card.ball >= 1 && card.ball <= 16 ? UI::GetGameAssets() : nullptr;
        if (const UI::Image *ball = assets != nullptr ? assets->Ball(card.ball) : nullptr) pen.Picture(*ball, 24, x + 74.f, y + 218.f, 56.f);

        const float tx = x + 268.f, right = x + w - 44.f;
        Mid(pen, mon.name, tx, y + (ready.empty() ? 96.f : 102.f), O3(48.f), mon.shiny ? Gold : White, k.ink, right - tx - 44.f, 18.f);
        if (!egg)
        {
            float at = tx + 2.f;
            if (!mon.level.empty())
            {
                std::string word = Filled(TR("mon.level", "Lv. {level}", "Level on plates and cards; {level} a number. Max 8"), { { "level", "" } });
                while (!word.empty() && word.back() == ' ') word.pop_back();
                at += Mid(pen, word, at, y + 148.f, O2(20.f), Gold, k.ink) + 4.f;
                at += Mid(pen, mon.level, at, y + 146.f, O2(28.f), White, k.ink) + 14.f;
            }
            if (mon.gender < 2)
            {
                const float g = k.honey ? 30.f : 26.f;
                pen.Slice(k.honey ? (mon.gender == 0 ? "hc_t_male_30" : "hc_t_female_30") : mon.gender == 0 ? "gender_male_26" : "gender_female_26", at, y + 146.f - g / 2.f);
                at += 36.f;
            }
            if (mon.shiny) pen.Slice("mark_shiny_28", at, y + 132.f);
            at = tx;
            for (int i = 0; i < 2; i++)
                if (card.types[i] < 18 && (i == 0 || card.types[1] != card.types[0])) at += pen.TypePill(card.types[i], at, y + 184.f, 34.f) + 12.f;
            if (!card.evolvesTo.empty())
            {
                // With the widest names it starts further left rather than leave the card.
                const std::string text = Filled(TR("online.offer.evolves", "Evolves when traded \xE2\x86\x92 {name}",
                                                   "08 offer: chip on a Pok\xC3\xA9mon that evolves by this trade; {name} what it becomes. Max 36"), { { "name", card.evolvesTo } });
                const float room = right - tx - 38.f;
                PutPill(pen, text, std::min(tx, right - PillWidth(text, 34.f, room)), y + 228.f, 34.f, Gold, Night, room);
            }
        }
        if (!ready.empty()) PutPill(pen, ready, x + w - (k.honey ? 112.f : 104.f), y + 30.f, 36.f, Rgb(0x38, 0xD0, 0x58), Night, w - 440.f, true, 0.f, true);

        // Always four rows; what the game hasn't told (mostly the partner's) is a dash.
        const std::vector<std::string> keys = { TR("online.card.nature", "NATURE", "Online trade card row label, capitals. Max 16"),
                                                TR("online.card.ability", "ABILITY", "Online trade card row label, capitals. Max 16"),
                                                TR("online.card.item", "HELD ITEM", "Online trade card row label, capitals. Max 16"),
                                                TR("online.card.ot", "ORIGINAL TRAINER", "Online trade card row label, capitals. Max 18") };
        const std::string values[4] = { card.nature, card.ability, card.item, card.ot };
        const float key = wide ? 280.f : 230.f, room = w - 88.f - key - 40.f;
        const Font kf = Font{ 20.f, 1000, false, 2.2f, 2.f, 0.5f };
        const float ks = Common(keys, kf, [&](size_t) { return key - 34.f; }, 16.f);
        for (int i = 0; i < 4; i++)
        {
            const float ry = y + 280.f + 62.f * (float)i;
            pen.Slice(O(k, wide ? "row_742" : "row_552").c_str(), x + 44.f, ry);
            Block(pen, keys[i], x + 64.f, ry + 26.f, Font{ ks, 1000, false, 2.2f, 2.f, 0.5f }, k.label, k.ink, key - 34.f, 16.f);
            Block(pen, egg || values[i].empty() ? std::string("\xE2\x80\x94") : values[i], x + 44.f + key + 20.f, ry + 26.f, O2(24.f), White, k.ink, room, 18.f);
        }
        if (egg) { Flower(pen, k, "spray_small", x + w / 2.f - 132.f, y + 520.f); return; }
        const float mw = (w - 104.f) / 2.f;
        for (int i = 0; i < 4; i++)
        {
            if (card.moves[i].empty()) continue;
            const float mx = x + 44.f + (float)(i % 2) * (mw + 16.f), my = y + 538.f + 70.f * (float)(i / 2);
            pen.H3(O(k, (std::string("move_") + P::TypeSlug(card.moveTypes[i])).c_str()).c_str(), mx, my, mw, 24.f, k.honey ? 32.f : 24.f);
            Mid(pen, card.moves[i], mx + 33.f, my + 29.f, O2(26.f, true), White, k.ink, mw - 65.f, 16.f);
        }
    }

    // --- The Pokemon to offer: the party or a box ---

    // L or R beside the tabs.
    static void Shoulder(const Pen &pen, Button b, float x)
    {
        pen.H3("chip_46", x, 95.f, 48.f, 23.f, 23.f);
        pen.Face(b, x + 8.f, 102.f);
        UI::Theme::AddPromptHit(PageSpot(x, 95.f, 48.f, 46.f), b);
    }

    static void PartyPlaces(const Pen &page, const Tone &k, const TradeBoxView &view, const Dock &d, const LinkClock &c)
    {
        const float w = (d.W() - 28.f) / 2.f, s = 148.f / 160.f;
        for (int gold = 0; gold < 2; gold++)
            for (int i = 0; i < (int)BoxPartySlots; i++)
            {
                const float on = Lit(c, (int)BoxSlots + i, (int)view.cursor);
                if ((on > 0.f) != (gold == 1)) continue;
                const Pen at = Enter(page, c, 0.06f + 0.03f * (float)i, 140.f, 0.f).At(d.x + (float)(i % 2) * (w + 28.f), 180.f + 166.f * (float)(i / 2));
                if (view.party[i].name.empty())
                {
                    at.Slice(O(k, "free").c_str(), 0.f, 0.f);
                    if (on > 0.f) { at.Slice(O(k, "free_sel").c_str(), 0.f, 0.f, on); Bloom(at, k, 60, 6.f, 74.f, on); }
                }
                else MonPlate(at.Scaled(s, 0.f, 0.f), k, MonOf(view.party[i]), w / s, on, false);
            }
    }

    static void BoxPlaces(const Pen &pen, const Tone &k, const TradeBoxView &view, const Dock &d, const LinkClock &c)
    {
        constexpr float Gap = 12.f, Top = 180.f;
        const float w = (d.W() - Gap * (float)(BoxColumns - 1)) / (float)BoxColumns, h = (482.f - Gap * (float)(BoxRows - 1)) / (float)BoxRows, r = k.honey ? 24.f : 12.f;
        for (int gold = 0; gold < 2; gold++)
            for (int i = 0; i < (int)BoxSlots; i++)
            {
                const float on = Lit(c, i, (int)view.cursor);
                if ((on > 0.f) != (gold == 1)) continue;
                const float x = d.x + (float)(i % (int)BoxColumns) * (w + Gap), y = Top + (float)(i / (int)BoxColumns) * (h + Gap), cx = x + w / 2.f, cy = y + h / 2.f;
                pen.Fill(x, y, w, h, r, k.honey ? Rgb(4, 40, 60, 0x80) : Rgb(8, 24, 70, 0x6B));
                pen.Ring(x, y, w, h, r, 2.f, Rgb(0xFF, 0xFF, 0xFF, 0x1A));
                if (on > 0.f)
                {
                    const Pen lit = pen.Faded(on);
                    lit.Fill(x - 5.f, y - 5.f, w + 10.f, h + 10.f, r + 5.f, White);
                    lit.Fill(x, y, w, h, r, Gold);
                }
                if (view.slotType[i] != 0xFF)
                {
                    if (view.slotReady[i] && view.slotIcon[i] != 0)
                    {
                        pen.Icon(view.slotIcon[i], cx, cy, 72.f, false);
                        if (view.slotMark[i] & BoxMarkShiny) pen.Slice("mark_shiny_28", x + w - 36.f, y + 8.f);
                    }
                    else
                    {
                        // Its type's colour until its picture is there.
                        pen.Fill(cx - 26.f, cy - 26.f, 52.f, 52.f, 26.f, k.ink);
                        pen.Fill(cx - 22.f, cy - 22.f, 44.f, 44.f, 22.f, P::TypeColor(view.slotType[i]));
                    }
                }
                if (on > 0.f) Bloom(pen, k, 48, x + 4.f, cy, on);
            }
    }

    void DrawTradeBoxStyled(UI::Canvas &canvas, const TradeBoxView &view, bool honey, const LinkClock &c)
    {
        if (!UI::Slices::On(canvas)) return;
        const Tone &k = honey ? HoneyTone : EdgeTone;
        const Pen page = Page(canvas, k, 95);
        const Dock d = DockOf(k);
        const bool inBox = view.cursor < BoxSlots;
        Head(HeadPen(page, PageClock(c)), k, OnlineMode::Trade, "");
        if (view.haveCard)
            MonCard(Enter(page, c, 0.05f, -140.f, 0.f), k, LeftX, 198.f, LeftW, view.card, TR("online.tpick.choice", "YOUR CHOICE", "07 tpick: tab on the highlighted Pok\xC3\xA9mon's card, capitals. Max 20"), false, "");
        else Flower(Enter(page, c, 0.05f, 0.f, 0.f), k, "spray", LeftX + 100.f, 390.f);

        const Pen panel = Enter(page, c, 0.f, 140.f, 0.f);
        float pillLeft;
        BigPanel(panel, k, true, view.partner, pillLeft);
        const bool window = !view.choices.empty();
        // L / R turn the boxes, as in the game.
        if (window)
        {
            // Under the question they take no taps.
            for (int i = 0; i < 2; i++)
            {
                const float x = d.x + 556.f * (float)i;
                panel.H3("chip_46", x, 95.f, 48.f, 23.f, 23.f);
                panel.Face(i == 0 ? Button::L : Button::R, x + 8.f, 102.f);
            }
        }
        else { Shoulder(panel, Button::L, d.x); Shoulder(panel, Button::R, d.x + 556.f); }
        Tab(panel, k, d.x + 64.f, 230.f, TR("online.tpick.party", "Party", "07 tpick: tab. Max 12"), !inBox);
        Tab(panel, k, d.x + 310.f, 230.f, view.boxName, inBox);

        if (inBox) BoxPlaces(Enter(page, c, 0.08f, 140.f, 0.f), k, view, d, c);
        else PartyPlaces(page, k, view, d, c);
        if (!view.partnerStatus.empty())
        {
            const Pen line = Enter(page, c, 0.2f, 140.f, 0.f);
            const std::string partner = PartnerOf(view.partner);
            Entry(line, k, d.x, 688.f, d.W(), 92.f, 0.f);
            Badge(line, k, "o_av_kai", partner, d.x + 46.f, 703.f, 62.f);
            Block(line, view.partnerStatus, d.x + 128.f, 734.f, O2(28.f), White, k.ink, d.W() - 190.f, 20.f);
        }
        if (!window)
        {
            PutHints(Enter(page, c, 0.3f, 0.f, 60.f), { { Button::A, TR("online.tpick.offer", "Offer this Pok\xC3\xA9mon", "07 tpick: A prompt. Max 22") },
                                                       { Button::Y, TR("online.tpick.summary", "Summary", "07 tpick: Y prompt. Max 14") },
                                                       { Button::B, TR("online.cancel", "Cancel", "Wait card prompt (B). Max 12") } }, d.x, FootY, true);
            return;
        }
        // The game's question; over its menu the Pokemon it is about.
        const std::string ask = !view.ask.empty() ? view.ask : view.haveCard ? MonOf(view.card.mon).name : std::string();
        Question(page, k, { { ask, O3(34.f), White } }, view.choices, view.choice, d, c);
    }

    // --- Both offers ---

    static void Offers(const Pen &page, const Tone &k, const TradeOfferView &view, const LinkClock &c)
    {
        const std::string partner = PartnerOf(view.partner);
        MonCard(Enter(page, c, 0.05f, -140.f, 0.f), k, 48.f, 178.f, 830.f, view.mine, TR("online.offer.you", "YOU OFFER", "08 offer: tab on this player's card, capitals. Max 20"), false, "");
        MonCard(Enter(page, c, 0.05f, 140.f, 0.f), k, 1042.f, 178.f, 830.f, view.theirs,
                Filled(TR("online.offer.they", "{name} offers", "08 offer: tab on the partner's card (shown in capitals); {name} the partner. Max 20"), { { "name", partner } }), true,
                view.partnerReady ? Filled(TR("online.offer.ready", "{name} is ready", "08 offer: chip on the partner's card. Max 20"), { { "name", partner } }) : std::string());
        const float in = Ease(false, c.shown, 0.2f, 0.3f);
        const Pen disc = page.Scaled(c.reduced ? 1.f : 1.4f - 0.4f * in, 960.f, 530.f).Faded(in);
        disc.Slice(O(k, "disc").c_str(), 898.f, 470.f);
        disc.Slice(O(k, "swap").c_str(), 924.f, k.honey ? 488.f : 496.f);
    }

    void DrawOfferStyled(UI::Canvas &canvas, const TradeOfferView &view, bool honey, const LinkClock &c)
    {
        if (!UI::Slices::On(canvas)) return;
        const Tone &k = honey ? HoneyTone : EdgeTone;
        const Pen page = Page(canvas, k, 97);
        Head(HeadPen(page, PageClock(c)), k, OnlineMode::Trade, With(view.partner));
        Offers(page, k, view, c);

        // The game's four answers in its order; each is a button of its own.
        const int n = (int)view.choices.size();
        const auto width = [](int i) { return i == 0 ? 330.f : 360.f; };
        float x = 972.f;
        for (int i = 0; i < n; i++) x -= (width(i) + 24.f) / 2.f;
        const float size = Common(view.choices, O2(28.f, true), [&](size_t i) { return width((int)i) - 124.f; }, 20.f);
        static const Button faces[4] = { Button::A, Button::X, Button::Y, Button::B };
        const Pen low = Enter(page, c, 0.2f, 0.f, 60.f);
        for (int i = 0; i < n; i++)
        {
            const float w = width(i), sel = Lit(c, i, view.choice), right = k.honey ? 44.f : 30.f;
            const bool last = i == n - 1 && n > 1, gold = sel >= 0.5f;
            const Button face = faces[last ? 3 : std::min(i, 2)];
            if (sel < 1.f) low.H3(O(k, last ? "answer_off" : "answer").c_str(), x, 944.f, w, 30.f, right);
            if (sel > 0.f) { low.H3(O(k, "answer_sel").c_str(), x, 944.f, w, 30.f, right, sel); Bloom(low, k, 60, x + (k.honey ? 8.f : 4.f), 983.f, sel); }
            low.Fill(x + 41.f, 962.f, 42.f, 42.f, 21.f, k.ink);
            low.At(x + 44.f, 965.f).Scaled(36.f / 32.f, 0.f, 0.f).Face(face, 0.f, 0.f);
            Block(low, view.choices[i], x + 94.f, 983.f, Bare(O2(size, true), gold), gold ? Dark : White, k.ink, w - 122.f, 20.f);
            UI::Theme::AddPromptHit(PageSpot(x, 944.f, w, 78.f), face);
            x += w + 24.f;
        }
    }

    // --- The yes is out ---

    void DrawTradeConfirmStyled(UI::Canvas &canvas, const TradeConfirmView &view, const TradeOfferView *behind, bool honey, const LinkClock &c)
    {
        if (!UI::Slices::On(canvas)) return;
        const Tone &k = honey ? HoneyTone : EdgeTone;
        const Pen page = Page(canvas, k, 99);
        const std::string partner = PartnerOf(view.partner);
        Head(page, k, OnlineMode::Trade, With(view.partner));
        LinkClock still;
        still.shown = still.window = 99.f;
        if (behind != nullptr) Offers(page.Faded(0.35f), k, *behind, still);
        Shade(page, 1.f);

        OnlineSteps steps;
        steps.title = Filled(TR("online.tconfirm.title", "Trade {mine} for {theirs}?", "09 tconfirm: card title; {mine} and {theirs} Pok\xC3\xA9mon names. Max 40"), { { "mine", view.mine }, { "theirs", view.theirs } });
        if (!view.evolvesTo.empty())
            steps.sub = Filled(TR("online.tconfirm.evolve", "{name}\xE2\x80\x99s {theirs} will evolve into {evo} when it arrives.",
                                  "09 tconfirm: card line; {name} partner, {theirs} their Pok\xC3\xA9mon, {evo} what it becomes. Max 64"),
                               { { "name", partner }, { "theirs", view.theirs }, { "evo", view.evolvesTo } });
        const std::string texts[3] = { TR("online.tconfirm.yes", "You said yes", "09 tconfirm: step 1 (done). Max 32"),
                                       Filled(TR("online.tconfirm.partner", "{name} is confirming", "09 tconfirm: step 2 (now). Max 32"), { { "name", partner } }),
                                       TR("online.tconfirm.starts", "The trade starts", "09 tconfirm: step 3 (next). Max 32") };
        for (int i = 0; i < 3; i++)
        {
            const int s = HandshakeStep(view.phase, i);
            steps.steps.push_back({ s == 2 ? OnlineStep::Done : s == 1 ? OnlineStep::Busy : OnlineStep::Todo, texts[i] });
        }
        const float h = StepsHeight(steps), y = 500.f - h / 2.f;
        const Pen card = CardPen(page, PageClock(c));
        Steps(card, k, steps, y, (float)view.percent / 100.f);
        PutHints(card, { { Button::B, TR("online.tconfirm.cancel", "Cancel the trade", "09 tconfirm: B prompt under the card. Max 24") } }, 960.f, y + h + 26.f);
    }

    // --- Over the game's own pictures: on its way, and what it becomes ---

    static void Side(const Pen &pen, const Tone &k, const OnlineMon &m, const std::string &label, bool right)
    {
        const float x = right ? 360.f + 1200.f - 158.f : 422.f, tx = right ? x - 20.f : x + 116.f;
        const DZ::Align align = right ? DZ::Align::Right : DZ::Align::Left;
        const Mon mon = MonOf(m);
        if (m.egg) pen.At(x + 12.f, 919.f).Scaled(k.honey ? 90.f / 200.f : 90.f / 210.f, 0.f, 0.f).Slice(k.honey ? "hc_p_egg_200" : "p_egg_210", 0.f, 0.f);
        else Portrait(pen, k, mon, x, 916.f, 96.f);
        Mid(pen, label, tx, 944.f, Font{ 19.f, 1000, false, 2.2f, 2.f, 1.f }, k.label, k.ink, 350.f, 13.f, align);
        Mid(pen, mon.name, tx, 984.f, O3(34.f), White, k.ink, 350.f, 18.f, align);
    }

    void DrawTradeSendStyled(UI::Canvas &canvas, const TradeSendView &view, bool honey, const LinkClock &c)
    {
        if (!UI::Slices::On(canvas)) return;
        const Tone &k = honey ? HoneyTone : EdgeTone;
        DZ::Begin(canvas);
        if (c.still) UI::StyleD::Page(canvas, (u16)(honey ? 102 : 101));
        const Pen page = P::PagePen(canvas);
        Head(HeadPen(Pen(canvas).At(DZ::PictureLeft(), 0.f), PageClock(c)), k, OnlineMode::Trade, With(view.partner));
        const Pen pen = Enter(page, c, 0.1f, 0.f, 60.f);
        pen.Slice(O(k, "send").c_str(), 360.f, 896.f);
        Side(pen, k, view.mine, UI::Theme::Upper(Filled(TR("online.tsend.sending", "Sending to {name}", "10 tsend: small label (shown in capitals); {name} the partner. Max 24"),
                                                       { { "name", PartnerOf(view.partner) } })), false);
        Side(pen, k, view.theirs, UI::Theme::Upper(TR("online.tsend.coming", "COMING TO YOU", "10 tsend: small label, capitals. Max 20")), true);
        pen.At(928.f, 932.f).Scaled(64.f / 60.f, 0.f, 0.f).Slice("pz_icon_trade", 0.f, 0.f);
        Bloom(pen, k, 60, 366.f, 964.f, 1.f);
        Bloom(pen, k, 60, 1554.f, 964.f, 1.f);
    }

    void DrawTradeEvolutionStyled(UI::Canvas &canvas, const TradeSendView &view, bool honey, const LinkClock &c)
    {
        if (!UI::Slices::On(canvas)) return;
        const Tone &k = honey ? HoneyTone : EdgeTone;
        DZ::Begin(canvas);
        if (c.still) UI::StyleD::Page(canvas, (u16)(honey ? 104 : 103));
        const Pen page = P::PagePen(canvas);
        const Mon mon = MonOf(view.theirs);
        const std::string partner = PartnerOf(view.partner);
        Head(HeadPen(Pen(canvas).At(DZ::PictureLeft(), 0.f), PageClock(c)), k, OnlineMode::Trade,
             Filled(TR("online.tevo.arrived", "{mon} arrived from {name}", "11 tevo: beside the header tab; {mon} the Pok\xC3\xA9mon, {name} the partner. Max 36"), { { "mon", mon.name }, { "name", partner } }), 700.f);
        constexpr float X = 48.f, Y = 842.f, W = 1824.f;
        const Pen pen = Enter(page, c, 0.1f, 0.f, 60.f);
        const bool known = !view.evolvesTo.empty();
        pen.Slice(O(k, "card_evo").c_str(), X, Y);
        Flower(pen, k, "line_low", X + W - 330.f, Y + 24.f);
        Flower(pen, k, "corner", X + W - 88.f, Y - 62.f);
        Portrait(pen, k, mon, X + 40.f, Y + 30.f, 130.f);
        Mid(pen, Filled(TR("online.tevo.title", "What? {mon} is evolving!", "11 tevo: plate title; {mon} the Pok\xC3\xA9mon. Max 40"), { { "mon", mon.name } }), X + 206.f, Y + (known ? 78.f : 95.f), O3(44.f), White, k.ink, 1500.f, 28.f);
        if (known)
            Mid(pen, Filled(TR("online.tevo.sub", "Traded from {name} \xC2\xB7 it evolves into {evo}", "11 tevo: plate line; {name} the partner, {evo} the evolution. Max 52"),
                            { { "name", partner }, { "evo", view.evolvesTo } }), X + 208.f, Y + 134.f, O2(25.f), PaleText, k.ink, 1500.f, 16.f);
    }
}
}
