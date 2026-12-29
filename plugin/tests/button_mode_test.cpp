// Host test: Button Mode L=A. The game reads L as A, so while one of our pages is up L
// has to be kept from it, and has to be A on our page. The real menus; MoveLearn.cpp's two lines are cut out (cut.py).
#include "Screens/BattleMenu.hpp"
#include "Screens/MoveLearnMenu.hpp"
#include "Screens/PromptTaps.hpp"
#include "UI/Record.hpp"

#include <cstdio>
#include <cstring>
#include <string>

using namespace OneScreen;
using namespace OneScreen::Screens;

static int s_checks = 0, s_fail = 0;
static void Check(bool ok, const std::string &what)
{
    s_checks++;
    if (ok) return;
    if (++s_fail <= 20) std::printf("FAIL %s\n", what.c_str());
}

static bool s_lIsA = false;
[[maybe_unused]] static bool GameLIsA(void) { return s_lIsA; }
static u32 s_ms = 100000;
static u32 osGetTime(void) { return s_ms; }
static u32 CaptureRealHeld(void) { return 0; }
template <class S> static auto SetMode(S &s, int) -> decltype(s.lIsA = true, void()) { s.lIsA = s_lIsA; }
template <class S> static void SetMode(S &, long) {}

// The learn page as MoveLearnUpdate drives it.
struct Learn
{
    MoveLearnMenu s_menu;
    LearnSnapshot s_snap;
    const ActionDef *action = nullptr;
    u32 kept = 0;
    void Frame(u32 pressed)
    {
        s_ms += 17;
        const bool inBattle = true;
        const u32 tapKeys = 0;
        struct { u32 capture = 0; } frame;
#include "build/learn_keys.inc"
#include "build/learn_capture.inc"
        kept = frame.capture;
        if (out.action != nullptr) action = out.action;
    }
};

static void LearnKeysTest(void)
{
    const u32 L = 1u << 9, R = 1u << 8;
    for (bool mode : { false, true })
        for (int row = 0; row < 5; row++)
        {
            s_lIsA = mode;
            const std::string what = std::string("learn page, ") + (mode ? "L=A" : "default") + ", row " + std::to_string(row);
            Learn g;
            g.s_snap.stage = LearnStage::Ask;
            for (u8 i = 0; i < 4; i++) g.s_snap.moves[i].move = (u16)(33 + i);
            g.s_snap.newMove.move = 40;
            g.s_snap.moveCount = 4;
            for (int i = 0; i < 60; i++) g.Frame(0);
            Check(g.s_menu.Page() == LearnPage::Choose, what + ": the page is up");
            Check((g.kept & L) && (g.kept & R), what + ": L and R don't reach the game's list");
            while (g.s_menu.Cursor() != row && g.s_menu.Cursor() < 5) { const u8 was = g.s_menu.Cursor(); g.Frame(LearnKeys::DDown); if (was == g.s_menu.Cursor()) break; }
            const LearnPage before = g.s_menu.Page();
            g.Frame(L);
            Check((g.s_menu.Page() == LearnPage::Confirm) == mode, what + (mode ? ": L asks to confirm, as A" : ": L does nothing"));
            if (!mode) { Check(g.s_menu.Page() == before, what + ": still there"); continue; }
            Check((g.kept & L) != 0, what + ": L is kept on the question too");
            for (int i = 0; i < 25; i++) g.Frame(0);        // a press counts after 0.4 s without one
            g.Frame(L);
            Check(g.action != nullptr && g.action == MoveLearnAction((u8)row), what + ": L again carries out that row");
        }
}

static void BattleTest(void)
{
    const u32 L = BattleKeys::L;
    for (bool mode : { false, true })
        for (int host = 0; host < 2; host++)
        {
            s_lIsA = mode;
            UI::Record::Init();
            UI::Record::BlockForTest().hostFlags = host ? UI::Record::HostDraws : 0u;
            const auto start = [](GameMenu menu) {
                BattleSnapshot s;
                s.inBattle = true;
                s.menu = menu;
                s.activeName = "Torracat";
                s.partyCount = 3;
                for (u8 i = 0; i < 3; i++) { s.party[i].name = s.party[i].species = "Zorua"; s.party[i].hp = s.party[i].maxHp = 20; }
                const u16 move[4] = { 10, 424, 24, 122 };
                const u8 pp[4] = { 35, 15, 30, 30 }, type[4] = { 0, 9, 1, 7 }, effect[4] = { 1, 1, 2, 0 };
                s.moveCount = BuildMoveRows(s.moves, move, pp, pp, type, effect, 4);
                if (menu == GameMenu::Question) s.question = QuestionNextPokemon;
                SetMode(s, 0);
                return s;
            };
            const std::string who = std::string(mode ? "L=A" : "default") + (host ? ", HD" : ", 1x");
            {
                const BattleSnapshot s = start(GameMenu::Command);
                BattleMenu m;
                BattleMenuOutput out;
                for (int i = 0; i < 80; i++) out = m.Update(s, 0);
                Check(m.Page() == BattlePage::Command && out.capture, who + ": the commands are up");
                Check(((out.keys & L) != 0) == mode, who + ": commands: L is kept from the game only with L=A");
                out = m.Update(s, L);
                for (int i = 0; i < 3 && out.action == nullptr; i++) out = m.Update(s, 0);
                Check((out.action != nullptr && std::strcmp(out.action, "battle-fight") == 0) == mode, who + ": commands: L is A only with L=A");
            }
            for (GameMenu menu : { GameMenu::Pokemon, GameMenu::Question })
            {
                const std::string page = who + (menu == GameMenu::Pokemon ? ": Pokemon list" : ": Use next Pokemon?");
                const BattleSnapshot s = start(menu);
                BattleMenu m;
                BattleMenuOutput out;
                for (int i = 0; i < 80; i++) out = m.Update(s, 0);
                Check(out.capture && ((out.keys & L) != 0) == mode, page + ": L is kept from the game only with L=A");
                const std::string before = m.Status(s);
                m.Update(s, L);
                BattleMenu withA;
                for (int i = 0; i < 80; i++) withA.Update(s, 0);
                withA.Update(s, BattleKeys::A);
                Check(m.Status(s) == (mode ? withA.Status(s) : before) && m.Busy() == (mode && withA.Busy()), page + ": L is A only with L=A");
            }
            {
                // On the moves L opens the move's card and is kept, in either mode.
                const BattleSnapshot s = start(GameMenu::Moves);
                BattleMenu m;
                BattleMenuOutput out;
                for (int i = 0; i < 80; i++) out = m.Update(s, 0);
                Check((out.keys & L) != 0, who + ": moves: L is kept");
                out = m.Update(s, L);
                for (int i = 0; i < 3 && out.action == nullptr; i++) out = m.Update(s, 0);
                Check(out.action == nullptr && m.DescriptionOpen(), who + ": moves: L is still the move's card");
            }
        }
}

int main(void)
{
    LearnKeysTest();
    BattleTest();
    std::printf("button_mode_test: %d checks, %d failed\n", s_checks, s_fail);
    return s_fail ? 1 : 0;
}
