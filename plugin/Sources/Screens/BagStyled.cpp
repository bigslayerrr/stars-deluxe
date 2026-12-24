#include "Screens/BagStyled.hpp"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <string>
#include <vector>

#include "Lang.hpp"
#include "Screens/MenuParts.hpp"
#include "Screens/PartyParts.hpp"
#include "Screens/TmText.hpp"
#include "UI/Design.hpp"
#include "UI/GameAssets.hpp"
#include "UI/PlateKit.hpp"
#include "UI/StyleD.hpp"
#include "UI/Theme.hpp"

namespace OneScreen
{
    namespace DZ = UI::Design;
    namespace P = UI::Plate;
    using namespace MenuParts;
    using UI::Theme::Button;

    PartyLook BagLookFor(UiStyle style, bool slices)
    {
        if (style == UiStyle::Current || !slices) return PartyLook::Current;
        return style == UiStyle::Honeycomb ? PartyLook::Honeycomb : PartyLook::Edge;
    }

    // --- Colours and places (1080p mockup px) ---

    struct Skin
    {
        bool honey;
        float ix, stripX, stripY, step, pocketW, pocketH;   // the panel's content; the pockets
        float cardX, cardW, right;                          // the item card; the content's right edge
        Color ink, label, soft;
        operator const Tone &(void) const { return honey ? HoneyTone : EdgeTone; }
    };
    static const Skin Edge = { false, 648.f, 712.f, 84.f, 98.f, 90.f, 79.f, 1288.f, 584.f, 1872.f,
                               EdgeTone.ink, EdgeTone.label, EdgeTone.soft };
    static const Skin Honey = { true, 640.f, 704.f, 88.f, 90.f, 76.f, 76.f, 1280.f, 552.f, 1832.f,
                                HoneyTone.ink, HoneyTone.label, HoneyTone.soft };
    static const Skin &SkinOf(PartyLook look) { return look == PartyLook::Honeycomb ? Honey : Edge; }

    static const float PartyX = 48.f, PartyY = 246.f, PartyStep = 124.f, PartyW = 520.f, PartyH = 108.f;
    static const float ListY = 262.f, RowStep = 84.f, RowW = 600.f, RowH = 72.f, ListH = 660.f;
    static const float Bottom = 890.f, OptH = 62.f, OptStep = 76.f, HintY = 950.f;
    static const float LevelX = 370.f, LevelY = 180.f, LevelW = 1180.f, LevelH = 720.f, LevelOptW = 340.f;
    static const float SellX = 460.f, SellY = 260.f, SellW = 1000.f, SellH = 560.f, SellOptW = 400.f;
    static const int MostChoices = 3;       // Yes / No, and room for one more

    static const char *const PocketSlugs[BagTabCount] = { "rotom", "med", "items", "tms", "berry", "key", "free", "z" };
    static const char *PocketSlug(int tab) { return PocketSlugs[tab < 0 || tab >= BagTabCount ? 2 : tab]; }
    static int PocketsOf(const BagView &v) { return v.tabs > 0 && v.tabs <= BagTabCount ? v.tabs : BagTabCount - 1; }

    // --- Text ---

    // --- Slices ---

    static void Own(const Pen &pen, const Skin &k, const char *name, float x, float y, float alpha = 1.f)
    {
        char full[48];
        std::snprintf(full, sizeof(full), "%sb_%s", k.honey ? "hc_" : "", name);
        pen.Slice(full, x, y, alpha);
    }
    // A menu entry, `w` wide, gold as strongly as `sel`.
    static void Option(const Pen &pen, const Skin &k, float x, float y, float w, const std::string &text, float sel, bool grey, bool middle)
    {
        Entry(pen, k, k.honey ? "hc_b_opt" : "b_opt", x, y, w, text, k.honey ? 40.f : 46.f, sel, grey, middle);
    }
    // The item's icon (the game's own, 32 x 32 with a clear margin): its middle 24 x 24, `size` wide.
    static void ItemIcon(const Pen &pen, const BagItem &item, float cx, float cy, float size)
    {
        if (item.icon != nullptr) pen.Picture(*item.icon, 24, cx, cy, size);
    }

    // --- What the view says ---

    using TmText::TmInfo;
    using TmText::TmNumber;     // "TM43" / "MT43"; a long one (Korean, Chinese) keeps its number only
    static TmInfo TmOf(u16 item) { return TmText::TmMoveInfo(BagTmMove(item)); }
    static std::string NameOf(const BagView &v, int i)
    {
        return i < (int)v.names.size() && !v.names[i].empty() ? v.names[i] : "#" + std::to_string(v.items[i].id);
    }
    static bool Counted(const BagView &v) { return v.tab != BagTabFind("tms") && v.tab != BagTabFind("key_items"); }
    static const BagItem *Chosen(const BagView &v) { return v.cursor >= 0 && v.cursor < (int)v.items.size() ? &v.items[v.cursor] : nullptr; }
    static bool Picking(const BagView &v) { return v.ask == BagAsk::Use || v.ask == BagAsk::Give || v.ask == BagAsk::Teach; }
    static bool Asking(const BagView &v) { return v.mode == BagMode::Menu && !v.commands.empty() && !v.card.on && !v.sell.on; }

    bool BagHealsHp(u16 item)
    {
        switch (item)
        {
        case 17: case 23: case 24: case 25: case 26:            // Potion, Full Restore, Max, Hyper, Super Potion
        case 30: case 31: case 32: case 33: case 34: case 35:   // Fresh Water, Soda Pop, Lemonade, Moomoo Milk, Energy Powder, Root
        case 43: case 134: case 155: case 158:                  // Berry Juice, Sweet Heart, Oran, Sitrus Berry
            return true;
        }
        return false;
    }

    bool BagAbleYes(const std::string &word)
    {
        std::string low;
        for (unsigned char c : word) if (c != ' ' || !low.empty()) low += (char)(c < 0x80 ? std::tolower(c) : c);
        // Spanish opens with an inverted mark.
        if (low.compare(0, 2, "\xC2\xA1") == 0) low.erase(0, 2);
        for (const char *no : { "un", "no", "in", "im", "ni" }) if (low.compare(0, 2, no) == 0) return false;
        // Already known: nothing to do there either.
        std::string known;
        for (unsigned char c : std::string(TR("bag.learned", "Learned", "Party column on a TM: already knows it. Max 10"))) known += (char)(c < 0x80 ? std::tolower(c) : c);
        return low.compare(0, known.size(), known) != 0 && low.compare(0, 7, "learned") != 0;
    }

    // --- Words ---

    static std::string Question(const BagView &v)
    {
        switch (v.ask)
        {
        case BagAsk::Do:     return TR("bag.ask.do", "What to do with it", "Heading over the item menu. Max 24");
        case BagAsk::Switch: return TR("bag.ask.switch", "Would you like to switch the two items?", "Bag question, Yes / No: the Pok\xC3\xA9mon already holds something. Max 46");
        case BagAsk::Use:    return TR("bag.ask.use", "Use it on which Pok\xC3\xA9mon?", "Bag question over the party. Max 36");
        case BagAsk::Give:   return TR("bag.ask.give", "Give it to which Pok\xC3\xA9mon?", "Bag question over the party. Max 36");
        case BagAsk::Teach:  return TR("bag.ask.teach", "Teach it to which Pok\xC3\xA9mon?", "Bag question over the party, for a TM. Max 36");
        case BagAsk::YesNo:
        {
            const BagItem *item = Chosen(v);
            return Lang::Fill(TR("bag.ask.yes_no", "{item}: Yes or No?", "Bag question whose text is on the game's own screen; {item} an item. Max 34"),
                              { { "item", item != nullptr ? NameOf(v, v.cursor) : std::string() } });
        }
        case BagAsk::None:   break;
        }
        return "";
    }

    std::string BagUnreadSay(u8 command)
    {
        return Filled(TR("bag.unread", "{command}: use the bottom screen (L+R)", "Bag message; {command} a menu entry, L+R the buttons. Max 60"), { { "command", BagCommandWord(command) } });
    }
    std::string BagFailedSay(void)
    {
        return TR("bag.failed", "That didn't work: use the bottom screen (L+R)", "Bag message; L+R are the buttons. Max 60");
    }

    std::string BagResultSay(const BagResult &r, bool &ok)
    {
        ok = true;
        const std::string &item = r.item, &mon = r.mon;
        switch (r.command)
        {
        case BagCommand::FreeSpace:
            return Filled(TR("bag.result.free", "{item} moved to the Free Space", "Bag message; {item} an item. Max 50"), { { "item", item } });
        case BagCommand::ReturnToPocket:
            return Filled(TR("bag.result.return", "{item} returned to its pocket", "Bag message; {item} an item. Max 50"), { { "item", item } });
        case BagCommand::On:
            return Filled(TR("bag.result.on", "{item} turned on", "Bag message; {item} a Key Item. Max 50"), { { "item", item } });
        case BagCommand::Off:
            return Filled(TR("bag.result.off", "{item} turned off", "Bag message; {item} a Key Item. Max 50"), { { "item", item } });
        case BagCommand::Give:
            if (!r.picked) return "";
            if (r.holdsItem && !r.heldBefore.empty())
                return Filled(TR("bag.result.swapped", "{mon} now holds {item}. {old} is back in the Bag.", "Bag message; {mon} a Pok\xC3\xA9mon, {item} and {old} items. Max 70"),
                              { { "mon", mon }, { "item", item }, { "old", r.heldBefore } });
            if (r.holdsItem)
                return Filled(TR("bag.result.holds", "{mon} now holds {item}", "Bag message; {mon} a Pok\xC3\xA9mon, {item} an item. Max 50"), { { "mon", mon }, { "item", item } });
            ok = false;
            if (r.heldAfter.empty())
                return Filled(TR("bag.result.nothing", "{mon} still holds nothing", "Bag message; {mon} a Pok\xC3\xA9mon. Max 50"), { { "mon", mon } });
            return Filled(TR("bag.result.still", "{mon} still holds {item}", "Bag message; {mon} a Pok\xC3\xA9mon, {item} an item. Max 50"), { { "mon", mon }, { "item", r.heldAfter } });
        case BagCommand::Use:
            break;
        default:
            return "";
        }
        const bool used = r.countAfter < r.countBefore;
        if (!r.picked)
        {
            ok = used;
            return used ? Filled(TR("bag.result.used", "Used {item}", "Bag message; {item} an item. Max 50"), { { "item", item } })
                        : Filled(TR("bag.result.not_used", "{item} wasn't used", "Bag message; {item} an item. Max 50"), { { "item", item } });
        }
        if (r.speciesAfter != r.speciesBefore)
            return r.speciesName.empty()
                ? Filled(TR("bag.result.evolved", "{mon} evolved!", "Bag message; {mon} a Pok\xC3\xA9mon. Max 50"), { { "mon", mon } })
                : Filled(TR("bag.result.evolved_into", "{mon} evolved into {species}!", "Bag message; {mon} a nickname, {species} what it is now. Max 50"), { { "mon", mon }, { "species", r.speciesName } });
        std::string text;
        const auto add = [&text](const std::string &part) { text += (text.empty() ? "" : " ") + part; };
        const bool levelled = r.levelAfter > r.levelBefore;
        if (levelled)
            add(Filled(TR("bag.level.grew", "{mon} grew to Lv. {level}!", "Level-up card and Bag message; {mon} a Pok\xC3\xA9mon, {level} a number. Max 42"),
                       { { "mon", mon }, { "level", std::to_string(r.levelAfter) } }));
        for (const std::string &move : r.learned)
            add(Filled(TR("bag.result.learned", "{mon} learned {move}!", "Bag message; {mon} a Pok\xC3\xA9mon, {move} a move. Max 50"), { { "mon", mon }, { "move", move } }));
        if (r.hpAfter > r.hpBefore && !levelled)
            add(Filled(TR("bag.result.hp", "{mon} recovered {hp} HP!", "Bag message; {mon} a Pok\xC3\xA9mon, {hp} a number. Max 50"),
                       { { "mon", mon }, { "hp", std::to_string(r.hpAfter - r.hpBefore) } }));
        if (r.ppAfter > r.ppBefore)
            add(Filled(TR("bag.result.pp", "{mon}'s PP was restored!", "Bag message; {mon} a Pok\xC3\xA9mon. Max 50"), { { "mon", mon } }));
        if (!text.empty()) return text;
        ok = false;
        if (r.kind == BagItemKind::Tm)
            return Filled(TR("bag.result.not_learned", "{mon} did not learn the move", "Bag message, after a TM; {mon} a Pok\xC3\xA9mon. Max 50"), { { "mon", mon } });
        if (!used)
            return Filled(TR("bag.result.no_effect", "{item} had no effect on {mon}", "Bag message; {item} an item, {mon} a Pok\xC3\xA9mon. Max 50"), { { "item", item }, { "mon", mon } });
        ok = true;
        return Filled(TR("bag.result.used_on", "Used {item} on {mon}", "Bag message; {item} an item, {mon} a Pok\xC3\xA9mon. Max 50"), { { "item", item }, { "mon", mon } });
    }

    // --- Motion ---

    static const float HpTime = 0.7f, SayTime = 0.25f, CardIn = 0.05f + In, GainsIn = 0.35f + 0.05f * 5 + 0.2f, MenuIn = 0.35f;

    static float Tw(const BagClock &c, float t, float from, float length) { return Ease(c.still, t, from, length); }
    static Pen Enter(const Pen &pen, const BagClock &c, float t, float delay, float dx, float dy) { return Arrive(pen, c.still, t, delay, dx, dy); }
    static float Weight(const BagClock &c, const BagClock::Move &m, int i, int to) { return MenuParts::Weight(c.still, m.t, m.from, i, to); }

    bool BagStyledMoving(PartyLook look, const BagClock &c)
    {
        if (look == PartyLook::Current) return false;
        if (RestMoving(c.rest, c.still)) return true;
        if (c.still) return false;
        const auto moves = [](const BagClock::Move &m) { return m.from >= 0 && m.t < Fade; };
        return c.shown < 0.35f + In || moves(c.cursor) || moves(c.menu) || moves(c.pick) || c.out < Fade || c.in < Fade || c.asked < MenuIn
            || c.hp < HpTime || c.say < HpTime + SayTime || c.card < std::max(CardIn, GainsIn);
    }

    // --- The chips under the list, and on the cards ---

    struct Chips
    {
        struct One { Button button; std::string label; float x, w; } one[2];
        int count = 0;
        float y = HintY;
        bool dim = false;
    };
    static std::string OkWord(void) { return TR("prompt.ok", "OK", "Button hint beside A: go on. Max 10"); }
    static Chips ChipsOf(const BagView &v)
    {
        const Skin &k = SkinOf(v.look);
        Chips c;
        const auto add = [&c](Button b, const std::string &label) { c.one[c.count++] = { b, label, 0.f, P::ChipWidth(label) }; };
        if (v.card.on)
        {
            c.y = LevelY + LevelH - 76.f;
            if (!v.card.choices.empty()) return c;
            // The game's own presses: its message, the gains, the totals.
            add(Button::A, v.card.presses >= 2 ? OkWord() : std::string(TR("prompt.next", "Next", "Button hint beside A: the next page. Max 10")));
            c.one[0].x = LevelX + LevelW - 48.f - c.one[0].w;
            return c;
        }
        if (v.sell.on)
        {
            c.y = SellY + SellH - 76.f;
            if (!v.sell.amount.empty())
            {
                add(Button::A, TR("bag.sell", "Sell", "Button hint beside A: sell this many. Max 10"));
                add(Button::B, PartyWord("Back"));
            }
            else
                add(Button::A, v.sell.choices.empty() ? OkWord() : PartyWord("Choose"));
            float right = SellX + SellW - 48.f;
            for (int i = c.count - 1; i >= 0; i--)
            {
                c.one[i].x = right - c.one[i].w;
                right = c.one[i].x - 14.f;
            }
            return c;
        }
        const bool list = !Asking(v) && !Picking(v);
        if (!list || (!v.items.empty() && !v.turning)) add(Button::A, list ? PartyWord("Choose") : OkWord());
        add(Button::B, PartyWord(list ? "Close" : "Back"));
        c.dim = v.busy && v.wantTab < 0;
        float x = k.ix;
        for (int i = 0; i < c.count; i++) { c.one[i].x = x; x += c.one[i].w + 14.f; }
        return c;
    }
    static void DrawChips(const Pen &pen, const BagView &v)
    {
        const Chips c = ChipsOf(v);
        const Pen at = c.dim ? pen.Faded(0.4f) : pen;
        for (int i = 0; i < c.count; i++) at.Chip(c.one[i].x, c.y, c.one[i].button, c.one[i].label);
    }

    // --- The parts ---

    static void Panel(const Pen &pen, const Skin &k)
    {
        const float w = k.honey ? 1272.f : 1320.f, bottom = 54.f + 972.f;
        SidePanel(pen, k, "b_panel", 600.f, 54.f, w);
        Flower(pen, k, "line_left", 600.f, bottom - 440.f);
        Flower(pen, k, "cluster", k.honey ? 600.f + w - 376.f : 1520.f + DZ::Side(), bottom - 274.f);
    }

    static float ChipY(const Skin &k) { return k.honey ? 103.f : 101.f; }
    static float StripRight(const BagView &v, const Skin &k) { return k.stripX + PocketsOf(v) * k.step; }
    static void Pockets(const Pen &pen, const BagView &v, const Skin &k)
    {
        const int shown = v.wantTab >= 0 ? v.wantTab : v.tab;
        pen.Chip(k.ix, ChipY(k), Button::L, "");
        for (int i = 0; i < PocketsOf(v); i++)
        {
            char name[32];
            std::snprintf(name, sizeof(name), "pocket_%s%s", PocketSlug(i), i == shown ? "_on_sel" : "");
            Own(pen, k, name, k.stripX + i * k.step, k.stripY - (i == shown ? 4.f : 0.f));
        }
        const float right = StripRight(v, k);
        pen.Chip(right, ChipY(k), Button::R, "");
        if (shown < 0) return;
        const std::string name = BagTabLabel(shown);
        const float room = k.right - right - 68.f, mid = k.honey ? 126.f : 124.f;
        const P::Wrapped w = P::FitWrap(O3(38.f), name, room, 26.f, 24.f);
        if (w.line[1].empty())
            pen.Text(w.line[0], k.right, mid, w.font, White, k.ink, DZ::Anchor::Mid, DZ::Align::Right);
        else
            for (int i = 0; i < 2; i++)
                pen.Text(w.line[i], k.right, mid + (i == 0 ? -0.5f : 0.5f) * 1.1f * w.font.size, w.font, White, k.ink, DZ::Anchor::Mid, DZ::Align::Right);
    }

    // One list row, gold as strongly as `sel`; `halo`: the cursor's own, else the chosen row's.
    static void Row(const Pen &pen, const BagView &v, const Skin &k, int i, float y, float sel, bool halo)
    {
        const BagItem &item = v.items[i];
        const float x = k.ix, mid = y + 36.f;
        const bool gold = sel >= 0.5f;
        const Color c = gold ? k.ink : White;
        Own(pen, k, "row", x, y);
        if (sel > 0.f)
        {
            Own(pen, k, halo ? "row_gold_sel" : "row_gold", x, y, sel);
            if (halo) Bloom(pen, k, 60, x + 1.f, mid, sel);
        }
        char name[40];
        const float left = x + 96.f;
        float right = x + 560.f;
        const TmInfo tm = TmOf(item.id);
        if (tm.move != 0)
        {
            std::snprintf(name, sizeof(name), "b_tm_%s_46", P::TypeSlug(tm.info.type));
            pen.Slice(name, x + 30.f, y + 13.f);
            right -= P::TypePillWidth(tm.info.type, 28.f);
            pen.TypePill(tm.info.type, right, y + 22.f, 28.f);
            right -= 14.f;
        }
        else
        {
            std::snprintf(name, sizeof(name), "b_token_%s_46", PocketSlug(v.tab));
            pen.Slice(name, x + 30.f, y + 13.f);
            ItemIcon(pen, item, x + 53.f, mid, 36.f);
            if (Counted(v))
            {
                const std::string n = std::to_string(item.count);
                const Font big = Bare(O2(26.f), gold), small = Bare(O2(24.f), gold);
                const float base = mid + 0.329f * 26.f, w = P::TextWidth(n, big);
                pen.Text(n, right, base, big, c, k.ink, DZ::Anchor::Baseline, DZ::Align::Right);
                pen.Text("\xC3\x97", right - w, base, small, c, k.ink, DZ::Anchor::Baseline, DZ::Align::Right);
                right -= w + P::TextWidth("\xC3\x97", small) + 14.f;
            }
        }
        if (item.isNew)
        {
            const std::string word = TR("bag.new", "NEW", "Badge on a newly found item, capitals. Max 6");
            const float w = P::TextWidth(word, Flat(15.f)) + 20.f;
            pen.H3("b_new_26", right - w, y + 23.f, w, 17.f, 17.f);
            pen.Text(word, right - w / 2.f, mid, Flat(15.f), White, k.ink, DZ::Anchor::Mid, DZ::Align::Center);
            right -= w + 14.f;
        }
        if (tm.move == 0)
        {
            Mid(pen, NameOf(v, i), left, mid, Bare(O2(28.f), gold), c, k.ink, right - left, 20.f);
            return;
        }
        // The number and the move shrink together.
        const std::string number = TmNumber(NameOf(v, i));
        Font big = Bare(O2(28.f), gold), small = big;
        small.size = 22.f;
        TmText::TmShrink(number, tm.name, big, small, right - left, 12.f);
        const float base = mid + 0.329f * big.size;
        pen.Text(number, left, base, small, gold ? k.ink : k.soft, k.ink, DZ::Anchor::Baseline);
        pen.Text(tm.name, left + P::TextWidth(number, small) + 12.f, base, big, c, k.ink, DZ::Anchor::Baseline);
    }

    // The list. `halo`: the cursor is here (else a menu or the party has it).
    static void List(const Pen &pen, const BagView &v, const Skin &k, const BagClock &clock, bool halo)
    {
        const int n = (int)v.items.size(), rows = std::max(0, std::min(BagStyledRows, n - v.top));
        if (rows < 5)
            Flower(pen, k, "spray", k.ix + 80.f, rows == 0 ? ListY + 200.f : ListY + rows * RowStep + (ListH - rows * RowStep) / 2.f - 150.f);
        if (n == 0)
        {
            if (v.tab < 0) return;
            const Flow f = Wrap(O2(30.f), TR("bag.empty", "Nothing in this pocket", "Bag list when the open pocket is empty. Max 40"), RowW - 40.f, 2, 1.2f, 24.f);
            for (size_t i = 0; i < f.lines.size(); i++)
                pen.Text(f.lines[i], k.ix + RowW / 2.f, ListY + 120.f + f.pitch * ((float)i + 0.5f) - f.Height() / 2.f, f.font, k.soft, k.ink, DZ::Anchor::Mid, DZ::Align::Center);
            if (v.extra)
            {
                // In the spray, a small bloom beside it.
                pen.Slice("rest_c", k.ix + RowW / 2.f - 105.f, ListY + 268.f);
                Bloom(pen, k, 60, k.ix + RowW / 2.f + 58.f, ListY + 316.f, 1.f);
            }
            return;
        }
        Mid(pen, std::to_string(v.cursor + 1) + " / " + std::to_string(n), k.ix, 230.f, LabelFont(), k.label, k.ink);
        for (int r = 0; r < rows; r++)
        {
            const float sel = Weight(clock, clock.cursor, v.top + r, v.cursor);
            Row(pen, v, k, v.top + r, ListY + r * RowStep, v.walkPulse && v.top + r == v.cursor ? sel * 0.55f : sel, halo);
        }
        if (n > BagStyledRows)
        {
            const float h = std::max(48.f, ListH * BagStyledRows / n), at = (ListH - h) * v.top / (float)(n - BagStyledRows);
            pen.Fill(k.ix + 614.f, ListY, 8.f, ListH, 4.f, Rgb(0, 0, 0, 0x40));
            pen.Fill(k.ix + 614.f, ListY + at, 8.f, h, 4.f, Rgb(0xFF, 0xFF, 0xFF, 0xCC));
        }
    }

    static Color HpColour(float frac) { return frac > 0.5f ? Rgb(0x38, 0xD0, 0x58) : frac > 0.2f ? Rgb(0xFF, 0xC2, 0x1E) : Rgb(0xF2, 0x57, 0x5E); }

    static void Plate(const Pen &screen, const BagMon &m, const Skin &k, int i, float sel, const BagClock &clock)
    {
        const Pen pen = screen.At(PartyX, PartyY + PartyStep * i);
        const bool gold = sel >= 0.5f, known = m.name != "?" || m.maxHp > 0;
        const Color c = gold ? k.ink : White;
        const float right = 490.f, text = 114.f;
        Own(pen, k, "party", 0.f, 0.f);
        if (sel > 0.f)
        {
            Own(pen, k, "party_gold_sel", 0.f, 0.f, sel);
            Bloom(pen, k, 40, 5.f, 7.f, sel);
        }
        const bool fainted = !m.egg && known && m.maxHp > 0 && m.hp <= 0;
        char name[40];
        std::snprintf(name, sizeof(name), "mon_%s_84", fainted ? "fainted" : m.egg ? "normal" : P::TypeSlug(m.types[0]));
        Own(pen, k, name, 14.f, 12.f);
        if (m.iconReady) pen.Icon(m.icon, 56.f, k.honey ? 52.f : 54.f, 54.f, fainted);
        if (m.egg)
        {
            Mid(pen, TR("mon.egg", "Egg", "Name shown for an Egg. Max 10"), text, 54.f, Bare(O2(30.f), gold), c, k.ink, right - text, 18.f);
            return;
        }
        if (!known)
        {
            Mid(pen, m.name, text, 54.f, Bare(O2(30.f), gold), c, k.ink);
            return;
        }
        if (!m.held.empty()) pen.Slice("p_itembadge_34", 70.f, 66.f);
        // Name, gender, status.
        float end = right;
        PartyMonView as;
        as.valid = true;
        as.hp = (u16)std::max(0, m.hp);
        as.maxHp = (u16)std::max(1, m.maxHp);
        as.status = m.status;
        const PartyParts::StatusLook st = PartyParts::StatusOf(as);
        if (!st.word.empty())
        {
            const float w = P::StatusPillWidth(st.word);
            pen.StatusPill(st.word, right - w, 18.f, st.fill);
            end -= w + 14.f;
        }
        const bool sexed = m.gender < 2;
        const float w = Mid(pen, m.name, text, 33.f, Bare(O2(28.f), gold), c, k.ink, end - text - (sexed ? 36.f : 0.f), 14.f);
        if (sexed) pen.Slice(m.gender == 0 ? "gender_male_26" : "gender_female_26", text + w + 8.f, 20.f);
        // What the item is about: the level, whether it works, or HP.
        if (m.showLevel)
        {
            pen.Level((u8)m.level, right, 76.f - 16.f, Bare(O2(32.f), gold), 20.f, gold ? k.ink : Gold, c, k.ink);
            return;
        }
        Mid(pen, Filled(TR("mon.level", "Lv. {level}", "Level on plates and cards; {level} a number. Max 8"), { { "level", std::to_string(m.level) } }),
            text, 76.f, Bare(O2(20.f), gold), c, k.ink, 84.f, 15.f);
        if (!m.able.empty())
        {
            const bool yes = BagAbleYes(m.able);
            const Font f = P::Fit(Flat(19.f), m.able, 230.f, 13.f);
            const float pw = P::TextWidth(m.able, f) + 32.f;
            pen.H3(yes ? "b_able_34" : "b_unable_34", right - pw, 59.f, pw, 21.f, 21.f);
            pen.Text(m.able, right - pw / 2.f, 76.f, f, yes ? k.ink : White, k.ink, DZ::Anchor::Mid, DZ::Align::Center);
            return;
        }
        const float q = Tw(clock, clock.hp, 0.f, HpTime);
        const float hp = q < 1.f && i < 6 ? clock.hpFrom[i] + (m.hp - clock.hpFrom[i]) * q : (float)m.hp;
        const float frac = m.maxHp > 0 ? std::max(0.f, std::min(1.f, hp / m.maxHp)) : 0.f;
        pen.Gauge(206.f, 66.f, 144.f, 20.f, frac, k.honey ? P::Look::Honeycomb : P::Look::Edge);
        const int shown = (int)std::lround(hp);
        Mid(pen, shown <= 0 ? std::string(TR("mon.fainted", "Fainted", "Status instead of HP. Max 12")) : std::to_string(shown) + "/" + std::to_string(m.maxHp),
            right, 76.f, Bare(O2(22.f), gold), c, k.ink, 128.f, 15.f, DZ::Align::Right);
    }

    static void Party(const Pen &screen, const BagView &v, const Skin &k, const BagClock &clock)
    {
        if (!v.party.empty())
            Label(Enter(screen, clock, clock.shown, 0.13f, -140.f, 0.f), k, TR("bag.party", "Your party", "Heading over the party beside the Bag. Max 20"), PartyX, 222.f, PartyW);
        const bool picking = Picking(v);
        for (int i = 0; i < (int)v.party.size() && i < 6; i++)
            Plate(Enter(screen, clock, clock.shown, 0.13f + 0.03f * i, -140.f, 0.f), v.party[i], k, i, picking ? Weight(clock, clock.pick, i, v.partyCursor) : 0.f, clock);
    }

    // --- The item card ---

    static void TmFacts(const Pen &pen, const Skin &k, const TmInfo &tm, float x, float w, float top)
    {
        static const char *const cats[3] = { "cat_stat_28", "cat_phys_28", "cat_spec_28" };
        const int cat = tm.info.category < 3 ? tm.info.category : 0;
        const std::string dash = "\xE2\x80\x93";
        const std::string words[3] = { TR("move.category", "Category", "Move detail label. Max 12"), TR("move.power", "Power", "Move detail label. Max 12"),
                                       TR("move.accuracy", "Accuracy", "Move detail label. Max 12") };
        const std::string values[3] = {
            cat == 1 ? TR("move.cat.physical", "Physical", "Move category. Max 10") : cat == 2 ? TR("move.cat.special", "Special", "Move category. Max 10")
                     : TR("move.cat.status", "Status", "Move category. Max 10"),
            tm.info.power > 1 ? std::to_string(tm.info.power) : dash,
            tm.info.accuracy > 0 && tm.info.accuracy <= 100 ? std::to_string(tm.info.accuracy) : dash };
        for (int i = 0; i < 3; i++)
        {
            const float y = top + 64.f * i;
            InfoRow(pen, k, x, y, w, 56.f);
            Label(pen, k, words[i], x + 20.f, y + 28.f, 180.f, 20.f, 15.f);
            if (i == 0) pen.Slice(cats[cat], x + 214.f, y + 18.f);
            Mid(pen, values[i], x + (i == 0 ? 254.f : 214.f), y + 28.f, O2(25.f), White, k.ink, w - 270.f, 18.f);
        }
    }

    static void WhoNeedsIt(const Pen &pen, const Skin &k, const BagView &v, float x, float w, float top)
    {
        Label(pen, k, TR("bag.card.needs", "Who needs it", "Item card section label for medicine. Max 20"), x, top + 10.f, w);
        std::vector<const BagMon *> hurt;
        for (const BagMon &m : v.party) if (!m.egg && m.hp > 0 && m.hp < m.maxHp) hurt.push_back(&m);
        std::stable_sort(hurt.begin(), hurt.end(), [](const BagMon *a, const BagMon *b) { return a->hp * b->maxHp < b->hp * a->maxHp; });
        if (hurt.size() > 3) hurt.resize(3);
        const Font f = O2(23.f);
        if (hurt.empty())
        {
            InfoRow(pen, k, x, top + 36.f, w, 42.f);
            Mid(pen, TR("bag.card.nobody", "Nobody needs it right now", "Item card, medicine nobody in the party needs. Max 28"), x + 20.f, top + 57.f, f, White, k.ink, w - 40.f, 17.f);
        }
        for (size_t i = 0; i < hurt.size(); i++)
        {
            const float y = top + 36.f + 50.f * i;
            const std::string hp = std::to_string(hurt[i]->hp) + "/" + std::to_string(hurt[i]->maxHp);
            InfoRow(pen, k, x, y, w, 42.f);
            Mid(pen, hp, x + w - 20.f, y + 21.f, f, HpColour((float)hurt[i]->hp / hurt[i]->maxHp), k.ink, 0.f, 0.f, DZ::Align::Right);
            Mid(pen, hurt[i]->name, x + 20.f, y + 21.f, f, White, k.ink, w - 40.f - P::TextWidth(hp, f) - 14.f, 18.f);
        }
    }

    // What just happened: a tick and the line, or in gold what to do instead.
    static void Say(const Pen &pen, const Skin &k, const BagView &v, const BagClock &clock, float x, float w, float top)
    {
        // After the HP bar has run, when it does.
        const float wait = !clock.still && clock.hp < HpTime + SayTime ? HpTime : 0.f;
        const Pen at = pen.Faded(Tw(clock, clock.say, wait, SayTime));
        const float in = v.sayOk ? 44.f : 0.f;
        const Flow f = Wrap(O2(26.f), UI::Theme::FormatPanelHint(v.say), w - in, 3, 1.25f, 20.f, 100.f);
        if (v.sayOk) at.SliceD("tick_done_30", x, top + 1.f);
        Put(at, f, x + in, top, v.sayOk ? White : Gold, k.ink);
    }

    static Font AskFont(void) { return O2(22.f); }
    static float MenuTop(int entries) { return Bottom - entries * OptStep + 14.f; }

    static void ItemCard(const Pen &pen, const BagView &v, const Skin &k, const BagClock &clock)
    {
        const BagItem *item = Chosen(v);
        if (item == nullptr) return;
        const float y = ListY, x = k.cardX + 32.f, w = k.cardW - 64.f;
        Own(pen, k, "card", k.cardX, y);
        Flower(pen, k, "line_right", k.cardX + k.cardW - 330.f, y + ListH - 300.f);
        const TmInfo tm = TmOf(item->id);
        char name[40];
        if (tm.move != 0) std::snprintf(name, sizeof(name), "b_tm_%s_120", P::TypeSlug(tm.info.type));
        else std::snprintf(name, sizeof(name), "b_token_%s_120", PocketSlug(v.tab));
        pen.Slice(name, x, y + 34.f);
        if (tm.move == 0) ItemIcon(pen, *item, x + 60.f, y + 94.f, 96.f);
        const std::string label = NameOf(v, v.cursor);
        const float tx = k.cardX + 180.f, tw = k.cardW - 212.f;
        Mid(pen, tm.move != 0 ? tm.name : label, tx, y + 76.f, O2(36.f, true), White, k.ink, tw, 22.f);
        if (tm.move != 0)
        {
            const std::string number = TmNumber(label);
            const float after = Mid(pen, number, tx, y + 118.f, O2(22.f), White, k.ink);
            pen.TypePill(tm.info.type, tx + after + 12.f, y + 104.f, 28.f);
        }
        else
            Mid(pen, Counted(v) ? Filled(TR("bag.card.count", "In the Bag: \xC3\x97{count}", "Item card; {count} a number. Max 26"), { { "count", std::to_string(item->count) } })
                                : std::string(BagTabLabel(v.tab)), tx, y + 118.f, O2(22.f), White, k.ink, tw, 17.f);

        // The block at the bottom; `top`: where it starts, for the description's room.
        float top = 0.f;
        bool cut = false;
        if (Asking(v))
        {
            const int n = (int)v.commands.size();
            const bool words = v.ask == BagAsk::Do && v.say.empty();
            const std::string title = !v.say.empty() ? UI::Theme::FormatPanelHint(v.say) : words ? UI::Theme::Upper(Question(v)) : Question(v);
            const Flow t = Wrap(words ? LabelFont() : AskFont(), title, w, 2, 1.15f, 16.f);
            top = MenuTop(n) - 14.f - t.Height();
            cut = true;
            Put(pen, t, x, top, v.say.empty() ? k.label : Gold, k.ink);
            for (int i = 0; i < n; i++)
            {
                const float p = Tw(clock, clock.asked, 0.03f * i, 0.2f);
                Option(pen.At(0.f, 24.f * (1.f - p)).Faded(p), k, x, MenuTop(n) + OptStep * i, w, BagCommandWord(v.commands[i]),
                       Weight(clock, clock.menu, i, v.menuCursor), !BagEntryEnabled(v.commands, i), false);
            }
        }
        else if (Picking(v))
        {
            const bool facts = tm.move != 0 && v.say.empty();
            top = Bottom - (facts ? 256.f : 160.f);
            cut = facts;
            Put(pen, Wrap(AskFont(), Question(v), w, 2, 1.15f, 18.f), x, top, k.label, k.ink);
            if (facts) TmFacts(pen, k, tm, x, w, Bottom - 184.f);
            else if (!v.say.empty()) Say(pen, k, v, clock, x, w, top + 64.f);
        }
        else if (!v.say.empty())
        {
            top = Bottom - 100.f;
            Say(pen, k, v, clock, x, w, top);
        }
        else if (tm.move != 0)
        {
            top = Bottom - 184.f;
            TmFacts(pen, k, tm, x, w, top);
        }
        else if (BagHealsHp(item->id) && !v.party.empty() && !v.working)
        {
            top = Bottom - 178.f;
            WhoNeedsIt(pen, k, v, x, w, top);
        }
        const float room = (top > 0.f ? top - 20.f : Bottom) - (y + 172.f);
        if (room >= 27.f)
            Put(pen, Wrap(Flat(25.f, 800), v.description, w, 12, 1.35f, 20.f, room, cut), x, y + 172.f, White, k.ink);
    }

    // --- The cards over everything ---

    // The game's lines: on one line if they fit, else on two around `mid`.
    static void Heading(const Pen &pen, const Skin &k, const std::string &one, const std::string &two, float cx, float mid, float room, float size, float least)
    {
        const std::string all = two.empty() ? one : one + " " + two;
        const P::Wrapped w = P::FitWrap(O3(size), all, room, least, least);
        if (w.line[1].empty())
            pen.Text(w.line[0], cx, mid, w.font, White, k.ink, DZ::Anchor::Mid, DZ::Align::Center);
        else
            for (int i = 0; i < 2; i++)
                pen.Text(w.line[i], cx, mid + (i == 0 ? -0.6f : 0.6f) * w.font.size, w.font, White, k.ink, DZ::Anchor::Mid, DZ::Align::Center);
    }

    static float LevelOptX(int n, int i) { return LevelX + (LevelW - n * LevelOptW - (n - 1) * 32.f) / 2.f + i * (LevelOptW + 32.f); }
    static float SellOptY(int i) { return SellY + 220.f + OptStep * i; }

    static void LevelCard(const Pen &screen, const BagView &v, const Skin &k, const BagClock &clock)
    {
        const BagLevelCard &c = v.card;
        const Pen pen = Enter(screen, clock, clock.card, 0.05f, 0.f, 60.f);
        Own(pen, k, "level", LevelX, LevelY);
        Flower(pen, k, "corner", LevelX + LevelW - 68.f, LevelY - 58.f);
        const std::string grew = Filled(TR("bag.level.grew", "{mon} grew to Lv. {level}!", "Level-up card and Bag message; {mon} a Pok\xC3\xA9mon, {level} a number. Max 42"),
                                        { { "mon", c.name }, { "level", std::to_string(c.levelAfter) } });
        Heading(pen, k, c.line1.empty() ? grew : c.line1, c.line1.empty() ? std::string() : c.line2, 960.f, 242.f, LevelW - 120.f, 38.f, 26.f);
        const BagMon *mon = v.partyCursor >= 0 && v.partyCursor < (int)v.party.size() ? &v.party[v.partyCursor] : nullptr;
        char name[40];
        std::snprintf(name, sizeof(name), "mon_%s_250", P::TypeSlug(mon != nullptr ? mon->types[0] : 0));
        Own(pen, k, name, 440.f, 310.f);
        if (mon != nullptr && mon->iconReady) pen.Icon(mon->icon, 565.f, k.honey ? 432.f : 435.f, 165.f, false);
        const Font big = O3(60.f, false);
        const float w = Pen::LevelWidth(c.levelAfter, big, 34.f);
        pen.Level(c.levelAfter, 565.f + w / 2.f, 602.f, big, 34.f, Gold, White, k.ink);
        Mid(pen, Filled(TR("bag.level.from", "from Lv. {level}", "Level-up card, under the new level; {level} the old one. Max 18"), { { "level", std::to_string(c.levelBefore) } }),
            565.f, 688.f, O2(22.f), k.soft, k.ink, 300.f, 16.f, DZ::Align::Center);
        const std::string stats[6] = { TR("mon.hp", "HP", "HP label, as the game abbreviates it. Max 3"), TR("mon.stat.atk", "Attack", "Stat name, stats row. Max 12"),
                                       TR("mon.stat.def", "Defense", "Stat name, stats row. Max 12"), TR("mon.stat.spa", "Sp. Atk", "Stat name, stats row. Max 12"),
                                       TR("mon.stat.spd", "Sp. Def", "Stat name, stats row. Max 12"), TR("mon.stat.spe", "Speed", "Stat name, stats row. Max 12") };
        for (int i = 0; i < 6; i++)
        {
            const float y = 310.f + 64.f * i;
            InfoRow(pen, k, 770.f, y, 720.f, 54.f);
            Label(pen, k, stats[i], 794.f, y + 27.f, 330.f, 22.f, 17.f);
            Mid(pen, std::to_string(c.after[i]), 1340.f, y + 27.f, O2(30.f), White, k.ink, 0.f, 0.f, DZ::Align::Right);
            const int gain = (int)c.after[i] - (int)c.before[i];
            if (gain != 0)
                Mid(pen.Faded(Tw(clock, clock.card, 0.35f + 0.05f * i, 0.2f)), (gain > 0 ? "+" : "") + std::to_string(gain), 1462.f, y + 27.f, O2(28.f),
                    gain > 0 ? Rgb(0x7C, 0xF0, 0xA0) : Rgb(0xF2, 0x8A, 0x8A), k.ink, 0.f, 0.f, DZ::Align::Right);
        }
        const int n = std::min(MostChoices, (int)c.choices.size());
        for (int i = 0; i < n; i++) Option(pen, k, LevelOptX(n, i), 784.f, LevelOptW, c.choices[i], i == c.cursor ? 1.f : 0.f, false, true);
        DrawChips(pen, v);
    }

    static void SellCard(const Pen &screen, const BagView &v, const Skin &k, const BagClock &clock)
    {
        const BagSellCard &s = v.sell;
        const float cx = 960.f;
        const Pen pen = Enter(screen, clock, clock.card, 0.05f, 0.f, 60.f);
        Own(pen, k, "sell", SellX, SellY);
        Flower(pen, k, "corner", SellX + SellW - 68.f, SellY - 58.f);
        if (s.amount.empty())
        {
            // The price question, or the receipt: the game's two lines.
            const float mid = s.choices.empty() ? 470.f : 360.f;
            Mid(pen, s.line1, cx, mid, O3(34.f), White, k.ink, SellW - 120.f, 22.f, DZ::Align::Center);
            Mid(pen, s.line2, cx, mid + 50.f, O3(34.f), White, k.ink, SellW - 120.f, 22.f, DZ::Align::Center);
            for (int i = 0; i < MostChoices && i < (int)s.choices.size(); i++)
                Option(pen, k, cx - SellOptW / 2.f, SellOptY(i), SellOptW, s.choices[i], i == s.cursor ? 1.f : 0.f, false, true);
            DrawChips(pen, v);
            return;
        }
        Heading(pen, k, s.question, "", cx, 334.f, SellW - 120.f, 34.f, 24.f);
        Own(pen, k, "amount", 780.f, 410.f);
        pen.Arrow(true, cx, 439.f, 36.f, Gold);
        pen.Arrow(false, cx, 581.f, 36.f, Gold);
        // "x12" and the money, each sign before its number on one line.
        {
            const Font f = O3(58.f, false), small = O3(38.f, false);
            const float a = P::TextWidth("\xC3\x97", small), x = cx - (a + 6.f + P::TextWidth(s.amount, f)) / 2.f, base = 486.f + 0.329f * 58.f;
            pen.Text("\xC3\x97", x, base, small, White, k.ink, DZ::Anchor::Baseline);
            pen.Text(s.amount, x + a + 6.f, base, f, White, k.ink, DZ::Anchor::Baseline);
        }
        {
            const Font f = P::Fit(O2(32.f), s.total, 280.f, 20.f);
            // Nunito has the sign (0.6 em); the plugin's table of its widths doesn't, nor does the game's font.
            const float a = 0.6f * f.size, x = cx - (a + 6.f + P::TextWidth(s.total, f)) / 2.f, base = 540.f + 0.329f * f.size;
            pen.Text("\xE2\x82\xBD", x, base, f, Gold, k.ink, DZ::Anchor::Baseline);
            pen.Text(s.total, x + a + 6.f, base, f, White, k.ink, DZ::Anchor::Baseline);
        }
        // Up / down: 1, left / right: 10.
        const Font f = O2(22.f);
        float x = 508.f;
        const auto arrow = [&](float dx, float dy) {
            const float mx = x + 9.f, my = 767.f;
            const float xy[6] = { mx + 9.f * dx, my + 9.f * dy, mx - 7.f * dx + 9.f * dy, my - 7.f * dy + 9.f * dx, mx - 7.f * dx - 9.f * dy, my - 7.f * dy - 9.f * dx };
            pen.Path(xy, 3, k.soft);
            x += 22.f;
        };
        arrow(0.f, -1.f);
        arrow(0.f, 1.f);
        x += 6.f + Mid(pen, "1", x + 6.f, 767.f, f, k.soft, k.ink) + 30.f;
        arrow(-1.f, 0.f);
        arrow(1.f, 0.f);
        Mid(pen, "10", x + 6.f, 767.f, f, k.soft, k.ink);
        DrawChips(pen, v);
    }

    void DrawBagStyled(UI::Canvas &canvas, const BagView &v, const BagClock &clock)
    {
        if (v.look == PartyLook::Current) return;
        DZ::Begin(canvas);
        const Skin &k = SkinOf(v.look);
        UI::StyleD::Page(canvas, k.honey ? 46 : 45);
        const Pen screen = P::PagePen(canvas);
        Backdrop(canvas, k);
        const float t = clock.shown;
        Title(Enter(screen, clock, t, 0.05f, 0.f, -60.f), k, TR("bag.title", "Bag", "Title of the Bag, as the game names it. Max 12"), "hc_b_bag_36");
        Panel(Enter(screen, clock, t, 0.05f, 140.f, 0.f), k);
        Pockets(Enter(screen, clock, t, 0.09f, 140.f, 0.f), v, k);
        if (!Asking(v) && !v.card.on && !v.sell.on && !Picking(v) && !v.working) Peek(screen, clock.rest, clock.still, 1460.f, 54.f);
        Party(screen, v, k, clock);
        // Another pocket: the new one comes in from the side. Its rows are usually there at once (from
        // MyItem, Bag.cpp); where they aren't (v.turning: the old pocket's rows, while the game builds the
        // new list, ~0.4 s) the old list and its card leave at once, so nothing of the old pocket is read
        // under the new pocket's name (frame by frame on the device: "Berries" over the TMs). Reduced /
        // Off: gone at once.
        Pen turn = screen;
        bool rows = true;
        if (v.turning)
        {
            const float p = clock.still ? 1.f : Tw(clock, clock.out, 0.f, Fade);
            rows = p < 1.f;
            turn = screen.At(-60.f * clock.dir * p, 0.f).Faded(1.f - p);
        }
        else if (!clock.still)
        {
            const float p = 1.f - Tw(clock, clock.in, 0.f, Fade);
            turn = screen.At(60.f * clock.dir * p, 0.f).Faded(1.f - p);
        }
        const bool menu = Asking(v), over = menu || v.card.on || v.sell.on;
        if (rows) List(Enter(turn, clock, t, 0.15f, 140.f, 0.f), v, k, clock, !menu && !Picking(v) && !v.working);
        if (!menu && rows) ItemCard(Enter(turn, clock, t, 0.19f, 140.f, 0.f), v, k, clock);
        if (!over) DrawChips(Enter(screen, clock, t, 0.35f, 0.f, 60.f), v);
        if (menu)
        {
            Shade(screen, Tw(clock, clock.asked, 0.f, Fade));
            const int row = v.cursor - v.top;
            if (row >= 0 && row < BagStyledRows && v.cursor < (int)v.items.size()) Row(screen, v, k, v.cursor, ListY + row * RowStep, 1.f, false);
            ItemCard(screen, v, k, clock);
            DrawChips(screen, v);
        }
        if (v.card.on || v.sell.on) Shade(screen, Tw(clock, clock.card, 0.f, Fade));
        if (v.card.on) LevelCard(screen, v, k, clock);
        else if (v.sell.on) SellCard(screen, v, k, clock);
    }

    // --- Taps ---

    float BagStyledPitch(void) { return RowStep * 240.f / 1080.f; }
    BagHit BagStyledHitTest(const BagView &v, int x, int y)
    {
        BagHit hit;
        if (v.look == PartyLook::Current) return hit;
        const Skin &k = SkinOf(v.look);
        const auto in = [&](float rx, float ry, float rw, float rh) {
            const UI::Rect r = DZ::PageRect(rx, ry, rw, rh);
            return x >= r.x && x < r.Right() && y >= r.y && y < r.Bottom();
        };
        const auto is = [&hit](BagHit::Kind kind, int index) { hit.kind = kind; hit.index = index; return hit; };
        const Chips c = ChipsOf(v);
        for (int i = 0; i < c.count && !c.dim; i++)
            if (in(c.one[i].x, c.y, c.one[i].w, 46.f)) return is(c.one[i].button == Button::A ? BagHit::PromptA : BagHit::PromptB, -1);
        if (v.card.on)
        {
            const int n = std::min(MostChoices, (int)v.card.choices.size());
            for (int i = 0; i < n; i++) if (in(LevelOptX(n, i), 784.f, LevelOptW, OptH)) return is(BagHit::Choice, i);
            return hit;
        }
        if (v.sell.on)
        {
            if (!v.sell.amount.empty())
            {
                if (in(780.f, 410.f, 360.f, 100.f)) return is(BagHit::More, -1);
                if (in(780.f, 510.f, 360.f, 100.f)) return is(BagHit::Less, -1);
                return hit;
            }
            for (int i = 0; i < MostChoices && i < (int)v.sell.choices.size(); i++) if (in(760.f, SellOptY(i), SellOptW, OptH)) return is(BagHit::Choice, i);
            return hit;
        }
        if (Asking(v))
        {
            const int n = (int)v.commands.size();
            for (int i = 0; i < n; i++) if (in(k.cardX + 32.f, MenuTop(n) + OptStep * i, k.cardW - 64.f, OptH)) return is(BagHit::Menu, i);
            return hit;
        }
        if (v.mode == BagMode::Pick)
        {
            for (int i = 0; i < (int)v.party.size() && i < 6; i++) if (in(PartyX, PartyY + PartyStep * i, PartyW, PartyH)) return is(BagHit::Plate, i);
            return hit;
        }
        if (v.mode != BagMode::List) return hit;
        if (in(k.ix, ChipY(k), 48.f, 46.f)) return is(BagHit::TabLeft, -1);
        if (in(StripRight(v, k), ChipY(k), 48.f, 46.f)) return is(BagHit::TabRight, -1);
        for (int i = 0; i < PocketsOf(v); i++) if (in(k.stripX + i * k.step, k.stripY, k.pocketW, k.pocketH)) return is(BagHit::Pocket, i);
        for (int r = 0; r < BagStyledRows && v.top + r < (int)v.items.size() && !v.turning; r++) if (in(k.ix, ListY + r * RowStep, RowW, RowH)) return is(BagHit::Row, r);
        return hit;
    }
}
