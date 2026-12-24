// Host test: taps on a list that has just closed, and on the text box
// over a Yes / No of buttons. FieldChoice.cpp runs whole; Dialogue.cpp's lines are cut out (cut.py).
// An argument runs one part: LIST BOX.
#include "ActionQueue.hpp"
#include "Buttons.hpp"
#include "Cursor.hpp"
#include "QuickSave.hpp"
#include "Screens/BattleScreen.hpp"
#include "Screens/Boxes.hpp"
#include "Screens/Dialogue.hpp"
#include "UI/Device.hpp"
#include "UI/Record.hpp"
#include "UI/Theme.hpp"
#include "Widescreen.hpp"
#if __has_include("Screens/TalkStyled.hpp")
#include "Screens/TalkStyled.hpp"
#endif

#include <3ds.h>
#include <CTRPluginFramework.hpp>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

namespace CTRPluginFramework
{
    enum Key : u32 { A = KEY_A, B = KEY_B, DPadUp = KEY_DUP, DPadDown = KEY_DDOWN };
    namespace Utils { template <class... T> std::string Format(const char *f, T...) { return f; } }
}
using namespace OneScreen;
using CTRPluginFramework::Key;
namespace Utils = CTRPluginFramework::Utils;

static int s_checks = 0, s_fail = 0;
static void Check(bool ok, const std::string &what)
{
    s_checks++;
    if (ok) return;
    s_fail++;
    if (s_fail <= 20) std::printf("FAIL %s\n", what.c_str());
}

// The game: a field list or two buttons, and every key it was sent.
static std::vector<std::string> s_list, s_buttons;
static std::string s_line;             // the text box
static int s_at = 0, s_picked = -1, s_closing = 0;
static bool s_listHidden = false, s_question = false, s_touch = false, s_hidden = false;
static u32 s_tx = 0, s_ty = 0;
static std::vector<u32> s_keys;

namespace OneScreen
{
    bool CaptureRealTouch(u32 &x, u32 &y) { x = s_tx; y = s_ty; return s_touch; }
    void TouchToLayer(u32 x, u32 y, float &fx, float &fy) { fx = (float)x; fy = (float)y; }
    void ButtonsPress(u32 keys, u32) { s_keys.push_back(keys); }
    void CursorHideTouch(u32, bool hide) { s_hidden = hide; }
    bool FieldChoices(std::vector<std::string> &labels, int &cursor) { labels = s_list; cursor = s_list.empty() ? -1 : s_at; return !labels.empty(); }
    void FieldChoicesMore(bool &a, bool &b) { a = b = false; }
    bool ButtonChoices(std::vector<std::string> &labels, int &cursor) { labels = s_buttons; cursor = s_buttons.empty() ? -1 : s_at; return labels.size() >= 2; }
    bool DialogueNow(std::string &a, std::string &) { a = s_line; return !a.empty(); }
    bool ShopMoney(std::string &) { return false; }
    bool ShopScreenText(ShopText &) { return false; }
    bool ShopCounterUp(void) { return false; }
    bool ShopPageFrame(const std::string &) { return false; }     // no buy page (the shop isn't open)
    void SetFieldChoiceHidden(bool hide) { s_listHidden = hide; }
    void SetButtonListHidden(bool) {}
    bool QuickSaveRunning(void) { return false; }
    bool BattleScreenCatchQuestion(void) { return s_question; }
    bool BoxesMenuUp(void) { return false; }
    bool BoxesStyledShown(void) { return false; }
    UI::Surface SurfaceFromScreen(const CTRPluginFramework::Screen &) { return UI::Surface(); }
}
#include "../Sources/Screens/FieldChoice.cpp"

// The text box: its tap, and when it waits for an answer.
namespace box
{
    using namespace OneScreen;
    static constexpr UI::Rect Area = { 40, 158, 320, 74 };
    [[maybe_unused]] static bool Styled(void) { return false; }
    static bool CutsceneSkipCoverWanted(void) { return false; }
    struct Lines { std::string line1, line2; bool choosing = false; };
#include "build/talk_taps.inc"
    static Lines s_now;
    static void Update(const std::string &scene, bool intro)
    {
        const bool evolution = scene == "Evolution";
        Lines now;
        now.line1 = "Give a nickname to the caught Zorua?";
#include "build/talk_choosing.inc"
        s_now = now;
    }
}

static void Frame(const std::string &scene)
{
    const size_t before = s_keys.size();
    FieldChoiceUpdate(scene);
    std::vector<std::string> &up = s_list.empty() ? s_buttons : s_list;
    if (s_closing > 0 && --s_closing == 0) { s_list.clear(); s_buttons.clear(); }
    if (s_keys.size() == before || up.empty() || s_closing > 0) return;
    const u32 key = s_keys.back();
    if (key == KEY_A) { s_picked = s_at; s_closing = 3; }        // it takes the answer, and closes a little later
    else s_at = std::max(0, std::min((int)up.size() - 1, s_at + (key == KEY_DDOWN ? 1 : -1)));
}

// "Yes", and the game asks the next thing with a Yes and No of its own: the second half of a double tap on the first Yes is not an
// answer to that, however soon it comes. One of its own a moment later is.
static void TestNextQuestion(void)
{
    const std::string scene = SceneField;
    for (int closed = 1; closed <= 24; closed += 3)         // frames between the two lists
        for (int gap = 2; gap <= 24; gap++)                 // frames between the two taps
        {
            s_list.clear(); s_buttons.clear(); s_touch = false; s_question = false; s_closing = 0;
            for (int i = 0; i < 60; i++) Frame(scene);
            s_list = { "Yes", "No" };
            s_at = 0; s_picked = -1;
            s_rowX = 200; s_rowY = 60; s_rowW = 100; s_rowPitch = 26; s_rowCount = 2;
            for (int i = 0; i < 40; i++) { s_stubMs += 17; Frame(scene); }
            s_tx = 250; s_ty = 73;
            int gone = 0, sent = 0;
            for (int i = 0; i < 90; i++)
            {
                s_touch = i < 3 || (i >= 3 + gap && i < 6 + gap);
                const size_t before = s_keys.size();
                s_stubMs += 17;
                Frame(scene);
                if (gone >= closed + 1) sent += (int)(s_keys.size() - before);
                if (s_picked >= 0 && s_list.empty() && ++gone == closed) { s_list = { "Yes", "No" }; s_at = 0; gone = closed + 1; }
            }
            const std::string what = "the next question after " + std::to_string(closed) + " frames, the second tap after " + std::to_string(gap);
            Check(gone == closed + 1 && sent == 0, what + ": it is no answer");
            s_picked = -1;
            s_touch = true;
            for (int i = 0; i < 12; i++) { s_stubMs += 17; Frame(scene); if (i == 2) s_touch = false; }
            Check(s_picked == 0, what + ": a later one is");
        }
}

static void TestList(void)
{
    for (const std::string &scene : { std::string(SceneField), std::string("Evolution"), std::string("Zukan") })
        for (int n : { 2, 3 })
            for (int row = 0; row < n; row++)
                for (int again = 0; again < n; again++)
                    for (int wait = 4; wait <= 80; wait++)
                    {
                        const std::string what = scene + ", " + std::to_string(n) + " rows, tap " + std::to_string(row) + ", again " + std::to_string(again)
                                                 + " after " + std::to_string(wait) + " frames";
                        // Nothing up for a while, then the question.
                        s_list.clear(); s_buttons.clear(); s_touch = false; s_question = scene == "Zukan"; s_closing = 0;
                        for (int i = 0; i < 60; i++) Frame(scene);
                        std::vector<std::string> &up = scene == SceneField ? s_list : s_buttons;
                        up = { "Yes", "No", "Maybe" };
                        up.resize((size_t)n);
                        s_at = 0; s_picked = -1;
                        s_rowX = 200; s_rowY = 60; s_rowW = 100; s_rowPitch = 26; s_rowCount = n;
                        for (int i = 0; i < 10; i++) Frame(scene);
                        const auto touch = [&](int r) { s_touch = true; s_tx = 250; s_ty = (u32)(60 + 26 * r + 13); };
                        touch(row);
                        for (int i = 0; i < 3; i++) Frame(scene);
                        s_touch = false;
                        int left = wait;
                        for (; left > 0 && s_picked < 0; left--) Frame(scene);
                        Check(s_picked == row || left <= 0, what + ": the first tap picks its answer");
                        if (s_picked < 0) continue;     // still on its way there
                        for (; left > 0; left--) Frame(scene);
                        // The game has its answer: a tap on the list that still shows does nothing.
                        const size_t sent = s_keys.size();
                        touch(again);
                        for (int i = 0; i < 4; i++) Frame(scene);
                        s_touch = false;
                        for (int i = 0; i < 60; i++) Frame(scene);
                        Check(s_keys.size() == sent, what + ": the second tap sends nothing");
                    }
    // A game that didn't take the answer gets it again half a second later.
    s_question = false; s_list.clear(); s_buttons.clear();
    for (int i = 0; i < 60; i++) Frame(SceneField);
    s_list = { "Yes", "No" };
    s_closing = 1000; s_at = 0;             // it takes no key
    for (int i = 0; i < 10; i++) Frame(SceneField);
    for (int k = 0; k < 2; k++)
    {
        const size_t sent = s_keys.size();
        s_touch = true; s_tx = 250; s_ty = 70;
        for (int i = 0; i < 3; i++) Frame(SceneField);
        s_touch = false;
        for (int i = 0; i < 40; i++) Frame(SceneField);
        Check(s_keys.size() == sent + 1 && s_keys.back() == KEY_A, "a question still up takes another tap");
    }
    s_closing = 0; s_list.clear();
}

// A new game's Yes / No ("So, you go by ...?"): ours, and it takes taps. The other lists there stay the game's.
static void TestIntro(void)
{
    s_question = false; s_buttons.clear(); s_touch = false; s_closing = 0;
    for (const std::string &scene : { std::string("HeroSelect"), std::string("StrInput"), std::string("main:0064787C"), std::string("LangSelect") })
        for (int n = 0; n < 5; n++)
            for (int line = 0; line < 2; line++)
            {
                const std::string what = scene + ", " + std::to_string(n) + " answers" + (line ? ", a line" : ", no line");
                const bool ours = scene != "LangSelect" && n == 2 && line == 1;
                s_list.clear(); s_line.clear();
                for (int i = 0; i < 60; i++) Frame(scene);
                Check(!s_listHidden, what + ": nothing hidden before");
                s_list.assign((size_t)n, "Yes");
                for (int i = 0; i < n; i++) s_list[(size_t)i] += std::to_string(i);
                s_line = line ? "So, you go by Sol?" : "";
                s_at = 0; s_picked = -1;
                for (int i = 0; i < 40; i++) Frame(scene);
                Check(s_listHidden == ours && s_now.labels.size() == (ours ? 2u : 0u), what + (ours ? ": ours, the game's is hidden" : ": the game's"));
                s_rowX = 200; s_rowY = 60; s_rowW = 100; s_rowPitch = 26; s_rowCount = 2;
                s_touch = true; s_tx = 250; s_ty = 60 + 26 + 13;
                for (int i = 0; i < 3; i++) Frame(scene);
                s_touch = false;
                for (int i = 0; i < 40; i++) Frame(scene);
                Check(s_picked == (ours ? 1 : -1), what + ": a tap on No");
                s_line.clear(); s_list.clear();
                for (int i = 0; i < 60; i++) Frame(scene);
                Check(!s_listHidden && s_now.labels.empty() && !s_takesTaps, what + ": and gone");
            }
}

static void TestBox(void)
{
    const struct { const char *scene; bool question, intro, buttons, tap; } cases[] = {
        { "Zukan", true, false, true, false }, { "Zukan", true, false, false, true },
        { "Evolution", false, false, true, false }, { "Evolution", false, false, false, true },
        { SceneField, false, false, false, true },
        { "main:0064787C", false, true, true, true },     // the intro: no list of ours takes the tap there
    };
    for (const auto &c : cases)
        for (int at = 0; at < 2; at++)
        {
            const std::string what = std::string(c.scene) + (c.buttons ? ", Yes / No up" : ", no question");
            s_question = c.question; s_at = at; s_list.clear(); s_touch = false;
            s_buttons = c.buttons ? std::vector<std::string>{ "Yes", "No" } : std::vector<std::string>();
            for (int i = 0; i < 20; i++) box::Update(c.scene, c.intro);
            const size_t sent = s_keys.size();
            s_touch = true; s_tx = 200; s_ty = 200;
            for (int i = 0; i < 4; i++) box::Update(c.scene, c.intro);
            s_touch = false;
            for (int i = 0; i < 4; i++) box::Update(c.scene, c.intro);
            Check((s_keys.size() > sent) == c.tap, what + (c.tap ? ": a tap on the box goes on" : ": a tap on the box answers nothing"));
            Check(box::s_now.choosing == !c.tap, what + ": the arrow stands only where A goes on");
        }
}

int main(int argc, char **argv)
{
    UI::Record::BlockForTest().hostFlags = UI::Record::HostDraws | UI::Record::HostTouchSpansPicture;
    const struct { const char *name; void (*run)(void); } parts[] = { { "LIST", TestList }, { "INTRO", TestIntro }, { "BOX", TestBox }, { "NEXT", TestNextQuestion } };
    for (const auto &p : parts)
    {
        if (argc > 1 && std::strcmp(argv[1], p.name) != 0) continue;
        const int c = s_checks, f = s_fail;
        p.run();
        std::printf("%-5s %d checks, %d failed\n", p.name, s_checks - c, s_fail - f);
    }
    std::printf("list_taps_test: %d checks, %d failed\n", s_checks, s_fail);
    return s_fail ? 1 : 0;
}
