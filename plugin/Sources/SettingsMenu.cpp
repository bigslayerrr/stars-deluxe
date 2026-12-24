#include "SettingsMenu.hpp"

// See SettingsMenu.hpp. Pure; host-tested in tests/settings_menu_test.cpp.

namespace OneScreen
{
namespace SettingsMenu
{
    using A = Applies;
    // In Row order (Def indexes it by row).
    static const RowDef s_defs[RowCount] = {
        // Display
        { Row::UiStyle, "ui_style", "display", "ui_style", 3, { "current", "alola_edge", "honeycomb" }, { "current", "d", "e" }, FlagNew | FlagPreview, A::NextScreen, 0 },
        { Row::Font, "font", "display", "ui_font", 2, { "original", "nunito" }, { "original", "nunito" }, FlagNew | FlagPreview, A::Live, 0 },
        { Row::MenuSize, "menu_size", "display", "menu_size", 3, { "medium", "small", "minimal" }, { "medium", "small", "minimal" }, 0, A::Live, 0 },
        { Row::MenuMotion, "menu_motion", "display", "menu_motion", 3, { "full", "reduced", "off" }, { "full", "reduced", "off" }, 0, A::Live, 0 },   // off too
        { Row::Rotom, "rotom", "display", "rotom_style", 3, { "game_art", "vector", "pixel" }, { "game", "vector", "pixel" }, 0, A::Live, 0 },
        { Row::Outlines, "outlines", "display", "outlines", 2, { "off", "on" }, { "off", "on" }, FlagPreview, A::Live, 0 },
        { Row::Fps60, "fps60", "display", "fps60", 2, { "off", "on" }, { "off", "field" }, 0, A::Live, 0 },
        { Row::Glyphs, "glyphs", "controls", "glyphs", 4, { "glyphs_3ds", "glyphs_xbox", "glyphs_playstation", "glyphs_nintendo" },
          { "3ds", "xbox", "playstation", "nintendo" }, 0, A::Live, 0 },
        { Row::Shape, "screen_shape", "display", "aspect", 2, { "ratio_16_9", "fill" }, { "16:9", "21:9" }, FlagAndroid, A::Live, 0 },
        // Battle
        { Row::BattleSize, "battle_size", "battle", "battle_size", 4, { "medium", "small", "extra_small", "minimal" },
          { "medium", "small", "extra_small", "minimal" }, FlagPreview, A::Live, 0 },
        { Row::Layout, "battle_layout", "battle", "layout", 3, { "classic", "bar", "rail" }, { "classic", "bar", "rail" }, 0, A::Live, 0 },
        { Row::PartyBar, "party_bar", "battle", "party_bar", 3, { "choosing", "always", "off" }, { "menu", "always", "off" }, 0, A::Live, 0 },
        { Row::OppParty, "opponent_party", "battle", "opponent_party", 2, { "off", "on" }, { "off", "on" }, FlagNew, A::NextBattle, 0 },
        { Row::Speed, "battle_speed", "speed", "battle_messages", 3, { "normal", "fast", "instant" }, { "normal", "fast", "instant" }, 0, A::Live, 0 },
        { Row::GameEffects, "battle_effects", nullptr, nullptr, 2, { "on", "off" }, {}, FlagGame, A::OnConfirm, 1 },
        { Row::GameBattleStyle, "battle_style", nullptr, nullptr, 2, { "switch", "set" }, {}, FlagGame, A::OnConfirm, 2 },
        // Gameplay
        { Row::GameTextSpeed, "text_speed", nullptr, nullptr, 3, { "slow", "normal", "fast" }, {}, FlagGame, A::OnConfirm, 0 },
        { Row::Instant, "instant_text", "speed", "instant_text", 2, { "off", "on" }, { "off", "on" }, 0, A::Live, 0 },
        { Row::Skip, "cutscene_skip", "display", "cutscene_skip", 3, { "hold", "press", "off" }, { "hold", "press", "off" }, 0, A::Live, 0 },
        { Row::GameButtonMode, "button_mode", nullptr, nullptr, 2, { "default", "l_is_a" }, {}, FlagGame, A::OnConfirm, 3 },
        { Row::GamePartyBox, "party_box", nullptr, nullptr, 2, { "manual", "automatic" }, {}, FlagGame, A::OnConfirm, 4 },
        { Row::QuickReset, "quick_reset", "display", "quick_reset", 2, { "off", "on" }, { "off", "on" }, 0, A::Live, 0 },
        { Row::Shiny, "shiny_odds", "display", "shiny_odds", 7, { "odds_8192", "odds_4096", "odds_2048", "odds_1365", "odds_1024", "odds_512", "odds_100" },
          { "8192", "4096", "2048", "1365", "1024", "512", "100" }, 0, A::NextEncounter, 0 },
        { Row::UltraSpace, "ultra_space", "display", "ultra_space", 3, { "mixed", "ultra_sun", "ultra_moon" }, { "mixed", "sun", "moon" }, 0, A::NextWormhole, 0 },
        { Row::Extras, "wild_extras", "display", "wild_extras", 2, { "off", "on" }, { "off", "on" }, 0, A::NextEncounter, 0 },
        { Row::LookOnix, "look_onix", "display", "crystal_onix", 2, { "off", "on" }, { "off", "on" }, 0, A::NextOneMet, 0 },
        { Row::LookGengar, "look_gengar", "display", "white_gengar", 2, { "off", "on" }, { "off", "on" }, 0, A::NextOneMet, 0 },
        { Row::LookDragonite, "look_dragonite", "display", "blue_dragonite", 2, { "off", "on" }, { "off", "on" }, 0, A::NextOneMet, 0 },
        { Row::LookGarchomp, "look_garchomp", "display", "purple_garchomp", 2, { "off", "on" }, { "off", "on" }, 0, A::NextOneMet, 0 },
        { Row::LookSlowpoke, "look_slowpoke", "display", "lavender_slowpoke", 2, { "off", "on" }, { "off", "on" }, 0, A::NextOneMet, 0 },
        // Experimental
        { Row::Follower, "following", "display", "follower", 2, { "off", "on" }, { "off", "on" }, FlagExperimental, A::Live, 0 },
        { Row::Blur, "edge_blur", "display", "edge_blur", 2, { "on", "off" }, { "on", "off" }, FlagExperimental, A::Live, 0 },
        { Row::Steady, "steady_player", "display", "fps60_player", 2, { "smooth", "steady" }, { "smooth", "steady" }, FlagExperimental, A::Live, 0 },
    };

    void (*g_apply)(Row row, int value) = nullptr;
    void (*g_language)(int index) = nullptr;
    void (*g_quick)(int tile) = nullptr;

    const RowDef &Def(Row row)
    {
        const int i = (int)row;
        return s_defs[i >= 0 && i < RowCount ? i : 0];
    }

    std::vector<Tab> Tabs(Menu menu)
    {
        std::vector<Tab> t;
        if (menu == Menu::Stars) t.push_back(Tab::Quick);
        for (Tab x : { Tab::Display, Tab::Battle, Tab::Gameplay, Tab::Language, Tab::Experimental }) t.push_back(x);
        return t;
    }

    const char *TabId(Tab tab)
    {
        static const char *const ids[] = { "quick", "display", "battle", "gameplay", "language", "experimental" };
        const int i = (int)tab;
        return i >= 0 && i < (int)Tab::Count ? ids[i] : "display";
    }

    std::vector<Item> Items(Menu menu, Tab tab, bool androidShape)
    {
        std::vector<Item> out;
        auto row = [&](Row r) {
            const RowDef &d = Def(r);
            if ((d.flags & FlagGame) && menu != Menu::Options) return;
            if ((d.flags & FlagAndroid) && !androidShape) return;
            out.push_back({ false, r, nullptr });
        };
        auto head = [&](const char *g) { out.push_back({ true, Row::Count, g }); };
        switch (tab)
        {
        case Tab::Display:
            for (Row r : { Row::UiStyle, Row::Font, Row::MenuSize, Row::MenuMotion, Row::Rotom, Row::Outlines, Row::Fps60, Row::Glyphs, Row::Shape }) row(r);
            break;
        case Tab::Battle:
            for (Row r : { Row::BattleSize, Row::Layout, Row::PartyBar, Row::OppParty, Row::Speed, Row::GameEffects, Row::GameBattleStyle }) row(r);
            break;
        case Tab::Gameplay:
            for (Row r : { Row::GameTextSpeed, Row::Instant, Row::Skip, Row::GameButtonMode, Row::GamePartyBox, Row::QuickReset }) row(r);
            head("wild");
            for (Row r : { Row::Shiny, Row::UltraSpace, Row::Extras }) row(r);
            head("looks");
            for (Row r : { Row::LookOnix, Row::LookGengar, Row::LookDragonite, Row::LookGarchomp, Row::LookSlowpoke }) row(r);
            break;
        case Tab::Experimental:
            for (Row r : { Row::Follower, Row::Blur, Row::Steady }) row(r);
            break;
        default:
            break;   // Quick and Language draw their own lists
        }
        return out;
    }

    static int ShinyIndex(unsigned odds)
    {
        static const unsigned list[7] = { 8192, 4096, 2048, 1365, 1024, 512, 100 };
        for (int i = 0; i < 7; i++) if (list[i] == odds) return i;
        return -1;
    }

    int Get(const Settings &s, Row row)
    {
        switch (row)
        {
        case Row::UiStyle: return (int)s.uiStyle <= 2 ? (int)s.uiStyle : 0;
        case Row::Font: return s.gameFont ? 0 : 1;   // the list reads Original, Nunito
        case Row::MenuSize: return (int)s.menuSize;
        case Row::MenuMotion: return s.menuMotion <= 2 ? s.menuMotion : 0;   // 0 full, 1 reduced, 2 off
        case Row::Rotom: return s.rotomStyle <= 2 ? s.rotomStyle : 0;
        case Row::Outlines: return s.outlines ? 1 : 0;
        case Row::Fps60: return s.fps60 ? 1 : 0;
        case Row::Glyphs: return (int)s.glyphs;
        case Row::Shape: return s.aspect > 2.0f ? 1 : 0;
        case Row::BattleSize: return (int)s.battleSize;
        case Row::Layout: return (int)s.battleLayout;
        case Row::PartyBar: return s.partyBar == PartyBarMode::Menu ? 0 : s.partyBar == PartyBarMode::Always ? 1 : 2;
        case Row::OppParty: return s.opponentParty ? 1 : 0;
        case Row::Speed: return s.battleMessages == s.battleBars ? (int)s.battleMessages : -1;
        case Row::Instant: return s.instantText ? 1 : 0;
        case Row::Skip: return s.cutsceneSkip <= 2 ? s.cutsceneSkip : 0;
        case Row::QuickReset: return s.quickReset ? 1 : 0;
        case Row::Shiny: return ShinyIndex(s.shinyOdds);
        case Row::UltraSpace: return s.ultraSpace <= 2 ? s.ultraSpace : 0;
        case Row::Extras: return s.wildExtras ? 1 : 0;
        case Row::LookOnix: return s.crystalOnix ? 1 : 0;
        case Row::LookGengar: return s.whiteGengar ? 1 : 0;
        case Row::LookDragonite: return s.blueDragonite ? 1 : 0;
        case Row::LookGarchomp: return s.purpleGarchomp ? 1 : 0;
        case Row::LookSlowpoke: return s.lavenderSlowpoke ? 1 : 0;
        case Row::Follower: return s.follower ? 1 : 0;
        case Row::Blur: return s.edgeBlur ? 0 : 1;      // the list reads On, Off
        case Row::Steady: return s.fps60PlayerSteady ? 1 : 0;
        default: return -1;                             // the game's rows (and any row left out)
        }
    }

    bool Set(Settings &s, Row row, int v)
    {
        const RowDef &d = Def(row);
        if ((d.flags & FlagGame) || v < 0 || v >= d.count) return false;
        const bool on = v != 0;
        switch (row)
        {
        case Row::UiStyle: s.uiStyle = (UiStyle)v; break;
        case Row::Font: s.gameFont = v == 0; break;
        case Row::MenuSize: s.menuSize = (MenuSize)v; break;
        case Row::MenuMotion: s.menuMotion = (uint8_t)v; s.reducedMotion = on; break;
        case Row::Rotom: s.rotomStyle = (uint8_t)v; break;
        case Row::Outlines: s.outlines = on; break;
        case Row::Fps60: s.fps60 = on; break;
        case Row::Glyphs: s.glyphs = (GlyphFamily)v; break;
        case Row::Shape: s.aspect = on ? 21.0f / 9.0f : 16.0f / 9.0f; break;
        case Row::BattleSize: s.battleSize = (BattleSize)v; break;
        case Row::Layout: s.battleLayout = (BattleLayout)v; break;
        case Row::PartyBar: s.partyBar = v == 0 ? PartyBarMode::Menu : v == 1 ? PartyBarMode::Always : PartyBarMode::Off; break;
        case Row::OppParty: s.opponentParty = on; break;
        case Row::Speed: s.battleMessages = s.battleBars = (BattleSpeed)v; break;
        case Row::Instant: s.instantText = on; break;
        case Row::Skip: s.cutsceneSkip = (uint8_t)v; break;
        case Row::QuickReset: s.quickReset = on; break;
        case Row::Shiny: { static const unsigned list[7] = { 8192, 4096, 2048, 1365, 1024, 512, 100 }; s.shinyOdds = list[v]; break; }
        case Row::UltraSpace: s.ultraSpace = (uint8_t)v; break;
        case Row::Extras: s.wildExtras = on; break;
        case Row::LookOnix: s.crystalOnix = on; break;
        case Row::LookGengar: s.whiteGengar = on; break;
        case Row::LookDragonite: s.blueDragonite = on; break;
        case Row::LookGarchomp: s.purpleGarchomp = on; break;
        case Row::LookSlowpoke: s.lavenderSlowpoke = on; break;
        case Row::Follower: s.follower = on; break;
        case Row::Blur: s.edgeBlur = !on; break;
        case Row::Steady: s.fps60PlayerSteady = on; break;
        default: return false;
        }
        return true;
    }

    int IniWrites(Row row, int value, IniWrite out[2])
    {
        const RowDef &d = Def(row);
        if (!d.key || value < 0 || value >= d.count) return 0;
        out[0] = { d.section, d.key, d.ini[value] };
        if (row != Row::Speed) return 1;
        out[1] = { "speed", "battle_bars", d.ini[value] };
        return 2;
    }

    static const char *const s_langCodes[LanguageCount] = { "", "en", "es", "fr", "de", "it", "pt-BR" };
    static const char *const s_langNames[LanguageCount] = { "auto", "English", "Espa\u00f1ol", "Fran\u00e7ais", "Deutsch", "Italiano",
                                                            "Portugu\u00eas (Brasil)" };
    const char *LanguageCode(int i) { return i >= 0 && i < LanguageCount ? s_langCodes[i] : ""; }
    const char *LanguageName(int i) { return i >= 0 && i < LanguageCount ? s_langNames[i] : ""; }
    int LanguageIndex(const char *code)
    {
        if (!code) return 0;
        for (int i = 0; i < LanguageCount; i++)
            if (std::strcmp(code, s_langCodes[i]) == 0) return i;
        return -1;
    }

    const char *QuickId(Quick q)
    {
        static const char *const ids[QuickCount] = { "save", "pc", "photo", "reset_now", "bottom", "file" };
        const int i = (int)q;
        return i >= 0 && i < QuickCount ? ids[i] : "save";
    }

    // --- scrolling and the cursor ---

    int Fits(const std::vector<Item> &items, int first, const Geometry &g)
    {
        int y = 0, n = 0;
        for (int i = first; i < (int)items.size(); i++)
        {
            if (items[i].heading)
            {
                if (y + g.headH + g.rowH > g.area) break;   // a heading only with a row under it
                y += g.headH;
            }
            else
            {
                if (y + g.rowH > g.area) break;
                y += g.rowH;
            }
            n++;
        }
        return n;
    }

    int Scroll(const std::vector<Item> &items, int first, int sel, const Geometry &g)
    {
        const int size = (int)items.size();
        if (size == 0) return 0;
        if (sel < 0) sel = 0;
        if (sel >= size) sel = size - 1;
        if (first < 0) first = 0;
        if (first > sel) return ScrollTo(items, sel, g);
        if (sel < first + Fits(items, first, g)) return first;   // in view (first <= sel here)
        // Below the view: the least scroll that shows it, at the bottom.
        int start = first;
        while (start < sel && sel >= start + Fits(items, start, g)) start++;
        return start;
    }

    int ScrollTo(const std::vector<Item> &items, int sel, const Geometry &g)
    {
        // Above the view (or a jump): the row at the top, with its group heading right above it.
        (void)g;
        if (sel <= 0 || sel >= (int)items.size()) return 0;
        return items[sel - 1].heading ? sel - 1 : sel;
    }

    bool ScrollBy(State &st, const std::vector<Item> &items, int by, const Geometry &g)
    {
        const int size = (int)items.size(), from = st.first;
        int last = 0;       // the first entry with the list's end in view
        while (last < size && last + Fits(items, last, g) < size) last++;
        const int to = std::max(0, std::min(from + by, last));
        if (size == 0 || to == from) return false;
        st.first = to;
        const int end = to + Fits(items, to, g) - 1;
        st.sel = std::max(to, std::min(st.sel, end));
        while (st.sel < end && items[st.sel].heading) st.sel++;
        while (st.sel > to && items[st.sel].heading) st.sel--;
        return true;
    }

    int FirstRow(const std::vector<Item> &items)
    {
        for (int i = 0; i < (int)items.size(); i++)
            if (!items[i].heading) return i;
        return -1;
    }

    int NextRow(const std::vector<Item> &items, int sel, int dir)
    {
        const int size = (int)items.size();
        if (size == 0) return -1;
        int i = sel;
        for (int step = 0; step < size; step++)
        {
            i = (i + (dir > 0 ? 1 : -1) + size) % size;
            if (!items[i].heading) return i;
        }
        return sel;
    }

    void EnterTab(State &st, const std::vector<Item> &items)
    {
        const int r = FirstRow(items);
        st.sel = r < 0 ? 0 : r;
        st.first = 0;
    }

    Result Press(State &st, Key key, const std::vector<Item> &items, const int values[RowCount], const Geometry &g)
    {
        Result res;
        const std::vector<Tab> tabs = Tabs(st.menu);
        const int tabCount = (int)tabs.size();
        if (st.tab < 0 || st.tab >= tabCount) st.tab = 0;
        const Tab tab = tabs[st.tab];
        if (key == Key::B) { res.did = Did::Close; return res; }
        if (key == Key::L || key == Key::R)
        {
            const int t = StepTab(st.tab, tabCount, key == Key::R ? 1 : -1);
            if (t != st.tab) { st.tab = t; res.did = Did::TabChanged; }
            return res;   // the screen calls EnterTab with the new tab's items
        }
        if (tab == Tab::Quick || tab == Tab::Language)
        {
            // Quick: a 2-column grid of tiles; Language: a list.
            const int count = tab == Tab::Quick ? QuickCount : LanguageCount;
            int s = st.sel < 0 || st.sel >= count ? 0 : st.sel;
            const int cols = tab == Tab::Quick ? 2 : 1;
            int n = s;
            if (key == Key::Up) n = s - cols;
            else if (key == Key::Down) n = s + cols;
            else if (cols == 2 && key == Key::Left) n = s % 2 ? s - 1 : s;
            else if (cols == 2 && key == Key::Right) n = s % 2 ? s : s + 1;
            else if (key == Key::A) { res.did = Did::Picked; res.value = s; return res; }
            if (n < 0 || n >= count) n = s;
            if (n != s) { st.sel = n; res.did = Did::Moved; }
            return res;
        }
        if (items.empty()) return res;
        if (st.sel < 0 || st.sel >= (int)items.size() || items[st.sel].heading) st.sel = FirstRow(items);
        if (key == Key::Up || key == Key::Down)
        {
            const int n = NextRow(items, st.sel, key == Key::Down ? 1 : -1);
            if (n != st.sel) { st.sel = n; res.did = Did::Moved; }
            st.first = Scroll(items, st.first, st.sel, g);
            return res;
        }
        if (key == Key::Left || key == Key::Right)
        {
            const Row row = items[st.sel].row;
            const int cur = values[(int)row];
            const int next = Step(cur, Def(row).count, key == Key::Right ? 1 : -1);
            if (next != cur) { res.did = Did::Changed; res.row = row; res.value = next; }
            return res;
        }
        if (key == Key::A && st.menu == Menu::Stars)
        {
            // "A Change" in the footer: the next value, from the last one back to the first. (Options' A
            // is the game's Confirm and never comes here.)
            const Row row = items[st.sel].row;
            const int count = Def(row).count, cur = values[(int)row];
            const int next = cur < 0 || cur + 1 >= count ? 0 : cur + 1;
            if (next != cur) { res.did = Did::Changed; res.row = row; res.value = next; }
        }
        return res;
    }
}
}
