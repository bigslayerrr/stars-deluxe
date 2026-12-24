// The link guard's decisions (Includes/LinkGuard.hpp) and the Festival Plaza watch they take.
#include "LinkGuard.hpp"
#include <cstdio>
#include <cstdlib>
#include <string>

using namespace OneScreen::LinkGuard;
static int checks = 0;
#define CHECK(x) do { ++checks; if (!(x)) { std::printf("FAIL line %d: %s\n", __LINE__, #x); std::exit(1); } } while (0)

int main()
{
    // Nothing that stalls or pauses the game while a link may be live.
    CHECK(AllowSdWrite(false) && !AllowSdWrite(true));
    CHECK(AllowLogFlush(false) && !AllowLogFlush(true));
    CHECK(AllowPause(false) && !AllowPause(true));
    // The plugin menu kept shut: its notice at most once a minute (Select is also the Plaza's Leave key).
    {
        uint64_t at = 0;
        CHECK(MenuNoticeDue(1000000, at) && at == 1000000);
        CHECK(!MenuNoticeDue(1000001, at) && at == 1000000);
        CHECK(!MenuNoticeDue(1059999, at) && at == 1000000);
        CHECK(MenuNoticeDue(1060000, at) && at == 1060000);
        CHECK(!MenuNoticeDue(1060000, at) && at == 1060000);
        CHECK(MenuNoticeDue(5000000, at) && at == 5000000);
    }
    // Cutscene skip: Y is the Plaza's key and the skip's A would end the trade's demo.
    CHECK(AllowCutsceneSkip(false) && !AllowCutsceneSkip(true));

    // The Festival Plaza watch, driven as FestivalPlazaWatchUpdate drives it: a look every 30 passes in the field.
    {
        PlazaWatch w;
        // Run `passes` passes in `scene`; the looks find the Plaza or not.
        const auto run = [&w](const char *scene, int passes, bool plaza) {
            int looks = 0;
            for (int i = 0; i < passes; i++) if (w.Due(scene)) { w.Looked(plaza); looks++; }
            return looks;
        };
        CHECK(!w.active);
        CHECK(run("FieldRo", 29, false) == 0 && !w.active);
        CHECK(run("FieldRo", 1, false) == 1 && !w.active);              // the 30th pass looks
        CHECK(AllowPause(w.active));                                    // photo mode and the menu may pause
        CHECK(run("FieldRo", 30, true) == 1 && w.active);               // into the Plaza: up at the next look
        CHECK(!AllowPause(w.active) && !AllowCutsceneSkip(w.active));   // photo mode, the menu, the skip held back
        // A link trade or battle: no field, no looks, still up (the trade's demo is inside).
        for (const char *scene : { "P2PTrade", "Box", "Evolution", "Battle", "NBR", "" })
            CHECK(run(scene, 600, false) == 0 && w.active && !AllowPause(w.active));
        CHECK(run("FieldRo", 30, true) == 1 && w.active);               // back in the Plaza
        CHECK(run("FieldRo", 30, false) == 1 && w.active && !AllowPause(w.active));   // one miss is not enough
        CHECK(run("FieldRo", 30, true) == 1 && w.active && w.misses == 0);
        CHECK(run("FieldRo", 60, false) == 2 && !w.active);             // out of the Plaza: two misses
        CHECK(AllowPause(w.active) && AllowCutsceneSkip(w.active));
        CHECK(run("FieldRo", 300, false) == 10 && !w.active);
        // The pass count is the field's: leaving the field mid-way keeps it.
        PlazaWatch v;
        for (int i = 0; i < 20; i++) CHECK(!v.Due("FieldRo"));
        for (int i = 0; i < 100; i++) CHECK(!v.Due("Battle"));
        for (int i = 0; i < 9; i++) CHECK(!v.Due("FieldRo"));
        CHECK(v.Due("FieldRo"));
    }

    // The command file: unchanged with a host watcher; every 30 passes idle, every 300 in a link.
    for (uint32_t f = 1; f <= 1200; f++)
    {
        CHECK(AllowCommandPoll(true, true, f));
        CHECK(AllowCommandPoll(false, false, f) == (f % 30 == 0));
        CHECK(AllowCommandPoll(true, false, f) == (f % 300 == 0));
    }

    // The log keeps its newest lines, cut at a line start.
    std::string log;
    for (int i = 0; i < 100; i++) log += "line " + std::to_string(i) + "\n";
    std::string small = log;
    CHECK(TrimLog(small, small.size()) == 0 && small == log);
    const size_t before = log.size();
    const size_t dropped = TrimLog(log, 40);
    CHECK(dropped + log.size() == before);
    CHECK(log.size() <= 40);
    CHECK(log.compare(0, 5, "line ") == 0);
    CHECK(log.back() == '\n');
    CHECK(log.find("line 99\n") != std::string::npos);
    std::string one = "no newline at all, longer than the cap";
    TrimLog(one, 8);
    CHECK(one.empty());

    // "Nothing was traded": a trade scene within the hold always blocks it, whatever the mode.
    CHECK(IsTradeScene("Box") && IsTradeScene("P2PTrade") && IsTradeScene("Evolution") && IsTradeScene("Zukan"));
    CHECK(!IsTradeScene("FieldRo") && !IsTradeScene("NBR") && !IsTradeScene("Battle") && !IsTradeScene(""));
    CHECK(SafeToClaim(false, false, 0, 5000));          // nothing seen
    CHECK(!SafeToClaim(false, true, 0, 5000));          // an unknown scene, not a battle
    CHECK(SafeToClaim(true, true, 0, 5000));            // a battle's lobby side trip
    CHECK(!SafeToClaim(true, false, 4000, 5000));       // a stale battle mode after a trade scene
    CHECK(!SafeToClaim(false, false, 4000, 4000 + TradeHoldPasses));
    CHECK(SafeToClaim(false, false, 4000, 4001 + TradeHoldPasses));
    CHECK(!SafeToClaim(false, false, 0xFFFFFFF0u, 0x10u));   // the pass counter wrapped

    std::printf("link_guard_test: %d checks passed\n", checks);
    return 0;
}
