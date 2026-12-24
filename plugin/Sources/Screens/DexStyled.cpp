#include "Screens/DexStyled.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>

#include "Lang.hpp"
#include "Screens/MenuParts.hpp"
#include "UI/Design.hpp"
#include "UI/PlateKit.hpp"
#include "UI/StyleD.hpp"
#include "UI/Theme.hpp"

namespace OneScreen
{
    using namespace MenuParts;
    using UI::Theme::Button;

    PartyLook DexLookFor(UiStyle style, bool slices)
    {
        if (style == UiStyle::Current || !slices) return PartyLook::Current;
        return style == UiStyle::Honeycomb ? PartyLook::Honeycomb : PartyLook::Edge;
    }

    bool DexForm::operator==(const DexForm &o) const
    {
        if (mode != o.mode || look != o.look || title != o.title || ask[0] != o.ask[0] || ask[1] != o.ask[1] || cursor != o.cursor || rows.size() != o.rows.size()) return false;
        for (size_t i = 0; i < rows.size(); i++)
            if (rows[i].label != o.rows[i].label || rows[i].value != o.rows[i].value || rows[i].type != o.rows[i].type) return false;
        return true;
    }

    // --- Places (1080p mockup px) ---

    struct Skin
    {
        bool honey;
        float right, plateX, cardR;     // where a panel's content ends; the name card; the right cards' edge
        operator const Tone &(void) const { return honey ? HoneyTone : EdgeTone; }
    };
    static const Skin Edge = { false, 1872.f, 0.f, 1920.f }, Honey = { true, 1832.f, 18.f, 1872.f };
    static const Skin &SkinOf(PartyLook look) { return look == PartyLook::Honeycomb ? Honey : Edge; }

    // A panel at the right: its left edge, and where its content starts in Edge and in Honeycomb.
    struct Side { float x, edge, honey; };
    static const Side TopAt = { 736.f, 784.f, 776.f }, ListAt = { 944.f, 984.f, 976.f }, GridAt = { 1132.f, 1168.f, 1160.f }, SearchAt = { 1016.f, 1060.f, 1052.f }, CardAt = { 1256.f, 1292.f, 1284.f };
    static const float PanelY = 54.f, PanelH = 972.f, SearchY = 90.f, SearchH = 936.f, HintY = 950.f, GridHintY = 336.f, EntryHintY = 990.f;
    static const float DexY = 174.f, DexDy = 134.f, DexH = 116.f, EvalY = 854.f, EvalH = 76.f, EvalDx = 60.f;
    static const float RowH = 60.f, RowDy = 70.f, ListY = 182.f, GridY = 114.f, TrackH = 690.f;
    static const float FieldY = 196.f, FieldDy = 84.f, FieldH = 72.f, AskRowY = 330.f;
    static const float RingX = 368.f, RingY = 380.f;
    static const Color Unseen = Rgb(0xFF, 0x9A, 0xD8);

    static void Own(const Pen &pen, const Tone &k, const char *name, float x, float y, float alpha = 1.f)
    {
        char full[48];
        std::snprintf(full, sizeof(full), "%sd_%s", k.honey ? "hc_" : "", name);
        pen.Slice(full, x, y, alpha);
    }

    // --- Words ---

    static std::string TitleWord(void) { return TR("dex.title", "Pok\xC3\xA9" "dex", "Title of the Pok\xC3\xA9" "dex, as the game names it. Max 12"); }
    static std::string NameOf(DexKind dex)
    {
        switch (dex)
        {
        case DexKind::Melemele: return TR("dex.name.melemele", "Melemele Pok\xC3\xA9" "dex", "The Pok\xC3\xA9" "dex of Melemele Island. Max 24");
        case DexKind::Akala:    return TR("dex.name.akala", "Akala Pok\xC3\xA9" "dex", "The Pok\xC3\xA9" "dex of Akala Island. Max 24");
        case DexKind::Ulaula:   return TR("dex.name.ulaula", "Ula\xE2\x80\x99ula Pok\xC3\xA9" "dex", "The Pok\xC3\xA9" "dex of Ula\xE2\x80\x99ula Island. Max 24");
        case DexKind::Poni:     return TR("dex.name.poni", "Poni Pok\xC3\xA9" "dex", "The Pok\xC3\xA9" "dex of Poni Island. Max 24");
        default:                return TR("dex.name.alola", "Alola Pok\xC3\xA9" "dex", "The Pok\xC3\xA9" "dex of all Alola. Max 24");
        }
    }
    static std::string PlaceOf(DexKind dex)
    {
        switch (dex)
        {
        case DexKind::Melemele: return TR("dex.island.melemele", "Melemele", "Melemele Island's short name, beside a number. Max 12");
        case DexKind::Akala:    return TR("dex.island.akala", "Akala", "Akala Island's short name, beside a number. Max 12");
        case DexKind::Ulaula:   return TR("dex.island.ulaula", "Ula\xE2\x80\x99ula", "Ula\xE2\x80\x99ula Island's short name, beside a number. Max 12");
        case DexKind::Poni:     return TR("dex.island.poni", "Poni", "Poni Island's short name, beside a number. Max 12");
        default:                return TR("dex.island.alola", "Alola", "The Alola region's name, beside a number. Max 12");
        }
    }
    static std::string SearchWord(void) { return TR("dex.search", "Search", "Pok\xC3\xA9" "dex: the search, as a title and beside Y. Max 14"); }
    static std::string OpenWord(void) { return TR("dex.open", "Open", "Button hint beside A in the Pok\xC3\xA9" "dex. Max 10"); }
    static std::string StateWord(DexState s)
    {
        return s == DexState::Caught ? TR("dex.state.caught", "Caught", "Pok\xC3\xA9" "dex: this one Pok\xC3\xA9mon was caught. Max 12")
                                     : TR("dex.state.seen", "Seen", "Pok\xC3\xA9" "dex: this one Pok\xC3\xA9mon was seen. Max 12");
    }
    static std::string NumberWord(u16 n)
    {
        char text[8];
        std::snprintf(text, sizeof(text), "%03u", n);
        return text;
    }
    static std::string NoWord(u16 n) { return Filled(TR("dex.number", "No. {n}", "Pok\xC3\xA9" "dex: a Pok\xC3\xA9mon's number. Max 10"), { { "n", NumberWord(n) } }); }
    static std::string NationalWord(u16 n) { return Filled(TR("dex.national", "National {n}", "Pok\xC3\xA9" "dex: the National number. Max 16"), { { "n", NumberWord(n) } }); }
    static std::string NameWord(const DexRow &row) { return row.state == DexState::Unseen || row.name.empty() ? "?????" : row.name; }

    // --- Motion ---

    static const float HintsIn = 0.30f, RingFrom = 0.20f, RingTime = 0.90f, InfoTime = 0.20f;

    bool DexStyledMoving(const DexView &v, const DexClock &c)
    {
        if (v.look == PartyLook::Current) return false;
        if (RestMoving(c.rest, c.still)) return true;
        if (c.still) return false;
        const float end = v.screen == DexScreen::Top && c.from < 0 ? RingFrom + RingTime : HintsIn + In;
        return c.shown < end || (c.from >= 0 && c.cursor < Fade) || (v.screen == DexScreen::Entry && c.info < InfoTime);
    }
    static Pen Enter(const Pen &pen, const DexClock &c, float delay, float dx, float dy) { return Arrive(pen, c.still, c.shown, delay, dx, dy); }
    static float WeightOf(const DexClock &c, int i, int to) { return Weight(c.still, c.cursor, c.from, i, to); }
    // The entry's cards after R: to their own side and away, or back.
    static Pen Info(const Pen &pen, const DexClock &c, bool hidden, float dx)
    {
        const float p = Ease(c.still, c.info, 0.f, InfoTime), out = hidden ? p : 1.f - p;
        return out <= 0.f ? pen : pen.At(dx * out, 0.f).Faded(1.f - out);
    }

    // --- Parts ---

    // "ball 61" in a dark pill ending at `right`. Where it starts.
    static float Count(const Pen &pen, const Tone &k, DexState mark, int n, float right, float y)
    {
        const Font f = O2(24.f);
        const std::string text = std::to_string(n);
        const float w = std::round(P::TextWidth(text, f) + 58.f), x = right - w;
        pen.Fill(x, y, w, 40.f, 20.f, Rgb(0x0B, 0x15, 0x30));
        pen.Ring(x, y, w, 40.f, 20.f, 2.f, Rgb(0xFF, 0xFF, 0xFF, 0x24));
        pen.Slice(mark == DexState::Caught ? "ball_ok_30" : "d_seen_30", x + 6.f, y + 5.f);
        Mid(pen, text, x + 42.f, y + 20.f, f, White, k.ink);
        return x;
    }
    static float Counts(const Pen &pen, const Tone &k, const DexCounts &c, float right, float y)
    {
        return Count(pen, k, DexState::Caught, c.caught, Count(pen, k, DexState::Seen, c.seen, right, y) - 10.f, y);
    }
    // Its types once caught, then "Caught"; or "Seen".
    static void Marks(const Pen &pen, const Tone &k, const DexRow &row, float x, float y)
    {
        const bool caught = row.state == DexState::Caught;
        for (int i = 0; caught && i < 2; i++)
            if (row.types[i] < 18 && (i == 0 || row.types[1] != row.types[0])) x += pen.TypePill(row.types[i], x, y, 34.f) + 10.f;
        pen.Slice(caught ? "ball_ok_30" : "d_seen_30", x + (caught ? 6.f : -4.f), y + 2.f);
        Mid(pen, StateWord(row.state), x + (caught ? 46.f : 34.f), y + 17.f, O2(22.f), caught ? Gold : White, k.ink);
    }
    static void Backing(const Pen &pen, const Tone &k, float x, float y, float w, float h)
    {
        pen.Fill(x, y, w, h, 14.f, k.honey ? Rgb(4, 34, 50, 0x99) : Rgb(8, 16, 44, 0xA8));
        pen.Ring(x, y, w, h, 14.f, 2.f, Rgb(0xFF, 0xFF, 0xFF, 0x24));
    }
    static float ContentX(const Skin &k, const Side &at) { return k.honey ? at.honey : at.edge; }
    // A big panel at the right, with its flowers.
    static void Panel(const Pen &pen, const Skin &k, const char *name, float x, float y, float h)
    {
        SidePanel(pen, k, name, x, y, 1920.f - x);
        Flower(pen, k, "line_left", x, y + h - 440.f);
        Flower(pen, k, "cluster", k.honey ? 1872.f - 376.f : 1520.f + DZ::Side(), y + h - 274.f);
    }
    // In Alola Edge what stands in a corner of the picture stands in that corner on a wider one too.
    static Pen Corner(const Pen &pen, const Skin &k, bool right) { return k.honey ? pen : pen.At(right ? DZ::Side() : -DZ::Side(), 0.f); }

    // A row of a list, `w` wide on the slices `own`: number, mark, name, types.
    static void Row(const Pen &pen, const Tone &k, const char *own, const DexRow &row, float x, float y, float w, float sel)
    {
        char name[24];
        const bool unseen = row.state == DexState::Unseen, gold = sel >= 0.5f;
        std::snprintf(name, sizeof(name), "%s%s", own, unseen ? "_unseen" : "");
        Own(pen, k, name, x, y);
        if (sel > 0.f)
        {
            std::snprintf(name, sizeof(name), "%s_gold_sel", own);
            Own(pen, k, name, x, y, sel);
            Bloom(pen, k, 48, x + 3.f, y + 30.f, sel);
        }
        const float mid = y + 30.f;
        Mid(pen, NumberWord(row.number), x + 34.f, mid, Bare(O2(24.f), gold), gold ? k.ink : k.soft, k.ink, 54.f, 14.f);
        if (!unseen) pen.Slice(row.state == DexState::Caught ? "ball_ok_30" : "d_seen_30", x + 92.f, y + 15.f);
        float right = x + w - 40.f;
        for (int i = 1; row.state == DexState::Caught && i >= 0; i--)
            if (row.types[i] < 18 && (i == 0 || row.types[1] != row.types[0]))
            {
                right -= P::TypePillWidth(row.types[i], 28.f);
                pen.TypePill(row.types[i], right, y + 16.f, 28.f);
                right -= 8.f;
            }
        Mid(pen, NameWord(row), x + 140.f, mid, Bare(O2(29.f, true), gold), gold ? k.ink : unseen ? Unseen : White, k.ink, right - x - 152.f, 14.f);
    }
    // "Alola Pokedex" and its counts over a list.
    static void Head(const Pen &pen, const Skin &skin, const DexView &v, float x, float mid, float size)
    {
        const Tone &k = skin;
        const float at = Counts(pen, k, v.counts[(int)v.dex], skin.right, mid - 20.f);
        Mid(pen, NameOf(v.dex), x, mid, O3(size), White, k.ink, at - x - 24.f, 22.f);
    }

    // --- Hints ---

    struct Hints
    {
        struct One { Button button; std::string label; float x, w; bool upDown; } one[5];
        int count = 0;
        float y = HintY, size = 22.f;
        void Add(Button b, const std::string &label, bool upDown = false) { one[count++] = { b, label, 0.f, 0.f, upDown }; }
        // From `x`, the words smaller until they end before `right`.
        Hints &Place(float x, float right, float top)
        {
            y = top;
            for (;; size -= 1.f)
            {
                float at = x;
                for (int i = 0; i < count; i++)
                {
                    one[i].x = at;
                    one[i].w = P::ChipWidth(one[i].label, size);
                    at += one[i].w + 14.f;
                }
                if (at - 14.f <= right || size <= 12.f) return *this;
            }
        }
        void Draw(const Pen &pen) const
        {
            for (int i = 0; i < count; i++)
                if (one[i].upDown) pen.ChipOf("button_updown_32", one[i].x, y, one[i].label, size);
                else pen.Chip(one[i].x, y, one[i].button, one[i].label, size);
        }
    };
    static const DexRow *AtCursor(const DexWindow &w)
    {
        const int at = w.cursor - w.first;
        return at >= 0 && at < (int)w.rows.size() ? &w.rows[at] : nullptr;
    }
    static Hints HintsOf(const DexView &v)
    {
        const Skin &k = SkinOf(v.look);
        Hints h;
        if (v.screen == DexScreen::Entry)
        {
            if (v.infoHidden) h.Add(Button::R, TR("dex.show", "Show info", "Button hint beside R on an entry: the cards come back. Max 14"));
            else
            {
                h.Add(Button::A, TR("dex.habitat", "Habitat", "Button hint beside A on an entry: where it lives. Max 12"));
                h.Add(Button::Y, TR("dex.cry", "Cry", "Pok\xC3\xA9" "dex button: plays the cry. Max 8"));
                h.Add(Button::R, TR("dex.hide", "Hide info", "Button hint beside R on an entry: hides the cards. Max 14"));
                h.Add(Button::A, "Pok\xC3\xA9mon", true);
                h.Add(Button::B, PartyWord("Back"));
            }
            return h.Place(48.f, 1236.f, EntryHintY);
        }
        if (v.screen == DexScreen::Top)
        {
            h.Add(Button::A, OpenWord());
            h.Add(Button::B, PartyWord("Close"));
            return h.Place(ContentX(k, TopAt), k.right, HintY);
        }
        const DexRow *row = AtCursor(v.window);
        if (row != nullptr && row->state != DexState::Unseen) h.Add(Button::A, OpenWord());
        h.Add(Button::B, PartyWord("Back"));
        if (v.screen == DexScreen::List) h.Add(Button::Y, SearchWord());
        return v.screen == DexScreen::List ? h.Place(ContentX(k, ListAt), 1500.f, HintY) : h.Place(ContentX(k, GridAt), k.right, GridHintY);
    }

    // --- Which Pokedex ---

    static Color ColourOf(DexKind dex)
    {
        static const Color colours[DexKinds] = { Rgb(0xF0, 0x44, 0x3C), Rgb(0xFF, 0x5F, 0xB8), Rgb(0xFF, 0x8A, 0x2C), Rgb(0x2F, 0xA6, 0xEC), Rgb(0x63, 0xC0, 0x43) };
        return colours[(int)dex < DexKinds ? (int)dex : 0];
    }

    // The ring, the number in it and the card below, `p` of the way up.
    static void Progress(const Pen &pen, const Skin &skin, const DexView &v, float p)
    {
        const Tone &k = skin;
        const DexKind dex = v.topCursor == DexTopEvaluation ? DexKind::Alola : (DexKind)v.topCursor;
        const DexCounts &c = v.counts[(int)dex];
        Own(pen, k, "ring_384", RingX - 192.f, RingY - 192.f);
        const float share = c.total > 0 ? p * std::min(1.f, (float)c.caught / c.total) : 0.f;
        if (share > 0.f)
        {
            // Five degrees to a piece, each reaching a little under the next.
            const int steps = std::max(1, (int)std::ceil(72.f * share));
            const auto at = [&](float i, float r, float *xy) {
                const float a = 6.2831853f * share * std::min(i, (float)steps) / steps;
                xy[0] = RingX + r * std::sin(a);
                xy[1] = RingY - r * std::cos(a);
            };
            const Color colour = ColourOf(dex);
            float ends[4];
            for (int i = 0; i < steps; i++)
            {
                float quad[8];
                at(i, 185.f, quad);
                at(i + 1.4f, 185.f, quad + 2);
                at(i + 1.4f, 155.f, quad + 4);
                at(i, 155.f, quad + 6);
                pen.Path(quad, 4, colour);
            }
            at(0, 170.f, ends);
            at(steps, 170.f, ends + 2);
            for (int i = 0; i < 2; i++) pen.Fill(ends[2 * i] - 15.f, ends[2 * i + 1] - 15.f, 30.f, 30.f, 15.f, colour);
        }
        Mid(pen, std::to_string((int)std::lround(c.caught * p)), RingX, 362.f, O3(96.f), White, k.ink, 270.f, 60.f, DZ::Align::Center);
        Mid(pen, Filled(TR("dex.of", "of {total} caught", "Under the big number of caught ones; {total} a number. Max 24"), { { "total", std::to_string(c.total) } }), RingX, 436.f, O2(24.f), k.soft, k.ink,
            250.f, 14.f, DZ::Align::Center);
        Backing(pen, k, 48.f, 614.f, 640.f, 212.f);
        Label(pen, k, NameOf(dex), 76.f, 642.f, 584.f);
        const std::string words[3] = { TR("dex.caught", "Caught", "Pok\xC3\xA9" "dex count label (ball). Max 12"), TR("dex.seen", "Seen", "Pok\xC3\xA9" "dex count label (eye). Max 12"),
                                       TR("dex.not_seen", "Not seen yet", "Pok\xC3\xA9" "dex count label (circle). Max 18") };
        const int counts[3] = { c.caught, c.seen, std::max(0, c.total - c.seen) };
        for (int i = 0; i < 3; i++)
        {
            const float mid = 696.f + 44.f * i;
            if (i < 2) pen.Slice(i == 0 ? "ball_ok_30" : "d_seen_30", 76.f, mid - 15.f);
            Mid(pen, words[i], 120.f, mid, O2(26.f), White, k.ink, 440.f, 16.f);
            Mid(pen, std::to_string(counts[i]), 660.f, mid, O2(26.f), White, k.ink, 0.f, 0.f, DZ::Align::Right);
        }
    }

    static float TopW(const Skin &k) { return k.right - ContentX(k, TopAt); }
    static void Dex(const Pen &screen, const Skin &skin, const DexView &v, int i, float sel)
    {
        const Tone &k = skin;
        const float w = TopW(skin), x = ContentX(skin, TopAt), y = DexY + DexDy * i;
        const DexKind dex = (DexKind)i;
        const Pen pen = v.open[i] ? screen : screen.Faded(0.7f);
        Own(pen, k, v.open[i] ? "dex" : "dex_grey", x, y);
        if (sel > 0.f)
        {
            char name[32];
            std::snprintf(name, sizeof(name), "dex_%s_sel", DexId(dex));
            Own(pen, k, name, x, y, sel);
            Bloom(pen, k, 60, x + 4.f, y + 58.f, sel);
        }
        const float right = v.open[i] ? Counts(pen, k, v.counts[i], x + w - 58.f, y + 38.f) : x + w - 40.f, room = right - x - 57.f - 24.f;
        Mid(pen, NameOf(dex), x + 57.f, y + 42.f, O3(38.f), White, k.ink, room, 24.f);
        const std::string sub = !v.open[i] ? std::string(TR("dex.not_visited", "Not visited yet", "Locked island on the Pok\xC3\xA9" "dex. Max 22"))
                                : Filled(TR("dex.progress", "{caught} of {total} caught", "Pok\xC3\xA9" "dex progress; numbers fill in. Max 26"),
                                         { { "caught", std::to_string(v.counts[i].caught) }, { "total", std::to_string(v.counts[i].total) } });
        Mid(pen, sub, x + 57.f, y + 82.f, O2(21.f), White, k.ink, room, 16.f);
    }

    static void Top(UI::Canvas &canvas, const Pen &screen, const DexView &v, const Skin &skin, const DexClock &c)
    {
        const Tone &k = skin;
        const float x = ContentX(skin, TopAt);
        Backdrop(canvas, k);
        Title(Enter(screen, c, 0.05f, 0.f, -60.f), k, TitleWord(), "hc_d_dex_36");
        Progress(Enter(screen, c, 0.09f, -140.f, 0.f), skin, v, c.from >= 0 ? 1.f : Ease(c.still, c.shown, RingFrom, RingTime));
        Panel(Enter(screen, c, 0.05f, 140.f, 0.f), skin, "d_panel_top", TopAt.x, PanelY, PanelH);
        MenuParts::Peek(screen, c.rest, c.still, 1500.f, PanelY);
        Label(Enter(screen, c, 0.09f, 140.f, 0.f), k, TR("dex.choose", "Choose a Pok\xC3\xA9" "dex", "Pok\xC3\xA9" "dex: heading over the five of them. Max 24"), x, 126.f, 900.f);
        for (int i = 0; i < DexKinds; i++) Dex(Enter(screen, c, 0.13f + 0.03f * i, 140.f, 0.f), skin, v, i, WeightOf(c, i, v.topCursor));
        if (v.evaluation)
        {
            const Pen pen = Enter(screen, c, 0.28f, 140.f, 0.f);
            const float sel = WeightOf(c, DexTopEvaluation, v.topCursor);
            Own(pen, k, "eval", x + EvalDx, EvalY);
            if (sel > 0.f)
            {
                Own(pen, k, "eval_sel", x + EvalDx, EvalY, sel);
                Bloom(pen, k, 60, x + EvalDx + 2.f, EvalY + 38.f, sel);
            }
            Mid(pen, TR("dex.evaluation", "Pok\xC3\xA9" "dex Evaluation", "Row that opens the Pok\xC3\xA9" "dex rating. Max 22"), x + EvalDx + 45.f, EvalY + 38.f, O2(30.f, true), White, k.ink,
                TopW(skin) - EvalDx - 90.f, 20.f);
        }
        HintsOf(v).Draw(Enter(screen, c, HintsIn, 0.f, 60.f));
    }

    // --- The lists ---

    static void List(const Pen &screen, const DexView &v, const Skin &skin, const DexClock &c)
    {
        const Tone &k = skin;
        const float x = ContentX(skin, ListAt);
        const DexWindow &w = v.window;
        Title(Enter(screen, c, 0.05f, 0.f, -60.f), k, TitleWord(), "hc_d_dex_36");
        if (const DexRow *row = AtCursor(w))
        {
            // Over the game's own name plate, at the picture's bottom even where the page is smaller.
            const Pen pen = Enter(screen, c, 0.09f, 0.f, 60.f).At(0.f, 520.f * (1.f - DZ::Fit()) / DZ::Fit());
            if (!k.honey && DZ::Side() > 0.f) pen.H3("d_card_name_low", -DZ::Side(), 828.f, 916.f + DZ::Side(), 20.f, 60.f);
            else Own(pen, k, "card_name_low", skin.plateX, 828.f);
            const bool seen = row->state != DexState::Unseen;
            if (seen) Flower(pen, k, "line_low", skin.plateX + (k.honey ? 896.f : 916.f) - 330.f, 894.f);
            else Flower(pen, k, "spray_small", 620.f, 856.f);
            const float n = Mid(pen, NoWord(row->number), 48.f, 868.f, O2(22.f), Gold, k.ink);
            if (seen) Mid(pen, NationalWord(row->species), 48.f + n + 24.f, 868.f, O2(22.f), k.soft, k.ink);
            Mid(pen, NameWord(*row), 48.f, 924.f, O3(54.f), White, k.ink, seen ? 840.f : 560.f, 30.f);
            if (seen) Marks(pen, k, *row, 48.f, 972.f);
        }
        Panel(Enter(screen, c, 0.05f, 140.f, 0.f), skin, "d_panel_list", ListAt.x, PanelY, PanelH);
        MenuParts::Peek(screen, c.rest, c.still, 1500.f, PanelY);
        Head(Enter(screen, c, 0.09f, 140.f, 0.f), skin, v, x, 122.f, 40.f);
        if (w.count <= 3) Flower(Enter(screen, c, 0.10f, 140.f, 0.f), k, "spray", x + (skin.right - x - 24.f) / 2.f - 220.f, 520.f);
        for (int i = 0; i < (int)w.rows.size() && i < DexStyledRows; i++)
            Row(Enter(screen, c, 0.10f + 0.02f * i, 140.f, 0.f), k, "row", w.rows[i], x, ListY + RowDy * i, skin.right - x - 24.f, WeightOf(c, w.first + i, w.cursor));
        if (w.count > DexStyledRows)
        {
            const Pen pen = Enter(screen, c, 0.10f, 140.f, 0.f);
            const float h = std::max(55.f, TrackH * DexStyledRows / w.count), y = ListY + (TrackH - h) * w.first / (w.count - DexStyledRows);
            pen.Fill(skin.right - 8.f, ListY, 8.f, TrackH, 4.f, Rgb(0, 0, 0, 0x40));
            pen.Fill(skin.right - 8.f, y, 8.f, h, 4.f, Rgb(0xFF, 0xFF, 0xFF, 0xCC));
        }
        HintsOf(v).Draw(Enter(screen, c, HintsIn, 0.f, 60.f));
    }

    static void Grid(const Pen &page, const DexView &v, const Skin &skin, const DexClock &c)
    {
        const Tone &k = skin;
        const Pen screen = Corner(page, skin, true);
        const float x = ContentX(skin, GridAt);
        Own(Enter(screen, c, 0.05f, 140.f, 0.f), k, "panel_grid", GridAt.x, 24.f);
        Head(Enter(screen, c, 0.09f, 140.f, 0.f), skin, v, x, 72.f, 34.f);
        for (int i = 0; i < (int)v.window.rows.size() && i < DexGridRows; i++)
            Row(Enter(screen, c, 0.10f + 0.03f * i, 140.f, 0.f), k, "grow", v.window.rows[i], x, GridY + RowDy * i, skin.right - x, WeightOf(c, v.window.first + i, v.window.cursor));
        HintsOf(v).Draw(Enter(screen, c, 0.20f, 140.f, 0.f));
    }

    // --- An entry ---

    static void Entry(const Pen &page, const DexView &v, const Skin &skin, const DexClock &c)
    {
        const Tone &k = skin;
        const Pen screen = Corner(page, skin, false);
        const DexRow *row = AtCursor(v.window);
        const Pen pen = Info(Enter(screen, c, 0.05f, -140.f, 0.f), c, v.infoHidden, -140.f);
        if (row != nullptr && pen.Visible())
        {
            Own(pen, k, "card_name", skin.plateX, 44.f);
            Flower(pen, k, "line_low", skin.plateX + (k.honey ? 612.f : 648.f) - 330.f, 78.f);
            float x = 48.f + Mid(pen, NoWord(row->number), 48.f, 82.f, O2(22.f), Gold, k.ink) + 14.f;
            Mid(pen, PlaceOf(v.dex), x, 82.f, O2(22.f), k.soft, k.ink);
            Mid(pen, NationalWord(row->species), 600.f, 82.f, O2(22.f), k.soft, k.ink, 0.f, 0.f, DZ::Align::Right);
            Mid(pen, NameWord(*row), 48.f, 138.f, O3(54.f), White, k.ink, 552.f, 30.f);
            if (row->state != DexState::Unseen) Marks(pen, k, *row, 48.f, 184.f);
        }
        HintsOf(v).Draw(Enter(screen, c, 0.25f, 0.f, 60.f));
    }

    bool DexCardsMoving(const DexCards &cards, const DexClock &c)
    {
        return cards.look != PartyLook::Current && !c.still && (c.shown < 0.10f + In || c.info < InfoTime);
    }
    void DrawDexCards(UI::Canvas &canvas, const DexCards &cards, const DexClock &c)
    {
        if (cards.look == PartyLook::Current) return;
        DZ::Begin(canvas);
        const Skin &skin = SkinOf(cards.look);
        const Tone &k = skin;
        UI::StyleD::Page(canvas, k.honey ? 50 : 49);
        const Pen screen = Info(Corner(P::PagePen(canvas), skin, true), c, cards.hidden, 140.f);
        if (!screen.Visible()) return;
        const float x = ContentX(skin, CardAt), w = skin.right - x;
        {
            const Pen pen = Enter(screen, c, 0.05f, 140.f, 0.f);
            Own(pen, k, "card_size", CardAt.x, 48.f);
            Flower(pen, k, "line_low", skin.cardR - 330.f, 122.f);
            Mid(pen, cards.category, x, 92.f, O2(30.f, true), White, k.ink, w, 20.f);
            const std::string rows[2][2] = { { TR("dex.height", "Height", "Info row label. Max 10"), cards.height }, { TR("dex.weight", "Weight", "Info row label. Max 10"), cards.weight } };
            for (int i = 0; i < 2; i++)
            {
                const float y = 126.f + 68.f * i;
                InfoRow(pen, k, x, y, w, 58.f);
                Label(pen, k, rows[i][0], x + 20.f, y + 29.f, 220.f, 20.f, 15.f);
                Mid(pen, rows[i][1], x + w - 24.f, y + 29.f, O2(26.f), White, k.ink, w - 280.f, 16.f, DZ::Align::Right);
            }
        }
        const bool unknown = cards.text.empty() && cards.category.find('?') != std::string::npos;
        if (cards.text.empty() && !unknown) return;
        const Pen pen = Enter(screen, c, 0.10f, 140.f, 0.f);
        const Flow flow = Wrap(Flat(28.f, 800), cards.text, w, 9, 1.4f, 20.f, 328.f, true);
        // The card is as tall as its text; its bottom stays.
        const float h = flow.Height();
        const int lines = unknown ? 4 : h <= 118.f ? 3 : h <= 157.f ? 4 : h <= 196.f ? 5 : h <= 236.f ? 6 : 0;
        const float tall = lines == 0 ? 396.f : 87.f + 39.f * lines, y = 1032.f - tall;
        char name[24];
        std::snprintf(name, sizeof(name), lines == 0 ? "card_text" : "card_text_%d", lines);
        Own(pen, k, name, CardAt.x, y);
        if (unknown)
        {
            Flower(pen, k, "spray_small", x + w / 2.f - 132.f, y + 58.f);
            Mid(pen, TR("dex.not_caught", "Not caught yet.", "Pok\xC3\xA9" "dex entry: instead of the text of one only seen. Max 26"), x + w / 2.f, y + 40.f, O2(28.f), k.soft, k.ink, w, 20.f, DZ::Align::Center);
            return;
        }
        Flower(pen, k, "corner", k.honey ? 1806.f : 1830.f, y - 74.f);
        Put(pen, flow, x, y + 40.f, White, k.ink);
    }

    void DrawDexStyled(UI::Canvas &canvas, const DexView &v, const DexClock &c)
    {
        if (v.look == PartyLook::Current) return;
        DZ::Begin(canvas);
        const Skin &k = SkinOf(v.look);
        UI::StyleD::Page(canvas, k.honey ? 50 : 49);
        const Pen screen = P::PagePen(canvas);
        switch (v.screen)
        {
        case DexScreen::Top:   Top(canvas, screen, v, k, c); break;
        case DexScreen::List:  List(screen, v, k, c); break;
        case DexScreen::Grid:  Grid(screen, v, k, c); break;
        case DexScreen::Entry: Entry(screen, v, k, c); break;
        default: break;
        }
    }

    // --- The search ---

    static Hints HintsOf(const DexForm &f)
    {
        const Skin &k = SkinOf(f.look);
        Hints h;
        if (f.mode == DexForm::Form)
        {
            h.Add(Button::A, TR("dex.change", "Change", "Pok\xC3\xA9" "dex search: button hint beside A. Max 10"));
            h.Add(Button::X, TR("dex.reset", "Reset", "Pok\xC3\xA9" "dex search: button hint beside X, clears the form. Max 14"));
            h.Add(Button::Y, SearchWord());
        }
        else h.Add(Button::A, PartyWord("Choose"));
        if (f.mode != DexForm::Ask) h.Add(Button::B, PartyWord("Back"));
        return h.Place(ContentX(k, SearchAt), k.honey ? 1690.f : 1722.f, HintY);
    }
    static float FormY(const DexForm &f, int i) { return (f.mode == DexForm::Ask ? AskRowY : FieldY) + FieldDy * i; }

    bool DexFormMoving(const DexForm &f, const DexClock &c)
    {
        return f.look != PartyLook::Current && !c.still && (c.shown < 0.25f + In || (c.from >= 0 && c.cursor < Fade));
    }
    void DrawDexForm(UI::Canvas &canvas, const DexForm &f, const DexClock &c)
    {
        if (f.look == PartyLook::Current) return;
        DZ::Begin(canvas);
        const Skin &skin = SkinOf(f.look);
        const Tone &k = skin;
        UI::StyleD::Page(canvas, k.honey ? 50 : 49);
        const Pen screen = P::PagePen(canvas);
        const float x = ContentX(skin, SearchAt), w = skin.right - x;
        Panel(Enter(screen, c, 0.05f, 140.f, 0.f), skin, "d_panel_search", SearchAt.x, SearchY, SearchH);
        const Pen head = Enter(screen, c, 0.09f, 140.f, 0.f);
        Mid(head, f.mode == DexForm::Choice && !f.title.empty() ? f.title : SearchWord(), x, 146.f, O3(40.f), White, k.ink, w, 24.f);
        if (f.mode == DexForm::Ask)
            for (int i = 0; i < 2; i++) Mid(head, f.ask[i], x, 230.f + 44.f * i, O2(30.f), White, k.ink, w, 20.f);
        for (int i = 0; i < (int)f.rows.size() && i < 7; i++)
        {
            const DexForm::Row &row = f.rows[i];
            const Pen pen = Enter(screen, c, 0.10f + 0.03f * i, 140.f, 0.f);
            const float y = FormY(f, i), mid = y + 36.f, sel = WeightOf(c, i, f.cursor);
            const bool gold = sel >= 0.5f;
            Own(pen, k, "field", x, y);
            if (sel > 0.f)
            {
                Own(pen, k, "field_gold_sel", x, y, sel);
                Bloom(pen, k, 60, x + 2.f, mid, sel);
            }
            const Color text = gold ? k.ink : White;
            const float pill = row.type < 18 ? P::TypePillWidth(row.type, 34.f) : 0.f;
            if (f.mode != DexForm::Form)
            {
                if (pill > 0.f) pen.TypePill(row.type, std::round(x + w / 2.f - pill / 2.f), mid - 17.f, 34.f);
                else Mid(pen, row.value, x + w / 2.f, mid, Bare(O2(28.f, true), gold), text, k.ink, w - 96.f, 18.f, DZ::Align::Center);
                continue;
            }
            const float label = Mid(pen, row.label, x + 48.f, mid, Bare(O2(27.f), gold), gold ? k.ink : k.soft, k.ink, 260.f, 18.f), right = x + w - 48.f;
            if (pill > 0.f) pen.TypePill(row.type, right - pill, mid - 17.f, 34.f);
            else Mid(pen, row.value, right, mid, Bare(O2(27.f), gold), text, k.ink, right - x - 48.f - label - 24.f, 17.f, DZ::Align::Right);
        }
        HintsOf(f).Draw(Enter(screen, c, 0.25f, 0.f, 60.f));
    }

    // --- Taps ---

    static u32 KeyOf(Button b)
    {
        return b == Button::A ? DexKeyA : b == Button::B ? DexKeyB : b == Button::X ? DexKeyX : b == Button::Y ? DexKeyY : DexKeyR;
    }
    // `dx`: how far the part stands from its place on 16:9 (Corner).
    static bool Inside(int x, int y, float rx, float ry, float rw, float rh, float dx = 0.f)
    {
        const UI::Rect r = DZ::PageRect(rx + dx, ry, rw, rh);
        return x >= r.x && x < r.Right() && y >= r.y && y < r.Bottom();
    }
    static DexTap Tapped(DexTap::Kind kind, int index) { DexTap t; t.kind = kind; t.index = index; return t; }
    static bool OnHint(const Hints &h, int x, int y, float dx, DexTap &out)
    {
        for (int i = 0; i < h.count; i++)
            if (Inside(x, y, h.one[i].x, h.y, h.one[i].w, 46.f, dx))
            {
                // Two arrows on one chip: its left half is up, the right one down.
                const UI::Rect r = DZ::PageRect(h.one[i].x + dx, h.y, h.one[i].w, 46.f);
                out = Tapped(DexTap::Key, (int)(!h.one[i].upDown ? KeyOf(h.one[i].button) : x < r.x + r.w / 2 ? DexKeyUp : DexKeyDown));
                return true;
            }
        return false;
    }

    DexTap DexStyledHitTest(const DexView &v, int x, int y)
    {
        DexTap t;
        if (v.look == PartyLook::Current || v.screen == DexScreen::None || v.screen == DexScreen::Other) return t;
        const Skin &k = SkinOf(v.look);
        const float dx = k.honey ? 0.f : v.screen == DexScreen::Grid ? DZ::Side() : v.screen == DexScreen::Entry ? -DZ::Side() : 0.f;
        if (OnHint(HintsOf(v), x, y, dx, t) || v.screen == DexScreen::Entry) return t;
        if (v.screen == DexScreen::Top)
        {
            const float left = ContentX(k, TopAt);
            for (int i = 0; i < DexKinds; i++) if (v.open[i] && Inside(x, y, left, DexY + DexDy * i, TopW(k), DexH)) return Tapped(DexTap::Row, i);
            if (v.evaluation && Inside(x, y, left + EvalDx, EvalY, TopW(k) - EvalDx, EvalH)) return Tapped(DexTap::Row, DexTopEvaluation);
            return t;
        }
        const bool list = v.screen == DexScreen::List;
        const float left = ContentX(k, list ? ListAt : GridAt), w = k.right - left - (list ? 24.f : 0.f);
        for (int i = 0; i < (int)v.window.rows.size() && i < (list ? DexStyledRows : DexGridRows); i++)
            if (Inside(x, y, left, (list ? ListY : GridY) + RowDy * i, w, RowH, dx)) return Tapped(DexTap::Row, v.window.first + i);
        return t;
    }

    DexTap DexFormHitTest(const DexForm &f, int x, int y)
    {
        DexTap t;
        if (f.look == PartyLook::Current || OnHint(HintsOf(f), x, y, 0.f, t)) return t;
        const Skin &k = SkinOf(f.look);
        const float left = ContentX(k, SearchAt);
        for (int i = 0; i < (int)f.rows.size() && i < 7; i++)
            if (Inside(x, y, left, FormY(f, i), k.right - left, FieldH)) return Tapped(DexTap::Row, i);
        return t;
    }
}
