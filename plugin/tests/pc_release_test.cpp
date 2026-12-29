// The PC, "Release Pikachu?": Yes may only be answered by a press that began after the question could be read, by a finger or by the
// button. The game here takes A from the pad as it gets it: what the player holds, less what we keep (InputCapture.cpp's
// MaskPadSamples, which runs whole), and our own presses. Its question can come late, and can be read later still, or drops out.
// Boxes.cpp's lines for the card, its taps and what is kept are cut out (cut.py), FieldChoice.cpp runs whole.
#include "taps_host.hpp"

#include "BoxData.hpp"
#include "InputCapture.hpp"
#include "QuickSave.hpp"
#include "Scene.hpp"
#include "Screens/BattleScreen.hpp"
#include "Screens/Boxes.hpp"
#include "Screens/BoxesGrid.hpp"
#include "Screens/Dialogue.hpp"
#include "Screens/PromptTaps.hpp"
#include "Widescreen.hpp"

namespace CTRPluginFramework { namespace Utils { template <class... T> std::string Format(const char *f, T...) { return f; } } }

static const std::vector<std::string> Menu = { "Move", "Summary", "Held item", "Marking", "Release", "Cancel" }, Question = { "Yes", "No" };
static std::vector<std::string> s_list;     // the game's list, and whether we can read it now
static std::string s_line;
static int s_at = 0;
static bool s_unread = false, s_modal = true;

namespace OneScreen
{
    bool FieldChoices(std::vector<std::string> &labels, int &cursor) { labels.clear(); if (!s_unread) labels = s_list; cursor = labels.empty() ? -1 : s_at; return !labels.empty(); }
    void FieldChoicesMore(bool &a, bool &b) { a = b = false; }
    bool ButtonChoices(std::vector<std::string> &, int &) { return false; }
    bool DialogueNow(std::string &a, std::string &b) { a = s_line; b.clear(); return !a.empty(); }
    bool ShopMoney(std::string &) { return false; }
    bool ShopScreenText(ShopText &) { return false; }
    bool ShopCounterUp(void) { return false; }
    bool ShopPageFrame(const std::string &) { return false; }
    void SetFieldChoiceHidden(bool) {}
    void SetButtonListHidden(bool) {}
    bool QuickSaveRunning(void) { return false; }
    bool BattleScreenCatchQuestion(void) { return false; }
    bool BoxesMenuUp(void) { return s_modal; }
    bool BoxesStyledShown(void) { return false; }
    bool BoxMarking(u8 *, int &) { return false; }
}
#include "../Sources/Screens/FieldChoice.cpp"

namespace Pc
{
    using namespace OneScreen;
    static BoxesView s_view;
    static struct { u32 listenerVt = 0; } s_game;
    static bool OnlineTradeBoxActive(void) { return false; }
    static u32 s_real = 0, s_realWas = 0;   // the pad as Buttons.cpp reads it: the player's keys and ButtonsPress, before the capture
    static bool s_lIsA = false;
    static u32 CaptureRealPressed(void) { return s_real & ~s_realWas; }
    static u32 CaptureRealHeld(void) { return s_real; }
    static bool GameLIsA(void) { return s_lIsA; }
    static u32 s_request = 0;
    static void InputCaptureBegin(u32 keys, bool, bool) { s_request = keys; }
    static void InputCaptureEnd(void) { s_request = 0; }
    static struct { bool Step(bool, int, int, int, int, int &) { return false; } int x = 0, y = 0; } s_listDrag;
    static bool s_dirty = false, s_shown = true;
    static constexpr u32 BoxCroMessage = 7;
    static u32 s_navPressFrames = 0, s_action = 0;
    static void ButtonsActionSet(u32 keys) { s_action = keys; }
    static BoxesHit BoxesStyledHitTest(const BoxesView &, int, int) { return BoxesHit(); }
    static bool Styled(const BoxesView &) { return false; }
    static u32 NavKeys(u32 dirs)
    {
        return (dirs & BoxNavUp ? (u32)KEY_DUP : 0u) | (dirs & BoxNavDown ? (u32)KEY_DDOWN : 0u) | (dirs & BoxNavLeft ? (u32)KEY_DLEFT : 0u) | (dirs & BoxNavRight ? (u32)KEY_DRIGHT : 0u);
    }
#include "build/pc_card_taps.inc"
    static void Frame(void)
    {
        std::vector<std::string> log;
        if (s_navPressFrames > 0 && --s_navPressFrames == 0) ButtonsActionSet(0);
        s_card = CardNow();
        s_takesTaps = s_card.kind != BoxCard::None && UI::Record::HostTapsOnPicture() && GetPanelMode() == PanelMode::Off;
        const BoxesHit hit = TappedHit();
        CardInput(hit, s_tapped, log);
        CardCapture(CardKeeps());
    }
}
using namespace OneScreen;

// The player: a button and a finger, each down since a frame.
static u32 s_key = 0;                       // the button now
static int s_frame = 0, s_keySince = 0, s_fingerSince = 0;
// Ours: keys and how many frames they go on.
static u32 s_ours = 0;
static int s_oursLeft = 0;
static PadCaptureState s_capture;
static u32 s_gameHeld = 0;
// The question: the frame it was up in the game, the first one it could be read in; what came of it.
static int s_asks = 0, s_late = 0, s_lateRead = 0, s_readAt = -1, s_yes = 0, s_bad = 0;

static void Step(void)
{
    s_frame++;
    s_stubMs += 17;
    // The question's list comes to the game, then to us.
    if (s_asks > 0 && s_frame == s_asks + s_late) { s_list = Question; s_at = 0; s_unread = true; }
    if (s_asks > 0 && s_frame == s_asks + s_late / 2 + 1) s_line = "Release Pikachu?";
    if (s_asks > 0 && s_frame == s_asks + s_late + s_lateRead) s_unread = false;
    // The pad the game reads: with the capture as the last frame left it.
    Pc::s_realWas = Pc::s_real;
    Pc::s_real = s_key | (s_oursLeft > 0 ? s_ours : 0);
    if (s_oursLeft > 0) s_oursLeft--;
    PadSample sample = {};
    sample.held = Pc::s_real;
    MaskPadSamples(s_capture, Pc::s_request, &sample, 1);
    const u32 held = sample.held | Pc::s_action, down = held & ~s_gameHeld;
    s_gameHeld = held;
    if (down & KeysOfA(Pc::s_lIsA))
    {
        if (s_list == Question)
        {
            s_yes++;
            // Whose was it? Ours goes back to the finger's last touch, else it is the button's.
            const bool ours = (Pc::s_action & KEY_A) != 0 || (s_oursLeft > 0 && (s_ours & KEY_A));
            const int began = ours ? s_fingerSince : s_keySince;
            if (s_readAt < 0 || began <= s_readAt) s_bad++;
            s_list.clear(); s_line.clear(); s_asks = 0; s_modal = false;
        }
        else if (s_list == Menu && s_at == 4) { s_asks = s_frame; s_list.clear(); s_readAt = -1; s_unread = true; }
    }
    if (down & KEY_B) { s_list.clear(); s_line.clear(); s_asks = 0; s_modal = false; }
    if (!s_list.empty()) s_at = std::max(0, std::min((int)s_list.size() - 1, s_at + (down & KEY_DDOWN ? 1 : down & KEY_DUP ? -1 : 0)));
    // Our side.
    s_pressed.clear();
    FieldChoiceUpdate(SceneBox);
    if (s_modal) Pc::Frame();
    if (!s_pressed.empty()) { s_ours = s_pressed.back(); s_oursLeft = 3; }
    if (s_list == Question && !s_unread && !s_line.empty() && s_readAt < 0) s_readAt = s_frame;
    FieldChoiceOnScreen(CTRPluginFramework::Screen());
}
static void Hold(u32 key) { if (key != 0 && s_key == 0) s_keySince = s_frame + 1; s_key = key; }
static void Finger(bool down) { if (down && !s_finger) s_fingerSince = s_frame + 1; s_finger = down; }
static float RowY(int i) { return s_rowY + ((float)i + 0.5f) * s_rowPitch; }

static void Start(int late, int lateRead, bool lIsA)
{
    Hold(0); Finger(false);
    s_asks = 0; s_list.clear(); s_line.clear(); s_unread = false;
    Pc::s_shown = false;                    // the PC closed and opened again
    s_modal = true;
    for (int i = 0; i < 4; i++) Step();
    Pc::s_shown = true;
    Pc::s_lIsA = lIsA;
    s_list = Menu; s_line = "Pikachu is selected."; s_at = 4;
    s_late = late; s_lateRead = lateRead;
    s_yes = s_bad = 0; s_readAt = -1;
    for (int i = 0; i < 40; i++) Step();
}

static u32 s_rand = 7;
static int Rand(int n) { s_rand = s_rand * 1103515245u + 12345u; return (int)((s_rand >> 16) % (u32)n); }

int main()
{
    UI::Record::Init();
    HostFlags(Touching);
    s_stubBusy = false;
    s_stubMs = 100000;
    Look(0, 0);

    // The report: a finger on "Release", and A on the button a moment later.
    for (int late : { 1, 2, 3, 5, 9, 20, 45, 100 })
        for (int read : { 0, 1, 4, 12, 40, 130, 300 })
            for (int wait = 0; wait < 30; wait++)
                for (int lIsA = 0; lIsA < 2; lIsA++)
                {
                    Start(late, read, lIsA != 0);
                    s_where = "late " + std::to_string(late) + ", read " + std::to_string(read) + ", A after " + std::to_string(wait);
                    s_fx = s_rowX + 20.f; s_fy = RowY(4);
                    Finger(true); Step(); Step(); Finger(false);
                    for (int i = 0; i < wait; i++) Step();
                    Hold(lIsA ? KEY_L : KEY_A); for (int i = 0; i < 4; i++) Step(); Hold(0);
                    for (int i = 0; i < late + read + 40; i++) Step();
                    CHECK(s_bad == 0);
                    if (s_yes) { CHECK(wait >= late + read + 20); continue; }       // calm enough for an answer of its own
                    CHECK(s_list == Question);
                    // One of its own, once it has been read: Yes, once.
                    Hold(KEY_A); for (int i = 0; i < 4; i++) Step(); Hold(0);
                    for (int i = 0; i < 20; i++) Step();
                    CHECK(s_yes == 1 && s_bad == 0);
                }

    // Anything at once: button and finger at random, on Release, on Yes and beside them, with frames in which nothing can be read.
    int answered = 0;
    for (int run = 0; run < 30000; run++)
    {
        Start(1 + Rand(Rand(3) ? 8 : 60), Rand(3) ? Rand(6) : Rand(200), Rand(4) == 0);
        s_where = "run " + std::to_string(run);
        const int busy = 2 + Rand(12);
        int drop = 0;
        for (int i = 0; i < 220 && s_modal; i++)
        {
            if (Rand(busy) == 0) Hold(s_key ? 0 : Rand(20) == 0 ? (u32)KEY_DDOWN : Pc::s_lIsA && Rand(2) ? (u32)KEY_L : (u32)KEY_A);
            if (Rand(busy) == 0)
            {
                Finger(!s_finger);
                const int row = Rand(6);
                s_fx = s_rowX + 20.f; s_fy = Rand(5) == 0 ? 20.f : RowY(row < 3 ? 0 : 4 - row / 5);
            }
            const bool dropped = s_list == Question && s_readAt >= 0 && Rand(40) == 0;
            if (dropped && !s_unread) { s_unread = true; drop = 1 + Rand(3); }
            Step();
            if (drop > 0 && --drop == 0 && s_list == Question) s_unread = false;
            if (s_asks == 0 && s_list.empty() && s_modal) break;
        }
        CHECK(s_bad == 0);
        answered += s_yes;
    }
    CHECK(answered > 2000);         // and it can still be answered
    // Nobody is stuck: a question we never get to read still takes B.
    Start(3, 100000, false);
    Hold(KEY_A); Step(); Step(); Hold(0);
    for (int i = 0; i < 400; i++) { if (i % 9 == 0) Hold(KEY_A); if (i % 9 == 4) Hold(0); Step(); }
    CHECK(s_yes == 0 && s_modal);
    Hold(0); Step(); Hold(KEY_B); Step(); Step();
    CHECK(!s_modal);
    // A on another entry waits for nothing but what comes: the next menu is the player's at once.
    for (int at : { 0, 1, 2, 3, 5 })
    {
        Start(1, 0, false);
        s_at = at;
        for (int i = 0; i < 5; i++) Step();
        Hold(KEY_A); Step(); Hold(0);
        s_list = { "Give", "Take", "Move item", "Cancel" }; s_line = "What about the item?"; s_at = 1;
        Step(); Step();
        CHECK(Pc::s_request == 0);
        // The game didn't take the A (its list still sliding in): half a second.
        Start(1, 0, false);
        s_at = at;
        for (int i = 0; i < 5; i++) Step();
        Hold(KEY_A); Step(); Hold(0);
        for (int i = 0; i < 32; i++) Step();
        CHECK(Pc::s_request == 0 && s_list == Menu);
    }
    std::printf("pc_release_test: %d checks, %d failed (%d answered)\n", s_checks, s_failures, answered);
    return s_failures != 0;
}
