// The first-time setup in the game: Screens/SetupScreen.cpp built whole. A new player's start frame by frame, the title
// with a save, Skip and Play, and what is drawn and held meanwhile.
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

#include <3ds.h>
#include <CTRPluginFramework.hpp>

// The save file, and the parts of libctru that look for it.
using Handle = u32;
using Result = s32;
struct FS_Path { int type; const void *data; };
enum { ARCHIVE_SAVEDATA = 4, PATH_EMPTY = 1, PATH_ASCII = 3, FS_OPEN_READ = 1 };
static bool s_save = false;
static FS_Path fsMakePath(int type, const void *data) { return { type, data }; }
static Result FSUSER_OpenFileDirectly(Handle *, int, FS_Path, FS_Path, u32, u32) { return s_save ? 0 : -1; }
static void FSFILE_Close(Handle) {}
#define R_SUCCEEDED(r) ((r) >= 0)
namespace CTRPluginFramework { namespace Utils { template <class... T> std::string Format(const char *f, T...) { return f; } } }

#include "Lang.hpp"
#include "../Sources/Screens/SetupScreen.cpp"
#include "UI/Slices.hpp"

static std::vector<u8> s_pixels(400 * 240 * 3, 0);
static bool s_title = false;
static std::string s_message;           // the game's box
static u32 s_held = 0, s_wasHeld = 0, s_hiddenBy = 0;
static int s_modal = 0;
static bool s_stars = false;                // the Stars menu is open
static bool s_hold = false;                 // TitleScreenHold, the title's sky and hold (TitleScreen.cpp)
namespace OneScreen
{
    bool TitleScreenShown(void) { return s_title; }
    bool IntroMessageLines(std::string &a, std::string &) { a = s_message; return !a.empty(); }
    bool FieldDialogueLines(std::string &, std::string &, std::string &) { return false; }
    bool DialogueNow(std::string &, std::string &) { return false; }
    // As Buttons.cpp: one switch, not a count. Opening it again changes nothing, closing it twice neither.
    void InputModalOpen(void) { s_modal = 1; }
    void InputModalClose(void) { s_modal = 0; }
    bool StarsMenuShowing(void) { return s_stars; }
    void TitleScreenHold(bool on) { s_hold = on; }
    InputModalScope::InputModalScope() {}
    InputModalScope::~InputModalScope() {}
    u32 CaptureRealHeld(void) { return s_held; }
    u32 CaptureRealPressed(void) { return s_held & ~s_wasHeld; }
    bool CaptureRealTouch(u32 &, u32 &) { return false; }
    void TouchToLayer(u32, u32, float &, float &) {}
    void CursorHideTouch(u32 owner, bool hide) { s_hiddenBy = hide ? s_hiddenBy | owner : s_hiddenBy & ~owner; }
    UI::Surface SurfaceFromScreen(const CTRPluginFramework::Screen &) { return UI::Surface{ s_pixels.data(), 3, 400 * 3, UI::PixelFormat::BGR8, 400, 240 }; }
    namespace UI { void RequestAssets(void) {} const GameFont *GameFontOrNull(void) { return nullptr; } }
}
using namespace OneScreen;

static int s_failures = 0, s_checks = 0;
#define CHECK(c) do { s_checks++; if (!(c)) { std::printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #c); s_failures++; } } while (0)

static bool s_marked = false;
static int s_done_ = 0;
// The title's sky, cut from Screens/TitleScreen.cpp (TitleScreenOnScreen).
static bool s_continue = false;
namespace OneScreen
{
    static void TitleSky(const CTRPluginFramework::Screen &screen)
    {
        static UI::Layer s_layer;
        static const UI::Rect Area = { 0, 0, 400, 240 };
        const bool s_showLeaving = false, s_showCard = false, s_showMenu = s_continue;
        const bool s_holding = s_hold;      // TitleScreen.cpp's hold follows TitleScreenHold (its wait for the buttons is left out here)
        if (!s_title) { s_layer.Hide(); return; }
#include "build/title_sky.inc"
    }
}
// flags: what the app gets with the sky (it takes the first list that has one).
struct Seen { bool sky = false; int ops = 0; u32 flags = 0; };
// A frame as main.cpp runs it, then the picture.
static Seen Frame(const std::string &scene)
{
    s_stubMs += 17;
    SetupStartFrame(scene, s_marked, s_title);
    SetupScreenFrame();
    if (SetupScreenDone()) { s_done_++; s_marked = true; }
    s_wasHeld = s_held;
    TitleSky(CTRPluginFramework::Screen());
    SetupScreenOnScreen(CTRPluginFramework::Screen());
    Seen seen;
    for (const UI::Record::Slot &s : UI::Record::BlockForTest().slot)
        for (u32 at = 0; at + 2 <= s.used && s.data[at + 1] != 0; at += s.data[at + 1] * 4u)
        {
            if (s.data[at] == UI::Record::OpArt)
            {
                if (!seen.sky) std::memcpy(&seen.flags, &s.data[at + 12], 4);
                seen.sky = true;
            }
            else seen.ops++;
        }
    return seen;
}
static void Look(UiStyle style, int motion)
{
    Settings st = GetSettings();
    st.uiStyle = style; st.menuMotion = (u8)motion; st.reducedMotion = motion != 0;
    SetSettings(st);
}
static void Press(u32 key, const std::string &scene, int rest = 30)
{
    s_held = key; Frame(scene);
    s_held = 0;
    for (int i = 0; i < rest; i++) Frame(scene);
}

static const char *const Intro = "main:0064787C";
static void NewPlayer(int motion, int pages)
{
    Look(UiStyle::AlolaEdge, motion);
    s_marked = s_title = false; s_message.clear(); s_done_ = 0;
    for (int i = 0; i < 60; i++) CHECK(Frame("LangSelect").ops == 0);
    for (int i = 0; i < 180; i++) { const Seen s = Frame(Intro); CHECK(s.ops == 0 && !s.sky && !SetupScreenUp() && s_modal == 0); }
    // The box: at once all input is ours; the colour, then the sky with the page.
    s_message = "saved";
    int sky = -1, page = -1;
    for (int i = 0; i < 60; i++)
    {
        const Seen s = Frame(Intro);
        CHECK(SetupScreenUp() && s_modal == 1 && s_hold && SetupScreenHidesGame() == s.sky && s.ops > 0);
        if (sky < 0 && s.sky) sky = i;
        if (page < 0 && s.ops > 12) page = i;
    }
    // Another language chosen in the settings: "Follow the game" still names the game's own (Thor, 2026-12-23).
    CHECK(s_setup.View().follows == "English");
    if (std::getenv("SHOW") != nullptr) std::printf("motion %d pages %d: sky %d page %d", motion, pages, sky, page);
    CHECK(motion == 2 ? sky == 0 && page == 0 : sky >= 13 && sky <= 16 && page == sky);
    // Skip on this page: the game's box is there again, and gets nothing before all is up.
    for (int i = 0; i < pages; i++) Press(KEY_A, Intro);
    CHECK(s_done_ == 0 && SetupScreenHidesGame() == SetupScreenUp());
    const bool onSky = pages == 0;
    s_held = KEY_START;
    int gone = -1, box = -1;
    for (int i = 0; i < 60; i++)
    {
        const Seen s = Frame(Intro);
        CHECK(SetupScreenHidesGame() == s.sky && s_modal == 1);
        if (box < 0 && !SetupScreenHidesGame()) box = i;
        if (gone < 0 && s.ops == 0) gone = i;
    }
    if (std::getenv("SHOW") != nullptr) std::printf(", box %d gone %d\n", box, gone);
    CHECK(motion == 2 ? gone <= 1 : gone >= 14 && gone <= 18);
    CHECK(motion == 2 || !onSky ? box == 0 : box >= 6 && box <= 9);
    CHECK(s_done_ == 1 && s_modal == 1 && !s_hold);     // the title's hold is given back; LetGo keeps the pad
    s_held = 0;
    Frame(Intro);
    CHECK(s_modal == 0 && s_hiddenBy == 0 && !SetupScreenUp());
    // The box is still up: not again. Not in the story either.
    for (int i = 0; i < 60; i++) Frame(Intro);
    s_message.clear();
    for (int i = 0; i < 20; i++) Frame(Intro);
    s_message = "Alola!";
    for (int i = 0; i < 60; i++) CHECK(Frame(Intro).ops == 0 && !SetupScreenUp());
}

int main(int, char **argv)
{
    (void)argv;
    s_stubBusy = false;
    UI::Record::Init();
    UI::Record::BlockForTest().hostFlags = UI::Record::HostDraws | UI::Record::HostSlices;
    SM::g_apply = [](SM::Row, int) {};
    SM::g_language = [](int) {};
    {
        // A player who chose German in the settings before (the ini's language, as main.cpp reads it).
        Settings st = GetSettings();
        std::snprintf(st.language, sizeof(st.language), "%s", "de");
        SetSettings(st);
    }
    for (int motion = 0; motion < 3; motion++)
        for (int pages = 0; pages < 3; pages++) NewPlayer(motion, pages);

    // The Stars menu is open (Select while the sea shows) when the first box comes: the setup waits for it, then comes.
    s_marked = s_title = false; s_message.clear(); s_done_ = 0;
    for (int i = 0; i < 60; i++) Frame("LangSelect");
    for (int i = 0; i < 60; i++) Frame(Intro);
    s_stars = true; s_modal = 1;
    s_message = "saved";
    for (int i = 0; i < 60; i++) CHECK(Frame(Intro).ops == 0 && !SetupScreenUp());
    s_stars = false; s_modal = 0;
    Frame(Intro);
    CHECK(SetupScreenUp() && s_modal == 1);
    for (int i = 0; i < 60; i++) Frame(Intro);
    Press(KEY_START, Intro, 60);
    CHECK(s_done_ == 1 && !SetupScreenUp() && s_modal == 0);
    s_message.clear(); Frame(Intro);

    // A game somebody plays already, its messages and its scenes: nothing comes up without the title.
    s_marked = false; s_message = "hello";
    for (const char *scene : { "FieldRo", "Battle", Intro })
        for (int i = 0; i < 30; i++) CHECK(Frame(scene).ops == 0 && !SetupScreenUp());

    // The app's version number is off while the setup is up (its Next button lies there), and back with the title: over the title's
    // sky, over its Continue menu, and on the setup's own.
    for (int motion = 0; motion < 3; motion++)
        for (int menu = 0; menu < 2; menu++)
        {
            Look(UiStyle::AlolaEdge, motion);
            s_message.clear(); s_marked = true; s_title = true; s_continue = menu != 0;
            for (int i = 0; i < 30; i++)
            {
                const Seen s = Frame("");
                CHECK(s.sky && !(s.flags & UI::Record::ArtSetup) && ((s.flags & UI::Record::ArtMenu) != 0) == s_continue);
            }
            CHECK(SetupScreenOpen(false));
            for (int i = 0; i < 60; i++)
            {
                const Seen s = Frame("");
                CHECK(s.sky && (s.flags & UI::Record::ArtSetup) && (s.flags & UI::Record::ArtMenu));
            }
            s_held = KEY_START;
            for (int i = 0; i < 60; i++)
            {
                const bool up = s_hold;
                const Seen s = Frame("");
                CHECK(s.sky && ((s.flags & UI::Record::ArtSetup) != 0) == s_hold && (up || !s_hold));
            }
            CHECK(!s_hold);
            Press(0, "");
            // Without the title: the sky is the setup's.
            s_title = false;
            Frame("");
            CHECK(SetupScreenOpen(false));
            for (int i = 0; i < 60; i++)
            {
                const Seen s = Frame("");
                CHECK(!s.sky || (s.flags & UI::Record::ArtSetup));
                if (i > 30) CHECK(s.sky);
            }
            Press(KEY_START, "", 60);
            CHECK(!SetupScreenUp());
        }

    // The app goes away with something only tried out, or the page is skipped: what the player had is in use again, also a language
    // of their own, and only Skip counts as an answer.
    for (bool skip : { false, true })
        for (int page = 0; page < 3; page++)
        {
            Settings st = GetSettings();
            std::snprintf(st.language, sizeof(st.language), "%s", "ja");
            st.uiStyle = UiStyle::Current; st.gameFont = true; st.menuMotion = 2; st.reducedMotion = true;
            SetSettings(st);
            s_message.clear(); s_title = true; s_marked = false; s_continue = false; s_done_ = 0;
            CHECK(SetupScreenOpen(false));
            for (int i = 0; i < 200; i++) Frame("");
            for (int i = 0; i < page; i++) Press(KEY_A, "");
            CHECK((int)s_setup.View().page == page && std::string(GetSettings().language) == "ja");
            Press(page == 0 ? KEY_DDOWN : KEY_DUP, "", 2);
            const Settings tried = GetSettings();
            CHECK(std::string(tried.language) != "ja" || tried.uiStyle != UiStyle::Current || !tried.gameFont);
            const u32 flags = UI::Record::BlockForTest().hostFlags;
            if (skip) Press(KEY_START, "", 60);
            else { UI::Record::BlockForTest().hostFlags = 0; for (int i = 0; i < 5; i++) Frame(""); }
            const Settings after = GetSettings();
            CHECK(!SetupScreenUp() && std::string(after.language) == "ja" && after.uiStyle == UiStyle::Current && after.gameFont);
            CHECK(s_done_ == (skip ? 1 : 0));
            UI::Record::BlockForTest().hostFlags = flags;
            s_title = false; s_marked = true;
            for (int i = 0; i < 5; i++) Frame("");
        }

    std::printf("setup_screen_test: %d checks, %d failed\n", s_checks, s_failures);
    return s_failures ? 1 : 0;
}
