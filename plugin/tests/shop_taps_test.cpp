// The Poké Mart's "B Back" for taps. Screens/ShopScreen.cpp runs whole.
#include "taps_host.hpp"

#include "Screens/Bag.hpp"
#include "Screens/Boxes.hpp"
#include "Screens/Dialogue.hpp"
#include "Widescreen.hpp"

#include "../Sources/Screens/ShopScreen.cpp"

static OneScreen::ShopText s_game;
static bool s_there = true, s_asking = false;
namespace OneScreen
{
    bool BagSellCounterActive(void) { return false; }
    bool SellCounterText(std::string &, std::string &, std::string &) { return false; }
    bool SellMessage(std::string &, std::string &) { return false; }
    bool FieldChoices(std::vector<std::string> &labels, int &) { labels.clear(); return false; }
    bool FieldChoiceNow(std::vector<std::string> &, int &, bool &, bool &, bool &) { return s_asking; }
    bool FieldChoiceDrawn(void) { return s_asking; }
    bool DialogueDrawn(void) { return false; }
    bool ShopScreenText(ShopText &out) { out = s_game; return s_there; }
    void SetShopHidden(bool) {}
    void PressAnswer(AnswerTap::Press) {}
}
using namespace OneScreen;

static void Frame(void) { s_stubMs += 17; ShopUpdate(SceneField); ShopOnScreen(CTRPluginFramework::Screen()); }
static void Play(int n) { for (int i = 0; i < n; i++) Frame(); }
static bool Back(void) { for (const auto &h : s_back.hints) if (h.button == Btn::B) { To(h.r); return true; } return false; }

int main()
{
    UI::Record::Init();
    HostFlags(Touching);
    s_stubBusy = false;
    s_stubMs = 100000;
    for (int motion = 0; motion < 3; motion++)
        for (int look = 0; look < 3; look++)
        {
            Look(look, motion);
            s_there = true; s_asking = false;
            s_game = ShopText();
            for (int i = 0; i < 7; i++) { s_game.names[i] = "Potion " + std::to_string(i); s_game.prices[i] = "300"; s_game.rowY[i] = 100.f - 20.f * (float)i; }
            s_game.cursorY = s_game.rowY[0]; s_game.money = "12,345"; s_game.inBag = "3"; s_game.description = "Restores the HP of a Pokemon by 20.";
            Play(60);
            CHECK(ShopTakesTaps() && Back());
            // The list: once, however long the finger stays and however fast it comes back; nothing under it answers instead.
            s_pressed.clear();
            s_finger = true; Play(60); s_finger = false; Play(30);
            CHECK(s_pressed == std::vector<u32>{ KEY_B });
            s_pressed.clear();
            s_finger = true; Play(3); s_finger = false; Play(3); s_finger = true; Play(3); s_finger = false; Play(40);
            CHECK(s_pressed == std::vector<u32>{ KEY_B });
            // The counter.
            s_game.amount = "x001"; s_game.total = "300"; Play(60);
            s_pressed.clear();
            CHECK(Back());
            s_finger = true; Play(3); s_finger = false; Play(40);
            CHECK(s_pressed == std::vector<u32>{ KEY_B });
            // Not beside Yes / No, nor where the finger isn't on the picture; and gone with the shop.
            s_asking = true; Play(3); CHECK(!Back()); s_asking = false; Play(3); CHECK(Back());
            HostFlags(UI::Record::HostDraws | UI::Record::HostSlices); Play(3); CHECK(!Back()); HostFlags(Touching); Play(30); CHECK(Back());
            // It touches no row, no money and nothing of the counter: a tap there still does what it did.
            const UI::Rect at = s_back.hints.front().r;
            const UI::Rect list = look == 0 ? ListArea : Screens::ShopPageBox();
            CHECK(at.Right() <= list.x);
            s_there = false; Play(30); CHECK(!Back() && !ShopTakesTaps() && s_hiddenBy == 0);
        }
    std::printf("shop_taps_test: %d checks, %d failed\n", s_checks, s_failures);
    return s_failures != 0;
}
