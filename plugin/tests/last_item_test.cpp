// Host test: "Last used" marks only an item that was used, from the next turn on.
// The real BattleMenu with battle_menu_test's stand-in game.
#define main battle_menu_test_main
#include "battle_menu_test.cpp"
#undef main

static int s_checks = 0, s_fail = 0;
static void Check(bool ok, const std::string &what)
{
    s_checks++;
    if (ok) return;
    s_fail++;
    std::printf("FAIL %s\n", what.c_str());
}
static const u32 Settle = BattleMenu::CommandSettleFrames + 2;

// Fresh Water (30) on Zorua, by the Pokemon that chooses now.
static void Potion(FakeGame &g, BattleMenu &m)
{
    g.snap.menu = GameMenu::Bag;
    g.Pocket(1);
    g.Run(m, BattleMenu::ListSettleFrames + 2);
    g.Frame(m, BattleKeys::DDown);
    g.Frame(m, BattleKeys::DDown);
    g.Frame(m, BattleKeys::A);
    for (int i = 0; i < 400 && !(g.snap.bagPick && !m.Busy()); i++) g.Frame(m);
    g.Frame(m, BattleKeys::A);
    for (int i = 0; i < 400 && (m.Busy() || g.snap.menu != GameMenu::None); i++) g.Frame(m);
}
static void Menu(FakeGame &g, BattleMenu &m, GameMenu menu, u8 choosing, u32 frames)
{
    g.snap.menu = menu;
    g.snap.choosing = choosing;
    g.Run(m, frames);
}

int main(void)
{
    for (u32 between : { 0u, 5u, 20u })
    {
        const std::string gap = " (" + std::to_string(between) + " frames between the menus)";
        {
            FakeGame g; BattleMenu m;
            Potion(g, m);
            Check(g.usedOn == 1 && g.usedItem == 30, "the item is used" + gap);
            Menu(g, m, GameMenu::None, 0, between);
            Menu(g, m, GameMenu::Command, 1, Settle);
            Check(m.LastItem() == 0, "doubles: nothing on the second one's menu in the same turn" + gap);
            g.Frame(m, BattleKeys::B);
            g.Run(m, 5);
            Menu(g, m, GameMenu::Command, 0, Settle);
            Check(m.LastItem() == 0, "doubles: B took the item back" + gap);
            Menu(g, m, GameMenu::None, 0, 200);
            Menu(g, m, GameMenu::Command, 0, Settle);
            Check(m.LastItem() == 0, "doubles: nor in the next turn" + gap);
        }
        {
            FakeGame g; BattleMenu m;
            Potion(g, m);
            Menu(g, m, GameMenu::None, 0, between);
            Menu(g, m, GameMenu::Command, 1, Settle);
            // The second one looks into the Bag, leaves it and fights.
            Menu(g, m, GameMenu::Bag, 1, 40);
            Menu(g, m, GameMenu::Command, 1, Settle);
            Menu(g, m, GameMenu::None, 1, 200);
            Menu(g, m, GameMenu::Command, 0, Settle);
            Check(m.LastItem() == 30, "doubles: marked once the turn has played" + gap);
        }
        {
            FakeGame g; BattleMenu m;
            Menu(g, m, GameMenu::Command, 1, Settle);
            Potion(g, m);
            Menu(g, m, GameMenu::None, 1, 200);
            Menu(g, m, GameMenu::Command, 1, Settle);       // the first one has fainted: only this one chooses
            Check(m.LastItem() == 30, "doubles: the second one's own item" + gap);
        }
    }
    {
        FakeGame g; BattleMenu m;
        Potion(g, m);
        Menu(g, m, GameMenu::None, 0, 200);
        Menu(g, m, GameMenu::Command, 0, Settle);
        Check(m.LastItem() == 30, "single: marked from the next turn on");
    }
    for (int message : { 5, 20, 90 })
    {
        // A ball the game won't let go: it says why (no Bag for a moment) and shows the Bag again.
        FakeGame g; BattleMenu m;
        g.snap.menu = GameMenu::Bag;
        g.Pocket(BattlePocketBalls);
        g.Run(m, BattleMenu::ListSettleFrames + 2);
        g.ignoreTaps = true;
        g.Frame(m, BattleKeys::A);
        bool said = false;
        for (int i = 0; i < 400 && m.Busy() && !said; i++)
        {
            g.Frame(m);
            if (!g.taps.empty() && g.taps.back() == "bag.item_row1" && !g.snap.bagItemPage) { g.snap.bagItemPage = true; g.snap.bagPageIndex = 0; }
            if (!g.taps.empty() && g.taps.back() == "battle_bag_item_page.use") { g.snap.bagItemPage = false; g.snap.menu = GameMenu::None; said = true; }
        }
        Check(said, "the ball is chosen");
        g.Run(m, message);
        Menu(g, m, GameMenu::Bag, 0, 40);
        Menu(g, m, GameMenu::Command, 0, Settle);
        Menu(g, m, GameMenu::None, 0, 200);
        Menu(g, m, GameMenu::Command, 0, Settle);
        Check(m.LastItem() == 0, "a ball that wasn't thrown (" + std::to_string(message) + " frames of message) isn't marked");
    }
    std::printf("last_item_test: %d checks, %d failed\n", s_checks, s_fail);
    return s_fail ? 1 : 0;
}
