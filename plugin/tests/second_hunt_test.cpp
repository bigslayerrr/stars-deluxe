// Host tests for the second bug hunt.
//
// The screens read the game's memory, so they can't be built here whole. The lines that hold each
// bug are cut from the sources (cut.py) and run against small stand-ins: what runs is what ships.
// An argument runs one part: KEYS RESIZE TEAMS CABLE SUMMARY LEPPA TITLE JUMP NAMES SELL EGG.
#include "Buttons.hpp"
#include "Screens/AnswerTap.hpp"
#include "InputCapture.hpp"
#include "Lang.hpp"
#include "PartyData.hpp"
#include "Screens/PartyMenu.hpp"
#include "Screens/PromptTaps.hpp"
#include "Screens/TeamSelect.hpp"
#include "UI/Record.hpp"
#include "UI/ScreenBuffer.hpp"
#include "UI/Theme.hpp"
#include "Widescreen.hpp"

#include <atomic>
#include <3ds.h>
#include <CTRPluginFramework.hpp>
#include <cstdio>
#include <cstring>
#include <deque>
#include <map>
#include <string>
#include <vector>

namespace CTRPluginFramework
{
    enum Key : u32
    {
        A = KEY_A, B = KEY_B, Select = KEY_SELECT, Start = KEY_START, DPadRight = KEY_DRIGHT, DPadLeft = KEY_DLEFT,
        DPadUp = KEY_DUP, DPadDown = KEY_DDOWN, R = KEY_R, L = KEY_L, X = KEY_X, Y = KEY_Y,
        CPadRight = KEY_CPAD_RIGHT, CPadLeft = KEY_CPAD_LEFT, CPadUp = KEY_CPAD_UP, CPadDown = KEY_CPAD_DOWN,
    };
}
using namespace OneScreen;
using CTRPluginFramework::Key;

static int s_checks = 0, s_fail = 0;
#define CHECK(c) do { s_checks++; if (!(c)) { s_fail++; std::printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #c); } } while (0)

// The pad and the touch screen, and the one key capture every screen shares.
static u32 s_pressedNow = 0, s_heldNow = 0;
static bool s_touch = false;
static u32 s_tx = 0, s_ty = 0;
static bool s_actionRunning = false;
static std::vector<u32> s_gamePresses;       // what ButtonsPress gave the game
static int s_choiceCursor = -1, s_missPresses = 0;
namespace OneScreen
{
    u32 s_captureRequest = 0, s_captureLetGo = 0, s_captureHolder = 0;
    static bool s_modal = false, s_modalClosing = false, s_modalScope = false;    // the Stars menu's input modal (Buttons.cpp)
    static u32 s_modalSaved = 0;
#include "build/capture_buttons.inc"
    u32 CaptureRealPressed(void) { return s_pressedNow; }
    u32 CaptureRealHeld(void) { return s_heldNow; }
    bool GameLIsA(void) { return false; }
    bool CaptureRealTouch(u32 &x, u32 &y) { x = s_tx; y = s_ty; return s_touch; }
    void TouchToLayer(u32 x, u32 y, float &fx, float &fy) { fx = (float)x; fy = (float)y; }
    bool ActionRunning(void) { return s_actionRunning; }
    void ButtonsPress(u32 keys, u32) { s_gamePresses.push_back(keys); }
    // As FieldChoice.cpp, and the game's cursor follows, unless it misses the press.
    void PressAnswer(AnswerTap::Press press)
    {
        if (press == AnswerTap::Press::None) return;
        s_gamePresses.push_back(press == AnswerTap::Press::A ? KEY_A : press == AnswerTap::Press::Down ? KEY_DDOWN : KEY_DUP);
        if (press == AnswerTap::Press::A) return;
        if (s_missPresses > 0) s_missPresses--;
        else s_choiceCursor += press == AnswerTap::Press::Down ? 1 : -1;
    }
    static u32 s_hideOwners = 0;
    void CursorHideTouch(u32 owner, bool hide) { s_hideOwners = hide ? s_hideOwners | owner : s_hideOwners & ~owner; }
}
typedef std::vector<std::string> Log;
static u32 GameGets(u32 key) { return key & ~InputCaptureRequest(); }

// --- M1: the name keyboard reads buttons while a key's tap runs ---
namespace Keyb
{
    static const u32 CaptureKeys = 0xFFF;
    static bool s_capturing = false, s_touchMapped = false;
    static int s_read = 0;
    struct UI { struct Record { static bool HostTapsOnPicture(void) { return false; } }; };
    static void HandleInput(Log &) { if (CaptureRealPressed() & KEY_A) s_read++; }
    static void HandleTouch(Log &) {}
    static void RunQueue(u32, Log &) {}
    static void Frame(bool shown)
    {
        const u32 sceneManager = 0;
        Log log;
#include "build/keyboard_input.inc"
    }
    static void Test(void)
    {
        InputCaptureEnd();
        Frame(true);
        // Ten presses, one every 8 frames; each letter's tap takes 12 frames.
        int tap = 0;
        for (int f = 0; f < 80; f++)
        {
            s_pressedNow = f % 8 == 0 ? (u32)KEY_A : 0u;
            s_actionRunning = tap > 0;
            Frame(true);
            if (tap > 0) tap--;
            else if (s_pressedNow) tap = 12;
        }
        s_pressedNow = 0;
        s_actionRunning = false;
        CHECK(s_read == 10);
        Frame(false);
        CHECK(InputCaptureRequest() == 0);
    }
}


// --- M4: battle teams and Pokémon with one name ---
namespace Teams
{
    struct Pk7 { u16 species = 0; std::string nick; u8 gender = 0; bool shiny = false, isEgg = false; u8 altForm = 0; };
    struct Slot { Pk7 mon; };
    struct PartyState { bool valid = true; int count = 0; Slot slots[6]; };
    struct BoxStorage { bool valid = true; u32 layout = 0; };
    static PartyState s_party;
    static PartyState ReadParty(u32) { return s_party; }
    static BoxStorage ReadBoxStorage(void) { return BoxStorage(); }
    static Pk7 ReadBoxMon(const BoxStorage &, u32 box, u32 slot) { Pk7 m; m.species = (u16)(box * 30 + slot + 1); return m; }
    static const char *const Names[6] = { "Rain", "Sun", "Rain", "Sand", "Rain", "Snow" };
    struct Process
    {
        static bool Read16(u32 at, u16 &v)
        {
            at -= 4;
            if (at >= 0x4C4) { const u32 k = (at - 0x4C4) / 2, t = k / 6, i = k % 6; v = i < 2 ? (u16)(t << 8 | i) : 0xFFFF; return true; }
            const u32 k = (at - 0x440) / 2, t = k / 11, i = k % 11;
            v = i < std::strlen(Names[t]) ? (u8)Names[t][i] : 0;
            return true;
        }
    };
    using OneScreen::Utf16ToUtf8;
#include "build/tree_team.inc"
#include "build/tree_ring.inc"
    struct View { bool qr = false, unset = false; std::string team; int need = 0, index = 0; int count = 0; };
    struct RegulationView { std::string type, rule; };
    static struct { bool Link(void) { return false; } } s_link;
    static bool OnlineLastRules(RegulationView &) { return false; }
    static int TeamNeed(const std::string &) { return 6; }
    static std::string s_facility, s_ruleText;
    static std::vector<TeamSlot> s_ring;
    static u8 s_types[6] = {};
    static bool SpeciesTypes(u16 species, u8, u8 types[2]) { types[0] = (u8)(species % 18); return species != 999; }
    static void Show(int index)
    {
        const u32 sceneManager = 0;
        View now;
        now.team = s_ring[index].name;
#include "build/tree_read.inc"
    }
    // The pick screen's tiles against the team.
    static std::string Nick(const Pk7 &m) { return m.nick; }
    struct UI { struct Icons { static u16 Index(u16 species, u8, u8, bool) { return species; } }; };
    struct Tile { bool shown = false; std::string name; };
    struct Pick { struct { Tile tiles[6]; } v; u16 icon[6] = {}; bool shiny[6] = {}, egg[6] = {}; u8 gender[6] = {}, type[6] = {}; std::vector<int> order; };
    // The order of the picks has its own test (tree_styled_test).
    static struct { int seen = 0; template <class V> void Update(const V &) { seen++; } std::vector<int> Order(void) const { return { seen }; } } s_places;
    static Pick Tiles(const std::vector<std::string> &names)
    {
        Pick now;
        for (size_t i = 0; i < names.size(); i++) now.v.tiles[i] = Tile{ true, names[i] };
#include "build/tree_pick.inc"
        (void)wanted;
        return now;
    }
    static void Test(void)
    {
        s_party.count = 1;
        s_party.slots[0].mon.species = 999;
        s_ring = ReadRing(0);
        CHECK(s_ring.size() == 8);          // the QR card, the party, six teams
        for (int i = 1; i < (int)s_ring.size(); i++)
        {
            Show(i);
            if (i == 1) CHECK(s_count == 1 && s_mons[0].species == 999);
            else CHECK(s_count == 2 && s_mons[0].species == (i - 2) * 30 + 1);
            CHECK(s_types[0] == (i == 1 ? 0xFF : ((i - 2) * 30 + 1) % 18));     // no type known: none
        }
        // Two Pikachu, one shiny; in the team's order, then with a third tile in between.
        s_count = 3;
        s_mons[0] = Pk7{ 25, "Pikachu", 0, false }; s_mons[1] = Pk7{ 6, "Charizard", 0, false }; s_mons[2] = Pk7{ 26, "Pikachu", 1, true };
        s_types[0] = 12; s_types[1] = 9; s_types[2] = 13;
        Pick p = Tiles({ "Pikachu", "Charizard", "Pikachu" });
        CHECK(p.icon[0] == 25 && !p.shiny[0]);
        CHECK(p.icon[1] == 6);
        CHECK(p.icon[2] == 26 && p.shiny[2] && p.gender[2] == 1);
        CHECK(p.type[0] == 12 && p.type[1] == 9 && p.type[2] == 13 && p.order.size() == 1);
        // A different order: names still win, and each Pokémon is used once.
        p = Tiles({ "Charizard", "Pikachu", "Pikachu" });
        CHECK(p.icon[0] == 6 && p.icon[1] + p.icon[2] == 51 && p.icon[1] != p.icon[2]);
        CHECK(p.type[0] == 9 && p.type[1] == (p.icon[1] == 25 ? 12 : 13) && p.type[2] == (p.icon[2] == 25 ? 12 : 13));
        p = Tiles({ "Someone", "Charizard" });
        CHECK(p.icon[0] == 0 && p.icon[1] == 6);
    }
}

// --- M5: Clamperl's question over the Bag ---
namespace Cable
{
    static u64 NowMs(void) { return 0; }
    static bool s_asking = false;
    static bool s_askWanted = false;
    static u32 s_choice = 0;
    static volatile bool s_backedOut = false;
    static int s_cursor = 0;
    static u64 s_askSeen = 0;
    enum : u32 { Huntail = 367, Gorebyss = 368, ChoiceBack = 1 };
    static void HideCard(void) {}
    static int AskTaps(bool) { return -1; }
    static const u32 KeyLeft = KEY_DLEFT, KeyRight = KEY_DRIGHT;
    struct Utils { static std::string Format(const char *f, const char *) { return f; } };
    namespace   // the cut ends with this one's brace
    {
#include "build/cable_ask.inc"
    static bool LinkCableAsking(void) { return s_asking; }
    static const bool s_uses = LinkCableAsking();

    // The Bag's input block.
    static const u32 CaptureKeys = KEY_A | KEY_B | KEY_L | KEY_R;
    static bool s_capturing = false, s_takesTaps = false;
    static u32 s_pressedDuringFollow = 0;
    // The pocket change's held Left / Right (BagList.hpp BagTurn, the driver's Tab goal): no pocket changes here.
    enum class BagGoal : u8 { None, Tab };
    static struct { bool Following(void) { return false; } bool Walking(void) { return false; } bool Opening(void) { return false; } BagGoal Goal(void) { return BagGoal::None; } } s_driver;
    // A walk to a far row (B stops it): none here.
    [[maybe_unused]] static bool StopWalk(Log &) { return false; }
    // A B kept for the item menu (the row tap): none here.
    [[maybe_unused]] static void LateB(Log &) {}
    static struct { bool Active(void) const { return false; } } s_turn;
    // A Left / Right press while a pocket loads: no pocket changes here.
    [[maybe_unused]] static void TurnOn(u32, Log &) {}
    struct UI { struct Record { static bool HostTapsOnPicture(void) { return false; } }; };
    static int s_bagA = 0, s_bagB = 0;
    static void HandleInput(u32, Log &) { if (CaptureRealPressed() & KEY_A) s_bagA++; if (CaptureRealPressed() & KEY_B) s_bagB++; }
    [[maybe_unused]] static void FollowFinger(bool, Log &) {}
    static void Bag(bool interactive)
    {
        const u32 sceneManager = 0;
        const bool shown = true;
        Log log;
#include "build/bag_input.inc"
    }
    static void Frame(u32 pressed, bool bag = true)
    {
        s_pressedNow = pressed;
        s_stubMs += 17;
        std::string log;
        AskFrame(log);          // main.cpp's order: the question, then the Bag
        Bag(bag);
        s_pressedNow = 0;
    }
    static void Test(void)
    {
        (void)s_uses;
        InputCaptureEnd();
        Frame(0);
        Frame(KEY_A);
        CHECK(s_bagA == 1);             // the pick itself
        s_askWanted = true;
        Frame(0);
        for (int i = 0; i < 3; i++) Frame(KEY_DRIGHT);
        CHECK(s_asking);
        for (int i = 0; i < 30; i++) Frame(0);
        const u32 card = InputCaptureRequest();
        CHECK((card & KEY_START) != 0); // the card's capture, not the Bag's
        Frame(KEY_A);
        CHECK(!s_asking && s_choice == Gorebyss);
        CHECK(s_bagA == 1);             // the answer didn't reach the Bag
        Frame(0);
        CHECK(GameGets(KEY_A) == 0 && GameGets(KEY_START) != 0);     // the Bag has its keys again
        Frame(KEY_A);
        CHECK(s_bagA == 2);
        // B on the question is no B in the Bag either.
        s_choice = 0;
        s_askWanted = true;
        Frame(0);
        CHECK(s_asking);
        Frame(KEY_B);
        CHECK(!s_asking && s_choice == ChoiceBack && s_bagB == 0);
        Frame(0);
        Frame(KEY_B);
        CHECK(s_bagB == 1);
        Frame(0, false);
        CHECK(InputCaptureRequest() == 0);
    }
}

// --- Small: each summary opens on its first page ---
namespace Summary
{
    static const std::string SceneStatus = "PokeStatus";
    static bool s_summaryHidden = false, s_summaryJudge = false, s_fromParty = false, s_foreign = true;
    static u32 StatusShownParam(u32) { return 1; }
    static bool Frame(const std::string &scene)
    {
        const u32 sceneManager = 0;
#include "build/summary_open.inc"
        return inStatus;
    }
    static void Test(void)
    {
        CHECK(Frame(SceneStatus));
        s_summaryHidden = true;                 // Y on a summary opened from the PC
        s_summaryJudge = true;
        CHECK(Frame(SceneStatus) && s_summaryHidden);   // it stays while that one is open
        CHECK(!Frame("Box"));
        CHECK(Frame(SceneStatus) && !s_summaryHidden && !s_summaryJudge);
    }
}

namespace Leppa
{
#include "build/asks_move.inc"
    static void Test(void)
    {
        for (int item : { 38, 39, 51, 53, 154 }) CHECK(AsksForMove((u16)item));
        for (int item : { 17, 40, 41, 50, 149, 153, 155, 328 }) CHECK(!AsksForMove((u16)item));   // potion, Elixirs, berries, a TM
    }
}

// --- Small: "keep the next cable" ends at the title ---
namespace Title
{
    static u64 s_keepUntil = 0;
    static bool s_ready = true, s_asking = false;
    static std::string s_scene;
    static std::string SceneModule(u32) { return s_scene; }
#include "build/cable_frame.inc"
        (void)sceneManager;
        return log;
    }
    static void Test(void)
    {
        (void)s_asking;
        (void)SceneModule(0);
        for (const char *scene : { "Bag", "", "Evolution", "FieldRo" })
        {
            s_keepUntil = 5;
            s_scene = scene;
            LinkCableFrame(0);
            CHECK(s_keepUntil == 5);
        }
        s_scene = "TitleMenu";
        LinkCableFrame(0);
        CHECK(s_keepUntil == 0);
    }
}

// --- Small: the way to a box chosen in the PC's picker ---
namespace Jump
{
    enum { BoxNavUp = 1, BoxNavDown = 2, BoxNavLeft = 4, BoxNavRight = 8 };
    static const u32 CaptureKeys = Key::A | Key::L | Key::R | Key::X | Key::Y;
    static struct { bool picker = false; int jumpTo = -1; std::string busy; } s_view;
    static struct { u32 realCursor = 1; } s_game;
    static u32 s_navMask = 0, s_navTarget = ~0u;
    static bool s_jumpKeys = false, s_yield = false, s_details = false;
    static int s_teamSeen = 0;
    static u32 NavKeys(u32 dirs) { return dirs ? (u32)(KEY_DUP | KEY_DDOWN | KEY_DLEFT | KEY_DRIGHT) : 0u; }
#include "build/boxes_nav.inc"
    static void Scene(bool inBox)
    {
#include "build/boxes_scene.inc"
    }
    static void Test(void)
    {
        (void)s_jumpKeys;
        InputCaptureEnd();
        InputCaptureBegin(CaptureKeys, false, false);
        NavCapture();
        CHECK(GameGets(KEY_B) != 0);        // at rest B is the game's: it leaves the PC
        s_view.jumpTo = 7;
        NavCapture();
        CHECK(GameGets(KEY_B) == 0);
        s_view.busy = "turning";
        NavCapture();
        CHECK(GameGets(KEY_B) == 0);
        s_view.busy.clear();
        s_view.jumpTo = -1;
        s_game.realCursor = 0;              // even if the box's cursor isn't readable right then
        NavCapture();
        CHECK(GameGets(KEY_B) != 0);
        s_view.jumpTo = 7;
        Scene(true);
        CHECK(s_view.jumpTo == 7);
        Scene(false);
        CHECK(s_view.jumpTo == -1);
        InputCaptureEnd();
    }
}

namespace Names
{
    static std::map<u16, std::string> s_names;
    static std::string s_game;
    static std::string ItemName(u16) { return s_game; }
#include "build/bag_name.inc"
    static void Test(void)
    {
        CHECK(Name(17).empty());
        s_game = "Potion";
        CHECK(Name(17) == "Potion");
        s_game.clear();
        CHECK(Name(17) == "Potion");        // kept once read
    }
}

// --- Small: the sell card takes taps ---
static bool s_sellCounter = false;
static std::string s_question, s_amount, s_total, s_line1;
static std::vector<std::string> s_choices;
namespace OneScreen
{
    bool BagSellCounterActive(void) { return s_sellCounter; }
}
namespace OneScreen
{
    bool SellCounterText(std::string &q, std::string &a, std::string &t) { q = s_question; a = s_amount; t = s_total; return !a.empty(); }
    bool SellMessage(std::string &a, std::string &b) { a = s_line1; b.clear(); return !a.empty(); }
    bool FieldChoices(std::vector<std::string> &labels, int &cursor) { labels = s_choices; cursor = s_choiceCursor; return !labels.empty(); }
    // As FieldChoice.cpp hands the shop its list; no list is held here.
    bool FieldChoiceNow(std::vector<std::string> &labels, int &cursor, bool &above, bool &below, bool &held)
    { labels = s_choices; cursor = s_choiceCursor; above = below = held = false; return !labels.empty(); }
    bool ShopScreenText(ShopText &) { return false; }
    void SetShopHidden(bool) {}
    bool DialogueDrawn(void) { return false; }
    bool FieldChoiceDrawn(void) { return false; }
    UI::Surface SurfaceFromScreen(const CTRPluginFramework::Screen &) { return UI::Surface(); }
    // Drawing needs the console's buffer; only the taps are run here.
    u8 *UI::ScreenBuffer::Borrow(const char *, bool &) { return nullptr; }
    void UI::ScreenBuffer::GiveBack(const char *) {}
}
#include "../Sources/Screens/ShopScreen.cpp"
namespace Sell_
{
    static u32 Tap(int x, int y)            // the keys one tap gives the game, in order (packed)
    {
        s_gamePresses.clear();
        s_tx = (u32)x; s_ty = (u32)y;
        SellUpdate(SceneBag);
        s_stubMs += 500;                    // not in a hurry: a question has to stand 400 ms
        s_touch = true;
        for (int i = 0; i < 4; i++) SellUpdate(SceneBag);
        s_touch = false;
        for (int i = 0; i < 60; i++) SellUpdate(SceneBag);
        return s_gamePresses.empty() ? 0 : s_gamePresses.back();
    }
    static void Test(void)
    {
        UI::Record::BlockForTest().hostFlags = UI::Record::HostDraws | UI::Record::HostTouchSpansPicture;
        s_sellCounter = true;
        s_question = "How many would you like to sell?"; s_amount = "x001"; s_total = "150";
        CHECK(Tap(200, 90) == KEY_DUP && s_gamePresses.size() == 1);
        CHECK(Tap(200, 160) == KEY_DDOWN && s_gamePresses.size() == 1);
        CHECK(Tap(105, 120) == KEY_DLEFT);
        CHECK(Tap(300, 120) == KEY_DRIGHT);
        CHECK(Tap(350, 210) == KEY_B);
        CHECK(Tap(280, 210) == KEY_A);
        CHECK(Tap(60, 60) == 0);
        CHECK(ShopTakesTaps() && s_hideOwners != 0);    // and the game doesn't get the touch
        // The price question: a row is chosen, walking there first.
        s_amount.clear(); s_total.clear(); s_line1 = "I can offer you 150. Would that be OK?";
        s_choices = { "Yes", "No" };
        s_choiceCursor = 0;
        CHECK(Tap(200, 130) == KEY_A && s_gamePresses.size() == 1);
        CHECK(Tap(200, 160) == KEY_A && s_gamePresses.size() == 2 && s_gamePresses[0] == KEY_DDOWN);
        // The game misses the Down: it is pressed again, and A never goes out on "Yes".
        s_choiceCursor = 0;
        s_missPresses = 1;
        CHECK(Tap(200, 160) == KEY_A && s_gamePresses.size() == 3 && s_gamePresses[1] == KEY_DDOWN && s_choiceCursor == 1);
        CHECK(Tap(40, 130) == 0);
        // The receipt: a tap goes on.
        s_choices.clear();
        CHECK(Tap(200, 100) == KEY_A && s_gamePresses.size() == 1);
        s_sellCounter = false;
        for (int i = 0; i < 20; i++) SellUpdate(SceneBag);
        CHECK(!ShopTakesTaps() && s_hideOwners == 0);
    }
}

namespace Egg
{
    template <class F> static auto Entries(F f, int) -> decltype(f(true, 6, true)) { return f(true, 6, true); }
    template <class F> static auto Entries(F f, long) -> decltype(f(true, 6)) { return f(true, 6); }
    static void Test(void)
    {
        const std::vector<PartyMenuItem> e = Entries([](auto... a) -> decltype(PartyMenuEntries(a...)) { return PartyMenuEntries(a...); }, 0);
        CHECK(e == (std::vector<PartyMenuItem>{ PartyMenuItem::Summary, PartyMenuItem::Move, PartyMenuItem::Cancel }));
        CHECK(PartyMenuEntries(true, 6).size() == 6);
    }
}

int main(int argc, char **argv)
{
    const struct { const char *name; void (*run)(void); } parts[] = {
        { "KEYS", Keyb::Test },
        { "TEAMS", Teams::Test }, { "CABLE", Cable::Test },
        { "SUMMARY", Summary::Test }, { "LEPPA", Leppa::Test }, { "TITLE", Title::Test }, { "JUMP", Jump::Test },
        { "NAMES", Names::Test }, { "SELL", Sell_::Test }, { "EGG", Egg::Test },
    };
    for (const auto &p : parts)
    {
        if (argc > 1 && std::strcmp(argv[1], p.name) != 0) continue;
        const int c = s_checks, f = s_fail;
        p.run();
        std::printf("%-8s %3d checks, %d failed\n", p.name, s_checks - c, s_fail - f);
    }
    std::printf("second_hunt_test: %d checks, %d failed\n", s_checks, s_fail);
    return s_fail ? 1 : 0;
}
