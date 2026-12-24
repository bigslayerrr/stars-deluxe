#include "QuickSaveRules.hpp"
#include "Settings.hpp"
#include "SettingsFile.hpp"
#include <cstdio>
using namespace OneScreen;
static int failures = 0;
#define CHECK(x) do { if (!(x)) { std::printf("FAIL line %d: %s\n", __LINE__, #x); ++failures; } } while (0)

static void Rules()
{
    PcWorld w; w.scene = "FieldRo"; w.fieldState = 0;
    CHECK(SaveRefusal(w, false).empty());
    CHECK(SaveRefusal(w, true) == "already saving");
    w.pending = true; CHECK(SaveRefusal(w, false) == "the PC is opening"); w.pending = false;
    for (const char *scene : { "Battle", "Box", "", "TitleMenu", "JoinFesta" })
    { w.scene = scene; CHECK(!SaveRefusal(w, false).empty()); }
    w.scene = "FieldRo";
    for (int state : { -1, 4, 0x11, 0x1E, 1, 9 })
    { w.fieldState = state; CHECK(!SaveRefusal(w, false).empty()); }
    w.fieldState = 0;
    w.festivalPlaza = true; CHECK(SaveRefusal(w, false) == "in Festival Plaza"); w.festivalPlaza = false;
    w.eventRunning = true; CHECK(!SaveRefusal(w, false).empty()); w.eventRunning = false;
    w.actionRunning = true; CHECK(!SaveRefusal(w, false).empty());
    // From the open X menu: the menu state is required, the field-only rules are the game's.
    {
        PcWorld m; m.scene = "FieldRo"; m.fieldState = PcFieldMenu;
        CHECK(SaveFromMenuRefusal(m, true, false).empty());
        m.eventRunning = true; CHECK(SaveFromMenuRefusal(m, true, false).empty()); m.eventRunning = false;
        CHECK(SaveFromMenuRefusal(m, false, false) == "the X menu is not up");
        CHECK(SaveFromMenuRefusal(m, true, true) == "already saving");
        m.fieldState = 0; CHECK(!SaveFromMenuRefusal(m, true, false).empty()); m.fieldState = PcFieldMenu;
        m.actionRunning = true; CHECK(!SaveFromMenuRefusal(m, true, false).empty()); m.actionRunning = false;
        m.festivalPlaza = true; CHECK(!SaveFromMenuRefusal(m, true, false).empty()); m.festivalPlaza = false;
        m.pending = true; CHECK(!SaveFromMenuRefusal(m, true, false).empty()); m.pending = false;
        for (const char *scene : { "Battle", "Box", "", "Zukan" })
        { m.scene = scene; CHECK(!SaveFromMenuRefusal(m, true, false).empty()); }
    }
    // The notice: a plain line for each refusal as QuickSaveRequest words it ("refused (" + why + ")"), the reason
    // only in the log. Places (the intro's scenes, a battle, the boxes, Festival Plaza) are "not now".
    {
        const auto shown = [](const std::string &why) { return SaveNoticeFor("refused (" + why + ")"); };
        PcWorld p; p.scene = "FieldRo"; p.fieldState = 0;
        for (const char *scene : { "HeroSelect", "TitleMenu", "", "Battle", "Box", "JoinFesta" })
        {
            p.scene = scene;
            CHECK(shown(SaveRefusal(p, false)) == SaveNotice::NotNow);
            CHECK(shown(SaveFromMenuRefusal(p, true, false)) == SaveNotice::NotNow);
        }
        p.scene = "FieldRo";
        p.festivalPlaza = true; CHECK(shown(SaveRefusal(p, false)) == SaveNotice::NotNow);
        CHECK(shown(SaveFromMenuRefusal(p, true, false)) == SaveNotice::NotNow); p.festivalPlaza = false;
        // Anything else is the game being busy for a moment.
        CHECK(shown(SaveRefusal(p, true)) == SaveNotice::Busy);
        p.pending = true; CHECK(shown(SaveRefusal(p, false)) == SaveNotice::Busy); p.pending = false;
        p.actionRunning = true; CHECK(shown(SaveRefusal(p, false)) == SaveNotice::Busy); p.actionRunning = false;
        for (int state : { -1, PcFieldMenu, PcFieldTalk, PcFieldEncounter, 3, 0x1E })
        { p.fieldState = state; CHECK(shown(SaveRefusal(p, false)) == SaveNotice::Busy); }
        p.fieldState = 0;
        p.eventRunning = true; CHECK(shown(SaveRefusal(p, false)) == SaveNotice::Busy); p.eventRunning = false;
        CHECK(shown(SaveFromMenuRefusal(p, false, false)) == SaveNotice::Busy);
        CHECK(shown("the field changed before starting") == SaveNotice::Busy);
        CHECK(shown("the game did not offer save confirmation") == SaveNotice::Busy);
        // A save that started and didn't end: wait before another.
        for (const char *problem : { "the scene changed", "the game reported a save error", "save observer signature mismatch",
                                     "save completion was not confirmed; do not retry until the game is idle" })
            CHECK(SaveNoticeFor(std::string("failed (") + problem + ")") == SaveNotice::Failed);
        // A quick save that ran and wasn't confirmed, as QuickSaveUpdate ends it (SaveEndNotice; its progress as
        // QuickSaveWorldFlags observes the game's save report). Nothing written: busy.
        SaveProgress none;
        CHECK(SaveEndNotice(none, false) == SaveNotice::Busy);              // the prompt never came
        SaveProgress no;
        no.Observe(3, 255); no.Observe(3, 1); no.Observe(-1, -1);          // B on the game's prompt
        CHECK(no.asked && !no.writing && SaveEndNotice(no, false) == SaveNotice::Busy);
        // A problem, or the game began writing: failed.
        CHECK(SaveEndNotice(none, true) == SaveNotice::Failed && SaveEndNotice(no, true) == SaveNotice::Failed);
        SaveProgress began;
        began.Observe(3, 255); began.Observe(3, 0); began.Observe(5, 0); began.Observe(-1, -1);
        CHECK(began.writing && !began.done && SaveEndNotice(began, false) == SaveNotice::Failed);
    }
    SaveProgress progress;
    progress.Observe(6, 0); CHECK(!progress.done);
    progress.Observe(5, 0); progress.Observe(7, 0); CHECK(!progress.done);
    progress.Observe(3, 255); CHECK(progress.asked);
    progress.Observe(6, 0); CHECK(!progress.done);
    progress.Observe(5, 0); CHECK(progress.writing);
    progress.Observe(8, 0); CHECK(!progress.done);
    progress.Observe(6, 0); CHECK(progress.done);
    progress.Observe(-1, -1); CHECK(progress.done);
    for (int state = -1; state < 256; ++state)
    {
        CHECK(SaveAsk(state, 255) == (state == 3));
        CHECK(!SaveAsk(state, 0)); CHECK(!SaveAsk(state, -1));
        CHECK(SaveDone(state) == (state == 6 || state == 7));
        // No reset from the Yes until it is done or has failed; the open question, a No and no save at all don't hold it up.
        CHECK(SaveUnderWay(state, 0) == (state >= 3 && state <= 5));
        CHECK(SaveUnderWay(state, 255) == (state == 4 || state == 5) && SaveUnderWay(state, 1) == (state == 4 || state == 5));
        CHECK(SaveError(state) == (state == 8 || state == 9));
    }
}
static void Keys()
{
    std::vector<std::string> warnings;
    CHECK(Settings().saveKey == (KeyBits::R | KeyBits::Y));
    CHECK(ParseSettings(DefaultSettingsText(), warnings).saveKey == (KeyBits::R | KeyBits::Y)); CHECK(warnings.empty());
    CHECK(DefaultSettingsText().find("save_key = R+Y\n") != std::string::npos);
    auto s = ParseSettings("[controls]\nsave_key = r + y\npc_key = R+X\n", warnings);
    CHECK(warnings.empty()); CHECK(s.saveKey == (KeyBits::R | KeyBits::Y));
    CHECK(s.pcKey == (KeyBits::R | KeyBits::X));
    const auto edited = SetIniValue("[controls]\r\npc_key = R+X\r\n; keep\r\n", "controls", "save_key", "R+Y");
    CHECK(ParseSettings(edited, warnings).saveKey == s.saveKey);
    CHECK(edited.find("pc_key = R+X\r\n") != std::string::npos);
    CHECK(edited.find("; keep\r\n") != std::string::npos);
    CHECK(ParseSettings("[controls]\nsave_key = R+INVALID\n", warnings).saveKey == (KeyBits::R | KeyBits::Y));
    CHECK(warnings.size() == 1); warnings.clear();
    CHECK(ParseSettings("[controls]\nsave_key = R+Y\nsave_key = none\n", warnings).saveKey == 0);
    CHECK(warnings.empty());
    PcComboState combo;
    const auto keys = KeyBits::R | KeyBits::Y;
    CHECK(!PcComboRead(combo, keys, KeyBits::R));
    CHECK(PcComboRead(combo, keys, keys)); CHECK(combo.suppressed == keys);
    CHECK(!PcComboRead(combo, keys, keys));
    CHECK(!PcComboRead(combo, 0, KeyBits::R)); CHECK(combo.suppressed == KeyBits::R);
    CHECK(!PcComboRead(combo, 0, 0)); CHECK(combo.suppressed == 0);
}

// The fake accepts X/Y/A/B only on the correct screens. Delays let the
// runner exercise real waits, including a write slower than key hold/gap.
static void Sequence(bool offer, bool complete, bool changePrompt, bool menuRemains, bool rotomChat = false,
                     bool fromMenu = false)
{
    ActionRunner runner; std::vector<std::string> log;
    ActionWorld world{ SceneField, fromMenu ? WorldXMenu : WorldSaveIdle };
    CHECK(runner.Start(fromMenu ? QuickSaveFromMenuAction() : QuickSaveAction(), world, log));
    unsigned prev = 0, aCount = 0, xCount = 0, yCount = 0, bCount = 0;
    int saveAt = -1;
    bool changed = false;
    for (int frame = 0; frame < 2500 && runner.Running(); ++frame)
    {
        if (saveAt >= 0 && frame == saveAt && complete) world.flags = WorldSaveDone;
        if (saveAt >= 0 && frame == saveAt + 60 && complete)
            world.flags = WorldSaveDone | (menuRemains ? WorldXMenu : rotomChat ? 0 : WorldSaveIdle);
        // Change precisely between WaitFor and the guarded confirmation.
        if (changePrompt && (world.flags & WorldSaveAsk) && !changed && runner.Status().find(fromMenu ? "step 2/" : "step 5/") != std::string::npos)
        {
            const auto out = runner.Update(world, log);
            CHECK(out.keys == 0); world.flags = 0; changed = true; continue;
        }
        const auto out = runner.Update(world, log);
        const auto pressed = out.keys & ~prev; prev = out.keys;
        if (pressed & ActionKeyX) { ++xCount; world.flags = WorldXMenu; }
        if (pressed & (1u << 11)) { ++yCount; if (offer) world.flags = WorldSaveAsk; }
        if (pressed & 1u) { ++aCount; CHECK(world.flags & WorldSaveAsk); world.flags = 0; saveAt = frame + 90; }
        if (pressed & ActionKeyB)
        {
            ++bCount; CHECK(world.flags & WorldXMenu);
            CHECK(frame >= saveAt + 90);
            world.flags = WorldSaveDone; // No idle-field acknowledgement required.
        }
    }
    CHECK(!runner.Running()); CHECK(xCount == (fromMenu ? 0u : 1u)); CHECK(yCount == 1);
    CHECK(aCount == (offer && !changePrompt ? 1u : 0u));
    CHECK(bCount == (offer && complete && !changePrompt && menuRemains ? 1u : 0u));
    CHECK(runner.Succeeded() == (offer && complete && !changePrompt));
    if (runner.Succeeded()) CHECK(world.flags == (WorldSaveDone | (!menuRemains && !rotomChat ? WorldSaveIdle : 0)));
}
int main()
{
    Rules(); Keys();
    CHECK(CheckAction(QuickSaveAction()).empty());
    for (const auto &step : QuickSaveAction().steps) CHECK(step.retries == 0 && !step.optional);
    Sequence(true, true, false, true);
    Sequence(false, false, false, true);
    Sequence(true, false, false, true);
    Sequence(true, true, true, true);
    Sequence(true, true, false, false);
    Sequence(true, true, false, false, true); // Rotom chat: no X menu or idle flag.
    // From the open X menu: no X, straight to Y; the same ending.
    CHECK(CheckAction(QuickSaveFromMenuAction()).empty());
    for (const auto &step : QuickSaveFromMenuAction().steps) CHECK(step.retries == 0 && !step.optional);
    CHECK(QuickSaveFromMenuAction().steps.size() + 3 == QuickSaveAction().steps.size());
    Sequence(true, true, false, true, false, true);
    Sequence(false, false, false, true, false, true);
    Sequence(true, true, true, true, false, true);
    Sequence(true, true, false, false, false, true);
    Sequence(true, true, false, false, true, true);
    {
        ActionRunner m; std::vector<std::string> mlog;
        CHECK(!m.Start(QuickSaveFromMenuAction(), { SceneField, WorldSaveIdle }, mlog));   // no X menu
        CHECK(m.Start(QuickSaveFromMenuAction(), { SceneField, WorldXMenu }, mlog));
        m.Cancel(mlog);
    }
    ActionRunner r; std::vector<std::string> log;
    CHECK(!r.Start(QuickSaveAction(), { SceneField, 0 }, log));
    CHECK(r.Start(QuickSaveAction(), { SceneField, WorldSaveIdle }, log));
    r.Cancel(log); CHECK(!r.Succeeded());
    std::printf("quick_save_test: %s\n", failures ? "FAILED" : "passed"); return failures ? 1 : 0;
}
