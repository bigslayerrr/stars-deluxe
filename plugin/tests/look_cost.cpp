// What a screen costs the host in each look: commands and bytes of its list, the pictures it
// uses and what they take decoded, and how many lists one cursor step makes. Not a test: a counter.
//   make build/look_cost && ./build/look_cost
#include "Lang.hpp"
#include "Screens/BagStyled.hpp"
#include "Screens/BattleHud.hpp"
#include "Screens/BattleMenu.hpp"
#include "Screens/PartyStyled.hpp"
#include "Screens/PressLead.hpp"
#include "UI/Record.hpp"
#include "UI/Raster.hpp"

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <functional>
#include <sstream>
#include <string>
#include <vector>

using namespace OneScreen;
using namespace OneScreen::Screens;
namespace Record = OneScreen::UI::Record;

#define CHECK(cond) do { if (!(cond)) { std::printf("FAIL %d: %s\n", __LINE__, #cond); std::exit(1); } } while (0)

#include <map>
#include <set>
#include <cstdlib>

// What a list shows: its bytes without the pieces drawn at opacity 0.
static std::string Shown(const std::function<void(UI::Canvas &)> &draw)
{
    Record::Init();
    Record::BlockForTest().hostFlags = Record::HostDraws | Record::HostSlices;
    static std::vector<UI::u8> pixels(400 * 240 * 3, 0);
    static int owner = 0;
    const int slot = Record::Begin(&owner, UI::Rect{ 0, 0, 400, 240 }, 0);
    CHECK(slot >= 0);
    if (slot < 0) return "";
    UI::Canvas canvas(UI::Surface{ pixels.data(), 3, 400 * 3, UI::PixelFormat::BGR8, 400, 240 });
    canvas.SetRecord(slot);
    draw(canvas);
    const Record::Slot &rs = Record::BlockForTest().slot[slot];
    std::string out;
    for (UI::u32 at = 0; at + 4 <= rs.used;)
    {
        const UI::u8 *d = rs.data + at;
        const UI::u32 size = d[1] * 4u;
        if (size < 4) break;
        const bool unseen = (d[0] == Record::OpSlice && d[2] == 0) || ((d[0] == Record::OpText || d[0] == Record::OpText2) && d[15] == 0);
        if (!unseen) out.append((const char *)d, size);
        at += size;
    }
    Record::Hide(&owner);
    return out;
}

static const UiStyle s_styles[3] = { UiStyle::Current, UiStyle::AlolaEdge, UiStyle::Honeycomb };
static const char *const s_names[3] = { "Classic", "Edge", "Honeycomb" };

struct Battle
{
    BattleMenu menu;
    BattleSnapshot snap;
    unsigned frame = 0;
    UI::u32 ms = 1000;
    bool every;
    Battle(UiStyle style, GameMenu page, bool everyFrame) : every(everyFrame)
    {
        Record::BlockForTest().hostFlags = Record::HostDraws | Record::HostSlices;
        menu.SetLayout(BattleLayout::Bar);
        snap.inBattle = true;
        snap.uiStyle = style;
        snap.menu = GameMenu::Command;
        snap.activeName = "Torracat";
        snap.nowMs = ms;
        const UI::u16 moves[4] = { 10, 424, 24, 122 };
        const UI::u8 pp[4] = { 35, 15, 30, 30 }, type[4] = { 0, 9, 1, 7 }, effect[4] = { 1, 1, 2, 0 };
        snap.moveCount = BuildMoveRows(snap.moves, moves, pp, pp, type, effect, 4);
        const char *names[4] = { "Scratch", "Fire Fang", "Double Kick", "Lick" };
        for (UI::u8 i = 0; i < 4; i++) { snap.moves[i].name = names[i]; snap.moves[i].category = 1; }
        for (int i = 0; i < 90; i++) Step(0);
        snap.menu = page;
        for (int i = 0; i < 90; i++) Step(0);
    }
    void Step(UI::u32 keys)
    {
        frame++;
        ms += 33;
        if (every || frame % 2 == 0) snap.nowMs = ms;
        menu.Update(snap, keys);
    }
    std::string Look(void) { return Shown([&](UI::Canvas &c) { menu.Draw(c, snap); }); }
};

static PartyMonView Mon(int i)
{
    PartyMonView m;
    m.valid = true;
    m.name = m.species = i % 2 ? "Pikipek" : "Torracat";
    m.level = (UI::u8)(20 + i); m.maxHp = 80; m.hp = 60;
    m.types[0] = (UI::u8)(i % 18); m.types[1] = 0xFF;
    return m;
}


static double PictureMb(const std::string &name)
{
    for (const char *dir : { "battle-d", "battle-e", "common-d", "menu-d", "menu-e" })
    {
        std::ifstream in("../art/ui/" + std::string(dir) + "/" + name + ".png", std::ios::binary);
        unsigned char b[24];
        if (in.read((char *)b, 24))
            return (double)((b[16] << 24 | b[17] << 16 | b[18] << 8 | b[19]) * 4.0 * (b[20] << 24 | b[21] << 16 | b[22] << 8 | b[23])) / 1048576.0;
    }
    std::printf("no picture %s\n", name.c_str());
    return 0;
}

static std::set<std::string> s_all[3];
static void Report(int look, const char *what, const std::string &list, int steps)
{
    int ops = 0, slices = 0;
    std::set<std::string> names;
    for (size_t at = 0; at + 4 <= list.size(); ops++)
    {
        const UI::u8 *d = (const UI::u8 *)list.data() + at;
        if (d[0] == Record::OpSlice) { slices++; names.insert(std::string((const char *)d + 20, d[3])); }
        at += d[1] * 4u;
    }
    double mb = 0;
    for (const std::string &n : names) { mb += PictureMb(n); s_all[look].insert(n); }
    std::printf("| %s | %s | %d | %.1f | %d | %d | %.1f | %d |\n", what, s_names[look], ops, list.size() / 1024.0, slices, (int)names.size(), mb, steps);
}

int main(void)
{
    std::printf("| Screen | Look | Commands | List KB | Picture draws | Pictures | Decoded MB | Lists per cursor step |\n|---|---|---|---|---|---|---|---|\n");
    // Lists of one cursor step: Classic's one, else until the motion's `seconds` are over at 30 a second.
    const auto lists = [](int s, float seconds) { int n = 1; for (float t = Pressed(0.f); s != 0 && t < seconds; t += 1.f / 30.f) n++; return n; };
    for (int page = 0; page < 2; page++)
        for (int s = 0; s < 3; s++)
        {
            Battle b(s_styles[s], page ? GameMenu::Moves : GameMenu::Command, true);
            const std::string rest = b.Look();
            int n = 0;
            std::string last = rest;
            for (int i = 0; i < 20; i++) { b.Step(i == 0 ? BattleKeys::Down : 0); const std::string now = b.Look(); n += now != last || b.menu.Moving(b.snap); last = now; }
            Report(s, page ? "Battle, moves" : "Battle, FIGHT menu", rest, n);
        }
    for (int s = 0; s < 3; s++)
    {
        PartyView p; p.look = (PartyLook)s;
        for (int i = 0; i < 6; i++) p.mons.push_back(Mon(i));
        Report(s, "Party", Shown([&](UI::Canvas &c) { if (s) DrawPartyStyled(c, p, PartyClock()); else DrawParty(c, p); }), lists(s, 0.24f));
    }
    for (int s = 0; s < 3; s++)
    {
        BagView v; v.look = (PartyLook)s; v.mode = BagMode::List; v.tab = 2; v.tabs = 7;
        for (int i = 0; i < 20; i++) { BagItem it; it.id = (UI::u16)(700 + i); it.count = 3; v.items.push_back(it); v.names.push_back("Item"); }
        for (int i = 0; i < 6; i++) { BagMon m; m.name = "Torracat"; m.level = 20; m.hp = 60; m.maxHp = 80; v.party.push_back(m); }
        Report(s, "Bag", Shown([&](UI::Canvas &c) { if (s) DrawBagStyled(c, v, BagClock()); else DrawBag(c, v); }), lists(s, 0.16f));
    }
    for (int s = 1; s < 3; s++)
    {
        double mb = 0;
        for (const std::string &n : s_all[s]) mb += PictureMb(n);
        std::printf("%s, these four together: %d pictures, %.1f MB decoded\n", s_names[s], (int)s_all[s].size(), mb);
    }
}
