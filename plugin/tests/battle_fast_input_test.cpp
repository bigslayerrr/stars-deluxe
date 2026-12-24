// The battle menu's input fast-path ([battle] fast_input, Screens/BattleFastInput.hpp)
// against a fake game: the tap goes on the frame the game's menu says it is input-ready (or after
// the old still frames without the byte), one press is kept and sent once (early, repeated, across
// a gap), presses during an animation do nothing, slow games only wait longer, the command menu
// the game flashes between move animations doesn't bring the bar back, and fast_input off is the
// old behaviour. Build and run: make -C tests.

#include "Screens/BattleMenu.hpp"
#include "Screens/BattleFastInput.hpp"
#include "Settings.hpp"

#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

using namespace OneScreen;
using namespace OneScreen::Screens;
namespace F = OneScreen::Screens::FastInput;

static int s_failures = 0;
#define CHECK(cond) \
    do { if (!(cond)) { std::printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); s_failures++; } } while (0)

static const u32 A = BattleKeys::A;

static F::ReadyByte Byte(u16 off, u8 value)
{
    F::ReadyByte b;
    b.offset = off;
    b.value = value;
    b.set = true;
    return b;
}

static BattleSnapshot Snap(GameMenu menu, bool fast, bool withByte, u8 byte)
{
    BattleSnapshot s;
    s.inBattle = true;
    s.menu = menu;
    s.activeName = "Torracat";
    s.fastInput = fast;
    if (withByte)
    {
        s.readyCommand = Byte(0x1F4, 1);
        s.readyMoves = Byte(0x88, 3);
        s.readyByteValid = menu == GameMenu::Command || menu == GameMenu::Moves;
        s.readyByte = byte;
    }
    if (menu == GameMenu::Moves)
    {
        const u16 moves[4] = { 10, 424, 24, 122 };
        const u8 pp[4] = { 35, 15, 30, 30 }, type[4] = { 0, 9, 1, 7 }, effect[4] = { 1, 1, 2, 0 };
        s.moveCount = BuildMoveRows(s.moves, moves, pp, pp, type, effect, 4);
        for (u8 i = 0; i < s.moveCount; i++) s.moves[i].name = "Move";
    }
    return s;
}

// Runs one frame; records the frame number of each action.
struct Run
{
    BattleMenu menu;
    u32 frame = 0;
    std::vector<std::pair<u32, std::string>> actions;
    void Step(const BattleSnapshot &s, u32 pressed = 0)
    {
        frame++;
        const BattleMenuOutput out = menu.Update(s, pressed);
        if (out.action) actions.push_back({ frame, out.action });
    }
    void Steps(const BattleSnapshot &s, u32 n, u32 pressed = 0) { for (u32 i = 0; i < n; i++) Step(s, i == 0 ? pressed : 0); }
    int Count(const char *name) const
    {
        int n = 0;
        for (const auto &a : actions) if (a.second == name) n++;
        return n;
    }
};

static void TestParse(void)
{
    F::ReadyByte b;
    CHECK(F::ParseReadyByte("0x1F4=3", b) && b.set && b.offset == 0x1F4 && b.value == 3 && b.mask == 0xFF);
    CHECK(F::ParseReadyByte(" 0x20 & 0x0F = 2 ", b) && b.offset == 0x20 && b.mask == 0x0F && b.value == 2);
    CHECK(F::ReadyByteText(b) == "0x20&0xF=2");
    CHECK(F::ParseReadyByte("500=7", b) && b.offset == 500 && b.value == 7);
    CHECK(F::ParseReadyByte("", b) && !b.set);
    F::ReadyByte keep = Byte(4, 4);
    CHECK(!F::ParseReadyByte("0x400=1", keep) && keep.offset == 4);    // outside the object
    CHECK(!F::ParseReadyByte("0x10=0x100", keep));
    CHECK(!F::ParseReadyByte("0x10&0x0F=0x10", keep));                  // value outside the mask
    CHECK(!F::ParseReadyByte("0x10", keep) && !F::ParseReadyByte("x=1", keep));
    CHECK(Byte(1, 2).Matches(2) && !Byte(1, 2).Matches(3) && !F::ReadyByte().Matches(0));
}

// [battle] fast_input: off by default, in the default file, and the ready bytes are read.
static void TestSettings(void)
{
    std::vector<std::string> w;
    const Settings def = ParseSettings(DefaultSettingsText(), w);
    CHECK(!def.fastInput && w.empty() && DefaultSettingsText().find("fast_input = off") != std::string::npos);
    w.clear();
    const Settings on = ParseSettings("[battle]\nfast_input = on\nfast_ready_command = 0x1F4=1\nfast_ready_moves = 0x88&0x0F=3\n", w);
    CHECK(on.fastInput && w.empty() && on.fastReadyCommand == "0x1F4=1" && on.fastReadyMoves == "0x88&0x0F=3");
    CHECK(DescribeSettings(on).find("fast_input on") != std::string::npos);
    w.clear();
    ParseSettings("[battle]\nfast_input = maybe\n", w);
    CHECK(w.size() == 1);
}

static void TestArrival(void)
{
    F::Arrival a;
    const F::ReadyByte b = Byte(0, 1);
    CHECK(!a.Step(b, true, 1, 30));                 // frame 1: a match this early is the old menu's
    CHECK(a.Step(b, true, 1, 30) && a.by == F::By::Byte && a.frames == 2);
    a.Reset();
    for (u32 i = 1; i < 30; i++) CHECK(!a.Step(b, true, 0, 30));
    CHECK(a.Step(b, true, 0, 30) && a.by == F::By::Fallback);    // never slower than the still frames
    CHECK(a.Step(b, true, 0, 30));                               // latched
    a.Reset();
    for (u32 i = 1; i < 10; i++) CHECK(!a.Step(F::ReadyByte(), false, 0, 10));
    CHECK(a.Step(F::ReadyByte(), false, 0, 10) && a.by == F::By::Fallback);
}

// Discovery: a byte that settles on its final value when the menu arrives is a candidate; noise isn't.
static void TestCandidates(void)
{
    std::vector<std::vector<uint8_t>> frames(60, std::vector<uint8_t>(16, 0));
    for (u32 f = 0; f < 60; f++)
    {
        frames[f][3] = f >= 20 ? 1 : 0;          // settles at frame 20: a candidate
        frames[f][7] = (uint8_t)(f * 7);         // a counter: not one
        frames[f][9] = 5;                        // never changes: not one
        frames[f][12] = f >= 50 ? 2 : 0;         // settles too late (last quarter is 45..59): not one
    }
    const auto c = F::ReadyCandidates(frames);
    CHECK(c.size() == 1 && c[0].offset == 3 && c[0].value == 1 && c[0].from == 20);
    CHECK(F::CandidatesLine("command", c).find("0x3=1") != std::string::npos);
}

// The tap goes on the first ready frame: early press on the command menu.
static void TestEarlyPress(void)
{
    Run r;
    r.Step(Snap(GameMenu::Command, true, true, 0), A);   // A on the first frame: Fight
    r.Steps(Snap(GameMenu::Command, true, true, 0), 5);
    CHECK(r.actions.empty());
    r.Steps(Snap(GameMenu::Command, true, true, 1), 40);
    CHECK(r.actions.size() == 1 && r.actions[0].second == "battle-fight" && r.actions[0].first == 7);
    bool timed = false;
    for (const std::string &l : r.menu.TakeFastLog()) timed = timed || (l.find("command shown->press") != std::string::npos
                                                                        && l.find("press->tap 6f (byte)") != std::string::npos);
    CHECK(timed);
    // The same with fast_input off: the 30 still frames.
    Run off;
    off.Step(Snap(GameMenu::Command, false, true, 0), A);
    off.Steps(Snap(GameMenu::Command, false, true, 1), 40);
    CHECK(off.actions.size() == 1 && off.actions[0].first == BattleMenu::CommandSettleFrames);
    // Fast without a byte: the fallback, the same 30.
    Run nobyte;
    nobyte.Step(Snap(GameMenu::Command, true, false, 0), A);
    nobyte.Steps(Snap(GameMenu::Command, true, false, 0), 40);
    CHECK(nobyte.actions.size() == 1 && nobyte.actions[0].first == BattleMenu::CommandSettleFrames);
}

// A pressed again and again while the game's menu comes: one tap.
static void TestDoublePress(void)
{
    Run r;
    for (int i = 0; i < 8; i++) r.Step(Snap(GameMenu::Command, true, true, 0), A);
    for (int i = 0; i < 60; i++) r.Step(Snap(GameMenu::Command, true, true, 1), A);   // and on, after the tap
    CHECK(r.Count("battle-fight") == 1 && r.actions.size() == 1);
    // On the move list too (A on every frame until the list goes).
    Run m;
    m.Steps(Snap(GameMenu::Moves, true, true, 0), 1);
    for (int i = 0; i < 4; i++) m.Step(Snap(GameMenu::Moves, true, true, 0), A);
    for (int i = 0; i < 40; i++) m.Step(Snap(GameMenu::Moves, true, true, 3), A);
    CHECK(m.actions.size() == 1 && m.actions[0].second == "battle-move1" && m.actions[0].first == 6);
}

// A press made just before the game's menu blinks out for a few frames isn't lost.
static void TestKeptAcrossGap(void)
{
    Run r;
    r.Steps(Snap(GameMenu::Command, true, true, 0), 3);
    r.Step(Snap(GameMenu::Command, true, true, 0), BattleKeys::Down);   // cursor to Bag... (row 1)
    r.Step(Snap(GameMenu::Command, true, true, 0), A);
    BattleSnapshot gone = Snap(GameMenu::None, true, true, 0);
    r.Steps(gone, 30);                                                   // within KeepGapFrames
    CHECK(r.actions.empty());
    r.Steps(Snap(GameMenu::Command, true, true, 0), 3);
    r.Steps(Snap(GameMenu::Command, true, true, 1), 20);
    CHECK(r.actions.size() == 1 && r.actions[0].second == "battle-bag" && r.actions[0].first == 39);   // the kept choice, on the first ready frame
    // A gap longer than the keep window drops it: no surprise tap on a later menu.
    Run late;
    late.Steps(Snap(GameMenu::Command, true, true, 0), 2);
    late.Step(Snap(GameMenu::Command, true, true, 0), A);
    late.Steps(Snap(GameMenu::None, true, true, 0), 200);
    late.Steps(Snap(GameMenu::Command, true, true, 1), 40);
    CHECK(late.actions.empty());
}

// Presses during an animation (no game menu) choose nothing, then or later.
static void TestPressDuringAnimation(void)
{
    Run r;
    for (int i = 0; i < 90; i++) r.Step(Snap(GameMenu::None, true, true, 0), (i % 3) == 0 ? A : 0);
    r.Steps(Snap(GameMenu::Command, true, true, 1), 60);
    CHECK(r.actions.empty());
}

// A slow game (half speed: its menu takes twice the frames to arrive) only waits longer; the tap
// still goes on the ready frame, never before.
static void TestSlowGame(void)
{
    for (u32 arrive : { 4u, 12u, 25u })
    {
        Run r;
        r.Step(Snap(GameMenu::Command, true, true, 0), A);
        r.Steps(Snap(GameMenu::Command, true, true, 0), arrive - 1);
        CHECK(r.actions.empty());
        r.Steps(Snap(GameMenu::Command, true, true, 1), 10);
        CHECK(r.actions.size() == 1 && r.actions[0].first == arrive + 1);
    }
    // A byte that never says ready (a different game version): the still frames, once.
    Run never;
    never.Step(Snap(GameMenu::Command, true, true, 0), A);
    never.Steps(Snap(GameMenu::Command, true, true, 0), 80);
    CHECK(never.actions.size() == 1 && never.actions[0].first == BattleMenu::CommandSettleFrames);
}

// After a move went, the game flashes its command menu between animations: the bar stays hidden
// until the next input-ready command menu.
static void Flicker(bool fast, bool withByte, bool &flashed, bool &shownOnReady)
{
    Run r;
    r.Steps(Snap(GameMenu::Moves, fast, withByte, 3), 15);
    r.Step(Snap(GameMenu::Moves, fast, withByte, 3), A);
    r.Steps(Snap(GameMenu::Moves, fast, withByte, 3), 12);
    r.Steps(Snap(GameMenu::None, fast, withByte, 0), 120);              // the move plays (turnSent resets)
    flashed = false;
    for (int i = 0; i < 10; i++)                                         // a 10-frame flash, not ready
    {
        r.Step(Snap(GameMenu::Command, fast, withByte, 0));
        flashed = flashed || r.menu.Visible();
    }
    r.Steps(Snap(GameMenu::None, fast, withByte, 0), 60);
    shownOnReady = false;
    for (int i = 0; i < 40; i++)
    {
        r.Step(Snap(GameMenu::Command, fast, withByte, i >= 3 ? 1 : 0));
        if (r.menu.Visible()) { shownOnReady = true; break; }
    }
}

static void TestFlicker(void)
{
    bool flashed = false, shown = false;
    Flicker(false, false, flashed, shown);
    CHECK(flashed && shown);          // today: the bar comes back for the flash (the bug)
    Flicker(true, true, flashed, shown);
    CHECK(!flashed && shown);         // with the byte: hidden through the flash, back when ready
    Flicker(true, false, flashed, shown);
    CHECK(!flashed && shown);         // without the byte: a flash shorter than ReshowFrames stays hidden
    // The first command menu of a battle (nothing sent yet) still shows at once.
    Run first;
    first.Steps(Snap(GameMenu::Command, true, true, 0), BattleMenu::QuickShowFrames);
    CHECK(first.menu.Visible());
}

int main(void)
{
    TestParse();
    TestSettings();
    TestArrival();
    TestCandidates();
    TestEarlyPress();
    TestDoublePress();
    TestKeptAcrossGap();
    TestPressDuringAnimation();
    TestSlowGame();
    TestFlicker();
    std::printf("battle_fast_input_test: %s (%d failures)\n", s_failures ? "FAILED" : "passed", s_failures);
    return s_failures ? 1 : 0;
}
