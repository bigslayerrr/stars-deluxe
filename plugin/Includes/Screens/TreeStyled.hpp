#pragma once

// The Battle Tree and Battle Royal in Alola Edge and Hau'oli Honeycomb (layout: the design files):
// the formats, the team, who takes part. A link battle's team select is the same screen. Pure code: tests/ build it.
// BattleTree.cpp reads the game's screens and keeps the keys.

#include <string>
#include <vector>

#include "Screens/TeamSelect.hpp"
#include "Screens/TreeClock.hpp"
#include "UI/Raster.hpp"
#include "Widescreen.hpp"

namespace OneScreen
{
namespace Screens
{
    // What the title says and shows.
    enum class TreeKind { Tree, Royal, Link };

    struct TreeFormatsView
    {
        std::string title;
        TreeKind kind = TreeKind::Tree;
        RegulationView v;
        std::vector<std::string> choices;       // the game's question after A
        int choice = -1;
    };
    struct TreePickView
    {
        std::string title, format;              // format: the one picked on the format screen, empty: not known
        TreeKind kind = TreeKind::Tree;
        PickView v;
        int tile = -1;                          // whose menu is up
        int need = 3;
        std::vector<int> order;                 // the tiles that go in, first to last (PickPlaces)
        u16 icon[6] = {};
        bool iconReady[6] = {}, shiny[6] = {}, egg[6] = {};
        u8 gender[6] = { 2, 2, 2, 2, 2, 2 }, type[6] = { 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF };
        std::string ask1, ask2;
        std::vector<std::string> choices;
        int choice = -1;
    };

    // The Battle Royal, by its name in the game's six Latin languages.
    bool TreeRoyal(const std::string &facility);
    // Places on the pick screen, from its count ("1/3"); `other` when that can't be read.
    int PickNeed(const std::string &picked, int other);

    // The order the Pokemon were picked in. The game only writes a word on each ("First"), in its own language: a new
    // word goes last, and what each place is called is remembered for when several come back at once.
    class PickPlaces
    {
    public:
        void Update(const PickView &v);
        const std::vector<int> &Order(void) const { return m_order; }

    private:
        std::vector<int> m_order;
        std::string m_names[6], m_words[6];
    };

    bool TreeMoving(const TreeClock &clock);

    // Each takes the whole picture.
    void DrawTreeFormats(UI::Canvas &canvas, const TreeFormatsView &view, bool honey, const TreeClock &clock = TreeClock());
    // `before`: the team that was in the middle until now, while it turns.
    void DrawTreeTeam(UI::Canvas &canvas, const TeamView &view, TreeKind kind, const std::string &title, bool honey, const TreeClock &clock = TreeClock(),
                      const TeamView *before = nullptr);
    void DrawTreePick(UI::Canvas &canvas, const TreePickView &view, bool honey, const TreeClock &clock = TreeClock());
}
}
