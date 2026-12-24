// Host tests for the pure parts of the online screens (Screens/OnlineBattle.hpp, OnlineTrade.hpp):
// the link flow, the level rule, pick order labels, name filtering and the trade evolution table.

#include <cstdio>
#include <string>

#include "Screens/OnlineTrade.hpp"
#include "UI/Design.hpp"

using namespace OneScreen;
using namespace OneScreen::TradeIds;

static int s_failures = 0;

#define CHECK(cond) \
    do { if (!(cond)) { std::printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); s_failures++; } } while (0)

static void TestLinkFlow(void)
{
    LinkFlow f;
    CHECK(!f.Link());
    f.Scene("FieldRo");
    CHECK(!f.Link());
    f.Scene("NBR");
    CHECK(f.Link());
    f.Scene("RegulationSelect");
    f.Scene("main:006481A0");
    f.Scene("Battle");
    CHECK(f.Link());
    f.Scene("NBR");
    CHECK(f.Link());
    f.Scene("FieldRo");
    CHECK(!f.Link());
    // The Battle Tree passes the field, never NBR.
    f.Scene("RegulationSelect");
    CHECK(!f.Link());
}

static void TestLevelRule(void)
{
    LinkLevelRule r = ParseLevelRule("Set all to Lv. 50");
    CHECK(r.cap == 50 && r.raise);
    CHECK(LinkBattleLevel(20, r) == 50);
    CHECK(LinkBattleLevel(70, r) == 50);
    r = ParseLevelRule("Lv. 50 and below");
    CHECK(r.cap == 50 && !r.raise);
    CHECK(LinkBattleLevel(20, r) == 20);
    CHECK(LinkBattleLevel(70, r) == 50);
    r = ParseLevelRule("No restrictions");
    CHECK(r.cap == 0);
    CHECK(LinkBattleLevel(37, r) == 37);
}

static void TestPickOrder(void)
{
    CHECK(PickOrder("1st") == 1);
    CHECK(PickOrder("3rd") == 3);
    CHECK(PickOrder("Sixth") == 6);
    CHECK(PickOrder("") == 0);
    CHECK(PickOrder("Lead") == 0);
}

static void TestRealName(void)
{
    CHECK(RealName("Kai"));
    CHECK(RealName("..."));
    CHECK(!RealName(""));
    CHECK(!RealName("---"));
    CHECK(!RealName("???"));
    CHECK(!RealName("123456"));
    CHECK(!RealName("\xEF\xBC\x91\xEF\xBC\x92"));
    CHECK(!RealName("\xE3\x81\x82\xE3\x81\x82\xE3\x81\x82"));
}

static void TestTradeEvolution(void)
{
    // Plain trade evolutions.
    CHECK(TradeEvolution(Kadabra, 0, 0, 0).species == Alakazam);
    CHECK(TradeEvolution(Machoke, 0, 0, 0).species == Machamp);
    CHECK(TradeEvolution(Haunter, 0, 0, 0).species == Gengar);
    CHECK(TradeEvolution(Boldore, 0, 0, 0).species == Gigalith);
    CHECK(TradeEvolution(Gurdurr, 0, 0, 0).species == Conkeldurr);
    CHECK(TradeEvolution(Phantump, 0, 0, 0).species == Trevenant);
    // Forms kept: Alolan Graveler, Pumpkaboo's sizes.
    TradeEvo e = TradeEvolution(Graveler, 0, 0, 0);
    CHECK(e.species == Golem && e.form == 0);
    e = TradeEvolution(Graveler, 1, 0, 0);
    CHECK(e.species == Golem && e.form == 1);
    e = TradeEvolution(Pumpkaboo, 3, 0, 0);
    CHECK(e.species == Gourgeist && e.form == 3);
    // Held items.
    CHECK(TradeEvolution(Onix, 0, MetalCoat, 0).species == Steelix);
    CHECK(TradeEvolution(Onix, 0, 0, 0).species == 0);
    CHECK(TradeEvolution(Scyther, 0, MetalCoat, 0).species == Scizor);
    CHECK(TradeEvolution(Seadra, 0, DragonScale, 0).species == Kingdra);
    CHECK(TradeEvolution(Slowpoke, 0, KingsRock, 0).species == Slowking);
    CHECK(TradeEvolution(Poliwhirl, 0, KingsRock, 0).species == Politoed);
    CHECK(TradeEvolution(Porygon, 0, UpGrade, 0).species == Porygon2);
    CHECK(TradeEvolution(Porygon2, 0, DubiousDisc, 0).species == PorygonZ);
    CHECK(TradeEvolution(Porygon2, 0, UpGrade, 0).species == 0);
    CHECK(TradeEvolution(Rhydon, 0, Protector, 0).species == Rhyperior);
    CHECK(TradeEvolution(Electabuzz, 0, Electirizer, 0).species == Electivire);
    CHECK(TradeEvolution(Magmar, 0, Magmarizer, 0).species == Magmortar);
    CHECK(TradeEvolution(Dusclops, 0, ReaperCloth, 0).species == Dusknoir);
    CHECK(TradeEvolution(Feebas, 0, PrismScale, 0).species == Milotic);
    CHECK(TradeEvolution(Clamperl, 0, DeepSeaTooth, 0).species == Huntail);
    CHECK(TradeEvolution(Clamperl, 0, DeepSeaScale, 0).species == Gorebyss);
    CHECK(TradeEvolution(Clamperl, 0, 0, 0).species == 0);
    CHECK(TradeEvolution(Spritzee, 0, Sachet, 0).species == Aromatisse);
    CHECK(TradeEvolution(Swirlix, 0, WhippedDream, 0).species == Slurpuff);
    // Karrablast and Shelmet only for each other.
    CHECK(TradeEvolution(Karrablast, 0, 0, Shelmet).species == Escavalier);
    CHECK(TradeEvolution(Shelmet, 0, 0, Karrablast).species == Accelgor);
    CHECK(TradeEvolution(Karrablast, 0, 0, Machoke).species == 0);
    CHECK(TradeEvolution(Shelmet, 0, 0, 0).species == 0);
    // Everstone: holds every one back but Kadabra (the game's own check, LinkCable.cpp).
    CHECK(TradeEvolution(Machoke, 0, Everstone, 0).species == 0);
    CHECK(TradeEvolution(Karrablast, 0, Everstone, Shelmet).species == 0);
    CHECK(TradeEvolution(Kadabra, 0, Everstone, 0).species == Alakazam);
    // Not trade evolvers.
    CHECK(TradeEvolution(737, 0, 0, 67).species == 0);
    CHECK(TradeEvolution(Alakazam, 0, 0, 0).species == 0);
}

static void TestCards(void)
{
    OnlineMonCard a, b;
    CHECK(a == b);
    b.moves[2] = "Rock Slide";
    CHECK(!(a == b));
    TradeBoxView x, y;
    CHECK(x == y);
    y.slotType[29] = 3;
    CHECK(!(x == y));
}

// The slices 07-11 draw by name (OnlineTrade.cpp): a rename in slices-d must not leave the
// screens with silent holes (DrawSlice draws nothing for an unknown id).
static void TestTradeSlices(void)
{
    static const char *const fixed[] = {
        "header_teal_520x72", "dock_link_1184x984", "card_mon_640_640x700", "card_mon_830_830x700", "label_navy_333x56",
        "label_navy_432x56", "label_red_432x56", "tab_230x64", "tab_230x64_sel", "button_L_32", "button_R_32", "button_A_32",
        "button_B_32", "button_X_32", "button_Y_32", "kai_choosing_1088x96", "avatar_ff4a5a_62", "choice_gold_640x80",
        "choice_grey_640x80", "iconbase_gold_120", "btn_trade_300x76_sel", "btn_navy_330x76", "btn_grey_330x76",
        "card_steps3_920x426", "tick_done_40", "tick_busy_40", "tick_todo_40", "bar_send_1040x120", "card_evo_1824x190",
        // The sample trade's per-type parts (Charjabug <-> Machoke, the party in the mockups).
        "disc_bug_200", "disc_fighting_200", "disc_bug_88", "disc_fighting_88", "disc_fighting_130", "typepill_bug_32",
        "typepill_electric_32", "typepill_fighting_32", "move_bug_276x58", "move_electric_371x58", "move_ground_371x58",
        "move_flying_276x58", "move_fighting_371x58", "move_rock_371x58", "team_grass_530x136", "team_bug_530x136_sel",
        "disc_normal_106" };
    for (const char *id : fixed)
    {
        const UI::Design::Slice *s = UI::Design::FindSlice(id);
        if (s == nullptr) std::printf("missing slice %s\n", id);
        CHECK(s != nullptr);
    }
    // The 08 buttons 3-slice the gold cursor plate to 330 and the navy one to 300.
    CHECK(UI::Design::FindSlice("btn_trade_300x76_sel") != nullptr && UI::Design::FindSlice("btn_trade_300x76_sel")->threeSlice);
    CHECK(UI::Design::FindSlice("btn_navy_330x76") != nullptr && UI::Design::FindSlice("btn_navy_330x76")->threeSlice);
    CHECK(UI::Design::FindSlice("nope") == nullptr);
}

int main()
{
    TestLinkFlow();
    TestLevelRule();
    TestPickOrder();
    TestRealName();
    TestTradeEvolution();
    TestCards();
    TestTradeSlices();
    if (s_failures == 0) std::printf("online_screens_test: all passed\n");
    return s_failures == 0 ? 0 : 1;
}
