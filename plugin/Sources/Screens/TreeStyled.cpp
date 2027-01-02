#include "Screens/TreeStyled.hpp"

#include "Screens/TreeParts.hpp"

namespace OneScreen
{
namespace Screens
{
    using namespace TreeParts;

    static constexpr float TurnTime = 0.22f, PopTime = 0.24f;
    static constexpr float PanelX = 612.f, PanelY = 54.f, PanelH = 972.f, FootY = 950.f;

    // --- Words shared with the team select (Screens/TeamSelect.cpp) ---

    static const char *SayChoose(void) { return TR("prompt.choose", "Choose", "Button hint beside A: choose this. Max 10"); }
    static const char *SayBack(void) { return TR("prompt.back", "Back", "Button hint beside B: go back. Max 10"); }
    static const char *SayQr(void) { return TR("team.tsel.qr", "Scan a QR Code", "Team select: the card for a rental team from a QR Code (the game's own words). Max 20"); }
    static const char *SayNoTeam(void) { return TR("team.tsel.none", "No team", "Team select: the card's title for an unset team. Max 20"); }
    static std::string SayQrBody(void) { return UI::Theme::KeyText(TR("team.tsel.qrbody", "Use a Rental Team: press {a} to scan its QR Code.", "Team select: card text on the QR Code card, up to 2 lines; {a} is the button A")); }
    static const char *SayRegister(void) { return TR("team.tsel.register", "Register a team in the PC's Battle Box.", "Team select: card text for an unset team, up to 2 lines"); }
    static const char *SayEmpty(void) { return TR("team.tsel.empty", "This team is empty.", "Team select: card text for a team with no Pok\xC3\xA9mon, up to 2 lines"); }
    static const char *SaySelect(void) { return TR("team.tsel.title", "Please select a Battle Team.", "Team select: the line under the title (the game's own text replaces it when read)."); }
    static const char *SayStart(void) { return TR("prompt.confirm", "Confirm", "Button hint beside A: confirm. Max 10"); }
    static const char *SaySwitch(void) { return TR("prompt.switch", "Switch", "Button hint beside A in battle: switch to this Pok\xC3\xA9mon. Max 10"); }
    static const char *SayRules(void) { return TR("team.rules", "THE RULES", "Choosing who takes part (Battle Tree): label on the rules card, capitals. Max 20"); }
    static const char *SayPick(void) { return TR("team.pick", "CHOOSE WHO TAKES PART \xC2\xB7 IN ORDER", "Choosing who takes part (Battle Tree): label over the plates, capitals. Max 40"); }
    static const char *SayConfirm(void) { return TR("prompt.confirm", "Confirm", "Button hint beside A: confirm. Max 10"); }
    static const char *SayHolding(void) { return TR("team.holding", "Holding {item}", "Choosing who takes part (Battle Tree): tile menu, held item line. Max 30"); }

    // --- What the game's texts say ---

    bool TreeRoyal(const std::string &facility)
    {
        std::string s = facility;
        for (char &c : s) if (c >= 'A' && c <= 'Z') c = (char)(c + 32);
        return s.find("royal") != std::string::npos || s.find("reale") != std::string::npos;
    }

    int PickNeed(const std::string &picked, int other)
    {
        // The game writes full-width digits in some languages (U+FF10 to U+FF19: EF BC 90 to 99).
        int numbers[2] = { 0, 0 }, n = -1;
        bool in = false;
        for (size_t i = 0; i < picked.size(); i++)
        {
            int d = -1;
            if (picked[i] >= '0' && picked[i] <= '9') d = picked[i] - '0';
            else if (i + 2 < picked.size() && (u8)picked[i] == 0xEF && (u8)picked[i + 1] == 0xBC && (u8)picked[i + 2] >= 0x90 && (u8)picked[i + 2] <= 0x99)
            {
                d = (u8)picked[i + 2] - 0x90;
                i += 2;
            }
            if (d >= 0 && !in && ++n > 1) return other;
            if (d >= 0) numbers[n] = numbers[n] * 10 + d;
            in = d >= 0;
        }
        return n == 1 && numbers[1] >= 1 && numbers[1] <= 6 ? numbers[1] : other;
    }

    void PickPlaces::Update(const PickView &v)
    {
        bool same = true;
        for (int i = 0; i < 6; i++) same = same && (!v.tiles[i].shown || v.tiles[i].name == m_names[i]);
        if (!same)
        {
            m_order.clear();
            for (int i = 0; i < 6; i++) m_names[i] = v.tiles[i].name;
        }
        const auto in = [&v](int i) { return v.tiles[i].shown && !v.tiles[i].label.empty(); };
        m_order.erase(std::remove_if(m_order.begin(), m_order.end(), [&](int i) { return !in(i); }), m_order.end());
        std::vector<int> fresh;
        for (int i = 0; i < 6; i++) if (in(i) && std::find(m_order.begin(), m_order.end(), i) == m_order.end()) fresh.push_back(i);
        // By the game's words, not by when each was seen: it may give a free place to the next one, and a word may be missed
        // for a moment. Words not known yet come last, as they were seen or as they stand on the screen.
        m_order.insert(m_order.end(), fresh.begin(), fresh.end());
        const auto place = [&](int i) { size_t k = 0; while (k < 6 && m_words[k] != v.tiles[i].label) k++; return k; };
        std::stable_sort(m_order.begin(), m_order.end(), [&](int a, int b) { return place(a) < place(b); });
        // A new word is learnt once, and only where it can't be another: right after all the places before it.
        const size_t last = m_order.size() - 1;
        for (size_t k = 0; k < m_order.size(); k++)
            if (k < last ? place(m_order[k]) != k : place(m_order[k]) != 6 || !m_words[k].empty()) return;
        if (!m_order.empty()) m_words[last] = v.tiles[m_order[last]].label;
    }

    // --- Pieces ---

    static const char *IconFor(TreeKind kind) { return kind == TreeKind::Royal ? "hc_t_royal_36" : kind == TreeKind::Link ? "hc_t_link_36" : "hc_t_tree_36"; }
    // The title. Where what stands beside it can begin.
    static float Head(const Pen &pen, const Tone &k, const std::string &title, TreeKind kind)
    {
        if (k.honey || kind != TreeKind::Link) Title(pen, k, title, IconFor(kind));
        else
        {
            pen.SliceD("header_red_520x72", 48.f, 48.f);
            Flower(pen, k, "title", 504.f, 32.f);
            Mid(pen, title, 94.f, 84.f, O2(34.f), White, k.ink, 430.f, 24.f);
        }
        if (!k.honey) return 618.f;
        return 48.f + 86.f + P::TextWidth(title, P::Fit(Flat(28.f), title, 400.f, 20.f)) + 78.f;
    }

    static Pen Side(const Pen &pen, float dx) { return pen.At(dx, 0.f); }
    static float EdgeSide(const Tone &k) { return k.honey ? 0.f : DZ::Side(); }

    // The panel at the right: Alola Edge's runs to the picture's edge, and the flowers with it.
    static void RightPanel(const Pen &pen, const Tone &k)
    {
        SidePanel(pen, k, "t_panel", PanelX, PanelY, 1308.f);
        Flower(pen, k, "line_left", PanelX, PanelY + PanelH - 440.f);
        Flower(Side(pen, EdgeSide(k)), k, "cluster", (k.honey ? 1872.f : 1920.f) - 380.f, PanelY + PanelH - 280.f);
    }

    static void Hints(const Pen &pen, float x, float y, bool back)
    {
        x += pen.Chip(x, y, Button::A, SayChoose()) + 14.f;
        if (back) pen.Chip(x, y, Button::B, SayBack());
    }

    static void Balls(const Pen &pen, const char *ball, float x, float y, int n, float step)
    {
        for (int i = 0; i < n; i++) pen.Slice(ball, x + step * (float)i, y);
    }

    // --- The formats ---

    struct FormatsPlace { float x, w, cardX, cardW; };      // rows' left; the panel's room; the card
    static FormatsPlace PlaceOf(bool honey) { return honey ? FormatsPlace{ 652.f, 1180.f, 1228.f, 604.f } : FormatsPlace{ 660.f, 1212.f, 1236.f, 636.f }; }
    static constexpr float RowW = 540.f, RowTop = 148.f, RowStep = 114.f, CardY = 140.f, CardH = 780.f;

    static void FormatRow(const Pen &pen, const Tone &k, const TreeFormatsView &v, int i, float size, float sel)
    {
        const int balls = v.kind == TreeKind::Royal ? 0 : TeamNeed(v.title + " " + v.v.rowMain[i]);
        const bool gold = sel >= 0.5f;
        if (sel < 1.f) pen.H3(Own(k, "entry").c_str(), 0.f, 0.f, RowW, 50.f, 60.f);
        if (sel > 0.f) pen.H3(Own(k, "entry_gold_sel").c_str(), 0.f, 0.f, RowW, 50.f, 60.f, sel);
        if (sel > 0.f) Bloom(pen, k, 60, k.honey ? 8.f : 4.f, 48.f, sel);
        const int shown = balls < 6 ? balls : 0;        // 6: a format we don't know
        if (shown > 0) Balls(pen, "t_ball_28", RowW - 40.f - 32.f * (float)shown, 34.f, shown, 32.f);
        // The game's small line over the name, when it says more than the title.
        const std::string &top = v.v.rowTop[i];
        const bool over = !top.empty() && top != v.title && top != v.v.type;
        const float room = RowW - 95.f - (shown > 0 ? 32.f * (float)shown + 6.f : 0.f);
        if (over) Mid(pen, top, 55.f, 26.f, Bare(O2(18.f), gold), gold ? Dark : k.soft, k.ink, room, 13.f);
        Block(pen, v.v.rowMain[i], 55.f, over ? 58.f : 48.f, Bare(O2(over ? std::min(size, 30.f) : size, true), gold), gold ? Dark : White, k.ink, room, 22.f);
    }

    static void RulesCard(const Pen &pen, const Tone &k, const TreeFormatsView &v, float textEnd)
    {
        const FormatsPlace at = PlaceOf(k.honey);
        const float x = at.cardX + 36.f, w = at.cardW - 72.f;
        pen.Slice(Own(k, "card_rules").c_str(), at.cardX, CardY);
        Flower(pen, k, "line_right", at.cardX + at.cardW - 330.f, CardY + CardH - 300.f);
        Mid(pen, UI::Theme::Upper(v.v.type), x, CardY + 45.f, LabelFont(20.f), Gold, k.ink, w, 14.f);
        Block(pen, v.v.rule, x, CardY + 88.f, O3(40.f), White, k.ink, w, 26.f);
        std::vector<std::string> heads, values;
        for (int i = 0; i < 5; i++)
        {
            if (v.v.heads[i].empty()) continue;
            std::string h = v.v.heads[i];
            if (h.back() == ':') h.pop_back();
            while (!h.empty() && h.back() == ' ') h.pop_back();
            heads.push_back(h);
            values.push_back(v.v.contents[i]);
        }
        const float valueRoom = w - 302.f, headSize = Common(heads, O2(20.f), [](size_t) { return 226.f; }, 17.f), valueSize = Common(values, O2(24.f), [&](size_t) { return valueRoom; }, 18.f);
        for (size_t i = 0; i < heads.size(); i++)
        {
            const float y = CardY + 132.f + 60.f * (float)i;
            pen.Slice(Own(k, "row").c_str(), x, y);
            Block(pen, heads[i], x + 20.f, y + 26.f, O2(headSize), k.label, k.ink, 226.f, 17.f);
            Block(pen, values[i], x + 282.f, y + 26.f, O2(valueSize), White, k.ink, valueRoom, 18.f);
        }
        const float top = CardY + 146.f + 60.f * (float)heads.size();
        // Under four answers there is no room for it.
        if (textEnd - top > 60.f) Put(pen, Wrap(Thin(24.f), v.v.description, w, 6, 1.32f, 14.f, std::min(230.f, textEnd - top)), x, top, White, k.ink);
    }

    void DrawTreeFormats(UI::Canvas &canvas, const TreeFormatsView &v, bool honey, const TreeClock &c)
    {
        if (!UI::Slices::On(canvas)) return;
        DZ::Begin(canvas);
        const Tone &k = honey ? HoneyTone : EdgeTone;
        const Pen page = P::PagePen(canvas);
        const FormatsPlace at = PlaceOf(honey);
        const bool royal = v.kind == TreeKind::Royal, menu = !v.choices.empty();
        const int rows = std::max(0, std::min(v.v.rows, 6)), answers = std::min((int)v.choices.size(), 4);
        Backdrop(canvas, k);
        {
            const Pen left = Enter(page, c, 0.02f, -140.f, 0.f);
            Flower(left.Scaled(1.12f, 306.f, 516.f), k, "nest", 66.f, 306.f);
            left.Slice(Own(k, royal ? "emblem_royal" : "emblem_tree").c_str(), 106.f, 316.f);
        }
        Head(Enter(page, c, 0.f, 0.f, -60.f), k, v.title, v.kind);
        const Pen panel = Enter(page, c, 0.f, 140.f, 0.f);
        RightPanel(panel, k);
        Label(panel, k, royal ? TR("tree.choose_rank", "Choose a rank", "Battle Royal, over the list of ranks. Max 24")
                              : TR("tree.choose_format", "Choose a format", "Battle Tree, over the list of formats. Max 24"), at.x, 108.f, RowW);
        std::vector<std::string> names(v.v.rowMain, v.v.rowMain + rows);
        const float size = Common(names, O2(34.f, true), [&](size_t i) {
            const int balls = royal ? 0 : TeamNeed(v.title + " " + names[i]);
            return RowW - 95.f - (balls > 0 && balls < 6 ? 32.f * (float)balls + 6.f : 0.f);
        }, 24.f);
        const auto row = [&](const Pen &pen, int i, float sel) { FormatRow(pen.At(at.x, RowTop + RowStep * (float)i), k, v, i, size, sel); };
        for (int gold = 0; gold < 2; gold++)
            for (int i = 0; i < rows; i++)
            {
                const float sel = Lit(c, i, v.v.cursor);
                if ((sel > 0.f) == (gold == 1)) row(Enter(page, c, 0.06f + 0.03f * (float)i, 140.f, 0.f), i, sel);
            }
        if (rows < 5)
        {
            const Pen spray = Enter(page, c, 0.2f, 0.f, 0.f);
            if (rows < 4) Flower(spray, k, "spray", at.x + 50.f, 566.f);
            else Flower(spray, k, "spray_small", at.x + 138.f, 668.f);
        }
        const float menuY = CardY + CardH - 28.f - 72.f * (float)answers;
        RulesCard(Enter(page, c, 0.1f, 140.f, 0.f), k, v, menu ? menuY - 12.f : CardY + CardH - 30.f);
        if (!menu) { Hints(Enter(page, c, 0.3f, 0.f, 60.f), at.x, FootY, true); return; }
        // The game's question: the lit row and the card stay, the rest goes dark.
        const float in = WindowIn(c);
        Shade(page, in);
        const Pen up = page.Faded(in);
        if (v.v.cursor >= 0 && v.v.cursor < rows) row(up, v.v.cursor, 1.f);
        RulesCard(up, k, v, menuY - 12.f);
        Flower(up, k, "corner", at.cardX + at.cardW - 88.f, CardY - 60.f);
        for (int gold = 0; gold < 2; gold++)
            for (int i = 0; i < answers; i++)
            {
                const float sel = Weight(false, c.chosen, c.choiceFrom, i, v.choice);
                if ((sel > 0.f) == (gold == 1)) Answer(up.At(at.cardX + 36.f, menuY + 72.f * (float)i).Scaled(60.f / 66.f, 0.f, 0.f), k, v.choices[i], 0.f, 0.f, (at.cardW - 72.f) * 1.1f, sel);
            }
        Hints(up, at.x, FootY, true);
    }

    // --- The team ---

    static constexpr float TeamX = 370.f, TeamY = 196.f, TeamW = 1180.f, TeamH = 704.f;

    static std::string TeamTitle(const TeamView &t)
    {
        return t.qr ? std::string(SayQr())
             : t.unset ? std::string(SayNoTeam()) : t.team;
    }

    static void TeamCard(const Pen &pen, const Tone &k, const TeamView &t)
    {
        const bool chosen = !t.ask1.empty();
        pen.At(680.f, 212.f).Scaled(76.f / 96.f, 0.f, 0.f).H3(Own(k, chosen ? "entry_gold" : "entry").c_str(), 0.f, 0.f, 560.f * 96.f / 76.f, 50.f, 60.f);
        Mid(pen, TeamTitle(t), 960.f, 250.f, Bare(O3(40.f), chosen), chosen ? Dark : White, k.ink, 470.f, 22.f, DZ::Align::Center);
        const int n = t.unset || t.qr ? 0 : std::min(t.count, 6);
        for (int i = 0; i < 6 && n > 0; i++)
        {
            const Pen at = pen.At(TeamX + 36.f + 566.f * (float)(i % 2), TeamY + 120.f + 174.f * (float)(i / 2));
            if (i >= n) { at.Slice(Own(k, "free").c_str(), 0.f, 0.f); continue; }
            const TeamMon &m = t.mons[i];
            Mon mon;
            mon.name = m.name; mon.level = m.level; mon.icon = m.icon; mon.type = m.type; mon.gender = m.gender; mon.ready = m.iconReady; mon.shiny = m.shiny; mon.egg = m.egg;
            constexpr float Small = 156.f / 160.f;
            MonPlate(at.Scaled(Small, 0.f, 0.f), k, mon, 542.f / Small, 0.f, false);
        }
        if (n > 0) return;
        const std::string text = t.qr ? SayQrBody()
                               : t.unset ? SayRegister()
                               : !t.ring.empty() && t.index < 0 ? ""        // which team isn't known: only its name
                                         : SayEmpty();
        if (t.qr) pen.Slice("t_qr_240", 840.f, 372.f);
        else Flower(pen, k, "spray", 740.f, 526.f);
        const Flow flow = Wrap(O2(32.f), text, 800.f, 2, 1.3f, 22.f);
        for (size_t i = 0; i < flow.lines.size(); i++)
            pen.Text(flow.lines[i], 960.f, (t.qr ? 716.f : 432.f) + flow.pitch * ((float)i + 0.5f - (float)flow.lines.size() / 2.f), flow.font, White, k.ink, DZ::Anchor::Mid, DZ::Align::Center);
    }

    // The team beside the middle one. In Alola Edge it runs off the picture. `slot` null: not known.
    static void Beside(const Pen &pen, const Tone &k, bool left, const TeamSlot *slot)
    {
        constexpr float Y = TeamY + 48.f, H = TeamH - 96.f;
        const float cx = k.honey ? (left ? 227.f : 1693.f) : left ? 167.f : 1753.f, side = DZ::Side();
        if (k.honey) pen.Slice("hc_t_stub", left ? 120.f : 1586.f, Y);
        else if (side <= 0.f) pen.Slice(left ? "t_stub_l" : "t_stub_r", left ? -50.f : 1586.f, Y);
        else if (left) pen.H3("t_stub_l", -50.f - side, Y, 384.f + side, 60.f, 40.f);
        else pen.H3("t_stub_r", 1586.f, Y, 334.f + side + 50.f, 40.f, 60.f);
        pen.Slice(Own(k, left ? "arrow_l" : "arrow_r").c_str(), cx - 38.f, Y + H / 2.f - 38.f);
        if (slot == nullptr) return;
        const std::string name = slot->qr ? std::string(SayQr())
                               : slot->name.empty() ? std::string(SayNoTeam()) : slot->name;
        const float room = k.honey ? 174.f : 204.f;
        if (slot->qr || slot->name.empty())
        {
            const Flow flow = Wrap(O2(30.f, true), name, room, 4, 1.15f, 15.f);
            for (size_t i = 0; i < flow.lines.size(); i++)
                pen.Text(flow.lines[i], cx, Y + 78.f + flow.pitch * ((float)i + 0.5f), flow.font, White, k.ink, DZ::Anchor::Mid, DZ::Align::Center);
        }
        else Mid(pen, name, cx, Y + 95.f, O2(30.f, true), White, k.ink, room, 15.f, DZ::Align::Center);
        if (slot->qr) { pen.Slice("t_qr_96", cx - 48.f, Y + H - 178.f); return; }
        const int n = std::min(slot->count, 6);
        for (int i = 0; i < n; i++)
        {
            const int row = i / 3, in = std::min(3, n - 3 * row);
            pen.Slice("t_ball_42", cx - (50.f * (float)in - 8.f) / 2.f + 50.f * (float)(i % 3), Y + H - 174.f + 52.f * (float)row);
        }
    }

    void DrawTreeTeam(UI::Canvas &canvas, const TeamView &t, TreeKind kind, const std::string &title, bool honey, const TreeClock &c, const TeamView *before)
    {
        if (!UI::Slices::On(canvas)) return;
        DZ::Begin(canvas);
        const Tone &k = honey ? HoneyTone : EdgeTone;
        const Pen page = P::PagePen(canvas), head = Enter(page, c, 0.f, 0.f, -60.f), foot = Enter(page, c, 0.3f, 0.f, 60.f);
        const bool ask = !t.ask1.empty();
        Backdrop(canvas, k);
        const float end = Head(head, k, title, kind);
        {
            const std::string message = t.message.empty() ? std::string(SaySelect()) : t.message;
            const Font f = P::Fit(Flat(22.f), message, 1690.f - end - 32.f, 15.f);
            const float w = std::round(P::TextWidth(message, f) + 32.f), y = honey ? 57.f : 63.f, r = honey ? 21.f : 10.f;
            head.Fill(end, y, w, 42.f, r, Rgb(8, 16, 44, 0xA8));
            head.Ring(end, y, w, 42.f, r, 2.f, Rgb(0xFF, 0xFF, 0xFF, 0x24));
            Mid(head, message, end + 16.f, y + 21.f, f, Rgb(0xE4, 0xF2, 0xFF), k.ink, 1690.f - end - 32.f, 10.f);
        }
        const std::string count = t.qr ? std::string() : TeamCountText(t.unset ? 0 : t.count, t.need);
        if (!count.empty())
        {
            const bool full = !t.unset && t.count >= t.need;
            const float w = std::round(P::TextWidth(count, O2(32.f)) + 122.f), x = 1872.f - w;
            head.At(x, 52.f).Scaled(64.f / 96.f, 0.f, 0.f).H3(Own(k, full ? "entry_gold" : "entry_red").c_str(), 0.f, 0.f, w * 1.5f, 50.f, 60.f);
            head.Slice("t_ball_38", x + 34.f, 65.f);
            Mid(head, count, x + 84.f, 84.f, Bare(O2(32.f), full), full ? Dark : White, k.ink);
        }
        // The list stops at both ends: nothing past the first or the last card.
        const int n = (int)t.ring.size();
        const bool placed = n > 0 && t.index >= 0 && t.index < n;
        if (!placed || t.index > 0) Beside(Enter(page, c, 0.12f, -140.f, 0.f), k, true, placed ? &t.ring[t.index - 1] : nullptr);
        if (!placed || t.index < n - 1) Beside(Enter(page, c, 0.12f, 140.f, 0.f), k, false, placed ? &t.ring[t.index + 1] : nullptr);
        const Pen middle = Enter(page, c, 0.06f, 0.f, 60.f);
        middle.Slice(Own(k, "card_team").c_str(), TeamX, TeamY);
        Flower(middle, k, "line_right", TeamX + TeamW - 330.f, TeamY + TeamH - 300.f);
        Flower(middle, k, "corner", TeamX + TeamW - 88.f, TeamY - 62.f);
        // Turned: the old team fades out, then the new one in. The card itself stays.
        const float slide = before != nullptr ? std::max(0.f, std::min(1.f, c.turned / TurnTime)) : 1.f, way = c.reduced ? 0.f : 60.f * (float)c.dir;
        if (slide < 0.5f) TeamCard(middle.At(-way * slide, 0.f).Faded(1.f - 2.f * slide), k, *before);
        else TeamCard(middle.At(way * (1.f - slide), 0.f).Faded(2.f * slide - 1.f), k, t);

        if (placed && n > 1)
        {
            const float first = 960.f - 17.f * (float)(n - 1);
            for (int i = 0; i < n; i++)
            {
                const float x = first + 34.f * (float)i - 9.f;
                foot.Fill(x - 3.f, 921.f, 24.f, 24.f, 12.f, Night);
                foot.Fill(x, 924.f, 18.f, 18.f, 9.f, i == t.index ? Gold : Rgb(0x4E, 0x5A, 0x7A));
            }
            if (!ask)
            {
                foot.Chip(first - 88.f, 910.f, Button::L, "");
                foot.Chip(1920.f - first + 40.f, 910.f, Button::R, "");
            }
        }
        if (!ask)
        {
            float x = 48.f;
            x += foot.Chip(x, 984.f, Button::A, SayStart()) + 14.f;
            x += foot.Chip(x, 984.f, Button::Y, SaySwitch()) + 14.f;
            foot.Chip(x, 984.f, Button::B, SayBack());
            return;
        }
        Shade(page, WindowIn(c));
        const Pen up = Rising(page, c);
        Window(up, k, { { t.ask1, O3(34.f), White }, { t.ask2, O3(30.f), White } }, t.choices, t.choice, c, 570.f, 330.f, 780.f, 560.f, true);
        Hints(up, 48.f, 984.f, false);
    }

    // --- Who takes part ---

    static Mon PickMon(const TreePickView &v, int i)
    {
        Mon m;
        m.name = v.v.tiles[i].name; m.level = v.v.tiles[i].level; m.hp = v.v.tiles[i].hp;
        m.icon = v.icon[i]; m.type = v.type[i]; m.gender = v.gender[i]; m.ready = v.iconReady[i]; m.shiny = v.shiny[i]; m.egg = v.egg[i];
        return m;
    }

    static void PickTile(const Pen &page, const Tone &k, const TreePickView &v, int i, float lit, const TreeClock &c)
    {
        const FormatsPlace at = PlaceOf(k.honey);
        const float w = (at.w - 28.f) / 2.f;
        const Pen pen = page.At(at.x + (float)(i / 3) * (w + 28.f), 146.f + 178.f * (float)(i % 3));
        const std::string &word = v.v.tiles[i].label;
        MonPlate(pen, k, PickMon(v, i), w, lit, v.v.confirmReady && word.empty());
        if (word.empty()) return;
        const Font f = P::Fit(Font{ 21.f, 1000, false, 0.f, 0.f, 0.5f }, word, 168.f, 13.f);
        const float pw = std::round(P::TextWidth(word, f) + 32.f), x = w - 44.f - pw;
        float s = 1.f;
        if (i == c.popTile && !c.reduced && c.pop < PopTime) s = 0.5f + 0.5f * Hud::K(c.pop, 0.f, PopTime, Hud::OutBackSoft);
        const Pen pill = pen.Scaled(s, x + pw / 2.f, 7.f);
        pill.Fill(x - 3.f, -15.f, pw + 6.f, 44.f, 22.f, Night);
        pill.Fill(x, -12.f, pw, 38.f, 19.f, Gold);
        pill.Text(word, x + pw / 2.f, 7.f, f, Night, Night, DZ::Anchor::Mid, DZ::Align::Center);
    }

    // The format, and the places filled so far.
    static void Seats(const Pen &pen, const Tone &k, const TreePickView &v)
    {
        const int n = std::max(2, std::min(v.need, 4));
        const float bottom = 158.f + 196.f + 128.f * (float)n;
        pen.Slice(Own(k, "card_seats_" + std::to_string(n)).c_str(), 48.f, 158.f);
        Flower(pen, k, n < 4 ? "line_right" : "line_low", 234.f, bottom - (n < 4 ? 300.f : 166.f));
        Label(pen, k, SayRules(), 84.f, 206.f, 444.f);
        if (!v.format.empty()) Block(pen, v.format, 84.f, 253.f, O3(40.f), White, k.ink, 444.f, 27.f);
        for (int i = 0; i < n; i++)
        {
            const float y = 316.f + 128.f * (float)i, r = k.honey ? 56.f : 14.f;
            pen.Fill(80.f, y, 452.f, 112.f, r, k.honey ? Rgb(4, 40, 60, 0x80) : Rgb(8, 24, 70, 0x6B));
            pen.Ring(80.f, y, 452.f, 112.f, r, 2.f, Rgb(0xFF, 0xFF, 0xFF, 0x1A));
            const int tile = i < (int)v.order.size() ? v.order[i] : -1;
            if (tile < 0 || tile > 5)
            {
                pen.Slice(Own(k, "seat").c_str(), 98.f, y + 11.f);
                Mid(pen, std::to_string(i + 1), 143.f, y + 56.f, O2(34.f), k.soft, k.ink, 0.f, 0.f, DZ::Align::Center);
                continue;
            }
            const Mon m = PickMon(v, tile);
            Portrait(pen, k, m, 98.f, y + 11.f, 90.f);
            Mid(pen, UI::Theme::Upper(v.v.tiles[tile].label), 208.f, y + 36.f, LabelFont(20.f), Gold, k.ink, 290.f, 14.f);
            Mid(pen, m.name, 208.f, y + 73.f, O2(28.f, true), White, k.ink, 290.f, 16.f);
        }
    }

    void DrawTreePick(UI::Canvas &canvas, const TreePickView &v, bool honey, const TreeClock &c)
    {
        if (!UI::Slices::On(canvas)) return;
        DZ::Begin(canvas);
        const Tone &k = honey ? HoneyTone : EdgeTone;
        const Pen page = P::PagePen(canvas);
        const FormatsPlace at = PlaceOf(honey);
        const bool menu = !v.v.menuMessage.empty(), ask = !menu && !v.ask1.empty(), ready = v.v.confirmReady;
        const int cursor = menu ? v.tile : v.v.cursor;
        Backdrop(canvas, k);
        Head(Enter(page, c, 0.f, 0.f, -60.f), k, v.title, v.kind);
        Seats(Enter(page, c, 0.05f, -140.f, 0.f), k, v);
        const Pen panel = Enter(page, c, 0.f, 140.f, 0.f);
        RightPanel(panel, k);
        Label(panel, k, SayPick(), at.x, 108.f, at.w - 40.f);
        int second = 0;
        for (int i = 3; i < 6; i++) second += v.v.tiles[i].shown;
        for (int lit = 0; lit < 2; lit++)
            for (int i = 0; i < 6; i++)
            {
                const float on = Lit(c, i, cursor);
                if (v.v.tiles[i].shown && (on > 0.f) == (lit == 1)) PickTile(Enter(page, c, 0.08f + 0.035f * (float)i, 140.f, 0.f), k, v, i, on, c);
            }
        // Room for it only under a short second column.
        if (second < 2) Flower(Enter(page, c, 0.3f, 0.f, 0.f), k, "spray", at.x + 0.75f * at.w - 213.f, 360.f);

        const Pen foot = Enter(page, c, 0.28f, 0.f, 60.f);
        const int need = std::max(1, std::min(v.need, 6)), in = std::min((int)v.order.size(), need);
        Balls(foot, "t_ball_48", at.x, 774.f, in, 60.f);
        Balls(foot, "t_ball_off_48", at.x + 60.f * (float)in, 774.f, need - in, 60.f);
        Mid(foot, v.v.picked.empty() ? std::to_string(in) + "/" + std::to_string(need) : v.v.picked, at.x + 60.f * (float)need + 14.f, 798.f, O3(40.f, false), White, k.ink, 160.f, 20.f);
        {
            const float x = at.x + at.w - 400.f, on = Lit(c, 6, cursor);
            const std::string own = Own(k, ready ? "entry_gold" : "entry_off");
            foot.H3(own.c_str(), x, 750.f, 400.f, 50.f, 60.f);
            if (on > 0.f) { foot.H3((own + "_sel").c_str(), x, 750.f, 400.f, 50.f, 60.f, on); Bloom(foot, k, 60, x + 6.f, 798.f, on); }
            Mid(foot, SayConfirm(), x + 200.f, 798.f, Bare(O2(40.f, true), ready), ready ? Dark : White, k.ink, 290.f, 20.f, DZ::Align::Center);
        }
        if (!menu && !ask) { Hints(Enter(page, c, 0.32f, 0.f, 60.f), at.x, FootY, true); return; }

        Shade(page, WindowIn(c));
        const Pen up = Rising(page, c);
        if (menu)
        {
            // The plate it is about stays lit; the window lies over the other column.
            if (v.tile >= 0 && v.tile < 6 && v.v.tiles[v.tile].shown) PickTile(page.Faded(WindowIn(c)), k, v, v.tile, 1.f, c);
            const std::string item = v.v.menuItem.empty() ? std::string()
                                   : Filled(SayHolding(), { { "item", v.v.menuItem } });
            const float x = v.tile < 0 || v.tile > 5 ? 918.f : v.tile < 3 ? at.x + at.w - 592.f : at.x - 8.f;
            Window(up, k, { { v.v.menuMessage, O3(32.f), White }, { item, O2(25.f), Gold } }, v.v.menu, v.v.menuCursor, c, x, 176.f, 600.f, 460.f, false);
        }
        else Window(up, k, { { v.ask1, O3(34.f), White }, { v.ask2, O3(30.f), White } }, v.choices, v.choice, c, 540.f, 290.f, 840.f, 600.f, true);
        Hints(up, at.x, FootY, menu);
    }

    bool TreeMoving(const TreeClock &c)
    {
        return c.shown < 0.05f + 0.32f + In + 0.02f || (c.from >= 0 && c.moved < CursorTime + 0.02f) || c.window < WindowTime + 0.02f
            || (c.choiceFrom >= 0 && c.chosen < Fade + 0.02f) || c.turned < TurnTime + 0.02f || c.pop < PopTime + 0.02f;
    }
}
}
