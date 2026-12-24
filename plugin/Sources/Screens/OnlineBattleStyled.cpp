#include "Screens/OnlineBattleStyled.hpp"

#include "Screens/OnlinePageParts.hpp"

namespace OneScreen
{
namespace Screens
{
    using namespace OnlinePage;
    using OnlineParts::Hints;

    static std::string RankOf(const std::string &rank)
    {
        return rank.empty() ? std::string() : Filled(TR("online.rank", "Rank {rank}", "Festival Plaza rank of a guest. Max 10"), { { "rank", rank } });
    }
    static std::string LevelText(int level) { return Filled(TR("mon.level", "Lv. {level}", "Level on plates and cards; {level} a number. Max 8"), { { "level", std::to_string(level) } }); }
    static std::string ChooseWord(void) { return TR("online.choose", "Choose", "Online screens: A prompt. Max 14"); }

    // A player: badge, name, a small line, a status at the right.
    static void Player(const Pen &pen, const Tone &k, float y, const char *badge, const std::string &name, const std::string &letter, const std::string &line, const std::string &status)
    {
        const float x = LeftX + 41.f, tx = x + 126.f, right = LeftX + LeftW - 50.f, low = y + 104.f;
        const bool one = line.empty() && status.empty();
        pen.Slice(O(k, "player").c_str(), LeftX, y);
        Badge(pen, k, badge, letter, x, y + 19.f - (k.honey ? 2.f : 0.f), 100.f);
        Mid(pen, name, tx, one ? y + 69.f : y + 45.f, O3(38.f), White, k.ink, right - tx, 22.f);
        const float w = status.empty() ? 0.f : PillWidth(status, 36.f, line.empty() ? right - tx - 40.f : 330.f);
        if (!line.empty()) Mid(pen, line, tx + 2.f, low, O2(22.f), PaleText, k.ink, right - tx - (w > 0.f ? w + 18.f : 0.f), 13.f);
        if (!status.empty()) PutPill(pen, status, line.empty() ? tx + 4.f : right, low - 18.f, 36.f, Busy, Night, line.empty() ? right - tx - 40.f : 330.f, !line.empty());
    }

    static void Balls(const Pen &pen, float x, float y, int n)
    {
        for (int i = 0; i < n; i++) pen.At(x + 44.f * (float)i, y).Scaled(36.f / 38.f, 0.f, 0.f).Slice("t_ball_38", 0.f, 0.f);
    }

    // --- The rules ---

    static void RuleRow(const Pen &pen, const Tone &k, const RegulationView &v, int i, float x, float y, float sel)
    {
        const bool gold = sel >= 0.5f;
        Entry(pen, k, x, y, 470.f, 106.f, sel);
        Mid(pen, UI::Theme::Upper(v.rowTop[i]), x + 50.f, y + 32.f, Bare(Spaced(19.f), gold), gold ? GoldInk : k.label, k.ink, 370.f, 13.f);
        Block(pen, v.rowMain[i], x + 50.f, y + 68.f, Bare(O3(34.f), gold), gold ? Dark : White, k.ink, 370.f, 22.f);
    }

    static void Table(const Pen &pen, const Tone &k, const RegulationView &v, float x, float w)
    {
        Mid(pen, UI::Theme::Upper(v.type), x, 206.f, Spaced(20.f), Gold, k.ink, w, 14.f);
        Block(pen, v.rule, x, 247.f, O3(40.f), White, k.ink, w, 28.f);
        std::vector<std::string> heads, values;
        for (int i = 0; i < 5; i++)
        {
            if (v.heads[i].empty()) continue;
            std::string h = v.heads[i];
            while (!h.empty() && (h.back() == ':' || h.back() == ' ')) h.pop_back();
            heads.push_back(h);
            values.push_back(v.contents[i]);
        }
        const float key = k.honey ? 216.f : 230.f, room = w - key - 40.f;
        const float hs = Common(heads, O2(20.f), [&](size_t) { return key - 34.f; }, 16.f), vs = Common(values, O2(24.f), [&](size_t) { return room; }, 18.f);
        for (size_t i = 0; i < heads.size(); i++)
        {
            const float y = 290.f + 64.f * (float)i;
            pen.Slice(O(k, "row").c_str(), x, y);
            Block(pen, heads[i], x + 20.f, y + 27.f, O2(hs), k.label, k.ink, key - 34.f, 16.f);
            Block(pen, values[i], x + key + 20.f, y + 27.f, O2(vs), White, k.ink, room, 18.f);
        }
        const float top = 302.f + 64.f * (float)heads.size();
        Put(pen, Wrap(Thin(23.f), v.description, w, 3, 1.3f, 14.f, 692.f - top), x, top, White, k.ink);
    }

    // Each of the party with its level under these rules.
    static void PartyRow(const Pen &pen, const Tone &k, const OnlineRulesView &view, const Dock &d)
    {
        Label(pen, k, TR("online.rules.team", "YOUR TEAM UNDER THESE RULES", "04 rules: section label over the party row, capitals. Max 32"), d.x, 716.f, d.W());
        const LinkLevelRule rule = ParseLevelRule(view.v.contents[1]);
        const float w = (d.W() - 80.f) / 6.f;
        for (int i = 0; i < view.teamCount && i < 6; i++)
        {
            const OnlineMon &m = view.team[i];
            const float x = d.x + (w + 16.f) * (float)i, y = 742.f, cx = x + w / 2.f, mid = y + 124.f;
            pen.Fill(x, y, w, 150.f, 20.f, k.honey ? Rgb(4, 40, 60, 0x80) : Rgb(8, 24, 70, 0x6B));
            pen.Ring(x, y, w, 150.f, 20.f, 2.f, Rgb(0xFF, 0xFF, 0xFF, 0x1A));
            if (m.egg)
            {
                pen.Slice("p_egg_62", cx - 31.f, y + 21.f);
                Mid(pen, TR("mon.egg", "Egg", "Name shown for an Egg. Max 10"), cx, mid, O2(20.f), White, k.ink, w - 14.f, 13.f, DZ::Align::Center);
                continue;
            }
            Mon mon;
            mon.icon = m.icon; mon.ready = m.iconReady; mon.type = m.type;
            Portrait(pen, k, mon, cx - 42.f, y + 10.f, 84.f);
            pen.At(x + w - 36.f, y + 6.f).Scaled(0.75f, 0.f, 0.f).SliceD("tick_done_40", 0.f, 0.f);
            const int to = LinkBattleLevel(m.level, rule);
            const std::string from = LevelText(m.level), after = std::to_string(to);
            if (to == m.level) { Mid(pen, from, cx, mid, O2(20.f), White, k.ink, w - 14.f, 13.f, DZ::Align::Center); continue; }
            Font f = O2(20.f);
            const auto width = [&] { return P::TextWidth(from, f) + 34.f + P::TextWidth(after, f); };
            while (width() > w - 14.f && f.size > 13.f) f.size -= 1.f;
            const float at = cx - width() / 2.f, ax = at + P::TextWidth(from, f) + 8.f;
            Mid(pen, from, at, mid, f, White, k.ink);
            pen.Line(ax, mid, ax + 14.f, mid, 3.f, k.label);
            const float tip[6] = { ax + 18.f, mid, ax + 10.f, mid - 6.f, ax + 10.f, mid + 6.f };
            pen.Path(tip, 3, k.label);
            Mid(pen, after, ax + 26.f, mid, f, Gold, k.ink);
        }
    }

    void DrawRulesStyled(UI::Canvas &canvas, const OnlineRulesView &view, bool info, bool honey, const LinkClock &c)
    {
        if (!UI::Slices::On(canvas)) return;
        const Tone &k = honey ? HoneyTone : EdgeTone;
        const Pen page = Page(canvas, k, 87);
        const RegulationView &v = view.v;
        const std::string partner = PartnerOf(view.partner);
        const Dock d = DockOf(k);
        Head(HeadPen(page, PageClock(c)), k, OnlineMode::Battle, "");

        // The partner, this player's answer to "Who decides the rules?" (the picker is only up for the one who does), what
        // that means for the partner.
        const Pen left = Enter(page, c, 0.05f, -140.f, 0.f);
        Player(left, k, 158.f, "o_av_kai", partner, partner, RankOf(view.partnerRank), TR("online.rules.waiting", "Waiting for your rules", "04 rules: status chip on the partner's plate. Max 24"));
        Label(left, k, TR("online.rules.who", "WHO DECIDES THE RULES?", "04 rules: section label, capitals. Max 28"), LeftX + 4.f, 337.f, LeftW - 8.f);
        Entry(left, k, LeftX, 364.f, LeftW, 88.f, 0.f);
        Block(left, TR("online.rules.myself", "Decide myself", "04 rules: the answer this player gave. Max 24"), LeftX + 46.f, 408.f, O2(30.f), White, k.ink, LeftW - 130.f, 22.f);
        left.SliceD("tick_done_40", LeftX + LeftW - 70.f, 388.f);
        const Pen other = left.Faded(0.7f);
        Entry(other, k, LeftX, 468.f, LeftW, 88.f, 0.f, true);
        Block(other, Filled(TR("online.rules.let", "Let {name} decide", "04 rules: the other answer; {name} the partner. Max 24"), { { "name", partner } }), LeftX + 46.f, 512.f, O2(30.f), White, k.ink, LeftW - 130.f, 22.f);
        {
            const Flow note = Wrap(Flat(21.f), Filled(TR("online.rules.note", "{name} sees your rules first and can still say no.",
                                                         "04 rules: note under the left column; {name} the partner. Max 52"), { { "name", partner } }), LeftW - 40.f, 2, 1.25f, 15.f);
            float w = 0.f;
            for (const std::string &l : note.lines) w = std::max(w, P::TextWidth(l, note.font));
            const float r = honey ? 20.f : 10.f;
            left.Fill(LeftX, 598.f, w + 36.f, note.Height() + 26.f, r, Rgb(8, 16, 44, 0xA8));
            left.Ring(LeftX, 598.f, w + 36.f, note.Height() + 26.f, r, 2.f, Rgb(0xFF, 0xFF, 0xFF, 0x24));
            Put(left, note, LeftX + 18.f, 611.f, PillText, k.ink);
        }
        Flower(Enter(page, c, 0.25f, 0.f, 0.f), k, "spray", LeftX + 100.f, 716.f);

        // Single or Double was picked in the Plaza and can't change here: the tabs only show it.
        const Pen panel = Enter(page, c, 0.f, 140.f, 0.f);
        float pillLeft;
        BigPanel(panel, k, false, view.partner, pillLeft);
        const bool isDouble = v.type.find("Double") != std::string::npos, isSingle = v.type.find("Single") != std::string::npos;
        if (isDouble || isSingle)
        {
            Tab(panel, k, d.x, 230.f, TR("online.rules.single", "Single", "04 rules: format tab (L/R). Max 10"), !isDouble);
            Tab(panel, k, d.x + 246.f, 230.f, TR("online.rules.double", "Double", "04 rules: format tab (L/R). Max 10"), isDouble);
        }
        else Tab(panel, k, d.x, 476.f, v.type, true);       // another language: the game's own word
        const int rows = std::max(0, std::min(v.rows, 6)), shown = std::min(rows, 4), first = std::max(0, std::min(v.cursor - 3, rows - 4));
        for (int gold = 0; gold < 2; gold++)
            for (int i = 0; i < shown; i++)
            {
                const float sel = Lit(c, first + i, v.cursor);
                if ((sel > 0.f) == (gold == 1)) RuleRow(Enter(page, c, 0.06f + 0.03f * (float)i, 140.f, 0.f), k, v, first + i, d.x, 188.f + 122.f * (float)i, sel);
            }
        Table(Enter(page, c, 0.12f, 140.f, 0.f), k, v, d.x + 506.f, d.W() - 506.f);
        PartyRow(Enter(page, c, 0.16f, 140.f, 0.f), k, view, d);
        if (view.choices.empty())
        {
            Hints hints = { { Button::A, ChooseWord() }, { Button::B, BackWord() } };
            if (info) hints.push_back({ Button::Y, TR("online.rules.info", "Info", "04 rules: Y chip, the format's details. Max 10") });
            PutHints(Enter(page, c, 0.3f, 0.f, 60.f), hints, d.x, FootY, true);
            return;
        }
        // B's question in the game's words, or Confirm / Info / Back under the rules' name.
        if (!view.ask.empty()) Question(page, k, { { view.ask, O3(34.f), White } }, view.choices, view.choice, d, c);
        else Question(page, k, { { v.rule, O3(34.f), White }, { v.type, O2(25.f), PaleText } }, view.choices, view.choice, d, c);
    }

    // --- The team ---

    // The rules' card. Where it ends.
    static float RulesCard(const Pen &pen, const Tone &k, const OnlineTeamView &view, const std::string &partner)
    {
        const std::string title = view.ruleType.empty() && view.ruleName.empty()
                                ? Filled(TR("online.team.their_rules", "Set by {name}", "05 team: rules card title when the partner picked them. Max 24"), { { "name", partner } })
                                : view.ruleType + (view.ruleName.empty() ? "" : " \xC2\xB7 " + view.ruleName);
        struct At { float x, y; };
        std::vector<At> at;
        std::vector<std::string> chips;
        float x = LeftX + 40.f, y = 312.f;
        for (const std::string &s : view.ruleChips)
        {
            if (s.empty()) continue;
            const float w = PillWidth(s, 36.f, 520.f);
            if (x > LeftX + 40.f && x + w > LeftX + LeftW - 40.f)
            {
                if (y > 312.f) break;       // two rows and no more
                x = LeftX + 40.f;
                y += 48.f;
            }
            at.push_back({ x, y });
            chips.push_back(s);
            x += w + 14.f;
        }
        const int rows = chips.empty() ? 0 : y > 312.f ? 2 : 1;
        static const float tall[3] = { 168.f, 224.f, 272.f };
        pen.Slice(O(k, rows == 0 ? "rulebox_0" : rows == 1 ? "rulebox_1" : "rulebox_2").c_str(), LeftX, 158.f);
        Label(pen, k, TR("online.team.rules", "THE RULES", "05 team: label on the rules card, capitals. Max 20"), LeftX + 40.f, 199.f, LeftW - 80.f);
        Block(pen, title, LeftX + 40.f, 254.f, O3(38.f), White, k.ink, LeftW - 80.f, 28.f);
        for (size_t i = 0; i < chips.size(); i++) PutPill(pen, chips[i], at[i].x, at[i].y, 36.f, Pill, White, 520.f);
        return 158.f + tall[rows];
    }

    void DrawTeamStyled(UI::Canvas &canvas, const OnlineTeamView &view, bool honey, const LinkClock &c)
    {
        if (!UI::Slices::On(canvas)) return;
        const Tone &k = honey ? HoneyTone : EdgeTone;
        const Pen page = Page(canvas, k, 89);
        const std::string partner = PartnerOf(view.partner);
        const Dock d = DockOf(k);
        const bool menu = !view.v.menuMessage.empty(), ask = !menu && !view.ask1.empty(), ready = view.v.confirmReady;
        int chosen = 0;
        for (const PickTileView &t : view.v.tiles) chosen += t.shown && !t.label.empty();
        Head(HeadPen(page, PageClock(c)), k, OnlineMode::Battle, "");

        const float y = RulesCard(Enter(page, c, 0.05f, -140.f, 0.f), k, view, partner) + 24.f;
        // Whether the partner has chosen isn't read: no status on their plate.
        Player(Enter(page, c, 0.09f, -140.f, 0.f), k, y, "o_av_kai", partner, partner, RankOf(view.partnerRank), "");
        const std::string you = TR("online.you", "You", "Online screens: this player's plate. Max 10");
        Player(Enter(page, c, 0.12f, -140.f, 0.f), k, y + 158.f, "o_av_me", you, you,
               Filled(TR("online.team.chosen_of", "{count} of {total} chosen", "05 team: under 'You', like '3 of 6 chosen'. Max 24"), { { "count", std::to_string(chosen) }, { "total", std::to_string(view.v.count) } }),
               TR("online.team.choosing", "Choosing", "05 team: status chip on this player's plate. Max 14"));
        const Pen flower = Enter(page, c, 0.25f, 0.f, 0.f);
        if (y + 320.f < 760.f) Flower(flower, k, "spray", LeftX + 100.f, y + 324.f);
        else Flower(flower, k, "spray_small", LeftX + 188.f, y + 316.f);

        const Pen panel = Enter(page, c, 0.f, 140.f, 0.f);
        float pillLeft;
        BigPanel(panel, k, true, view.partner, pillLeft, 12.f);
        Label(panel, k, TR("online.team.pick", "CHOOSE WHO TAKES PART \xC2\xB7 IN ORDER", "05 team: label over the plates, capitals. Max 40"), d.x, 118.f, pillLeft - d.x - 24.f);
        // The game's tiles: 0-2 its left column, 3-5 its right, so the D-pad moves as it looks.
        const float w = (d.W() - 28.f) / 2.f;
        for (int lit = 0; lit < 2; lit++)
            for (int i = 0; i < 6; i++)
            {
                const PickTileView &t = view.v.tiles[i];
                const float on = Lit(c, i, view.v.cursor);
                if (!t.shown || (on > 0.f) != (lit == 1)) continue;
                const OnlineMon &m = view.mons[i];
                Mon mon;
                mon.name = m.name.empty() ? t.name : m.name;
                mon.level = m.level > 0 ? std::to_string(m.level) : t.level;
                mon.icon = m.icon; mon.ready = m.iconReady; mon.type = m.name.empty() ? 0 : m.type;
                mon.gender = m.gender; mon.shiny = m.shiny; mon.egg = m.egg;
                const Pen at = Enter(page, c, 0.08f + 0.03f * (float)i, 140.f, 0.f).At(d.x + (float)(i / 3) * (w + 28.f), 152.f + 178.f * (float)(i % 3));
                MonPlate(at, k, mon, w, on, t.label.empty());
                if (!t.label.empty()) PutPill(at, t.label, w - 44.f, -12.f, 38.f, Gold, Night, 168.f, true);
            }

        // The count, and Confirm: gold once the game takes it.
        const Pen foot = Enter(page, c, 0.24f, 0.f, 60.f);
        {
            const std::string words = TR("online.team.chosen", "{count} chosen", "05 team: the count under the plates; {count} the number chosen (gold). Max 20");
            const size_t at = words.find("{count}");
            const std::string before = at == std::string::npos ? std::string() : words.substr(0, at), after = at == std::string::npos ? " " + words : words.substr(at + 7);
            const float room = d.W() - 430.f, x = d.x;
            Font f = O2(28.f), big = O2(40.f);
            const std::string n = std::to_string(chosen);
            const auto width = [&] { return P::TextWidth(before, f) + P::TextWidth(n, big) + P::TextWidth(after, f); };
            while (width() > room && f.size > 14.f) { f.size -= 1.f; big.size -= 1.4f; }
            Mid(foot, before, x, 800.f, f, White, k.ink);
            Mid(foot, n, x + P::TextWidth(before, f), 798.f, big, Gold, k.ink);
            Mid(foot, after, x + P::TextWidth(before, f) + P::TextWidth(n, big), 800.f, f, White, k.ink);
            if (!view.allowed.empty())
                Mid(foot, Filled(TR("online.team.allowed", "{count} allowed", "05 team: after the count, like '3 to 6 allowed'. Max 24"), { { "count", view.allowed } }), x, 846.f, O2(22.f), k.label, k.ink, room, 14.f);
        }
        const float okx = d.right - 400.f, on = Lit(c, 6, view.v.cursor);
        const std::string own = Own(k, ready ? "entry_gold" : "entry_off");
        foot.H3(own.c_str(), okx, 750.f, 400.f, 50.f, 60.f);
        if (on > 0.f) { foot.H3((own + "_sel").c_str(), okx, 750.f, 400.f, 50.f, 60.f, on); Bloom(foot, k, 60, okx + 6.f, 798.f, on); }
        Mid(foot, TR("online.team.confirm", "Confirm", "05 team: the confirm plate. Max 12"), okx + 200.f, 798.f, Bare(O2(40.f, true), ready), ready ? Dark : White, k.ink, 290.f, 20.f, DZ::Align::Center);

        if (!menu && !ask)
        {
            // The game ends the pick itself when the time runs out.
            const Pen low = Enter(page, c, 0.3f, 0.f, 60.f);
            if (!view.timeLeft.empty())
                PutPill(low, Filled(TR("online.team.time", "Time left {time}", "05 team: the pick's countdown, {time} like 01:27. Max 20"), { { "time", view.timeLeft } }), d.x + 3.f, 878.f, 42.f, Gold, Night, d.W() - 430.f, false, 23.f);
            if (ready) UI::Theme::AddPromptHit(PageSpot(okx, 750.f, 400.f, 96.f), Button::Start);
            PutHints(low, { { Button::A, ChooseWord() }, { Button::B, BackWord() }, { Button::Start, TR("online.team.start", "Confirm", "05 team: START prompt. Max 14") } }, d.x, FootY, true);
            return;
        }
        if (menu)
        {
            const std::string item = view.v.menuItem.empty() ? std::string()
                                   : Filled(TR("online.team.holding", "Holding {item}", "05 team: tile menu, held item line. Max 30"), { { "item", view.v.menuItem } });
            Question(page, k, { { view.v.menuMessage, O3(34.f), White }, { item, O2(25.f), Gold } }, view.v.menu, view.v.menuCursor, d, c);
        }
        else Question(page, k, { { view.ask1, O3(34.f), White }, { view.ask2, O3(30.f), White } }, view.choices, view.choice, d, c);
    }

    // --- Ready: over the game's own VS picture ---

    void DrawReadyStyled(UI::Canvas &canvas, const OnlineReadyView &view, bool honey, const LinkClock &c)
    {
        if (!UI::Slices::On(canvas)) return;
        const Tone &k = honey ? HoneyTone : EdgeTone;
        DZ::Begin(canvas);
        if (c.still) UI::StyleD::Page(canvas, (u16)(honey ? 92 : 91));
        const Pen page = P::PagePen(canvas);
        Head(HeadPen(Pen(canvas).At(DZ::PictureLeft(), 0.f), PageClock(c)), k, OnlineMode::Battle, view.rules);

        constexpr float Y = 742.f, W = 760.f, X2 = 1872.f - W;
        const int balls = std::max(0, std::min(view.count, 6));
        const float name = balls > 0 ? Y + 62.f : Y + 85.f;
        const Pen me = Enter(page, c, 0.05f, -140.f, 0.f), them = Enter(page, c, 0.05f, 140.f, 0.f);
        me.Slice(O(k, "ready_me").c_str(), 48.f, Y);
        Badge(me, k, "o_av_me", view.left, 110.f, Y + 30.f, 110.f);
        Mid(me, view.left, 248.f, name, O3(56.f), White, k.ink, 460.f, 28.f);
        Balls(me, 250.f, Y + 110.f, balls);
        Flower(me, k, "corner", 48.f + W - 150.f, Y - 66.f);
        them.Slice(O(k, "ready_other").c_str(), X2, Y);
        Badge(them, k, "o_av_red", view.right, X2 + W - 172.f, Y + 30.f, 110.f);
        Mid(them, view.right, X2 + W - 200.f, name, O3(56.f), White, k.ink, 460.f, 28.f, DZ::Align::Right);
        Balls(them, X2 + W - 194.f - 44.f * (float)balls, Y + 110.f, balls);
        Flower(them, k, "corner", X2 + 24.f, Y - 66.f);
        {
            const float in = Ease(false, c.shown, 0.2f, 0.3f);
            const Pen vs = page.Scaled(c.reduced ? 1.f : 1.5f - 0.5f * in, 960.f, Y + 85.f).Faded(in);
            vs.Slice(O(k, "vs").c_str(), 876.f, Y + 11.f);
            vs.Text("VS", 960.f, Y + 87.f, Flat(62.f, 1000, true), Dark, k.ink, DZ::Anchor::Mid, DZ::Align::Center);
        }

        // Both ticks: the game's VS picture only comes once both have confirmed.
        std::vector<std::string> texts;
        for (const std::string &who : { view.left, view.right })
            texts.push_back(Filled(TR("online.ready.is_ready", "{name} is ready", "06 ready: chip under the VS plates. Max 24"), { { "name", who } }));
        std::string terms;
        if (view.level > 0) terms = Filled(TR("online.ready.level", "Lv. {level}", "06 ready: the rules' level in the last chip, like 'Lv. 50'. Max 10"), { { "level", std::to_string(view.level) } });
        if (view.count > 0)
            terms += (terms.empty() ? "" : " \xC2\xB7 ") + Filled(TR("online.ready.count", "{count} Pok\xC3\xA9mon each", "06 ready: chip, the team size. Max 20"), { { "count", std::to_string(view.count) } });
        if (!terms.empty()) texts.push_back(terms);
        const Pen low = Enter(page, c, 0.3f, 0.f, 60.f);
        const float room = texts.size() > 2 ? 520.f : 800.f;
        float total = -24.f, x;
        for (size_t i = 0; i < texts.size(); i++) total += PillWidth(texts[i], 46.f, room, 22.f, i < 2) + 24.f;
        x = 960.f - total / 2.f;
        for (size_t i = 0; i < texts.size(); i++) x += PutPill(low, texts[i], x, 962.f, 46.f, Pill, White, room, false, 22.f, i < 2) + 24.f;
    }

    // --- Play again? ---

    static void AgainOption(const Pen &pen, const Tone &k, const std::string &text, const std::string &sub, float x, float y, float sel, bool off)
    {
        const std::string tag = off ? std::string(TR("online.again.cant", "Can\xE2\x80\x99t participate", "15 again-cant: tag on the greyed option. Max 20")) : std::string();
        const float room = 794.f - (off ? PillWidth(tag, 40.f, 260.f) + 40.f : 0.f);
        const bool gold = sel >= 0.5f;
        const Pen at = pen.Faded(off ? 0.75f : 1.f);
        Entry(at, k, x, y, 904.f, 108.f, sel, off);
        Mid(at, text, x + 62.f, y + 38.f, Bare(O2(32.f, true), gold), gold ? Dark : White, k.ink, room, 18.f);
        Block(at, sub, x + 63.f, y + 76.f, Bare(O2(21.f), gold), gold ? GoldInk : PaleText, k.ink, room, 16.f);
        if (off) PutPill(pen, tag, x + 860.f, y + 34.f, 40.f, Night, Gold, 260.f, true);
    }

    void DrawAgainStyled(UI::Canvas &canvas, const OnlineAgainView &view, bool honey, const LinkClock &c)
    {
        if (!UI::Slices::On(canvas)) return;
        const Tone &k = honey ? HoneyTone : EdgeTone;
        const Pen page = Page(canvas, k, 93);
        const std::string partner = PartnerOf(view.partner);
        const PlazaClock own = PageClock(c);
        Head(HeadPen(page, own), k, OnlineMode::Battle, With(view.partner));
        const Pen pen = CardPen(page, own);
        const float x = 460.f, y = 220.f, w = 1000.f;
        Card(pen, k, "o_card_again", x, y, w);
        pen.Fill(x + 48.f, y + 44.f, 96.f, 96.f, honey ? 48.f : 22.f, Rgb(8, 16, 44, 0x99));
        pen.Ring(x + 48.f, y + 44.f, 96.f, 96.f, honey ? 48.f : 22.f, 3.f, Rgb(0xFF, 0xFF, 0xFF, 0x33));
        pen.Slice("o_battle", x + 68.f, y + 64.f);
        Block(pen, view.question.empty() ? std::string(TR("online.again.title", "Would you like to keep playing?", "14 again: card title. Max 36")) : view.question,
              x + 172.f, y + 76.f, O3(40.f), White, k.ink, w - 272.f, 27.f);
        // The score only when every battle of this link had a known winner, always from this player's side.
        std::string sub = Filled(TR("online.again.sub", "Link Battle with {name}", "14 again: under the title; {name} the partner. Max 32"), { { "name", partner } });
        if (view.series.Known())
        {
            const int lead = view.series.Lead();
            const char *text = lead > 0 ? TR("online.again.series_won", "you won {score}", "14 again: after the sub line, when this player is ahead over the link's battles; {score} like 3–1, this player's wins first. Max 16")
                             : lead < 0 ? TR("online.again.series_lost", "you lost {score}", "14 again: after the sub line, when this player is behind over the link's battles; {score} like 2–3, this player's wins first. Max 16")
                                        : TR("online.again.series_tied", "tied {score}", "14 again: after the sub line, when the link's battles are level; {score} like 2–2. Max 16");
            sub += " \xC2\xB7 " + Filled(text, { { "score", view.series.Score() } });
        }
        Mid(pen, sub, x + 174.f, y + 126.f, O2(23.f), PaleText, k.ink, w - 230.f, 15.f);
        const std::string subs[2] = {
            view.rules.empty() ? std::string(TR("online.again.same_sub", "Pick your team again", "14 again: line under 'same rules' when the rules aren't known. Max 40"))
                               : Filled(TR("online.again.same_rules", "{rules} \xC2\xB7 pick your team again", "14 again: line under 'same rules'; {rules} like Single Battle · Normal Rules. Max 60"), { { "rules", view.rules } }),
            TR("online.again.different_sub", "Choose the battle type and rules again", "14 again: line under 'different rules'. Max 44") };
        for (int gold = 0; gold < 2; gold++)
            for (int i = 0; i < 2; i++)
            {
                const bool off = view.cant && i == 0;
                const float sel = off ? 0.f : Lit(c, i, view.cursor);
                if ((sel > 0.f) == (gold == 1)) AgainOption(pen, k, view.options[i], subs[i], x + 48.f, y + 172.f + 126.f * (float)i, sel, off);
            }
        const float low = y + 446.f, r = honey ? 34.f : 12.f;
        pen.Fill(x + 48.f, low, 904.f, 68.f, r, honey ? Rgb(4, 40, 60, 0x80) : Rgb(8, 24, 70, 0x6B));
        pen.Ring(x + 48.f, low, 904.f, 68.f, r, 2.f, Rgb(0xFF, 0xFF, 0xFF, 0x1A));
        pen.SliceD("tick_busy_40", x + 68.f, low + 14.f);
        for (int i = 0; i < 3; i++) pen.Fill(x + 77.4f + 8.f * (float)i, low + 31.4f, 5.2f, 5.2f, 2.6f, Night);
        Mid(pen, view.cant ? std::string(TR("online.again.no_fit", "Your party no longer fits these rules.", "15 again-cant: the row at the bottom of the card. Max 48"))
                           : Filled(TR("online.again.choosing", "{name} is choosing too", "14 again: the row at the bottom; {name} the partner. Max 32"), { { "name", partner } }),
            x + 124.f, low + 34.f, Flat(24.f), White, k.ink, 800.f, 15.f);
        if (view.cancelQuestion.empty())
        {
            PutHints(pen, { { Button::A, ChooseWord() }, { Button::B, TR("online.again.stop", "Stop playing", "14 again: B prompt. Max 16") } }, 960.f, y + 586.f);
            return;
        }

        // "Cancel the battle?", the game's Yes / No.
        Shade(page, WindowIn(c));
        const Pen up = Rising(page, c);
        const float ax = 530.f, ay = 320.f, aw = 860.f;
        Card(up, k, "o_ask_stop", ax, ay, aw);
        const Flow q = Wrap(O3(34.f), view.cancelQuestion, aw - 120.f, 2, 1.2f, 22.f),
                   body = Wrap(O2(25.f), Filled(TR("online.cancel.body", "You and {name} stop playing and go back to the Plaza. Nothing is lost.", "16 cancel: the card's line; {name} the partner. Max 72"), { { "name", partner } }), aw - 120.f, 2, 1.25f, 18.f);
        float at = ay + 116.f - (q.Height() + 8.f + body.Height()) / 2.f;
        for (const Flow *f : { &q, &body })
        {
            for (const std::string &s : f->lines)
            {
                up.Text(s, 960.f, at + f->pitch / 2.f, f->font, f == &q ? White : Rgb(0xFF, 0xE3, 0xDF), k.ink, DZ::Anchor::Mid, DZ::Align::Center);
                at += f->pitch;
            }
            at += 8.f;
        }
        const int n = std::min((int)view.cancelChoices.size(), 2);
        for (int gold = 0; gold < 2; gold++)
            for (int i = 0; i < n; i++)
            {
                const float sel = Weight(false, c.chosen, c.choiceFrom, i, view.cancelCursor);
                if ((sel > 0.f) == (gold == 1)) TreeParts::Answer(up, k, view.cancelChoices[i], 680.f, ay + 212.f + 78.f * (float)i, 560.f, sel);
            }
        PutHints(up, OkBack(), 960.f, ay + 424.f);
    }
}
}
