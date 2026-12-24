// Host test: every battle piece, choice list and text box of Alola Edge and Hau'oli
// Honeycomb through a real UI::Layer, as the game sets it up, on every shape of picture. A layer whose box
// leaves the 400 x 240 px refuses it and draws nothing; the pieces' own tests record without a layer.
#include "Screens/BattleMenu.hpp"
#include "Screens/BattlePanelStyled.hpp"
#include "Screens/CaughtStyled.hpp"
#include "Screens/ChoiceStyled.hpp"
#include "Screens/GameHelperStyled.hpp"
#include "Screens/LevelUpStyled.hpp"
#include "Screens/MapStyled.hpp"
#include "Screens/MoveInfoStyled.hpp"
#include "Screens/MoveLearnStyled.hpp"
#include "Screens/StripStyled.hpp"
#include "Screens/TalkStyled.hpp"
#include "UI/Design.hpp"
#include "UI/Layer.hpp"
#include "UI/Record.hpp"

#include <cstdio>
#include <functional>
#include <string>
#include <vector>

using namespace OneScreen;
using namespace OneScreen::UI;
using namespace OneScreen::Screens;

static int s_checks = 0, s_fail = 0;
#define CHECK(c) do { s_checks++; if (!(c)) { s_fail++; std::printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #c); } } while (0)

static std::vector<u8> s_pixels(400 * 240 * 3);
static Surface Frame(void) { return Surface{ s_pixels.data(), 3, 400 * 3, PixelFormat::BGR8, 400, 240 }; }

// Draws into a layer with this box; how many bytes the host gets, 0 when the layer refuses the box.
static u32 Through(const Rect &box, const std::function<void(Canvas &)> &draw)
{
    static Layer layer;
    if (!layer.Setup(Frame(), box, 0, nullptr, 0)) return 0;
    const int slot = Record::Begin(&layer, box, 0);     // the layer's own slot (Begin gives it the same one)
    Canvas c = layer.Begin();
    draw(c);
    layer.Present(Frame());
    const u32 used = slot >= 0 ? (u32)Record::BlockForTest().slot[slot].used : 0;
    layer.Hide();
    return used;
}

int main(void)
{
    Record::Init();
    Record::BlockForTest().hostFlags = Record::HostDraws | Record::HostSlices;
    CHECK(Record::HostActive());
    CHECK(Through(Rect{ -1, 0, 100, 100 }, [](Canvas &c) { c.FillRect(Rect{ 0, 0, 9, 9 }, Rgb(1, 1, 1)); }) > 0);    // clipped to the screen (Layer::Setup), not refused

    ChoiceView list, yes;
    list.labels = { "Buy", "Sell", "No thanks!" }; list.cursor = 0;
    yes = list; yes.shop = true;
    for (float shape : { 4.f / 3.f, 1.6f, 5.f / 3.f, 16.f / 9.f, 2.f, 19.5f / 9.f, 21.f / 9.f, 32.f / 9.f })
        for (int honey = 0; honey < 2; honey++)
        {
            Design::SetPictureAspect(shape);
            const auto piece = [&](const char *name, const Rect &box, const std::function<void(Canvas &)> &draw) {
                const Rect whole{ 0, 0, 400, 240 };
                const u32 got = Through(box, draw), all = Through(whole, draw);
                const bool ok = all > 80 && got == all && box.x >= 0 && box.Right() <= 400 && box.y >= 0 && box.Bottom() <= 240;
                if (!ok) std::printf("  %s, %s, %.2f: box %d..%d, %d..%d, %u of %u bytes\n", name, honey ? "honeycomb" : "edge", shape, (int)box.x, (int)box.Right(), (int)box.y, (int)box.Bottom(), (unsigned)got, (unsigned)all);
                CHECK(ok);
            };
            piece("choice list", ChoiceBox(false), [&](Canvas &c) { DrawChoices(c, list, honey, ChoiceClock()); });
            piece("shop's yes / no", ChoiceBox(true), [&](Canvas &c) { DrawChoices(c, yes, honey, ChoiceClock()); });
            piece("money window", MoneyWindowBox(), [&](Canvas &c) { DrawMoneyWindow(c, "12,850", honey); });
            StripView strip;
            for (Strip w : { Strip::Own, Strip::Own2, Strip::Foe, Strip::Foe2, Strip::Royal })
                piece("strip", StripBox(w), [&](Canvas &c) { DrawStrip(c, w, strip, honey, StripClock()); });
            piece("caught", CaughtBox(), [&](Canvas &c) { DrawCaught(c, CaughtView(), honey, CaughtClock()); });
            piece("level up", LevelUpBox(honey), [&](Canvas &c) { DrawLevelUp(c, LevelUpView(), honey, LevelUpClock()); });
            for (GameHelper g : { GameHelper::Screen, GameHelper::Question, GameHelper::Asks, GameHelper::Caught })
                piece("game helper", GameHelperBox(g), [&](Canvas &c) { DrawGameHelper(c, g, "Select", honey, 1.f, GameHelperClock()); });
            // The map's panel: its middle is the picture's at every shape.
            const Rect map = MapStyledBox();
            const auto panel = [&](Canvas &c) { DrawMapStyled(c, MapView(), honey); };
            CHECK(Through(map, panel) > 0 && Through(map, panel) == Through(Rect{ 0, 0, 400, 240 }, panel));
            CHECK(map.w < 360 && map.y == 0 && map.h == 240);
            piece("flying map", FlyingMapStyledBox(), [&](Canvas &c) { DrawFlyingMapStyled(c, honey); });
            // Without a drawing of their own here: the box alone.
            const auto takes = [&](const Rect &box) { static Layer l; const bool ok = l.Setup(Frame(), box, 0, nullptr, 0); l.Hide(); return ok; };
            CHECK(takes(MoveInfoBox(honey)));
            CHECK(takes(TalkBox(false)) && takes(TalkBox(true)));
            for (float scale : { 1.f, 0.8f, 0.65f })
            {
                CHECK(takes(BattlePanelBox(scale)));
                for (LearnPage p : { LearnPage::Choose, LearnPage::Confirm, LearnPage::Working, LearnPage::Done })
                    CHECK(takes(MoveLearnBox(p, false, honey, scale)) && takes(MoveLearnBox(p, true, honey, scale)));
            }
        }
    std::printf("layer boxes: %d checks, %d failed\n", s_checks, s_fail);
    return s_fail != 0;
}
