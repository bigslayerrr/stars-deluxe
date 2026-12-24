// Frames from a button press to the first drawing that looks different, in Classic, Alola
// Edge and Hau'oli Honeycomb: the battle's command menu, move list and Pokemon list on the real
// BattleMenu, the Bag's and the Party's lists on their drawings. 0: the drawing of the press's own frame.
//
// The battle's motion clock is stepped the way BattleScreen.cpp steps it (read from the source): with
// the snapshot, every second frame, or every frame.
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

static int s_fails = 0, s_checks = 0;
#define CHECK(cond) do { s_checks++; if (!(cond)) { std::printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); s_fails++; } } while (0)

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

static bool ClockEveryFrame(void)
{
    std::ifstream in("../Sources/Screens/BattleScreen.cpp", std::ios::binary);
    std::stringstream all; all << in.rdbuf();
    const std::string s = all.str();
    const size_t read = s.find("if (inBattle && s_frames % 2 == 0)"), field = s.find("Back in the field the battle is over");
    CHECK(read != std::string::npos && field != std::string::npos && read < field);
    return s.substr(read, field - read).find("s_snap.nowMs = ") != std::string::npos;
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

static int BattleFrames(UiStyle style, GameMenu page, UI::u32 key, bool every, bool odd)
{
    Battle b(style, page, every);
    if ((b.frame % 2 == 0) != odd) b.Step(0);
    const std::string before = b.Look();
    CHECK(!before.empty());
    for (int i = 0; i < 12; i++)
    {
        b.Step(i == 0 ? key : 0);
        if (b.Look() != before) return i;
    }
    return 99;
}

// How gold a button is, frame by frame after a direction: the opacity of its "_sel" picture. It may only
// grow: once it was there at once, gone in the next frame, and then faded in.
static std::string GoldAfter(UiStyle style, GameMenu page, const char *name, bool every, bool odd, bool &grows)
{
    Battle b(style, page, every);
    if ((b.frame % 2 == 0) != odd) b.Step(0);
    std::string out;
    int last = 0;
    grows = true;
    for (int i = 0; i < 8; i++)
    {
        b.Step(i == 0 ? (page == GameMenu::Moves ? BattleKeys::Right : BattleKeys::Down) : 0);
        const std::string l = b.Look();
        int gold = 0;
        for (size_t at = 0; at + 4 <= l.size();)
        {
            const UI::u8 *d = (const UI::u8 *)l.data() + at;
            if (d[0] == Record::OpSlice && std::string((const char *)d + 20, d[3]).find(name) == 0) gold = std::max(gold, (int)d[2]);
            at += d[1] * 4u;
        }
        out += " " + std::to_string(gold);
        grows = grows && gold > 0 && gold >= last;
        last = gold;
    }
    grows = grows && last == 255;
    return out;
}

static PartyMonView Mon(int i)
{
    PartyMonView m;
    m.valid = true;
    m.name = m.species = i % 2 ? "Pikipek" : "Torracat";
    m.level = (UI::u8)(20 + i); m.maxHp = 80; m.hp = 60;
    m.types[0] = (UI::u8)(i % 18); m.types[1] = 0xFF;
    return m;
}

int main(void)
{
    const bool every = ClockEveryFrame();
    std::printf("battle motion clock: every %s\n", every ? "frame" : "second frame");
    struct Row { const char *what; GameMenu page; UI::u32 key; };
    const Row rows[] = {
        { "FIGHT menu, direction", GameMenu::Command, BattleKeys::Down },
        { "FIGHT menu, A", GameMenu::Command, BattleKeys::A },
        { "move list, direction", GameMenu::Moves, BattleKeys::Down },
        { "move list, A on a move", GameMenu::Moves, BattleKeys::A },
    };
    for (const Row &r : rows)
    {
        std::printf("%-26s", r.what);
        for (int s = 0; s < 3; s++)
        {
            const int a = BattleFrames(s_styles[s], r.page, r.key, every, false), b = BattleFrames(s_styles[s], r.page, r.key, every, true);
            std::printf("  %s %d-%d", s_names[s], std::min(a, b), std::max(a, b));
            CHECK(std::max(a, b) == 0);
        }
        std::printf("\n");
    }
    for (int s = 1; s < 3; s++)
        for (int odd = 0; odd < 2; odd++)
        {
            bool grows = false;
            const std::string gold = GoldAfter(s_styles[s], GameMenu::Command, s == 1 ? "cmd_bag_244x130_sel" : "hc_hex_run_184_sel", every, odd != 0, grows);
            std::printf("%-10s FIGHT menu, the new button's gold after a direction:%s\n", s_names[s], gold.c_str());
            CHECK(grows);
        }
    // The Bag and the Party: a cursor step, drawn in the press's own frame, as before and as now.
    for (int s = 1; s < 3; s++)
    {
        const PartyLook look = s == 1 ? PartyLook::Edge : PartyLook::Honeycomb;
        PartyView p; p.look = look;
        for (int i = 0; i < 6; i++) p.mons.push_back(Mon(i));
        const std::string party = Shown([&](UI::Canvas &c) { DrawPartyStyled(c, p, PartyClock()); });
        p.cursor = 1;
        PartyClock pc; pc.from = 0; pc.cursor = 0.f;
        CHECK(Shown([&](UI::Canvas &c) { DrawPartyStyled(c, p, pc); }) != "");
        const bool partyOld = Shown([&](UI::Canvas &c) { DrawPartyStyled(c, p, pc); }) != party;
        pc.cursor = Pressed(0.f);
        CHECK(Shown([&](UI::Canvas &c) { DrawPartyStyled(c, p, pc); }) != party);

        BagView v; v.look = look; v.mode = BagMode::List; v.tab = 2; v.tabs = 7;
        for (int i = 0; i < 8; i++) { BagItem it; it.id = (UI::u16)(700 + i); it.count = 3; v.items.push_back(it); v.names.push_back("Item"); }
        v.party = {};
        BagClock bc;
        v.cursor = 1; bc.cursor = { 0.f, 0 };
        const std::string start = Shown([&](UI::Canvas &c) { DrawBagStyled(c, v, bc); });
        bc.cursor.t = Pressed(0.f);
        const std::string lead = Shown([&](UI::Canvas &c) { DrawBagStyled(c, v, bc); });
        CHECK(lead != start);
        std::printf("%-10s Party's first drawing after a direction: %s before; seen at once now\n", s_names[s], partyOld ? "a change" : "no change");
    }
    // "battlesettle": how many frames after the menu's arrival a choice goes out.
    const auto sent = [&](GameMenu page) {
        BattleMenu menu; BattleSnapshot snap;
        { Battle b(UiStyle::Current, page, true); snap = b.snap; }
        // The move list has to have been on the screen: an A in the very frame it comes up was not for a row of it.
        const int first = page == GameMenu::Moves ? 2 : 1;
        for (int i = 1; i < 200; i++)
        {
            const BattleMenuOutput out = menu.Update(snap, i == first ? BattleKeys::A : 0);
            if (out.action != nullptr || out.tap != nullptr) return i - first + 1;
        }
        return 999;
    };
    const int command = sent(GameMenu::Command), moves = sent(GameMenu::Moves);
    BattleMenu::SetSettleForTest(12, 4);
    const int command2 = sent(GameMenu::Command), moves2 = sent(GameMenu::Moves);
    BattleMenu::SetSettleForTest(0, 0);
    std::printf("a choice made at once goes out after: FIGHT menu %d frames, moves %d; with battlesettle 12 4: %d, %d\n", command, moves, command2, moves2);
    CHECK(command2 < command && moves2 < moves && sent(GameMenu::Command) == command && sent(GameMenu::Moves) == moves);
    // A frame in, the gold has clearly moved, and the motion still ends.
    CHECK(Hud::K(Pressed(0.f), 0.f, 0.14f, Hud::OutCubic) > 0.4f);
    CHECK(Pressed(0.14f) > 0.14f && Pressed(100.f) > 100.f);
    std::printf("response_test: %d checks, %d failed\n", s_checks, s_fails);
    return s_fails != 0;
}
