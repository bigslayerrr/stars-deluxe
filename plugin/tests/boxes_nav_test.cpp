// The PC's cursor in the HD boxes: a direction or a tap puts the game's own cursor beside its target and presses the last step
// (Screens/Boxes.cpp NavInput and TapInput, the shipped lines through cut.py). Here the game sometimes doesn't take that press.
#include <cstdio>
#include <string>
#include <vector>

#include "BoxData.hpp"
#include "MenuInputPolicy.hpp"

using namespace OneScreen;
typedef int32_t s32;

static int s_fail = 0, s_checks = 0;
#define CHECK(c) do { s_checks++; if (!(c)) { s_fail++; std::printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #c); } } while (0)

namespace Key
{
    enum : u32 { A = 1, B = 2, DPadRight = 1 << 4, DPadLeft = 1 << 5, DPadUp = 1 << 6, DPadDown = 1 << 7, R = 1 << 8, L = 1 << 9, X = 1 << 10, Y = 1 << 11,
                 CPadRight = 1u << 28, CPadLeft = 1u << 29, CPadUp = 1u << 30, CPadDown = 1u << 31 };
}

// The game: its own cursor (in memory), and the copy it draws, which follows a step it takes.
static constexpr u32 RealAt = 0x1000;
static u32 s_real = 0, s_keys = 0;
static int s_takes = 1, s_down = 0;         // it takes a press held this many frames
struct Process
{
    static bool Read32(u32 at, u32 &v) { if (at != RealAt) return false; v = s_real; return true; }
    static bool Write32(u32 at, u32 v) { if (at != RealAt) return false; s_real = v; return true; }
};
namespace Utils { template <class... T> static std::string Format(const char *f, T...) { return f; } }

struct BoxesHit { enum Kind : u8 { None, Cell, Name, PrevBox, NextBox, BoxList, Key, PickTile, Entry, More, Less } kind = None; int index = 0; };
enum class BoxesCommand : u8 { None, Details, Menu, Pick };
static const u32 BoxesKeyA = Key::A, BoxesKeyX = Key::X, BoxesKeyR = Key::R, BoxesKeyL = Key::L, BoxesKeyB = Key::B, CaptureKeys = Key::A | Key::L | Key::R | Key::X | Key::Y;
static struct View { bool picker = false; int jumpTo = -1; std::string busy; } s_view;
static struct { u32 realCursor = RealAt, cursor = 0; BoxMode mode = BoxMode::Idle; } s_game;
static u32 s_navMask = 0, s_navRepeatDir = 0, s_navRepeatAt = 0, s_navTarget = ~0u, s_navAt = 0, s_navPressFrames = 0, s_navHeldPrev = 0, s_navQueued = 0,
           s_navFrom = 0, s_navColumn = 0, s_navBack = 35, s_frames = 0;
static bool s_navNative = false, s_jumpKeys = false, s_slide = false, s_styled = false;
static int s_turns = 0;
static bool Styled(const View &) { return s_styled; }
static bool ActionRunning(void) { return false; }
static void ButtonsActionSet(u32 keys) { s_keys = keys; }
static void InputCaptureBegin(u32, bool, bool) {}
static s32 s_stickX = 0, s_stickY = 0;
static void CaptureRealStick(s32 &x, s32 &y) { x = s_stickX; y = s_stickY; }
static int s_opened = 0;
static bool s_details = false;
static void OpenPicker(std::vector<std::string> &) { s_opened++; }
static BoxesCommand BoxesCommandFor(u32 key, BoxMode, u32, bool) { return key == Key::A ? BoxesCommand::Pick : key == Key::X ? BoxesCommand::Menu : BoxesCommand::None; }
static std::vector<BoxesCommand> s_ran;
static void Run(BoxesCommand command, u32, std::vector<std::string> &) { s_turns++; s_ran.push_back(command); if (command == BoxesCommand::Details) s_details = !s_details; }
static std::string Where(u32) { return ""; }
#include "build/boxes_nav_input.inc"

// HandleInput's other keys.
static u32 s_lrKey = 0;
static bool s_lrSpoiled = false;
static void Keys(u32 pressed, u32 cursor)
{
    const u32 held = pressed, sceneManager = 0;
    const bool occupied = true;
    std::vector<std::string> log;
#include "build/boxes_keys.inc"

// One frame. True: the other keys (A, X, Y, L, R) would act in it, as HandleInput has them after the directions.
static bool Frame(u32 held = 0, int tap = -1)
{
    std::vector<std::string> log;
    s_frames++;
    if (s_navPressFrames > 0 && --s_navPressFrames == 0) ButtonsActionSet(0);
    BoxesHit hit;
    if (tap >= 0) { hit.kind = BoxesHit::Cell; hit.index = tap; }
    u32 pressed = 0;
    const bool free = !TapInput(hit, pressed, 0, log) && !NavInput(held, 0, log);
    NavCapture();
    s_down = s_keys != 0 ? s_down + 1 : 0;
    if (s_down == s_takes)
    {
        u32 &c = s_real;
        if (s_keys & Key::DPadRight) c++;
        else if (s_keys & Key::DPadLeft) c--;
        else if (s_keys & Key::DPadDown) c = c == 29 ? BoxCursorBoxList : c + BoxColumns;
        else if (s_keys & Key::DPadUp) c = c < BoxColumns ? BoxCursorName : c - BoxColumns;
        s_game.cursor = c;
    }
    return free;
}
static void Start(u32 at)
{
    s_real = s_game.cursor = at;
    s_keys = 0; s_down = 0;
    s_navMask = 0; s_navTarget = ~0u; s_navPressFrames = 0; s_navQueued = 0; s_navHeldPrev = 0; s_navRepeatDir = 0;
    s_takes = 1;
    for (int i = 0; i < 3; i++) Frame();
}

int main()
{
    for (int styled = 0; styled < 2; styled++)
    {
        s_styled = styled != 0;
        for (u32 at = 0; at < BoxSlots + BoxPartySlots; at++)
            for (u32 key : { (u32)Key::DPadUp, (u32)Key::DPadDown, (u32)Key::DPadLeft, (u32)Key::DPadRight, 0u })
            {
                const int tap = key == 0 ? (int)((at + 13) % 36) : -1;
                // Taken: it goes there, and the keys are the player's again.
                Start(at);
                Frame(key, tap);
                for (int i = 0; i < 4; i++) Frame();
                const u32 to = s_game.cursor;
                CHECK(s_real == s_game.cursor && to != at && Frame());
                // Not taken: it stays where it is shown, and soon enough every key works again: A, the same direction, the same tap.
                Start(at);
                s_takes = 99;
                Frame(key, tap);
                for (int i = 0; i < 25; i++) Frame();
                CHECK(s_game.cursor == at && s_real == at && Frame());
                s_takes = 1;
                Frame(key, tap);
                for (int i = 0; i < 4; i++) Frame();
                CHECK(s_game.cursor == to && s_real == to && Frame());
                // Taken late, and drawn after we gave up: the game's cursor is where the game put it, and stays there.
                Start(at);
                s_takes = 99;
                Frame(key, tap);
                for (int i = 0; i < 6; i++) Frame();
                s_real = to;
                for (int i = 0; i < 25; i++) Frame();
                CHECK(s_real == to);
                s_game.cursor = to;
                for (int i = 0; i < 3; i++) Frame();
                CHECK(s_real == to && Frame());
            }
        // The boxes stop waiting on the player in the middle of a move (a message, the menu) and come back.
        Start(0);
        s_takes = 99;
        Frame(Key::DPadLeft);
        for (int i = 0; i < 4; i++) Frame();
        s_navTarget = ~0u;          // BoxesUpdate, not owning
        s_navMask = 0;
        for (int i = 0; i < 4; i++) Frame();
        CHECK(s_real == 0 && Frame());
    }
    // Details: X and A start nothing in the boxes behind the page (the game's menu with "Release" opened there unseen), Y goes back.
    s_game.mode = BoxMode::Idle;
    for (bool details : { false, true })
        for (u32 at : { 3u, (u32)BoxSlots + 1u, (u32)BoxCursorName, (u32)BoxCursorBoxList })
            for (u32 key : { (u32)Key::A, (u32)Key::X })
            {
                s_details = details; s_ran.clear(); s_opened = 0; s_keys = 0; s_navPressFrames = 0;
                Keys(key, at);
                const bool did = s_opened > 0 || s_keys != 0 || !s_ran.empty();
                CHECK(did == !details);
            }
    s_details = true; s_ran.clear();
    Keys(Key::Y, 3);
    CHECK(!s_details && s_ran.size() == 1);
    s_keys = 0; s_navPressFrames = 0;
    // A stick that rests beside the middle holds no direction; a real push does, until it is let go. One pushed over since the
    // page before counts only once it has been back.
    {
        NavHeldDirs(0, true);
        for (s32 v : { -47, -30, 0, 30, 47 }) { s_stickX = v; s_stickY = -v; CHECK(NavHeldDirs(0) == 0); }
        s_stickX = 150; s_stickY = 20; CHECK(NavHeldDirs(0) == BoxNavRight);
        s_stickX = 45; CHECK(NavHeldDirs(0) == BoxNavRight);
        s_stickX = 30; CHECK(NavHeldDirs(0) == 0);
        s_stickX = 0; s_stickY = 150; CHECK(NavHeldDirs(0, true) == 0 && NavHeldDirs(0) == 0);
        s_stickY = 0; CHECK(NavHeldDirs(0) == 0);
        s_stickY = 150; CHECK(NavHeldDirs(0) == BoxNavUp);
        CHECK(NavHeldDirs(Key::DPadLeft) == BoxNavLeft);
        s_stickY = 0; CHECK(NavHeldDirs(Key::DPadLeft | Key::DPadRight) == 0 && NavHeldDirs(0) == 0);
    }
    std::printf("boxes_nav_test: %d checks, %d failed\n", s_checks, s_fail);
    return s_fail != 0;
}
