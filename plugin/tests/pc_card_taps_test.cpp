// The PC's slot menu, question, message and Marking window by taps in the Current look. FieldChoice.cpp
// and PcMarking.cpp run whole (they draw them there); Boxes.cpp's lines for the card and its taps are cut out.
#include "taps_host.hpp"

#include "BoxData.hpp"
#include "Scene.hpp"
#include "Screens/BattleScreen.hpp"
#include "Screens/Boxes.hpp"
#include "Screens/BoxesGrid.hpp"
#include "Screens/Dialogue.hpp"
#include "Screens/PromptTaps.hpp"
#include "QuickSave.hpp"
#include "Widescreen.hpp"

namespace CTRPluginFramework { namespace Utils { template <class... T> std::string Format(const char *f, T...) { return f; } } }

// The game: a list, a line of text, the marks; and what a key does to them.
static std::vector<std::string> s_list;
static std::string s_line;
static int s_at = 0, s_picked = -1;
static bool s_marking = false;
static bool s_unread = false;       // the game's list is up, or gone, but not laid out: it can't be read
static u8 s_marks[6] = {};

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
    bool BoxesMenuUp(void) { return s_marking || !s_list.empty() || !s_line.empty(); }
    bool BoxesStyledShown(void) { return false; }
    bool BoxMarking(u8 state[6], int &cursor) { for (int i = 0; i < 6; i++) state[i] = s_marks[i]; cursor = s_at; return s_marking; }
}
#include "../Sources/Screens/FieldChoice.cpp"

namespace Pc
{
    using namespace OneScreen;
    static BoxesView s_view;
    static struct { u32 listenerVt = 0; } s_game;
    static bool s_trade = false;
    static bool OnlineTradeBoxActive(void) { return s_trade; }
    static u32 s_pad = 0;               // what the player's own buttons pressed this frame
    static u32 s_padHeld = 0;
    static bool s_lIsA = false;
    static u32 CaptureRealPressed(void) { return s_pad; }
    static u32 CaptureRealHeld(void) { return s_padHeld; }
    static bool GameLIsA(void) { return s_lIsA; }
    static u32 s_captured = 0;          // what the game doesn't get
    static void InputCaptureBegin(u32 keys, bool, bool) { s_captured = keys; }
    static void InputCaptureEnd(void) { s_captured = 0; }
    static struct { bool Step(bool, int, int, int, int, int &) { return false; } int x = 0, y = 0; } s_listDrag;
    static bool s_dirty = false;
    static constexpr u32 BoxCroMessage = 7;
    static bool s_shown = true;
    static u32 s_navPressFrames = 0;
    static void ButtonsActionSet(u32 keys) { s_pressed.push_back(keys); }       // a tap's A, behind the capture
    static BoxesHit BoxesStyledHitTest(const BoxesView &, int, int) { return BoxesHit(); }
    static bool Styled(const BoxesView &) { return false; }
    static u32 NavKeys(u32 dirs)
    {
        return (dirs & BoxNavUp ? (u32)KEY_DUP : 0u) | (dirs & BoxNavDown ? (u32)KEY_DDOWN : 0u) | (dirs & BoxNavLeft ? (u32)KEY_DLEFT : 0u) | (dirs & BoxNavRight ? (u32)KEY_DRIGHT : 0u);
    }
#include "build/pc_card_taps.inc"
    static bool s_boxes = false;        // nothing over them: they have the taps
    static BoxesHit s_hit;
    static void Frame(void)
    {
        std::vector<std::string> log;
        if (s_navPressFrames > 0) s_navPressFrames--;
        s_card = CardNow();
        s_takesTaps = (s_boxes || s_card.kind != BoxCard::None) && UI::Record::HostTapsOnPicture() && GetPanelMode() == PanelMode::Off;
        const BoxesHit hit = s_hit = TappedHit();
        if (!s_boxes || s_card.kind != BoxCard::None) CardInput(hit, s_tapped, log);
        CardCapture(CardKeeps());
    }
}
using namespace OneScreen;

static void Frame(void)
{
    s_stubMs += 17;
    PcMarkingUpdate(SceneBox);
    FieldChoiceUpdate(SceneBox);
    const size_t before = s_pressed.size();
    Pc::Frame();
    if (s_pressed.size() > before)
    {
        const u32 key = s_pressed.back();
        if (key == KEY_A) s_picked = s_at;
        else if (s_marking)
        {
            const int column = s_at < 6 ? s_at % 2 : 0;
            if (key == KEY_DDOWN) s_at = s_at < 4 ? s_at + 2 : s_at < 6 ? 6 : 7;
            if (key == KEY_DUP) s_at = s_at == 7 ? 6 : s_at == 6 ? 4 + column : s_at >= 2 ? s_at - 2 : s_at;
            if (key == KEY_DRIGHT && s_at < 6) s_at |= 1;
            if (key == KEY_DLEFT && s_at < 6) s_at &= ~1;
        }
        else s_at = std::max(0, std::min((int)s_list.size() - 1, s_at + (key == KEY_DDOWN ? 1 : key == KEY_DUP ? -1 : 0)));
    }
    FieldChoiceOnScreen(CTRPluginFramework::Screen());
    PcMarkingOnScreen(CTRPluginFramework::Screen());
}
static void Play(int n) { for (int i = 0; i < n; i++) Frame(); }
static void Tap(float x, float y, int rest = 90) { s_pressed.clear(); s_picked = -1; s_fx = x; s_fy = y; s_finger = true; Play(3); s_finger = false; Play(rest); }
// The player's own button, held `down` frames, then let go for `gap`: how many of its presses the game got.
static int Button(u32 key, int down, int gap)
{
    const int got = (Pc::s_captured & key) == 0;
    Pc::s_pad = Pc::s_padHeld = key;
    Frame();
    Pc::s_pad = 0;
    Play(down - 1);
    Pc::s_padHeld = 0;
    Play(gap);
    return got;
}
static float RowY(int i) { return s_rowY + ((float)i + 0.5f) * s_rowPitch; }

int main()
{
    UI::Record::Init();
    HostFlags(Touching);
    s_stubBusy = false;
    s_stubMs = 100000;
    Look(0, 0);
    // The slot menu: the first tap goes there, the second picks. "Cancel", its last row, is the way out.
    s_list = { "Move", "Summary", "Held item", "Marking", "Release", "Cancel" }; s_line = "Pikachu is selected."; s_at = 0;
    Play(60);
    for (int row : { 5, 0, 3 })
    {
        Tap(s_rowX + 20.f, RowY(row));
        CHECK(s_at == row && s_picked == -1);
        Tap(s_rowX + 20.f, RowY(row));
        CHECK(s_picked == row && s_pressed.size() == 1);
    }
    Tap(s_rowX - 30.f, RowY(2)); CHECK(s_pressed.empty());
    // Release: Yes / No with one tap; the second half of a double tap on "Release" is not an answer.
    Tap(s_rowX + 20.f, RowY(4));
    s_pressed.clear(); s_picked = -1;
    s_finger = true; Play(3); s_finger = false; Play(4);
    CHECK(s_picked == 4);
    s_list = { "Yes", "No" }; s_line = "Release Pikachu?"; s_at = 0; s_picked = -1; s_pressed.clear();
    Play(1);
    s_fx = s_rowX + 20.f; s_fy = RowY(0); s_finger = true; Play(3); s_finger = false; Play(60);
    CHECK(s_pressed.empty());
    Tap(s_rowX + 20.f, RowY(1)); CHECK(s_picked == 1 && s_at == 1);
    Tap(s_rowX + 20.f, RowY(0)); CHECK(s_picked == 0);
    // The menu's last answer closes it. The second half of a double tap isn't for the boxes behind it, a tap of its
    // own is.
    for (int gap : { 1, 4, 10, 17 })
    {
        s_list = { "Yes", "No" }; s_line = "Release Pikachu?"; s_at = 1;
        Play(60);
        s_fx = s_rowX + 20.f; s_fy = RowY(1); s_picked = -1;
        s_finger = true; Play(3); s_finger = false;
        for (int i = 0; i < 30 && s_picked < 0; i++) Frame();
        CHECK(s_picked == 1);
        s_list.clear(); s_line.clear();
        Pc::s_boxes = true;
        Play(gap);
        s_fx = 200; s_fy = 120;
        s_finger = true; Frame(); CHECK(Pc::s_hit.kind == BoxesHit::None);
        s_finger = false; Play(40);
        s_finger = true; Frame(); CHECK(Pc::s_hit.kind == BoxesHit::Cell);
        s_finger = false; Frame();
        Pc::s_boxes = false;
        Play(5);
    }
    // The game doesn't lay its list out every frame, and ours keeps the last one read. "Release" is answered, the list still stands
    // there, and "Release Pikachu?" with its Yes / No is up unread: whoever pressed that A, a tap on the old list is not the answer.
    const std::vector<std::string> menu = { "Move", "Summary", "Held item", "Marking", "Release", "Cancel" };
    for (int pad = 0; pad < 3; pad++)                       // L with L = A
        for (int text = 0; text < 60; text += 7)            // the question's line comes this many frames after the A,
            for (int list = 1; list < 40; list += 6)        // its Yes and No this many after the line
                for (int again = 1; again < 100; again += 3)
                {
                    s_where = std::string(pad == 2 ? "L" : pad ? "the button" : "a tap") + ", line " + std::to_string(text) + ", list " + std::to_string(list) + ", again " + std::to_string(again);
                    s_finger = false; s_unread = false;
                    s_list.clear(); s_line.clear(); Play(3);
                    s_list = menu; s_line = "Pikachu is selected."; s_at = 4;
                    Play(40);
                    s_fx = s_rowX + 20.f; s_fy = RowY(4); s_picked = -1;
                    Pc::s_lIsA = pad == 2;
                    if (pad) { Pc::s_pad = pad == 2 ? KEY_L : KEY_A; Frame(); Pc::s_pad = 0; }
                    else
                    {
                        s_finger = true; Play(2); s_finger = false;
                        for (int i = 0; i < 5 && s_picked < 0; i++) Frame();
                        CHECK(s_picked == 4);
                    }
                    // From here the game has the question's list, on "Yes"; nothing says so until it is read.
                    s_list = { "Yes", "No" }; s_at = 0; s_unread = true;
                    s_pressed.clear();
                    for (int i = 0; i < 160 && s_unread; i++)
                    {
                        if (i == text) s_line = "Release Pikachu?";
                        if (i == text + list) s_unread = false;
                        if (i >= again) s_finger = i % 6 < 3;       // tapping away at it
                        else s_finger = false;
                        Frame();
                    }
                    CHECK(s_pressed.empty());
                    s_finger = false;
                    // The question is read: the tap that was on its way is not its answer either, one of its own is.
                    Play(40);
                    CHECK(s_pressed.empty());
                    Tap(s_rowX + 20.f, RowY(1));
                    CHECK(s_picked == 1);
                }
    Pc::s_lIsA = false;
    // The same by the player's own A (or L), pressed on and on: the game gets the first one, then none before the question has been in
    // the picture for 0.4 s without one. Then a calm one, to its end. B is the game's all the time.
    for (u32 key : { (u32)KEY_A, (u32)KEY_L })
        for (int text = 0; text < 60; text += 7)
            for (int list = 1; list < 40; list += 6)
                for (int gap : { 1, 4, 9, 17 })
                {
                    s_where = std::string(key == KEY_L ? "L" : "A") + " on and on, line " + std::to_string(text) + ", list " + std::to_string(list) + ", gap " + std::to_string(gap);
                    Pc::s_lIsA = key == KEY_L;
                    s_finger = false; s_unread = false;
                    s_list.clear(); s_line.clear(); Play(3);
                    s_list = menu; s_line = "Pikachu is selected."; s_at = 4;
                    Play(40);
                    CHECK(Pc::s_captured == 0);
                    CHECK(Button(key, 1, 0) == 1);
                    s_list = { "Yes", "No" }; s_at = 0; s_unread = true;
                    int got = 0;
                    for (int i = 0; i < 200; i++)
                    {
                        if (i == text) s_line = "Release Pikachu?";
                        if (i == text + list) s_unread = false;
                        const int at = i % (3 + gap);
                        Pc::s_pad = at == 1 ? key : 0;
                        Pc::s_padHeld = at >= 1 && at < 4 ? key : 0;
                        got += at == 1 && (Pc::s_captured & key) == 0;
                        CHECK((Pc::s_captured & KEY_B) == 0);
                        Frame();
                    }
                    CHECK(got == 0);
                    Pc::s_pad = Pc::s_padHeld = 0;
                    Play(30);
                    CHECK(Pc::s_captured == 0);
                    Pc::s_pad = Pc::s_padHeld = key;
                    for (int i = 0; i < 4; i++) { Frame(); Pc::s_pad = 0; CHECK(Pc::s_captured == 0); }
                    Pc::s_padHeld = 0;
                }
    // X, then A at once on the menu's first line: no wait.
    s_list.clear(); s_line.clear(); s_unread = false; Play(3);
    s_list = menu; s_line = "Pikachu is selected."; s_at = 0;
    Play(2);
    CHECK(Button(KEY_A, 2, 0) == 1);
    // A message is read on as fast as the player likes, and nothing is kept once it is all gone.
    s_list.clear(); s_line = "Pikachu was released."; s_unread = false; Pc::s_game.listenerVt = Pc::BoxCroMessage;
    Play(1);
    for (int i = 0; i < 20; i++) CHECK(Button(KEY_A, 2, 2) == 1);
    s_line.clear(); Play(3);
    CHECK(Pc::s_captured == 0);
    Pc::s_game.listenerVt = 0;
    Pc::s_lIsA = false;
    // A list that isn't laid out again keeps no key for good.
    s_list = menu; s_line = "Pikachu is selected."; s_at = 3;
    Play(40);
    s_unread = true;
    CHECK(Button(KEY_A, 3, 5) == 1);
    CHECK(Button(KEY_A, 3, 90) == 0);
    CHECK(Button(KEY_A, 3, 90) == 1);
    s_unread = false;
    s_where.clear();
    // A list at rest that isn't laid out again is still the player's.
    s_list.clear(); s_line.clear(); Play(3);
    s_list = menu; s_line = "Pikachu is selected."; s_at = 3;
    Play(40);
    s_unread = true;
    Play(200);
    Tap(s_rowX + 20.f, RowY(3)); CHECK(s_picked == 3);
    // A line of its own over the old list waits for its A, and gets it from a tap.
    s_line = "There is no room."; s_pressed.clear();
    Play(30); Tap(200, 120, 20); CHECK(s_pressed.empty());
    Play(120); Tap(200, 120); CHECK(s_pressed == std::vector<u32>{ KEY_A });
    s_unread = false;
    // A link trade's box over them: no tap is for ours, wherever it is. The touch stays ours (the game's screen is under it).
    s_list.clear(); s_line.clear();
    Pc::s_boxes = true;
    for (bool trade : { false, true })
    {
        Pc::s_trade = trade;
        Play(60);
        int hits = 0;
        for (int y = 2; y < 240; y += 6) for (int x = 2; x < 400; x += 6)
        {
            s_fx = (float)x; s_fy = (float)y;
            s_finger = true; Frame(); hits += Pc::s_hit.kind != BoxesHit::None;
            s_finger = false; Frame();
        }
        CHECK(trade ? hits == 0 : hits > 500);
        CHECK(Pc::s_takesTaps);
    }
    Pc::s_trade = Pc::s_boxes = false;
    Play(5);
    // A message: a tap anywhere, once.
    s_list.clear(); s_line = "Pikachu was released."; Pc::s_game.listenerVt = Pc::BoxCroMessage;
    Play(60);
    Tap(200, 120); CHECK(s_pressed == std::vector<u32>{ KEY_A });
    // Marking: each mark and button by one tap.
    s_line = "Choose a mark."; s_marking = true; s_at = 0;
    Play(60);
    for (int to : { 5, 0, 3, 7, 1, 6, 4, 2, 7 })
    {
        int x = -1, y = -1;
        for (int yy = 0; yy < 240 && x < 0; yy += 2) for (int xx = 0; xx < 400; xx += 2) if (PcMarkingHitTest(xx, yy) == to) { x = xx + 4; y = yy + 4; break; }
        CHECK(x > 0);
        Tap((float)x, (float)y);
        CHECK(s_picked == to);
    }
    Tap(20, 200); CHECK(s_pressed.empty());
    // Taps that aren't on the picture, or a panel over it.
    s_mode = PanelMode::Panel; Tap(200, 160); CHECK(s_pressed.empty()); s_mode = PanelMode::Off;
    HostFlags(UI::Record::HostDraws | UI::Record::HostSlices); Tap(200, 160); CHECK(s_pressed.empty());
    std::printf("pc_card_taps_test: %d checks, %d failed\n", s_checks, s_failures);
    return s_failures != 0;
}
