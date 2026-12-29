#include "Screens/BoxesStyled.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <vector>

#include "Lang.hpp"
#include "Screens/MenuParts.hpp"
#include "UI/Design.hpp"
#include "UI/GameAssets.hpp"
#include "UI/PlateKit.hpp"
#include "UI/StyleD.hpp"
#include "UI/Theme.hpp"

namespace OneScreen
{
    using namespace MenuParts;
    using UI::Theme::Button;

    PartyLook BoxesLookFor(UiStyle style, bool slices)
    {
        if (style == UiStyle::Current || !slices) return PartyLook::Current;
        return style == UiStyle::Honeycomb ? PartyLook::Honeycomb : PartyLook::Edge;
    }

    bool BoxMon::operator==(const BoxMon &o) const
    {
        return known == o.known && egg == o.egg && shiny == o.shiny && name == o.name && nature == o.nature && ability == o.ability && item == o.item
            && trainer == o.trainer && level == o.level && gender == o.gender && types[0] == o.types[0] && types[1] == o.types[1] && ball == o.ball
            && icon == o.icon && natureUp == o.natureUp && natureDown == o.natureDown && best == o.best;
    }
    bool BoxCard::operator==(const BoxCard &o) const
    {
        for (int i = 0; i < 6; i++) if (marks[i] != o.marks[i]) return false;
        return kind == o.kind && text == o.text && entries == o.entries && cursor == o.cursor && above == o.above && below == o.below;
    }

    // --- Places (1080p mockup px) ---

    struct Skin
    {
        bool honey;
        float ix, right, partyX, menuX, tileW;      // the panel's content and its right edge; the party; the cards; a Box List tile
        operator const Tone &(void) const { return honey ? HoneyTone : EdgeTone; }
    };
    static const Skin Edge = { false, 704.f, 1872.f, 1748.f, 792.f, 275.f }, Honey = { true, 696.f, 1832.f, 1708.f, 784.f, 267.f };
    static const Skin &SkinOf(PartyLook look) { return look == PartyLook::Honeycomb ? Honey : Edge; }

    static const float PanelX = 656.f, PanelY = 54.f, PanelH = 972.f, HintY = 950.f;
    static const float SlotW = 146.f, SlotH = 126.f, SlotDx = 158.f, SlotDy = 138.f, SlotY = 210.f;
    static const float PartyW = 124.f, PartyH = 100.f, PartyDy = 112.f, PartyY = 180.f, GridW = 936.f;
    static const float NameDx = 248.f, NameY = 108.f, NameW = 440.f, NameH = 66.f, ChipY = 118.f;
    static const float LeftX = 48.f, LeftW = 560.f, LeftMid = 328.f;
    static const float CardW = 760.f, MenuY = 220.f, MenuH = 640.f, AskY = 360.f, AskH = 380.f, OptW = 680.f, OptH = 62.f, OptStep = 76.f;
    static const float TileH = 116.f, TileDy = 134.f, TileGap = 22.f, TileY = 184.f;
    static const float MarkDx = 348.f, MarkDy = 118.f, MarkW = 332.f, MarkH = 104.f;
    static const float PageX = 92.f;
    static const u32 Party = BoxCursorParty;
    static const int EntriesShown = 6;

    static float SlotLeft(const Skin &k, u32 i) { return i < Party ? k.ix + SlotDx * (i % BoxColumns) : k.partyX; }
    static float SlotTop(u32 i) { return i < Party ? SlotY + SlotDy * (i / BoxColumns) : PartyY + PartyDy * (i - Party); }

    static void Own(const Pen &pen, const Tone &k, const char *name, float x, float y, float alpha = 1.f)
    {
        char full[48];
        std::snprintf(full, sizeof(full), "%sc_%s", k.honey ? "hc_" : "", name);
        pen.Slice(full, x, y, alpha);
    }

    // --- Words ---

    static std::string BoxListWord(void) { return TR("pc.box_list", "Box List", "Box List title and the SELECT hint. Max 14"); }
    static std::string OkWord(void) { return TR("prompt.ok", "OK", "Button hint beside A: go on. Max 10"); }
    static std::string PositionWord(u32 n, u32 count)
    {
        return Filled(TR("pc.position", "Box {n} of {count}", "PC: which box this is; two numbers. Max 20"), { { "n", std::to_string(n) }, { "count", std::to_string(count) } });
    }
    static std::string StatWord(int i)
    {
        switch (i)
        {
        case 0:  return TR("mon.hp", "HP", "HP label, as the game abbreviates it. Max 3");
        case 1:  return TR("mon.stat.atk", "Attack", "Stat name, stats row. Max 12");
        case 2:  return TR("mon.stat.def", "Defense", "Stat name, stats row. Max 12");
        case 3:  return TR("mon.stat.spa", "Sp. Atk", "Stat name, stats row. Max 12");
        case 4:  return TR("mon.stat.spd", "Sp. Def", "Stat name, stats row. Max 12");
        default: return TR("mon.stat.spe", "Speed", "Stat name, stats row. Max 12");
        }
    }
    static std::string NatureWord(void) { return TR("mon.nature", "Nature", "Info row label. Max 14"); }
    static std::string AbilityWord(void) { return TR("mon.ability", "Ability", "Info row label. Max 14"); }
    static std::string ItemWord(void) { return TR("mon.item", "Held item", "Info row label. Max 14"); }
    static std::string TrainerWord(void) { return TR("mon.ot", "OT", "Info row label, the original trainer, abbreviated as the game does. Max 4"); }
    static std::string ItemOr(const std::string &item) { return item.empty() ? std::string(TR("mon.no_item", "No item", "Value when nothing is held. Max 16")) : item; }
    static std::string EggWord(void) { return TR("mon.egg", "Egg", "Name shown for an Egg. Max 10"); }

    std::string BoxBusySay(BoxBusy what, const std::string &mon)
    {
        switch (what)
        {
        case BoxBusy::Pick: return Filled(TR("pc.busy.pick", "Picking up {mon}...", "PC, while the game does it; {mon} a Pok\xC3\xA9mon. Max 36"), { { "mon", mon } });
        case BoxBusy::Drop: return Filled(TR("pc.busy.drop", "Putting {mon} down...", "PC, while the game does it; {mon} a Pok\xC3\xA9mon. Max 36"), { { "mon", mon } });
        default:            return Filled(TR("pc.busy.menu", "Options for {mon}...", "PC, while the game's menu opens; {mon} a Pok\xC3\xA9mon. Max 36"), { { "mon", mon } });
        }
    }

    // --- What the view says ---

    static bool Carrying(const BoxesView &v) { return v.mode == BoxMode::Carrying; }
    static bool HasCard(const BoxesView &v) { return v.card.kind != BoxCard::None && !v.picker; }
    static u8 TypeAt(const BoxesView &v, u32 i) { return i < Party ? v.slotTypes[i] : v.partyTypes[i - Party]; }
    static const std::string &LabelAt(const BoxesView &v, u32 i) { return i < Party ? v.slots[i] : v.party[i - Party]; }
    static bool IsSlot(u32 cursor) { return cursor < Party + BoxPartySlots; }
    // The place the carried Pokemon came from: empty until it is put down.
    static bool Source(const BoxesView &v, u32 i) { return Carrying(v) && v.heldIndex == (int)i && (i >= Party || v.heldTray == (int)v.tray); }
    static bool Holds(const BoxesView &v, u32 i) { return !LabelAt(v, i).empty() && !Source(v, i); }

    int BoxListTop(int top, int cursor, int count)
    {
        const int row = cursor / BoxListColumns, rows = (count + BoxListColumns - 1) / BoxListColumns;
        if (row < top) top = row;
        if (row >= top + BoxListRows) top = row - BoxListRows + 1;
        return std::max(0, std::min(top, rows - BoxListRows));
    }

    bool BoxListDrag::Step(bool touching, int tx, int ty, int pickTop, int count, int &rows)
    {
        rows = -1;
        if (wait)
        {
            wait = down = touching;
            return false;
        }
        const bool began = touching && !down, ended = !touching && down;
        down = touching;
        if (began)
        {
            moved = false;
            x = tx;
            y = ty;
            top = pickTop;
        }
        else if (touching)
        {
            const int dy = y - ty, row = (int)(TileDy / DZ::Scale);
            if (dy > 6 || dy < -6) moved = true;
            const int most = std::max(0, (count + BoxListColumns - 1) / BoxListColumns - BoxListRows);
            const int to = std::max(0, std::min(most, top + (dy + (dy >= 0 ? row / 2 : -row / 2)) / row));
            if (moved && to != pickTop) rows = to;
        }
        return ended && !moved;
    }

    // --- Motion ---

    static const float LiftTime = 0.35f, HintsIn = 0.30f, EntryStep = 0.03f, EntryIn = 0.2f;

    bool BoxesStyledMoving(PartyLook look, const BoxesClock &c)
    {
        if (look == PartyLook::Current) return false;
        if (RestMoving(c.rest, c.still)) return true;
        if (c.still) return false;
        const auto moves = [](const BoxesClock::Move &m) { return m.from >= 0 && m.t < Fade; };
        return c.shown < HintsIn + In || moves(c.cursor) || moves(c.entry) || moves(c.list) || moves(c.wall) || c.out < Fade || c.in < Fade || c.lift < LiftTime
            || c.card < EntryStep * (EntriesShown + 1) + EntryIn;
    }
    static Pen Enter(const Pen &pen, const BoxesClock &c, float delay, float dx, float dy) { return Arrive(pen, c.still, c.shown, delay, dx, dy); }
    static float Weight(const BoxesClock &c, const BoxesClock::Move &m, int i, int to) { return MenuParts::Weight(c.still, m.t, m.from, i, to); }

    // --- Icons ---

    // The game's icon, 4 : 3, `height` tall, around (cx, cy); `drop`: a hard shadow that far below. False: not there yet.
    static bool Icon(const Pen &pen, const UI::PokeIconCache *icons, u16 index, float cx, float cy, float height, float drop = 0.f)
    {
        const UI::PokeIcon *icon = icons != nullptr && index != 0 ? icons->Find(index) : nullptr;
        if (icon == nullptr) return false;
        pen.IconOf(*icon, cx, cy, height, drop);
        return true;
    }

    // --- The boxes ---

    static void Panel(const Pen &pen, const Skin &k)
    {
        SidePanel(pen, k, "c_panel", PanelX, PanelY, 1920.f - PanelX);
        Flower(pen, k, "line_left", PanelX, PanelY + PanelH - 440.f);
        Flower(pen, k, "corner", (k.honey ? 1872.f : 1900.f + DZ::Side()) - 62.f, PanelY - 58.f);
    }

    static void Head(const Pen &pen, const BoxesView &v, const Skin &k, const BoxesClock &clock)
    {
        const Tone &tone = k;
        const float sel = Weight(clock, clock.cursor, BoxCursorName, (int)v.cursor), nx = k.ix + NameDx, end = k.ix + GridW;
        const bool gold = sel >= 0.5f;
        pen.Chip(k.ix, ChipY, Button::L, "");
        Own(pen, k, "name", nx, NameY);
        if (sel > 0.f)
        {
            Own(pen, k, "name_gold_sel", nx, NameY, sel);
            Bloom(pen, k, 60, nx + 2.f, NameY + 33.f, sel);
        }
        Mid(pen, v.boxName, nx + NameW / 2.f, NameY + 33.f, Bare(O3(32.f), gold), gold ? tone.ink : White, tone.ink, 370.f, 20.f, DZ::Align::Center);
        pen.Chip(end - 48.f, ChipY, Button::R, "");
        Mid(pen, UI::Theme::Upper(TR("pc.party", "Party", "PC: heading over the party's column. Max 10")), k.partyX + PartyW / 2.f, 136.f, LabelFont(), tone.label, tone.ink,
            154.f, 15.f, DZ::Align::Center);
        // Which box; what is carried; how many are in it.
        const std::string where = UI::Theme::Upper(PositionWord(v.tray + 1, v.unlocked));
        const float after = k.ix + Mid(pen, where, k.ix, 188.f, LabelFont(21.f), tone.label, tone.ink, 420.f, 15.f) + 26.f;
        if (Carrying(v) && v.moving.known)
            Mid(pen, UI::Theme::Upper(Filled(TR("pc.moving", "Moving {mon}", "PC, while a Pok\xC3\xA9mon is carried; {mon} its name. Max 26"),
                                             { { "mon", v.moving.egg ? EggWord() : v.moving.name } })),
                after, 188.f, LabelFont(21.f), Gold, tone.ink, end - 130.f - after, 15.f);
        int n = 0;
        for (u32 i = 0; i < BoxSlots; i++) n += Holds(v, i);
        const Font f = O2(22.f);
        const std::string of = " / " + std::to_string(BoxSlots);
        Mid(pen, of, end, 188.f, f, tone.soft, tone.ink, 0.f, 0.f, DZ::Align::Right);
        Mid(pen, std::to_string(n), end - P::TextWidth(of, f), 188.f, f, White, tone.ink, 0.f, 0.f, DZ::Align::Right);
    }

    // The field behind the slots, for the wallpaper the player picked for this box: our own colour
    // and drawing, none of the game's picture. By the game's number (BoxLayoutWallpapers).
    static const char *WallSlug(u8 wall)
    {
        static const char *const names[BoxWallpapers + 1] = { "forest", "city", "desert", "savanna", "crag", "volcano", "snow", "cave",
                                                          "beach", "seafloor", "river", "sky", "center", "machine", "checks", "simple", "extra" };
        return wall <= BoxExtraWall ? names[wall] : nullptr;
    }
    static void Wall(const Pen &pen, const MenuParts::Tone &k, const char *part, u8 wall, float x, float y, float alpha)
    {
        const char *slug = WallSlug(wall);
        if (slug == nullptr || alpha <= 0.f) return;
        char name[24];
        std::snprintf(name, sizeof(name), "%s_%s", part, slug);
        Own(pen, k, name, x, y, alpha);
    }
    static void Field(const Pen &pen, const BoxesView &v, const Skin &k, const BoxesClock &clock)
    {
        const float full = k.honey ? 0.9f : 1.f, x = k.ix - 12.f, y = SlotY - 6.f;
        const bool fading = !clock.still && clock.wall.from >= 0 && clock.wall.t < Fade && clock.wall.from != v.wall;
        const float p = fading ? Ease(false, clock.wall.t, 0.f, Fade) : 1.f;
        // The old one stays whole under the new one: the panel must not shine through between two of the same colour.
        if (fading) Wall(pen, k, "wall", (u8)clock.wall.from, x, y, WallSlug(v.wall) != nullptr ? full : full * (1.f - p));
        Wall(pen, k, "wall", v.wall, x, y, full * p);
    }

    static void Slot(const Pen &screen, const BoxesView &v, const Skin &k, const UI::PokeIconCache *icons, u32 i, float sel, float dim)
    {
        const Tone &tone = k;
        const bool party = i >= Party, gold = sel >= 0.5f;
        const float w = party ? PartyW : SlotW, h = party ? PartyH : SlotH;
        const Pen pen = screen.At(SlotLeft(k, i), SlotTop(i));
        const char *own = party ? "pslot" : "slot";
        Own(pen, k, own, 0.f, 0.f);
        if (sel > 0.f)
        {
            Own(pen, k, party ? "pslot_gold_sel" : "slot_gold_sel", 0.f, 0.f, sel);
            Bloom(pen, k, 40, 7.f, h - 7.f, sel);
        }
        if (!Holds(v, i)) return;
        const u8 type = TypeAt(v, i);
        const Pen on = pen.Faded(dim);
        char name[40];
        std::snprintf(name, sizeof(name), "c_floor_%s_94", P::TypeSlug(type));
        on.Slice(name, (w - 94.f) / 2.f, party ? 70.f : 88.f, party ? 0.9f : 1.f);
        const u16 icon = party ? v.partyIcons[i - Party] : v.slotIcons[i];
        if (!Icon(on, icons, icon, w / 2.f, h / 2.f, party ? 75.f : 90.f))
            Mid(on, type == BoxTypeEgg ? EggWord() : LabelAt(v, i), w / 2.f, h / 2.f, Bare(O2(22.f), gold), gold ? tone.ink : White, tone.ink, w - 16.f, 7.f,
                DZ::Align::Center);
        if (!party && v.slotItem[i]) on.Slice("c_item_16", 116.f, 98.f);
        if (party ? v.partyShiny[i - Party] : v.slotShiny[i]) on.Slice("c_shiny_26", 10.f, 7.f);
    }

    // The one carried, over the cursor's place; it rises from the slot it was in.
    static void Carried(const Pen &pen, const BoxesView &v, const Skin &k, const BoxesClock &clock, const UI::PokeIconCache *icons)
    {
        if (!Carrying(v) || !IsSlot(v.cursor)) return;
        const float q = clock.still ? 1.f : Screens::Hud::K(clock.lift, 0.f, LiftTime, Screens::Hud::OutBackSoft);
        const float cx = SlotLeft(k, v.cursor) + (v.cursor < Party ? SlotW : PartyW) / 2.f, y = SlotTop(v.cursor);
        if (!Icon(pen, icons, v.moving.icon != 0 ? v.moving.icon : v.heldIcon, cx, y + 60.f - 26.f * q, 90.f + 15.f * q, 14.f * q) && v.moving.known)
            Mid(pen, v.moving.egg ? EggWord() : v.moving.name, cx, y + 30.f, O2(22.f), Gold, (k.honey ? HoneyTone : EdgeTone).ink, SlotW - 16.f, 7.f, DZ::Align::Center);
    }

    // --- Hints ---

    struct Hints
    {
        struct One { Button button; std::string label; float x, w; } one[4];
        int count = 0;
        float size = 22.f, y = HintY;
    };
    static float PillWidth(void) { return std::round(P::TextWidth(BoxListWord(), O2(22.f)) + 56.f); }
    static std::string BackWord(void) { return PartyWord("Back"); }

    static Hints HintsOf(const BoxesView &v)
    {
        const Skin &k = SkinOf(v.look);
        Hints h;
        const auto add = [&h](Button b, const std::string &label) { h.one[h.count++] = { b, label, 0.f, 0.f }; };
        bool pill = false;
        if (v.picker)
        {
            add(Button::A, TR("pc.go", "Go to box", "Button hint beside A in the Box List. Max 16"));
            add(Button::B, BackWord());
        }
        else if (v.card.kind == BoxCard::Message)
        {
            add(Button::A, OkWord());
            h.y = 656.f;
            h.one[0].w = P::ChipWidth(h.one[0].label);
            h.one[0].x = k.menuX + CardW - 40.f - h.one[0].w;
            return h;
        }
        else if (HasCard(v))
        {
            add(Button::A, OkWord());
            add(Button::B, BackWord());
        }
        else if (v.mode == BoxMode::Modal)
            return h;               // the game's menu is on its way
        else
        {
            pill = true;
            const bool list = v.cursor == BoxCursorBoxList;
            if (v.jumpTo >= 0) add(Button::B, PartyWord("Cancel"));     // on the way to a box of the list
            else if (Carrying(v))
            {
                if (list) add(Button::A, BoxListWord());
                else if (IsSlot(v.cursor)) add(Button::A, TR("pc.put_down", "Put down", "Button hint beside A while holding. Max 12"));
                add(Button::B, TR("pc.put_back", "Put back", "Button hint beside B while holding. Max 12"));
            }
            else
            {
                if (list) add(Button::A, BoxListWord());
                else if (v.cursor == BoxCursorName) add(Button::A, TR("pc.box_options", "Box options", "Button hint beside A on the box's name. Max 18"));
                else if (IsSlot(v.cursor) && Holds(v, v.cursor))
                {
                    add(Button::A, TR("pc.move", "Move", "Button hint beside A: pick this Pok\xC3\xA9mon up. Max 10"));
                    add(Button::X, TR("pc.options", "Options", "Button hint beside X: the game's menu for this Pok\xC3\xA9mon. Max 10"));
                    add(Button::Y, PartyWord("Details"));
                }
                add(Button::B, PartyWord("Close"));
            }
        }
        const float room = k.right - k.ix - (pill ? PillWidth() + 24.f : 0.f);
        for (;; h.size -= 1.f)
        {
            float x = k.ix;
            for (int i = 0; i < h.count; i++)
            {
                h.one[i].x = x;
                h.one[i].w = P::ChipWidth(h.one[i].label, h.size);
                x += h.one[i].w + 14.f;
            }
            if (x - 14.f - k.ix <= room || h.size <= 14.f) return h;
        }
    }
    static bool Busy(const BoxesView &v) { return !v.busy.empty() || (v.waiting && v.mode == BoxMode::Unknown); }
    // Turning a box needs no dimming: the box slides.
    static bool Dimmed(const BoxesView &v) { return Busy(v) && v.turning == 0; }
    // A line instead of the hints: what the game is doing.
    static std::string Note(const BoxesView &v)
    {
        if (!v.say.empty()) return v.say;
        if (v.busy.empty() && v.waiting && v.mode == BoxMode::Unknown)
            return UI::Theme::FormatPanelHint(TR("pc.busy.bottom", "Bottom screen busy (L+R shows it)", "PC, when the game's own screen is busy; L+R are the buttons. Max 48"));
        return "";
    }
    // The Box List button.
    static void ListButton(const Pen &pen, const BoxesView &v, const Skin &k, const BoxesClock &clock)
    {
        const Tone &tone = k;
        const float sel = Weight(clock, clock.cursor, BoxCursorBoxList, (int)v.cursor), w = PillWidth(), x = k.right - w, inset = k.honey ? 8.f : 0.f;
        const std::string own = k.honey ? "hc_c_pill" : "c_pill";
        pen.H3(own.c_str(), x, HintY, w, 21.f, 21.f + inset);
        if (sel > 0.f)
        {
            pen.H3((own + "_gold_sel").c_str(), x, HintY, w, 28.f, 28.f + inset, sel);
            Bloom(pen, k, 48, x + 1.f, HintY + 23.f, sel);
        }
        Mid(pen, BoxListWord(), x + 28.f, HintY + 23.f, Bare(O2(22.f), sel >= 0.5f), sel >= 0.5f ? tone.ink : White, tone.ink);
    }

    static void DrawHints(const Pen &pen, const BoxesView &v, const Skin &k)
    {
        const Tone &tone = k;
        const std::string note = Note(v);
        const Hints h = HintsOf(v);
        if (!note.empty())
            Mid(pen, note, k.ix, HintY + 23.f, O2(24.f), tone.soft, tone.ink, k.right - k.ix - 330.f, 17.f);
        else
            for (int i = 0; i < h.count; i++) (Dimmed(v) ? pen.Faded(0.4f) : pen).Chip(h.one[i].x, h.y, h.one[i].button, h.one[i].label, h.size);
    }

    // --- The left column ---

    static void Backing(const Pen &pen, const Tone &k, float x, float y, float w, float h)
    {
        pen.Fill(x, y, w, h, 14.f, k.honey ? Rgb(4, 34, 50, 0x99) : Rgb(8, 16, 44, 0xA8));
        pen.Ring(x, y, w, h, 14.f, 2.f, Rgb(0xFF, 0xFF, 0xFF, 0x24));
    }

    // What the nature raises and lowers, on two lines ending at `right`. Where they start (`right`: a neutral nature).
    static float NatureArrows(const Pen &pen, const Tone &k, int up, int down, float right, float mid)
    {
        if (up < 1 || down < 1 || up == down) return right;
        float left = right;
        for (int i = 0; i < 2; i++)
        {
            const Color c = i == 0 ? Rgb(0xFF, 0xB0, 0x8A) : Rgb(0x9A, 0xD0, 0xFF);
            const float y = mid + (i == 0 ? -12.f : 12.f), x = right - Mid(pen, StatWord(i == 0 ? up : down), right, y, O2(18.f), c, k.ink, 130.f, 13.f, DZ::Align::Right) - 14.f;
            const float s = i == 0 ? 1.f : -1.f, back[6] = { x - 10.f, y + 7.f * s, x + 10.f, y + 7.f * s, x, y - 8.5f * s }, arrow[6] = { x - 7.f, y + 5.f * s, x + 7.f, y + 5.f * s, x, y - 6.f * s };
            pen.Path(back, 3, k.ink);
            pen.Path(arrow, 3, c);
            left = std::min(left, x - 10.f);
        }
        return left;
    }

    static void Portrait(const Pen &pen, const Tone &k, const BoxMon &m, const UI::PokeIconCache *icons)
    {
        char name[40];
        if (m.egg) Flower(pen, k, "nest", 88.f, 94.f);
        std::snprintf(name, sizeof(name), "portrait_%s_300", m.egg ? "normal" : P::TypeSlug(m.types[0]));
        Own(pen, k, name, 178.f, 146.f);
        Icon(pen, icons, m.icon, LeftMid, k.honey ? 281.f : 296.f, 195.f);
        if (m.egg) Flower(pen, k, "nest_bloom", 390.f, 354.f);
    }

    static void Left(const Pen &pen, const BoxesView &v, const Skin &skin, const UI::PokeIconCache *icons)
    {
        const Tone &k = skin;
        const bool held = Carrying(v);
        const BoxMon &m = held ? v.moving : v.at;
        if (m.known) Portrait(pen, k, m, icons);
        else if (!held) Flower(pen, k, "spray", 108.f, 176.f);
        if (held)
        {
            const std::string word = UI::Theme::Upper(TR("pc.holding", "HOLDING", "Left column label while a Pok\xC3\xA9mon rides the cursor, capitals. Max 12"));
            const Font f = P::Fit(Font{ 20.f, 1000, false, 2.2f, 2.f, 1.f }, word, 220.f, 14.f);
            Backing(pen, k, LeftX, 140.f, std::round(P::TextWidth(word, f) + 36.f), 40.f);
            pen.Text(word, LeftX + 18.f, 160.f, f, White, k.ink, DZ::Anchor::Mid);
        }
        Backing(pen, k, LeftX - 24.f, 480.f, LeftW + 48.f, 460.f);
        if (!m.known)
        {
            const std::string what = held ? std::string("?") : v.cursor == BoxCursorName ? v.boxName : v.cursor == BoxCursorBoxList ? BoxListWord()
                                                      : std::string(TR("pc.empty", "Empty", "PC: nothing in this place. Max 12"));
            Mid(pen, what, LeftMid, 710.f, O3(40.f), k.soft, k.ink, LeftW, 24.f, DZ::Align::Center);
            return;
        }
        const float right = LeftX + LeftW;
        float end = right;
        if (!m.egg && m.level > 0)
        {
            pen.Level((u8)m.level, right, 508.f, O3(40.f, false), 26.f, Gold, White, k.ink);
            end -= Pen::LevelWidth((u8)m.level, O3(40.f, false), 26.f);
        }
        const float w = Mid(pen, m.egg ? EggWord() : m.name, LeftX, 528.f, O3(48.f), White, k.ink, end - LeftX - 56.f, 26.f);
        if (m.egg) return;
        if (m.gender < 2) pen.Slice(m.gender == 0 ? "gender_male_26" : "gender_female_26", LeftX + w + 12.f, 516.f);
        float x = LeftX;
        for (int i = 0; i < 2; i++)
            if (m.types[i] < 18 && (i == 0 || m.types[1] != m.types[0])) x += pen.TypePill(m.types[i], x, 570.f, 30.f) + 10.f;
        const UI::GameAssets *assets = UI::GetGameAssets();
        const UI::Image *ball = assets != nullptr && m.ball >= 1 && m.ball <= 16 ? assets->Ball(m.ball) : nullptr;
        if (ball != nullptr) pen.Picture(*ball, 24, x + 20.f, 585.f, 32.f);
        if (m.shiny) pen.Slice("c_shiny_26", 580.f, 572.f);
        const std::string rows[4][2] = { { NatureWord(), m.nature }, { AbilityWord(), m.ability }, { ItemWord(), ItemOr(m.item) }, { TrainerWord(), m.trainer } };
        for (int i = 0; i < 4; i++)
        {
            const float y = 630.f + 70.f * i, mid = y + 29.f;
            InfoRow(pen, k, LeftX, y, LeftW, 58.f);
            Label(pen, k, rows[i][0], LeftX + 20.f, mid, 150.f);
            const float to = i == 0 ? NatureArrows(pen, k, m.natureUp, m.natureDown, right - 22.f, mid) - 12.f : right - 20.f;
            Mid(pen, rows[i][1], LeftX + 190.f, mid, O2(25.f), White, k.ink, to - LeftX - 190.f, 18.f);
        }
    }

    // --- The cards ---

    // The first entry shown: more than six move with the cursor.
    static int FirstEntry(const BoxCard &c) { return std::max(0, std::min(c.cursor - EntriesShown + 1, (int)c.entries.size() - EntriesShown)); }
    static int ShownEntries(const BoxCard &c) { return std::min(EntriesShown, (int)c.entries.size()); }
    static float EntryY(bool ask, int shown, int row) { return (ask ? AskY + AskH - 24.f : MenuY + MenuH - 24.f) - OptStep * shown + OptStep * row; }
    static float MarkY(int i) { return i < 6 ? MenuY + 78.f + MarkDy * (i / 2) : EntryY(false, 2, i - 6); }
    static const char *EntrySlice(const Skin &k) { return k.honey ? "hc_c_opt" : "c_opt"; }

    static void Card(const Pen &pen, const BoxesView &v, const Skin &skin, const BoxesClock &clock)
    {
        const Tone &k = skin;
        const BoxCard &c = v.card;
        const bool small = c.kind == BoxCard::Ask || c.kind == BoxCard::Message;
        const float x = skin.menuX, y = small ? AskY : MenuY;
        Own(pen, k, small ? "ask" : "menu", x, y);
        Flower(pen, k, "corner", x + CardW - 62.f, y - 72.f);
        if (c.kind == BoxCard::Message)
        {
            const Flow f = Wrap(O2(30.f), c.text, OptW, 4, 1.3f, 20.f, 200.f);
            Put(pen, f, x + 40.f, 510.f - f.Height() / 2.f, White, k.ink);
            return;
        }
        const auto rise = [&](int i) {
            const float p = Ease(clock.still, clock.card, EntryStep * i, EntryIn);
            return pen.At(0.f, 24.f * (1.f - p)).Faded(p);
        };
        if (c.kind == BoxCard::Marking)
        {
            static const char *const shapes[6] = { "circle", "triangle", "square", "heart", "star", "diamond" }, *const states[3] = { "off", "blue", "red" };
            Label(pen, k, TR("pc.marking", "Marking", "PC: title of the window with the six marks. Max 16"), x + 40.f, MenuY + 44.f, OptW);
            for (int i = 0; i < 6; i++)
            {
                const float mx = x + 40.f + MarkDx * (i % 2);
                char name[40];
                Own(pen, k, "mark", mx, MarkY(i));
                const float sel = Weight(clock, clock.entry, i, c.cursor);
                if (sel > 0.f) Own(pen, k, "mark_sel", mx, MarkY(i), sel);
                std::snprintf(name, sizeof(name), "c_mark_%s_%s_64", shapes[i], states[c.marks[i] < 3 ? c.marks[i] : 0]);
                pen.Slice(name, mx + 134.f, MarkY(i) + 20.f);
                if (sel > 0.f) Bloom(pen, k, 40, mx + 7.f, MarkY(i) + 97.f, sel);
            }
            for (int i = 6; i < 8; i++)
                Entry(rise(i - 6), k, EntrySlice(skin), x + 40.f, MarkY(i), OptW, PartyWord(i == 6 ? "Confirm" : "Cancel"), 46.f, Weight(clock, clock.entry, i, c.cursor), false, true);
            return;
        }
        const bool ask = c.kind == BoxCard::Ask;
        const int first = FirstEntry(c), n = ShownEntries(c);
        const float top = EntryY(ask, n, 0);
        const bool above = c.above || first > 0, below = c.below || first + n < (int)c.entries.size();
        const float line = ask ? AskY + 44.f : MenuY + 40.f;
        if (!c.text.empty())
            Put(pen, Wrap(O2(28.f), c.text, OptW, 3, 1.25f, 20.f, top - line - (above ? 30.f : 10.f)), x + 40.f, line, White, k.ink);
        for (int r = 0; r < n; r++)
            Entry(rise(r), k, EntrySlice(skin), x + 40.f, top + OptStep * r, OptW, c.entries[first + r], 46.f, Weight(clock, clock.entry, first + r, c.cursor), false, false);
        const float cx = x + CardW / 2.f, end = top + OptStep * (n - 1) + OptH;
        const float up[6] = { cx, top - 22.f, cx + 12.f, top - 10.f, cx - 12.f, top - 10.f }, down[6] = { cx, end + 22.f, cx + 12.f, end + 10.f, cx - 12.f, end + 10.f };
        if (above) pen.Path(up, 3, Gold);
        if (below) pen.Path(down, 3, Gold);
    }

    // --- The Box List ---

    static int ListCount(const BoxesView &v) { return (int)std::max<u32>(1, std::min<u32>(v.unlocked, 32)); }
    static float TileX(const Skin &k, int i) { return k.ix + (k.tileW + TileGap) * (i % BoxListColumns); }
    static float TileTop(const BoxesView &v, int i) { return TileY + TileDy * (i / BoxListColumns - v.pickTop); }

    static void Bar(const Pen &pen, float x, float y, float w, float h, float frac, Color c, float least)
    {
        pen.Fill(x - 2.f, y - 2.f, w + 4.f, h + 4.f, h / 2.f + 2.f, Rgb(0xFF, 0xFF, 0xFF, 0x24));
        pen.Fill(x, y, w, h, h / 2.f, Rgb(0x0C, 0x10, 0x24));
        if (frac > 0.f) pen.Fill(x, y, std::max(least, w * std::min(1.f, frac)), h, h / 2.f, c);
    }

    static void Tile(const Pen &pen, const BoxesView &v, const Skin &skin, int i, float sel)
    {
        const Tone &k = skin;
        const float x = TileX(skin, i), y = TileTop(v, i), w = skin.tileW;
        const bool gold = sel >= 0.5f;
        const int n = v.counts[i];
        // (The bright one of the box you came from lies over its colour, the plain one under it.)
        const bool here = (u32)i == v.tray;
        if (!here) Own(pen, k, "tile", x, y);
        if (sel < 1.f) Wall(pen, k, "wtile", v.walls[i], x, y, 0.8f);
        if (here) Own(pen, k, "tile_here", x, y);
        if (sel > 0.f)
        {
            Own(pen, k, "tile_gold_sel", x, y, sel);
            Bloom(pen, k, 40, x + 1.f, y + 1.f, sel);
        }
        Mid(pen, v.boxNames[i], x + 20.f, y + 36.f, Bare(O2(25.f, true), gold), gold ? k.ink : White, k.ink, w - 40.f, 12.f);
        Mid(pen, n < 0 ? std::string("...") : std::to_string(n) + "/" + std::to_string(BoxSlots), x + w - 20.f, y + 80.f, Bare(O2(22.f), gold), gold ? k.ink : k.soft, k.ink, 0.f, 0.f,
            DZ::Align::Right);
        Bar(pen, x + 20.f, y + 73.f, w - 124.f, 14.f, (float)n / BoxSlots, n >= (int)BoxSlots ? Rgb(0xFF, 0x6A, 0x4A) : Rgb(0x38, 0xD0, 0x58), 14.f);
    }

    static void List(const Pen &pen, const BoxesView &v, const Skin &skin, const BoxesClock &clock, const UI::PokeIconCache *icons)
    {
        const Tone &k = skin;
        const int n = ListCount(v), rows = (n + BoxListColumns - 1) / BoxListColumns, at = std::max(0, std::min(v.pickCursor, n - 1)), left = rows - v.pickTop;
        if (left < 4) Flower(pen, k, "spray", (skin.ix + skin.right) / 2.f - 220.f, TileY + left * TileDy + 60.f);
        // What is in the one under the cursor.
        Backing(pen, k, LeftX - 24.f, 136.f, LeftW + 48.f, 852.f);
        Flower(pen, k, "spray_small", LeftMid - 132.f, 816.f);
        const Font f = O2(24.f);
        const std::string of = " / " + std::to_string(BoxSlots);
        const float right = LeftX + LeftW;
        Label(pen, k, PositionWord(at + 1, n), LeftX, 176.f, 380.f);
        Mid(pen, of, right, 176.f, f, k.soft, k.ink, 0.f, 0.f, DZ::Align::Right);
        Mid(pen, v.counts[at] < 0 ? std::string("...") : std::to_string(v.counts[at]), right - P::TextWidth(of, f), 176.f, f, White, k.ink, 0.f, 0.f, DZ::Align::Right);
        Mid(pen, v.boxNames[at], LeftX, 226.f, O3(44.f), White, k.ink, LeftW, 24.f);
        for (u32 i = 0; i < BoxSlots; i++)
        {
            const float x = LeftX + 95.6f * (i % BoxColumns), y = 290.f + 94.f * (i / BoxColumns);
            pen.Fill(x, y, 82.f, 82.f, k.honey ? 18.f : 6.f, Rgb(0xFF, 0xFF, 0xFF, 0x1A));
            pen.Ring(x, y, 82.f, 82.f, k.honey ? 18.f : 6.f, 2.f, Rgb(0xFF, 0xFF, 0xFF, 0x1A));
            Icon(pen, icons, v.pickIcons[i], x + 41.f, y + 41.f, 57.f);
        }
        int free = 0;
        bool counted = true;
        for (int i = 0; i < n; i++)
        {
            counted = counted && v.counts[i] >= 0;
            free += (int)BoxSlots - std::max(0, v.counts[i]);
        }
        Mid(pen, Filled(TR("pc.free", "Free spaces: {count}", "Box List left column: total free space; {count} a number. Max 24"), { { "count", counted ? std::to_string(free) : std::string("...") } }),
            LeftX, 810.f, f, k.soft, k.ink, LeftW, 16.f);
        // The boxes.
        Label(pen, k, BoxListWord(), skin.ix, 136.f, 700.f);
        for (int i = v.pickTop * BoxListColumns; i < n && i < (v.pickTop + BoxListRows) * BoxListColumns; i++) Tile(pen, v, skin, i, Weight(clock, clock.list, i, v.pickCursor));
        if (rows > BoxListRows)
        {
            const float h = 652.f * BoxListRows / rows;
            pen.Fill(skin.right + 14.f, TileY, 8.f, 652.f, 4.f, Rgb(0, 0, 0, 0x40));
            pen.Fill(skin.right + 14.f, TileY + (652.f - h) * v.pickTop / (rows - BoxListRows), 8.f, h, 4.f, Rgb(0xFF, 0xFF, 0xFF, 0xCC));
        }
    }

    void DrawBoxesStyled(UI::Canvas &canvas, const BoxesView &v, const BoxesClock &clock, const UI::PokeIconCache *icons)
    {
        if (v.look == PartyLook::Current) return;
        DZ::Begin(canvas);
        const Skin &k = SkinOf(v.look);
        UI::StyleD::Page(canvas, k.honey ? 48 : 47);
        const Pen screen = P::PagePen(canvas);
        Backdrop(canvas, k);
        const std::string title = TR("pc.title", "PC", "Title of the PC, as the game names it. Max 12");
        Title(Enter(screen, clock, 0.05f, 0.f, -60.f), k, title, "hc_c_pc_36");
        Panel(Enter(screen, clock, 0.05f, 140.f, 0.f), k);
        if (v.picker)
        {
            List(screen, v, k, clock, icons);
            DrawHints(screen, v, k);
            return;
        }
        const bool card = HasCard(v);
        if (!card) Left(Enter(screen, clock, 0.09f, -140.f, 0.f), v, k, icons);
        Head(Enter(screen, clock, 0.09f, 140.f, 0.f), v, k, clock);
        // Another box: the old one leaves on one side, the new one comes from the other. The party stays.
        if (!card) Peek(screen, clock.rest, clock.still, PanelX + 860.f, PanelY);
        const Pen grid = Enter(screen, clock, 0.14f, 140.f, 0.f);
        Pen turn = grid;
        if (!clock.still)
        {
            const float p = v.turning != 0 ? (clock.out >= 100.f ? 0.f : Ease(false, clock.out, 0.f, Fade)) : 1.f - Ease(false, clock.in, 0.f, Fade);
            if (p > 0.f) turn = grid.At((v.turning != 0 ? -60.f : 60.f) * clock.dir * p, 0.f).Faded(1.f - p);
        }
        Field(grid, v, k, clock);
        const float dim = Dimmed(v) ? 0.45f : 1.f;
        for (u32 i = 0; i < Party + BoxPartySlots; i++)
            Slot(i < Party ? turn : grid, v, k, icons, i, Weight(clock, clock.cursor, (int)i, (int)v.cursor), dim);
        Carried(grid, v, k, clock, icons);
        const Pen foot = Enter(screen, clock, HintsIn, 0.f, 60.f);
        ListButton(foot, v, k, clock);
        if (!card)
        {
            DrawHints(foot, v, k);
            return;
        }
        Shade(screen, Ease(clock.still, clock.card, 0.f, Fade));
        Left(screen, v, k, icons);
        Card(screen, v, k, clock);
        DrawHints(screen, v, k);
    }

    // --- Taps ---

    static u32 KeyOf(Button b)
    {
        return b == Button::A ? BoxesKeyA : b == Button::B ? BoxesKeyB : b == Button::X ? BoxesKeyX : BoxesKeyY;
    }

    static std::string PageHint(bool trade)
    {
        return trade ? BackWord() : std::string(TR("pc.boxes", "Boxes", "Button hint beside Y: back to the boxes. Max 10"));
    }

    BoxesHit BoxesStyledHitTest(const BoxesView &v, int x, int y)
    {
        BoxesHit none;
        if (v.look == PartyLook::Current) return none;
        const Skin &k = SkinOf(v.look);
        const auto in = [&](float rx, float ry, float rw, float rh) {
            const UI::Rect r = DZ::PageRect(rx, ry, rw, rh);
            return x >= r.x && x < r.Right() && y >= r.y && y < r.Bottom();
        };
        const auto is = [](BoxesHit::Kind kind, int index) { BoxesHit h; h.kind = kind; h.index = index; return h; };
        if (v.details)
            return in(PageX, HintY + 4.f, P::ChipWidth(PageHint(false)), 46.f) ? is(BoxesHit::Key, (int)BoxesKeyY) : none;
        const bool card = HasCard(v);
        if (!card && !v.picker && (Busy(v) || (v.mode != BoxMode::Idle && v.mode != BoxMode::Carrying))) return none;
        const Hints h = HintsOf(v);
        for (int i = 0; i < h.count; i++) if (in(h.one[i].x, h.y, h.one[i].w, 46.f)) return is(BoxesHit::Key, (int)KeyOf(h.one[i].button));
        if (v.picker)
        {
            for (int i = v.pickTop * BoxListColumns; i < ListCount(v) && i < (v.pickTop + BoxListRows) * BoxListColumns; i++)
                if (in(TileX(k, i), TileTop(v, i), k.tileW, TileH)) return is(BoxesHit::PickTile, i);
            return x < DZ::PageRect(PanelX, 0.f, 10.f, 10.f).x ? is(BoxesHit::Key, (int)BoxesKeyB) : none;
        }
        if (card)
        {
            const float left = k.menuX + 40.f;
            if (v.card.kind == BoxCard::Marking)
            {
                for (int i = 0; i < 6; i++) if (in(left + MarkDx * (i % 2), MarkY(i), MarkW, MarkH)) return is(BoxesHit::Entry, i);
                for (int i = 6; i < 8; i++) if (in(left, MarkY(i), OptW, OptH)) return is(BoxesHit::Entry, i);
                return none;
            }
            const int first = FirstEntry(v.card), n = ShownEntries(v.card);
            const float top = EntryY(v.card.kind == BoxCard::Ask, n, 0);
            for (int r = 0; r < n; r++) if (in(left, top + OptStep * r, OptW, OptH)) return is(BoxesHit::Entry, first + r);
            if (n > 0 && (v.card.above || first > 0) && in(left, top - 36.f, OptW, 34.f)) return is(BoxesHit::Less, 0);
            if (n > 0 && (v.card.below || first + n < (int)v.card.entries.size()) && in(left, top + OptStep * n - 12.f, OptW, 34.f)) return is(BoxesHit::More, 0);
            return none;
        }
        for (u32 i = 0; i < Party + BoxPartySlots; i++)
            if (in(SlotLeft(k, i), SlotTop(i), i < Party ? SlotW : PartyW, i < Party ? SlotH : PartyH)) return is(BoxesHit::Cell, (int)i);
        if (in(k.ix + NameDx, NameY, NameW, NameH)) return is(BoxesHit::Name, 0);
        if (in(k.ix, ChipY, 48.f, 46.f)) return is(BoxesHit::PrevBox, 0);
        if (in(k.ix + GridW - 48.f, ChipY, 48.f, 46.f)) return is(BoxesHit::NextBox, 0);
        if (in(k.right - PillWidth(), HintY, PillWidth(), 46.f)) return is(BoxesHit::BoxList, 0);
        return none;
    }

    // --- The details page ---

    static int Number(const std::string &text)
    {
        std::string digits;
        for (char c : text) if (c >= '0' && c <= '9') digits += c;
        return digits.empty() ? 0 : std::atoi(digits.c_str());
    }

    bool BoxPageMoving(PartyLook look, float shown, bool still) { return look != PartyLook::Current && !still && shown < 0.05f + In; }

    void DrawBoxPage(UI::Canvas &canvas, const BoxPage &p, float shown, bool still)
    {
        if (p.look == PartyLook::Current) return;
        DZ::Begin(canvas);
        const Tone &k = SkinOf(p.look);
        UI::StyleD::Page(canvas, k.honey ? 52 : 51);
        const Pen pen = Arrive(P::PagePen(canvas), still, shown, 0.05f, -140.f, 0.f);
        const float x = PageX, w = 1020.f, right = x + w, half = 498.f;
        // Who it is. No backdrop: the game's 3D model shows at the top right.
        Own(pen, k, "info", 48.f, PanelY);
        Flower(pen, k, "line_right", 48.f + 1108.f - 330.f, PanelY + PanelH - 300.f);
        Flower(pen, k, "corner", 48.f + 1108.f - 62.f, PanelY - 72.f);
        const int level = Number(p.level);
        float end = right;
        if (level > 0)
        {
            pen.Level((u8)std::min(level, 100), right, 98.f, O3(48.f, false), 30.f, Gold, White, k.ink);
            end -= Pen::LevelWidth((u8)std::min(level, 100), O3(48.f, false), 30.f);
        }
        const float after = Mid(pen, p.name.empty() ? p.species : p.name, x, 122.f, O3(54.f), White, k.ink, end - x - 90.f, 30.f);
        if (p.gender < 2) pen.Slice(p.gender == 0 ? "gender_male_26" : "gender_female_26", x + after + 14.f, 110.f);
        const std::string rows[6][2] = { { p.national ? TR("dex.national_no", "National No.", "Entry: National Pok\xC3\xA9" "dex number. Max 14") : TR("mon.dexno", "No.", "Info row label: Pok\xC3\xA9""dex number. Max 8"), p.dex.empty() ? "—" : p.dex }, { TR("mon.species", "Species", "Info row label. Max 14"), p.species },
                                         { TrainerWord(), p.ot }, { NatureWord(), p.nature }, { AbilityWord(), p.ability }, { ItemWord(), ItemOr(p.item) } };
        for (int i = 0; i < 6; i++)
        {
            const float rx = x + (half + 24.f) * (i % 2), y = 182.f + 76.f * (i / 2), mid = y + 32.f;
            InfoRow(pen, k, rx, y, half, 64.f);
            Label(pen, k, rows[i][0], rx + 20.f, mid, 146.f);
            const float to = i == 3 ? NatureArrows(pen, k, p.natureUp, p.natureDown, rx + half - 22.f, mid) - 12.f : rx + half - 20.f;
            Mid(pen, rows[i][1], rx + 180.f, mid, O2(26.f), White, k.ink, to - rx - 180.f, 18.f);
        }
        // HP and the other five.
        const int hp = Number(p.hp), most = Number(p.hpMax);
        InfoRow(pen, k, x, 426.f, w, 70.f);
        Label(pen, k, StatWord(0), x + 20.f, 461.f, 150.f, 22.f);
        pen.Gauge(x + 180.f, 449.f, 630.f, 24.f, most > 0 ? (float)hp / most : 0.f, k.honey ? P::Look::Honeycomb : P::Look::Edge);
        Mid(pen, p.hp + " / " + p.hpMax, right - 24.f, 461.f, O2(30.f), White, k.ink, 170.f, 20.f, DZ::Align::Right);
        int full = 180;
        for (const std::string &s : p.stats) full = std::max(full, Number(s));
        for (int i = 0; i < 5; i++)
        {
            const float y = 512.f + 78.f * i;
            InfoRow(pen, k, x, y, w, 66.f);
            Label(pen, k, StatWord(i + 1), x + 20.f, y + 33.f, 230.f, 22.f, 16.f);
            Bar(pen, x + 270.f, y + 24.f, 620.f, 18.f, (float)Number(p.stats[i]) / full, k.honey ? Rgb(0x3F, 0xD8, 0xC8) : Rgb(0x4F, 0xA8, 0xFF), 18.f);
            Mid(pen, p.stats[i], right - 24.f, y + 33.f, O2(30.f), White, k.ink, 90.f, 20.f, DZ::Align::Right);
        }
        pen.Chip(x, HintY + 4.f, p.trade ? Button::B : Button::Y, p.offer ? std::string(TR("online.cancel", "Cancel", "Wait card prompt (B). Max 12")) : std::string(PageHint(p.trade)));

        // Its moves, or what the Judge says.
        const float sx = 1248.f, sw = 588.f, top = 562.f;
        Own(pen, k, "side", 1212.f, top);
        Flower(pen, k, "line_right", 1212.f + 660.f - 330.f, top + 464.f - 300.f);
        bool judge = false;
        for (const std::string &j : p.judge) judge = judge || !j.empty();
        Label(pen, k, judge ? TR("mon.judge", "Judge", "Section label: the Judge's words about the stats. Max 14") : TR("mon.moves", "Moves", "Section label. Max 14"), sx, top + 44.f, sw);
        for (int i = 0; judge && i < 6; i++)
        {
            const float y = 630.f + 61.f * i;
            InfoRow(pen, k, sx, y, sw, 53.f);
            Label(pen, k, StatWord(i), sx + 20.f, y + 27.f, 210.f);
            Mid(pen, p.judge[i], sx + sw - 24.f, y + 27.f, O2(25.f), p.best >> i & 1 ? Gold : White, k.ink, 310.f, 18.f, DZ::Align::Right);
        }
        const UI::GameAssets *assets = UI::GetGameAssets();
        for (int i = 0; !judge && i < 4; i++)
        {
            const float y = 636.f + 90.f * i;
            InfoRow(pen, k, sx, y, sw, 78.f);
            float to = sx + sw - 20.f;
            const u16 move = assets != nullptr && !p.moves[i].empty() ? assets->MoveByName(p.moves[i]) : 0;
            const UI::MoveInfo info = move != 0 ? assets->Move(move) : UI::MoveInfo();
            if (info.valid && info.type < 18)
            {
                to -= P::TypePillWidth(info.type, 30.f);
                pen.TypePill(info.type, to, y + 24.f, 30.f);
                to -= 16.f;
            }
            Mid(pen, p.moves[i].empty() ? std::string("\xE2\x80\x93") : p.moves[i], sx + 24.f, y + 39.f, O2(28.f), White, k.ink, to - sx - 24.f, 18.f);
        }
    }
}
