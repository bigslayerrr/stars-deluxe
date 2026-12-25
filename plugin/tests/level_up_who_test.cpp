// Host test: the level-up card names the Pokemon that levelled up.
// BattleScreen.cpp's lines that fill the card are cut out (cut.py) and run against a stand-in battle.
#include "Settings.hpp"
#include "UI/Layer.hpp"
#include "UI/Record.hpp"
#if __has_include("Screens/LevelUpWho.hpp")
#include "Screens/LevelUpWho.hpp"
#endif

#include <3ds.h>
#include <CTRPluginFramework.hpp>
#include <algorithm>
#include <cstdio>
#include <string>

using namespace OneScreen;
static int s_checks = 0, s_fail = 0;
static void Check(bool ok, const std::string &what)
{
    s_checks++;
    if (ok) return;
    s_fail++;
    if (s_fail <= 20) std::printf("FAIL %s\n", what.c_str());
}

static std::string s_msg1, s_msg2;
static bool s_panel = false;
static int s_total[6], s_add[6];
struct Mon { std::string name; u8 level; u16 maxHp; };
static struct { Mon party[6]; int partyCount = 0; } s_snap;
static struct { u16 stats[5]; } s_extra[6];
static struct { bool valid = true; std::string name; u8 level = 0; } s_plates[1];
[[maybe_unused]] static bool BattleMessageLines(std::string &a, std::string &b) { a = s_msg1; b = s_msg2; return !a.empty() || !b.empty(); }
static bool BattleLevelUpStats(int total[6], int add[6])
{
    for (int i = 0; i < 6; i++) { total[i] = s_total[i]; add[i] = s_add[i]; }
    return s_panel;
}
static void SetLevelUpHidden(bool) {}
#include "build/level_card.inc"
static LevelCard Frame(bool inBattle)
{
#include "build/level_fill.inc"
    return want;
}

static void Mine(int i, const std::string &name, u8 level, int base)
{
    s_snap.party[i] = Mon{ name, level, (u16)(base + 10) };
    for (int k = 0; k < 5; k++) s_extra[i].stats[k] = (u16)(base + k);
    if (i == 0) { s_plates[0].name = name; s_plates[0].level = level; }
}
// The panel of party[i]: its old numbers with the gains, then the new ones. `read`: when the battle's own numbers change.
static void LevelUp(int i, const std::string &line1, const std::string &line2, bool keeps, int read, const std::string &what)
{
    const std::string name = s_snap.party[i].name;
    const u8 to = (u8)(s_snap.party[i].level + 1);
    const Mon oldMon = s_snap.party[i];
    const auto oldExtra = s_extra[i];
    const auto grow = [&]() {
        s_snap.party[i].level = to; s_snap.party[i].maxHp += 2;
        for (u16 &s : s_extra[i].stats) s += 1;
        if (i == 0) s_plates[0].level = to;
    };
    if (read == 0) grow();
    s_msg1 = s_snap.party[0].name + " used Tackle!"; s_msg2.clear();
    for (int f = 0; f < 5; f++) Frame(true);
    s_msg1 = line1; s_msg2 = line2;
    for (int f = 0; f < 5; f++) Frame(true);
    if (!keeps) s_msg1.clear(), s_msg2.clear();
    s_total[0] = oldMon.maxHp; s_add[0] = 2;
    for (int k = 0; k < 5; k++) { s_total[k + 1] = oldExtra.stats[k]; s_add[k + 1] = 1; }
    s_panel = true;
    for (int page = 0; page < 2; page++)
    {
        if (page == 1) for (int k = 0; k < 6; k++) { s_total[k] += s_add[k]; s_add[k] = -1; }
        if (read == page + 1) grow();
        for (int f = 0; f < 20; f++)
        {
            const LevelCard c = Frame(true);
            Check(c.valid && c.name == name && (line1.empty() ? c.level == s_snap.party[i].level : c.level == to),
                  what + ": the card says " + c.name + " Lv." + std::to_string(c.level) + ", it is " + name + " Lv." + std::to_string(to));
        }
    }
    s_panel = false;
    for (int f = 0; f < 5; f++) Check(!Frame(true).valid, what + ": the card goes");
}

// A caught or level-up card on its way out when the host stops drawing: PresentPlates' branch for
// that and the check that has the top screen read for black each frame are the shipped lines.
struct Plate { bool valid = false; std::string name; };
static constexpr int PlateCount = 4;
static Plate s_drawPlates[PlateCount], s_drawCaught, s_drawCaughtWas;
static LevelCard s_drawLevel, s_drawLevelWas;
static bool s_visible = false, s_drawStyled = true;
static u8 s_drawToastCount = 0;
static u64 s_drawFlagOutMs = 0;
[[maybe_unused]] static CTRPluginFramework::Mutex s_drawLock;     // the cut branch takes it
static UI::Layer s_plateLayer[PlateCount], s_levelLayer, s_msgLayer, s_caughtLayer;
static void HostOff(void)
{
#include "build/battle_host_off.inc"
}
#include "build/battle_wanted.inc"
static void CardsLeaveWhileHostOff(void)
{
    for (int which = 0; which < 3; which++)
    {
        const std::string what = which == 0 ? "caught card" : which == 1 ? "level-up card" : "both cards";
        UI::Record::BlockForTest().hostFlags = UI::Record::HostDraws;
        // Shown, then handed over as on their way out (the plugin thread's lines).
        if (which != 1) { s_drawCaught = Plate(); s_drawCaught.valid = true; s_drawCaught.name = "Rowlet"; }
        if (which != 0) { s_drawLevel = LevelCard(); s_drawLevel.valid = true; s_drawLevel.name = "Rowlet"; s_drawLevel.level = 12; }
        if (s_drawCaught.valid) { s_drawCaughtWas = s_drawCaught; s_drawCaught = Plate(); }
        if (s_drawLevel.valid) { s_drawLevelWas = s_drawLevel; s_drawLevel = LevelCard(); }
        Check(AnyBattleLayerWanted(), what + ": on its way out, the screen is checked");
        UI::Record::BlockForTest().hostFlags = 0;
        s_stubBusy = true;      // the plugin thread holds the lock this frame
        HostOff();
        Check(AnyBattleLayerWanted(), what + ": the lock busy, it waits for the next frame");
        s_stubBusy = false;
        HostOff();
        Check(!AnyBattleLayerWanted(), what + ": the host stopped drawing while it left, and the screen is still checked every frame");
        Check(!s_drawCaughtWas.valid && !s_drawLevelWas.valid, what + ": still on its way out");
    }
    s_stubBusy = true;
}

int main(void)
{
    UI::Record::BlockForTest().hostFlags = UI::Record::HostDraws;
    const char *const said[][2] = { { "", " grew to Lv. " }, { "\xC2\xA1", " ha subido al nivel " }, { "", " erreicht Level " } };
    for (int i = 0; i < 6; i++)
        for (int read = 0; read < 3; read++)
            for (int lang = 0; lang < 3; lang++)
                for (int split = 0; split < 2; split++)
                    for (bool keeps : { true, false })
                    {
                        s_snap.partyCount = 6;
                        const char *const names[6] = { "Zorua", "Buneary", "Porygon2", "Mew", "Mewtwo", "Popplio" };
                        for (int k = 0; k < 6; k++) Mine(k, names[k], (u8)(11 + 7 * k), 30 + 9 * k);
                        const std::string a = said[lang][0] + std::string(names[i]) + said[lang][1], b = std::to_string(12 + 7 * i) + "!";
                        LevelUp(i, split ? a : a + b, split ? b : "", keeps, read, std::string(names[i]));
                    }
    // Two of the same name, and a line that couldn't be read: the numbers tell them apart.
    for (int i = 0; i < 2; i++)
        for (int read = 0; read < 3; read++)
        {
            s_snap.partyCount = 2;
            Mine(0, "Zorua", 11, 30); Mine(1, "Zorua", 25, 60);
            LevelUp(i, "Zorua grew to Lv. " + std::to_string(i ? 26 : 12) + "!", "", true, read, "two Zorua");
            Mine(0, "Zorua", 11, 30); Mine(1, "Buneary", 25, 60);
            Frame(false);
            LevelUp(i, "", "", true, read, "no line");
        }
    CardsLeaveWhileHostOff();
    std::printf("level_up_who_test: %d checks, %d failed\n", s_checks, s_fail);
    return s_fail ? 1 : 0;
}
