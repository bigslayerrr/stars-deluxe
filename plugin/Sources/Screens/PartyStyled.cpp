#include "Screens/PartyStyled.hpp"

#include <cmath>
#include <algorithm>
#include <cstdio>
#include <string>
#include <vector>

#include "Lang.hpp"
#include "Screens/BattleHud.hpp"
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
    using P::Font;
    using P::Pen;
    using Screens::Hud::InCubic;
    using Screens::Hud::OutBackSoft;
    using Screens::Hud::OutCubic;
    using Screens::Hud::OutQuint;
    using UI::Color;
    using UI::Rgb;
    using UI::Theme::Button;

    // --- Which states are drawn here ---

    PartyLook PartyLookFor(const PartyView &view, UiStyle style, bool slices, const char **why)
    {
        const auto current = [why](const char *reason) {
            if (why != nullptr) *why = reason;
            return PartyLook::Current;
        };
        if (why != nullptr) *why = "";
        if (style == UiStyle::Current) return current("ui_style current");
        if (!slices) return current("the host doesn't draw slices");
        // In battle the list is the battle menu's: it never comes through here.
        if (view.battlePrompts == 1 || view.battlePrompts == 2) return current("state: in battle");
        return style == UiStyle::Honeycomb ? PartyLook::Honeycomb : PartyLook::Edge;
    }

    // --- Colours and places (1080p mockup px) ---

    static constexpr Color White = Rgb(0xFF, 0xFF, 0xFF), Ink = Rgb(0x0B, 0x15, 0x30), Gold = Rgb(0xFF, 0xD2, 0x3F);
    struct Place { float x, y, w, h; };
    static Place RowPlace(PartyLook look, int i)
    {
        if (look == PartyLook::Honeycomb) return Place{ i % 2 ? 1328.f : 1372.f, 144.f + 135.f * i, 500.f, 96.f };
        return Place{ 1308.f, 164.f + 128.f * i, 564.f, 108.f };       // from the list's own left: see ListDx
    }

    // How far Alola Edge's list stands from its place on 16:9.
    static float ListDx(PartyLook look) { return look == PartyLook::Edge ? DZ::Side() : 0.f; }

    UI::Rect PartyStyledRowRect(PartyLook look, int pos)
    {
        const Place p = RowPlace(look, pos < 0 || pos > 5 ? 0 : pos);
        // Honeycomb's gem pokes 50 px out on the left: part of the row for a finger.
        const float left = look == PartyLook::Honeycomb ? 50.f : 0.f;
        return DZ::PageRect(p.x + ListDx(look) - left, p.y, p.w + left, p.h);
    }

    // --- Motion ---

    static float At(const PartyClock &c, float from, float length, float (*ease)(float))
    {
        return c.still ? 1.f : Screens::Hud::K(c.shown, from, length, ease);
    }
    static float Out(const PartyClock &c, float from, float length)
    {
        return c.still || c.close < 0.f ? 0.f : Screens::Hud::K(c.close, from, length, InCubic);
    }
    static float Swap(const PartyClock &c) { return c.still || c.from < 0 ? 1.f : Screens::Hud::K(c.cursor, 0.f, 0.24f, OutCubic); }

    static const float MenuIn = 0.25f, MenuOut = 0.15f;

    bool PartyStyledMoving(PartyLook look, const PartyClock &c)
    {
        if (look == PartyLook::Current) return false;
        if (RestMoving(c.rest, c.still)) return true;
        if (c.still) return false;
        return c.shown < 1.05f || c.menu < MenuIn || (c.menuClose >= 0.f && c.menuClose < MenuOut) || (c.from >= 0 && c.cursor < 0.24f) || (c.close >= 0.f && c.close < 0.45f)
               || c.card < MenuIn || (c.cardClose >= 0.f && c.cardClose < MenuOut);
    }

    // --- Pieces both looks share ---

    namespace PartyParts
    {
        bool Blank(const PartyMonView &m) { return !m.valid || m.egg; }
        bool Fainted(const PartyMonView &m) { return !Blank(m) && m.hp == 0; }
        u8 FirstType(const PartyMonView &m) { return m.types[0] < 18 ? m.types[0] : 0; }
        float HpFrac(const PartyMonView &m) { return m.maxHp ? std::min(1.f, (float)m.hp / m.maxHp) : 0.f; }

        StatusLook StatusOf(const PartyMonView &m)
        {
            if (Fainted(m)) return { TR("mon.status.fnt", "FNT", "Status pill: fainted, as the game abbreviates it. Max 4"), Rgb(0x6E, 0x6A, 0x80) };
            switch (m.status)
            {
            case 0: return { "", White };
            case 1: return { TR("mon.status.par", "PAR", "Status pill: paralysis, as the game abbreviates it. Max 4"), Rgb(0xD8, 0xA8, 0x00) };
            case 2: return { TR("mon.status.slp", "SLP", "Status pill: asleep, as the game abbreviates it. Max 4"), Rgb(0x7A, 0x7F, 0x99) };
            case 3: return { TR("mon.status.frz", "FRZ", "Status pill: frozen, as the game abbreviates it. Max 4"), Rgb(0x3F, 0xB8, 0xD8) };
            case 4: return { TR("mon.status.brn", "BRN", "Status pill: burned, as the game abbreviates it. Max 4"), Rgb(0xE8, 0x60, 0x3A) };
            case 5: return { TR("mon.status.psn", "PSN", "Status pill: poisoned, as the game abbreviates it. Max 4"), Rgb(0xA0, 0x40, 0xC8) };
            default: return { PartyStatusName(m.status), Rgb(0x6E, 0x6A, 0x80) };
            }
        }

        void NameLine(const Pen &pen, const PartyMonView &m, float x, float top, float line, Font f, float room, float least,
                      float levelX, Color ink, bool honey, float gap)
        {
            // A very wide name on the card gets the small star, and may go below the usual smallest size.
            float star = line > 40.f ? 40.f : 30.f;
            const float left = levelX - 6.f - x - (m.gender > 1 ? 0.f : gap + (honey ? 30.f : 26.f));
            const auto fit = [&](float smallest) { f = P::Fit(f, m.name, std::min(room, left - (m.shiny ? gap + star : 0.f)), smallest); };
            fit(least);
            if (m.shiny && P::TextWidth(m.name, f) > left - gap - star)
            {
                star = 30.f;
                fit(11.f);
            }
            pen.Text(m.name, x, top + (line - f.size) / 2.f, f, White, ink);
            const float g = honey ? 30.f : 26.f;
            float after = x + P::TextWidth(m.name, f) + gap;
            if (m.shiny) pen.Slice(star > 30.f ? "mark_shiny_40" : "mark_shiny_30", after + (m.gender > 1 ? 0.f : g + gap), top + (line - star) / 2.f);
            if (m.gender > 1) return;
            const char *name = honey ? (m.gender == 0 ? "hc_t_male_30" : "hc_t_female_30")
                                     : (m.gender == 0 ? "gender_male_26" : "gender_female_26");
            pen.Slice(name, after, top + (line - g) / 2.f);
        }

        void Sprite(const Pen &pen, const PartyMonView &m, float cx, float cy, float height, float drop)
        {
            if (m.iconReady) pen.Icon(m.icon, cx, cy, height, Fainted(m), drop);
        }

        static const char *const Pkrs = "PKRS";
        float PokerusWidth(u8 pokerus, float h)
        {
            return (pokerus & 0x0F) != 0 ? P::StatusPillWidth(Pkrs, h) : (pokerus & 0xF0) != 0 ? 28.f : 0.f;
        }
        void Pokerus(const Pen &pen, u8 pokerus, float x, float y, float h)
        {
            const Color pink = Rgb(0xEA, 0x5A, 0xC0);       // the mockup's gradient, its middle
            if ((pokerus & 0x0F) != 0) pen.StatusPill(Pkrs, x, y, pink, h);
            else if (pokerus != 0)
            {
                y += (h - 28.f) / 2.f;
                pen.Fill(x + 1.5f, y + 1.5f, 25.f, 25.f, 12.5f, Ink);
                pen.Fill(x + 4.f, y + 4.f, 20.f, 20.f, 10.f, pink);
                pen.Fill(x + 11.f, y + 11.f, 6.f, 6.f, 3.f, White);
            }
        }
    }
    using namespace PartyParts;

    static const char *BallOf(const PartyMonView &m)
    {
        return Blank(m) ? "ball_ok" : Fainted(m) ? "ball_fnt" : m.status != 0 ? "ball_st" : "ball_ok";
    }

    struct ChipSet
    {
        struct One { Button button; std::string label; bool pair; } chip[3];    // pair: L and R on one
        int count = 0;
    };
    // The keys as the Current list names them (DrawParty).
    static ChipSet ChipsOf(const PartyView &view)
    {
        ChipSet s;
        const auto add = [&s](Button b, const std::string &label, bool pair = false) { s.chip[s.count++] = { b, label, pair }; };
        switch (view.page)
        {
        case PartyPage::Menu:
            add(Button::A, PartyWord("Choose"));
            add(Button::B, PartyWord("Back"));
            return s;
        case PartyPage::Swap:
            add(Button::A, PartyWord("Move here"));
            add(Button::B, PartyWord("Cancel"));
            return s;
        case PartyPage::Items:
            add(Button::A, PartyWord(view.giving ? "Give" : "Use"));
            add(Button::L, PartyWord("Pocket"), true);
            add(Button::B, PartyWord("Back"));
            return s;
        case PartyPage::Ask:
            add(Button::A, PartyWord("Choose"));
            // B gives the last answer; on the move list it does nothing.
            if (!view.ask.moves && !view.ask.choices.empty()) add(Button::B, PartyWord(view.ask.choices.back().label));
            return s;
        case PartyPage::List:
            break;
        }
        add(Button::A, PartyWord(view.battlePrompts == 3 ? "Swap" : "Choose"));
        if (view.battlePrompts == 0 && view.mons.size() > 1) add(Button::Y, PartyWord("Move"));
        add(Button::B, PartyWord(view.battlePrompts == 0 ? "Close" : "Back"));
        return s;
    }
    // A at the left, the middle one 186 px on (or 16 px after a wide A), B at the right edge; smaller
    // words if they don't fit. While something is working, or has just been done, its message instead.
    static void Chips(const Pen &pen, const PartyView &view, float left, float right, float y)
    {
        const std::string &message = !view.busy.empty() ? view.busy : view.page == PartyPage::List ? view.note : view.busy;
        if (!message.empty())
        {
            pen.MessageChip(left, y, UI::Theme::FormatPanelHint(message), right - left);
            return;
        }
        const ChipSet s = ChipsOf(view);
        const auto width = [&s](int i, float size) { return P::ChipWidth(s.chip[i].label, size) + (s.chip[i].pair ? P::ChipSecond : 0.f); };
        float size = 22.f, middle = 0.f;
        for (;; size -= 1.f)
        {
            middle = left + std::max(186.f, width(0, size) + 16.f);
            const float end = s.count > 2 ? middle + width(1, size) : left + width(0, size);
            if (s.count < 2 || end + 16.f + width(s.count - 1, size) <= right || size <= 14.f) break;
        }
        for (int i = 0; i < s.count; i++)
        {
            const float x = i == 0 ? left : i == s.count - 1 ? right - width(i, size) : middle;
            if (s.chip[i].pair) pen.Chip(x, y, Button::L, Button::R, s.chip[i].label, size);
            else pen.Chip(x, y, s.chip[i].button, s.chip[i].label, size);
        }
    }

    // --- The card's content: the same parts, placed by the look ---

    struct CardLook
    {
        bool honey;
        float left, right;                  // the card's content edges
        float textX, top;                   // the column beside the portrait; the name line's top
        float nameSize, itemDx, abilityRoom, itemRoom;
        Color label, soft, none;
        float hpY, movesY;
    };
    static const CardLook EdgeCard = { false, 48.f, 672.f, 294.f, 194.f, 46.f, 210.f, 196.f, 190.f,
                                       Rgb(0x9F, 0xD8, 0xFF), Rgb(0xBF, 0xE6, 0xFF), Rgb(0x8F, 0xA6, 0xC8), 432.f, 528.f };
    static const CardLook HoneyCard = { true, 40.f, 680.f, 296.f, 48.f, 44.f, 200.f, 186.f, 184.f,
                                        Rgb(0xA8, 0xF0, 0xE0), Rgb(0xC8, 0xFF, 0xF2), Rgb(0x8F, 0xC8, 0xC0), 286.f, 382.f };

    static void MoveRow(const Pen &pen, u16 move, std::string text, u8 left, u8 ups, bool honey, bool sel)
    {
        const UI::GameAssets *assets = UI::GetGameAssets();
        const UI::MoveInfo info = assets != nullptr ? assets->Move(move) : UI::MoveInfo();
        const u8 type = info.valid && info.type < 18 ? info.type : 0;
        const float mid = 33.f;
        char name[48];
        std::snprintf(name, sizeof(name), honey ? "hc_p_move_%s_640x66%s" : "p_move_%s_624x66%s", P::TypeSlug(type), sel ? "_sel" : "");
        pen.Slice(name, 0.f, 0.f);
        const float pillX = honey ? 31.f : 30.4f;
        float after = pillX;
        if (info.valid)
        {
            static const char *const cats[3] = { "cat_stat_26", "cat_phys_26", "cat_spec_26" };
            const char *cat = cats[info.category < 3 ? info.category : 0];
            after += pen.TypePill(type, pillX, mid - 11.f, 22.f);
            pen.Slice(cat, honey ? 576.f : after + 8.f, honey ? 20.f : 23.5f);
            if (!honey) after += 34.f;
        }
        const Color ink = P::TypeInk(type, 0.62f);
        const float nameX = std::max(honey ? 153.f : 172.4f, after + 10.f), ppRight = honey ? 560.f : 584.f;
        if (text.empty())
        {
            char number[16];
            std::snprintf(number, sizeof(number), "Move %u", move);
            text = assets != nullptr ? assets->MoveName(move) : std::string();
            if (text.empty()) text = number;
        }
        const Font f = P::Fit(Font{ 28.f, 1000, true, 2.4f, 3.f, 0.f }, text, ppRight - 100.f - nameX, 18.f);
        pen.Text(text, nameX, mid, f, White, ink, DZ::Anchor::Mid);
        std::string pp = std::to_string(left);
        if (info.valid && info.pp != 0) pp += "/" + std::to_string(info.pp * (5 + ups) / 5);
        const Font n = { 24.f, 1000, false, 2.2f, 2.f, 0.f };
        pen.Text(pp, ppRight, mid, n, White, ink, DZ::Anchor::Mid, DZ::Align::Right);
        pen.Text(TR("move.pp", "PP", "PP label, as the game abbreviates it. Max 3"), ppRight - P::TextWidth(pp, n) - (honey ? 5.f : 6.f),
                 mid + 0.329f * n.size, Font{ 15.f, 1000, false, 2.2f, 2.f, 1.f }, White, ink, DZ::Anchor::Baseline, DZ::Align::Right);
    }

    static const Color Unread = Rgb(0x6E, 0x6A, 0x84);

    // Edge's CardLook counts from the screen's top, the states' spec from the card's.
    static Pen Inside(const Pen &pen, const CardLook &k) { return pen.At(0.f, k.honey ? 0.f : 140.f); }

    // An Egg, or "?": no level, HP or moves.
    static void BlankCard(const Pen &at, const PartyMonView &m, const CardLook &k)
    {
        const Pen pen = Inside(at, k);
        // Flowers (mockups export/party-flowers): leaves under the disc, a bloom over it.
        pen.Slice(k.honey ? "hc_p_flora_nest_450" : "p_flora_nest_450", 135.f, k.honey ? 40.f : 35.f);
        pen.Slice(k.honey ? "hc_p_gem_egg_330" : "p_disc_300", k.honey ? 195.f : 210.f, k.honey ? 120.f : 110.f);
        if (k.honey) pen.Slice("hc_p_flora_nest_bloom_100", 432.f, 312.f);
        else pen.Slice("p_flora_nest_bloom_104", 426.f, 300.f);
        const float cy = k.honey ? 265.f : 260.f;
        if (!m.valid)
        {
            pen.Text("?", 360.f, cy, Font{ k.honey ? 200.f : 210.f, 1000, false, 0.f, 0.f, 0.f }, Unread, Ink, DZ::Anchor::Mid, DZ::Align::Center);
            return;
        }
        pen.Slice(k.honey ? "hc_p_egg_200" : "p_egg_210", 360.f - (k.honey ? 80.f : 84.f), cy - (k.honey ? 100.f : 105.f));
        pen.Text(TR("mon.egg", "Egg", "Name shown for an Egg. Max 10"), 360.f, 460.f, Font{ 50.f, 1000, true, 3.f, 4.f, 0.f }, White, Ink,
                 DZ::Anchor::Top, DZ::Align::Center);
        const Font f = { 28.f, 1000, false, 0.f, 0.f, 0.f };
        float y = 540.f + 4.9f;                 // line height 1.35
        for (const std::string &line : P::WrapLines(f, HatchText(m.hatchCycles), 600.f))
        {
            pen.Text(line, 360.f, y, f, k.soft, Ink, DZ::Anchor::Top, DZ::Align::Center);
            y += 37.8f;
        }
    }

    static void CardContent(const Pen &pen, const PartyMonView &m, const CardLook &k)
    {
        if (Blank(m)) { BlankCard(pen, m, k); return; }
        const P::Look look = k.honey ? P::Look::Honeycomb : P::Look::Edge;
        const Font value = { 28.f, 1000, false, 3.f, 4.f, 0.f }, label = { 20.f, 900, false, 0.f, 0.f, 1.5f };
        char name[48];
        // Portrait.
        if (k.honey)
        {
            std::snprintf(name, sizeof(name), "hc_p_gem_%s_230", Fainted(m) ? "fainted" : P::TypeSlug(FirstType(m)));
            pen.Slice(name, 30.f, 34.f);
            Sprite(pen, m, 145.f, 135.f, 161.f);
        }
        else
        {
            std::snprintf(name, sizeof(name), "p_portrait_%s_210", Fainted(m) ? "fainted" : P::TypeSlug(FirstType(m)));
            pen.Slice(name, 48.f, 188.f);
            Sprite(pen, m, 153.f, 297.f, 168.f, 6.f);
        }
        // Name, level, species, types and status.
        const float x = k.textX, top = k.top;
        const Font lv = k.honey ? Font{ 28.f, 1000, false, 0.f, 0.f, 0.f } : Font{ 38.f, 1000, false, 3.f, 4.f, 0.f };
        const float lvWord = k.honey ? 15.f : 38.f * 0.62f;
        const float lvW = Pen::LevelWidth(m.level, lv, lvWord) + (k.honey ? 24.f : 0.f);
        NameLine(pen, m, x, top, k.nameSize, Font{ k.nameSize, 1000, true, 3.f, 4.f, 0.f }, 252.f, 15.f, k.right - lvW, Ink, k.honey, 10.f);
        if (k.honey)
        {
            const Color dark = Rgb(0x3A, 0x24, 0x00);
            pen.H3("hc_p_lv_38", k.right - lvW, top + 4.f, lvW, 20.f, 20.f);
            pen.Level(m.level, k.right - 12.f, top + 4.f + 5.f, lv, lvWord, dark, dark, Ink);
        }
        else
            pen.Level(m.level, k.right, top + 4.f, lv, lvWord, Gold, White, Ink);
        const float speciesY = top + (k.honey ? 54.f : 56.f), pillY = top + (k.honey ? 88.f : 90.f), labelY = top + (k.honey ? 138.f : 140.f);
        const Font sp = { 22.f, 900, false, 0.f, 0.f, 0.f };
        pen.Text(m.species, x, speciesY, P::Fit(sp, m.species, k.right - x, 16.f), k.soft, Ink);
        const StatusLook st = StatusOf(m);
        const float pkW = PokerusWidth(m.pokerus);
        float ph = 30.f;
        for (float least : { 30.f, 28.f, 22.f })
        {
            float need = (st.word.empty() ? 0.f : P::StatusPillWidth(st.word) + 8.f) + (pkW > 0.f ? pkW + 8.f : 0.f) - 8.f;
            for (u8 t : m.types) if (t < 18) need += P::TypePillWidth(t, least) + 8.f;
            ph = least;
            if (need <= k.right - x) break;
        }
        float px = x;
        for (u8 t : m.types) if (t < 18) px += pen.TypePill(t, px, pillY + (ph < 28.f ? 3.f : 0.f), ph) + 8.f;
        if (pkW > 0.f)
        {
            Pokerus(pen, m.pokerus, px, pillY);
            px += pkW + 8.f;
        }
        if (!st.word.empty()) pen.StatusPill(st.word, px, pillY, st.fill);
        // Ability and held item.
        const auto field = [&](float fx, const std::string &word, const std::string &text, float room, Color colour, bool hidden) {
            const std::string ha = hidden ? std::string(TR("mon.ha", "HA", "Pill beside a hidden ability, abbreviated. Max 3")) : std::string();
            const Font hf = { 16.f, 1000, false, 0.f, 0.f, 0.f };
            const float hw = hidden ? P::TextWidth(ha, hf) + 19.f : 0.f;
            const Font lf = P::Fit(label, word, room - (hidden ? 10.f + hw : 0.f), 13.f);
            pen.Text(word, fx, labelY, lf, k.label, Ink);
            if (hidden)
            {
                const float hx = fx + P::TextWidth(word, lf) + 10.f;
                pen.H3("mark_ha_24", hx, labelY - 2.f, hw, 16.f, 16.f);
                pen.Text(ha, hx + hw / 2.f, labelY + 10.f, hf, Rgb(0x3A, 0x24, 0x00), Ink, DZ::Anchor::Mid, DZ::Align::Center);
            }
            // "Ultranecrozium Z": rather a little smaller than its Z alone on a second line.
            const bool lone = text.size() > 2 && text[text.size() - 2] == ' ';
            const P::Wrapped w = P::FitWrap(value, text, room, lone ? 18.f : 22.f, 20.f);
            pen.Text(w.line[0], fx, labelY + 26.f, w.font, colour, Ink);
            pen.Text(w.line[1], fx, labelY + 26.f + w.font.size, w.font, colour, Ink);
        };
        field(x, TR("online.card.ability", "ABILITY", "Online trade card row label, capitals. Max 16"), m.ability, k.abilityRoom, White, m.hiddenAbility);
        field(x + k.itemDx, TR("online.card.item", "HELD ITEM", "Online trade card row label, capitals. Max 16"),
              m.itemId != 0 ? m.item : std::string(TR("online.card.none", "None", "Online trade card: no held item. Max 12")), k.itemRoom,
              m.itemId != 0 ? White : k.none, false);
        // HP and EXP.
        const float barX = k.left + 52.f, barW = k.right - 150.f - barX;
        pen.Text(TR("mon.hp", "HP", "HP label, as the game abbreviates it. Max 3"), k.left, k.hpY + 4.f, label, k.label, Ink);
        pen.Gauge(barX, k.hpY, barW, 28.f, HpFrac(m), look);
        pen.Count(m.hp, m.maxHp, k.right, k.hpY - 2.f, Font{ 34.f, 1000, false, 3.f, 4.f, 0.f }, 24.f, Ink, true);
        const std::string exp = TR("mon.exp", "EXP", "EXP label, as the game abbreviates it. Max 4");
        pen.Text(exp, k.left, k.hpY + 50.f, P::Fit(label, exp, 46.f, 12.f), k.label, Ink);
        pen.ExpBar(barX, k.hpY + 52.f, barW, 12.f, m.expFrac, look);
        if (m.expToNext != 0 && m.level < 100)
        {
            const std::string left = Lang::Fill(TR("party.exp_to_level", "{exp} to Lv.{level}", "Party card, right of the EXP bar: points left to the next level; numbers. Max 15"),
                                                { { "exp", Lang::Thousands(m.expToNext) }, { "level", std::to_string(m.level + 1) } });     // as the Summary
            const Font f = P::Fit(Font{ 20.f, 1000, false, 0.f, 0.f, 0.f }, left, 138.f, 14.f);
            pen.Text(left, k.right, k.hpY + 46.f + (20.f - f.size) / 2.f, f, k.soft, Ink, DZ::Anchor::Top, DZ::Align::Right);
        }
        // Moves. An empty slot stays empty.
        pen.Text(TR("party.moves", "MOVES", "Party card, heading over the four moves, capitals. Max 14"), k.left, k.movesY, label, k.label, Ink);
        for (int i = 0; i < 4; i++)
            if (m.moves[i] != 0) MoveRow(pen.At(k.left, k.movesY + 34.f + 80.f * i), m.moves[i], m.moveNames[i], m.pp[i], m.ppUps[i], k.honey, false);
    }

    // --- What takes the card's place, and the A menu ---

    // A plain button or list row's slice of the spec's sizes, the selected one gold; and its text's left.
    static void OptPlate(const Pen &pen, float x, float y, int w, int h, bool sel, bool honey)
    {
        char name[48];
        std::snprintf(name, sizeof(name), "%sp_opt_%dx%d%s", honey ? "hc_" : "", w, h, sel ? "_gold_sel" : "");
        pen.Slice(name, x, y);
    }
    static float OptIn(int h, bool honey) { return honey ? 0.42f * h + 8.f : 0.3f * h + 14.f; }
    static constexpr Color OptDark = Rgb(0x3A, 0x24, 0x00);       // the selected one's text

    // A plain button or list row of the spec's sizes, the selected one gold.
    static void Opt(const Pen &pen, float x, float y, int w, int h, const std::string &text, bool sel, float size, bool honey, float right = 0.f)
    {
        OptPlate(pen, x, y, w, h, sel, honey);
        const float in = OptIn(h, honey);
        const float room = std::min(w - 0.9f * h, w - right - in - (right > 0.f ? 12.f : 0.3f * h));
        const Font f = P::Fit(Font{ size, 1000, true, sel ? 0.f : 2.6f, sel ? 0.f : 3.f, 0.f }, text, room, 14.f);
        pen.Text(text, x + in, y + h / 2.f, f, sel ? OptDark : White, Ink, DZ::Anchor::Mid);
    }

    // The A menu beside row `row`: level with it, inside the 48 px margins.
    static Place MenuPlace(PartyLook look, int row, int entries)
    {
        const Place r = RowPlace(look, row);
        const float h = 84.f + 76.f * entries + 18.f;
        return Place{ look == PartyLook::Honeycomb ? 824.f : 812.f, std::max(48.f, std::min(r.y + r.h / 2.f - h / 2.f, 1032.f - h)), 420.f, h };
    }
    static std::vector<PartyMenuItem> EntriesOf(const PartyView &view, int row)
    {
        const PartyMonView *mon = row >= 0 && row < (int)view.mons.size() ? &view.mons[row] : nullptr;
        return PartyMenuEntries(mon != nullptr && mon->itemId != 0, (int)view.mons.size(), mon != nullptr && mon->egg);
    }
    UI::Rect PartyStyledOptionRect(const PartyView &view, int i)
    {
        const Place m = MenuPlace(view.look, view.cursor, (int)EntriesOf(view, view.cursor).size());
        return DZ::PageRect(m.x + ListDx(view.look) + 32.f, m.y + 84.f + 76.f * i, 356.f, 64.f);
    }
    int PartyStyledOptionAt(const PartyView &view, int x, int y)
    {
        if (view.page != PartyPage::Menu || view.cursor < 0 || view.cursor >= (int)view.mons.size()) return -1;
        const int n = (int)EntriesOf(view, view.cursor).size();
        for (int i = 0; i < n; i++)
        {
            const UI::Rect r = PartyStyledOptionRect(view, i);
            if (x >= r.x && x < r.Right() && y >= r.y && y < r.Bottom()) return i;
        }
        return -1;
    }

    static std::string NameOf(const PartyMonView &m)
    {
        return !m.valid ? std::string("?") : m.egg ? std::string(TR("mon.egg", "Egg", "Name shown for an Egg. Max 10")) : m.name;
    }

    static void DrawMenu(const Pen &screen, const PartyView &view, int row, int pick)
    {
        if (row < 0 || row >= (int)view.mons.size()) return;
        const bool honey = view.look == PartyLook::Honeycomb;
        const std::vector<PartyMenuItem> entries = EntriesOf(view, row);
        const Place m = MenuPlace(view.look, row, (int)entries.size());
        const Pen pen = screen.At(m.x, m.y);
        char name[48];
        std::snprintf(name, sizeof(name), "%sp_menu_420x%d", honey ? "hc_" : "", (int)m.h);
        pen.Slice(name, 0.f, 0.f);
        if (honey) pen.Slice("hc_p_flora_menu_76", 372.f, -28.f);
        const std::string title = NameOf(view.mons[row]);
        const Font f = P::Fit(Font{ 32.f, 1000, true, 2.6f, 3.f, 0.f }, title, 360.f, 20.f);
        pen.Text(title, 210.f, 26.f + (32.f - f.size) / 2.f, f, Gold, Ink, DZ::Anchor::Top, DZ::Align::Center);
        for (int pass = 0; pass < 2; pass++)
            for (int i = 0; i < (int)entries.size(); i++)
                if ((i == pick) == (pass == 1)) Opt(pen, 32.f, 84.f + 76.f * i, 356, 64, PartyMenuWord(entries[i]), i == pick, 30.f, honey);
    }

    static const int ItemRows = PartyStyledItemRows;
    int PartyStyledItemAt(const PartyView &view, int x, int y)
    {
        if (view.page != PartyPage::Items || !view.busy.empty()) return -1;
        const bool honey = view.look == PartyLook::Honeycomb;
        const CardLook &k = honey ? HoneyCard : EdgeCard;
        const float left = honey ? 48.f + k.left : k.left - DZ::Side(), top = honey ? 336.f : 332.f;      // the card and ItemsCard's rows in it
        const int n = (int)view.items.size(), first = std::max(0, std::min(view.itemCursor - PartyStyledItemsBefore, n - ItemRows));
        for (int i = 0; i < ItemRows && first + i < n; i++)
        {
            const UI::Rect r = DZ::PageRect(left, top + 90.f * i, k.right - k.left - 28.f, 76.f);
            if (x >= r.x && x < r.Right() && y >= r.y && y < r.Bottom()) return first + i;
        }
        return -1;
    }
    // A TM's row (Use item; BUILD-SPEC party-states "TM rows"): "TM04 Calm Mind", the number S 24 in the
    // look's light colour, the move's name 12 px after it, S 30, on one baseline; no count. Too long for
    // W - 0.9 H, both shrink together down to a name of S 18. The move not known yet: the item's own name
    // as a plain row, still without a count.
    static void TmRow(const Pen &pen, float x, float y, int w, const PartyBagItem &it, bool sel, const CardLook &k)
    {
        const int h = 76;
        const TmText::TmInfo tm = TmText::TmMoveInfo(it.move);
        if (tm.move == 0)
        {
            Opt(pen, x, y, w, h, it.name, sel, 30.f, k.honey);
            return;
        }
        OptPlate(pen, x, y, w, h, sel, k.honey);
        const float in = OptIn(h, k.honey), room = w - 0.9f * h;
        const float rim = sel ? 0.f : 2.6f, drop = sel ? 0.f : 3.f;
        Font name = { 30.f, 1000, true, rim, drop, 0.f }, number = { 24.f, 1000, true, rim, drop, 0.f };
        const std::string label = TmText::TmNumber(it.name);
        TmText::TmShrink(label, tm.name, name, number, room, 18.f);
        const float base = y + h / 2.f + 0.329f * name.size, gap = P::TextWidth(label, number) + 12.f;
        pen.Text(label, x + in, base, number, sel ? OptDark : k.soft, Ink, DZ::Anchor::Baseline);
        // Wider than any move the games have even at S 18: the host narrows it into its room.
        const float left = std::max(1.f, room - gap);
        pen.Text(tm.name, x + in + gap, base, name, sel ? OptDark : White, Ink, DZ::Anchor::Baseline, DZ::Align::Left,
                 P::TextWidth(tm.name, name) > left ? left : 0.f);
    }

    static void ItemsCard(const Pen &pen, const PartyView &view, const CardLook &k)
    {
        const float x = k.left, w = k.right - k.left;
        const std::string name = view.cursor >= 0 && view.cursor < (int)view.mons.size() ? NameOf(view.mons[view.cursor]) : std::string();
        const std::string title = Lang::Fill(view.giving ? TR("party.give_to", "Give to {name}", "Party, heading over the item list: who gets the item. Max 14 besides the name")
                                                         : TR("party.use_on", "Use on {name}", "Party, heading over the item list: who the item is used on. Max 14 besides the name"),
                                             { { "name", name } });
        const Font tf = P::Fit(Font{ 40.f, 1000, true, 3.f, 4.f, 0.f }, title, w, 24.f);
        pen.Text(title, x, 44.f + (40.f - tf.size) / 2.f, tf, White, Ink);
        // The pocket, between L and R.
        const float px = x + 64.f, pw = w - 128.f;
        if (k.honey)
            pen.H3("hc_x_pill_56", px, 108.f, pw, 34.f, 35.f);
        else
        {
            pen.Fill(px, 108.f, pw, 56.f, 28.f, Rgb(0xFF, 0xFF, 0xFF, 0x29));
            pen.Fill(px + 2.f, 110.f, pw - 4.f, 52.f, 26.f, Rgb(0x11, 0x2C, 0x6E, 0xD8));
        }
        const std::string pocket = PartyPocketWord(view.pocket);
        const Color navy = Rgb(0x1B, 0x2A, 0x4A);
        pen.Text(pocket, x + w / 2.f, 136.f, P::Fit(Font{ 28.f, 1000, false, 0.f, 0.f, 0.f }, pocket, pw - 56.f, 16.f), k.honey ? navy : White, navy,
                 DZ::Anchor::Mid, DZ::Align::Center);
        pen.Chip(x, 113.f, Button::L, "");
        pen.Chip(k.right - P::ChipWidth(""), 113.f, Button::R, "");

        const int n = (int)view.items.size();
        if (n == 0)
        {
            pen.Slice(k.honey ? "hc_p_flora_spray_300" : "p_flora_spray_300", 210.f, 270.f);
            pen.Text(TR("party.nothing", "Nothing here", "Party, item list: the pocket is empty. Max 26"), 360.f, 560.f, Font{ 30.f, 1000, false, 0.f, 0.f, 0.f },
                     k.soft, Ink, DZ::Anchor::Top, DZ::Align::Center);
            return;
        }
        // Six rows; the cursor stays in the middle once the list scrolls (as the Current list).
        const int first = std::max(0, std::min(view.itemCursor - PartyStyledItemsBefore, n - ItemRows)), shown = std::min(ItemRows, n);
        const int rw = (int)w - 28;
        const bool tms = !view.giving && view.pocket == PartyPocket::TMs;     // Use item: the rows name their moves
        for (int pass = 0; pass < 2; pass++)
            for (int i = 0; i < shown; i++)
            {
                const PartyBagItem &it = view.items[first + i];
                const bool sel = first + i == view.itemCursor;
                if (sel != (pass == 1)) continue;
                const float y = 192.f + 90.f * i;
                if (tms)
                {
                    TmRow(pen, x, y, rw, it, sel, k);
                    pen.Row(first + i, x, y - 7.f, (float)rw, 90.f);
                    continue;
                }
                const std::string count = "\xC3\x97" + std::to_string(it.count);
                const Font cf = { 28.f, 1000, false, sel ? 0.f : 2.6f, sel ? 0.f : 3.f, 0.f };
                Opt(pen, x, y, rw, 76, it.name, sel, 30.f, k.honey, 36.f + P::TextWidth(count, cf));
                pen.Row(first + i, x, y - 7.f, (float)rw, 90.f);
                pen.Text(count, x + rw - 36.f, y + 38.f, cf, sel ? Rgb(0x3A, 0x24, 0x00) : White, Ink, DZ::Anchor::Mid, DZ::Align::Right);
            }
        if (n > ItemRows)
        {
            const float track = 526.f, thumb = std::max(40.f, track * ItemRows / n), at = (track - thumb) * first / (n - ItemRows);
            pen.Fill(k.right - 10.f, 192.f, 10.f, track, 5.f, Rgb(0x06, 0x0C, 0x22, 0x8C));
            pen.Fill(k.right - 10.f, 192.f + at, 10.f, thumb, 5.f, White);
        }
    }

    static void AskCard(const Pen &pen, const PartyView &view, const CardLook &k)
    {
        const float x = k.left, w = k.right - k.left;
        if (view.ask.choices.size() == 2 && !view.ask.moves) pen.Slice(k.honey ? "hc_p_flora_ask" : "p_flora_ask", 0.f, 0.f);
        const std::string title = UI::Theme::FormatPanelHint(view.ask.title);
        Font f = { 32.f, 1000, false, 3.f, 4.f, 0.f };
        std::vector<std::string> lines = P::WrapLines(f, title, w);
        while (lines.size() * 1.3f * f.size > 172.f && f.size > 20.f)      // up to four lines over the answers
        {
            f.size -= 1.f;
            lines = P::WrapLines(f, title, w);
        }
        for (size_t i = 0; i < lines.size(); i++)
            pen.Text(lines[i], x, 48.f + 0.15f * f.size + 1.3f * f.size * i, f, White, Ink);

        const int n = (int)view.ask.choices.size(), rw = (int)w;
        const float pitch = view.ask.moves ? 88.f : n > 5 ? 86.f : 104.f, top = view.ask.moves ? 236.f : 230.f;
        const PartyMonView *mon = view.cursor >= 0 && view.cursor < (int)view.mons.size() ? &view.mons[view.cursor] : nullptr;
        for (int pass = 0; pass < 2; pass++)
            for (int i = 0; i < n; i++)
            {
                const bool sel = i == view.askCursor;
                if (sel != (pass == 1)) continue;
                const PartyChoice &c = view.ask.choices[i];
                const float y = top + pitch * i;
                pen.Row(i, x, view.ask.moves && c.move == 0 && i == n - 1 ? y + 20.f : y, (float)rw, pitch - 6.f);
                if (view.ask.moves && c.move != 0)
                {
                    u8 ups = 0;
                    for (int s = 0; mon != nullptr && s < 4; s++) if (mon->moves[s] == c.move) ups = mon->ppUps[s];
                    MoveRow(pen.At(x, y), c.move, c.label, c.pp, ups, k.honey, sel);
                }
                else if (view.ask.moves)            // "Don't learn ...", "Cancel": 20 px under the moves
                    Opt(pen, x, i == n - 1 ? y + 20.f : y - 3.f, rw, 72, PartyWord(c.label), sel, 30.f, k.honey);
                else
                    Opt(pen, x, y, rw, 84, PartyWord(c.label), sel, 36.f, k.honey);
            }
    }

    static void CardSwap(const Pen &pen, const PartyView &view, const PartyClock &clock, const CardLook &k);
    static void CardFace(const Pen &pen, const PartyView &view, const PartyClock &clock, const CardLook &k)
    {
        if (view.page == PartyPage::Items) ItemsCard(Inside(pen, k), view, k);
        else if (view.page == PartyPage::Ask) AskCard(Inside(pen, k), view, k);
        else CardSwap(pen, view, clock, k);
    }

    // The A menu, 0 to 1: coming in, there, or leaving after its page has gone.
    static float MenuShown(const PartyView &view, const PartyClock &clock)
    {
        if (view.page == PartyPage::Menu) return clock.still ? 1.f : Screens::Hud::K(clock.menu, 0.f, MenuIn, OutCubic);
        return clock.still || clock.menuClose < 0.f ? 0.f : 1.f - Screens::Hud::K(clock.menuClose, 0.f, MenuOut, InCubic);
    }
    static void MenuOver(const Pen &screen, const PartyView &view, const PartyClock &clock, float out)
    {
        const float q = MenuShown(view, clock);
        if (q <= 0.f) return;
        const bool open = view.page == PartyPage::Menu;
        DrawMenu(screen.At(ListDx(view.look) + 60.f * (1.f - q), 0.f).Faded(q * (1.f - out)), view, open ? view.cursor : clock.menuRow, open ? view.menuCursor : clock.menuPick);
    }

    // --- The item card (Give / Use item): the A menu's panel in the gap between the list and the party ---

    PartyItemCard PartyItemCardOf(const PartyView &view)
    {
        PartyItemCard c;
        if (view.page != PartyPage::Items || view.itemCursor < 0 || view.itemCursor >= (int)view.items.size()) return c;
        c.on = true;
        c.item = view.items[view.itemCursor];
        c.pocket = view.pocket;
        if (view.itemFacts.id == c.item.id) c.facts = view.itemFacts;      // never another item's
        return c;
    }

    // The panel's own px from its top left. The disc and the icon as the Bag's card has them (BagStyled.cpp).
    static void ItemCardFace(const Pen &pen, const PartyItemCard &c, bool honey)
    {
        pen.Slice(honey ? "hc_p_menu_420x482" : "p_menu_420x482", 0.f, 0.f);
        if (honey) pen.Slice("hc_p_flora_menu_76", -28.f, -28.f);      // top left: at the right it would touch a gem
        // A TM (Use item): its type's disc, no icon, and the move's name.
        const UI::GameAssets *assets = c.facts.move != 0 ? UI::GetGameAssets() : nullptr;
        const UI::MoveInfo info = assets != nullptr ? assets->Move(c.facts.move) : UI::MoveInfo();
        const std::string move = assets != nullptr ? assets->MoveName(c.facts.move) : std::string();
        const bool tm = info.valid && info.type < 18 && !move.empty();
        static const char *const tokens[(int)PartyPocket::Count] = { "med", "items", "tms", "berry" };
        char name[40];
        if (tm) std::snprintf(name, sizeof(name), "b_tm_%s_120", P::TypeSlug(info.type));
        else std::snprintf(name, sizeof(name), "b_token_%s_120", tokens[c.pocket < PartyPocket::Count ? (int)c.pocket : 1]);
        pen.Slice(name, 150.f, 30.f);
        if (!tm && c.facts.icon != nullptr) pen.Picture(*c.facts.icon, 24, 210.f, 90.f, 96.f);
        MenuParts::Mid(pen, tm ? move : c.item.name, 210.f, 183.f, Font{ 34.f, 1000, true, 2.6f, 3.f, 0.f }, White, Ink, 356.f, 22.f, DZ::Align::Center);
        // Down to the panel's y 454: six lines at S 25, more a little smaller; still too long, it ends in "...".
        MenuParts::Put(pen, MenuParts::Wrap(MenuParts::Flat(25.f, 800), c.facts.text, 356.f, 12, 1.35f, 20.f, 454.f - 220.f, true), 32.f, 220.f, White, Ink);
    }

    // In and out with the A menu's timing; the content changes with the cursor at once. Not moved by
    // ListDx: on a wider picture it stays in the middle of the gap.
    static void ItemCardOver(const Pen &screen, const PartyView &view, const PartyClock &clock, float out)
    {
        const PartyItemCard now = PartyItemCardOf(view);
        const PartyItemCard &c = now.on ? now : clock.cardWas;
        float q = 0.f;
        if (now.on) q = clock.still ? 1.f : Screens::Hud::K(clock.card, 0.f, MenuIn, OutCubic);
        else if (c.on && !clock.still && clock.cardClose >= 0.f) q = 1.f - Screens::Hud::K(clock.cardClose, 0.f, MenuOut, InCubic);
        if (q <= 0.f) return;
        const bool honey = view.look == PartyLook::Honeycomb;
        ItemCardFace(screen.At(honey ? 806.f : 780.f, honey ? 358.f : 354.f).Faded(q * (1.f - out)), c, honey);
    }

    // How dimmed row `i` is: all but the chosen one behind a menu, list or question; all while working.
    static float Dimmed(const PartyView &view, const PartyClock &clock, int i)
    {
        if (!view.busy.empty()) return 1.f;
        if (view.page == PartyPage::Items || view.page == PartyPage::Ask) return i == view.cursor ? 0.f : 1.f;
        return i == view.cursor ? 0.f : MenuShown(view, clock);
    }

    // The old details out in the first half, the new ones in in the second: never two sets at once.
    static void CardSwap(const Pen &pen, const PartyView &view, const PartyClock &clock, const CardLook &k)
    {
        const int n = (int)view.mons.size();
        const float p = Swap(clock);
        const bool old = p < 0.5f && clock.from >= 0 && clock.from < n && clock.from != view.cursor;
        const int show = old ? clock.from : view.cursor;
        if (show < 0 || show >= n) return;
        const float w = p >= 1.f || clock.from == view.cursor ? 1.f : old ? 1.f - 2.f * p : 2.f * p - 1.f;
        const float d = k.honey ? (old ? -30.f : 30.f) : (old ? 26.f : -26.f);
        CardContent((k.honey ? pen.At((1.f - w) * d, 0.f) : pen.At(0.f, (1.f - w) * d)).Faded(w), view.mons[show], k);
    }

    static float Selected(const PartyView &view, const PartyClock &clock, int i)
    {
        const float p = Swap(clock);
        if (clock.from == view.cursor || clock.from < 0) return i == view.cursor ? 1.f : 0.f;
        return (i == clock.from ? 1.f - p : 0.f) + (i == view.cursor ? p : 0.f);
    }

    // --- Alola Edge ---

    static void EdgeRow(const Pen &pen, const PartyMonView &m, float sel, bool moving)
    {
        if (moving) pen.Slice("p_row_ring_564x108", 0.f, 0.f);
        if (Blank(m))
        {
            if (sel < 1.f) pen.Slice(m.valid ? "p_row_egg_564x108" : "p_row_unread_564x108", 0.f, 0.f);
            pen.Slice(m.valid ? "p_row_egg_564x108_sel" : "p_row_unread_564x108_sel", 0.f, 0.f, sel);
            pen.Slice("p_disc_86", 26.4f, 11.f);
            if (m.valid)
            {
                pen.Slice("p_egg_62", 69.4f - 25.f, 54.f - 31.f);
                pen.Text(NameOf(m), 130.f, 54.f, Font{ 36.f, 1000, true, 2.6f, 3.f, 0.f }, White, Rgb(0x5A, 0x43, 0x14), DZ::Anchor::Mid);
            }
            else
                pen.Text("?", 69.4f, 54.f, Font{ 62.f, 1000, false, 0.f, 0.f, 0.f }, Unread, Ink, DZ::Anchor::Mid, DZ::Align::Center);
            if (moving) pen.Slice("mark_swap_44", 8.f, -12.f);
            return;
        }
        const char *slug = Fainted(m) ? "fainted" : P::TypeSlug(FirstType(m));
        const Color ink = Fainted(m) ? Rgb(0x35, 0x34, 0x3C) : P::TypeInk(FirstType(m), 0.62f);
        char name[48];
        std::snprintf(name, sizeof(name), "p_row_%s_564x108", slug);
        if (sel < 1.f) pen.Slice(name, 0.f, 0.f);
        std::snprintf(name, sizeof(name), "p_row_%s_564x108_sel", slug);
        pen.Slice(name, 0.f, 0.f, sel);
        pen.Slice("p_disc_86", 26.4f, 11.f);
        Sprite(pen, m, 69.4f, 54.f, 72.f);
        if (m.itemId != 0) pen.Slice("p_itembadge_34", 84.4f, 65.f);
        const Font lv = { 30.f, 1000, false, 2.6f, 3.f, 0.f };
        NameLine(pen, m, 130.4f, 16.f, 32.f, Font{ 32.f, 1000, true, 2.6f, 3.f, 0.f }, 264.f, 16.f,
                 518.f - Pen::LevelWidth(m.level, lv, 18.6f), ink, false, 8.f);
        pen.Level(m.level, 518.f, 18.f, lv, 18.6f, Gold, White, ink);
        pen.Gauge(130.4f, 64.f, 204.f, 22.f, HpFrac(m), P::Look::Edge);
        pen.Count(m.hp, m.maxHp, 348.4f, 62.f, Font{ 26.f, 1000, false, 2.6f, 3.f, 0.f }, 19.f, ink, false);
        const StatusLook st = StatusOf(m);
        if (!st.word.empty()) pen.StatusPill(st.word, 518.f - P::StatusPillWidth(st.word), 60.f, st.fill);
        if (moving) pen.Slice("mark_swap_44", 8.f, -12.f);
    }

    static void DrawEdge(const Pen &screen, const PartyView &view, const PartyClock &clock)
    {
        const float out = Out(clock, 0.f, 0.35f);
        // List and card stand at the picture's two sides, however far apart those are.
        const Pen dock = screen.At(DZ::Side() + (1.f - At(clock, 0.1f, 0.5f, OutQuint) + out) * 740.f, 0.f);
        dock.Slice("p_dock_660x984", 1260.f, 48.f);
        dock.Slice("p_flora_dock", 1260.f, 48.f);
        dock.Slice("p_flora_title_92", 1220.f, 10.f);
        const std::string title = TR("online.party", "Party", "Prompt on the Plaza: open the party. Max 12");
        const int n = std::min(6, (int)view.mons.size());
        const float balls = n > 0 ? 36.f * n - 4.f : 0.f;
        dock.Slice("p_ball_icon_38", 1308.f, 95.f);
        dock.Text(title, 1358.f, 114.f, P::Fit(Font{ 36.f, 1000, true, 3.f, 4.f, 0.f }, title, 1872.f - balls - 24.f - 1358.f, 20.f), White, Ink, DZ::Anchor::Mid);
        for (int i = 0; i < n; i++) dock.Slice((std::string(BallOf(view.mons[i])) + "_32").c_str(), 1872.f - balls + 36.f * i, 98.f);
        for (int pass = 0; pass < 2; pass++)        // the selected row over its neighbours
            for (int i = 0; i < n; i++)
            {
                const float sel = Selected(view, clock, i);
                if ((sel > 0.5f) != (pass == 1)) continue;
                const Place p = RowPlace(PartyLook::Edge, i);
                const float q = At(clock, 0.3f + 0.05f * i, 0.42f, OutBackSoft);
                EdgeRow(dock.At(p.x + (1.f - q) * 140.f, p.y - 3.f * sel).Scaled(0.7f + 0.3f * q, p.w / 2.f, p.h / 2.f).Faded(q * 2.5f).Faded((1.f - out) * (1.f - 0.55f * Dimmed(view, clock, i))),
                        view.mons[i], sel, view.page == PartyPage::Swap && i == view.swapFrom);
            }
        const Pen card = screen.At(-DZ::Side() - (1.f - At(clock, 0.45f, 0.5f, OutQuint) + out) * 800.f, 0.f);
        card.Slice("p_card_720x800", 0.f, 140.f);
        card.Slice("p_flora_card", 0.f, 140.f);
        if (view.page == PartyPage::List) MenuParts::Peek(card, clock.rest, clock.still, 520.f, 140.f);
        card.Slice("p_flora_corner_216", 602.f, 830.f);
        CardFace(card, view, clock, EdgeCard);
        const float ci = At(clock, 0.75f, 0.3f, OutCubic) * (1.f - out);
        Chips(dock.At((1.f - ci) * 30.f, 0.f).Faded(ci), view, 1308.f, 1872.f, 940.f);
    }

    // --- Honeycomb ---

    static void HoneyRow(const Pen &pen, const PartyMonView &m, float sel, bool moving, float dim)
    {
        if (moving) pen.Slice("hc_p_row_ring_500x96", 0.f, 0.f);
        // The veil lies on the plate, the gem and everything on them.
        const auto done = [&]() {
            if (moving) pen.Slice("mark_swap_44", -68.f, -20.f);
            pen.Slice("hc_p_row_veil_500x96", 0.f, 0.f, dim);
        };
        if (Blank(m))
        {
            if (sel < 1.f) pen.Slice(m.valid ? "hc_p_row_500x96" : "hc_p_row_unread_500x96", 0.f, 0.f);
            pen.Slice(m.valid ? "hc_p_row_500x96_sel" : "hc_p_row_unread_500x96_sel", 0.f, 0.f, sel);
            pen.Slice("hc_p_gem_118_halo", -50.f, -11.f, sel);
            pen.Slice("hc_p_gem_egg_118", -50.f, -11.f);
            if (m.valid)
            {
                pen.Slice("hc_p_egg_68", 9.f - 27.f, 41.f - 34.f);
                pen.Text(NameOf(m), 73.f, 48.f, Font{ 34.f, 1000, true, 2.6f, 3.f, 0.f }, White, Ink, DZ::Anchor::Mid);
            }
            else
                pen.Text("?", 9.f, 41.f, Font{ 68.f, 1000, false, 0.f, 0.f, 0.f }, Unread, Ink, DZ::Anchor::Mid, DZ::Align::Center);
            done();
            return;
        }
        const bool fnt = Fainted(m);
        if (sel < 1.f) pen.Slice(fnt ? "hc_p_row_fainted_500x96" : "hc_p_row_500x96", 0.f, 0.f);
        pen.Slice(fnt ? "hc_p_row_fainted_500x96_sel" : "hc_p_row_500x96_sel", 0.f, 0.f, sel);
        pen.Slice("hc_p_gem_118_halo", -50.f, -11.f, sel);
        char name[48];
        std::snprintf(name, sizeof(name), "hc_p_gem_%s_118", fnt ? "fainted" : P::TypeSlug(FirstType(m)));
        pen.Slice(name, -50.f, -11.f);
        Sprite(pen, m, 9.f, 41.f, 87.f);
        if (m.itemId != 0 && dim < 1.f) pen.Slice("hc_p_badge_32", 22.f, 74.f, 1.f - dim);
        NameLine(pen, m, 73.f, 13.f, 30.f, Font{ 30.f, 1000, true, 2.6f, 3.f, 0.f }, 262.f, 16.f, 384.f, Ink, true, 7.f);
        const Font lv = { 24.f, 1000, false, 0.f, 0.f, 0.f };
        const Color dark = Rgb(0x3A, 0x24, 0x00);
        const float w = Pen::LevelWidth(m.level, lv, 15.f) + 24.f;
        pen.H3("hc_p_lv_32", 384.f, 10.f, w, 20.f, 20.f);
        pen.Level(m.level, 384.f + w - 12.f, 14.f, lv, 15.f, dark, dark, Ink);
        pen.Gauge(73.f, 54.f, 200.f, 22.f, HpFrac(m), P::Look::Honeycomb);
        pen.Count(m.hp, m.maxHp, 287.f, 52.f, Font{ 25.f, 1000, false, 2.6f, 3.f, 0.f }, 18.f, Ink, false);
        const StatusLook st = StatusOf(m);
        if (!st.word.empty()) pen.StatusPill(st.word, 456.f - P::StatusPillWidth(st.word), 50.f, st.fill);
        done();
    }

    static void DrawHoney(const Pen &screen, const PartyView &view, const PartyClock &clock)
    {
        const float out = Out(clock, 0.f, 0.4f);
        const int n = std::min(6, (int)view.mons.size());
        const float cin = At(clock, 0.35f, 0.55f, OutBackSoft);
        const Pen card = screen.At(48.f - (1.f - cin) * 120.f - out * 160.f, 144.f + (1.f - cin) * 30.f)
                               .Scaled(0.9f + 0.1f * cin, 360.f, 385.5f).Faded(cin * 2.5f).Faded(1.f - out);
        card.Slice("hc_p_card_720x771", 0.f, 0.f);
        card.Slice("hc_p_flora_card", 0.f, 0.f);
        if (view.page == PartyPage::List) MenuParts::Peek(card, clock.rest, clock.still, 520.f, 0.f);
        card.Slice("hc_p_flora_corner_224", 586.f, 645.f);
        CardFace(card, view, clock, HoneyCard);
        for (int pass = 0; pass < 2; pass++)
            for (int i = 0; i < n; i++)
            {
                const float sel = Selected(view, clock, i);
                if ((sel > 0.5f) != (pass == 1)) continue;
                const Place p = RowPlace(PartyLook::Honeycomb, i);
                const float q = At(clock, 0.1f + 0.06f * i, 0.45f, OutBackSoft), o = Out(clock, 0.03f * i, 0.3f);
                HoneyRow(screen.At(p.x + (1.f - q) * 120.f + o * 140.f - 16.f * sel, p.y).Scaled(0.6f + 0.4f * q, p.w / 2.f, p.h / 2.f)
                               .Faded(q * 2.5f).Faded(1.f - o), view.mons[i], sel,
                         view.page == PartyPage::Swap && i == view.swapFrom, Dimmed(view, clock, i));
            }
        const float ci = At(clock, 0.55f, 0.3f, OutCubic) * (1.f - out);
        const Pen top = screen.At((1.f - ci) * 30.f, 0.f).Faded(ci);
        const std::string title = TR("online.party", "Party", "Prompt on the Plaza: open the party. Max 12");
        const Font f = { 28.f, 1000, false, 0.f, 0.f, 0.f };
        const Color navy = Rgb(0x1B, 0x2A, 0x4A);
        const float pillW = std::round(86.f + P::TextWidth(title, f));
        top.H3("hc_x_pill_56", 48.f, 48.f, pillW, 34.f, 35.f);
        top.Slice("hc_p_flora_title_72", 48.f + pillW - 30.f, 18.f);
        top.Slice("hc_p_ball_36", 60.f, 58.f);
        top.Text(title, 108.f, 76.f, f, navy, navy, DZ::Anchor::Mid);
        if (n > 0)
        {
            const float w = 34.f * n + 34.f;
            top.H3("hc_x_pill_56", 1872.f - w, 48.f, w, 34.f, 35.f);
            for (int i = 0; i < n; i++) top.Slice((std::string(BallOf(view.mons[i])) + "_30").c_str(), 1872.f - w + 12.f + 34.f * i, 61.f);
        }
        Chips(top, view, 1328.f, 1872.f, 1000.f);
    }

    void DrawPartyStyled(UI::Canvas &canvas, const PartyView &view, const PartyClock &clock)
    {
        DZ::Begin(canvas);
        UI::StyleD::Page(canvas, view.look == PartyLook::Honeycomb ? 42 : 41);
        const Pen screen = P::PagePen(canvas);
        // The game's own Party scene is a plain pattern: the Bag's background goes over it.
        MenuParts::Backdrop(canvas, view.look == PartyLook::Honeycomb ? MenuParts::HoneyTone : MenuParts::EdgeTone);
        if (view.mons.empty()) return;      // the loading gap: nothing read yet
        if (view.look == PartyLook::Honeycomb) DrawHoney(screen, view, clock);
        else DrawEdge(screen, view, clock);
        ItemCardOver(screen, view, clock, Out(clock, 0.f, 0.35f));
        MenuOver(screen, view, clock, Out(clock, 0.f, 0.35f));
    }
}
