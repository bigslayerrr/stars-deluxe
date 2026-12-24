// The battle menu's notes are in the player's language (they were English in all six).
#include "Lang.hpp"
#include "Screens/BattleMenu.hpp"

#include <cstdio>
#include <string>

using namespace OneScreen;
using namespace OneScreen::Screens;

static int s_checks = 0, s_fail = 0;

static BattleSnapshot Snap(GameMenu menu, BattleKind kind)
{
    BattleSnapshot snap;
    snap.inBattle = true;
    snap.menu = menu;
    snap.kind = kind;
    snap.activeName = "~Name";
    const u16 moves[4] = { 10, 424, 0, 0 };
    const u8 pp[4] = { 0, 15, 0, 0 }, maxPp[4] = { 35, 15, 0, 0 }, type[4] = { 0, 9, 0, 0 }, effect[4] = { 1, 1, 0, 0 };
    snap.moveCount = BuildMoveRows(snap.moves, moves, pp, maxPp, type, effect, 2);
    for (u8 i = 0; i < snap.moveCount; i++) snap.moves[i].name = "~Move";
    return snap;
}

// The four notes a new player meets first: Run from a trainer, Run while trapped, a move without PP, a move the game refuses.
static std::string Note(int which)
{
    BattleSnapshot snap = Snap(which < 2 ? GameMenu::Command : GameMenu::Moves, which == 0 ? BattleKind::Trainer : BattleKind::Wild);
    if (which == 3) snap.moves[0].pp = 35;
    BattleMenu menu;
    const auto idle = [&](u32 frames) { for (u32 i = 0; i < frames; i++) menu.Update(snap, 0); };
    menu.Update(snap, 0);
    idle(which < 2 ? BattleMenu::CommandSettleFrames : BattleMenu::MovesSettleFrames);
    if (which < 2) menu.Update(snap, BattleKeys::DUp);
    menu.Update(snap, BattleKeys::A);
    if (which & 1) idle(BattleMenu::PendingFrames + 1);
    return menu.Note();
}

int main()
{
    std::string english[4];
    for (const char *l : { "en", "de", "es", "it", "pt-BR" })
    {
        Lang::SetOverride(l);
        Lang::Update();
        for (int i = 0; i < 4; i++)
        {
            const std::string note = Note(i);
            const bool en = std::string(l) == "en", ok = !note.empty() && (en || note != english[i]);
            if (en) english[i] = note;
            std::printf("%s %s, note %d: %s\n", ok ? "  ok" : "FAIL", l, i, note.c_str());
            s_checks++;
            if (!ok) s_fail++;
        }
    }
    std::printf("battle_note_lang_test: %d checks, %d failed\n", s_checks, s_fail);
    return s_fail ? 1 : 0;
}
