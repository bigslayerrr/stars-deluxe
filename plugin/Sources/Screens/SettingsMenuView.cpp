#include "Screens/SettingsMenuView.hpp"

// See SettingsMenuView.hpp. Sizes are the mockups' 1920 x 1080 pixels through
// StyleD::MX / MY (the design files: M 48, TABY 144, LW 1000, LTOP 262, RH 70,
// RG 14, the help card from x 1092 to the 1860 safe edge).

#include <algorithm>
#include <cmath>
#include <cstring>
#include "Lang.hpp"
#include "UI/Design.hpp"
#include "UI/Theme.hpp"

namespace OneScreen
{
namespace SettingsMenu
{
    using namespace UI;
    namespace K = UI::MenuKit;
    namespace D = UI::StyleD;
    using D::MX;
    using D::MY;

    // --- geometry (mockup pixels) ---
    static constexpr s32 M = 48, TABY = 144, LX = M, LW = 1000, LTOP = 262, RH = 70, RG = 14;
    static constexpr s32 FY = 1080 - M - 46, SAFE_R = 1860;
    static constexpr s32 CX = LX + LW + 44, CY = 236, CW = SAFE_R - CX, CH = FY - 24 - CY;
    static constexpr s32 VW = 300;   // the value box

    Geometry ListGeometry(K::Look look)
    {
        Geometry g;
        if (look == K::Look::D)
        {
            // Edge Bloom: rows 64 + 10, headings 50, the window 724 (whole rows at rest).
            g.rowH = 74;
            g.headH = 50;
            g.area = 724 + 10;
            return g;
        }
        g.rowH = RH + RG;
        g.headH = 46;
        g.area = FY - 30 - LTOP + RG;   // the last row needs no gap under it
        return g;
    }

    static Rect R(s32 x, s32 y, s32 w, s32 h) { return Rect{ MX(x), MY(y), MX(x + w) - MX(x), MY(y + h) - MY(y) }; }
    static s32 InX(K::Look look) { return CX + (look == K::Look::E ? 40 : M); }
    static s32 InW(K::Look look) { return CW - (look == K::Look::E ? 80 : 2 * M); }

    // Wrapped body text in a box, `lineH` canvas pixels a line; returns the lines drawn.
    // Help card body (S 24 / 800, line 1.36) in a box; returns the lines drawn.
    static int Wrapped(Canvas &canvas, const std::string &text, const Rect &box, int maxLines)
    {
        return K::TextBlock(canvas, text, (float)box.x, (float)box.y, (float)box.w, 24.f * 1.36f / Design::Scale,
                            K::TxBody(Rgb(0xFF, 0xFF, 0xFF)), maxLines);
    }
    static constexpr float BodyStep = 24.f * 1.36f;   // mockup px a body line

    // --- strings ---

    std::string TabText(Tab tab)
    {
        switch (tab)
        {
        case Tab::Quick: return TR("settings.tab.quick", "Quick", "Settings menu tab: quick actions (Stars menu). Max 14");
        case Tab::Display: return TR("settings.tab.display", "Display", "Settings menu tab. Max 14");
        case Tab::Battle: return TR("settings.tab.battle", "Battle", "Settings menu tab. Max 14");
        case Tab::Gameplay: return TR("settings.tab.gameplay", "Gameplay", "Settings menu tab. Max 14");
        case Tab::Language: return TR("settings.tab.language", "Language", "Settings menu tab. Max 14");
        case Tab::Experimental: return TR("settings.tab.experimental", "Experimental", "Settings menu tab: options still being tested. Max 14");
        default: return "";
        }
    }

    static std::string GroupText(const char *id)
    {
        if (!std::strcmp(id, "wild")) return TR("settings.group.wild", "WILD POK\u00c9MON", "Settings list heading, capitals. Max 24");
        return TR("settings.group.looks", "SHINY LOOKS", "Settings list heading, capitals: recoloured shiny Pokemon. Max 24");
    }

    std::string RowLabel(Row row)
    {
        switch (row)
        {
        case Row::UiStyle: return TR("settings.row.ui_style", "Battle/UI Style", "Settings row: the look of the redesigned screens. Max 22");
        case Row::Font: return TR("settings.row.font", "Font", "Settings row: the lettering on Stars Deluxe's screens. Max 22");
        case Row::MenuSize: return TR("options.row.menu_size", "Menu Size", "Options row: size of the X menu. Max 22");
        case Row::MenuMotion: return TR("options.row.menu_motion", "Menu Motion", "Options row: how screens open from the X menu. Max 22");
        case Row::Rotom: return TR("options.row.rotom", "Rotom", "Options row: how Rotom looks beside the text box. Max 22");
        case Row::Outlines: return TR("settings.row.outlines", "Outlines", "Settings row: the game's black edge lines around models. Max 22");
        case Row::Fps60: return TR("settings.row.fps60", "60 FPS Field", "Settings row: 60 frames per second while walking. Max 22");
        case Row::Glyphs: return TR("settings.row.glyphs", "Button Glyphs", "Settings row: which button letters the prompts show. Max 22");
        case Row::Shape: return TR("options.row.screen_shape", "Screen Shape", "Options row (ours). Max 22");
        case Row::BattleSize: return TR("options.row.battle_size", "Battle Size", "Options row: size of the battle display. Max 22");
        case Row::Layout: return TR("settings.row.battle_layout", "Battle Layout", "Settings row: how the battle commands are laid out. Max 22");
        case Row::PartyBar: return TR("settings.row.party_bar", "Party Bar", "Settings row: when your party shows in battle. Max 22");
        case Row::OppParty: return TR("settings.row.opponent_party", "Opponent Party", "Settings row: show the other Trainer's party in battle. Max 22");
        case Row::Speed: return TR("settings.row.battle_speed", "Battle Speed", "Settings row: how fast battle messages and bars move. Max 22");
        case Row::GameEffects: return TR("options.row.battle_effects", "Battle Effects", "Options row (the game's own option; use the game's word). Max 16");
        case Row::GameBattleStyle: return TR("options.row.battle_style", "Battle Style", "Options row (the game's own option; use the game's word). Max 16");
        case Row::GameTextSpeed: return TR("options.row.text_speed", "Text Speed", "Options row (the game's own option; use the game's word). Max 16");
        case Row::Instant: return TR("settings.row.instant_text", "Instant Text", "Settings row: text appears at once. Max 22");
        case Row::Skip: return TR("options.row.cutscene_skip", "Cutscene Skip", "Options row: how a cut-scene is skipped. Max 22");
        case Row::GameButtonMode: return TR("options.row.button_mode", "Button Mode", "Options row (the game's own option; use the game's word). Max 16");
        case Row::GamePartyBox: return TR("options.row.party_box", "Party/Box", "Options row: where caught Pokemon go (the game's own option; use the game's word). Max 16");
        case Row::QuickReset: return TR("settings.row.quick_reset", "Quick Reset", "Settings row: L + R + Start goes back to your save. Max 22");
        case Row::Shiny: return TR("settings.row.shiny_odds", "Shiny Odds", "Settings row: the chance of a shiny Pokemon. Max 22");
        case Row::UltraSpace: return TR("settings.row.ultra_space", "Ultra Space", "Settings row: which game's Ultra Wormhole legendaries appear. Max 22");
        case Row::Extras: return TR("settings.row.wild_extras", "Extra Wild Pok\u00e9mon", "Settings row: Pokemon with no wild spot turn up. Max 22");
        case Row::LookOnix: return TR("options.row.look_onix", "Crystal Onix & Steelix", "Options row: shiny Onix/Steelix recolour. Max 22");
        case Row::LookGengar: return TR("options.row.look_gengar", "White Gengar", "Options row: shiny Gengar recolour. Max 22");
        case Row::LookDragonite: return TR("options.row.look_dragonite", "Blue Dragonite", "Options row: shiny Dragonite recolour. Max 22");
        case Row::LookGarchomp: return TR("options.row.look_garchomp", "Purple Garchomp", "Options row: shiny Garchomp recolour. Max 22");
        case Row::LookSlowpoke: return TR("options.row.look_slowpoke", "Lavender Slowpoke", "Options row: shiny Slowpoke recolour. Max 22");
        case Row::Follower: return TR("options.row.following", "Following Pok\u00e9mon", "Options row: the party's first Pokemon walks behind the player. Max 22");
        case Row::Blur: return TR("settings.row.edge_blur", "Edge Blur", "Settings row (experimental): the game's blur at the screen edges. Max 22");
        case Row::Steady: return TR("settings.row.steady_player", "Steady Player at 60 FPS", "Settings row (experimental): the player moves at 30 Hz. Max 26");
        default: return "";
        }
    }

    std::string RowHelp(Row row)
    {
        switch (row)
        {
        case Row::UiStyle: return TR("settings.help.ui_style", "How menus and battles look. Alola Edge: hex plates and stripes. Honeycomb: capsules and hex gems.", "Settings help card. Max 120");
        case Row::Font: return TR("settings.help.font", "Original is the game\u2019s own lettering. Nunito is rounder and easier to read on a big screen.", "Settings help card. Max 120");
        case Row::MenuSize: return TR("settings.help.menu_size", "The size of the X menu.", "Settings help card. Max 120");
        case Row::MenuMotion: return TR("settings.help.menu_motion", "Reduced opens every screen with a plain fade, no zoom or slide.", "Settings help card. Max 120");
        case Row::Rotom: return TR("settings.help.rotom", "How Rotom looks beside the text box.", "Settings help card. Max 120");
        case Row::Outlines: return TR("settings.help.outlines", "The game\u2019s black edge lines around Pok\u00e9mon and people.", "Settings help card. Max 120");
        case Row::Fps60: return TR("settings.help.fps60", "60 frames per second while walking around. Battles and scenes stay at the game\u2019s speed.", "Settings help card. Max 120");
        case Row::Glyphs: return TR("settings.help.glyphs", "Which button letters and shapes the prompts show.", "Settings help card. Max 120");
        case Row::Shape: return TR("settings.help.screen_shape", "Keep the 16:9 picture, or fill a wider screen.", "Settings help card. Max 120");
        case Row::BattleSize: return TR("settings.help.battle_size", "The size of the battle display. Smaller parts move toward their corners and show more of the battle.", "Settings help card. Max 120");
        case Row::Layout: return TR("settings.help.battle_layout", "How the battle commands are laid out.", "Settings help card. Max 120");
        case Row::PartyBar: return TR("settings.help.party_bar", "When your party shows in battle: while choosing a command, always, or never.", "Settings help card. Max 120");
        case Row::OppParty: return TR("settings.help.opponent_party", "Show how many Pok\u00e9mon the other Trainer has left, and which have fainted.", "Settings help card. Max 120");
        case Row::Speed: return TR("settings.help.battle_speed", "How fast battle messages and HP and EXP bars move.", "Settings help card. Max 120");
        case Row::GameEffects: return TR("settings.help.battle_effects", "Move animations in battle.", "Settings help card (the game's own option). Max 120");
        case Row::GameBattleStyle: return TR("settings.help.battle_style", "Switch: you may swap Pok\u00e9mon when a foe faints. Set: you may not.", "Settings help card (the game's own option). Max 120");
        case Row::GameTextSpeed: return TR("settings.help.text_speed", "How fast text appears.", "Settings help card (the game's own option). Max 120");
        case Row::Instant: return TR("settings.help.instant_text", "Text appears at once. The end of each page still waits for a press.", "Settings help card. Max 120");
        case Row::Skip: return Theme::KeyText(TR("settings.help.cutscene_skip", "Hold {y} to skip a scene, press {y} once, or never.", "Settings help card; {y} is the button Y. Max 120"));
        case Row::GameButtonMode: return TR("settings.help.button_mode", "L works as A.", "Settings help card (the game's own option). Max 120");
        case Row::GamePartyBox: return TR("settings.help.party_box", "Where a caught Pok\u00e9mon goes when your party is full.", "Settings help card (the game's own option). Max 120");
        case Row::QuickReset: return TR("settings.help.quick_reset", "L + R + Start goes straight back to your save.", "Settings help card. Max 120");
        case Row::Shiny: return TR("settings.help.shiny_odds", "The chance of a shiny Pok\u00e9mon each time. The Shiny Charm and SOS chains still add theirs.", "Settings help card. Max 120");
        case Row::UltraSpace: return TR("settings.help.ultra_space", "Which legendaries and Ultra Beasts the Ultra Wormhole gives.", "Settings help card. Max 120");
        case Row::Extras: return TR("settings.help.wild_extras", "A few Pok\u00e9mon Ultra Sun has no wild spot for, and every region\u2019s starters.", "Settings help card. Max 120");
        case Row::LookOnix: case Row::LookGengar: case Row::LookDragonite: case Row::LookGarchomp: case Row::LookSlowpoke:
            return TR("settings.help.look", "A recolour for this shiny Pok\u00e9mon.", "Settings help card. Max 120");
        case Row::Follower: return TR("settings.help.following", "Your first Pok\u00e9mon walks behind you. Still being worked on: it may clip through scenery. Tell us about bugs!", "Settings help card. Max 120");
        case Row::Blur: return TR("settings.help.edge_blur", "Turn off the game\u2019s blur at the edges of the screen.", "Settings help card. Max 120");
        case Row::Steady: return TR("settings.help.steady_player", "Steady moves your character at 30 Hz to avoid small glitches at 60 FPS.", "Settings help card. Max 120");
        default: return "";
        }
    }

    static std::string Word(const char *w, bool gameRow)
    {
        auto is = [&](const char *x) { return std::strcmp(w, x) == 0; };
        if (is("off")) return TR("options.value.off", "Off", "Options value: switched off. Max 12");
        if (is("on")) return TR("options.value.on", "On", "Options value: switched on. Max 12");
        if (is("medium")) return TR("options.value.medium", "Medium", "Options value (Battle/Menu Size). Max 12");
        if (is("small")) return TR("options.value.small", "Small", "Options value (Battle/Menu Size). Max 12");
        if (is("extra_small")) return TR("options.value.extra_small", "Extra Small", "Options value (Battle Size). Max 12");
        if (is("minimal")) return TR("options.value.minimal", "Minimal", "Options value (Battle/Menu Size). Max 12");
        if (is("full")) return TR("options.value.full", "Full", "Options value (Menu Motion): all animations. Max 12");
        if (is("reduced")) return TR("options.value.reduced", "Reduced", "Options value (Menu Motion): fewer animations. Max 12");
        if (is("game_art")) return TR("options.value.game_art", "Game art", "Options value (Rotom): the game's own art. Max 12");
        if (is("vector")) return TR("options.value.vector", "Vector", "Options value (Rotom): smooth drawn art. Max 12");
        if (is("pixel")) return TR("options.value.pixel", "Pixel", "Options value (Rotom): pixel sprite. Max 12");
        if (is("fill")) return TR("options.value.fill", "Fill", "Options value (Screen Shape): fill a wide screen. Max 12");
        if (is("hold")) return TR("options.value.hold", "Hold", "Options value (Cutscene Skip): hold the button. Max 12");
        if (is("press")) return TR("options.value.press", "Press", "Options value (Cutscene Skip): one press. Max 12");
        if (is("slow")) return TR("options.value.slow", "Slow", "Options value (Text Speed). Game's word. Max 12");
        if (is("normal") && gameRow) return TR("options.value.normal", "Normal", "Options value (Text Speed). Game's word. Max 12");
        if (is("fast") && gameRow) return TR("options.value.fast", "Fast", "Options value (Text Speed). Game's word. Max 12");
        if (is("switch")) return TR("options.value.switch", "Switch", "Options value (Battle Style). Game's word. Max 12");
        if (is("set")) return TR("options.value.set", "Set", "Options value (Battle Style). Game's word. Max 12");
        if (is("default")) return TR("options.value.default", "Default", "Options value (Button Mode). Game's word. Max 12");
        if (is("l_is_a")) return TR("settings.value.l_is_a", "L=A", "Settings value (Button Mode). Game's word. Max 12");
        if (is("manual")) return TR("options.value.manual", "Manual", "Options value (Party/Box). Game's word. Max 12");
        if (is("automatic")) return TR("options.value.automatic", "Automatic", "Options value (Party/Box). Game's word. Max 12");
        if (is("current")) return TR("settings.value.current", "Classic", "Settings value (Battle/UI Style): the earlier look. Max 12");
        if (is("alola_edge")) return TR("settings.value.alola_edge", "Alola Edge", "Settings value (Battle/UI Style): style name. Max 12");
        if (is("honeycomb")) return TR("settings.value.honeycomb", "Honeycomb", "Settings value (Battle/UI Style): style name. Max 12");
        if (is("original")) return TR("settings.value.original", "Original", "Settings value (Font): the game's lettering. Max 12");
        if (is("nunito")) return "Nunito";   // a font's name
        if (is("glyphs_3ds")) return "3DS";
        if (is("glyphs_xbox")) return "Xbox";
        if (is("glyphs_playstation")) return "PlayStation";
        if (is("glyphs_nintendo")) return "Nintendo";
        if (is("ratio_16_9")) return "16:9";
        if (is("classic")) return TR("settings.value.classic", "Classic", "Settings value (Battle Layout). Max 12");
        if (is("bar")) return TR("settings.value.bar", "Bar", "Settings value (Battle Layout). Max 12");
        if (is("rail")) return TR("settings.value.rail", "Rail", "Settings value (Battle Layout). Max 12");
        if (is("choosing")) return TR("settings.value.choosing", "Choosing", "Settings value (Party Bar): while choosing a command. Max 12");
        if (is("always")) return TR("settings.value.always", "Always", "Settings value (Party Bar). Max 12");
        if (is("normal")) return TR("settings.value.normal", "Normal", "Settings value (Battle Speed). Max 12");
        if (is("fast")) return TR("settings.value.fast", "Fast", "Settings value (Battle Speed). Max 12");
        if (is("instant")) return TR("settings.value.instant", "Instant", "Settings value (Battle Speed). Max 12");
        if (is("mixed")) return TR("settings.value.mixed", "Mixed", "Settings value (Ultra Space): both games' legendaries. Max 12");
        if (is("ultra_sun")) return TR("settings.value.ultra_sun", "Ultra Sun", "Settings value (Ultra Space): the game's name. Max 12");
        if (is("ultra_moon")) return TR("settings.value.ultra_moon", "Ultra Moon", "Settings value (Ultra Space): the game's name. Max 12");
        if (is("smooth")) return TR("settings.value.smooth", "Smooth", "Settings value (Steady Player). Max 12");
        if (is("steady")) return TR("settings.value.steady", "Steady", "Settings value (Steady Player). Max 12");
        if (!std::strncmp(w, "odds_", 5)) return std::string("1/") + (w + 5);
        return w;
    }

    std::string ValueText(Row row, int value)
    {
        const RowDef &d = Def(row);
        if (value < 0 || value >= d.count)
            return row == Row::Speed ? TR("settings.value.custom", "Custom", "Settings value (Battle Speed): messages and bars set apart in the settings file. Max 12")
                                     : std::string("\u2014");
        return Word(d.values[value], (d.flags & FlagGame) != 0);
    }

    static std::string AppliesText(Applies a, bool longForm)
    {
        switch (a)
        {
        case Applies::Live: return longForm ? TR("settings.badge.live.long", "CHANGES AT ONCE", "Help card badge, capitals. Max 30")
                                            : TR("settings.badge.live", "LIVE", "Row badge, capitals. Max 14");
        case Applies::NextScreen: return longForm ? TR("settings.badge.next.long", "APPLIES ON THE NEXT SCREEN", "Help card badge, capitals. Max 30")
                                                  : TR("settings.badge.next", "NEXT SCREEN", "Row badge, capitals. Max 14");
        case Applies::OnConfirm: return TR("settings.applies.confirm", "APPLIES: WHEN YOU CONFIRM", "Help card badge, capitals: the game's own options. Max 30");
        case Applies::NextEncounter: return TR("settings.applies.encounter", "APPLIES: NEXT ENCOUNTER", "Help card badge, capitals. Max 30");
        case Applies::NextWormhole: return TR("settings.applies.wormhole", "APPLIES: NEXT WORMHOLE", "Help card badge, capitals. Max 30");
        case Applies::NextBattle: return TR("settings.applies.battle", "APPLIES: NEXT BATTLE", "Help card badge, capitals. Max 30");
        case Applies::NextOneMet: return TR("settings.applies.one_met", "APPLIES: NEXT TIME ONE APPEARS", "Help card badge, capitals. Max 30");
        }
        return "";
    }

    static std::string BadgeNew(void) { return TR("settings.badge.new", "NEW", "Row badge, capitals: new in this version. Max 14"); }
    static std::string BadgeExp(void) { return TR("settings.badge.experimental", "EXPERIMENTAL", "Row badge, capitals: still being tested. Max 14"); }
    static std::string BadgeGame(bool longForm)
    {
        return longForm ? TR("settings.badge.game.long", "THE GAME\u2019S OWN OPTION", "Help card badge, capitals. Max 30")
                        : TR("settings.badge.game", "GAME", "Row badge, capitals: the game's own option. Max 14");
    }

    // --- drawing ---

    static int VisibleCount(const View &v)
    {
        return Fits(v.items, v.st.first, ListGeometry(v.look));
    }

    static int RowNumber(const std::vector<Item> &items, int index)
    {
        int n = 0;
        for (int i = 0; i <= index && i < (int)items.size(); i++) if (!items[i].heading) n++;
        return n;
    }

    static int RowTotal(const std::vector<Item> &items)
    {
        int n = 0;
        for (const Item &it : items) if (!it.heading) n++;
        return n;
    }

    static void DrawTabs(Canvas &canvas, const View &v)
    {
        const std::vector<Tab> tabs = Tabs(v.st.menu);
        s32 x = MX(M);
        const s32 y = MY(TABY), badgeH = MY(40);
        K::ButtonGlyph(canvas, x + K::ButtonW(Theme::Button::L, (float)badgeH) * 0.5f, (float)(y + MY(32)), (float)badgeH, Theme::Button::L);
        x += (s32)std::lround(K::ButtonW(Theme::Button::L, (float)badgeH)) + MX(12);
        for (int i = 0; i < (int)tabs.size(); i++)
        {
            const std::string label = TabText(tabs[i]);
            K::Tab(canvas, v.look, x, y, label, i == v.st.tab);
            x += K::TabWidth(v.look, label) + MX(v.look == K::Look::E ? 14 : 16);
        }
        K::ButtonGlyph(canvas, x + K::ButtonW(Theme::Button::R, (float)badgeH) * 0.5f, (float)(y + MY(32)), (float)badgeH, Theme::Button::R);
    }

    static void DrawRow(Canvas &canvas, const View &v, Row row, s32 y, bool on)
    {
        const RowDef &d = Def(row);
        const bool game = (d.flags & FlagGame) != 0;
        const Rect plate = R(LX, y, LW, RH);
        K::RowPlate(canvas, v.look, plate, on, game);
        const int rowId = K::LogBox((float)plate.x, (float)plate.y, (float)plate.w, (float)plate.h, "row");
        const std::string label = RowLabel(row);
        const s32 lx = MX(LX + 52);
        const s32 valueX = MX(LX + LW - VW - 34);
        const s32 room = valueX - MX(24) - lx;
        K::TextStyle ls = K::TxLabel(on);
        if (on) ls.colour = D::DarkInk;
        float lw = K::TextW(label, ls);
        if (lw > room) { ls.size = std::max(24.f, ls.size * room / lw); lw = K::TextW(label, ls); }
        K::Text(canvas, label, (float)lx, (float)plate.y, std::min(lw, (float)room), (float)plate.h, ls, Align::Left, rowId);
        // Badges after the label: GAME (Options), NEW, EXPERIMENTAL, NEXT SCREEN, while they fit.
        float bx = lx + lw + MX(16);
        const s32 bh = MY(30), by = plate.y + (plate.h - bh) / 2;
        auto badge = [&](K::Badge b, const std::string &text) {
            const s32 w = K::BadgeWidth(text, bh);
            if (bx + w > valueX - MX(20)) return;
            K::DrawBadge(canvas, (s32)std::lround(bx), by, bh, b, text);
            bx += w + MX(10);
        };
        if (game) badge(K::Badge::Game, BadgeGame(false));
        if (d.flags & FlagNew) badge(K::Badge::New, BadgeNew());
        if (d.flags & FlagExperimental) badge(K::Badge::Experimental, BadgeExp());
        if (d.applies == Applies::NextScreen) badge(K::Badge::Next, AppliesText(Applies::NextScreen, false));
        const int value = v.values[(int)row];
        const Rect box = R(LX + LW - VW - 34, y + (RH - 48) / 2, VW, 48);
        K::ValueBox(canvas, v.look, box, ValueText(row, value), CanLeft(value) || value < 0, CanRight(value, d.count) || value < 0, on);
    }

    static void DrawList(Canvas &canvas, const View &v)
    {
        const Geometry g = ListGeometry(v.look);
        const int shown = VisibleCount(v);
        s32 y = LTOP;
        for (int i = v.st.first; i < v.st.first + shown; i++)
        {
            const Item &it = v.items[i];
            if (it.heading)
            {
                K::Heading(canvas, v.look, MX(LX + 8), MY(y + 14), MX(LW), GroupText(it.group));
                y += g.headH;
            }
            else
            {
                DrawRow(canvas, v, it.row, y, i == v.st.sel);
                y += g.rowH;
            }
        }
        const int total = RowTotal(v.items), before = RowNumber(v.items, v.st.first - 1);
        int rowsShown = 0;
        for (int i = v.st.first; i < v.st.first + shown; i++) if (!v.items[i].heading) rowsShown++;
        if (total > rowsShown)
        {
            K::ScrollBar(canvas, R(LX + LW + 14, LTOP, 8, FY - 30 - LTOP), before, rowsShown, total);
            std::string range = Lang::Fill(TR("settings.list.range", "{from}–{to} of {total}", "Settings list: which rows show. Max 16"),
                                           { { "from", std::to_string(before + 1) }, { "to", std::to_string(before + rowsShown) }, { "total", std::to_string(total) } });
            range = UI::Theme::Upper(range);
            K::Text(canvas, range, (float)MX(LX + LW - 300), (float)MY(LTOP - 44), (float)MX(300), (float)MY(26), K::TxCrumb(K::HeadingInk(v.look)), Align::Right);
            // The category on the left of the same line, so the counter isn't on its own (Edge has both).
            const std::string where = UI::Theme::Upper(TabText(Tabs(v.st.menu)[v.st.tab]));
            K::Text(canvas, where, (float)MX(LX + 8), (float)MY(LTOP - 44), (float)MX(LW - 320), (float)MY(26), K::TxCrumb(K::HeadingInk(v.look)), Align::Left);
        }
    }

    // The style preview's note (mockup pv.style): which screens the style changes.
    static std::string ScreensHeading(void) { return TR("settings.screens", "SCREENS IT CHANGES", "Help card heading under the style preview, capitals. Max 30"); }
    static std::string ScreensText(void)
    {
        return TR("settings.screens.style", "Battle, X menu, Party, Summary, Bag, Pokédex, PC and these menus. Classic keeps the earlier look.",
                  "Help card: the screens Battle/UI Style changes. Max 110");
    }

    static s32 DrawPreview(Canvas &canvas, const View &v, Row row, s32 top, s32 x, s32 w)
    {
        // A live preview where it helps (mockup pv*): three style swatches, the two fonts (each in its
        // own face), the battle size frame, the outline. Returns the bottom (mockup px).
        const int value = v.values[(int)row];
        K::TextStyle on = K::TxValue(false), off = K::TxValue(false);
        on.size = off.size = 21.f; on.outline = off.outline = Design::Outline::None;
        on.colour = Rgb(0xFF, 0xD8, 0x4A); off.colour = Rgb(0xFF, 0xFF, 0xFF, 0xD9);
        if (row == Row::UiStyle || row == Row::Font)
        {
            const int n = row == Row::UiStyle ? 3 : 2;
            const s32 gap = 20, cw = (w - gap * (n - 1)) / n, ch = row == Row::UiStyle ? 130 : 150;
            for (int i = 0; i < n; i++)
            {
                const Rect r = R(x + i * (cw + gap), top, cw, ch);
                canvas.FillRoundRect(r, MX(22), Rgb(0x04, 0x0E, 0x28, 0x8C));
                if (i == value) canvas.StrokeRoundRect(r, MX(22), D::Gold, 2);
                const int id = K::LogBox((float)r.x, (float)r.y, (float)r.w, (float)r.h, "preview");
                if (row == Row::UiStyle)
                {
                    for (int k = 0; k < 3; k++)
                    {
                        const Rect line = R(x + i * (cw + gap) + 18, top + 20 + k * 34, cw - 60, 24);
                        const K::Look look = i == 2 ? K::Look::E : K::Look::D;
                        if (i == 0) canvas.FillRoundRect(line, line.h / 2, k == 1 ? D::Gold : Rgb(0x22, 0x3A, 0x6A));
                        else K::RowPlate(canvas, look, line, k == 1, false);
                    }
                }
                else
                {
                    Design::SampleFont(i == 0 ? 1 : 0);
                    K::TextStyle big = K::TxLabel(false);
                    big.size = 34.f;
                    K::Text(canvas, "Aa Bb 12", (float)MX(x + i * (cw + gap) + 24), (float)MY(top + 24), (float)MX(cw - 48), (float)MY(46), big, Align::Left, id);
                    K::TextStyle small = K::TxValue(false);
                    small.size = 24.f; small.outline = Design::Outline::None;
                    K::Text(canvas, "Pokémon", (float)MX(x + i * (cw + gap) + 24), (float)MY(top + 88), (float)MX(cw - 48), (float)MY(34), small, Align::Left, id);
                    Design::SampleFont(-1);
                }
                K::Text(canvas, ValueText(row, i), (float)MX(x + i * (cw + gap)), (float)MY(top + ch + 8), (float)MX(cw), (float)MY(28), i == value ? on : off, Align::Center);
            }
            s32 y = top + ch + 8 + 28;
            if (row == Row::UiStyle)
            {
                y += 26;
                K::Heading(canvas, v.look, MX(x), MY(y), MX(w), ScreensHeading());
                y += 36;
                y += (s32)(Wrapped(canvas, ScreensText(), R(x, y, w, 0), 3) * BodyStep);
            }
            return y;
        }
        if (row == Row::BattleSize || row == Row::Outlines)
        {
            const s32 fh = row == Row::BattleSize ? 240 : 190;
            const Rect frame = R(x, top, w, fh);
            canvas.FillRoundRect(frame, MX(22), Rgb(0x04, 0x0E, 0x28, 0x8C));
            if (row == Row::BattleSize)
            {
                static const int pct[4] = { 100, 80, 65, 60 };   // BattleScale (BattleScreen.cpp); Minimal is a layout of its own
                const int p = value >= 0 && value < 4 ? pct[value] : 80;
                const s32 pw = 300 * p / 100, ph = 74 * p / 100;
                K::RowPlate(canvas, K::Look::E, R(x + 24, top + 22, pw, ph), false, false);
                K::RowPlate(canvas, K::Look::E, R(x + w - 24 - pw, top + fh - 22 - ph, pw, ph), true, false);
            }
            else
            {
                const Color edge = value == 1 ? D::Navy : Rgb(0, 0, 0, 0);
                const Rect body = R(x + w / 2 - 70, top + 25, 140, 140);
                canvas.FillRoundRect(Rect{ body.x - 2, body.y - 2, body.w + 4, body.h + 4 }, body.w / 2 + 2, edge);
                canvas.FillRoundRect(body, body.w / 2, Rgb(0xF2, 0xC2, 0x30));
            }
            return top + fh;
        }
        return top;
    }

    // E's card from the top: crumb, title, badges (wrapping); returns the next top (mockup px).
    static s32 CardHead(Canvas &canvas, const View &v, const std::string &crumb, const std::string &title,
                        const std::vector<std::pair<K::Badge, std::string>> &badges)
    {
        K::HelpCard(canvas, v.look, R(CX, CY, CW, CH));
        K::LogBox((float)MX(CX), (float)MY(CY), (float)MX(CW), (float)MY(CH), "card");
        const s32 x = InX(v.look), w = InW(v.look);
        K::Heading(canvas, v.look, MX(x), MY(CY + 36), MX(w), crumb);
        K::TextStyle ts = K::TxCardTitle(40.f);
        if (K::TextW(title, ts) > MX(w)) ts.size = 34.f;
        if (K::TextW(title, ts) > MX(w)) ts.size = std::max(28.f, 34.f * MX(w) / K::TextW(title, ts));
        K::Text(canvas, title, (float)MX(x), (float)MY(CY + 72), (float)MX(w), (float)MY(46), ts, Align::Left);
        s32 y = CY + 72 + 46 + 16;
        s32 bx = MX(x);
        const s32 bh = MY(30);
        for (const auto &b : badges)
        {
            const s32 bw = K::BadgeWidth(b.second, bh);
            if (bx + bw > MX(x + w) && bx > MX(x)) { bx = MX(x); y += 40; }
            K::DrawBadge(canvas, bx, MY(y), bh, b.first, b.second);
            bx += bw + MX(10);
        }
        return badges.empty() ? y : y + 30 + 18;
    }

    static void DrawHelp(Canvas &canvas, const View &v)
    {
        if (v.items.empty() || v.st.sel < 0 || v.st.sel >= (int)v.items.size() || v.items[v.st.sel].heading)
        {
            K::HelpCard(canvas, v.look, R(CX, CY, CW, CH));
            return;
        }
        const s32 x = InX(v.look), w = InW(v.look);
        const Row row = v.items[v.st.sel].row;
        const RowDef &d = Def(row);
        const std::vector<Tab> tabs = Tabs(v.st.menu);
        std::string where = UI::Theme::Upper(TabText(tabs[v.st.tab]));
        where = Lang::Fill(TR("settings.where", "{category} · {n} OF {total}", "Help card: where you are, capitals. Max 30"),
                           { { "category", where }, { "n", std::to_string(RowNumber(v.items, v.st.sel)) }, { "total", std::to_string(RowTotal(v.items)) } });
        std::vector<std::pair<K::Badge, std::string>> badges;
        if (d.flags & FlagNew) badges.push_back({ K::Badge::New, BadgeNew() });
        if (d.flags & FlagExperimental) badges.push_back({ K::Badge::Experimental, BadgeExp() });
        if (d.flags & FlagGame) badges.push_back({ K::Badge::Game, BadgeGame(true) });
        badges.push_back({ d.applies == Applies::Live ? K::Badge::Live : K::Badge::Next, AppliesText(d.applies, true) });
        s32 y = CardHead(canvas, v, where, RowLabel(row), badges);
        const int lines = Wrapped(canvas, RowHelp(row), R(x, y, w, 0), 4);
        y += (s32)(lines * BodyStep) + 28;
        const int value = v.values[(int)row];
        // The key strip sits at the card's foot (as in Alola Edge); everything else stays above it.
        const s32 stripY = CY + CH - 40 - 56, floor = stripY - 20;
        if (d.flags & FlagPreview)
            y = DrawPreview(canvas, v, row, y, x, w) + 24;
        else
        {
            K::Heading(canvas, v.look, MX(x), MY(y), MX(w), TR("settings.choices", "CHOICES", "Help card heading, capitals. Max 24"));
            y += 36;
            const int count = std::min<int>(d.count, 7);
            s32 h = count > 5 ? 46 : 52, gap = count > 5 ? 8 : 10;
            if (y + count * (h + gap) > floor) { h = std::max<s32>(38, (floor - y) / count - 6); gap = 6; }
            for (int i = 0; i < count; i++)
                K::Choice(canvas, v.look, R(x, y + i * (h + gap), w, h), ValueText(row, i), i == value);
            y += count * (h + gap) + 24;
        }
        // The lower card: the setting's current value, big (Edge Bloom has the same panel).
        if (floor - y >= 120 && value >= 0 && value < d.count && !(d.flags & FlagPreview))
        {
            const s32 ph = std::min<s32>(floor - y, 200);
            const Rect panel = R(x, y, w, ph);
            canvas.FillRoundRect(panel, MX(22), Rgb(0x04, 0x28, 0x3C, 0x80));
            const int id = K::LogBox((float)panel.x, (float)panel.y, (float)panel.w, (float)panel.h, "now");
            K::Heading(canvas, v.look, MX(x + 24), MY(y + 18), MX(w - 48), TR("settings.now", "NOW", "Help card: the setting's current value, capitals. Max 16"));
            K::TextStyle big = K::TxCardTitle(40.f);
            big.colour = Rgb(0xFF, 0xD8, 0x4A);
            K::Text(canvas, ValueText(row, value), (float)MX(x + 24), (float)MY(y + 46), (float)MX(w - 48), (float)MY(ph - 60), big, Align::Center, id);
        }
        // Key strip: the default (ticked when it's the current value), or where the game keeps its own.
        const std::string defKey = TR("settings.default", "DEFAULT", "Help card strip label, capitals. Max 10");
        if (d.flags & FlagGame)
            K::InfoRow(canvas, v.look, R(x, stripY, w, 56), TR("settings.kept_in", "KEPT IN", "Help card strip label, capitals. Max 10"),
                       TR("settings.kept_in.game", "Your game file", "Help card strip: where the game's own options are saved. Max 24"));
        else
        {
            const int def = Get(Settings(), row);
            if (def >= 0 && def < d.count)
                K::InfoRow(canvas, v.look, R(x, stripY, w, 56), defKey, ValueText(row, def), def == value);
        }
    }

    // Language tab (mockup stars-09): a radio at each row's right end, ticked on the language in use;
    // "Follow the game" says which language that is; the card lists this menu's title in each.
    static void LanguageRadio(Canvas &canvas, float cx, float cy, float rad, bool on)
    {
        const Rect r{ (s32)std::lround(cx - rad), (s32)std::lround(cy - rad), (s32)std::lround(rad * 2.f), (s32)std::lround(rad * 2.f) };
        if (on)
        {
            canvas.FillRoundRect(r, r.w / 2, Rgb(0x38, 0xD0, 0x58));
            canvas.StrokeRoundRect(r, r.w / 2, D::Navy, 1);
            canvas.Line(cx - rad * 0.42f, cy, cx - rad * 0.1f, cy + rad * 0.32f, 1.2f, D::Navy);
            canvas.Line(cx - rad * 0.1f, cy + rad * 0.32f, cx + rad * 0.45f, cy - rad * 0.32f, 1.2f, D::Navy);
        }
        else
        {
            canvas.FillRoundRect(r, r.w / 2, Rgb(0x04, 0x0E, 0x28, 0x59));
            canvas.StrokeRoundRect(r, r.w / 2, Rgb(0xFF, 0xFF, 0xFF, 0x59), 1);
        }
    }

    static std::string LanguageRowName(int i) { return i == 0 ? TR("settings.language.auto", "Follow the game", "Language list: use the game's language. Max 26") : LanguageName(i); }

    // "(English)" after Follow the game: the game's language, which it follows, also while another one
    // is chosen (as the first-time setup); nothing while the game hasn't set one or has one we don't list.
    static std::string FollowedLanguage(void)
    {
        const int i = LanguageIndex(Lang::GameCode().c_str());
        return i > 0 ? std::string("(") + LanguageName(i) + ")" : std::string();
    }

    // The menu's title in each language: the game's own word for Options (mockup stars-09).
    static const char *TitleIn(int i)
    {
        static const char *const t[LanguageCount] = { "", "Options", "Opciones", "Options", "Optionen", "Opzioni", "Op\u00e7\u00f5es" };
        return i >= 0 && i < LanguageCount ? t[i] : "";
    }
    static std::string TitlesHeading(void) { return TR("settings.language.titles", "THIS MENU’S TITLE IN EACH", "Help card heading on the Language tab, capitals. Max 30"); }

    // A language row's name plus, on Follow the game, the language it follows (smaller, after it).
    static void LanguageRowText(Canvas &canvas, int i, bool on, float x, float y, float w, float h, int id)
    {
        K::TextStyle ls = K::TxLabel(on);
        if (on) ls.colour = D::DarkInk;
        const std::string name = LanguageRowName(i);
        K::Text(canvas, name, x, y, w, h, ls, Align::Left, id);
        const std::string followed = i == 0 ? FollowedLanguage() : std::string();
        if (followed.empty()) return;
        K::TextStyle fs = K::TxValue(false);
        fs.size = 22.f; fs.outline = Design::Outline::None;
        fs.colour = on ? D::DarkInk : Rgb(0xFF, 0xFF, 0xFF, 0xD9);
        const float nw = std::min(w, K::TextW(name, ls)) + 8.f / Design::Scale * 1.5f;
        if (w - nw > K::TextW(followed, fs)) K::Text(canvas, followed, x + nw, y, w - nw, h, fs, Align::Left, id);
    }

    static void DrawLanguage(Canvas &canvas, const View &v)
    {
        for (int i = 0; i < LanguageCount; i++)
        {
            const s32 y = LTOP + i * (RH + RG);
            const bool on = i == v.st.sel;
            const Rect plate = R(LX, y, LW, RH);
            K::RowPlate(canvas, v.look, plate, on, false);
            const int id = K::LogBox((float)plate.x, (float)plate.y, (float)plate.w, (float)plate.h, "row");
            LanguageRowText(canvas, i, on, (float)MX(LX + 52), (float)plate.y, (float)MX(LW - 52 - 110), (float)plate.h, id);
            LanguageRadio(canvas, (float)MX(LX + LW - 60), plate.y + plate.h * 0.5f, (float)MY(18), i == v.language);
        }
        const int x = InX(v.look), w = InW(v.look);
        s32 y = CardHead(canvas, v, TR("settings.language.head", "LANGUAGE", "Help card heading, capitals. Max 24"), LanguageRowName(v.st.sel),
                         { { K::Badge::Live, AppliesText(Applies::Live, true) } });
        y += (s32)(Wrapped(canvas, TR("settings.language.help", "The language of Stars Deluxe’s own menus. The game’s text keeps the game’s language.", "Help card. Max 120"),
                           R(x, y, w, 0), 4) * BodyStep) + 26;
        const s32 floor = CY + CH - 36, n = LanguageCount - 1;
        const s32 h = std::min<s32>(54, (floor - y - 36) / n - 8);
        if (h < 36) return;
        K::Heading(canvas, v.look, MX(x), MY(y), MX(w), TitlesHeading());
        y += 36;
        for (int i = 1; i < LanguageCount; i++)
            K::InfoRow(canvas, v.look, R(x, y + (i - 1) * (h + 8), w, h), LanguageName(i), TitleIn(i));
    }

    static std::string QuickTitle(int i)
    {
        switch ((Quick)i)
        {
        case Quick::Save: return TR("settings.quick.save", "Quick Save", "Quick tile title. Max 18");
        case Quick::Pc: return TR("settings.quick.pc", "Open PC (Boxes)", "Quick tile title. Max 18");
        case Quick::Photo: return TR("settings.quick.photo", "Photo Mode", "Quick tile title. Max 18");
        case Quick::ResetNow: return TR("settings.quick.reset_now", "Quick Reset Now", "Quick tile title. Max 18");
        case Quick::Bottom: return TR("settings.quick.bottom", "Bottom Screen", "Quick tile title. Max 18");
        default: return TR("settings.quick.file", "Settings File", "Quick tile title. Max 18");
        }
    }

    static std::string QuickSub(int i)
    {
        switch ((Quick)i)
        {
        case Quick::Save: return TR("settings.quick.save.sub", "Uses the game\u2019s own save", "Quick tile line. Max 30");
        case Quick::Pc: return TR("settings.quick.pc.sub", "Opens when this menu closes", "Quick tile line. Max 30");
        case Quick::Photo: return TR("settings.quick.photo.sub", "Freeze the game for photos", "Quick tile line. Max 30");
        case Quick::ResetNow: return TR("settings.quick.reset_now.sub", "Back to your save", "Quick tile line. Max 30");
        case Quick::Bottom: return TR("settings.quick.bottom.sub", "Off \u00b7 Small panel \u00b7 Full view", "Quick tile line. Max 30");
        default: return TR("settings.quick.file.sub", "Read it again", "Quick tile line. Max 30");
        }
    }

    static std::string QuickHelp(int i)
    {
        switch ((Quick)i)
        {
        case Quick::Save: return TR("settings.quick.save.help", "Saves your adventure through the game\u2019s own save flow when this menu closes. Only in the overworld, when nothing else is going on.", "Help card. Max 140");
        case Quick::Pc: return TR("settings.quick.pc.help", "Opens your PC Boxes when this menu closes, as at a Pok\u00e9mon Center. Only in the overworld, when nothing else is going on.", "Help card. Max 140");
        case Quick::Photo: return Theme::KeyText(TR("settings.quick.photo.help", "Freezes the game and hides the overlays when this menu closes. Press {b} to leave.", "Help card; {b} is the button B. Max 140"));
        case Quick::ResetNow: return Theme::KeyText(TR("settings.quick.reset_now.help", "Back to your save. Anything since then is lost, so press {a} or tap twice, with a short pause. Hold {b} to stop at the title.", "Help card; {a} and {b} are the buttons A and B. Max 140"));
        case Quick::Bottom: return TR("settings.quick.bottom.help", "Shows the game\u2019s bottom screen on the top screen: off, a small panel or the full view. For the map, or when the game asks you to tap.", "Help card. Max 140");
        default: return TR("settings.quick.file.help", "Reads the settings file again, after you change it on the SD card or in the app.", "Help card. Max 140");
        }
    }

    static Rect TileRect(int i)
    {
        const s32 tw = (LW - 24) / 2, th = 200;
        return R(LX + (i % 2) * (tw + 24), LTOP + (i / 2) * (th + 24), tw, th);
    }

    static void DrawQuick(Canvas &canvas, const View &v)
    {
        const std::string combos[QuickCount] = { v.saveCombo, v.pcCombo, v.photoCombo, "L + R + Start", "L + R", "" };
        for (int i = 0; i < QuickCount; i++)
            K::Tile(canvas, v.look, TileRect(i), QuickTitle(i), QuickSub(i), combos[i], i == v.st.sel, i);
        const int sel = v.st.sel >= 0 && v.st.sel < QuickCount ? v.st.sel : 0;
        const s32 x = InX(v.look), w = InW(v.look);
        s32 y = CardHead(canvas, v, Lang::Fill(TR("settings.quick.where", "QUICK · {n} OF {total}", "Help card: where you are, capitals. Max 30"),
                                               { { "n", std::to_string(sel + 1) }, { "total", std::to_string(QuickCount) } }),
                         QuickTitle(sel), {});
        const int lines = Wrapped(canvas, QuickHelp(sel), R(x, y, w, 0), 5);
        y += (s32)(lines * BodyStep) + 30;
        // No ini names here. The combo shows where one is set.
        if (!combos[sel].empty())
        {
            K::Heading(canvas, v.look, MX(x), MY(y), MX(w), TR("settings.quick.anywhere", "ANYWHERE IN THE FIELD", "Help card heading, capitals. Max 30"));
            const std::string key = UI::Theme::Upper(TR("settings.quick.combo", "Button combo", "Help card label. Max 16"));
            K::InfoRow(canvas, v.look, R(x, y + 36, w, 56), key, combos[sel]);
            y += 36 + 56 + 30;
        }
        // The lower card: the tile's picture, big.
        const s32 bottom = CY + CH - 40;
        if (bottom - y >= 180)
        {
            const float cx = (float)MX(x + w / 2), cy = (float)MY((y + bottom) / 2), r = (float)MY(std::min<s32>(100, (bottom - y) * 4 / 10));
            K::Disc(canvas, cx, cy, r + 1.4f, r + 1.4f, D::Navy);
            K::Disc(canvas, cx, cy, r, r, Rgb(0xF4, 0xF8, 0xFF));
            K::QuickIcon(canvas, sel, cx, cy, r * 0.58f, Rgb(0x10, 0x6A, 0x8A));
        }
    }

    static Rect ConfirmRect(int i) { return R(600 + i * 370, 536, 350, 72); }

    // Under the question: its one button, in the footer's place (the menu's own chips stay out).
    static void ConfirmFooter(Canvas &canvas, float x, float y)
    {
        K::FooterChip(canvas, x, y, Theme::Button::A, TR("prompt.choose", "Choose", "Button hint beside A: choose this. Max 10"));
    }

    static void DrawConfirm(Canvas &canvas, const View &v)
    {
        D::Dim(canvas, 0x8C);
        K::LayoutCover();
        const Rect card = R(560, 300, 800, 360);
        K::HelpCard(canvas, v.look, card);
        const int id = K::LogBox((float)card.x, (float)card.y, (float)card.w, (float)card.h, "dialog");
        const std::vector<std::string> q = K::WrapLines(TR("options.question", "Would you like to make these changes?", "Options: the game's own question when leaving. Max 46"),
                                                       (float)MX(720), K::TxQuestion(), 2);
        for (size_t i = 0; i < q.size(); i++)
            K::Text(canvas, q[i], (float)MX(600), (float)MY(350 + (s32)i * 46), (float)MX(720), (float)MY(46), K::TxQuestion(), Align::Left, id);
        for (int i = 0; i < 2; i++)
        {
            const Rect b = ConfirmRect(i);
            const bool on = i == v.confirmChoice;
            K::RowPlate(canvas, v.look, b, on, false);
            const int bid = K::LogBox((float)b.x, (float)b.y, (float)b.w, (float)b.h, "button");
            K::TextStyle s = K::TxButton(on);
            if (on) s.colour = D::DarkInk;
            K::Text(canvas, i == 0 ? TR("settings.yes", "Yes", "The game's Yes. Max 10") : TR("settings.no", "No", "The game's No. Max 10"),
                    (float)b.x + MX(40), (float)b.y, (float)b.w - MX(80), (float)b.h, s, Align::Center, bid);
        }
    }

    static void DrawFooter(Canvas &canvas, const View &v, Tab tab)
    {
        using B = Theme::Button;
        const std::string change = TR("settings.foot.change", "Change", "Footer chip. Max 10");
        const std::string category = TR("settings.foot.category", "Category", "Footer chip: L / R change the tab. Max 10");
        const std::string back = v.st.menu == Menu::Stars ? TR("settings.foot.close", "Close", "Footer chip. Max 10") : TR("settings.foot.back", "Back", "Footer chip. Max 10");
        const std::string use = TR("settings.foot.use", "Use", "Footer chip: A picks the tile or language. Max 10");
        // Options: A is the game's Confirm (it keeps the changes and leaves); the arrows change a value.
        const std::string leave = TR("prompt.confirm", "Confirm", "Button hint beside A: confirm. Max 10");
        const bool picks = tab == Tab::Quick || tab == Tab::Language;
        float x = (float)MX(M);
        const float y = (float)MY(FY);
        x += K::FooterChip(canvas, x, y, B::A, picks ? use : v.st.menu == Menu::Options ? leave : change) + MX(14);
        x += K::FooterChip(canvas, x, y, B::L, category) + MX(14);
        K::FooterChip(canvas, x, y, B::B, back);
        const std::string touch = tab == Tab::Quick ? TR("settings.touch.tile", "Tap a tile", "Touch hint, bottom right. Max 24")
                                : tab == Tab::Language ? TR("settings.touch.language", "Tap a language", "Touch hint, bottom right. Max 24")
                                                       : TR("settings.touch.row", "Tap a row, then ◀ ▶", "Touch hint, bottom right. Max 24");
        K::HintChip(canvas, (float)MX(SAFE_R), y, touch);
    }

    // --- Style D "Edge Bloom" (the design files). The help card
    // on the left (48, 152) 544 x 880, the striped dock on the right (640, 48) running off the edge,
    // the list in the dock (688..1832, 208..932: rows 1144 x 64, step 74, headings 50). E keeps the
    // layout above. Menu Motion: v.motion and the two clocks (v.openS, v.cursorS). ---

    namespace B
    {
        static constexpr s32 LX = 688, LW = 1144, LTOP = 208, LH = 724, RH = 64, STEP = 74;   // headings: 50 (ListGeometry)
        static constexpr s32 CARDX = 48, CARDY = 152, CARDW = 544, CARDH = 880, INX = 84, INW = 472;
        static constexpr s32 PILLX = 824, PILLW = 280, TRACKX = 992, STRIPY = 934;
    }

    // Edge Bloom is laid out on the whole 16:9 picture at the mockups' uniform scale (OpWide),
    // like the other full-picture screens: mockup px -> canvas px is x / 4.5 - 13.33, y / 4.5.
    static float BX(float x) { return K::WX(x); }
    static float BY(float y) { return K::WY(y); }
    static float BL(float v) { return v / Design::Scale; }
    static Rect RB(float x, float y, float w, float h)
    {
        const s32 l = (s32)std::lround(BX(x)), t = (s32)std::lround(BY(y));
        return Rect{ l, t, (s32)std::lround(BX(x + w)) - l, (s32)std::lround(BY(y + h)) - t };
    }

    static bool BloomLook(const View &v) { return v.look == K::Look::D; }
    static K::Flower KindOf(const View &v) { return v.st.menu == Menu::Stars ? K::Flower::Plumeria : K::Flower::Hibiscus; }
    static bool IsToggle(const RowDef &d)
    {
        return d.count == 2 && d.values[0] && d.values[1] && std::strcmp(d.values[0], "off") == 0 && std::strcmp(d.values[1], "on") == 0;
    }
    // Capitals with their accents ("X-MENÜ", "COMBINACIÓN"): the theme's Upper knows UTF-8 Latin-1.
    static std::string Upper(const std::string &s) { return UI::Theme::Upper(s); }
    static Tab CurrentTab(const View &v)
    {
        const std::vector<Tab> tabs = Tabs(v.st.menu);
        return tabs[v.st.tab >= 0 && v.st.tab < (int)tabs.size() ? v.st.tab : 0];
    }

    // Entrance offsets in mockup pixels (BUILD-SPEC §8 Open); all 0 once open, or for Reduced / Off.
    struct Enter { s32 dock, head, card, tabs, side, foot; };
    static Enter Entrance(const View &v)
    {
        const float s = v.openS;
        return Enter{ (s32)(1360 * K::Travel(v.motion, s, 0.05f, 0.5f, false)), (s32)(-60 * K::Travel(v.motion, s, 0.05f, 0.42f, false)),
                      (s32)(-140 * K::Travel(v.motion, s, 0.11f, 0.42f, false)), (s32)(-60 * K::Travel(v.motion, s, 0.13f, 0.42f, false)),
                      (s32)(140 * K::Travel(v.motion, s, 0.15f, 0.42f, false)), (s32)(60 * K::Travel(v.motion, s, 0.35f, 0.42f, false)) };
    }
    static s32 RowEnter(const View &v, int n, bool tile)
    {
        return (s32)(140 * K::Travel(v.motion, v.openS, 0.17f + (tile ? 0.04f : 0.03f) * n, 0.5f, true));
    }

    // The cursor's bloom: box 62 at row (-33, 1), opening f01 -> f12 while turning +12° -> -18° and
    // growing 60 -> 100 % (Full); Reduced: no spin; Off: open at once.
    static void CursorBloomAt(Canvas &canvas, const View &v, float cx, float cy, float r)
    {
        const float open = K::CursorBloom(v.motion, v.cursorS);
        const bool full = v.motion == 0;
        K::Bloom(canvas, KindOf(v), cx, cy, r * (full ? 0.6f + 0.4f * open : 1.f), open, full ? 12.f - 30.f * open : -18.f);
    }

    // Tabs (BUILD-SPEC §2): share 746..1814 (gap 8); natural width = label + 2 pad + 2 x 17.4; pad 22 -> 10,
    // then the label S 24 -> 18; the spare width shared out equally. Mockup px; `size` the label's.
    struct TabBox { float x, w; };
    static std::vector<TabBox> BloomTabBoxes(const View &v, float &size)
    {
        const std::vector<Tab> tabs = Tabs(v.st.menu);
        const int n = (int)tabs.size();
        const float avail = 1068.f - 8.f * (n - 1);
        std::vector<float> lw(n);
        float pad = 22;
        size = 24.f;
        auto measure = [&]() {
            K::TextStyle s = K::TxTab(true);
            s.size = size;
            for (int i = 0; i < n; i++) lw[i] = K::TextW(TabText(tabs[i]), s) * Design::Scale + 4.f;
        };
        auto total = [&]() {
            float t = 0;
            for (int i = 0; i < n; i++) t += lw[i] + 2 * pad + 2 * 17.4f;
            return t;
        };
        measure();
        while (total() > avail && pad > 10) pad -= 2;
        while (total() > avail && size > 18.f) { size -= 1.f; measure(); }
        const float spare = std::max(0.f, (avail - total()) / n);
        std::vector<TabBox> out;
        float x = 746;
        for (int i = 0; i < n; i++)
        {
            const float w = lw[i] + 2 * pad + 2 * 17.4f + spare;
            out.push_back(TabBox{ x, w });
            x += w + 8;
        }
        return out;
    }

    static void BloomTabs(Canvas &canvas, const View &v, s32 dy)
    {
        float size = 24.f;
        const std::vector<TabBox> boxes = BloomTabBoxes(v, size);
        const std::vector<Tab> tabs = Tabs(v.st.menu);
        // L / R: kit chips (Ø 44) at (688, 86) and (1824, 86).
        K::ButtonGlyph(canvas, BX(688 + 22), BY(86 + 22 + dy), BL(44), Theme::Button::L);
        K::ButtonGlyph(canvas, BX(1824 + 22), BY(86 + 22 + dy), BL(44), Theme::Button::R);
        auto draw = [&](int i, bool on) {
            K::BloomTab(canvas, BX(boxes[i].x), BY(80 + dy), BL(boxes[i].w), BL(58), TabText(tabs[i]), K::CategoryColor((int)tabs[i]), on, size);
        };
        for (int i = 0; i < (int)boxes.size(); i++)
            if (i != v.st.tab) draw(i, false);
        if (v.st.tab >= 0 && v.st.tab < (int)boxes.size()) draw(v.st.tab, true);
    }

    static Rect PillRect(float rowX, float y) { return RB(rowX + B::PILLX, y + 10, B::PILLW, 44); }   // row-relative x
    static Rect TrackRect(float rowX, float y) { return RB(rowX + B::TRACKX, y + 10, 112, 44); }

    static void BloomRowDraw(Canvas &canvas, const View &v, Row row, s32 y, bool on, s32 dx)
    {
        const RowDef &d = Def(row);
        const bool game = (d.flags & FlagGame) != 0;
        const Color cat = K::CategoryColor((int)CurrentTab(v));
        const float rx = (float)(B::LX + dx);
        const Rect plate = RB(rx, (float)y, B::LW, B::RH);
        K::BloomRow(canvas, plate, cat, on, game);
        const int rowId = K::LogBox((float)plate.x, (float)plate.y, (float)plate.w, (float)plate.h, "row");
        const int value = v.values[(int)row];
        const bool toggle = IsToggle(d);
        // The value side first: where it starts bounds the label and badges (mockup px).
        float valueLeft;
        if (toggle)
        {
            const Rect track = TrackRect(rx, (float)y);
            K::PetalToggle(canvas, track, value == 1 ? 1.f : 0.f, on);
            K::LogBox((float)track.x, (float)track.y, (float)track.w, (float)track.h, "toggle");
            const std::string word = ValueText(row, value);
            const K::TextStyle ws = K::TxValue(on);
            const float ww = K::TextW(word, ws);
            const float right = track.x - BL(18);
            K::Text(canvas, word, right - ww, (float)plate.y, ww, (float)plate.h, ws, Align::Right, rowId);
            valueLeft = rx + B::TRACKX - 18 - ww * Design::Scale;
        }
        else
        {
            const Rect pill = PillRect(rx, (float)y);
            K::BloomPill(canvas, pill, ValueText(row, value), CanLeft(value) || value < 0, CanRight(value, d.count) || value < 0, on);
            valueLeft = rx + B::PILLX;
            if (value >= 0 && d.count >= 2)
            {
                const float gap = d.count <= 4 ? 34.f : 28.f;
                K::PetalPips(canvas, BX(rx + 798), BY(y + 33), d.count, value, on);
                valueLeft = rx + 798 - gap * (d.count - 1) - 16;
                K::LogBox(BX(valueLeft), BY(y + 16), BL(rx + 812 - valueLeft), BL(34), "pips");
            }
        }
        // Label (S 28) at x 52, then the badges 16 px after it, 10 apart; what doesn't fit stays in the
        // help card (badges first, then the label steps down to S 24).
        const std::string label = RowLabel(row);
        const float lx = rx + 52, room = valueLeft - 24 - lx;   // mockup px
        K::TextStyle ls = K::TxLabel(on);
        float lw = K::TextW(label, ls) * Design::Scale;
        if (lw > room) { ls.size = std::max(24.f, ls.size * room / lw); lw = K::TextW(label, ls) * Design::Scale; }
        K::Text(canvas, label, BX(lx), (float)plate.y, BL(std::min(lw, room)), (float)plate.h, ls, Align::Left, rowId);
        float bx = lx + lw + 16;
        const s32 bh = (s32)std::lround(BL(30));
        const s32 by = plate.y + (plate.h - bh) / 2;
        auto badge = [&](K::Badge b, const std::string &text) {
            const float w = K::BadgeWidth(text, bh) * Design::Scale;
            if (bx + w > valueLeft - 20) return;   // no room: the help card has it
            K::DrawBadge(canvas, (s32)std::lround(BX(bx)), by, bh, b, text);
            bx += w + 10;
        };
        if (game) badge(K::Badge::Game, BadgeGame(false));
        if (d.flags & FlagNew) badge(K::Badge::New, BadgeNew());
        if (d.flags & FlagExperimental) badge(K::Badge::Experimental, BadgeExp());
        if (d.applies == Applies::NextScreen) badge(K::Badge::Next, AppliesText(Applies::NextScreen, false));
    }

    static Rect ListWindow(void) { return RB(B::LX - 40, B::LTOP - 12, 1960 - (B::LX - 40), B::LH + 16); }

    static void BloomList(Canvas &canvas, const View &v, const Enter &e)
    {
        const Geometry g = ListGeometry(v.look);
        const Tab tab = CurrentTab(v);
        const Color cat = K::CategoryColor((int)tab);
        // Section line (petal at (688, 165), the name at x 720, top 170) and the counter (right at 1832).
        K::PetalHeading(canvas, BX(688 + e.side), BY(165), BX(1500 + e.side), cat, Upper(TabText(tab)), false, Rgb(0xFF, 0xFF, 0xFF));
        const int shown = VisibleCount(v);
        const int total = RowTotal(v.items), before = RowNumber(v.items, v.st.first - 1);
        int rowsShown = 0;
        for (int i = v.st.first; i < v.st.first + shown; i++) if (!v.items[i].heading) rowsShown++;
        const std::string range = Upper(Lang::Fill(TR("settings.list.range", "{from}–{to} of {total}", "Settings list: which rows show. Max 16"),
                                                   { { "from", std::to_string(before + 1) }, { "to", std::to_string(before + rowsShown) }, { "total", std::to_string(total) } }));
        const K::TextStyle cs = K::TxCrumb(Rgb(0xFF, 0xFF, 0xFF, 0xD9));
        const float rw = K::TextW(range, cs);
        K::Text(canvas, range, BX(1832 + e.side) - rw, BY(165), rw, BL(24), cs, Align::Right);
        // The window: hard edges, 12 px of room above and 4 below for the halo and the bloom.
        canvas.SetClip(ListWindow());
        s32 y = B::LTOP;
        int n = 0;
        for (int i = v.st.first; i < v.st.first + shown; i++, n++)
        {
            const Item &it = v.items[i];
            const s32 dx = RowEnter(v, n, false);
            if (it.heading)
            {
                // Group heading: the petal at (694, y + 14), the label at (724, y + 16), a rule to 1832.
                K::PetalHeading(canvas, BX(B::LX + 6 + dx), BY(y + 13), BX(B::LX + B::LW + dx), cat, GroupText(it.group), true, D::LabelBlue);
                y += g.headH;
            }
            else
            {
                if (i != v.st.sel) BloomRowDraw(canvas, v, it.row, y, false, dx);
                y += g.rowH;
            }
        }
        // The cursor row last, so its halo sits over its neighbours (its bloom: BloomCursor).
        y = B::LTOP;
        n = 0;
        for (int i = v.st.first; i < v.st.first + shown; i++, n++)
        {
            const Item &it = v.items[i];
            if (i == v.st.sel && !it.heading) BloomRowDraw(canvas, v, it.row, y, true, RowEnter(v, n, false));
            y += it.heading ? g.headH : g.rowH;
        }
        canvas.ResetClip();
        // Scroll bar (1852, 208) 8 x 724, only when the rows don't all fit.
        if (total > rowsShown)
            K::ScrollBar(canvas, RB(1852 + e.side, B::LTOP, 8, B::LH), before, rowsShown, total);
    }

    // On the help card (its frame: BloomCardFrame): its crumb (y 196) and title (S 40, S 34 when wider than 472); returns the
    // next top (mockup px).
    static float BloomCardTop(Canvas &canvas, s32 dx, const std::string &crumb, const std::string &title)
    {
        K::LogBox(BX(B::CARDX + dx), BY(B::CARDY), BL(B::CARDW), BL(B::CARDH), "card");
        const float x = (float)(B::INX + dx);
        K::Text(canvas, crumb, BX(x), BY(196), BL(B::INW), BL(24), K::TxCrumb(D::LabelBlue), Align::Left);
        K::TextStyle ts = K::TxCardTitle(40.f);
        if (K::TextW(title, ts) * Design::Scale > B::INW) ts.size = 34.f;
        if (K::TextW(title, ts) * Design::Scale > B::INW) ts.size = std::max(28.f, 34.f * B::INW / (K::TextW(title, ts) * Design::Scale));
        const float th = 40 * 1.08f;
        K::Text(canvas, title, BX(x), BY(196 + 24 + 14), BL(B::INW), BL(th), ts, Align::Left);
        return 196 + 24 + 14 + th + 16;
    }

    // Long badges wrapping in the content box from y (mockup px); returns the y under them.
    static float CardBadges(Canvas &canvas, float x, float y, const std::vector<std::pair<K::Badge, std::string>> &badges)
    {
        if (badges.empty()) return y;
        float bx = x;
        const s32 bh = (s32)std::lround(BL(30));
        for (const auto &b : badges)
        {
            const float w = K::BadgeWidth(b.second, bh) * Design::Scale;
            if (bx + w > x + B::INW && bx > x) { bx = x; y += 40; }
            K::DrawBadge(canvas, (s32)std::lround(BX(bx)), (s32)std::lround(BY(y)), bh, b.first, b.second);
            bx += w + 10;
        }
        return y + 30;
    }

    // Body text (S 24 / 800, line 1.36) from y; returns the y under it.
    static float CardBody(Canvas &canvas, float x, float y, const std::string &text, int maxLines)
    {
        const float step = 24 * 1.36f;
        const int lines = K::TextBlock(canvas, text, BX(x), BY(y), BL(B::INW), BL(step), K::TxBody(Rgb(0xFF, 0xFF, 0xFF)), maxLines);
        return y + lines * step;
    }

    // A strip in the card: a key cell and a value (the key strip, the Quick combo strip).
    static void CardStrip(Canvas &canvas, float x, float y, float keyW, const std::string &key, const std::string &value, bool tick)
    {
        const Rect r = RB(x, y, B::INW, 52);
        canvas.FillRoundRect(r, (s32)BL(12), Rgb(0x08, 0x18, 0x46, 0x6B));
        canvas.FillRoundRect(RB(x, y, keyW, 52), (s32)BL(12), Rgb(0x08, 0x14, 0x3C, 0x8C));
        const int id = K::LogBox((float)r.x, (float)r.y, (float)r.w, (float)r.h, "strip");
        K::TextStyle ks = K::TxCrumb(D::LabelBlue);
        ks.size = 19.f; ks.spacing = 1.f;
        K::Text(canvas, key, BX(x + 18), (float)r.y, BL(keyW - 30), (float)r.h, ks, Align::Left, id);
        K::TextStyle vs = K::TxValue(false);
        vs.outline = Design::Outline::None;
        K::Text(canvas, value, BX(x + keyW + 18), (float)r.y, BL(B::INW - keyW - 18 - (tick ? 56 : 18)), (float)r.h, vs, Align::Left, id);
        if (tick)
        {
            const float cx = BX(x + B::INW - 30), cy = r.y + r.h * 0.5f, rad = BL(15);
            canvas.FillRoundRect(Rect{ (s32)(cx - rad), (s32)(cy - rad), (s32)(2 * rad), (s32)(2 * rad) }, (s32)rad, D::OkGreen);
            canvas.Line(cx - rad * 0.45f, cy, cx - rad * 0.1f, cy + rad * 0.35f, 1.2f, D::Ink);
            canvas.Line(cx - rad * 0.1f, cy + rad * 0.35f, cx + rad * 0.5f, cy - rad * 0.35f, 1.2f, D::Ink);
        }
    }

    // The bigger previews (style, font, battle size, outlines) in the card's content box from `top`.
    static float BloomPreview(Canvas &canvas, const View &v, Row row, float top, float x)
    {
        const int value = v.values[(int)row];
        const float w = B::INW;
        const K::TextStyle on = [] { K::TextStyle s = K::TxValue(false); s.size = 21.f; s.colour = Rgb(0xFF, 0xD8, 0x4A); s.outline = Design::Outline::None; return s; }();
        const K::TextStyle off = [] { K::TextStyle s = K::TxValue(false); s.size = 21.f; s.colour = Rgb(0xFF, 0xFF, 0xFF, 0xD9); s.outline = Design::Outline::None; return s; }();
        if (row == Row::UiStyle || row == Row::Font)
        {
            const int n = row == Row::UiStyle ? 3 : 2;
            const float gap = row == Row::UiStyle ? 12.f : 20.f, cw = (w - gap * (n - 1)) / n, ch = row == Row::UiStyle ? 110.f : 150.f;
            for (int i = 0; i < n; i++)
            {
                const float fx = x + i * (cw + gap);
                const Rect r = RB(fx, top, cw, ch);
                canvas.FillRoundRect(r, (s32)BL(12), Rgb(0x04, 0x0E, 0x28, 0x8C));
                if (i == value) canvas.StrokeRoundRect(r, (s32)BL(12), Rgb(0xFF, 0xC2, 0x1E), 2);
                const int id = K::LogBox((float)r.x, (float)r.y, (float)r.w, (float)r.h, "preview");
                if (row == Row::UiStyle)
                {
                    for (int k = 0; k < 3; k++)
                    {
                        const Rect line = RB(fx + 14, top + 16 + k * 28, cw - 46, 20);
                        const K::Look look = i == 2 ? K::Look::E : K::Look::D;
                        if (i == 0) canvas.FillRoundRect(line, line.h / 2, k == 1 ? D::Gold : Rgb(0x22, 0x3A, 0x6A));
                        else K::RowPlate(canvas, look, line, k == 1, false);
                    }
                }
                else
                {
                    // Each face's sample in that face: the host draws it (Nunito or the game's font).
                    Design::SampleFont(i == 0 ? 1 : 0);
                    K::TextStyle big = K::TxLabel(false);
                    big.size = 34.f;
                    K::Text(canvas, "Aa Bb 12", BX(fx + 20), BY(top + 24), BL(cw - 40), BL(44), big, Align::Left, id);
                    K::TextStyle small = K::TxValue(false);
                    small.size = 24.f; small.outline = Design::Outline::None;
                    K::Text(canvas, "Pokémon", BX(fx + 20), BY(top + 86), BL(cw - 40), BL(34), small, Align::Left, id);
                    Design::SampleFont(-1);
                }
                K::Text(canvas, ValueText(row, i), BX(fx), BY(top + ch + 8), BL(cw), BL(28), i == value ? on : off, Align::Center);
            }
            float y = top + ch + 8 + 28;
            if (row == Row::UiStyle)
            {
                y += 26;
                K::Text(canvas, ScreensHeading(), BX(x), BY(y), BL(w), BL(24), K::TxCrumb(D::LabelBlue), Align::Left);
                y = CardBody(canvas, x, y + 34, ScreensText(), 3);
            }
            return y;
        }
        if (row == Row::BattleSize || row == Row::Outlines)
        {
            const float fh = row == Row::BattleSize ? 266.f : 190.f;
            const Rect frame = RB(x, top, w, fh);
            canvas.FillRoundRect(frame, (s32)BL(12), Rgb(0x04, 0x0E, 0x28, 0x8C));
            if (row == Row::BattleSize)
            {
                static const int pct[4] = { 100, 80, 65, 60 };   // BattleScale (BattleScreen.cpp); Minimal is a layout of its own
                const int p = value >= 0 && value < 4 ? pct[value] : 80;
                const float pw = 300.f * p / 100, ph = 74.f * p / 100;
                K::RowPlate(canvas, K::Look::D, RB(x + 24, top + 22, pw, ph), false, false);
                K::RowPlate(canvas, K::Look::D, RB(x + w - 24 - pw, top + fh - 22 - ph, pw, ph), true, false);
            }
            else
            {
                const Color edge = value == 1 ? D::Navy : Rgb(0, 0, 0, 0);
                const Rect body = RB(x + w / 2 - 70, top + 25, 140, 140);
                canvas.FillRoundRect(Rect{ body.x - 2, body.y - 2, body.w + 4, body.h + 4 }, body.w / 2 + 2, edge);
                canvas.FillRoundRect(body, body.w / 2, Rgb(0xF2, 0xC2, 0x30));
            }
            return top + fh;
        }
        return top;
    }

    static void BloomHelp(Canvas &canvas, const View &v, s32 dx)
    {
        const Tab tab = CurrentTab(v);
        if (v.items.empty() || v.st.sel < 0 || v.st.sel >= (int)v.items.size() || v.items[v.st.sel].heading) return;
        const Row row = v.items[v.st.sel].row;
        const RowDef &d = Def(row);
        const std::string where = Lang::Fill(TR("settings.where", "{category} · {n} OF {total}", "Help card: where you are, capitals. Max 30"),
                                             { { "category", Upper(TabText(tab)) }, { "n", std::to_string(RowNumber(v.items, v.st.sel)) }, { "total", std::to_string(RowTotal(v.items)) } });
        float y = BloomCardTop(canvas, dx, where, RowLabel(row));
        const float x = (float)(B::INX + dx);
        std::vector<std::pair<K::Badge, std::string>> badges;
        if (d.flags & FlagNew) badges.push_back({ K::Badge::New, BadgeNew() });
        if (d.flags & FlagExperimental) badges.push_back({ K::Badge::Experimental, BadgeExp() });
        if (d.flags & FlagGame) badges.push_back({ K::Badge::Game, BadgeGame(true) });
        badges.push_back({ d.applies == Applies::Live ? K::Badge::Live : K::Badge::Next, AppliesText(d.applies, true) });
        y = CardBadges(canvas, x, y, badges) + 18;
        y = CardBody(canvas, x, y, RowHelp(row), 5) + 30;
        const int value = v.values[(int)row];
        const float floor = B::STRIPY - 24;   // the key strip's top, less a gap
        if (d.flags & FlagPreview)
            y = BloomPreview(canvas, v, row, y, x) + 24;
        else
        {
            K::Text(canvas, TR("settings.choices", "CHOICES", "Help card heading, capitals. Max 24"), BX(x), BY(y), BL(B::INW), BL(24), K::TxCrumb(D::LabelBlue), Align::Left);
            y += 36;
            const int count = std::min<int>(d.count, 7);
            float h = count > 5 ? 50.f : 54.f, gap = count > 5 ? 8.f : 10.f;
            if (y + count * (h + gap) > floor) { h = std::max(40.f, (floor - y) / count - 6.f); gap = 6.f; }
            K::TextStyle cs = K::TxValue(false);
            cs.size = std::min(23.f, h * 0.48f); cs.outline = Design::Outline::None;
            for (int i = 0; i < count; i++)
            {
                const Rect r = RB(x, y + i * (h + gap), B::INW, h);
                const bool cur = i == value;
                canvas.FillRoundRect(r, (s32)BL(12), cur ? Rgb(0xFF, 0xC2, 0x1E, 0x2E) : Rgb(0x08, 0x18, 0x46, 0x6B));
                canvas.StrokeRoundRect(r, (s32)BL(12), cur ? Rgb(0xFF, 0xD2, 0x3F, 0xB3) : Rgb(0xFF, 0xFF, 0xFF, 0x1A), 1);
                const int id = K::LogBox((float)r.x, (float)r.y, (float)r.w, (float)r.h, "choice");
                cs.colour = cur ? Rgb(0xFF, 0xD8, 0x4A) : Rgb(0xFF, 0xFF, 0xFF, 0xD1);
                K::Text(canvas, ValueText(row, i), BX(x + 18), (float)r.y, BL(B::INW - 18 - 56), (float)r.h, cs, Align::Left, id);
                if (cur) K::Bloom(canvas, KindOf(v), BX(x + B::INW - 28), r.y + r.h * 0.5f, BL(15), 1.f, 0);
            }
            y += count * (h + gap) + 24;
        }
        // The card's empty lower half shows the setting live: the current value large,
        // over a petal dial with one petal per choice (or the toggle).
        if (floor - y >= 170 && value >= 0 && value < d.count && !(d.flags & FlagPreview))
        {
            const float ph = std::min(floor - y, 250.f);
            const Rect panel = RB(x, y, B::INW, ph);
            canvas.FillRoundRect(panel, (s32)BL(16), Rgb(0x08, 0x18, 0x46, 0x6B));
            canvas.StrokeRoundRect(panel, (s32)BL(16), Rgb(0xFF, 0xFF, 0xFF, 0x1A), 1);
            const int id = K::LogBox((float)panel.x, (float)panel.y, (float)panel.w, (float)panel.h, "now");
            K::Text(canvas, TR("settings.now", "NOW", "Help card: the setting's current value, capitals. Max 16"), BX(x + 20), BY(y + 16), BL(B::INW - 40), BL(24),
                    K::TxCrumb(D::LabelBlue), Align::Left, id);
            K::TextStyle big = K::TxCardTitle(40.f);
            big.colour = Rgb(0xFF, 0xD8, 0x4A);
            K::Text(canvas, ValueText(row, value), BX(x + 20), BY(y + 46), BL(B::INW - 40), BL(48), big, Align::Center, id);
            const float dialY = y + 46 + 48 + (ph - 46 - 48) * 0.5f;
            if (IsToggle(d))
                K::PetalToggle(canvas, RB(x + B::INW / 2 - 84, dialY - 30, 168, 60), value == 1 ? 1.f : 0.f, false);
            else
            {
                const float cx = BX(x + B::INW / 2), cy = BY(dialY), rad = BL(std::min(46.f, (ph - 46 - 48) * 0.45f));
                for (int i = 0; i < d.count && i < 7; i++)
                {
                    const float a = -90.f + 360.f * i / std::min<int>(d.count, 7);
                    const float rr = a * 3.14159265f / 180.f;
                    K::Petal(canvas, cx + std::cos(rr) * rad * 0.55f, cy + std::sin(rr) * rad * 0.55f, rad * (i == value ? 1.0f : 0.8f), a + 90.f,
                             i == value ? Rgb(0xFF, 0x4F, 0x86) : Rgb(0xFF, 0xFF, 0xFF, 0x59), i == value);
                }
            }
        }
        // Key strip (y 934): the default (ticked when it's the current value), or where the game keeps its own.
        if (d.flags & FlagGame)
            CardStrip(canvas, x, B::STRIPY, 170, TR("settings.kept_in", "KEPT IN", "Help card strip label, capitals. Max 10"),
                      TR("settings.kept_in.game", "Your game file", "Help card strip: where the game's own options are saved. Max 24"), false);
        else
        {
            const int def = Get(Settings(), row);
            if (def >= 0 && def < d.count)
                CardStrip(canvas, x, B::STRIPY, 170, TR("settings.default", "DEFAULT", "Help card strip label, capitals. Max 10"), ValueText(row, def), def == value);
        }
    }

    static void BloomLanguage(Canvas &canvas, const View &v, const Enter &e)
    {
        const Color cat = K::CategoryColor((int)Tab::Language);
        K::PetalHeading(canvas, BX(688 + e.side), BY(165), BX(1832 + e.side), cat, Upper(TabText(Tab::Language)), false, Rgb(0xFF, 0xFF, 0xFF));
        for (int pass = 0; pass < 2; pass++)
            for (int i = 0; i < LanguageCount; i++)
            {
                const bool on = i == v.st.sel;
                if (on != (pass == 1)) continue;
                const s32 y = B::LTOP + i * B::STEP, dx = RowEnter(v, i, false);
                const Rect plate = RB(B::LX + dx, y, B::LW, B::RH);
                K::BloomRow(canvas, plate, cat, on, false);
                const int id = K::LogBox((float)plate.x, (float)plate.y, (float)plate.w, (float)plate.h, "row");
                LanguageRowText(canvas, i, on, BX(B::LX + dx + 52), (float)plate.y, BL(B::LW - 52 - 110), (float)plate.h, id);
                LanguageRadio(canvas, BX(B::LX + dx + B::LW - 60), plate.y + plate.h * 0.5f, BL(20), i == v.language);
            }
        float y = BloomCardTop(canvas, e.card, TR("settings.language.head", "LANGUAGE", "Help card heading, capitals. Max 24"), LanguageRowName(v.st.sel));
        const float x = (float)(B::INX + e.card);
        y = CardBadges(canvas, x, y, { { K::Badge::Live, AppliesText(Applies::Live, true) } }) + 18;
        y = CardBody(canvas, x, y, TR("settings.language.help", "The language of Stars Deluxe’s own menus. The game’s text keeps the game’s language.", "Help card. Max 120"), 5) + 30;
        const float floor = (float)(B::CARDY + B::CARDH - 40), n = (float)(LanguageCount - 1);
        if (floor - y - 36 < n * 50) return;
        K::Text(canvas, TitlesHeading(), BX(x), BY(y), BL(B::INW), BL(24), K::TxCrumb(D::LabelBlue), Align::Left);
        y += 36;
        const float step = std::min(62.f, (floor - y) / n);
        for (int i = 1; i < LanguageCount; i++)
            CardStrip(canvas, x, y + (i - 1) * step, 224, LanguageName(i), TitleIn(i), false);
    }

    static Rect BloomTileRect(int i, s32 dx) { return RB(688 + dx + (i % 2) * (562 + 20), 208 + (i / 2) * (226 + 20), 562, 226); }
    static Color QuickColor(int i)
    {
        static constexpr Color c[QuickCount] = { Rgb(0x11, 0xB6, 0xFF), Rgb(0x00, 0xA8, 0x60), Rgb(0xE0, 0x40, 0xA0),
                                                 Rgb(0xE8, 0x2C, 0x40), Rgb(0x1E, 0x96, 0xA0), Rgb(0x78, 0x40, 0xD2) };
        return c[i >= 0 && i < QuickCount ? i : 0];
    }

    static void BloomQuick(Canvas &canvas, const View &v, const Enter &e)
    {
        const std::string combos[QuickCount] = { v.saveCombo, v.pcCombo, v.photoCombo, "L + R + Start", "L + R", "" };
        const int sel = v.st.sel >= 0 && v.st.sel < QuickCount ? v.st.sel : 0;
        K::PetalHeading(canvas, BX(688 + e.side), BY(165), BX(1832 + e.side), QuickColor(sel), Upper(TabText(Tab::Quick)), false, Rgb(0xFF, 0xFF, 0xFF));
        for (int i = 0; i < QuickCount; i++)
        {
            if (i == sel) continue;
            K::BloomTile(canvas, BloomTileRect(i, RowEnter(v, i, true)), QuickColor(i), QuickTitle(i), QuickSub(i), combos[i], false,
                         i % 2 ? K::Flower::Plumeria : K::Flower::Hibiscus, i);
        }
        const Rect t = BloomTileRect(sel, RowEnter(v, sel, true));
        K::BloomTile(canvas, t, QuickColor(sel), QuickTitle(sel), QuickSub(sel), combos[sel], true, sel % 2 ? K::Flower::Plumeria : K::Flower::Hibiscus, sel);
        // The help card.
        float y = BloomCardTop(canvas, e.card,
                               Lang::Fill(TR("settings.quick.where", "QUICK · {n} OF {total}", "Help card: where you are, capitals. Max 30"),
                                          { { "n", std::to_string(sel + 1) }, { "total", std::to_string(QuickCount) } }),
                               QuickTitle(sel));
        const float x = (float)(B::INX + e.card);
        y = CardBody(canvas, x, y, QuickHelp(sel), 6) + 30;
        if (!combos[sel].empty())
        {
            K::Text(canvas, TR("settings.quick.anywhere", "ANYWHERE IN THE FIELD", "Help card heading, capitals. Max 30"), BX(x), BY(y), BL(B::INW), BL(24),
                    K::TxCrumb(D::LabelBlue), Align::Left);
            const std::string key = Upper(TR("settings.quick.combo", "Button combo", "Help card label. Max 16"));
            K::TextStyle ks = K::TxCrumb(D::LabelBlue);
            ks.size = 19.f; ks.spacing = 1.f;
            const float keyW = std::min(260.f, K::TextW(key, ks) * Design::Scale + 40);
            CardStrip(canvas, x, y + 36, keyW, key, combos[sel], false);
            y += 36 + 52 + 30;
        }
        // The lower card: the tile's picture, big, on a bloom (it was empty).
        const float bottom = B::CARDY + B::CARDH - 40;
        if (bottom - y >= 200)
        {
            const float cy = (y + bottom) * 0.5f, cx = x + B::INW * 0.5f, r = std::min(110.f, (bottom - y) * 0.36f);
            K::Bloom(canvas, KindOf(v), BX(cx), BY(cy), BL(r * 1.35f), 1.f, sel % 2 ? -10.f : 14.f);
            K::Disc(canvas, BX(cx), BY(cy), BL(r * 0.62f) + 1.4f, BL(r * 0.62f) + 1.4f, D::Navy);
            K::Disc(canvas, BX(cx), BY(cy), BL(r * 0.62f), BL(r * 0.62f), Rgb(0xF4, 0xF8, 0xFF));
            K::QuickIcon(canvas, sel, BX(cx), BY(cy), BL(r * 0.36f), QuickColor(sel));
        }
    }

    // What moves for 0.4 s after every step of the cursor: the bloom at its row, the ring round its tile. Drawn after all
    // the rest of the page, which it doesn't touch: the picture up to here is then the same from frame to frame, and the
    // desktop app keeps it (stars_overlay.cpp, Under) instead of painting the whole page again for each of them.
    static void BloomCursor(Canvas &canvas, const View &v)
    {
        const Tab tab = CurrentTab(v);
        if (tab == Tab::Quick)
        {
            // The cursor ring: a bloom round the medallion (bloom_tile_148), drawn under it in the mockup;
            // here a ring of petals that leaves the medallion clear.
            const int sel = v.st.sel >= 0 && v.st.sel < QuickCount ? v.st.sel : 0;
            const Rect t = BloomTileRect(sel, RowEnter(v, sel, true));
            const float mx = t.x + BL(76), my = t.y + BL(113);
            const float open = K::CursorBloom(v.motion, v.cursorS);
            for (int i = 0; i < 10; i++)
            {
                const float a = (i * 36.f + (v.motion == 0 ? 30.f * (1 - open) : 0.f)) * 3.14159265f / 180.f;
                K::Petal(canvas, mx + std::cos(a) * BL(56), my + std::sin(a) * BL(56), BL(26) * (0.6f + 0.4f * open), i * 36.f + 90.f, Rgb(0xFF, 0x7E, 0xA8), true);
            }
            K::QuickIcon(canvas, sel, mx, my, BL(46) * 0.56f, QuickColor(sel));
            return;
        }
        if (tab == Tab::Language)
        {
            if (v.st.sel < 0 || v.st.sel >= LanguageCount) return;
            const Rect plate = RB(B::LX + RowEnter(v, v.st.sel, false), B::LTOP + v.st.sel * B::STEP, B::LW, B::RH);
            CursorBloomAt(canvas, v, (float)plate.x - BL(2), plate.y + plate.h * 0.5f, BL(31));
            return;
        }
        const Geometry g = ListGeometry(v.look);
        const int shown = VisibleCount(v);
        s32 y = B::LTOP;
        for (int i = v.st.first, n = 0; i < v.st.first + shown; i++, n++)
        {
            const Item &it = v.items[i];
            if (i == v.st.sel && !it.heading)
            {
                const Rect plate = RB((float)(B::LX + RowEnter(v, n, false)), (float)y, B::LW, B::RH);
                canvas.SetClip(ListWindow());
                CursorBloomAt(canvas, v, (float)plate.x - BL(2), plate.y + plate.h * 0.5f, BL(31));
                canvas.ResetClip();
                return;
            }
            y += it.heading ? g.headH : g.rowH;
        }
    }

    static Rect BloomConfirmRect(int i) { return RB(580 + i * 400, 330 + 400 - 112, 360, 72); }

    static void BloomConfirm(Canvas &canvas, const View &v)
    {
        D::Dim(canvas, 0x8C);
        K::LayoutCover();
        K::BloomCard(canvas, RB(540, 330, 840, 400), K::Flower::Hibiscus, K::CategoryColor((int)Tab::Gameplay));
        K::Bloom(canvas, K::Flower::Hibiscus, BX(540 + 828), BY(330 + 12), BL(58), 1.f, 14);
        const int card = K::LogBox(BX(540), BY(330), BL(840), BL(400), "dialog");
        const std::vector<std::string> q = K::WrapLines(TR("options.question", "Would you like to make these changes?", "Options: the game's own question when leaving. Max 46"),
                                                       BL(752), K::TxQuestion(), 2);
        for (size_t i = 0; i < q.size(); i++)
            K::Text(canvas, q[i], BX(584), BY(376 + i * 46), BL(752), BL(46), K::TxQuestion(), Align::Left, card);
        for (int i = 0; i < 2; i++)
        {
            const bool on = i == v.confirmChoice;
            const Rect b = BloomConfirmRect(i);
            if (on) K::BloomRow(canvas, b, K::CategoryColor((int)Tab::Gameplay), true, false);
            else K::BloomPill(canvas, b, "", false, false, false);
            const int id = K::LogBox((float)b.x, (float)b.y, (float)b.w, (float)b.h, "button");
            K::Text(canvas, i == 0 ? TR("settings.yes", "Yes", "The game's Yes. Max 10") : TR("settings.no", "No", "The game's No. Max 10"),
                    (float)b.x + BL(40), (float)b.y, (float)b.w - BL(80), (float)b.h, K::TxButton(on), Align::Center, id);
            if (on) CursorBloomAt(canvas, v, b.x + BL(6), b.y + b.h * 0.5f, BL(30));
        }
    }

    static void BloomFooter(Canvas &canvas, const View &v, Tab tab, s32 dy)
    {
        using Bt = Theme::Button;
        const std::string change = TR("settings.foot.change", "Change", "Footer chip. Max 10");
        const std::string category = TR("settings.foot.category", "Category", "Footer chip: L / R change the tab. Max 10");
        const std::string back = v.st.menu == Menu::Stars ? TR("settings.foot.close", "Close", "Footer chip. Max 10") : TR("settings.foot.back", "Back", "Footer chip. Max 10");
        const std::string use = TR("settings.foot.use", "Use", "Footer chip: A picks the tile or language. Max 10");
        // Options: A is the game's Confirm (it keeps the changes and leaves); the arrows change a value.
        const std::string leave = TR("prompt.confirm", "Confirm", "Button hint beside A: confirm. Max 10");
        const bool picks = tab == Tab::Quick || tab == Tab::Language;
        float x = BX(688);
        const float y = BY(958 + dy);
        x += K::FooterChip(canvas, x, y, Bt::A, picks ? use : v.st.menu == Menu::Options ? leave : change) + BL(14);
        x += K::FooterChip(canvas, x, y, Bt::L, category) + BL(14);
        K::FooterChip(canvas, x, y, Bt::B, back);
        const std::string touch = tab == Tab::Quick ? TR("settings.touch.tile", "Tap a tile", "Touch hint, bottom right. Max 24")
                                : tab == Tab::Language ? TR("settings.touch.language", "Tap a language", "Touch hint, bottom right. Max 24")
                                                       : TR("settings.touch.row", "Tap a row, then ◀ ▶", "Touch hint, bottom right. Max 24");
        K::HintChip(canvas, BX(1872), y, touch);
    }

    // Before the list, though they stand side by side: like the dock it stays as it is when the cursor moves, and the
    // desktop app keeps the picture of all that comes before the first change.
    static void BloomCardFrame(Canvas &canvas, const View &v, Tab tab, s32 dx)
    {
        const int sel = v.st.sel >= 0 && v.st.sel < QuickCount ? v.st.sel : 0;
        const Color bar = tab == Tab::Quick ? QuickColor(sel) : K::CategoryColor((int)tab);
        K::BloomCard(canvas, RB(B::CARDX + dx, B::CARDY, B::CARDW, B::CARDH), KindOf(v), bar, !v.confirm);
    }

    static void DrawBloom(Canvas &canvas, const View &v)
    {
        Design::Begin(canvas);   // the whole 16:9 picture
        // Backdrop: rgba(8,14,40) from .72 at the left to .42 at the right, in three flat bands.
        if (v.motion >= 2 || v.openS >= 0.05f)
        {
            const float p = v.motion == 0 ? std::min(1.f, std::max(0.f, (v.openS - 0.05f) / 0.3f)) : 1.f;
            canvas.FillRect(RB(-20, 0, 788, 1080), Rgb(0x08, 0x0E, 0x28, (u8)(0xB8 * p)));
            canvas.FillRect(RB(768, 0, 576, 1080), Rgb(0x08, 0x0E, 0x28, (u8)(0x80 * p)));
            canvas.FillRect(RB(1344, 0, 600, 1080), Rgb(0x08, 0x0E, 0x28, (u8)(0x6B * p)));
        }
        const Enter e = Entrance(v);
        const Tab tab = CurrentTab(v);
        const bool stars = v.st.menu == Menu::Stars;
        // The game's question (Options): the faint flowers behind its dim stay out, or the dialog's text and
        // buttons don't fit the 32 KB HD slot (it was an empty question box).
        K::BloomDock(canvas, RB(640 + e.dock, 48, 1340, 984), KindOf(v), !v.confirm);
        K::BloomHeader(canvas, stars, stars ? "Stars Deluxe" : TR("xmenu.name.options", "Options", "X menu button. Game's own word. Max 10 per line"),
                       Upper(stars ? TR("settings.header.stars", "Select", "Header tag: the button that opens this menu. Max 12")
                                   : TR("settings.header.options", "X menu", "Header tag: where Options opens from. Max 12")),
                       K::HeaderBloom(v.motion, v.openS), (s32)std::lround(BL(e.head)));
        BloomTabs(canvas, v, e.tabs);
        BloomCardFrame(canvas, v, tab, e.card);
        if (tab == Tab::Quick) BloomQuick(canvas, v, e);
        else if (tab == Tab::Language) BloomLanguage(canvas, v, e);
        else
        {
            BloomList(canvas, v, e);
            BloomHelp(canvas, v, e.card);
        }
        if (v.confirm)
        {
            BloomCursor(canvas, v);     // under the question's dim, as the rest
            BloomConfirm(canvas, v);
            ConfirmFooter(canvas, BX(688), BY(958));
        }
        else
        {
            BloomFooter(canvas, v, tab, e.foot);
            BloomCursor(canvas, v);
        }
    }

    static Hit BloomHitTest(const View &v, int x, int y)
    {
        Hit h;
        auto in = [&](const Rect &r) { return x >= r.x && x < r.Right() && y >= r.y && y < r.Bottom(); };
        if (v.confirm)
        {
            for (int i = 0; i < 2; i++)
                if (in(BloomConfirmRect(i))) { h.kind = Hit::Answer; h.index = i; }
            return h;
        }
        float size = 24.f;
        const std::vector<TabBox> tabs = BloomTabBoxes(v, size);
        for (int i = 0; i < (int)tabs.size(); i++)
            if (in(RB(tabs[i].x, 80, tabs[i].w, 58))) { h.kind = Hit::Tab; h.index = i; return h; }
        const Tab tab = CurrentTab(v);
        if (tab == Tab::Quick)
        {
            for (int i = 0; i < QuickCount; i++)
                if (in(BloomTileRect(i, 0))) { h.kind = Hit::Tile; h.index = i; return h; }
            return h;
        }
        if (tab == Tab::Language)
        {
            for (int i = 0; i < LanguageCount; i++)
                if (in(RB(B::LX, B::LTOP + i * B::STEP, B::LW, B::RH))) { h.kind = Hit::Language; h.index = i; return h; }
            return h;
        }
        const Geometry g = ListGeometry(v.look);
        s32 ry = B::LTOP;
        const int shown = VisibleCount(v);
        for (int i = v.st.first; i < v.st.first + shown; i++)
        {
            if (v.items[i].heading) { ry += g.headH; continue; }
            if (in(RB(B::LX, ry, B::LW, B::RH)))
            {
                // The pill's halves (or the toggle track's) change the value.
                const Rect box = IsToggle(Def(v.items[i].row)) ? TrackRect(B::LX, ry) : PillRect(B::LX, ry);
                if (in(box)) h.kind = x < box.x + box.w / 2 ? Hit::ValueLeft : Hit::ValueRight;
                else h.kind = Hit::Entry;
                h.index = i;
                return h;
            }
            ry += g.rowH;
        }
        return h;
    }

    bool Animating(const View &v)
    {
        if (v.motion >= 2) return false;
        return v.openS < 1.0f || v.cursorS < 0.45f;
    }

    void Draw(Canvas &canvas, const View &v)
    {
        if (BloomLook(v)) { DrawBloom(canvas, v); return; }
        // The field stays behind, darkened (mockup .fieldshade). Options opens over the game's own
        // Options screen, whose help text read through half a shade: near-opaque there.
        D::Dim(canvas, v.st.menu == Menu::Options ? 0xF0 : 0x80);
        const std::vector<Tab> tabs = Tabs(v.st.menu);
        const Tab tab = tabs[v.st.tab >= 0 && v.st.tab < (int)tabs.size() ? v.st.tab : 0];
        if (v.st.menu == Menu::Stars)
            K::Header(canvas, v.look, "Stars Deluxe", TR("settings.header.stars", "Select", "Header tag: the button that opens this menu. Max 12"));
        else
            K::Header(canvas, v.look, TR("xmenu.name.options", "Options", "X menu button. Game's own word. Max 10 per line"),
                      TR("settings.header.options", "X menu", "Header tag: where Options opens from. Max 12"));
        DrawTabs(canvas, v);
        if (tab == Tab::Quick) DrawQuick(canvas, v);
        else if (tab == Tab::Language) DrawLanguage(canvas, v);
        else
        {
            DrawList(canvas, v);
            DrawHelp(canvas, v);
        }
        if (v.confirm)
        {
            DrawConfirm(canvas, v);
            ConfirmFooter(canvas, (float)MX(M), (float)MY(FY));
        }
        else
            DrawFooter(canvas, v, tab);
    }

    Hit HitTest(const View &v, int x, int y)
    {
        if (BloomLook(v)) return BloomHitTest(v, x, y);
        Hit h;
        auto in = [&](const Rect &r) { return x >= r.x && x < r.Right() && y >= r.y && y < r.Bottom(); };
        if (v.confirm)
        {
            for (int i = 0; i < 2; i++)
                if (in(ConfirmRect(i))) { h.kind = Hit::Answer; h.index = i; }
            return h;
        }
        // Tabs.
        const std::vector<Tab> tabs = Tabs(v.st.menu);
        s32 tx = MX(M) + (s32)std::lround(K::ButtonW(Theme::Button::L, (float)MY(40))) + MX(12);
        for (int i = 0; i < (int)tabs.size(); i++)
        {
            const s32 w = K::TabWidth(v.look, TabText(tabs[i]));
            if (in(Rect{ tx, MY(TABY), w, MY(64) })) { h.kind = Hit::Tab; h.index = i; return h; }
            tx += w + MX(v.look == K::Look::E ? 14 : 16);
        }
        const Tab tab = tabs[v.st.tab >= 0 && v.st.tab < (int)tabs.size() ? v.st.tab : 0];
        if (tab == Tab::Quick)
        {
            for (int i = 0; i < QuickCount; i++)
                if (in(TileRect(i))) { h.kind = Hit::Tile; h.index = i; return h; }
            return h;
        }
        if (tab == Tab::Language)
        {
            for (int i = 0; i < LanguageCount; i++)
                if (in(R(LX, LTOP + i * (RH + RG), LW, RH))) { h.kind = Hit::Language; h.index = i; return h; }
            return h;
        }
        const Geometry g = ListGeometry(v.look);
        s32 ry = LTOP;
        const int shown = VisibleCount(v);
        for (int i = v.st.first; i < v.st.first + shown; i++)
        {
            if (v.items[i].heading) { ry += g.headH; continue; }
            if (in(R(LX, ry, LW, RH)))
            {
                // The value box's halves change the value (the mockup's "tap ◀ ▶").
                const Rect box = R(LX + LW - VW - (v.look == K::Look::E ? 34 : 48), ry + (RH - 48) / 2, VW, 48);
                if (in(box)) h.kind = x < box.x + box.w / 2 ? Hit::ValueLeft : Hit::ValueRight;
                else h.kind = Hit::Entry;
                h.index = i;
                return h;
            }
            ry += g.rowH;
        }
        return h;
    }
}
}
