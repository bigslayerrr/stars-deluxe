// Pokemon Refresh by keys: A feeds the bean the hand is on, wherever the hand came from, and off the tray only puts it on a
// bean. The cursor and its drag (Cursor.cpp), the block in main.cpp and the question it asks the picture first (Actions.cpp's
// ticket, RefreshPace.hpp) run as they ship (cut.py); the test plays the game: its case, a tray of six places, a Pokemon that
// eats what is dropped on it, the "Switch Pokemon" picker, icons that hide, and the picture, one look a frame.
#include <algorithm>
#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <utility>

#include "InputCapture.hpp"
#include "RefreshPace.hpp"
#include "Settings.hpp"

using namespace OneScreen;
enum Key : u32 { A = KeyBits::A, B = KeyBits::B, X = KeyBits::X, Y = KeyBits::Y, DPadLeft = KeyBits::DLeft, DPadRight = KeyBits::DRight };
static u32 s_keys = 0;
namespace Controller { static u32 GetKeysDown(void) { return s_keys; } }
namespace Utils
{
    static std::string Format(const char *f, ...)
    {
        char b[256];
        va_list v;
        va_start(v, f);
        std::vsnprintf(b, sizeof(b), f, v);
        va_end(v);
        return b;
    }
}
static std::string s_log;
static void WriteLog(const std::string &line, bool) { s_log = line; }

static bool s_tray = false, s_picker = false, s_hidden = false, s_unread = false, s_noLook = false;
static u32 s_ms = 1000;
static unsigned long long osGetTime(void) { return s_ms; }
struct Mutex { void Lock(void) {} void Unlock(void) {} bool TryLock(void) { return false; } };
static bool s_finger = false;
namespace OneScreen
{
    static const u32 BottomWidth = 320, ScreenHeight = 240;
    bool InputModalBlocks(void) { return false; }
    static u32 ButtonsGameHeld(void) { return s_keys; }
    static bool CaptureRealTouch(u32 &x, u32 &y) { x = 160; y = 120; return s_finger; }
#include "build/refresh_cursor.inc"
#include "build/refresh_ticket.inc"
}
static std::string scene;
// One look at the picture, as Actions.cpp's SampleRefresh: what stands on it is this game's.
static void Look(void)
{
    s_refresh.Scene(scene == "Kawaigari" ? 1u : scene == "ParurePokeList" ? 2u : 0u, osGetTime());
    unsigned picture = 0;
    const unsigned ticket = s_refresh.Begin(osGetTime(), picture);
    if (!ticket || s_noLook) return;
    using namespace OneScreen::PerfGate;
    unsigned bits = s_tray && !s_unread ? (unsigned)Tray : 0u;
    if (s_picker) bits |= Picker;
    if (!s_hidden) bits |= Back | Change | (s_tray ? 0u : (unsigned)Case);
    s_refresh.Finish(ticket, picture, bits, osGetTime());
}
static void Refresh(void)
{
#include "build/refresh_beans.inc"
}

static int s_checks = 0, s_failures = 0;
#define CHECK(c) do { s_checks++; if (!(c)) { std::printf("FAIL %d: %s (hand on %d, fed %d)\n", __LINE__, #c, Hand(), s_fed); s_failures++; } } while (0)

// The place under a point, 1 to 6 from the left; 0: none.
static int PlaceAt(s32 x, s32 y)
{
    static const s32 at[6] = { 77, 119, 160, 201, 243, 285 };
    for (int i = 0; i < 6; i++) if (y <= 52 && std::abs(x - at[i]) <= 20) return i + 1;
    return 0;
}
static int Hand(void) { u32 x, y; CursorGet(x, y); return PlaceAt((s32)x, (s32)y); }
static int s_fed = 0, s_feeds = 0, s_touches = 0, s_from = 0, s_opens = -1, s_openFrames = 12;
static int s_left = 0, s_picked = 0, s_switched = 0;
static bool s_was = false;
static unsigned s_frames = 0;

// One frame of the main loop, then the game's touch read.
static void Frame(u32 keys)
{
    s_keys = keys;
    CursorUpdate();
    Refresh();
    DragAdvance();
    u32 x, y;
    const bool touch = CursorGet(x, y);
    if (touch && !s_was)
    {
        s_touches++;
        s_from = s_tray ? PlaceAt((s32)x, (s32)y) : 0;
        const auto on = [&](s32 ix, s32 iy) { return std::abs((s32)x - ix) < 15 && std::abs((s32)y - iy) < 15; };
        if (s_picker)
        {
            for (int i = 0; i < 6; i++) if (on(45 + 47 * i, 140)) s_picked = i + 1;
            if (on(160, 184)) s_switched++;
            if (on(14, 222)) s_picker = false;
        }
        else if (s_hidden) s_hidden = false;             // a touch only brings the icons back
        else if (on(31, 31)) { if (s_tray) s_tray = false; else s_opens = s_openFrames; }
        else if (on(14, 222)) s_left++;
        else if (on(300, 222)) s_picker = true;
    }
    if (!touch && s_was && s_from > 0 && y > 90) { s_fed = s_from; s_feeds++; }
    s_was = touch;
    if (s_opens > 0 && --s_opens == 0) s_tray = true;
    Look();
    s_ms += s_frames++ % 3 == 2 ? 16 : 17;
}
static void Hold(u32 keys, int frames) { for (int i = 0; i < frames; i++) Frame(keys); }
static void Press(u32 key, int rest = 6) { Hold(key, 3); Hold(0, rest); }
// A, and what came of it: the place fed, 0 if none.
static int Feed(void) { s_fed = 0; Press(Key::A, 60); return s_fed; }
static void Stick(int place, u32 way) { for (int i = 0; i < 400 && Hand() != place; i++) Hold(way, 1); Hold(0, 3); }
static void Enter(void)
{
    scene = "FieldRo"; s_tray = s_picker = s_hidden = false; s_opens = -1; s_openFrames = 12; s_left = s_picked = s_switched = 0;
    Hold(0, 70);
    scene = "Kawaigari"; s_feeds = s_touches = 0;
    CursorMoveTo(160, 120);
    Hold(0, 5);
}
static void Open(void) { Press(Key::Y, 60); }

int main()
{
    (void)OneScreen::s_refreshSeen;     // part of the block, only the picture's own look sets it
    // Left / Right, as before: the hand goes from bean to bean, round the ends, and A feeds that one.
    for (int right = 0; right < 6; right++)
    {
        Enter(); Open();
        CHECK(Hand() == 1);
        for (int i = 0; i < right; i++) Press(Key::DPadRight);
        CHECK(Hand() == right + 1);
        CHECK(Feed() == right + 1 && s_feeds == 1 && s_touches == 2);
    }
    Enter(); Open(); Press(Key::DPadLeft);
    CHECK(Hand() == 6 && Feed() == 6);

    // The C-stick moves the hand: A feeds where it is, from any bean to any other.
    for (int from = 1; from <= 6; from++)
        for (int to = 1; to <= 6; to++)
        {
            Enter(); Open();
            for (int i = 1; i < from; i++) Press(Key::DPadRight);
            Stick(to, to > from ? KeyBits::CStickRight : KeyBits::CStickLeft);
            CHECK(Hand() == to && Feed() == to);
        }
    // Every spot of the tray: the nearest bean, and the drag begins on it.
    for (u32 x = 57; x <= 305; x++)
        for (u32 y : { 0u, 20u, 32u, 52u })
        {
            Enter(); Open(); CursorMoveTo(x, y);
            static const int at[6] = { 77, 119, 160, 201, 243, 285 };
            const int fed = Feed();
            CHECK(fed > 0);
            for (int i = 0; i < 6 && fed > 0; i++) CHECK(std::abs((int)x - at[fed - 1]) <= std::abs((int)x - at[i]));
        }

    // Left and Right go on from the bean the hand is on.
    Enter(); Open(); Stick(4, KeyBits::CStickRight); Press(Key::DPadRight);
    CHECK(Hand() == 5 && Feed() == 5);
    Enter(); Open(); Stick(4, KeyBits::CStickRight); Press(Key::DPadLeft);
    CHECK(Hand() == 3 && Feed() == 3);

    // Off the tray A only puts the hand on a bean: on the case after a tray opened with ZL, below the beans, on the Pokemon.
    Enter(); CursorMoveTo(31, 31); Hold(KeyBits::ZL, 4); Hold(0, 60);
    CHECK(s_tray && Hand() == 0);
    s_touches = 0;
    CHECK(Feed() == 0 && Hand() == 1 && s_touches == 0);
    CHECK(Feed() == 1);
    for (const auto &off : { std::pair<u32, u32>{ 31, 31 }, { 50, 32 }, { 160, 60 }, { 201, 105 }, { 14, 222 }, { 319, 32 } })
    {
        Enter(); Open(); Press(Key::DPadRight); CursorMoveTo(off.first, off.second); s_touches = 0;
        CHECK(Feed() == 0 && Hand() == 2 && s_touches == 0);
        CHECK(Feed() == 2 && s_feeds == 1);
    }
    // After a feed the hand is on the Pokemon: back to the same bean first, and that one again.
    Enter(); Open(); Stick(5, KeyBits::CStickRight);
    CHECK(Feed() == 5 && Hand() == 0);
    CHECK(Feed() == 0 && Hand() == 5);
    CHECK(Feed() == 5 && s_feeds == 2);

    // A tray slower than the 20 frames the hand waits: it is still on the case, nothing is fed.
    Enter(); Open(); for (int i = 0; i < 4; i++) Press(Key::DPadRight);
    Press(Key::Y, 60);
    CHECK(!s_tray);
    s_openFrames = 25; Open();
    CHECK(s_tray && Hand() == 0 && Feed() == 0 && Hand() == 5);
    CHECK(Feed() == 5);
    // A at any moment while it opens: never a bean the hand was not seen on. One press feeds nothing, or the first (it is there).
    for (int wait = 0; wait < 40; wait++)
    {
        Enter(); Hold(Key::Y, 3); Hold(0, wait);
        const int hand = Hand();
        const bool open = s_tray;
        const int fed = Feed();
        CHECK(fed == 0 || (open && hand == fed));
        CHECK(!s_tray || wait > 17 || Hand() == (fed ? 0 : 1));
    }
    // The C-stick has it on a bean before those 20 frames are over: it stays there.
    Enter(); s_openFrames = 2; Hold(Key::Y, 3); Hold(0, 4); CursorMoveTo(201, 32); Hold(0, 40);
    CHECK(Hand() == 4 && Feed() == 4);

    // Right and A in one frame: the hand moves, nothing is fed. A right after it: the new bean.
    Enter(); Open(); s_fed = 0; Hold(Key::DPadRight | Key::A, 3); Hold(0, 60);
    CHECK(Hand() == 2 && s_feeds == 0);
    Enter(); Open(); Hold(Key::DPadRight, 1); CHECK(Feed() == 2);
    // A held, and pressed again while the bean is on its way: one bean.
    Enter(); Open(); Hold(Key::A, 200); Hold(0, 60);
    CHECK(s_feeds == 1);
    Enter(); Open(); for (int i = 0; i < 5; i++) Press(Key::A, 3);
    Hold(0, 60);
    CHECK(s_feeds == 1);

    // The tray unread for one frame, on the very frame of A: nothing. The next A feeds the bean under the hand.
    Enter(); Open(); Stick(3, KeyBits::CStickRight);
    s_fed = 0; s_unread = true; Hold(Key::A, 1); s_unread = false; Hold(Key::A, 2); Hold(0, 60);
    CHECK(s_fed == 0 && Hand() == 3 && Feed() == 3);
    // Left with the tray open: no key of ours does anything there, and the next visit begins at the first bean.
    Enter(); Open(); Stick(3, KeyBits::CStickRight); Press(Key::DPadRight);
    scene = "FieldRo"; s_touches = 0; Press(Key::A, 60);
    CHECK(s_touches == 0);
    Enter(); Open();
    CHECK(Hand() == 1);

    // Left or Right, and A at any time after it, also before the picture has answered: the new bean, or nothing.
    for (int gap = 0; gap < 12; gap++)
        for (bool back : { false, true })
        {
            Enter(); Open(); Press(Key::DPadRight);
            Hold(back ? Key::DPadLeft : Key::DPadRight, 1); Hold(0, gap);
            CHECK(Feed() == (back ? 1 : 3) && s_feeds == 1);
        }
    // A picture that answers late (a slow phone): the same.
    Enter(); Open(); s_noLook = true; Hold(Key::DPadRight, 2); Hold(0, 20); Hold(Key::A, 2); Hold(0, 20); s_noLook = false; Hold(0, 60);
    CHECK(s_fed == 2 && s_feeds == 1);
    // One that doesn't answer for 3 s: the press is over, it isn't carried out later.
    Enter(); Open(); s_noLook = true; Press(Key::A, 200); s_noLook = false; Hold(0, 60);
    CHECK(s_feeds == 0 && Feed() == 1);
    // Leaving while a press waits: nothing of it on the next visit.
    Enter(); Open(); s_noLook = true; Hold(Key::DPadRight, 2); Hold(Key::A, 1); s_noLook = false; s_touches = 0; Enter(); Open();
    CHECK(s_feeds == 0 && Hand() == 1);
    // A finger on the screen ends what waits.
    Enter(); Open(); s_noLook = true; Hold(Key::A, 2); s_finger = true; Hold(0, 4); s_finger = false; s_noLook = false; Hold(0, 60);
    CHECK(s_feeds == 0);

    // B: shuts the tray if it is open, else leaves, once each. Without the tray A and the D-pad touch nothing.
    Enter(); Open(); Press(Key::B, 60);
    CHECK(!s_tray && s_left == 0);
    s_touches = 0; Press(Key::A, 60); Press(Key::DPadRight, 60);
    CHECK(s_touches == 0);
    Press(Key::B, 60);
    CHECK(s_left == 1);
    // Hidden icons: the first tap only shows them, the second is ours. One press each.
    Enter(); s_hidden = true; Press(Key::Y, 60);
    CHECK(s_tray && s_touches == 2 && Hand() == 1);
    Enter(); s_hidden = true; Press(Key::B, 60);
    CHECK(s_left == 1 && s_touches == 2);
    Enter(); s_hidden = true; Press(Key::X, 60);
    CHECK(s_picker && s_touches == 2);

    // The picker: X opens it, Left / Right round its six, A switches, B shuts it.
    Enter(); Press(Key::X, 60);
    CHECK(s_picker);
    for (int i = 2; i <= 7; i++) { Press(Key::DPadRight, 20); CHECK(s_picked == (i - 1) % 6 + 1); }
    Press(Key::DPadLeft, 20);
    CHECK(s_picked == 6 && s_switched == 0);
    Press(Key::A, 20);
    CHECK(s_switched == 1);
    Press(Key::B, 20);
    CHECK(!s_picker && s_left == 0);
    // Right and a quick A: never a switch before the new one is chosen.
    for (int gap = 0; gap < 12; gap++)
    {
        Enter(); Press(Key::X, 60); s_picked = 0;
        Hold(Key::DPadRight, 1); Hold(0, gap); Press(Key::A, 40);
        CHECK(s_switched == 0 || s_picked != 0);
    }
    // X with the tray open does nothing.
    Enter(); Open(); s_touches = 0; Press(Key::X, 60);
    CHECK(s_tray && !s_picker && s_touches == 0);

    std::printf("refresh_beans_test: %d checks, %d failed\n", s_checks, s_failures);
    return s_failures ? 1 : 0;
}
