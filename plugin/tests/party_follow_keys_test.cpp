// The Party's Use item goes on in the game's Bag, hidden under ours. The keys stay ours there until it is over, also after the
// move-learning page or an evolution had them in between: the player's A for the messages opened the item in the Bag again.
// SetCapture and the lines that decide are cut out of Screens/PartyScreen.cpp (cut.py).
#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <string>
typedef uint32_t u32;
typedef uint64_t u64;

static int s_failures = 0;
#define CHECK(cond) do { if (!(cond)) { std::printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); s_failures++; } } while (0)

namespace Key { enum : u32 { A = 1, B = 2, CPad = 0xF0000000u }; }
static u32 s_request = 0;
static bool s_action = false;
static u32 InputCaptureRequest(void) { return s_request; }
static void InputCaptureBegin(u32 keys, bool, bool) { s_request = keys; }
static void InputCaptureEnd(void) { s_request = 0; }
static bool ActionRunning(void) { return s_action; }
static void CursorHideTouch(u32, bool) {}
static u64 osGetTime(void) { static u64 ms = 0; return ms += 16; }
namespace UI { namespace Record { static bool HostTapsOnPicture(void) { return false; } } }
static const u32 WorldPartyList = 1;
static u32 ActionProbeFlags(void) { return WorldPartyList; }
enum class Stage { Idle, BagSeek, Follow, FollowAct, Asking };
enum class PartyPage { List, Ask };
static Stage s_stage = Stage::Idle;
static struct { PartyPage Page(void) const { return PartyPage::List; } u32 Keys(void) const { return Key::A; } } s_menu;
static std::string s_note;
static struct { bool Keeps(void) const { return false; } bool Aside(void) const { return false; } } s_waits;       // PartyWaits: party_menu_test has it
static bool s_takesTaps = false, s_tappedB = false;
static u32 s_captureKeys = 0, s_ourRequest = 0;
static void HandleInput(u32, int &) {}
static void NoteClose(void) {}
#include "build/party_capture.inc"

// bagScene: the game's Bag is the scene. It is ours only while a stage goes on (PartyScreenUpdate's inBag).
static void Frame(bool inParty, bool bagScene, bool elsewhere)
{
    const bool inBag = bagScene && s_stage != Stage::Idle;
    const u32 sceneManager = 0;
    int log = 0;
#include "build/party_owning.inc"
    (void)s_takesTaps;
    (void)inBag;
}

int main()
{
    for (int between = 0; between < 3; between++)       // nothing, the move-learning page, an evolution
    {
        s_request = 0; s_captureKeys = s_ourRequest = 0;
        s_stage = Stage::Idle;
        Frame(true, false, false);
        CHECK(s_request & Key::A);
        s_stage = Stage::Follow;
        Frame(false, true, false);
        CHECK(s_request & Key::A);
        if (between == 1)
        {
            InputCaptureBegin(0x3C3, true, false);      // its own keys
            Frame(false, false, false);
            CHECK(s_request == 0x3C3);
            InputCaptureEnd();                          // answered
            Frame(false, false, false);                 // no scene for a moment
        }
        if (between == 2)
        {
            Frame(false, false, true);
            CHECK(s_request == 0);                      // the evolution is the player's (B)
        }
        for (int i = 0; i < 20; i++) Frame(false, true, false);
        CHECK(s_request & Key::A);
        s_action = true;                                // the action layer has them
        const u32 was = s_request = ~0u;
        Frame(false, true, false);
        CHECK(s_request == was);
        s_action = false;
        s_request = s_ourRequest;
        s_stage = Stage::Idle;                          // it stepped aside: the Bag isn't ours any more
        Frame(false, true, false);
        CHECK(s_request == 0);
    }
    std::printf("party_follow_keys_test: %s\n", s_failures ? "FAILED" : "ok");
    return s_failures ? 1 : 0;
}
