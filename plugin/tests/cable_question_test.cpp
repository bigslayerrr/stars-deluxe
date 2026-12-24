// The Link Cable's question ("What will Clamperl become?", Sources/LinkCable.cpp) in the three looks: what is drawn,
// the pad, taps. Its part of the file is cut out as it stands.
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

#include <3ds.h>
#include "PartyData.hpp"
#include "tap_host.hpp"
#include "online_battle_host.hpp"
#include "Lang.hpp"
#include "Screens/GameMessageStyled.hpp"
#include "Screens/LinkTimes.hpp"
#include "Screens/PlazaStyled.hpp"
#include "Screens/PromptTaps.hpp"
#include "Settings.hpp"
#include "UI/Device.hpp"
#include "UI/Layer.hpp"
#include "UI/Record.hpp"
#include "UI/SplitLayer.hpp"
#include "UI/Theme.hpp"

static std::vector<u8> s_pixels(400 * 240 * 3, 0);
static u32 s_pad = 0, s_captured = 0;
namespace CTRPluginFramework
{
    struct Utils { template <typename... A> static std::string Format(const char *f, A... a) { char b[256]; std::snprintf(b, sizeof(b), f, a...); return b; } };
    struct Color { Color(int, int, int) {} static Color White, Yellow; };
    Color Color::White(0, 0, 0), Color::Yellow(0, 0, 0);
}
namespace OneScreen
{
    // What the other pages drawn with it take (PlazaStyled.cpp, GameMessageStyled.cpp).
    const char *OnlineGuestState(GuestState) { return ""; }
    std::string OnlineGuestRank(const OnlineGuest &) { return std::string(); }
    std::string OnlineModeTitle(OnlineMode) { return std::string(); }
    void InputCaptureBegin(u32 keys, bool, bool, u32) { s_captured = keys; }
    void InputCaptureEnd(u32) { s_captured = 0; }
    u32 CaptureRealPressed(void) { const u32 now = s_pad; s_pad = 0; return now; }

    using namespace CTRPluginFramework;
    namespace T = UI::Theme;
    namespace
    {
        enum : u32 { Huntail = 367, Gorebyss = 368 };
        volatile bool s_askWanted = false;
        volatile u32 s_choice = 0;
        volatile u64 s_askSeen = 0;
        int s_cursor = 0;
        bool s_asking = false;
        u64 NowMs(void) { return osGetTime(); }
#include "build/cable_question.inc"
    // Where no app draws for the plugin it goes straight to the screen.
    struct CableScreen
    {
        bool IsTop = true;
        void DrawRect(int, int, int, int, Color) const {}
        void DrawSysfont(const std::string &, int, int, Color) const {}
    };
    UI::Surface SurfaceFromScreen(const CableScreen &) { return UI::Surface{ s_pixels.data(), 3, 400 * 3, UI::PixelFormat::BGR8, 400, 240 }; }
#define Screen CableScreen
#include "build/cable_question_draw.inc"
#undef Screen
}

using namespace OneScreen;
static int s_failures = 0, s_checks = 0;
#define CHECK(c) do { s_checks++; if (!(c)) { std::printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #c); s_failures++; } } while (0)

static void Look(UiStyle style, int motion = 0) { Settings st = GetSettings(); st.uiStyle = style; st.menuMotion = (u8)motion; st.reducedMotion = motion != 0; SetSettings(st); }
static void Frame(void)
{
    s_stubMs += 17;
    if (s_askWanted) s_askSeen = s_stubMs;      // the game waits
    std::string log;
    AskFrame(log);
    LinkCableOnScreen(CableScreen());
}
static void Play(int n) { for (int i = 0; i < n; i++) Frame(); }
static bool Draws(const std::string &what)
{
    for (const UI::Record::Slot &s : UI::Record::BlockForTest().slot)
        if (s.used != 0 && std::string((const char *)s.data, s.used).find(what) != std::string::npos) return true;
    return false;
}
static void Ask(void) { s_choice = 0; s_askWanted = true; }
static void Lift(const UI::Rect &r)
{
    s_fingerX = (float)r.x + (float)r.w / 2.f; s_fingerY = (float)r.y + (float)r.h / 2.f;
    s_finger = true; Play(3);
    CHECK(s_choice == 0);
    s_finger = false; Play(2);
}

int main()
{
    UI::Record::Init();
    UI::Record::BlockForTest().hostFlags = UI::Record::HostDraws | UI::Record::HostSlices | UI::Record::HostTouchSpansPicture;
    s_stubBusy = false;
    s_stubMs = 100000;
    for (int motion = 0; motion < 3; motion++)
        for (int look = 0; look < 3; look++)
        {
            Look(look == 0 ? UiStyle::Current : look == 1 ? UiStyle::AlolaEdge : UiStyle::Honeycomb, motion);
            // By the pad, in every look.
            for (u32 want : { (u32)Huntail, (u32)Gorebyss })
            {
                Ask();
                Play(30);
                CHECK(LinkCableAsking() && s_captured != 0 && Draws("What will Cl") && Draws("Hun") && Draws("Gor"));
                CHECK(Draws("bl_talk_list") == (look > 0) && Draws("hc_bl_talk_list") == (look == 2));
                if (want == Gorebyss) { s_pad = KEY_DRIGHT; Play(1); }
                s_pad = KEY_B; Play(1);
                CHECK(s_choice == 0);
                s_pad = KEY_A; Play(1);
                CHECK(s_choice == want && !LinkCableAsking() && s_captured == 0 && !LinkCableTakesTaps() && s_hiddenBy == 0);
            }
            // By taps, only in the new looks.
            for (int i = 0; i < 2; i++)
            {
                Ask();
                Play(40);
                CHECK(LinkCableTakesTaps() == (look > 0) && (s_hiddenBy != 0) == (look > 0));
                Lift(look > 0 ? s_plates[i] : UI::Rect{ 120, 122, 60, 20 });
                CHECK(s_choice == (look == 0 ? 0u : i == 0 ? (u32)Huntail : (u32)Gorebyss) && s_hiddenBy == 0);
                if (look == 0) { s_pad = KEY_A; Play(1); }
            }
            if (look == 0) continue;
            // The hint is A: what the cursor is on. A tap that is only just in time for the window is for nothing.
            Ask();
            Play(4);
            Lift(s_plates[0]);
            CHECK(s_choice == 0);
            s_pad = KEY_DRIGHT; Play(30);
            Lift(s_hits[0].r);
            CHECK(s_choice == Gorebyss);
            // The game stops asking (a second without a word): gone, and nothing keeps the touch screen.
            Ask();
            Play(30);
            s_askWanted = false;
            Play(2);
            CHECK(!LinkCableAsking() && s_captured == 0 && s_hiddenBy == 0 && s_plates.empty());
        }
    std::printf("cable_question_test: %d checks, %d failed\n", s_checks, s_failures);
    return s_failures != 0;
}
