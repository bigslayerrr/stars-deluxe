// Quick Reset Now (main.cpp SettingsMenuQuick, the shipped case and ResetRefused): L + R + Start have to reach the game also
// when the Stars menu was opened over a page of ours that keeps those keys from it.
#include <cstdio>
#include <string>
#include <vector>

#include "ActionQueue.hpp"
#include "InputCapture.hpp"
#include "Settings.hpp"

#ifndef TR
#define TR(key, english, note) (english)
#endif

using namespace OneScreen;
namespace Key { enum : u32 { L = KeyBits::L, R = KeyBits::R, Start = KeyBits::Start }; }
static const u32 All = Key::L | Key::R | Key::Start;
static ActionRunner s_runner;
static ActionWorld s_world;
static u32 s_page = 0;              // what the page keeps from the game
static u32 s_real = 0;              // ButtonsRealPress: goes in before the pages' mask (Buttons.cpp PadReadHook)
struct Game { struct { u32 sceneManager = 0; } offsets; };
[[maybe_unused]] static Game s_gameOne, *s_game = &s_gameOne;
static void WriteLog(const char *, bool) {}
static void WriteQuickResetNote(void) {}
static bool LinkLive(void) { return false; }
namespace OneScreen
{
    u32 InputCaptureRequest(void) { return s_page == ~0u ? 0 : s_page; }
    bool InputModalBlocks(void) { return s_page == ~0u; }       // the setup came as the Stars menu closed
    static bool s_writing = false;
    bool QuickSaveWriting(u32) { return s_writing; }
    bool QuickSaveRunning(void) { return false; }               // the game's own save, not ours
    enum class NoticeKind { Busy };
    static std::string s_notice;
    static void ShowNotice(const std::string &text, NoticeKind) { s_notice = text; }
    void ButtonsRealPress(u32 keys, u32, u32) { s_real = keys; }
    bool ActionStart(const ActionDef &def, u32, std::vector<std::string> &log) { return s_runner.Start(def, s_world, log); }
    namespace LinkGuard { static bool AllowSdWrite(bool) { return true; } }
}

#include "build/quick_reset_refused.inc"

static void Tile(void)
{
    std::vector<std::string> log;
    switch (0)
    {
    case 0:
#include "build/quick_reset_tile.inc"
    }
}

// The keys the game sees at most at once in half a second, with `page` keeping keys from it.
static bool Resets(u32 page, const char *scene)
{
    s_world = ActionWorld();
    s_world.scene = scene;
    s_real = 0;
    s_page = page;
    PadCaptureState pad;
    std::vector<std::string> log;
    Tile();
    bool all = false;
    for (int i = 0; i < 30; i++)
    {
        const u32 action = s_runner.Running() ? s_runner.Update(s_world, log).keys : 0;
        PadSample sample{};
        sample.held = i > 0 && i <= 12 ? s_real : 0;
        MaskPadSamples(pad, s_runner.Running() ? ~0u : page, &sample, 1);
        all = all || ((sample.held | action) & All) == All;
    }
    return all && !s_runner.Running();
}

int main()
{
    int failed = 0;
    const auto check = [&](bool ok, const char *what) { if (!ok) { std::printf("FAIL %s\n", what); failed++; } };
    check(Resets(0, "FieldRo"), "in the field");
    check(s_real == All, "in the field: the press as before, no action");
    check(Resets(KeyBits::A | KeyBits::B | All, "FieldRo"), "over the X menu");
    check(Resets(KeyBits::A | KeyBits::L | KeyBits::R, "Battle"), "over the battle's Bag");
    check(Resets(KeyBits::A | All, "Config"), "over Options");
    check(Resets(~0u, "FieldRo"), "under the setup");
    OneScreen::s_writing = true;
    check(!Resets(KeyBits::A | All, "Config") && !s_runner.Running(), "not into a save");
    check(OneScreen::s_notice == "Saving...", "not into a save: the notice says why");
    OneScreen::s_writing = false;
    std::printf("quick_reset_tile_test: %d failed\n", failed);
    return failed ? 1 : 0;
}
