// Windows on a wide monitor (host flag 128 without 16): Options offers Screen Shape, while everything
// that asks "is this a phone?" (flag 16) stays as it was on a PC.
#include "SettingsMenu.hpp"
#include "UI/Record.hpp"
#include <cstdio>
#include <cstdlib>

using namespace OneScreen;

static int s_checks = 0;
static void Check(bool ok, const char *what)
{
    s_checks++;
    if (ok) return;
    std::printf("FAIL %s\n", what);
    std::exit(1);
}

static bool ShapeRow(void)
{
    for (int tab = 0; tab < (int)SettingsMenu::Tab::Count; tab++)
        for (const auto &item : SettingsMenu::Items(SettingsMenu::Menu::Options, (SettingsMenu::Tab)tab, UI::Record::HostOffersShape()))
            if (item.row == SettingsMenu::Row::Shape) return true;
    return false;
}

int main(void)
{
    namespace R = UI::Record;
    const uint32_t pc = R::HostDraws | R::HostWatchesCommands | R::HostTouchSpansPicture | R::HostSlices | R::HostFlyingMap;
    auto &flags = R::BlockForTest().hostFlags;
    flags = pc;
    Check(!R::HostOffersShape() && !ShapeRow(), "PC, 16:9 monitor: no Screen Shape");
    flags = pc | R::HostWideFlag;
    Check(R::HostOffersShape() && ShapeRow(), "PC, wide monitor: Screen Shape");
    Check(!R::HostFollowsAspect(), "PC, wide monitor: still not a phone (a click talks to Rotom anywhere)");
    Check(!(R::HostFollowsAspect() && R::HostWide()), "PC, wide monitor: the setup's phone picture doesn't come up");
    flags = pc | R::HostAspectFlag;
    Check(R::HostOffersShape() && ShapeRow(), "phone, 16:9 screen: Screen Shape as before");
    flags = pc | R::HostAspectFlag | R::HostWideFlag;
    Check(R::HostFollowsAspect() && R::HostWide() && ShapeRow(), "wide phone: as before");
    std::printf("win_shape_test: %d checks passed\n", s_checks);
    return 0;
}
