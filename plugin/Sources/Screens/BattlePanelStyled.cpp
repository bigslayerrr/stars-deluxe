#include "Screens/BattlePanelStyled.hpp"

#include "Screens/BattlePanelParts.hpp"

namespace OneScreen
{
namespace Screens
{
    using namespace BattlePanelParts;

    // --- Places ---

    static constexpr float RowY = 236.f, RowStep = 84.f, RowH = 72.f, ListH = 4.f * RowStep + RowH;
    static constexpr float MonY = 156.f, MonStep = 114.f, MonH = 104.f;
    static constexpr float PopW = 400.f, PopX = PanelX - 26.f - PopW, OptX = PopX + 32.f, OptW = 336.f, OptH = 62.f, OptStep = 76.f;
    static constexpr int Options = 3;       // Switch, Summary, Cancel
    static constexpr float PopH = 96.f + Options * OptStep;
    static float PopY(int row) { return std::max(330.f, std::min(742.f - PopH, MonY + row * MonStep + (MonH - PopH) / 2.f)); }
    static float RowW(const Skin &k) { return k.w - 24.f; }

    static const char *const Pockets[BattlePocketCount] = { "rotom", "med", "stat", "ball", "x" };
    static const char *PocketSlug(int pocket) { return Pockets[pocket >= 0 && pocket < BattlePocketCount ? pocket : 1]; }

    // --- HP ---

    static Color HpColour(float f)
    {
        const Color c[3] = { Rgb(0x38, 0xD0, 0x58), Rgb(0xFF, 0xC2, 0x1E), Rgb(0xF2, 0x57, 0x5E) };
        const int i = f > 0.5f ? 0 : f > 0.2f ? 1 : 2;
        const float edge = i == 0 ? 0.5f : 0.2f, mix = i < 2 && f < edge + 0.04f ? (edge + 0.04f - f) / 0.04f : 0.f;    // the battle's own crossfade
        const auto m = [&](u8 a, u8 b) { return (u8)std::lround(a + (b - a) * mix); };
        const Color &a = c[i], &b = c[std::min(2, i + 1)];
        return Rgb(m(a.r, b.r), m(a.g, b.g), m(a.b, b.b));
    }

    // --- The Bag ---

    static const BattleBagItem *ItemAt(const BattleSnapshot &s, int i) { return i >= 0 && i < s.bagItemCount && i < 64 ? &s.bagItems[i] : nullptr; }
    static std::string NameOf(const BattleBagItem &item) { return item.name.empty() ? "#" + std::to_string(item.id) : item.name; }

    static void Strip(const Pen &pen, const BattlePanelView &v, const Skin &k)
    {
        const float chipY = k.pocketY + (k.honey ? 15.f : 17.f), x0 = k.x + 64.f;
        pen.Chip(k.x, chipY, Button::L, "");
        pen.Chip(x0 + BattlePocketCount * k.pocketStep, chipY, Button::R, "");
        for (int i = 0; i < BattlePocketCount; i++)
        {
            char name[32];
            const bool open = i == v.snap->bagPocket, next = i == v.wantPocket && !open;
            std::snprintf(name, sizeof(name), "pocket_%s", Pockets[i]);
            if (!open) Own(pen, k, name, x0 + i * k.pocketStep, k.pocketY, next ? 0.55f : 1.f);
            std::snprintf(name, sizeof(name), "pocket_%s_on_sel", Pockets[i]);
            if (open || next) Own(pen, k, name, x0 + i * k.pocketStep, k.pocketY - (open ? 4.f : 2.f), open ? 1.f : 0.5f);
        }
        Mid(pen, BattlePocketName(v.snap->bagPocket), k.x, 201.f, O3(36.f), White, k.tone.ink, k.w - 140.f, 26.f);
    }

    static void ItemRow(const Pen &pen, const BattlePanelView &v, const Skin &k, int i, float y, float sel, bool waiting)
    {
        const BattleBagItem &item = v.snap->bagItems[i];
        const bool no = v.snap->bagNoRoom && IsBallItem(item.id), gold = sel >= 0.5f;
        const Color c = gold ? k.tone.ink : White;
        const float mid = y + 36.f;
        Own(pen, k, no ? "row_grey" : "row", k.x, y);
        if (sel > 0.f) Own(pen, k, waiting ? "row_gold" : "row_gold_sel", k.x, y, sel);
        char token[32];
        std::snprintf(token, sizeof(token), "bl_token_%s_46", PocketSlug(v.snap->bagPocket));
        pen.Slice(token, k.x + 32.f, y + 13.f);
        ItemIcon(pen, item.icon, k.x + 55.f, mid, 36.f);
        const float right = k.x + RowW(k) - 44.f, base = mid + 0.329f * 28.f;
        const std::string n = std::to_string(item.count);
        const Font big = Bare(O2(28.f), gold), small = Bare(O2(26.f), gold);
        const float nw = P::TextWidth(n, big), xw = P::TextWidth("\xC3\x97", small);
        pen.Text(n, right, base, big, c, k.tone.ink, DZ::Anchor::Baseline, DZ::Align::Right);
        pen.Text("\xC3\x97", right - nw, base, small, c, k.tone.ink, DZ::Anchor::Baseline, DZ::Align::Right);
        float room = right - nw - xw - 16.f;
        if (v.lastItem != 0 && item.id == v.lastItem)
            room -= SmallPill(pen, v.scale, TR("battle_bag.last", "Last used", "Tag on the item used last in this battle. Max 16"), room, y + 22.f, Rgb(0xEA, 0xF4, 0xFF), Navy, true) + 16.f;
        Mid(pen, NameOf(item), k.x + 98.f, mid, Bare(O2(30.f), gold), c, k.tone.ink, room - k.x - 98.f, 19.f);
    }

    static void DrawBag(const Pen &panel, const BattlePanelView &v, const Skin &k, const BattlePanelClock &c)
    {
        const BattleSnapshot &s = *v.snap;
        Strip(panel, v, k);
        // Another pocket's list slides in from the side it is on.
        const bool still = c.still || c.reduced;
        const float in = c.still ? 1.f : Ease(false, c.pocket, 0.f, 0.15f);
        const Pen pen = panel.At(still ? 0.f : 50.f * c.dir * (1.f - in), 0.f).Faded(in);
        const int n = s.bagItemCount;
        if (n == 0)
        {
            char name[24];
            std::snprintf(name, sizeof(name), "empty_%s", PocketSlug(s.bagPocket));
            Own(pen, k, name, k.x + k.w / 2.f - 80.f, 370.f);
            const Flow f = Wrap(O2(32.f), TR("bag.empty", "Nothing in this pocket", "Bag list when the open pocket is empty. Max 40"), k.w - 80.f, 2, 1.2f, 22.f);
            for (size_t i = 0; i < f.lines.size(); i++)
                pen.Text(f.lines[i], k.x + k.w / 2.f, 580.f + f.pitch * ((float)i + 0.5f) - f.Height() / 2.f, f.font, k.tone.soft, k.tone.ink, DZ::Anchor::Mid, DZ::Align::Center);
        }
        else
        {
            const bool wait = v.busy && (!v.busyText.empty() || v.wantPocket >= 0);
            const std::string at = std::to_string(v.cursor + 1) + " / " + std::to_string(n);
            Mid(pen, at, k.x + k.w, 203.f, O2(24.f), k.tone.soft, k.tone.ink, 130.f, 16.f, DZ::Align::Right);
            for (int r = 0; r < BattleMenu::StyledBagRows && v.top + r < n; r++)
            {
                const int i = v.top + r;
                ItemRow(wait && i != v.cursor ? pen.Faded(0.45f) : pen, v, k, i, RowY + r * RowStep, Weight(c.still, c.cursor, c.from, i, v.cursor), wait);
            }
            if (n > BattleMenu::StyledBagRows)
            {
                const float h = std::max(48.f, ListH * BattleMenu::StyledBagRows / n);
                pen.Fill(k.x + k.w - 12.f, RowY, 8.f, ListH, 4.f, Rgb(0, 0, 0, 0x40));
                pen.Fill(k.x + k.w - 12.f, RowY + (ListH - h) * v.top / (float)(n - BattleMenu::StyledBagRows), 8.f, h, 4.f, Rgb(0xFF, 0xFF, 0xFF, 0xD9));
            }
        }
        const BattleBagItem *item = ItemAt(s, v.cursor);
        if (!v.busyText.empty()) Say(panel, k, v.busyText, true, true);
        else if (!v.note.empty()) Say(panel, k, v.note, false, true);
        else if (item != nullptr)
        {
            char token[32];
            std::snprintf(token, sizeof(token), "bl_token_%s_110", PocketSlug(s.bagPocket));
            Own(pen, k, "card", k.x, CardY);
            pen.Slice(token, k.x + 30.f, CardY + 71.f);
            ItemIcon(pen, item->icon, k.x + 85.f, CardY + 126.f, 88.f);
            std::string text = s.bagDescription;
            for (char &ch : text) if (ch == '\n' || ch == '\r') ch = ' ';
            const Flow f = Wrap(Flat(26.f, 800), text, k.w - 200.f, 6, 1.32f, 21.f, CardH - 44.f, true);
            Put(pen, f, k.x + 164.f, CardY + (CardH - f.Height()) / 2.f, White, k.tone.ink);
        }
        if (!v.busyText.empty()) return;
        Foot(panel, k, n > 0 ? std::string(TR("prompt.use", "Use", "Button hint beside A: use this item. Max 10")) : std::string(), Back());
    }

    // --- The plates ---

    // An HP item does nothing for one that is full or has fainted (BattleMenu::UpdateBag says so too).
    static bool Useless(const BattlePanelView &v, const BattlePartyMon &m)
    {
        const BattleBagItem *item = v.kind == BattlePanelView::Pick ? ItemAt(*v.snap, v.snap->bagPageIndex) : nullptr;
        return item != nullptr && !m.egg && IsHpOnlyItem(item->id) && (m.hp == 0 || m.hp >= m.maxHp);
    }

    static void Mon(const Pen &screen, const BattlePanelView &v, const Skin &k, int i, float sel, bool dim, bool badge = true)
    {
        const BattlePartyMon &m = v.snap->party[i];
        const Pen pen = screen.At(k.x, MonY + i * MonStep);
        const float R = k.w - 48.f, L = 128.f;
        const bool out = !m.egg && m.hp == 0;
        const u8 type = m.type < 18 ? m.type : 0;
        const char *slug = m.egg ? "egg" : out ? "fainted" : P::TypeSlug(type);
        char name[40];
        const auto plate = [&](const char *end, float alpha) { std::snprintf(name, sizeof(name), "mon_%s%s", slug, end); Own(pen, k, name, 0.f, 0.f, alpha); };
        if (sel < 1.f) plate("", 1.f);
        if (sel > 0.f) plate("_sel", sel);
        std::snprintf(name, sizeof(name), "disc_%s_84", m.egg ? "normal" : slug);
        Own(pen, k, name, 28.f, 10.f);
        if (m.iconReady) pen.Icon(m.icon, 70.f, k.honey ? 47.f : 51.f, 58.f, out);
        const auto veil = [&] { if (dim) Own(pen, k, "mon_veil", 0.f, 0.f); };
        if (m.egg)
        {
            const Color brown = Rgb(0x5A, 0x43, 0x14);
            Mid(pen, TR("mon.egg", "Egg", "Name shown for an Egg. Max 10"), L, 52.f, Ol(34.f, true), White, brown, R - L, 20.f);
            veil();
            return;
        }
        const Color ink = out ? Rgb(0x35, 0x34, 0x3C) : P::TypeInk(type, 0.62f);
        if (badge && !m.item.empty()) pen.Slice("p_itembadge_34", 86.f, 64.f);
        // From the right: what it can't do or where it is, and its condition.
        const bool useless = Useless(v, m), inBattle = !useless && !out && i < std::max<int>(1, v.snap->ownInBattle);
        const Status st = out ? Status{ "", Clear, "" } : StatusFor(m.status);
        const bool ill = !st.text.empty(), tag = useless || inBattle;
        float right = R;
        if (tag)
        {
            const std::string word = useless ? TR("battle.effect.none", "No effect", "Move plate tag (styles D/E): the move won't affect the target. Max 18")
                                             : TR("battle_party.in_battle", "In battle", "Tag on a Pok\xC3\xA9mon that is in battle now. Max 12");
            right = R - 14.f - SmallPill(pen, v.scale, word, R, ill || out ? 13.f : 38.f, useless ? Rgb(0x5A, 0x68, 0x80) : Rgb(0xEA, 0xF4, 0xFF), useless ? White : Navy, true);
        }
        const float ailX = R - (ill ? StatusWidth(st) : 0.f);
        if (ill)
        {
            StatusPill(pen, v.scale, st, ailX, tag ? 51.f : 32.f);
            if (!tag) right = ailX - 18.f;
        }
        // Name, gender, shiny, hidden ability.
        const std::string ha = TR("mon.ha", "HA", "Pill beside a hidden ability, abbreviated. Max 3");
        const float haW = m.hiddenAbility ? SmallPill(pen, v.scale, ha, 0.f, 0.f, Gold, Navy, false, false) : 0.f;
        const float extra = 8.f + (m.gender <= 1 ? 34.f : 0.f) + (m.shiny ? 38.f : 0.f) + (m.hiddenAbility ? haW + 6.f : 0.f);
        float x = L + Mid(pen, m.name, L, 33.f, Ol(32.f, true), White, ink, right - L - extra, 18.f) + 8.f;
        if (m.gender <= 1)
        {
            pen.Slice(m.gender == 0 ? "gender_male_26" : "gender_female_26", x, 20.f);
            x += 34.f;
        }
        if (m.shiny)
        {
            pen.Slice("bl_star", x, 18.f);
            x += 38.f;
        }
        if (m.hiddenAbility) SmallPill(pen, v.scale, ha, x + 2.f, 19.f, Gold, Rgb(0x3A, 0x24, 0x00), false);
        // Level, HP.
        Font lf = Ol(26.f);
        while (lf.size > 14.f && Pen::LevelWidth(m.level, lf, lf.size * 20.f / 26.f) > 90.f) lf.size -= 1.f;
        pen.Level(m.level, L + Pen::LevelWidth(m.level, lf, lf.size * 20.f / 26.f), 75.f - lf.size / 2.f, lf, lf.size * 20.f / 26.f, White, White, ink);
        const float gx = L + 98.f, gw = k.gauge, ring = Even(ill ? 4.f : 3.f, v.scale), frac = m.maxHp != 0 ? std::min(1.f, (float)m.hp / m.maxHp) : 0.f;
        pen.Fill(gx - ring, 64.f - ring, gw + 2.f * ring, 22.f + 2.f * ring, 7.f + ring, ill ? st.fill : Navy);
        pen.Fill(gx, 64.f, gw, 22.f, 7.f, Rgb(0x0C, 0x10, 0x24));
        pen.Ring(gx, 64.f, gw, 22.f, 7.f, 2.f, Rgb(0xFF, 0xFF, 0xFF, 0x38));
        if (frac > 0.f) pen.Fill(gx + 4.f, 68.f, std::max(3.f, (gw - 8.f) * frac), 14.f, 3.f, HpColour(frac));
        const float hx = gx + gw + 16.f, room = (ill ? ailX - 14.f : R) - hx;
        if (out)
            Mid(pen, TR("mon.fainted", "Fainted", "Status instead of HP. Max 12"), hx, 75.f, Ol(26.f), White, ink, room, 19.f);
        else
        {
            const std::string a = std::to_string(m.hp), b = "/" + std::to_string(m.maxHp);
            Font big = Ol(28.f), small = big;
            for (;; big.size -= 1.f)
            {
                small.size = big.size * 0.75f;
                if (big.size <= 14.f || P::TextWidth(a, big) + P::TextWidth(b, small) <= room) break;
            }
            const float base = 75.f + 0.329f * big.size;
            pen.Text(a, hx, base, big, White, ink, DZ::Anchor::Baseline);
            pen.Text(b, hx + P::TextWidth(a, big), base, small, White, ink, DZ::Anchor::Baseline);
        }
        veil();
    }

    static void Plates(const Pen &panel, const BattlePanelView &v, const Skin &k, const BattlePanelClock &c, float since)
    {
        const int n = std::min<int>(v.snap->partyCount, 6);
        const bool dim = v.popup >= 0 || !v.busyText.empty();
        // The chosen one last: its white outline lies over its neighbours.
        for (int pass = 0; pass < 2; pass++)
            for (int i = 0; i < n; i++)
            {
                if ((i == v.cursor) != (pass == 1)) continue;
                const float from = 0.06f + 0.03f * i, linear = c.still ? 1.f : std::max(0.f, std::min(1.f, (since - from) / 0.32f));
                const float dx = c.still || c.reduced ? 0.f : 100.f * (1.f - Ease(false, since, from, 0.32f));
                Mon(panel.At(dx, 0.f).Faded(std::min(1.f, 1.5f * linear)), v, k, i, Weight(c.still, c.cursor, c.from, i, v.cursor), dim && i != v.cursor);
            }
    }

    static void DrawPick(const Pen &pen, const BattlePanelView &v, const Skin &k, const BattlePanelClock &c)
    {
        const BattleBagItem *item = ItemAt(*v.snap, v.snap->bagPageIndex);
        const float right = k.x + k.w;
        char token[32];
        std::snprintf(token, sizeof(token), "bl_token_%s_46", PocketSlug(v.snap->bagPocket));
        pen.Slice(token, k.x + 2.f, 87.f);
        if (item != nullptr)
        {
            ItemIcon(pen, item->icon, k.x + 25.f, 110.f, 36.f);
            Mid(pen, NameOf(*item), k.x + 66.f, 98.f, O3(34.f), White, k.tone.ink, k.w - 156.f, 22.f);
            const std::string n = std::to_string(item->count);
            const float base = 98.f + 0.329f * 30.f, w = P::TextWidth(n, O2(30.f));
            pen.Text(n, right, base, O2(30.f), White, k.tone.ink, DZ::Anchor::Baseline, DZ::Align::Right);
            pen.Text("\xC3\x97", right - w, base, O2(26.f), White, k.tone.ink, DZ::Anchor::Baseline, DZ::Align::Right);
        }
        Mid(pen, TR("bag.ask.use", "Use it on which Pok\xC3\xA9mon?", "Bag question over the party. Max 36"), k.x + 66.f, 131.f, O2(21.f), k.tone.label, k.tone.ink, k.w - 66.f, 16.f);
        Plates(pen, v, k, c, std::min(c.shown, c.pick));
        if (!v.busyText.empty()) { Say(pen, k, v.busyText, true, false); return; }
        if (!v.note.empty()) Say(pen, k, v.note, false, false);
        else if (!v.snap->bagDescription.empty())
        {
            std::string text = v.snap->bagDescription;
            for (char &ch : text) if (ch == '\n' || ch == '\r') ch = ' ';
            InfoRow(pen, k, k.x, LineY, k.w, LineH);
            const Flow f = Wrap(Flat(22.f, 800), text, k.w - 48.f, 2, 1.15f, 16.f, LineH - 4.f, true);
            Put(pen, f, k.x + 24.f, LineY + (LineH - f.Height()) / 2.f, White, k.tone.ink);
        }
        Foot(pen, k, TR("battle_bag.use_on", "Use on it", "Button hint beside A: use the item on this Pok\xC3\xA9mon. Max 12"), Back());
    }

    static void DrawPopup(const Pen &screen, const BattlePanelView &v, const Skin &k, const BattlePanelClock &c)
    {
        if (v.popup < 0 || v.cursor >= v.snap->partyCount) return;
        const float q = c.still ? 1.f : Ease(false, c.popup, 0.02f, 0.2f), y = PopY(v.cursor);
        const Pen pen = screen.At(c.reduced ? 0.f : 50.f * (1.f - q), 0.f).Faded(q);
        Own(pen, k, "popup_3", PopX, y);
        Mid(pen, v.snap->party[v.cursor].name, PopX + PopW / 2.f, y + 46.f, O2(32.f, true), Gold, k.tone.ink, PopW - 60.f, 20.f, DZ::Align::Center);
        const std::string word[Options] = { TR("prompt.switch", "Switch", "Button hint beside A in battle: switch to this Pok\xC3\xA9mon. Max 10"),
                                            TR("prompt.summary", "Summary", "Button hint beside Y (or a menu entry): open the Pok\xC3\xA9mon's Summary. Max 10"),
                                            TR("prompt.cancel", "Cancel", "Button hint beside B: cancel. Max 10") };
        for (int i = 0; i < Options; i++)
        {
            const bool on = i == v.popup;
            const float oy = y + 80.f + i * OptStep;
            Own(pen, k, on ? "opt_sel" : "opt", OptX, oy);
            Mid(pen, word[i], OptX + (k.honey ? 40.f : 44.f), oy + 31.f, Bare(O2(29.f, true), on), on ? k.tone.ink : White, k.tone.ink, OptW - 80.f, 20.f);
        }
    }

    static void DrawList(const Pen &pen, const BattlePanelView &v, const Skin &k, const BattlePanelClock &c)
    {
        const std::string choose = TR("battle_party.choose", "Choose a Pok\xC3\xA9mon to send out", "Battle Pok\xC3\xA9mon list: title when one has fainted, and the note if B is pressed. Max 40");
        Mid(pen, v.forced ? choose : std::string("Pok\xC3\xA9mon"), k.x, 112.f, O3(42.f), White, k.tone.ink, k.w, 24.f);
        Plates(pen, v, k, c, c.shown);
        if (!v.busyText.empty()) { Say(pen, k, v.busyText, true, false); return; }
        if (!v.note.empty()) Say(pen, k, v.note, false, false);
        else if (v.cursor < v.snap->partyCount && !v.snap->party[v.cursor].egg)
        {
            const BattlePartyMon &m = v.snap->party[v.cursor];
            const bool held = !m.item.empty();
            InfoRow(pen, k, k.x, LineY, k.w, LineH);
            if (held)
            {
                pen.Slice("bl_token_x_46", k.x + 18.f, LineY + 7.f);
                ItemIcon(pen, m.itemIcon, k.x + 41.f, LineY + 30.f, 36.f);
            }
            Mid(pen, held ? m.item : std::string(TR("mon.no_item", "No item", "Value when nothing is held. Max 16")), k.x + (held ? 78.f : 26.f), LineY + 30.f, O2(26.f),
                held ? White : k.tone.soft, k.tone.ink, k.w - 100.f, 19.f);
        }
        if (v.popup >= 0) Foot(pen, k, TR("prompt.choose", "Choose", "Button hint beside A: choose this. Max 10"), Back());
        else if (v.forced) Foot(pen, k, TR("prompt.send_out", "Send out", "Button hint beside A in battle: send this Pok\xC3\xA9mon out. Max 10"), "");
        else Foot(pen, k, TR("prompt.switch", "Switch", "Button hint beside A in battle: switch to this Pok\xC3\xA9mon. Max 10"), Back());
    }

    // --- The Summary ---

    static void SummaryRow(const Pen &pen, const Skin &k, float y, const std::string &label)
    {
        InfoRow(pen, k, k.x, y, k.w, 54.f);
        Label(pen, k, label, k.x + 24.f, y + 27.f, 230.f, 20.f, 14.f);
    }

    static void SummaryMove(const Pen &pen, const Skin &k, const BattleSummary::Move &m, float y)
    {
        const u8 type = m.type < 18 ? m.type : 0;
        const bool none = m.pp == 0 && m.maxPp != 0;
        const Color ink = none ? Rgb(0x35, 0x34, 0x3C) : P::TypeInk(type, 0.62f);
        const float mid = y + 34.f, right = k.x + k.w - 48.f;
        char name[40];
        std::snprintf(name, sizeof(name), "move_%s", none ? "empty" : P::TypeSlug(type));
        Own(pen, k, name, k.x, y);
        const auto outlined = [](float size, bool italic) { return Font{ size, 1000, italic, 2.5f, 3.f, 0.f }; };
        const std::string pp = std::to_string(m.pp) + "/" + std::to_string(m.maxPp), word = TR("move.pp", "PP", "PP label, as the game abbreviates it. Max 3");
        const Font big = outlined(27.f, false), small = outlined(18.f, false);
        const float base = mid + 0.329f * big.size, w = P::TextWidth(pp, big);
        pen.Text(pp, right, base, big, none ? Rgb(0xFF, 0xB0, 0xA4) : m.pp * 4 <= m.maxPp ? Amber : White, ink, DZ::Anchor::Baseline, DZ::Align::Right);
        pen.Text(word, right - w - 6.f, base, small, White, ink, DZ::Anchor::Baseline, DZ::Align::Right);
        float x = k.x + 38.f;
        x += pen.TypePill(type, x, y + 19.f, 28.f, 116.f) + 12.f;
        static const char *const cats[3] = { "cat_stat_28", "cat_phys_28", "cat_spec_28" };
        if (m.category <= 2) pen.Slice(cats[m.category], x, y + 23.f);
        x += 42.f;
        Mid(pen, m.name.empty() ? "#" + std::to_string(m.id) : m.name, x, mid, outlined(30.f, true), White, ink, right - w - 22.f - P::TextWidth(word, small) - x, 17.f);
    }

    static void DrawSummary(const Pen &pen, const BattlePanelView &v, const Skin &k)
    {
        const int i = v.cursor;
        if (i < 0 || i >= v.snap->partyCount || i >= 6) return;
        const BattlePartyMon &m = v.snap->party[i];
        const BattleSummary &s = v.snap->summary;
        const bool read = s.slot == i;
        Mon(pen.At(0.f, 76.f - MonY - i * MonStep), v, k, i, 0.f, false, false);

        SummaryRow(pen, k, 202.f, TR("battle_party.type", "Type", "Summary in a battle: row label. Max 14"));
        SummaryRow(pen, k, 266.f, TR("mon.ability", "Ability", "Info row label. Max 14"));
        SummaryRow(pen, k, 330.f, TR("mon.item", "Held item", "Info row label. Max 14"));
        const float x = k.x + 270.f, room = k.w - 290.f;
        const u8 first = read ? s.types[0] : m.type, second = read ? s.types[1] : 0xFF;
        float at = x;
        if (first < 18) at += pen.TypePill(first, at, 215.f, 28.f) + 14.f;
        if (second < 18 && second != first) pen.TypePill(second, at, 215.f, 28.f);
        if (read && !s.ability.empty()) Mid(pen, s.ability, x, 293.f, O2(26.f), White, k.tone.ink, room, 18.f);
        const bool held = !m.item.empty();
        Mid(pen, held ? m.item : std::string(TR("mon.no_item", "No item", "Value when nothing is held. Max 16")), x, 357.f, O2(26.f), held ? White : k.tone.soft, k.tone.ink, room, 18.f);
        if (!read) return;

        for (int n = 0; n < 4; n++) if (s.moves[n].id != 0) SummaryMove(pen, k, s.moves[n], 410.f + n * 84.f);

        const std::string words[5] = { TR("mon.stat.atk", "Attack", "Stat name, stats row. Max 12"), TR("mon.stat.def", "Defense", "Stat name, stats row. Max 12"),
                                       TR("mon.stat.spa", "Sp. Atk", "Stat name, stats row. Max 12"), TR("mon.stat.spd", "Sp. Def", "Stat name, stats row. Max 12"),
                                       TR("mon.stat.spe", "Speed", "Stat name, stats row. Max 12") };
        const float w = (k.w - 4.f * 12.f) / 5.f, r = k.honey ? 26.f : 12.f;
        // One size for the five names.
        float size = 20.f;
        for (const std::string &word : words) size = std::min(size, P::Fit(O2(20.f), word, w - 16.f, 12.f).size);
        for (int n = 0; n < 5; n++)
        {
            const float left = k.x + n * (w + 12.f), cx = left + w / 2.f;
            pen.Fill(left, 766.f, w, 112.f, r, k.honey ? Rgb(4, 40, 60, 0x80) : Rgb(8, 24, 70, 0x6B));
            pen.Ring(left, 766.f, w, 112.f, r, 2.f, Rgb(0xFF, 0xFF, 0xFF, 0x1A));
            pen.Text(words[n], cx, 798.f, O2(size), k.tone.label, k.tone.ink, DZ::Anchor::Mid, DZ::Align::Center);
            pen.Text(s.stats[n] != 0 ? std::to_string(s.stats[n]) : std::string("\xE2\x80\x93"), cx, 842.f, O2(34.f), White, k.tone.ink, DZ::Anchor::Mid, DZ::Align::Center);
        }
    }

    // --- The panel ---

    void DrawBattlePanel(UI::Canvas &canvas, const BattlePanelView &v, const BattlePanelClock &c)
    {
        if (v.snap == nullptr) return;
        DZ::Begin(canvas);
        const Skin &k = SkinOf(v.honey);
        const Pen screen = Pen(canvas).At(-DZ::PictureLeft(), 0.f).Scaled(v.scale, 1920.f, PanelY);
        const float linear = c.still ? 1.f : std::max(0.f, std::min(1.f, c.shown / 0.36f));
        const Pen pen = screen.At(c.still || c.reduced ? 0.f : 260.f * (1.f - Ease(false, c.shown, 0.f, 0.36f)), 0.f).Faded(std::min(1.f, 2.f * linear));
        Own(pen, k, "panel", PanelX, PanelY);
        if (v.kind == BattlePanelView::Bag) DrawBag(pen, v, k, c);
        else if (v.kind == BattlePanelView::Pick) DrawPick(pen, v, k, c);
        else
        {
            // The Summary comes in from the right, the list again from the left.
            const float in = c.still ? 1.f : Ease(false, c.pocket, 0.f, 0.15f);
            const Pen page = pen.At(c.still || c.reduced ? 0.f : 50.f * c.dir * (1.f - in), 0.f).Faded(in);
            if (v.summary)
            {
                DrawSummary(page, v, k);
                Foot(pen, k, "", Back());
            }
            else DrawList(page, v, k, c);
            DrawPopup(screen, v, k, c);
        }
    }

    bool BattlePanelMoving(const BattlePanelClock &c)
    {
        if (c.still) return false;
        return c.shown < 0.54f || c.pick < 0.54f || (c.from >= 0 && c.cursor < Fade) || c.pocket < 0.16f || c.popup < 0.23f;
    }

    // --- Taps ---

    static UI::Rect Spot(float x, float y, float w, float h, float scale)
    {
        return DZ::SpotRect(DZ::PictureRight() + (x - 1920.f) * scale, PanelY + (y - PanelY) * scale, w * scale, h * scale);
    }

    float BattlePanelPitch(float scale) { return RowStep * scale * 240.f / 1080.f; }
    BattlePanelTap BattlePanelHitTest(const BattlePanelView &v, s32 x, s32 y)
    {
        BattlePanelTap t;
        if (v.snap == nullptr) return t;
        const Skin &k = SkinOf(v.honey);
        const auto in = [&](float rx, float ry, float w, float h) {
            const UI::Rect r = Spot(rx, ry, w, h, v.scale);
            return x >= r.x && x < r.Right() && y >= r.y && y < r.Bottom();
        };
        const auto hit = [&t](BattlePanelTap::Kind kind, int i) { t.kind = kind; t.index = i; return t; };
        if (v.kind == BattlePanelView::Party && v.popup >= 0)
        {
            for (int i = 0; i < Options; i++) if (in(OptX, PopY(v.cursor) + 80.f + i * OptStep, OptW, OptH)) return hit(BattlePanelTap::Option, i);
            return t;
        }
        if (v.kind == BattlePanelView::Party && v.summary) return t;
        if (v.kind != BattlePanelView::Bag)
        {
            for (int i = 0; i < v.snap->partyCount && i < 6; i++) if (in(k.x, MonY + i * MonStep, k.w, MonH)) return hit(BattlePanelTap::Row, i);
            return t;
        }
        for (int i = 0; i < BattlePocketCount; i++) if (in(k.x + 64.f + i * k.pocketStep, k.pocketY - 4.f, k.pocket, 84.f)) return hit(BattlePanelTap::Pocket, i);
        for (int r = 0; r < BattleMenu::StyledBagRows && v.top + r < v.snap->bagItemCount; r++)
            if (in(k.x, RowY + r * RowStep, RowW(k), RowH)) return hit(BattlePanelTap::Row, v.top + r);
        return t;
    }

    UI::Rect BattlePanelBox(float scale)
    {
        const UI::Rect r = Spot(PopX - 8.f, PanelY - 8.f, 1920.f - PopX + 8.f, 994.f, scale);
        const s32 l = std::min<s32>(399, std::max<s32>(0, r.x)), end = std::max<s32>(l + 1, std::min<s32>(400, r.Right()));
        return UI::Rect{ l, r.y, end - l, r.h };
    }

    // --- The plates beside it ---

    float BattlePanelSlide(bool open, float since, float from, bool still)
    {
        const float to = open ? 1.f : 0.f;
        return still ? to : from + (to - from) * Hud::K(since, 0.f, open ? 0.36f : 0.25f, Hud::OutCubic);
    }
    // The plates' size and BattleScreen's scaling pivot on the right edge of the picture's middle 1920 px, the panel
    // hangs on the real one: the plates come to stand beside it at every picture width and battle size.
    // (Edge's plates hang on the real edge themselves on a wide picture: BattleScreen.cpp, EdgeDock.)
    float BattlePanelShift(bool honey, float scale, float size)
    {
        const float left = honey ? DZ::PictureLeft() : std::max(0.f, DZ::PictureLeft());
        return std::max(0.f, (honey ? 864.f : 872.f) + left / scale) / size;
    }
    float BattlePanelPlateSize(void) { return DZ::PictureLeft() > 0.5f ? 0.85f : 1.f; }
}
}
