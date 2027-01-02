// "Choose a Pokémon" (a full party after a catch, a trade with somebody in the game): the HD list has a cursor of its own and walks
// the game's there before it presses A. The player's own A must not get to the game: it would take the Pokémon the
// game's cursor stands on. The lines are cut out of Screens/PartyScreen.cpp (cut.py).
#include <cstdint>
#include <cstdio>
#include <string>
#include <vector>

#include "Screens/PromptTaps.hpp"

typedef uint32_t u32;
using OneScreen::KeysOfA;

static int s_failures = 0, s_checks = 0;
#define CHECK(c) do { s_checks++; if (!(c)) { if (s_failures < 20) std::printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #c); s_failures++; } } while (0)

namespace Key { enum : u32 { A = 1, B = 2, DPadRight = 1 << 4, DPadLeft = 1 << 5, DPadUp = 1 << 6, DPadDown = 1 << 7, L = 1 << 9, CPad = 0xF0000000u }; }
namespace PartyKey { enum : u32 { A = 1, B = 2, Right = 1 << 4, Left = 1 << 5, Up = 1 << 6, Down = 1 << 7 }; }
namespace Utils { template <class... T> static std::string Format(const char *f, T...) { return f; } }
namespace UI { namespace Record { static bool HostTapsOnPicture(void) { return false; } } }

static u32 s_pad = 0, s_captured = 0, s_frames = 100, s_promptKey = 0;
static bool s_lIsA = false, s_takesTaps = false;
static std::string s_promptLog;
static std::vector<u32> s_sent;
static int s_game = 0, s_cursor = 0, s_count = 6;
static int Count(void) { return s_count; }
static void CursorHideTouch(u32, bool) {}
static void SetCapture(u32 keys) { s_captured = keys; }
static int TappedTarget(bool &, int) { return -1; }
static u32 PressedKeys(void) { return s_pad; }
static u32 CaptureRealHeld(void) { return 0; }
static void ButtonsPress(u32 keys, u32) { s_sent.push_back(keys); }
static bool PartyDocked(void) { return false; }
static int PartyListMove(int c, int, int, int) { return c; }
static int PartyMove(int c, int dx, int dy, int count) { const int to = c + dx + 2 * dy; return to < 0 || to >= count ? c : to; }
static std::string NameAt(int) { return ""; }
static bool ActionRunning(void) { return false; }
static int PartyGameCursor(u32) { return s_game; }
static struct { int Cursor(void) const { return s_cursor; } void SetCursor(int c, int) { s_cursor = c; } } s_menu;
#include "build/party_pick.inc"

// One frame; the game takes the keys pressed for the player. The one it chose, or -1.
static int Frame(u32 pressed = 0)
{
    std::vector<std::string> log;
    s_frames++;
    int chosen = -1;
    if (pressed & ~s_captured & KeysOfA(s_lIsA)) chosen = s_game;       // the player's own
    s_pad = pressed;
    const size_t before = s_sent.size();
    PickInput(0, log);
    if (s_sent.size() > before)
    {
        const u32 key = s_sent.back();
        if (key == Key::A) chosen = s_game;
        else s_game = PartyMove(s_game, key == Key::DPadRight ? 1 : key == Key::DPadLeft ? -1 : 0, key == Key::DPadDown ? 1 : key == Key::DPadUp ? -1 : 0, s_count);
    }
    return chosen;
}

int main()
{
    (void)ScenePick; (void)s_inPick; (void)s_pickFromDex;
    for (u32 key : { (u32)Key::A })
        for (int want : { 0, 2, 3, 5 })
            for (int gap : { 0, 1, 5, 12 })
            {
                s_game = s_cursor = 0;
                for (int i = 0; i < 40; i++) Frame();
                for (int i = 0; i < want / 2; i++) { CHECK(Frame(Key::DPadDown) == -1); for (int n = 0; n < 12; n++) CHECK(Frame() == -1); }
                if (want % 2) CHECK(Frame(Key::DPadRight) == -1);
                CHECK(s_cursor == want);
                for (int i = 0; i < gap; i++) CHECK(Frame() == -1);
                int chosen = Frame(key), times = chosen >= 0;
                for (int i = 0; i < 120; i++) { const int c = Frame(); if (c >= 0) { chosen = c; times++; } }
                CHECK(times == 1 && chosen == want);
            }
    // Every size of party, from every place to every place: it arrives, by the shortest way, and picks the right one.
    for (s_count = 1; s_count <= 6; s_count++)
        for (int from = 0; from < s_count; from++)
            for (int want = 0; want < s_count; want++)
            {
                s_game = s_cursor = from;
                for (int i = 0; i < 40; i++) Frame();
                s_cursor = want;
                s_pickSteps = 0;        // as a move of our cursor does
                s_sent.clear();
                int chosen = Frame(Key::A), times = chosen >= 0;
                for (int i = 0; i < 320; i++) { const int c = Frame(); if (c >= 0) { chosen = c; times++; } }
                CHECK(times == 1 && chosen == want);
                CHECK((int)s_sent.size() == 1 + (from % 2 != want % 2) + (from / 2 > want / 2 ? from / 2 - want / 2 : want / 2 - from / 2));
            }
    s_count = 6;
    // L is the game's.
    Frame();
    CHECK((s_captured & Key::L) == 0 && (s_captured & Key::A) != 0);
    std::printf("party_pick_test: %d checks, %d failed\n", s_checks, s_failures);
    return s_failures != 0;
}
