// The host's touch block (main.cpp, cut as shipped): on from the first frame in which no screen of ours takes taps and the
// game's bottom screen isn't shown, off from the first frame in which one does. It was sent every sixth frame: for up to 0.2 s
// after a screen had closed, a second tap still reached the game's hidden touch screen.
// Also the touch our screens keep from the game themselves (CursorHideTouch, Cursor.cpp cut as shipped): the owners that hold it
// at a new scene (main.cpp's scene read, cut as shipped), but the few that don't belong to a scene, let go at the next scene read
// unless they have said so again since. One that went with its scene had kept the game's touch screen from it (Pokemon Refresh,
// the maps). They were let go at the scene read itself, until the screen said so again later in the frame; the game's thread
// reads the touch at any time, and a tap that began in between reached the new scene.
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>

#include "InputCapture.hpp"     // TouchSample

typedef uint8_t u8;
typedef uint32_t u32;

static int s_checks = 0, s_failures = 0;
#define CHECK(c) do { s_checks++; if (!(c)) { if (s_failures < 20) std::printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #c); s_failures++; } } while (0)

static const char *s_up = "";       // the screen that takes taps
static bool Up(const char *name) { return std::strcmp(s_up, name) == 0; }
static bool s_block = false;
static int s_sent = 0, s_textSpeed = 0;

#define SCREENS(X) X(BattleScreenTakesTaps) X(FieldChoiceTakesTaps) X(ShopTakesTaps) X(BattleTreeTakesTaps) X(LinkCableTakesTaps) \
    X(KisekaeTakesTaps) X(PanelHintTakesTaps) X(StarsMenuShowing) X(CutsceneSkipCoverWanted) X(PortraitPhotoTakesTaps) \
    X(DialogueTakesTaps) X(XMenuTakesTaps) X(PartyScreenTakesTaps) X(BagTakesTaps) X(SubScreenTakesTaps) X(MoveLearnTakesTaps) \
    X(TitleMenuTakesTaps) X(PokedexTakesTaps) X(DexSearchTakesTaps) X(BoxesTakesTaps) X(RotomPromptTakesTaps) X(KeyboardShown) X(SetupScreenUp)
#define MORE(X) X(OnlineBattleTakesTaps) X(OnlineTradeTakesTaps) X(OnlineFlowTakesTaps) X(OnlinePlazaTakesTaps)

namespace OneScreen
{
    enum class PanelMode { Off, Panel, Full };
    static PanelMode s_mode = PanelMode::Off;
    static PanelMode GetPanelMode(void) { return s_mode; }
    struct Settings { bool instantText = false, crystalOnix = true, whiteGengar = true, blueDragonite = true, purpleGarchomp = true, lavenderSlowpoke = true; };
    static Settings GetSettings(void) { return Settings(); }
    static int GameTextSpeed(void) { return 1; }
    namespace UI { namespace Record
    {
        static void SetTextSpeed(u8) { s_textSpeed++; }
        static void SetShinyLooks(bool, bool, bool, bool, bool) {}
        static void SetTouchBlock(bool block) { s_block = block; s_sent++; }
    } }
#define ONE(name) static bool name(void) { return Up(#name); }
    SCREENS(ONE)
    MORE(ONE)
#undef ONE
}

static void Frame(void)
{
    {
#include "build/touch_block.inc"
}

// Who keeps the touch from the game.
namespace OneScreen
{
    static volatile u32 s_hideMask = 0;
    static volatile bool s_hideHeld = false;
    static volatile u8 s_realTouching = 0;
#include "build/touch_hide.inc"
    static std::string s_sceneNow = "FieldRo";
    static std::string SceneModule(u32) { return s_sceneNow; }
}
// The owners that stay over a new scene, from their screens.
#include "build/touch_stays.inc"

// One read of the game's (the touch hook): what it sees of the finger.
static bool GameSees(bool finger, bool ours = false)     // `ours`: a tap of the plugin's own (CursorTap) in this read
{
    using namespace OneScreen;
    TouchSample out[1] = {};
    out[0].touching = finger || ours ? 1 : 0;
    s_realTouching = out[0].touching;     // the hook's, before the masks
    const s32 n = 1;
#include "build/touch_hide_read.inc"
    return out[0].touching != 0;
}

// main.cpp's scene read, once a frame. The L + R line and the Link Cable's question come before it in the frame, the screens'
// updates after it.
struct GameOffsets { u32 sceneManager = 0; };
struct Game { GameOffsets offsets; };
static Game s_gameHere;
static Game *const s_game = &s_gameHere;
static int s_sceneLogs = 0;
static void WriteLog(const std::string &, bool) { s_sceneLogs++; }
static void SceneRead(void)
{
    static u32 frames = 0;
    static std::string scene;
    frames++;
#include "build/touch_scene.inc"
}
static void NewScene(void)
{
    OneScreen::s_sceneNow = OneScreen::s_sceneNow == "FieldRo" ? "Box" : "FieldRo";
    SceneRead();
}

int main()
{
    static const char *const names[] = {
#define ONE(name) #name,
        SCREENS(ONE)
        MORE(ONE)
#undef ONE
    };
    for (const char *name : names)
        for (int phase = 0; phase < 30; phase++)       // whichever frame it closes in
        {
            s_up = ""; Frame();
            CHECK(s_block);
            s_up = name; Frame();
            CHECK(!s_block);
            s_up = ""; Frame();
            CHECK(s_block);
            for (int i = 0; i < phase; i++) Frame();
        }
    // The game's own bottom screen in the small window: its touches are the game's.
    OneScreen::s_mode = OneScreen::PanelMode::Full; Frame();
    CHECK(!s_block);
    OneScreen::s_mode = OneScreen::PanelMode::Off; Frame();
    CHECK(s_block);
    // Once a frame; the text speed as rarely as before.
    s_sent = s_textSpeed = 0;
    for (int i = 0; i < 300; i++) Frame();
    CHECK(s_sent == 300 && s_textSpeed == 10);

    // The owners that stay are the ones their screens have. The L + R line and the Link Cable's question say it every frame.
    const u32 stays = SetupOwner | StarsOwner | SkipOwner;
    CHECK(OneScreen::HideStays == stays);
    CHECK((stays & (LinkOwner | HintOwner)) == 0);
    SceneRead();
    s_sceneLogs = 0;
    // Every owner there is, left on by a screen that went with its scene: a frame later the next scene has the touch, but for
    // those that stay.
    for (u32 bit = 0; bit < 32; bit++)
    {
        const u32 owner = 1u << bit;
        const bool kept = (stays & owner) != 0;
        CHECK(GameSees(true)); GameSees(false);
        OneScreen::CursorHideTouch(owner, true);
        CHECK(!GameSees(true)); GameSees(false);
        // A tap of ours comes through, alone and with a finger down; the finger before and after it doesn't.
        CHECK(GameSees(false, true) && GameSees(false, true) && !GameSees(false));
        CHECK(!GameSees(true) && GameSees(true, true) && !GameSees(true)); GameSees(false);
        // The hiding ends in the middle of it, the finger still down: hidden until it is lifted.
        CHECK(!GameSees(true) && GameSees(true, true));
        OneScreen::CursorHideTouch(owner, false);
        CHECK(GameSees(true, true) && !GameSees(true) && !GameSees(false) && GameSees(true)); GameSees(false);
        OneScreen::CursorHideTouch(owner, true);
        SceneRead();                                    // the same scene: nothing lets go
        CHECK(!GameSees(true)); GameSees(false);
        NewScene();
        CHECK(!GameSees(true)); GameSees(false);        // the rest of the frame: a screen still up says so again in it
        SceneRead();                                    // the next frame's: it didn't
        CHECK(GameSees(true) == !kept); GameSees(false);
        SceneRead();
        CHECK(GameSees(true) == !kept); GameSees(false);
        OneScreen::CursorHideTouch(owner, false);
        CHECK(GameSees(true)); GameSees(false);
    }
    CHECK(s_sceneLogs == 32);
    // A finger that is down as the scene changes was for the old one: the game sees it from the next touch on.
    OneScreen::CursorHideTouch(64, true);
    GameSees(true);
    NewScene();
    SceneRead();                                        // 64 didn't say so again: let go with the finger down
    CHECK(!GameSees(true) && !GameSees(true));
    GameSees(false);
    CHECK(GameSees(true)); GameSees(false);
    // A screen that is still up says so again later in the same frame, before the game reads: nothing gets through.
    OneScreen::CursorHideTouch(16, true);
    NewScene();
    OneScreen::CursorHideTouch(16, true);
    CHECK(!GameSees(true)); GameSees(false);
    SceneRead();
    CHECK(!GameSees(true)); GameSees(false);
    OneScreen::CursorHideTouch(16, false);
    CHECK(GameSees(true)); GameSees(false);

    // A touch that begins after the scene read and before the screen says so again (the Party does, late in the frame): the
    // game's thread reads it in between, and sees nothing of it.
    OneScreen::CursorHideTouch(16, true);
    NewScene();
    CHECK(!GameSees(true));                             // it begins here
    CHECK(!GameSees(true));
    OneScreen::CursorHideTouch(16, true);               // the Party, later in the frame
    CHECK(!GameSees(true));
    GameSees(false);
    CHECK(!GameSees(true)); GameSees(false);            // and another, before the next frame's scene read
    SceneRead();
    CHECK(!GameSees(true)); GameSees(false);
    OneScreen::CursorHideTouch(16, false);
    CHECK(GameSees(true)); GameSees(false);

    // Of two owners up as the scene changes, the one that says so again keeps the touch; the one that went with its scene
    // (the Bag, 32) lets go at the next frame's scene read.
    OneScreen::CursorHideTouch(16, true);
    OneScreen::CursorHideTouch(32, true);
    NewScene();
    OneScreen::CursorHideTouch(16, true);
    CHECK((OneScreen::s_hideMask & 32) != 0);           // not before that read
    CHECK(!GameSees(true)); GameSees(false);
    SceneRead();
    CHECK((OneScreen::s_hideMask & 32) == 0 && (OneScreen::s_hideMask & 16) != 0);
    CHECK(!GameSees(true)); GameSees(false);
    OneScreen::CursorHideTouch(16, false);
    CHECK(OneScreen::s_hideMask == 0);
    CHECK(GameSees(true)); GameSees(false);

    // Owners that say so every frame never let go, not for one read of the game's: those before the scene read (the L + R
    // line, the Link Cable's question) and those after it (the Party, the sub-screens), over a new scene, two in a row, and
    // another a few frames on. A touch begins at every point the game's thread may read.
    {
        const u32 before = HintOwner | LinkOwner, after = 16 | 64, all = before | after;
        int dropped = 0;
        const auto read = [&](void)
        {
            if ((OneScreen::s_hideMask & all) != all || GameSees(true)) dropped++;
            GameSees(false);
        };
        OneScreen::CursorHideTouch(HintOwner, true);    // up from before
        OneScreen::CursorHideTouch(LinkOwner, true);
        OneScreen::CursorHideTouch(16, true);
        OneScreen::CursorHideTouch(64, true);
        for (int f = 0; f < 10; f++)
        {
            read();
            OneScreen::CursorHideTouch(HintOwner, true);
            read();
            OneScreen::CursorHideTouch(LinkOwner, true);
            read();
            if (f == 1 || f == 2 || f == 6) NewScene(); else SceneRead();
            read();
            OneScreen::CursorHideTouch(16, true);
            read();
            OneScreen::CursorHideTouch(64, true);
            read();
        }
        CHECK(dropped == 0);
        OneScreen::CursorHideTouch(HintOwner, false);
        OneScreen::CursorHideTouch(LinkOwner, false);
        OneScreen::CursorHideTouch(16, false);
        OneScreen::CursorHideTouch(64, false);
        CHECK(OneScreen::s_hideMask == 0);
        CHECK(GameSees(true)); GameSees(false);
    }
    std::printf("touch_block_test: %d checks, %d failed\n", s_checks, s_failures);
    return s_failures != 0;
}
