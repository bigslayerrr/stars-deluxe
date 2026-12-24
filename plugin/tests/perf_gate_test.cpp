// Host tests for the framebuffer-read gates (Sources/PerfGate.cpp) and their
// [perf] keys in the settings parser.
// Build and run: make -C tests

#include "PerfGate.hpp"
#include "Settings.hpp"

#include <cstdio>
#include <string>
#include <vector>

using namespace OneScreen;
using namespace OneScreen::PerfGate;

static int s_failures = 0;
static int s_checks = 0;

#define CHECK(cond)                                                             \
    do                                                                          \
    {                                                                           \
        s_checks++;                                                             \
        if (!(cond))                                                            \
        {                                                                       \
            s_failures++;                                                       \
            std::printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond);         \
        }                                                                       \
    } while (0)

static ProbeInputs Field(int state, uint32_t since, bool busy = false, bool seen = false)
{
    ProbeInputs in;
    in.gate = true;
    in.scene = ProbeScene::Field;
    in.fieldState = state;
    in.framesSinceActive = since;
    in.busy = busy;
    in.xmenuSeen = seen;
    return in;
}

// Gate off: every probe, in every scene, as before the gates.
static void TestGateOff(void)
{
    for (int sc = 0; sc < 4; sc++)
        for (int state = -1; state <= 4; state++)
        {
            ProbeInputs in;
            in.gate = false;
            in.scene = (ProbeScene)sc;
            in.fieldState = state;
            in.framesSinceActive = 1000;
            CHECK(ProbeWant(in) == WantAll);
        }
}

// The field: walking with nothing going on reads nothing; a menu state, an unknown state,
// an action, a quick save or the menu still seen read the X menu probe, and for FieldLinger
// frames after.
static void TestField(void)
{
    CHECK(ProbeWant(Field(0, 1000)) == 0);
    CHECK(ProbeWant(Field(4, 1000)) == WantXMenu);       // X menu, Quick Link, save dialog
    CHECK(ProbeWant(Field(0x11, 1000)) == WantXMenu);    // talking: harmless, kept
    CHECK(ProbeWant(Field(-1, 1000)) == WantXMenu);      // state can't be read: probe as before
    CHECK(ProbeWant(Field(0, 1000, true)) == WantXMenu); // an action or quick save
    CHECK(ProbeWant(Field(0, 1000, false, true)) == WantXMenu); // the menu still on screen
    CHECK(ProbeWant(Field(0, 0)) == WantXMenu);
    CHECK(ProbeWant(Field(0, FieldLinger - 1)) == WantXMenu);
    CHECK(ProbeWant(Field(0, FieldLinger)) == 0);
    // A field state read wrong (0 with the menu coming): the X press or the field coming up starts it.
    ProbeInputs in = Field(0, 1000);
    in.framesSinceXPress = 0;
    CHECK(ProbeWant(in) == WantXMenu);
    in.framesSinceXPress = XPressFrames;
    CHECK(ProbeWant(in) == 0);
    in.framesInField = FieldEntryFrames - 1;
    CHECK(ProbeWant(in) == WantXMenu);
    in.framesInField = FieldEntryFrames;
    CHECK(ProbeWant(in) == 0);
    CHECK(FieldActive(Field(4, 1000)));
    CHECK(!FieldActive(Field(0, 0)));                    // lingering is not active
    // No party or battle probes in the field.
    for (int state = -1; state <= 0x20; state++)
        CHECK((ProbeWant(Field(state, 0, true, true)) & (WantParty | WantBattle)) == 0);
}

// A simulated close: X pressed (state 4 for 40 frames, menu seen from frame 12), B, then the
// game's menu slides out over 8 frames after the state is already 0. The probe must still run
// while the menu is on screen, and stop FieldLinger frames after the last active frame.
static void TestFieldSequence(void)
{
    uint32_t activeFrame = 0;
    bool seen = false;
    uint32_t lastProbe = 0, probes = 0;
    for (uint32_t frame = 1; frame <= 200; frame++)
    {
        const int state = frame >= 10 && frame < 50 ? 4 : 0;
        const bool menuOnScreen = frame >= 22 && frame < 58;   // 8 frames past the state
        ProbeInputs in = Field(state, 0, false, seen);
        if (FieldActive(in))
            activeFrame = frame;
        in.framesSinceActive = frame - activeFrame;
        const uint32_t want = frame >= 10 ? ProbeWant(in) : 0;
        if (menuOnScreen)
            CHECK(want & WantXMenu);                 // never blind while the menu shows
        if (want & WantXMenu)
        {
            seen = menuOnScreen;                     // the probe's result this frame
            lastProbe = frame;
            probes++;
        }
        else
            seen = false;                            // a probe that doesn't run reads as not seen
    }
    // The menu was last seen on frame 57, which makes frame 58 active (the flag is a frame
    // behind); then FieldLinger frames in all.
    CHECK(lastProbe == 58 + FieldLinger - 1);
    CHECK(probes == lastProbe - 10 + 1);
}

static void TestOtherScenes(void)
{
    ProbeInputs in;
    in.gate = true;
    in.scene = ProbeScene::Battle;
    CHECK(ProbeWant(in) == WantBattle);
    in.framesSinceMoves = 1000;
    CHECK(ProbeWant(in) == WantBattle);              // without battle_gate: always
    in.battleGate = true;
    CHECK(ProbeWant(in) == 0);                       // the command menu, an attack: no button to look for
    in.busy = true;
    CHECK(ProbeWant(in) == WantBattle);              // an action may wait for it
    in.busy = false;
    for (uint32_t f = 0; f < MovesLinger; f++)
    {
        in.framesSinceMoves = f;                     // the list up, or missed by a read or two
        CHECK(ProbeWant(in) == WantBattle);
    }
    in.framesSinceMoves = MovesLinger;
    CHECK(ProbeWant(in) == 0);
    in.gate = false;
    CHECK(ProbeWant(in) == WantAll);                 // probe_gate = off wins
    in.gate = true;
    in.scene = ProbeScene::Party;
    CHECK(ProbeWant(in) == WantParty);
    in.scene = ProbeScene::Other;
    CHECK(ProbeWant(in) == 0);                       // Pokédex, Bag, Box, cutscenes ...
    in.busy = true;
    CHECK(ProbeWant(in) == WantAll);                 // an action elsewhere: as before
}

// The HUD's fade check: two black frames in a row, or the first one a layer meets.
static void TestBlackWatch(void)
{
    BlackWatch w;
    CHECK(!w.Due(true, false));                      // the field: no read
    CHECK(w.Due(true, true));                        // a layer comes up during a fade: aside at once
    w.Note(true);
    CHECK(w.StepAside());
    CHECK(w.Due(true, true));
    w.Note(false);
    CHECK(!w.StepAside());
    w.Note(true);                                    // one black frame is a flash
    CHECK(!w.StepAside());
    w.Note(true);
    CHECK(w.StepAside());
    for (int i = 0; i < 100; i++) w.Note(true);      // a long fade stays one
    CHECK(w.StepAside());
    CHECK(!w.Due(true, false));                      // the layers go: forgotten
    CHECK(!w.StepAside());
    // Calm (the game waits in a menu): one read in CalmEvery, every frame once one was black.
    BlackWatch c;
    CHECK(c.Due(true, true, true));                  // never skips a layer's first frame
    c.Note(false);
    int reads = 0;
    for (int i = 0; i < CalmEvery * 10; i++)
        if (c.Due(true, true, true)) { reads++; c.Note(false); }
    CHECK(reads == 10);
    int frames = 0;
    while (!c.StepAside() && frames < 100)           // a fade nobody expected
    {
        frames++;
        if (c.Due(true, true, true)) c.Note(true);
    }
    CHECK(frames <= CalmEvery + 1);
    CHECK(c.Due(true, true, true));
    c.Note(false);
    CHECK(c.Due(true, true, false));                 // an attack: every frame
    BlackWatch old;                                  // gate off: as before, never on the first frame
    CHECK(old.Due(false, true, true));
    old.Note(true);
    CHECK(!old.StepAside());
    old.Note(true);
    CHECK(old.StepAside());
}

static void TestCommand(void)
{
    uint32_t bits = 0;
    CHECK(ParseCommand("", bits) && bits == 0);
    CHECK(ParseCommand("status", bits) && bits == 0);
    CHECK(ParseCommand("on", bits) && bits == (ProbeGate | BlackGate | BattleGate));
    CHECK(ParseCommand("battle off", bits) && bits == (ProbeGate | BlackGate));
    CHECK(ParseCommand(" Probes   OFF ", bits) && bits == BlackGate);
    CHECK(ParseCommand("black off", bits) && bits == 0);
    CHECK(ParseCommand("battle on", bits) && bits == BattleGate);
    CHECK(ParseCommand("off", bits) && bits == 0);
    CHECK(ParseCommand("probes on", bits) && bits == ProbeGate);
    CHECK(!ParseCommand("probes maybe", bits) && bits == ProbeGate);
    CHECK(Describe(ProbeGate) == "perfgate: probes gated, black check always, battle always");
    CHECK(Describe(0) == "perfgate: probes always, black check always, battle always");
    Set(0xFF);
    CHECK(Get() == (ProbeGate | BlackGate | BattleGate));
    Set(0);
    CHECK(Get() == 0);
}

static void TestSettingsKeys(void)
{
    std::vector<std::string> warnings;
    Settings s = ParseSettings("", warnings);
    CHECK(!s.probeGate && !s.blackGate && !s.battleGate);   // off by default
    CHECK(ParseSettings(DefaultSettingsText(), warnings).probeGate == false);
    warnings.clear();
    s = ParseSettings("[perf]\nprobe_gate = on\nblack_check = gated\n", warnings);
    CHECK(warnings.empty());
    CHECK(s.probeGate && s.blackGate && !s.battleGate);
    s = ParseSettings("[perf]\nbattle_gate = on\n", warnings);
    CHECK(warnings.empty());
    CHECK(s.battleGate && !s.probeGate);
    warnings.clear();
    s = ParseSettings("[perf]\nprobe_gate = yes\nblack_check = sometimes\n", warnings);
    CHECK(warnings.size() == 2);
    CHECK(!s.probeGate && !s.blackGate);
}

int main()
{
    TestGateOff();
    TestField();
    TestFieldSequence();
    TestOtherScenes();
    TestBlackWatch();
    TestCommand();
    TestSettingsKeys();
    std::printf("perf_gate_test: %d checks, %d failures\n", s_checks, s_failures);
    return s_failures == 0 ? 0 : 1;
}
