// Host test (a fix on the host side): the host has 8 layer slots. A layer that
// gets none draws nothing instead of clearing memory it doesn't have, and the battle's question flag
// gives its slot back when the battle's other layers do (the shipped lines of BattleScreen.cpp).
#include "UI/Layer.hpp"
#include "UI/Record.hpp"

#include <cstdio>
#include <string>
#include <sys/wait.h>
#include <unistd.h>
#include <vector>

using namespace OneScreen;
using namespace OneScreen::UI;

static int s_checks = 0, s_fail = 0;
#define CHECK(c) do { s_checks++; if (!(c)) { s_fail++; std::printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #c); } } while (0)

static std::vector<u8> s_pixels(400 * 240 * 3);
static Surface Frame(void) { return Surface{ s_pixels.data(), 3, 400 * 3, PixelFormat::BGR8, 400, 240 }; }

// `count` layers without a buffer up at once, as Notice, the Stars menu, the plates and the message flag are.
static int DrawLayers(int count)
{
    static Layer layers[16];
    int shown = 0;
    for (int i = 0; i < count; i++)
    {
        layers[i].Setup(Frame(), Rect{ 10, 10, 120, 40 }, 0, nullptr, 0);
        Canvas c = layers[i].Begin();
        c.FillRect(Rect{ 12, 12, 100, 20 }, Rgb(255, 0, 0));
        c.FillRoundRect(Rect{ 12, 12, 100, 20 }, 6, Rgb(255, 0, 0));
        c.Line(12, 12, 40, 30, 2.f, Rgb(255, 0, 0));
        layers[i].Present(Frame());
        shown++;
    }
    for (int i = 0; i < count; i++) layers[i].Hide();
    return shown;
}

static bool s_memory = false;
namespace OneScreen { namespace UI { namespace Fake {
    static u8 *Borrow(int, bool &fresh) { fresh = false; return s_memory ? s_pixels.data() : nullptr; }
    static void GiveBack(int) {}
} } }
struct FakeLayer { int hides = 0; void Hide(void) { hides++; } };
struct Shown { int menu, info, flag; };
static Shown Leave(bool s_visible, bool memory)
{
    FakeLayer s_layer, s_infoLayer, s_flagLayer;
    // What the lines may touch.
    Rect s_flagArea{ 1, 1, 1, 1 };
    std::string s_flagKey = "x";
    static const int Owner = 0;
    s_memory = memory;
    const int screen = 0, learnDrew = 0;
    const auto SurfaceFromScreen = [](int) { return 0; };
    const auto PresentPlates = [](int) {};
    const auto run = [&]() -> int {
#define ScreenBuffer Fake
#include "build/battle_layers.inc"
#undef ScreenBuffer
        (void)infoDrew;
        return pixels != nullptr;
    };
    run();
    (void)s_flagArea; (void)s_flagKey; (void)learnDrew; (void)screen;
    return { s_layer.hides, s_infoLayer.hides, s_flagLayer.hides };
}

int main(void)
{
    Record::BlockForTest().hostFlags = Record::HostDraws | Record::HostSlices;
    for (int count = 6; count <= 12; count++)
    {
        std::fflush(stdout);
        const pid_t child = fork();
        if (child == 0) { Record::Init(); _exit(DrawLayers(count) == count ? 0 : 1); }
        int status = 0;
        waitpid(child, &status, 0);
        if (WIFSIGNALED(status)) std::printf("  %d layers at once: signal %d\n", count, WTERMSIG(status));
        CHECK(WIFEXITED(status) && WEXITSTATUS(status) == 0);
    }
    for (int i = 0; i < 2; i++)
    {
        const Shown s = Leave(i == 1, false);   // the battle's pages are gone / no memory for them
        CHECK(s.menu == 1 && s.info == 1);
        CHECK(s.flag == 1);
    }
    std::printf("layer_slots_test: %d checks, %d failed\n", s_checks, s_fail);
    return s_fail != 0 ? 1 : 0;
}
