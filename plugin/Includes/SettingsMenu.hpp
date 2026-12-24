#pragma once

// The model behind the redesigned X menu > Options and Stars menu (Select).
// One setting model for both menus (owner-approved mockups, the design files):
// tabs (Display, Battle, Gameplay, Language, Experimental; the Stars menu adds Quick first),
// rows with their values, badges, the ini key each one saves to, and the list's scrolling.
// Pure code: no game, framework or drawing calls, so tests/settings_menu_test.cpp covers it.
// Drawing: Screens/SettingsMenuView.cpp. The game's own five rows (Text Speed ...) appear in
// Options only; their values come from the game's screen and changes go through it.

#include "Settings.hpp"
#include <cstdint>
#include <cstring>
#include <string>
#include <vector>

// The redesigned menus are built only with SD_SETTINGS_MENU=1 (plugin Makefile; default 0).
#ifndef SD_SETTINGS_MENU
#define SD_SETTINGS_MENU 0
#endif

namespace OneScreen
{
namespace SettingsMenu
{
    enum class Menu : uint8_t { Options, Stars };
    enum class Tab : uint8_t { Quick, Display, Battle, Gameplay, Language, Experimental, Count };

    enum class Row : uint8_t
    {
        UiStyle, Font, MenuSize, MenuMotion, Rotom, Outlines, Fps60, Glyphs, Shape,
        BattleSize, Layout, PartyBar, OppParty, Speed, GameEffects, GameBattleStyle,
        GameTextSpeed, Instant, Skip, GameButtonMode, GamePartyBox, QuickReset,
        Shiny, UltraSpace, Extras,
        LookOnix, LookGengar, LookDragonite, LookGarchomp, LookSlowpoke,
        Follower,
        Blur, Steady,
        Count
    };
    constexpr int RowCount = (int)Row::Count;

    // When a change takes effect (the help card's badge).
    enum class Applies : uint8_t
    {
        Live, NextScreen, NextEncounter,
        NextWormhole, NextBattle, NextOneMet, OnConfirm
    };

    enum : uint8_t
    {
        FlagGame = 1,           // the game's own option (Options only, values from the game's screen)
        FlagNew = 2,            // NEW badge
        FlagExperimental = 4,   // EXPERIMENTAL badge
        FlagAndroid = 8,        // shown only where the host follows the screen shape
        FlagPreview = 16,       // the help card shows a live preview
    };

    struct RowDef
    {
        Row row;
        const char *id;                 // TR keys: settings.row.<id>, settings.help.<id>
        const char *section, *key;      // ini; nullptr for the game's rows
        uint8_t count;                  // values
        const char *values[7];          // value words: TR settings.value.<word>; also the English text
        const char *ini[7];             // what each value writes to the ini
        uint8_t flags;
        Applies applies;
        uint8_t gameRow;                // FlagGame: the row on the game's screen (Options.hpp OptionRowAt)
    };

    // Every row, in Row order.
    const RowDef &Def(Row row);
    inline bool IsGame(Row row) { return (Def(row).flags & FlagGame) != 0; }

    // An entry of a tab's list: a row, or a group heading (TR settings.group.<id>).
    struct Item
    {
        bool heading;
        Row row;
        const char *group;
    };

    // main.cpp installs these (SD_SETTINGS_MENU): apply and save one row (the same setters as the
    // CTRPF entries and Options' own rows), the menus' language, a Quick tile (Save, PC, Photo and
    // Reset Now run once the Stars screen has closed; Bottom Screen cycles with it open; Settings
    // File reads the file again).
    extern void (*g_apply)(Row row, int value);
    extern void (*g_language)(int index);
    extern void (*g_quick)(int tile);

    // The tabs of a menu, left to right.
    std::vector<Tab> Tabs(Menu menu);
    const char *TabId(Tab tab);   // TR settings.tab.<id>
    // A tab's list. androidShape: the host follows the screen shape (the Screen Shape row shows).
    std::vector<Item> Items(Menu menu, Tab tab, bool androidShape);

    // A row's value (0 .. count-1) in the settings in use; -1 if it has no index there (Battle
    // Speed with messages and bars apart: "Custom"; shiny odds or a language not in the list).
    // The game's rows have no value here (-1): the screen supplies them.
    int Get(const Settings &s, Row row);
    // Sets a row's value in `s` (the game's rows: no-op). Returns false if out of range.
    bool Set(Settings &s, Row row, int value);
    // The ini lines a change writes: one, or two for Battle Speed (messages and bars).
    struct IniWrite { const char *section, *key, *value; };
    int IniWrites(Row row, int value, IniWrite out[2]);

    // Changing a value: ◀ ▶ move it, with no wrap (as the game's own rows). Returns the new value.
    inline int Step(int value, int count, int dir)
    {
        if (value < 0) return dir > 0 ? 0 : count - 1;   // "Custom": the first press picks an end
        const int v = value + (dir > 0 ? 1 : dir < 0 ? -1 : 0);
        return v < 0 ? 0 : v >= count ? count - 1 : v;
    }
    inline bool CanLeft(int value) { return value > 0; }
    inline bool CanRight(int value, int count) { return value >= 0 && value < count - 1; }

    // The Language tab: "" follows the game, then the language files.
    constexpr int LanguageCount = 7;
    const char *LanguageCode(int index);   // "", "en", "es", "fr", "de", "it", "pt-BR"
    const char *LanguageName(int index);   // in its own language; index 0 is TR settings.language.auto
    int LanguageIndex(const char *code);   // -1 if not in the list

    // The Stars menu's Quick tab.
    enum class Quick : uint8_t { Save, Pc, Photo, ResetNow, Bottom, File, Count };
    constexpr int QuickCount = (int)Quick::Count;
    const char *QuickId(Quick q);   // TR settings.quick.<id>, settings.quick.<id>.sub, settings.quick.<id>.help

    // --- the list's scrolling (heights in the mockup's 1920x1080 pixels; the view scales) ---
    struct Geometry
    {
        int rowH = 84;       // a row and the gap under it
        int headH = 46;      // a group heading
        int area = 682;      // the list's height (LTOP 262 to FY - 30)
    };
    // The entries that fit from `first` (a heading only with a row under it).
    int Fits(const std::vector<Item> &items, int first, const Geometry &g);
    // The first entry to draw so that entry `sel` (a row) is in view: `first` if it already is;
    // above the view, the row goes to the top with its group heading (ScrollTo); below it, the least
    // scroll that shows it (at the bottom). The highlighted row is always in view.
    int Scroll(const std::vector<Item> &items, int first, int sel, const Geometry &g);
    // The row at the top of the list, with its group heading right above it (opening a tab on a row).
    int ScrollTo(const std::vector<Item> &items, int sel, const Geometry &g);

    // The cursor: next / previous row, skipping headings, wrapping at the ends.
    int NextRow(const std::vector<Item> &items, int sel, int dir);
    int FirstRow(const std::vector<Item> &items);   // -1 if none

    // L / R between tabs: no wrap (the mockup's tabs run L to R). Returns the new tab index.
    inline int StepTab(int tab, int count, int dir)
    {
        const int t = tab + dir;
        return t < 0 ? 0 : t >= count ? count - 1 : t;
    }

    // Everything one menu needs between frames.
    struct State
    {
        Menu menu = Menu::Stars;
        int tab = 0;        // index into Tabs(menu)
        int sel = 0;        // index into the tab's Items (a row), Language: the language, Quick: the tile
        int first = 0;      // scroll: the first entry drawn
    };
    // What a button did (the screen applies it).
    enum class Did : uint8_t { Nothing, Moved, TabChanged, Changed, Picked, Close };
    struct Result
    {
        Did did = Did::Nothing;
        Row row = Row::Count;   // Changed: the row and its new value
        int value = -1;
    };
    // Up / Down / Left / Right / L / R / A / B for one menu. `values` gives each row's value
    // (Get, or the game's screen for its rows). Left / Right on a row returns Changed (nothing
    // when the value is already at that end); A on a Stars menu row the next one, round to the first; A on the
    // Language tab or a Quick tile returns
    // Picked with the index in `value`; B returns Close.
    enum class Key : uint8_t { Up, Down, Left, Right, L, R, A, B };
    Result Press(State &st, Key key, const std::vector<Item> &items, const int values[RowCount], const Geometry &g);
    // A finger's drag: `by` entries further down (up below 0). The highlight stays in view, no value
    // changes. False: the list ends there, or fits whole.
    bool ScrollBy(State &st, const std::vector<Item> &items, int by, const Geometry &g);
    // The tab's list after a tab change: the first row selected and scrolled to the top.
    void EnterTab(State &st, const std::vector<Item> &items);
}
}
