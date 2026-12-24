#include "Screens/SummaryStyled.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <functional>
#include <string>
#include <vector>

#include "Lang.hpp"
#include "Screens/BattleHud.hpp"
#include "Screens/MenuParts.hpp"
#include "Screens/PartyParts.hpp"
#include "UI/Design.hpp"
#include "UI/GameAssets.hpp"
#include "UI/PlateKit.hpp"
#include "UI/StyleD.hpp"
#include "UI/Theme.hpp"

namespace OneScreen
{
    namespace DZ = UI::Design;
    namespace P = UI::Plate;
    using namespace PartyParts;
    using P::Font;
    using P::Pen;
    using Screens::Hud::InCubic;
    using Screens::Hud::OutBackSoft;
    using Screens::Hud::OutCubic;
    using Screens::Hud::OutQuint;
    using UI::Color;
    using UI::Rgb;
    using UI::Theme::Button;
    using UI::Theme::Upper;

    PartyLook SummaryLookFor(UiStyle style, bool slices)
    {
        if (style == UiStyle::Current || !slices) return PartyLook::Current;
        return style == UiStyle::Honeycomb ? PartyLook::Honeycomb : PartyLook::Edge;
    }

    // --- Colours and places (1080p mockup px) ---

    static constexpr Color White = Rgb(0xFF, 0xFF, 0xFF), Ink = Rgb(0x0B, 0x15, 0x30), Gold = Rgb(0xFF, 0xD2, 0x3F), Dark = Rgb(0x3A, 0x24, 0x00);
    static constexpr Color Track = Rgb(0x0C, 0x10, 0x24), Unset = Rgb(0xFF, 0xFF, 0xFF, 0x4A), Unread = Rgb(0x6E, 0x6A, 0x84);

    // What the two looks set differently in the same places.
    struct Look
    {
        bool honey;
        Color label, soft, up, down;
        float x, w;                 // the page's column
        float labelSize;
    };
    static const Look Edge = { false, Rgb(0x9F, 0xD8, 0xFF), Rgb(0xBF, 0xE6, 0xFF), Rgb(0xFF, 0x8A, 0x7A), Rgb(0x7A, 0xB8, 0xFF), 824.f, 1048.f, 22.f };
    static const Look Honey = { true, Rgb(0xA8, 0xF0, 0xE0), Rgb(0xC8, 0xFF, 0xF2), Rgb(0xFF, 0x9A, 0x8A), Rgb(0x8A, 0xC4, 0xFF), 716.f, 1156.f, 20.f };

    struct Place { float x, y, w, h; };
    static Place MovePlace(bool honey, int i)
    {
        return honey ? Place{ 716.f, 144.f + 126.f * i, 1156.f, 104.f } : Place{ 824.f, 188.f + 116.f * i, 1048.f, 96.f };
    }

    // --- Words ---

    static const char Dash[] = "\xE2\x80\x93", EmptySlot[] = "\xE2\x80\x94";
    static std::string PageWord(int page)
    {
        return page == SummaryInfo ? TR("summary.page.info", "Info", "Summary page tab (L/R). Max 12")
             : page == SummaryStats ? TR("summary.page.stats", "Stats", "Summary page tab (L/R). Max 12")
                                    : TR("summary.page.moves", "Moves", "Summary page tab (L/R). Max 12");
    }
    static std::string HpWord(void) { return TR("mon.hp", "HP", "HP label, as the game abbreviates it. Max 3"); }
    static std::string AbilityWord(void) { return TR("mon.ability", "Ability", "Info row label. Max 14"); }
    static std::string NatureWord(void) { return TR("mon.nature", "Nature", "Info row label. Max 14"); }
    static std::string EvsWord(void) { return TR("summary.evs", "EVs", "Summary, Stats page: row with the total of all effort values. Max 8"); }
    static std::string StatWord(int i)
    {
        switch (i)
        {
        case 0:  return HpWord();
        case 1:  return TR("mon.stat.atk", "Attack", "Stat name, stats row. Max 12");
        case 2:  return TR("mon.stat.def", "Defense", "Stat name, stats row. Max 12");
        case 3:  return TR("mon.stat.spa", "Sp. Atk", "Stat name, stats row. Max 12");
        case 4:  return TR("mon.stat.spd", "Sp. Def", "Stat name, stats row. Max 12");
        default: return TR("mon.stat.spe", "Speed", "Stat name, stats row. Max 12");
        }
    }
    static std::string ShortStat(int i)
    {
        switch (i)
        {
        case 0:  return HpWord();
        case 1:  return TR("mon.short.atk", "Atk", "Stat on the hexagon/tile, abbreviated. Max 4");
        case 2:  return TR("mon.short.def", "Def", "Stat on the hexagon/tile, abbreviated. Max 4");
        case 3:  return TR("mon.short.spa", "SpA", "Stat on the hexagon/tile, abbreviated. Max 4");
        case 4:  return TR("mon.short.spd", "SpD", "Stat on the hexagon/tile, abbreviated. Max 4");
        default: return TR("mon.short.spe", "Spe", "Stat on the hexagon/tile, abbreviated. Max 4");
        }
    }
    static std::string Judge(u8 iv, bool hyper) { return JudgeWord(iv, hyper); }
    static std::string AtLevel(int level)
    {
        return Lang::Fill(TR("summary.at_level", "at Lv. {level}", "Summary, after the place where the Pok\xC3\xA9mon was met; {level} a number. Max 14"),
                          { { "level", std::to_string(level) } });
    }
    static std::string ToNext(const PartyMonView &m)
    {
        if (m.expToNext == 0 || m.level >= 100) return "";
        return Lang::Fill(TR("party.exp_to_level", "{exp} to Lv.{level}", "Party card, right of the EXP bar: points left to the next level; numbers. Max 15"),
                          { { "exp", Lang::Thousands(m.expToNext) }, { "level", std::to_string(m.level + 1) } });     // grouped as the total beside it
    }
    static std::string DexWord(bool alola)
    {
        return alola ? TR("dex.alola_no", "Alola No.", "Entry: number in the Alola dex. Max 12")
                     : TR("dex.national_no", "National No.", "Entry: National Pok\xC3\xA9" "dex number. Max 14");
    }
    static std::string Digits3(int n)
    {
        char out[16];
        std::snprintf(out, sizeof(out), "%03d", n);
        return out;
    }

    // --- Motion ---

    static float At(const SummaryClock &c, float from, float length, float (*ease)(float))
    {
        return c.still ? 1.f : Screens::Hud::K(c.shown, from, length, ease);
    }
    static float Out(const SummaryClock &c, float from, float length)
    {
        return c.still || c.close < 0.f ? 0.f : Screens::Hud::K(c.close, from, length, InCubic);
    }
    // Another Pokemon's details fade in.
    static float Fresh(const SummaryClock &c) { return c.still ? 1.f : Screens::Hud::K(c.mon, 0.f, 0.2f, OutCubic); }
    static bool Turning(const SummaryView &v, const SummaryClock &c) { return !c.still && c.fromPage >= 0 && c.fromPage != v.page; }
    static float Turn(const SummaryView &v, const SummaryClock &c) { return Turning(v, c) ? Screens::Hud::K(c.page, 0.f, 0.32f, OutCubic) : 1.f; }
    // How much tab or page `i` is the chosen one.
    static float Chosen(const SummaryView &v, const SummaryClock &c, int i)
    {
        const float p = Turn(v, c);
        return (Turning(v, c) && i == c.fromPage ? 1.f - p : 0.f) + (i == v.page ? p : 0.f);
    }
    static float Turned(PartyLook look) { return look == PartyLook::Honeycomb ? 0.12f + 7 * 0.045f + 0.38f : 0.32f; }

    // How far the window onto the game's 3D model is open: only at rest, once everything has come in, and
    // after another Pokemon came a little later, when the game has changed its model too.
    static float WindowOpen(const SummaryView &v, const SummaryClock &c)
    {
        if (!v.model || Blank(v.mon)) return 0.f;
        if (c.still) return 1.f;
        if (c.close >= 0.f) return 0.f;
        return std::min(Screens::Hud::K(c.shown, 0.8f, 0.25f, OutCubic), Screens::Hud::K(c.mon, 0.5f, 0.25f, OutCubic));
    }
    bool SummaryStyledMoving(PartyLook look, const SummaryClock &c, bool model)
    {
        if (look == PartyLook::Current || c.still) return false;
        if (model && c.close < 0.f && (c.shown < 1.05f || c.mon < 0.75f)) return true;
        return c.shown < 1.f || (c.fromPage >= 0 && c.page < Turned(look)) || (c.fromMove >= 0 && c.move < 0.2f) || c.mon < 0.2f
            || (c.close >= 0.f && c.close < 0.5f);
    }

    int SummaryMoveAt(const SummaryView &view, int cursor)
    {
        for (int i = std::max(0, std::min(cursor, 3)); i >= 0; i--)
            if (view.mon.moves[i] != 0) return i;
        for (int i = 0; i < 4; i++)
            if (view.mon.moves[i] != 0) return i;
        return -1;
    }
    int SummaryMoveStep(const SummaryView &view, int cursor, int step)
    {
        const int from = SummaryMoveAt(view, cursor);
        for (int k = 1; from >= 0 && k < 4; k++)
        {
            const int i = ((from + step * k) % 4 + 4) % 4;
            if (view.mon.moves[i] != 0) return i;
        }
        return from;
    }

    // --- The window onto the 3D model ---

    // The opening inside the ring, on the 1080p picture.
    static constexpr float DiscX = 388.f, DiscY = 328.f, DiscHole = 183.f;
    static constexpr float GemX = 48.f + 310.f, GemY = 144.f + 185.f, GemHoleW = 223.f, GemHoleH = 193.f;
    bool SummaryModelArea(PartyLook look, float &x, float &y, float &w, float &h)
    {
        if (look == PartyLook::Current) return false;
        w = look == PartyLook::Honeycomb ? GemHoleW : 2.f * DiscHole;
        h = look == PartyLook::Honeycomb ? GemHoleH : 2.f * DiscHole;
        x = (look == PartyLook::Honeycomb ? GemX : DiscX) - w / 2.f;
        y = (look == PartyLook::Honeycomb ? GemY : DiscY) - h / 2.f;
        const float k = DZ::Fit();              // a picture narrower than 16:9: the page is smaller
        x = 960.f + (x - 960.f) * k;
        y = 540.f + (y - 540.f) * k;
        w *= k;
        h *= k;
        return true;
    }
    // The Bag's background over the game's page, while the window is open with a round opening whose rim
    // lies under the ring (Edge) or the card (Honeycomb).
    static void Behind(UI::Canvas &canvas, bool honey, bool open)
    {
        const float k = DZ::Fit(), x = honey ? GemX : DiscX;
        const MenuParts::Hole hole = { 960.f + (x - 960.f) * k, 540.f + ((honey ? GemY : DiscY) - 540.f) * k, (honey ? 118.f : 192.f) * k };
        // On a picture narrower than 16:9 the leaves at the top go along, so that their gap stays on the opening.
        MenuParts::Backdrop(canvas, honey ? MenuParts::HoneyTone : MenuParts::EdgeTone, open ? &hole : nullptr, 90.f + hole.x - x);
    }

    // --- Tabs ---

    static Place TabPlace(bool honey, int i)
    {
        if (!honey) return Place{ 888.f + 246.f * i, 88.f, 230.f, 64.f };
        const Font f = { 28.f, 1000, false, 0.f, 0.f, 0.f };
        float x = 780.f;
        for (int k = 0; k < i; k++) x += P::TextWidth(PageWord(k), f) + 76.f;
        return Place{ x, 48.f, P::TextWidth(PageWord(i), f) + 56.f, 56.f };
    }
    static bool Inside(const UI::Rect &r, int x, int y) { return x >= r.x && x < r.Right() && y >= r.y && y < r.Bottom(); }
    int SummaryTabAt(const SummaryView &view, int x, int y)
    {
        if (view.look == PartyLook::Current || Blank(view.mon)) return -1;
        for (int i = 0; i < SummaryPages; i++)
        {
            const Place p = TabPlace(view.look == PartyLook::Honeycomb, i);
            if (Inside(DZ::PageRect(p.x, p.y, p.w, p.h), x, y)) return i;
        }
        return -1;
    }
    int SummaryMoveUnder(const SummaryView &view, int x, int y)
    {
        if (view.look == PartyLook::Current || Blank(view.mon) || view.page != SummaryMoves) return -1;
        for (int i = 0; i < 4; i++)
        {
            const Place p = MovePlace(view.look == PartyLook::Honeycomb, i);
            if (view.mon.moves[i] != 0 && Inside(DZ::PageRect(p.x, p.y, p.w, p.h), x, y)) return i;
        }
        return -1;
    }

    // --- Pieces ---

    static const char *BallSlice(const SummaryView &v, int i) { return v.balls[i] == 2 ? "ball_fnt_34" : v.balls[i] == 1 ? "ball_st_34" : "ball_ok_34"; }

    // A row's value, then smaller words after it, some with an up or down triangle; all of them
    // smaller together until they fit.
    struct Part { std::string text; Color colour; int arrow; float before; };
    static void Value(const Pen &pen, float x, float mid, float room, const std::string &text, const std::vector<Part> &parts, float rim, Color colour = White)
    {
        Font f = { 28.f, 1000, false, rim, rim > 0.f ? 2.f : 0.f, 0.f }, s = { 22.f, 900, false, rim, rim > 0.f ? 2.f : 0.f, 0.f };
        const auto width = [&](const Part &p) { return p.before + (p.arrow != 0 ? s.size * 0.62f + 6.f : 0.f) + P::TextWidth(p.text, s); };
        for (;; f.size -= 1.f, s.size = f.size * 22.f / 28.f)
        {
            float all = P::TextWidth(text, f);
            for (const Part &p : parts) all += width(p);
            if (all <= room || f.size <= 14.f) break;
        }
        pen.Text(text, x, mid, f, colour, Ink, DZ::Anchor::Mid);
        x += P::TextWidth(text, f);
        for (const Part &p : parts)
        {
            float at = x + p.before;
            if (p.arrow != 0)
            {
                const float a = s.size * 0.62f;
                pen.Arrow(p.arrow > 0, at + a / 2.f, mid, a, p.colour);
                at += a + 6.f;
            }
            pen.Text(p.text, at, mid, s, p.colour, Ink, DZ::Anchor::Mid);
            x += width(p);
        }
    }
    static std::vector<Part> NatureParts(const SummaryView &v, const Look &k, bool brief)
    {
        if (v.natureUp < 0 || v.natureDown < 0) return {};
        const auto word = [brief](int i) { return brief ? ShortStat(i) : StatWord(i); };
        return { { word(v.natureUp), k.up, 1, 14.f }, { word(v.natureDown), k.down, -1, 16.f } };
    }
    static std::string OrDash(const std::string &s) { return s.empty() ? std::string(Dash) : s; }

    // The game's six marks, our own drawing: circle, triangle, square, heart, star, diamond.
    static void Marking(const Pen &pen, int i, float cx, float cy, Color c)
    {
        const float r = 11.f;
        if (i == 0) { pen.Fill(cx - r, cy - r, 2.f * r, 2.f * r, r, c); return; }
        if (i == 1) { pen.Arrow(true, cx, cy, 2.2f * r, c); return; }
        if (i == 2) { pen.Fill(cx - 0.88f * r, cy - 0.88f * r, 1.76f * r, 1.76f * r, 0.f, c); return; }
        float xy[2 * 26];
        int n = 0;
        const auto put = [&](float x, float y) { xy[2 * n] = cx + x * r; xy[2 * n + 1] = cy + y * r; n++; };
        const float pi = 3.14159265f;
        if (i == 3)
        {
            put(0.f, -0.1f);
            for (int s = 0; s <= 20; s++)
            {
                const float t = 2.f * pi * s / 20.f, q = std::sin(t);
                put(1.05f * q * q * q, -(13.f * std::cos(t) - 5.f * std::cos(2.f * t) - 2.f * std::cos(3.f * t) - std::cos(4.f * t)) / 15.5f);
            }
        }
        else if (i == 4)
        {
            put(0.f, 0.f);
            for (int s = 0; s <= 10; s++)
            {
                const float a = -pi / 2.f + s * pi / 5.f, q = s % 2 ? 0.48f : 1.18f;
                put(std::cos(a) * q, std::sin(a) * q);
            }
        }
        else
        {
            put(0.f, -1.18f); put(0.92f, 0.f); put(0.f, 1.18f); put(-0.92f, 0.f);
        }
        pen.Path(xy, n, c);
    }
    static void Markings(const Pen &pen, const SummaryView &v, float x, float mid, float pitch)
    {
        for (int i = 0; i < 6; i++) Marking(pen, i, x + 12.f + pitch * i, mid, v.markings[i] != 0 ? Gold : Unset);
    }

    static std::string HaWord(void) { return TR("mon.ha", "HA", "Pill beside a hidden ability, abbreviated. Max 3"); }
    static const Font HaFont = { 18.f, 1000, false, 0.f, 0.f, 0.f };
    static float HaWidth(void) { return P::TextWidth(HaWord(), HaFont) + 22.f; }
    static void HiddenPill(const Pen &pen, float x, float mid)
    {
        const float w = HaWidth();
        pen.H3("mark_ha_28", x, mid - 14.f, w, 18.f, 18.f);
        pen.Text(HaWord(), x + w / 2.f, mid, HaFont, Dark, Ink, DZ::Anchor::Mid, DZ::Align::Center);
    }

    // The ability's name and, under it, what it does: 22 px on up to two lines, else 20 and smaller on three.
    static void Ability(const Pen &pen, const SummaryView &v, const Look &k, float x, float mid, float room, float rim)
    {
        const std::string name = OrDash(v.mon.ability);
        const bool hidden = v.mon.hiddenAbility;
        const Font f = P::Fit(Font{ 28.f, 1000, false, rim, rim > 0.f ? 2.f : 0.f, 0.f }, name, room - (hidden ? HaWidth() + 12.f : 0.f), 18.f);
        Font d = { 22.f, 900, false, 0.f, 0.f, 0.f };
        std::vector<std::string> lines;
        if (!v.abilityText.empty())
        {
            lines = P::WrapLines(d, v.abilityText, room);
            if (lines.size() > 2)
                for (d.size = 20.f; d.size > 12.f; d.size -= 1.f)
                {
                    lines = P::WrapLines(d, v.abilityText, room);
                    if (lines.size() <= 3) break;
                }
        }
        const float gap = lines.size() > 2 ? 6.f : 10.f, line = 1.25f * d.size;
        const float tall = 28.f + (lines.empty() ? 0.f : gap + line * lines.size()), top = mid - tall / 2.f;
        pen.Text(name, x, top + 14.f, f, White, Ink, DZ::Anchor::Mid);
        if (hidden) HiddenPill(pen, x + P::TextWidth(name, f) + 12.f, top + 14.f);
        for (size_t i = 0; i < lines.size(); i++)
            pen.Text(lines[i], x, top + 28.f + gap + line * (i + 0.5f), d, k.soft, Ink, DZ::Anchor::Mid);
    }

    // The types, then Pokerus and the status.
    static void Pills(const Pen &pen, const PartyMonView &m, float x, float y, float room)
    {
        const StatusLook st = StatusOf(m);
        const float pk = PokerusWidth(m.pokerus, 32.f);
        float h = 34.f;
        for (float least : { 34.f, 28.f, 22.f })
        {
            float need = (st.word.empty() ? 0.f : P::StatusPillWidth(st.word, 32.f) + 10.f) + (pk > 0.f ? pk + 10.f : 0.f) - 10.f;
            for (u8 t : m.types) if (t < 18) need += P::TypePillWidth(t, least) + 10.f;
            h = least;
            if (need <= room) break;
        }
        for (u8 t : m.types) if (t < 18) x += pen.TypePill(t, x, y + (34.f - h) / 2.f, h) + 10.f;
        if (pk > 0.f) { Pokerus(pen, m.pokerus, x, y + 1.f, 32.f); x += pk + 10.f; }
        if (!st.word.empty()) pen.StatusPill(st.word, x, y + 1.f, st.fill, 32.f);
    }

    // Held item and Poke Ball on one line.
    static void Carried(const Pen &pen, const SummaryView &v, const Look &k, float x, float y, float room, float gap, u16 weight, float rim)
    {
        const bool none = v.mon.itemId == 0;
        const std::string item = none ? std::string(TR("mon.no_item", "No item", "Value when nothing is held. Max 16")) : v.mon.item;
        Font f = { 24.f, weight, false, rim, 2.f, 0.f };
        const auto all = [&]() { return 34.f + P::TextWidth(item, f) + (v.ball.empty() ? 0.f : gap + 34.f + P::TextWidth(v.ball, f)); };
        while (all() > room && f.size > 13.f) f.size -= 1.f;
        const float mid = y + 12.f;
        pen.Slice("s_bag_26", x, mid - 13.f);
        pen.Text(item, x + 34.f, mid, f, none ? k.soft : White, Ink, DZ::Anchor::Mid);
        if (v.ball.empty()) return;
        x += 34.f + P::TextWidth(item, f) + gap;
        pen.Slice("ball_ok_26", x, mid - 13.f);
        pen.Text(v.ball, x + 34.f, mid, f, White, Ink, DZ::Anchor::Mid);
    }

    static void Chips(const Pen &pen, const SummaryView &v, float left, float right, float y, float onMoves)
    {
        const std::string back = PartyWord("Back"), page = PartyWord("Game page");
        const std::string order = TR("summary.reorder", "Reorder", "Button hint beside A on the Moves page: change the order of the moves. Max 14");
        const std::string other = TR("summary.other_mon", "Pok\xC3\xA9mon", "Button hint beside the up/down arrows: previous or next Pok\xC3\xA9mon. Max 10");
        const std::string pick = TR("summary.choose_move", "Move", "Button hint beside the left/right arrows on the Moves page: previous or next move. Max 10");
        const bool moves = !Blank(v.mon), more = v.count > 1;
        float size = 22.f;
        const auto need = [&]() {
            return P::ChipWidth(back, size) + 16.f + P::ChipWidth(page, size) + (moves ? 32.f + P::ChipWidth(order, size) + P::ChipWidth(pick, size) : 0.f)
                 + (more ? 16.f + P::ChipWidth(other, size) : 0.f);
        };
        while (need() > right - left && size > 14.f) size -= 1.f;
        float x = left;
        x += pen.Chip(x, y, Button::B, back, size) + 16.f;
        x += pen.Chip(x, y, Button::Y, page, size) + 16.f;
        if (moves && onMoves > 0.f)
        {
            const Pen own = pen.Faded(onMoves);
            x += own.Chip(x, y, Button::A, order, size) + 16.f;
            own.ChipOf("s_leftright_32", x, y, pick, size);
        }
        if (more) pen.ChipOf("button_updown_32", right - P::ChipWidth(other, size), y, other, size);
    }

    // The two halves of the detail box's change: the old move's out, then the new one's in.
    static void MoveSwap(const SummaryView &v, const SummaryClock &c, int &show, float &alpha, float &p)
    {
        const int at = SummaryMoveAt(v, v.moveCursor);
        const bool changing = !c.still && c.fromMove >= 0 && c.fromMove != at && c.fromMove < 4 && v.mon.moves[c.fromMove] != 0;
        p = changing ? Screens::Hud::K(c.move, 0.f, 0.2f, OutCubic) : 1.f;
        show = changing && p < 0.5f ? c.fromMove : at;
        alpha = !changing ? 1.f : p < 0.5f ? 1.f - 2.f * p : 2.f * p - 1.f;
    }
    static float MoveChosen(const SummaryView &v, const SummaryClock &c, int i)
    {
        int show;
        float alpha, p;
        MoveSwap(v, c, show, alpha, p);
        const int at = SummaryMoveAt(v, v.moveCursor);
        return (p < 1.f && i == c.fromMove ? 1.f - p : 0.f) + (i == at ? p : 0.f);
    }

    static std::string MoveName(const PartyMonView &m, int i)
    {
        if (!m.moveNames[i].empty()) return m.moveNames[i];
        const UI::GameAssets *assets = UI::GetGameAssets();
        const std::string name = assets != nullptr ? assets->MoveName(m.moves[i]) : std::string();
        char number[16];
        std::snprintf(number, sizeof(number), "Move %u", m.moves[i]);
        return name.empty() ? std::string(number) : name;
    }

    static void MovePlate(const Pen &pen, const PartyMonView &m, int i, const Look &k, float sel)
    {
        const float w = k.w, h = k.honey ? 104.f : 96.f, mid = h / 2.f;
        if (m.moves[i] == 0)
        {
            pen.Slice(k.honey ? "hc_s_move_empty_1156x104" : "s_move_empty_1048x96", 0.f, 0.f);
            pen.Text(EmptySlot, w / 2.f, mid, Font{ 34.f, 1000, false, 0.f, 0.f, 0.f }, Rgb(0xFF, 0xFF, 0xFF, 0x99), Ink, DZ::Anchor::Mid, DZ::Align::Center);
            return;
        }
        const UI::GameAssets *assets = UI::GetGameAssets();
        const UI::MoveInfo info = assets != nullptr ? assets->Move(m.moves[i]) : UI::MoveInfo();
        const u8 type = info.valid && info.type < 18 ? info.type : 0;
        const Color ink = P::TypeInk(type, 0.62f);
        char slice[56];
        std::snprintf(slice, sizeof(slice), k.honey ? "hc_s_move_%s_1156x104" : "s_move_%s_1048x96", P::TypeSlug(type));
        if (sel < 1.f) pen.Slice(slice, 0.f, 0.f);
        std::snprintf(slice, sizeof(slice), k.honey ? "hc_s_move_%s_1156x104_sel" : "s_move_%s_1048x96_sel", P::TypeSlug(type));
        pen.Slice(slice, 0.f, 0.f, sel);
        // PP, from the right.
        std::string pp = std::to_string(m.pp[i]);
        if (info.valid && info.pp != 0) pp += "/" + std::to_string(info.pp * (5 + std::min<u8>(m.ppUps[i], 3)) / 5);
        const float right = k.honey ? 1085.f : 998.f;
        const Font n = { k.honey ? 30.f : 32.f, 1000, false, k.honey ? 2.2f : 2.4f, 2.f, 0.f };
        const Font word = { k.honey ? 18.f : 19.f, 1000, false, n.rim, 2.f, 1.f };
        const std::string ppWord = TR("move.pp", "PP", "PP label, as the game abbreviates it. Max 3");
        const float ppLeft = right - P::TextWidth(pp, n) - (k.honey ? 6.f : 8.f);
        pen.Text(pp, right, mid, n, White, ink, DZ::Anchor::Mid, DZ::Align::Right);
        pen.Text(ppWord, ppLeft, mid + 0.329f * n.size, word, White, ink, DZ::Anchor::Baseline, DZ::Align::Right);
        // Type, category, name.
        const float pillX = k.honey ? 50.f : 42.6f;
        float after = pillX;
        if (info.valid)
        {
            static const char *const cats[3] = { "cat_stat_32", "cat_phys_32", "cat_spec_32" };
            after += pen.TypePill(type, pillX, mid - 14.f, 28.f);
            pen.Slice(cats[info.category < 3 ? info.category : 0], k.honey ? 875.f : after + 10.f, mid - 16.f);
            if (!k.honey) after += 42.f;
        }
        const float x = std::max(k.honey ? 200.f : 232.6f, after + (k.honey ? 12.f : 14.f));
        const float end = k.honey ? 861.f : ppLeft - P::TextWidth(ppWord, word) - 16.f;
        const std::string name = MoveName(m, i);
        const Font f = P::Fit(Font{ k.honey ? 38.f : 40.f, 1000, true, k.honey ? 2.6f : 2.8f, 3.f, 0.f }, name, end - x, 18.f);
        pen.Text(name, x, mid, f, White, ink, DZ::Anchor::Mid);
    }

    static void MoveDetails(const Pen &pen, const SummaryView &v, const Look &k, int i)
    {
        const UI::GameAssets *assets = UI::GetGameAssets();
        const UI::MoveInfo info = assets != nullptr && i >= 0 ? assets->Move(v.mon.moves[i]) : UI::MoveInfo();
        if (!info.valid) return;
        const std::string value[3] = {
            info.power > 1 ? std::to_string(info.power) : std::string(Dash),
            info.accuracy >= 1 && info.accuracy <= 100 ? std::to_string(info.accuracy) : std::string(Dash),
            info.category == 1 ? TR("move.cat.physical", "Physical", "Move category. Max 10")
          : info.category == 2 ? TR("move.cat.special", "Special", "Move category. Max 10") : TR("move.cat.status", "Status", "Move category. Max 10"),
        };
        const std::string label[3] = {
            Upper(TR("move.power", "Power", "Move detail label. Max 12")), Upper(TR("move.accuracy", "Accuracy", "Move detail label. Max 12")),
            Upper(TR("move.category", "Category", "Move detail label. Max 12")),
        };
        const float x0 = k.honey ? 40.f : 30.f, step = k.honey ? 280.f : 260.f;
        for (int c = 0; c < 3; c++)
        {
            const float room = c < 2 ? step - 20.f : k.w - x0 - 2.f * step - 40.f;
            const Font lf = P::Fit(Font{ 20.f, (u16)(k.honey ? 900 : 1000), false, 0.f, 0.f, 1.5f }, label[c], room, 13.f);
            pen.Text(label[c], x0 + step * c, k.honey ? 40.f : 26.f, lf, k.label, Ink);
            pen.Text(value[c], x0 + step * c, k.honey ? 72.f : 56.f, P::Fit(Font{ k.honey ? 38.f : 36.f, 1000, false, 3.f, 4.f, 0.f }, value[c], room, 20.f), White, Ink);
        }
        const std::string text = v.mon.moves[i] < assets->moveDescriptions.size() ? assets->moveDescriptions[v.mon.moves[i]] : std::string();
        if (text.empty()) return;
        const float room = k.w - 2.f * x0, top = k.honey ? 146.f : 124.f;
        Font f = { 26.f, 800, false, k.honey ? 2.2f : 2.f, 2.f, 0.f };
        std::vector<std::string> lines = P::WrapLines(f, text, room);
        while (lines.size() > 3 && f.size > 16.f)
        {
            f.size -= 1.f;
            lines = P::WrapLines(f, text, room);
        }
        for (size_t n = 0; n < lines.size(); n++) pen.Text(lines[n], x0, top + 1.35f * f.size * (n + 0.5f), f, White, Ink, DZ::Anchor::Mid);
    }

    // --- Alola Edge ---

    static void EdgeRow(const Pen &pen, float x, float y, float w, float h, float key, const std::string &label, float top = 0.f)
    {
        pen.Fill(x, y, w, h, 12.f, Rgb(0x08, 0x18, 0x46, 0x6B));
        if (key > 0.f)
        {
            // Rounded on the left only.
            pen.Fill(x, y, key, h, 12.f, Rgb(0x08, 0x14, 0x3C, 0x8C));
            const Font f = P::Fit(Font{ 22.f, 1000, false, 0.f, 0.f, 1.f }, label, key - 32.f, 13.f);
            pen.Text(label, x + 22.f, top > 0.f ? y + top + 11.f : y + h / 2.f, f, Edge.label, Ink, DZ::Anchor::Mid);
        }
        pen.Ring(x, y, w, h, 12.f, 2.f, Rgb(0xFF, 0xFF, 0xFF, 0x1A));
    }

    struct InfoRow { std::string label, value; std::vector<Part> parts; };
    static std::vector<InfoRow> InfoRows(const SummaryView &v, const Look &k)
    {
        const PartyMonView &m = v.mon;
        std::vector<InfoRow> rows;
        const auto part = [&k](const std::string &s, float before = 14.f) { return std::vector<Part>{ { s, k.soft, 0, before } }; };
        const InfoRow nature = { NatureWord(), OrDash(m.nature), m.nature.empty() ? std::vector<Part>() : NatureParts(v, k, false) };
        const InfoRow trainer = { TR("summary.trainer", "Original Trainer", "Summary, Info page: row label. Max 18"), OrDash(v.trainer),
                                  v.trainerId.empty() ? std::vector<Part>() : part(TR("mon.id", "ID No.", "Info row label, trainer ID. Max 8") + (" " + v.trainerId)) };
        // Edge has the number here, Honeycomb on its card, with the species.
        if (!k.honey) rows.push_back({ DexWord(v.alolaNo), v.dexNo != 0 ? Digits3(v.dexNo) : std::string(Dash), part(m.species) });
        if (!k.honey) rows.push_back(trainer);
        rows.push_back(nature);
        if (!v.characteristic.empty()) rows.push_back({ TR("mon.characteristic", "Characteristic", "Info row label; the value is the game's characteristic line. Max 16"), v.characteristic, {} });
        if (k.honey) rows.push_back(trainer);
        rows.push_back({ TR("mon.met", "Met", "Info row label; the value is the game's met text. Max 12"),
                         v.place.empty() ? std::string(TR("summary.elsewhere", "Elsewhere", "Summary, Met row: not a place in this game (another game, an event). Max 20")) : v.place,
                         v.hatched ? part(TR("summary.hatched", "from an Egg", "Summary, Met row, after the place: it hatched there. Max 16"))
                                   : v.metLevel != 0 ? part(AtLevel(v.metLevel)) : std::vector<Part>() });
        const std::string next = ToNext(m);
        rows.push_back({ TR("summary.exp", "Exp. Points", "Summary, Info page: row label. Max 14"), Lang::Thousands(v.exp), next.empty() ? std::vector<Part>() : part(next) });
        for (InfoRow &r : rows) r.label = Upper(r.label);
        return rows;
    }

    static void EdgeInfo(const Pen &pen, const SummaryView &v)
    {
        const Look &k = Edge;
        const PartyMonView &m = v.mon;
        if (m.egg)
        {
            EdgeRow(pen, k.x, 188.f, k.w, 60.f, 250.f, Upper(TR("summary.hatch", "Hatch", "Summary of an Egg: label of the line that says how close it is. Max 12")));
            Value(pen, k.x + 274.f, 218.f, 752.f, HatchText(m.hatchCycles), {}, 0.f);
            return;
        }
        float y = 188.f;
        const std::vector<InfoRow> rows = InfoRows(v, k);
        for (const InfoRow &r : rows)
        {
            const bool exp = &r == &rows.back();
            EdgeRow(pen, k.x, y, k.w, 60.f, 250.f, r.label);
            Value(pen, k.x + 274.f, y + (exp ? 25.f : 30.f), 752.f, r.value, r.parts, 0.f);
            if (exp)
            {
                pen.Fill(k.x + 274.f, y + 48.f, 752.f, 8.f, 4.f, Track);
                pen.Stretched("fill_exp", k.x + 274.f, y + 48.f, 752.f * std::max(0.f, std::min(1.f, m.expFrac)), 8.f);
            }
            y += 76.f;
        }
        y += 8.f;
        EdgeRow(pen, k.x, y, k.w, 132.f, 250.f, Upper(AbilityWord()), 20.f);
        Ability(pen, v, k, k.x + 274.f, y + 66.f, 752.f, 0.f);
        y += 148.f;
        EdgeRow(pen, k.x, y, k.w, 60.f, 250.f, Upper(TR("summary.markings", "Markings", "Summary, Info page: the row with the six marks you can set. Max 14")));
        Markings(pen, v, k.x + 274.f, y + 30.f, 43.f);
    }

    static void Radar(const Pen &pen, const SummaryView &v, float cx, float cy, float r)
    {
        static const int order[6] = { 0, 1, 2, 5, 4, 3 };       // HP on top, then clockwise Atk, Def, Spe, SpD, SpA
        const auto at = [&](int i, float d, float &x, float &y) {
            const float a = (i - 1.5f) * 3.14159265f / 3.f;
            x = cx + std::cos(a) * d;
            y = cy + std::sin(a) * d;
        };
        const auto hexagon = [&](const std::function<float(int)> &d, Color fill, Color line, float width) {
            float xy[12];
            for (int i = 0; i < 6; i++) at(i, d(i), xy[2 * i], xy[2 * i + 1]);
            if (fill.a != 0)
            {
                float fan[16] = { cx, cy };         // the values' shape needn't be convex: from the middle
                for (int i = 0; i < 7; i++) { fan[2 * i + 2] = xy[2 * (i % 6)]; fan[2 * i + 3] = xy[2 * (i % 6) + 1]; }
                pen.Path(fan, 8, fill);
            }
            for (int i = 0; i < 6; i++) pen.Line(xy[2 * i], xy[2 * i + 1], xy[2 * ((i + 1) % 6)], xy[2 * ((i + 1) % 6) + 1], width, line);
        };
        hexagon([r](int) { return r; }, Rgb(0x08, 0x14, 0x3C, 0x80), White, 4.f);
        for (float f : { 0.33f, 0.66f }) hexagon([r, f](int) { return r * f; }, Rgb(0, 0, 0, 0), Rgb(0xFF, 0xFF, 0xFF, 0x40), 2.f);
        for (int i = 0; i < 6; i++)
        {
            float x, y;
            at(i, r, x, y);
            pen.Line(cx, cy, x, y, 2.f, Rgb(0xFF, 0xFF, 0xFF, 0x33));
        }
        const float most = 1.15f * std::max<u16>(1, *std::max_element(v.stats, v.stats + 6));
        hexagon([&](int i) { return r * std::max(0.12f, v.stats[order[i]] / most); }, Rgb(0x3F, 0xE0, 0xA8, 0xCC), Rgb(0xB8, 0xFF, 0xE6), 4.f);
        for (int i = 0; i < 6; i++)
        {
            const int s = order[i];
            float x, y;
            at(i, r + 40.f, x, y);
            const std::string name = ShortStat(s), value = std::to_string(v.stats[s]);
            const Font f = { 22.f, 1000, false, 2.4f, 2.f, 0.f }, n = { 26.f, 1000, false, 2.4f, 2.f, 0.f };
            if (std::fabs(x - cx) > 9.f)
            {
                const float side = x > cx ? 1.f : -1.f, half = std::max(P::TextWidth(name, f), P::TextWidth(value, n)) / 2.f;
                x = cx + side * std::max(std::fabs(x - cx), r * 0.866f + 10.f + half);
            }
            pen.Text(name, x, y - 15.f, f, s == v.natureUp ? Edge.up : s == v.natureDown ? Edge.down : White, Ink, DZ::Anchor::Mid, DZ::Align::Center);
            pen.Text(value, x, y + 12.6f, n, White, Ink, DZ::Anchor::Mid, DZ::Align::Center);
        }
    }

    static int EvTotal(const PartyMonView &m)
    {
        int t = 0;
        for (u8 e : m.evs) t += e;
        return t;
    }

    static void EdgeStats(const Pen &pen, const SummaryView &v)
    {
        const Look &k = Edge;
        const PartyMonView &m = v.mon;
        Radar(pen, v, 1014.f, 324.f, 90.f);
        const auto row = [&](int i, const std::string &label, const std::string &value, const std::vector<Part> &parts) {
            const float y = 218.f + 76.f * i;
            EdgeRow(pen, 1254.f, y, 618.f, 60.f, 180.f, Upper(label));
            Value(pen, 1454.f, y + 30.f, 396.f, value, parts, 0.f);
        };
        row(0, NatureWord(), OrDash(m.nature), m.nature.empty() ? std::vector<Part>() : NatureParts(v, k, true));
        row(1, EvsWord(), std::to_string(EvTotal(m)), { { "/ 510", k.soft, 0, 10.f } });
        row(2, AbilityWord(), OrDash(m.ability), {});

        const std::string judge = Upper(TR("mon.iv", "IV", "Column label: individual value. Max 4") + (" \xC2\xB7 " + PartyWord("Judge")));
        const auto head = [&](const std::string &text, float x, float room, bool right = false) {
            const Font f = P::Fit(Font{ 20.f, 1000, false, 0.f, 0.f, 1.5f }, text, room, 13.f);
            pen.Text(text, x, 494.f + (20.f - f.size) / 2.f, f, k.label, Ink, DZ::Anchor::Top, right ? DZ::Align::Right : DZ::Align::Left);
        };
        head(Upper(TR("summary.stat", "Stat", "Summary, Stats page: column of the stats' names. Max 8")), 846.f, 96.f);
        head(Upper(TR("summary.value", "Value", "Summary, Stats page: column of the stats' numbers. Max 8")), 1044.f, 92.f, true);
        head(Upper(TR("mon.base", "Base", "Label of the base stat bar. Max 6")), 1154.f, 300.f);
        head(judge, 1494.f, 236.f);
        head(TR("mon.ev", "EV", "Column label: effort value. Max 4") + std::string(" / 252"), 1744.f, 120.f);
        for (int i = 0; i < 6; i++)
        {
            const float y = 530.f + 62.f * i, mid = y + 26.f;
            EdgeRow(pen, k.x, y, k.w, 52.f, 0.f, "");
            const bool up = i == v.natureUp, down = i == v.natureDown;
            const Color c = up ? k.up : down ? k.down : White;
            const std::string name = StatWord(i), value = std::to_string(v.stats[i]);
            const Font n = { 30.f, 1000, false, 2.4f, 2.f, 0.f };
            const float left = 1044.f - P::TextWidth(value, n) - 12.f - (up || down ? 24.f : 0.f);
            const Font f = P::Fit(Font{ 26.f, 1000, false, 2.f, 2.f, 0.f }, name, left - 846.f, 13.f);
            pen.Text(name, 846.f, mid, f, c, Ink, DZ::Anchor::Mid);
            if (up || down) pen.Arrow(up, 846.f + P::TextWidth(name, f) + 16.f, mid, 16.f, c);
            pen.Text(value, 1044.f, mid, n, White, Ink, DZ::Anchor::Mid, DZ::Align::Right);
            pen.GaugeOf(v.base[i] >= 75 ? "fill_base_high" : "fill_base_low", 1154.f, mid - 11.f, 300.f, 22.f, v.base[i] / 150.f, P::Look::Edge);
            // On the bar's dark end; a long bar runs under it, so it gets an outline.
            if (v.base[i] != 0) pen.Text(std::to_string(v.base[i]), 1444.f, mid, Font{ 17.f, 1000, false, 2.f, 0.f, 0.f }, k.soft, Ink, DZ::Anchor::Mid, DZ::Align::Right);
            const std::string iv = std::to_string(m.ivs[i]), word = Judge(m.ivs[i], m.hyperTrained[i]);
            const Font ivf = { 26.f, 1000, false, 2.f, 2.f, 0.f };
            pen.Text(iv, 1494.f, mid, ivf, White, Ink, DZ::Anchor::Mid);
            const float wx = 1494.f + P::TextWidth(iv, ivf) + 8.f;
            pen.Text(word, wx, mid, P::Fit(Font{ 21.f, 1000, false, 2.f, 2.f, 0.f }, word, 1732.f - wx, 13.f),
                     m.ivs[i] >= 30 || m.hyperTrained[i] ? Gold : k.soft, Ink, DZ::Anchor::Mid);
            const std::string ev = std::to_string(m.evs[i]);
            // The bar gives way to three digits: they need the room.
            const float barW = std::min(120.f, 1850.f - P::TextWidth(ev, ivf) - 10.f - 1744.f), frac = std::min(1.f, m.evs[i] / 252.f);
            pen.Fill(1742.f, mid - 10.f, barW + 4.f, 20.f, 10.f, Rgb(0xFF, 0xFF, 0xFF, 0x2E));
            pen.Fill(1744.f, mid - 8.f, barW, 16.f, 8.f, Track);
            if (m.evs[i] != 0) pen.Fill(1744.f, mid - 8.f, std::max(16.f, barW * frac), 16.f, 8.f, m.evs[i] >= 252 ? Gold : Rgb(0x3F, 0xD8, 0xFF));
            pen.Text(ev, 1850.f, mid, ivf, White, Ink, DZ::Anchor::Mid, DZ::Align::Right);
        }
    }

    static void EdgeMoves(const Pen &pen, const SummaryView &v, const SummaryClock &c)
    {
        for (int pass = 0; pass < 2; pass++)
            for (int i = 0; i < 4; i++)
            {
                const float sel = v.mon.moves[i] != 0 ? MoveChosen(v, c, i) : 0.f;
                if ((sel > 0.5f) != (pass == 1)) continue;
                const Place p = MovePlace(false, i);
                MovePlate(pen.At(p.x, p.y - 3.f * sel), v.mon, i, Edge, sel);
            }
        EdgeRow(pen, 824.f, 664.f, 1048.f, 250.f, 0.f, "");
        int show;
        float alpha, p;
        MoveSwap(v, c, show, alpha, p);
        MoveDetails(pen.At(824.f, 664.f).Faded(alpha), v, Edge, show);
    }

    static void EdgeIdentity(const Pen &pen, const SummaryView &v, float fresh, float open)
    {
        const PartyMonView &m = v.mon;
        const Look &k = Edge;
        // Flowers (mockups export/menu-flowers): the leaves lie under the portrait and the party balls,
        // 100 px lower with an Egg's or "?"'s disc; the bloom goes over them below.
        const float nest = Blank(m) ? 100.f : 0.f;
        pen.Slice("s_flora_nest_600", 88.f, 28.f + nest);
        if (v.count > 1)
            for (int i = 0; i < std::min(v.count, 6); i++)
            {
                if (i == v.pos) pen.Slice("s_ballring_44", 48.f + 52.f * i, 48.f);
                pen.Slice(BallSlice(v, i), 53.f + 52.f * i, 53.f);
            }
        const Pen in = pen.Faded(fresh);
        if (Blank(m))
        {
            in.Slice("s_disc_egg_400", 188.f, 228.f);
            pen.Slice("s_flora_nest_bloom_112", 174.f, 400.f + nest);
            if (!m.valid)
            {
                in.Text("?", 388.f, 428.f, Font{ 270.f, 1000, false, 0.f, 0.f, 0.f }, Unread, Ink, DZ::Anchor::Mid, DZ::Align::Center);
                return;
            }
            in.Slice("s_egg_270", 388.f - 108.f, 428.f - 135.f);
            in.Text(TR("mon.egg", "Egg", "Name shown for an Egg. Max 10"), 388.f, 688.f, Font{ 60.f, 1000, true, 3.f, 4.f, 0.f }, White, Ink, DZ::Anchor::Top, DZ::Align::Center);
            return;
        }
        char name[48];
        const char *slug = P::TypeSlug(FirstType(m));
        std::snprintf(name, sizeof(name), "s_portrait_%s_400", slug);
        if (open < 1.f)
        {
            const Pen icon = in.Faded(1.f - open);
            icon.Slice(name, 188.f, 128.f);
            Sprite(icon, m, 388.f, 334.f, 300.f, 8.f);
        }
        if (open > 0.f)
        {
            std::snprintf(name, sizeof(name), "s_window_%s_400", slug);
            in.Slice(name, 188.f, 128.f);
        }
        pen.Slice("s_flora_nest_bloom_112", 174.f, 400.f);
        std::snprintf(name, sizeof(name), "s_backing_%s_728x284", slug);
        in.Slice(name, 24.f, 554.f);
        const Font lv = { 46.f, 1000, false, 3.f, 4.f, 0.f };
        const float word = 46.f * 0.62f;
        NameLine(in, m, 48.f, 576.f, 54.f, Font{ 54.f, 1000, true, 3.f, 4.f, 0.f }, 680.f, 18.f, 728.f - Pen::LevelWidth(m.level, lv, word), Ink, false, 12.f);
        in.Level(m.level, 728.f, 580.f, lv, word, Gold, White, Ink);
        Pills(in, m, 48.f, 652.f, 680.f);
        Carried(in, v, k, 48.f, 716.f, 680.f, 28.f, 900, 2.f);
        in.Text(HpWord(), 48.f, 778.f, Font{ 22.f, 1000, false, 2.f, 2.f, 1.5f }, k.label, Ink);
        in.Gauge(104.f, 774.f, 454.f, 30.f, HpFrac(m), P::Look::Edge);
        in.Count(m.hp, m.maxHp, 728.f, 770.f, Font{ 38.f, 1000, false, 3.f, 4.f, 0.f }, 26.f, Ink, true);
    }

    static void DrawEdge(const Pen &screen, const SummaryView &v, const SummaryClock &c)
    {
        const float out = Out(c, 0.f, 0.35f), fresh = Fresh(c);
        const Pen side = screen.At((1.f - At(c, 0.1f, 0.5f, OutQuint) + out) * (1224.f + DZ::Side()), 0.f);
        // On a wider picture the panel runs on to its edge.
        if (DZ::Side() <= 0.f) side.Slice("s_panel_1144x984", 776.f, 48.f);
        else side.H3("s_panel_1144x984", 776.f, 48.f, 1144.f + DZ::Side(), 110.f, 12.f);
        side.Slice("s_flora_panel", 776.f + DZ::Side(), 48.f);       // at the panel's right end
        side.Slice("p_flora_title_92", 736.f, 10.f);
        const float ii = At(c, 0.25f, 0.5f, OutQuint);
        EdgeIdentity(screen.At(-(1.f - ii) * 120.f - out * 160.f, 0.f).Faded(2.f * ii).Faded(1.f - out), v, fresh, WindowOpen(v, c));
        const bool blank = Blank(v.mon);
        if (!blank)
        {
            side.Chip(824.f, 97.f, Button::L, "");
            side.Chip(1872.f - P::ChipWidth(""), 97.f, Button::R, "");
            for (int i = 0; i < SummaryPages; i++)
            {
                const float sel = Chosen(v, c, i);
                const Place p = TabPlace(false, i);
                const Pen tab = side.At(p.x, p.y - 3.f * sel).Faded(0.62f + 0.38f * sel);
                if (sel < 1.f) tab.Slice("s_tab_230x64", 0.f, 0.f);
                tab.Slice("s_tab_230x64_sel", 0.f, 0.f, sel);
                const std::string word = PageWord(i);
                tab.Text(word, 115.f, 32.f, P::Fit(Font{ 30.f, 1000, true, 2.6f, 3.f, 0.f }, word, 186.f, 18.f), White, Ink, DZ::Anchor::Mid, DZ::Align::Center);
            }
        }
        const Pen body = side.Faded(2.f * At(c, 0.4f, 0.3f, OutCubic)).Faded(1.f - out).Faded(fresh);
        if (blank) { if (v.mon.valid) EdgeInfo(body, v); }
        else
        {
            // The old page out to the left in the first half, the new one in from the right in the second.
            const float p = Turn(v, c);
            const bool old = p < 0.5f;
            const int page = old ? c.fromPage : v.page;
            const float w = p >= 1.f ? 1.f : old ? 1.f - 2.f * p : 2.f * p - 1.f;
            const Pen pen = body.At((1.f - w) * (old ? -60.f : 60.f), 0.f).Faded(w);
            if (page == SummaryStats) EdgeStats(pen, v);
            else if (page == SummaryMoves) EdgeMoves(pen, v, c);
            else EdgeInfo(pen, v);
        }
        const float ci = At(c, 0.55f, 0.3f, OutCubic) * (1.f - out);
        Chips(side.Faded(ci), v, 824.f, 1872.f, 942.f, Chosen(v, c, SummaryMoves));
    }

    // --- Honeycomb ---

    static void HoneyIdentity(const Pen &pen, const SummaryView &v, float fresh, float open)
    {
        const PartyMonView &m = v.mon;
        const Look &k = Honey;
        pen.Slice(open > 0.f ? "hc_s_window_card" : "hc_s_card_620x816", 0.f, 0.f);
        pen.Slice("hc_s_flora_card", 0.f, 0.f);
        pen.Slice("hc_s_flora_corner_216", 490.f, 680.f);      // clear of the footer's hints
        const Pen in = pen.Faded(fresh);
        if (Blank(m))
        {
            in.Slice("hc_s_gem_egg_400", 110.f, 150.f);
            if (!m.valid)
            {
                in.Text("?", 310.f, 320.f, Font{ 250.f, 1000, false, 0.f, 0.f, 0.f }, Unread, Ink, DZ::Anchor::Mid, DZ::Align::Center);
                return;
            }
            in.Slice("hc_s_egg_250", 210.f, 201.f);
            in.Text(TR("mon.egg", "Egg", "Name shown for an Egg. Max 10"), 310.f, 560.f, Font{ 56.f, 1000, true, 3.f, 4.f, 0.f }, White, Ink, DZ::Anchor::Top, DZ::Align::Center);
            return;
        }
        char name[48];
        std::snprintf(name, sizeof(name), "hc_s_gem_%s_330", P::TypeSlug(FirstType(m)));
        if (open < 1.f)
        {
            const Pen icon = in.Faded(1.f - open);
            icon.Slice(name, 145.f, 40.f);
            Sprite(icon, m, 310.f, 185.f, 218.f);
        }
        if (open > 0.f)
        {
            std::snprintf(name, sizeof(name), "hc_s_window_%s_330", P::TypeSlug(FirstType(m)));
            in.Slice(name, 145.f, 40.f);
        }
        const Font lv = { 30.f, 1000, false, 0.f, 0.f, 0.f }, label = { 20.f, 900, false, 0.f, 0.f, 1.5f };
        const float w = Pen::LevelWidth(m.level, lv, 18.f) + 28.f;
        NameLine(in, m, 36.f, 364.f, 50.f, Font{ 50.f, 1000, true, 3.f, 4.f, 0.f }, 548.f, 18.f, 584.f - w, Ink, true, 10.f);
        in.H3("hc_s_lv_40", 584.f - w, 370.f, w, 25.f, 24.f);
        in.Level(m.level, 584.f - 14.f, 375.f, lv, 18.f, Dark, Dark, Ink);
        const std::string species = m.species + (v.dexNo != 0 ? " \xC2\xB7 " + DexWord(v.alolaNo) + " " + Digits3(v.dexNo) : std::string());
        const Font sp = P::Fit(Font{ 22.f, 900, false, 0.f, 0.f, 0.f }, species, 548.f, 14.f);
        in.Text(species, 36.f, 428.f + (22.f - sp.size) / 2.f, sp, k.soft, Ink);
        Pills(in, m, 36.f, 464.f, 548.f);
        in.Text(HpWord(), 36.f, 528.f, label, k.label, Ink);
        in.Gauge(92.f, 522.f, 342.f, 30.f, HpFrac(m), P::Look::Honeycomb);
        in.Count(m.hp, m.maxHp, 584.f, 518.f, Font{ 36.f, 1000, false, 3.f, 4.f, 0.f }, 24.f, Ink, true);
        const std::string exp = TR("mon.exp", "EXP", "EXP label, as the game abbreviates it. Max 4");
        in.Text(exp, 36.f, 576.f, P::Fit(label, exp, 50.f, 12.f), k.label, Ink);
        in.ExpBar(92.f, 578.f, 342.f, 12.f, m.expFrac, P::Look::Honeycomb);
        const std::string next = ToNext(m);
        if (!next.empty())
        {
            const Font f = P::Fit(Font{ 20.f, 1000, false, 0.f, 0.f, 0.f }, next, 138.f, 13.f);
            in.Text(next, 584.f, 572.f + (20.f - f.size) / 2.f, f, k.soft, Ink, DZ::Anchor::Top, DZ::Align::Right);
        }
        Carried(in, v, k, 36.f, 746.f, 548.f, 30.f, 1000, 2.2f);
    }

    static void HoneyLabel(const Pen &pen, const std::string &text, float mid)
    {
        pen.Text(text, 52.f, mid, P::Fit(Font{ 20.f, 900, false, 0.f, 0.f, 1.5f }, text, 256.f, 13.f), Honey.label, Ink, DZ::Anchor::Mid);
    }

    // The page's rows, each on its own pen: they come in one after another, in reading order.
    static void HoneyPage(const std::function<Pen(int)> &row, const SummaryView &v, const SummaryClock &c, int page)
    {
        const Look &k = Honey;
        const PartyMonView &m = v.mon;
        const auto plain = [&](int j, float y, const std::string &label, const std::string &value, const std::vector<Part> &parts, float room = 776.f) {
            const Pen pen = row(j).At(k.x, y);
            pen.Slice("hc_s_row_1156x84", 0.f, 0.f);
            HoneyLabel(pen, label, 42.f);
            Value(pen, 320.f, 42.f, room, value, parts, 2.2f);
            return pen;
        };
        if (m.egg)
        {
            plain(0, 144.f, Upper(TR("summary.hatch", "Hatch", "Summary of an Egg: label of the line that says how close it is. Max 12")), HatchText(m.hatchCycles), {});
            return;
        }
        if (page == SummaryInfo)
        {
            const Pen first = row(0).At(k.x, 144.f);
            first.Slice("hc_s_row_1156x150", 0.f, 0.f);
            HoneyLabel(first, Upper(AbilityWord()), 75.f);
            Ability(first, v, k, 320.f, 75.f, 776.f, 2.2f);
            int j = 1;
            for (const InfoRow &r : InfoRows(v, k)) { plain(j, 210.f + 111.f * j, r.label, r.value, r.parts); j++; }
            const Pen last = plain(j, 210.f + 111.f * j, Upper(TR("summary.markings", "Markings", "Summary, Info page: the row with the six marks you can set. Max 14")), "", {});
            Markings(last, v, 320.f, 42.f, 41.f);
            return;
        }
        if (page == SummaryStats)
        {
            for (int i = 0; i < 6; i++)
            {
                const Pen pen = row(i).At(k.x + 394.f * (i % 3), 144.f + 260.f * (i / 3));
                const bool up = i == v.natureUp, down = i == v.natureDown;
                pen.Slice(up ? "hc_s_stat_up_368x236" : down ? "hc_s_stat_down_368x236" : "hc_s_stat_base_368x236", 0.f, 0.f);
                const std::string name = Upper(StatWord(i));
                const float mark = up || down ? 24.f : 0.f;
                const Font f = P::Fit(Font{ 20.f, 900, false, 0.f, 0.f, 1.5f }, name, 190.f - mark, 13.f);
                const Color c = up || down ? White : k.label;
                const float w = P::TextWidth(name, f);
                pen.Text(name, 184.f - mark / 2.f, 38.f, f, c, Ink, DZ::Anchor::Mid, DZ::Align::Center);
                if (mark > 0.f) pen.Arrow(up, 184.f - mark / 2.f + w / 2.f + 15.f, 38.f, 14.f, c);
                pen.Text(std::to_string(v.stats[i]), 184.f, 62.f, Font{ 64.f, 1000, false, 3.f, 4.f, 0.f }, White, Ink, DZ::Anchor::Top, DZ::Align::Center);
                pen.GaugeOf(v.base[i] >= 75 ? "fill_base_high" : "fill_base_low", 64.f, 142.f, 240.f, 20.f, v.base[i] / 150.f, P::Look::Honeycomb);
                const std::string ev = TR("mon.ev", "EV", "Column label: effort value. Max 4") + (" " + std::to_string(m.evs[i]));
                const std::string both = v.base[i] != 0 ? Upper(TR("mon.base", "Base", "Label of the base stat bar. Max 6")) + " " + std::to_string(v.base[i]) + " \xC2\xB7 " + ev : ev;
                pen.Text(both, 184.f, 172.f, Font{ 15.f, 1000, false, 0.f, 0.f, 1.f }, k.soft, Ink, DZ::Anchor::Top, DZ::Align::Center);
                const std::string iv = TR("mon.iv", "IV", "Column label: individual value. Max 4") + (" " + std::to_string(m.ivs[i])), word = Judge(m.ivs[i], m.hyperTrained[i]);
                Font g = { 20.f, 1000, false, 2.2f, 2.f, 0.f };     // the hexagon's edge is 208 px wide here
                while (P::TextWidth(iv, g) + 6.f + P::TextWidth(word, g) > 204.f && g.size > 13.f) g.size -= 1.f;
                const float gx = 184.f - (P::TextWidth(iv, g) + 6.f + P::TextWidth(word, g)) / 2.f, gy = 196.f + (20.f - g.size) / 2.f;
                pen.Text(iv, gx, gy, g, White, Ink);
                pen.Text(word, gx + P::TextWidth(iv, g) + 6.f, gy, g, m.ivs[i] >= 30 || m.hyperTrained[i] ? Gold : k.soft, Ink);
            }
            plain(6, 680.f, Upper(NatureWord()), OrDash(m.nature), m.nature.empty() ? std::vector<Part>() : NatureParts(v, k, false));
            const int total = EvTotal(m);
            const Pen pen = plain(7, 786.f, Upper(EvsWord()), std::to_string(total), { { "/ 510", k.soft, 0, 10.f } }, 176.f);
            pen.Fill(508.f, 31.f, 580.f, 22.f, 11.f, Rgb(0xFF, 0xFF, 0xFF, 0x33));
            pen.Fill(510.f, 33.f, 576.f, 18.f, 9.f, Track);
            pen.Stretched("hc_fill_exp_e", 510.f, 33.f, 576.f * std::min(1.f, total / 510.f), 18.f);
            return;
        }
        for (int pass = 0; pass < 2; pass++)
            for (int i = 0; i < 4; i++)
            {
                const float sel = m.moves[i] != 0 ? MoveChosen(v, c, i) : 0.f;
                if ((sel > 0.5f) != (pass == 1)) continue;
                const Place p = MovePlace(true, i);
                MovePlate(row(i).At(p.x - 14.f * sel, p.y), m, i, k, sel);
            }
        const Pen card = row(4).At(716.f, 666.f);
        card.Slice("hc_s_detail_1156x294", 0.f, 0.f);
        int show;
        float alpha, p;
        MoveSwap(v, c, show, alpha, p);
        MoveDetails(card.Faded(alpha), v, k, show);
    }

    static void DrawHoney(const Pen &screen, const SummaryView &v, const SummaryClock &c)
    {
        const float out = Out(c, 0.f, 0.4f), fresh = Fresh(c);
        const bool blank = Blank(v.mon);
        const Pen top = screen.At(0.f, -(1.f - At(c, 0.1f, 0.4f, OutCubic) + out) * 120.f);
        if (v.count > 1)
        {
            const int n = std::min(v.count, 6);
            top.H3("hc_x_pill_56", 48.f, 48.f, 40.f * n + 50.f, 34.f, 35.f);
            top.Slice("hc_s_flora_title_68", 48.f + 40.f * n + 50.f - 24.f, 18.f);
            for (int i = 0; i < n; i++)
            {
                if (i == v.pos) top.Slice("hc_s_ballring_34", 76.f + 40.f * i, 59.f);
                top.Slice(BallSlice(v, i), 76.f + 40.f * i, 59.f);
            }
        }
        HoneyIdentity(screen.At(48.f - (1.f - At(c, 0.18f, 0.5f, OutBackSoft) + out) * 720.f, 144.f), v, fresh, WindowOpen(v, c));
        if (!blank)
        {
            top.Chip(716.f, 53.f, Button::L, "");
            float end = 0.f;
            for (int i = 0; i < SummaryPages; i++)
            {
                const float sel = Chosen(v, c, i);
                const Place p = TabPlace(true, i);
                const Pen tab = top.At(p.x, p.y - 3.f * sel);
                tab.H3(sel >= 0.5f ? "hc_x_pill_56" : "hc_s_pill_off_56", 0.f, 0.f, p.w, sel >= 0.5f ? 34.f : 35.f, 35.f);
                const Color navy = Rgb(0x1B, 0x2A, 0x4A);
                tab.Text(PageWord(i), p.w / 2.f, 28.f, Font{ 28.f, 1000, false, 0.f, 0.f, 0.f }, sel >= 0.5f ? navy : Honey.soft, navy, DZ::Anchor::Mid, DZ::Align::Center);
                end = p.x + p.w;
            }
            top.Chip(end + 16.f, 53.f, Button::R, "");
        }
        if (v.mon.valid)
        {
            // The old rows leave together; the new ones start a little before they are gone.
            const bool turning = Turning(v, c);
            const Pen all = screen.Faded(fresh);
            if (turning && c.page < 0.16f)
            {
                const float q = 1.f - Screens::Hud::K(c.page, 0.f, 0.16f, InCubic);
                HoneyPage([&](int j) { return all.At((1.f - q) * 90.f + Out(c, 0.025f * j, 0.3f) * 140.f, 0.f).Faded(1.6f * q).Faded(1.f - Out(c, 0.025f * j, 0.3f)); }, v, c, c.fromPage);
            }
            HoneyPage([&](int j) {
                const float q = turning ? Screens::Hud::K(c.page, 0.12f + 0.045f * j, 0.38f, OutBackSoft) : At(c, 0.25f + 0.045f * j, 0.38f, OutBackSoft);
                const float o = Out(c, 0.025f * j, 0.3f);
                return all.At((1.f - q) * 90.f + o * 140.f, 0.f).Faded(1.6f * q).Faded(1.f - o);
            }, v, c, v.page);
        }
        const float ci = At(c, 0.5f, 0.3f, OutCubic) * (1.f - out);
        Chips(screen.Faded(ci), v, 48.f, 1872.f, 986.f, Chosen(v, c, SummaryMoves));
    }

    void DrawSummaryStyled(UI::Canvas &canvas, const SummaryView &view, const SummaryClock &clock)
    {
        DZ::Begin(canvas);
        UI::StyleD::Page(canvas, view.look == PartyLook::Honeycomb ? 44 : 43);
        const Pen screen = P::PagePen(canvas);
        Behind(canvas, view.look == PartyLook::Honeycomb, view.pos >= 0 && WindowOpen(view, clock) > 0.f);
        if (view.pos < 0)                   // not known yet which Pokemon it shows: the way out alone
        {
            Chips(screen, view, view.look == PartyLook::Honeycomb ? 48.f : 824.f, 1872.f, view.look == PartyLook::Honeycomb ? 986.f : 942.f, 0.f);
            return;
        }
        if (view.look == PartyLook::Honeycomb) DrawHoney(screen, view, clock);
        else DrawEdge(screen, view, clock);
    }
}
