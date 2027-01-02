// The battle Bag's list: a tap counts when the finger is lifted, and only for the item it was put down on. Shipped lines of
// Screens/BattleScreen.cpp (cut.py), run frame by frame; the finger's own reading is Screens/ListDrag.hpp's.
#include <cstdint>
#include <cstdio>
#include <vector>

typedef uint8_t u8;
typedef uint16_t u16;
typedef uint32_t u32;

static int s_failures = 0, s_checks = 0;
#define CHECK(c) do { s_checks++; if (!(c)) { if (s_failures < 20) std::printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #c); s_failures++; } } while (0)

struct ListDrag { static const int LiftFrames = 3; };
struct Item { u16 id; };
struct Snap { bool bagPick = false; u8 bagItemCount = 0; Item bagItems[64] = {}; };

// One frame: may a lift count now?
static bool Frame(const std::vector<u16> &items, bool touching, bool began, bool list = true, bool pick = false)
{
    struct { bool began; } t = { began };
    Snap snap;
    snap.bagPick = pick;
    snap.bagItemCount = (u8)items.size();
    for (size_t i = 0; i < items.size(); i++) snap.bagItems[i].id = items[i];
#include "build/battle_bag_lift.inc"
    return allowBagLift;
}
static void Rest(void) { for (int i = 0; i < 6; i++) Frame({}, false, false, false); }

int main()
{
    const std::vector<u16> before = { 17, 18, 19 }, sorted = { 19, 18, 17 }, fewer = { 17, 18 }, other = { 17, 20, 19 };
    // The same list from the finger down to the lift: yes, for a short and a long touch.
    for (int held : { 0, 1, 30 })
    {
        CHECK(Frame(before, true, true));
        for (int i = 0; i < held; i++) CHECK(Frame(before, true, false));
        CHECK(Frame(before, false, false));
        Rest();
    }
    // Another order, number or item under the finger at any frame: no, also when the old list is back before the lift.
    for (const std::vector<u16> &now : { sorted, fewer, other })
        for (int at : { 1, 5 })
        {
            CHECK(Frame(before, true, true));
            for (int i = 1; i < at; i++) CHECK(Frame(before, true, false));
            CHECK(!Frame(now, true, false));
            CHECK(!Frame(before, true, false));
            CHECK(!Frame(before, false, false));
            Rest();
            CHECK(Frame(now, true, true) && Frame(now, false, false));          // the next touch is a new one
            Rest();
        }
    // The list changes only after the lift was seen: nothing is held against the next tap.
    CHECK(Frame(before, true, true));
    for (int i = 0; i < ListDrag::LiftFrames; i++) CHECK(Frame(before, false, false));
    CHECK(Frame(sorted, false, false) && Frame(sorted, true, true) && Frame(sorted, false, false));
    Rest();
    // The item's own page isn't a list of items, and off the Bag nothing is held back.
    CHECK(Frame(before, true, true, true, true) && Frame(other, false, false, true, true));
    Rest();
    CHECK(Frame(before, true, true, false) && Frame(other, false, false, false));
    std::printf("battle_bag_lift_test: %d checks, %d failed\n", s_checks, s_failures);
    return s_failures != 0;
}
