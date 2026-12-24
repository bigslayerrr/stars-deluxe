// "Stop skipping" on the cover over a skipped cut-scene, by tap. Screens/SkipHint.cpp runs whole.
#include "taps_host.hpp"

#include "CutsceneSkip.hpp"
#include "Screens/Dialogue.hpp"

#include "../Sources/Screens/SkipHint.cpp"

static bool s_skips = false;
namespace OneScreen
{
    CutsceneSkipView CutsceneSkipHint(void) { CutsceneSkipView v; v.show = s_skips; v.engaged = v.skipping = s_skips; v.stopAgeMs = ~0u; v.lines = 12; v.scenes = 1; return v; }
    bool CutsceneSkipCoverWanted(void) { return s_skips; }
    bool ShopUp(void) { return false; }
    bool NoticeShowing(void) { return false; }
    bool XMenuShownNow(void) { return false; }
}
using namespace OneScreen;

static int s_stops = 0;
static void Frame(void) { s_stubMs += 17; s_stops += SkipStopTapped(); SkipHintOnScreen(CTRPluginFramework::Screen()); }
static void Play(int n) { for (int i = 0; i < n; i++) Frame(); }
static bool Chip(void) { for (const TapSheet &half : s_tapSheet) for (const auto &h : half.hints) if (h.button == Btn::B) { To(h.r); return true; } return false; }

int main()
{
    // The hint's look follows the UI Style (Honeycomb's own, else Edge's); a typed "skip tune style" overrides it.
    CHECK(CutsceneSkipLook(true, -1) == 1 && CutsceneSkipLook(false, -1) == 0);
    CHECK(CutsceneSkipLook(true, 0) == 0 && CutsceneSkipLook(false, 1) == 1);
    UI::Record::Init();
    HostFlags(Touching);
    s_stubBusy = false;
    s_stubMs = 100000;
    for (int motion = 0; motion < 3; motion++)
        for (int look = 0; look < 3; look++)
        {
            Look(look, motion);
            s_skips = false; Play(120);
            CHECK(!Chip() && s_hiddenBy == 0);
            s_skips = true; Play(120);
            CHECK(Chip() && s_hiddenBy == 1u << 25);
            s_stops = 0;
            s_finger = true; Play(40); s_finger = false; Play(30);
            CHECK(s_stops == 1 && s_pressed.empty());       // the game gets no B
            s_fx = 200.f; s_fy = 60.f; s_finger = true; Play(3); s_finger = false; Play(30);
            CHECK(s_stops == 1);
            HostFlags(UI::Record::HostDraws | UI::Record::HostSlices); Chip(); s_finger = true; Play(3); s_finger = false; Play(3);
            CHECK(s_stops == 1 && s_hiddenBy == 0); HostFlags(Touching);
            s_skips = false; Play(120);
            CHECK(!Chip() && s_hiddenBy == 0);
        }
    std::printf("skip_cover_taps_test: %d checks, %d failed\n", s_checks, s_failures);
    return s_failures != 0;
}
