// Host test: the lost-link card's keys while an online question is up.
//
// There is one key capture for all screens. The question (OnlineFlow.cpp) and the "connection was
// lost" card (OnlinePlaza.cpp) each begin and end it. The card comes up over the question: it begins
// the capture for A and B, then the question sees that a card of ours is up and ends "its" own. The
// lines that do this are cut from the sources (cut.py), so what runs here is what ships.
#include "Buttons.hpp"
#include "InputCapture.hpp"

#include <3ds.h>
#include <cstdio>

using namespace OneScreen;

static int s_checks = 0, s_fail = 0;
#define CHECK(c) do { s_checks++; if (!(c)) { s_fail++; std::printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #c); } } while (0)

namespace OneScreen
{
    u32 s_captureRequest = 0, s_captureLetGo = 0, s_captureHolder = 0;
    static bool s_modal = false, s_modalClosing = false, s_modalScope = false;    // the Stars menu's input modal (Buttons.cpp)
    static u32 s_modalSaved = 0;
#include "build/capture_buttons.inc"
}

namespace Flow
{
    static bool s_capturing = false;
    static u32 s_capKeys = 0;
#include "build/capture_flow.inc"
}

namespace Plaza
{
    namespace Key { enum : u32 { A = KEY_A, B = KEY_B }; }
    static bool s_lostCapturing = false;
    static void Step(bool lostUp)
    {
#include "build/capture_plaza.inc"
    }
}

static u32 GameSees(u32 key) { return key & ~InputCaptureRequest(); }

int main()
{
    const u32 list = KEY_A | KEY_DUP | KEY_DDOWN, card = KEY_A | KEY_B;
    // The card over the question, in either order of the two updates.
    for (int order = 0; order < 2; order++)
    {
        InputCaptureEnd();
        Flow::Capture(list, true);
        CHECK(InputCaptureRequest() == (list | CaptureStickBits));
        if (order == 0) { Plaza::Step(true); Flow::Capture(0, false); }
        else            { Flow::Capture(0, false); Plaza::Step(true); }
        CHECK(GameSees(KEY_A) == 0);          // the bug: A reached whoever stands in front
        CHECK(GameSees(KEY_B) == 0);
        CHECK(InputCaptureRequest() == card);
        // The card closes with nothing under it: the game has its keys back.
        Plaza::Step(false);
        CHECK(InputCaptureRequest() == 0);
    }
    // The card closes and the question is still there: it takes its keys again, and gives them back.
    Flow::Capture(list, true);
    Plaza::Step(true);
    Flow::Capture(0, false);
    Plaza::Step(false);
    Flow::Capture(list, true);
    CHECK(InputCaptureRequest() == (list | CaptureStickBits));
    Flow::Capture(0, false);
    CHECK(InputCaptureRequest() == 0);
    // The question first in the frame the card goes: the card's End leaves the question's keys.
    Plaza::Step(true);
    Flow::Capture(list, true);
    Plaza::Step(false);
    CHECK(InputCaptureRequest() == (list | CaptureStickBits));
    Flow::Capture(0, false);

    // A screen that borrows the capture and puts it back without a name (Actions, PhotoMode, and the
    // Stars menu once S1 is fixed as the report suggests): the owner still ends it, nothing sticks.
    Flow::Capture(list, true);
    const u32 saved = InputCaptureRequest();
    InputCaptureBegin(~0u, true, true);
    InputCaptureEnd();
    InputCaptureBegin(saved, (saved & CaptureStickBits) != 0, (saved & CaptureTouchBit) != 0);
    CHECK(InputCaptureRequest() == saved);
    Flow::Capture(0, false);
    CHECK(InputCaptureRequest() == 0);
    // Every other screen still begins and ends as before.
    InputCaptureBegin(KEY_X, false, false);
    CHECK(GameSees(KEY_X) == 0);
    InputCaptureEndLetGo(KEY_DUP);
    CHECK(InputCaptureRequest() == 0 && s_captureLetGo == KEY_DUP);
    Plaza::Step(true);
    InputCaptureEnd();
    CHECK(InputCaptureRequest() == 0);

    std::printf("capture_owner_test: %d checks, %d failed\n", s_checks, s_fail);
    return s_fail ? 1 : 0;
}
