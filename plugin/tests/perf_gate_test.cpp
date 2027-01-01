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

// Back in the field: the first FieldEntryFrames read the X menu (back from a screen the menu opened), not after a
// battle (with a Pokédex entry or an evolution between): the menu can't have been open. An X press still starts it.
static void TestFieldEntry(void)
{
    ProbeInputs in = Field(0, 1000);
    in.framesInField = 0;
    CHECK(ProbeWant(in) == WantXMenu);                // back from the Bag, Party, Summary, Pokédex ...
    CHECK(FieldActive(in));
    in.noMenuBefore = true;
    CHECK(ProbeWant(in) == 0);                        // back from a battle: nothing to read
    CHECK(!FieldActive(in));
    in.framesInField = FieldEntryFrames - 1;
    CHECK(ProbeWant(in) == 0);
    in.framesSinceXPress = 0;                         // X in the field's first frames after the battle
    CHECK(ProbeWant(in) == WantXMenu);
    in.framesSinceXPress = XPressFrames;
    in.fieldState = 0x11;                             // the trainer's words after the battle: read, thinned below
    CHECK(ProbeWant(in) & WantXMenu);
}

// What the field came up from: only a screen the X menu opened can give it back.
static void TestFieldCameFrom(void)
{
    const ProbeScene F = ProbeScene::Field, B = ProbeScene::Battle, O = ProbeScene::Other;
    FieldEntry e;
    CHECK(e.Step(F, true, -1, false) && !e.noMenu);   // the first field of a run: not known
    CHECK(!e.Step(F, true, 0, false));
    // A door: state 30, no scene for a while, the field again.
    CHECK(!e.Step(F, true, 30, false) && !e.Step(O, false, -1, false) && !e.Step(O, false, -1, false));
    CHECK(e.Step(F, true, -1, false) && e.noMenu);
    CHECK(!e.Step(F, true, 30, false) && e.noMenu);
    // Out again at once, before the field ever said "closed": not known.
    e.Step(O, false, -1, false);
    CHECK(e.Step(F, true, 0, false) && !e.noMenu);
    // The menu, then its Bag; also with a moment without a scene on both sides, and the state back at 0 before it goes.
    for (int last : { 4, 0 })
    {
        e.Step(F, true, 1, false); e.Step(F, true, 4, true); e.Step(F, true, last, false);
        e.Step(O, false, -1, false); e.Step(O, true, -1, false); e.Step(O, false, -1, false);
        CHECK(e.Step(F, true, 4, false) && !e.noMenu);
        e.Step(F, true, 0, false);
    }
    // The menu was up when the field went, whatever came (a scene we could not read).
    e.Step(F, true, 4, true);
    e.Step(O, false, -1, false);
    CHECK(e.Step(F, true, 4, false) && !e.noMenu);
    // Seen on the picture with a state that says otherwise.
    e.Step(F, true, 0, true);
    e.Step(O, false, -1, false);
    CHECK(e.Step(F, true, 0, false) && !e.noMenu);
    // A battle, also one with an evolution after it.
    e.Step(B, true, -1, false);
    CHECK(e.Step(F, true, 0, false) && e.noMenu);
    e.Step(B, true, -1, false); e.Step(O, true, -1, false);
    CHECK(e.Step(F, true, -1, false) && e.noMenu);
    e.Step(F, true, 0, false); e.Step(O, true, -1, false);
    CHECK(e.Step(F, true, 0, false) && !e.noMenu);    // the battle counts once
    // A story scene that goes on through another map and never says 0; and the menu open before it goes.
    e.Step(F, true, TalkState, false);
    e.Step(O, false, -1, false);
    CHECK(e.Step(F, true, -1, false) && e.noMenu);
    e.Step(F, true, TalkState, false); e.Step(F, true, 4, true);
    e.Step(O, false, -1, false);
    CHECK(e.Step(F, true, 4, false) && !e.noMenu);
}

// The field's probe open with nothing changing (a conversation, a story scene, the menu still up): one read in
// ThinEvery frames, the frames between thinned (gate open: the result stands), never closed.
static void TestFieldThinning(void)
{
    const int states[] = { 0x11, -1, 4 };
    for (int state : states)
    {
        ProbeInputs in = Field(state, 0);
        in.xmenuSettled = true;
        const uint32_t every = state == TalkState ? TalkGap : ThinEvery;
        uint32_t lastRead = 0, reads = 0, thinned = 0, closed = 0, gap = 0, maxGap = 0;
        for (uint32_t frame = 1; frame <= 30 * every; frame++)
        {
            in.framesSinceXMenuRead = frame - lastRead;   // what Actions.cpp stamps on each read
            const uint32_t want = ProbeWant(in);
            CHECK((want & (WantParty | WantBattle | ThinBattle)) == 0);
            CHECK(!((want & WantXMenu) && (want & ThinXMenu)));
            if (want & WantXMenu) { reads++; lastRead = frame; gap = 0; }
            else if (want & ThinXMenu) { thinned++; if (++gap > maxGap) maxGap = gap; }
            else closed++;
        }
        CHECK(reads == 30);                           // 1 in 3, 1 in 15 while someone talks
        CHECK(thinned == 30 * (every - 1));
        CHECK(closed == 0);
        CHECK(maxGap == every - 1);
    }
    // The battle probe's settled gap leaves the X menu at 1 in 3.
    for (uint32_t battleGap : { 1u, 3u, 15u, 30u, 60u })
    {
        ProbeInputs in = Field(0x11, 0);
        in.xmenuSettled = true;
        in.battleGap = battleGap;
        uint32_t lastRead = 0, reads = 0;
        for (uint32_t frame = 1; frame <= 30 * TalkGap; frame++)
        {
            in.framesSinceXMenuRead = frame - lastRead;
            const uint32_t want = ProbeWant(in);
            CHECK((want & (WantBattle | ThinBattle | SettledBattle)) == 0);
            if (want & WantXMenu) { reads++; lastRead = frame; }
        }
        CHECK(reads == 30);
    }
    // The menu seen in it after all: as before.
    {
        ProbeInputs in = Field(0x11, 0, false, true);
        in.xmenuSettled = true;
        in.framesSinceXMenuRead = ThinEvery - 1;
        CHECK(ProbeWant(in) == ThinXMenu);
        in.framesSinceXMenuRead = ThinEvery;
        CHECK(ProbeWant(in) == WantXMenu);
    }
    // The same with the menu still seen at state 0, and in the linger after it.
    ProbeInputs in = Field(0, 1000, false, true);
    in.xmenuSettled = true;
    in.framesSinceXMenuRead = 1;
    CHECK(ProbeWant(in) == ThinXMenu);
    in = Field(0, FieldLinger - 1);
    in.xmenuSettled = true;
    in.framesSinceXMenuRead = ThinEvery - 1;
    CHECK(ProbeWant(in) == ThinXMenu);
    in.framesSinceXMenuRead = ThinEvery;
    CHECK(ProbeWant(in) == WantXMenu);
    in.framesSinceActive = FieldLinger;               // the linger is over: closed, not thinned
    CHECK(ProbeWant(in) == 0);
}

// Every frame while something may change: an X press, an action,
// a result that has not held ThinSettle reads; and with the gate off.
static void TestFieldEveryFrame(void)
{
    ProbeInputs base = Field(0x11, 0);
    base.xmenuSettled = true;
    base.framesSinceXMenuRead = 1;                    // read last frame: thinned unless urgent
    CHECK(ProbeWant(base) == ThinXMenu);
    ProbeInputs in = base;
    for (uint32_t f = 0; f < XPressFrames; f++)
    {
        in.framesSinceXPress = f;
        CHECK(ProbeWant(in) == WantXMenu);
    }
    in.framesSinceXPress = XPressFrames;
    CHECK(ProbeWant(in) == ThinXMenu);
    in = base;
    in.fieldState = 0;
    in.framesInField = FieldEntryFrames - 1;          // back from a screen the menu opened: thinned too, once settled
    CHECK(ProbeWant(in) == ThinXMenu);
    in.framesSinceXMenuRead = ThinEvery;
    CHECK(ProbeWant(in) == WantXMenu);
    in.framesSinceXMenuRead = base.framesSinceXMenuRead;
    in.xmenuSettled = false;                          // the menu seen there: every frame until it is sure
    CHECK(ProbeWant(in) == WantXMenu);
    in.xmenuSettled = true;
    in.noMenuBefore = true;
    CHECK(ProbeWant(in) == ThinXMenu);                // after a battle: no entry window
    in = base;
    in.busy = true;
    CHECK(ProbeWant(in) == WantXMenu);
    in = base;
    in.xmenuSettled = false;                          // the menu just came or went
    CHECK(ProbeWant(in) == WantXMenu);
    in = base;
    in.gate = false;
    CHECK(ProbeWant(in) == WantAll);
}

static ProbeInputs MovesUp(void)
{
    ProbeInputs in;
    in.gate = true;
    in.scene = ProbeScene::Battle;
    in.battleGate = true;
    in.framesSinceMoves = 0;
    in.framesSinceMovesCame = PowerSettleFrames;
    in.powerSettled = true;
    in.framesSincePowerRead = 1;
    return in;
}

// Battle, the move list waiting for a choice, settled: 1 in battleGap (BattleSettledGap, or "perfgate gap N"); every
// frame during an action, while the 3-read confirmation is going (also after a settled read that disagreed), and
// without battle_gate; 1 in ThinEvery for PowerSettleFrames after the list came up and after R / a touch / an action.
static void TestBattleThinning(void)
{
    CHECK(MovesUp().battleGap == BattleSettledGap && BattleSettledGap == 15);
    for (uint32_t battleGap : { 1u, 3u, 15u, 30u, 60u })
    {
        ProbeInputs in = MovesUp();
        in.battleGap = battleGap;
        uint32_t lastRead = 0, reads = 0, thinned = 0, maxGap = 0, gap = 0;
        for (uint32_t frame = 1; frame <= 30 * battleGap; frame++)
        {
            in.framesSincePowerRead = frame - lastRead;   // what Actions.cpp stamps on each read
            const uint32_t want = ProbeWant(in);
            CHECK(want == (SettledBattle | WantBattle) || want == (SettledBattle | ThinBattle));
            if (want & WantBattle) { reads++; lastRead = frame; gap = 0; }
            else { thinned++; if (++gap > maxGap) maxGap = gap; }
        }
        CHECK(reads == 30 && thinned == 30 * (battleGap - 1));
        CHECK(maxGap == battleGap - 1);
    }
    ProbeInputs in = MovesUp();
    in.battleGap = 0;                                 // never below 1: every frame
    CHECK(ProbeWant(in) == (SettledBattle | WantBattle));
    in = MovesUp();
    in.framesSincePowerRead = BattleSettledGap - 1;
    CHECK(ProbeWant(in) == (SettledBattle | ThinBattle));
    in.framesSincePowerRead = BattleSettledGap;
    CHECK(ProbeWant(in) == (SettledBattle | WantBattle));
    in = MovesUp();
    CHECK(ProbeWant(in) == (SettledBattle | ThinBattle));
    for (uint32_t f = 0; f < PowerSettleFrames; f++)
    {
        ProbeInputs a = in;
        a.framesSinceMovesCame = f;                   // the list just came up: its button slides in
        CHECK(ProbeWant(a) == ThinBattle);            // one frame in ThinEvery, not the settled gap
        a.framesSincePowerRead = ThinEvery;
        CHECK(ProbeWant(a) == WantBattle);
        a = in;
        a.framesSincePowerInput = f;                  // R or a touch on the button
        CHECK(ProbeWant(a) == ThinBattle);
        a.framesSincePowerRead = ThinEvery;
        CHECK(ProbeWant(a) == WantBattle);
        a.framesSincePowerRead = 1;
        a.powerSettled = false;                       // the first sighting: every frame
        CHECK(ProbeWant(a) == WantBattle);
    }
    ProbeInputs a = in;
    a.powerSettled = false;                           // a sighting to confirm: 3 reads in 3 frames
    CHECK(ProbeWant(a) == WantBattle);
    a = in;
    a.busy = true;
    CHECK(ProbeWant(a) == WantBattle);
    a = in;
    a.battleGate = false;                             // the list not known: every frame, as before
    CHECK(ProbeWant(a) == WantBattle);
    a = in;
    a.framesSinceMoves = MovesLinger - 1;             // the list gone a moment: still open, thinned
    CHECK(ProbeWant(a) == (SettledBattle | ThinBattle));
    a.framesSinceMoves = MovesLinger;                 // closed, not thinned
    CHECK(ProbeWant(a) == 0);
    a = in;
    a.gate = false;
    CHECK(ProbeWant(a) == WantAll);
    // The X menu's Thin bit never shows in battle, nor the battle's in the field.
    CHECK((ProbeWant(in) & ThinXMenu) == 0);
}

// The HUD's fade check: two black frames in a row, or the first one a layer meets.
static void TestReadPace(void)
{
    // A game at 30 or 60 fps: every picture is read. Uneven frames too.
    ReadPace p;
    for (uint64_t t = 1000; t < 3000; t += 33) CHECK(p.Due(t, ReadGap));
    p.Reset();
    for (uint64_t i = 0; i < 120; i++) CHECK(p.Due(5000 + i * 50 / 3 + i % 3, ReadGap));
    // A loading screen: 290 swaps a second for a second, at most one read in 12 ms, in the dark one in 30.
    for (const uint32_t gap : { ReadGap, BlackGap })
    {
        p.Reset();
        int reads = 0;
        uint64_t last = 0;
        for (int i = 0; i < 290; i++)
        {
            const uint64_t t = 9000 + (uint64_t)i * 1000 / 290;
            if (!p.Due(t, gap)) { CHECK(t - last < gap); continue; }
            CHECK(reads == 0 || t - last >= gap);
            last = t;
            reads++;
        }
        CHECK(reads >= (int)(1000 / (gap + 4)) && reads <= (int)(1000 / gap) + 1);
    }
    CHECK(p.Due(5, BlackGap));                       // a clock that went back doesn't stop the reads
    p.Reset();
    CHECK(p.Due(6, BlackGap));                       // after a reset at once
}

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

    // How long to the next read: a picture that isn't black, FadeGap; everything else sooner.
    BlackWatch g;
    CHECK(g.Gap() == ReadGap);                       // a layer's first read
    g.Note(false);
    CHECK(g.Gap() == FadeGap);
    g.Note(true);
    CHECK(!g.StepAside() && g.Gap() == ReadGap);     // a flash or a fade: the next picture says
    g.Note(true);
    CHECK(g.StepAside() && g.Gap() == BlackGap);
    g.Note(false);
    CHECK(g.Gap() == FadeGap);
    CHECK(!g.Due(true, false) && g.Gap() == ReadGap); // the layers went: the next one reads at once
    // A fade in a battle's way in (50 pictures a second): 11 reads a second, and the HUD aside within 120 ms.
    BlackWatch f;
    ReadPace pace;
    int n = 0;
    uint64_t aside = 0;
    for (uint64_t ms = 0; ms < 2000 && aside == 0; ms += 20)
        if (f.Due(true, true) && pace.Due(ms, f.Gap()))
        {
            n++;
            f.Note(ms >= 1010);
            if (f.StepAside()) aside = ms;
        }
    CHECK(n >= 10 && n <= 14);
    CHECK(aside >= 1010 && aside <= 1130);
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
    // gap N: the settled battle probe's gap, clamped to 1..60, answered; log on|off; neither touches the bits.
    std::string reply;
    CHECK(BattleGap() == BattleSettledGap);
    CHECK(ParseCommand("gap 30", bits, &reply) && bits == ProbeGate && BattleGap() == 30);
    CHECK(reply == "perfgate: battle probe gap 30 (settled: 1 read in 30 frames)");
    CHECK(ParseCommand(" GAP  3 ", bits, &reply) && BattleGap() == 3 && reply.find("gap 3 ") != std::string::npos);
    CHECK(ParseCommand("gap 0", bits, &reply) && BattleGap() == BattleGapMin);
    CHECK(ParseCommand("gap 999999", bits, &reply) && BattleGap() == BattleGapMax);
    CHECK(ParseCommand("gap", bits, &reply) && BattleGap() == BattleGapMax && reply.find("gap 60 ") != std::string::npos);
    CHECK(!ParseCommand("gap fast", bits, &reply) && BattleGap() == BattleGapMax);
    CHECK(!ParseCommand("gap -3", bits, &reply) && BattleGap() == BattleGapMax);
    CHECK(!ParseCommand("gap 1234567", bits, &reply) && BattleGap() == BattleGapMax);
    CHECK(ParseCommand("gap 15", bits) && BattleGap() == 15);   // no reply wanted
    CHECK(!LogOn());                                  // off by default
    CHECK(ParseCommand("log on", bits, &reply) && LogOn() && reply == "perfgate: log on" && bits == ProbeGate);
    CHECK(ParseCommand("status", bits, &reply)
          && reply == "perfgate: probes gated, black check always, battle always; battle probe gap 15, log on");
    CHECK(ParseCommand("log off", bits, &reply) && !LogOn() && reply == "perfgate: log off");
    CHECK(!ParseCommand("log maybe", bits, &reply));
    const std::string usage = Usage;
    CHECK(usage.find("gap N") != std::string::npos && usage.find("log on|off") != std::string::npos
          && usage.find("battle on|off") != std::string::npos);
    // The Z / Burst hold: 30 frames, or 10 settled reads.
    CHECK(PowerHold(false) == 30 && PowerHold(true) == 150);
    SetBattleGap(3);
    CHECK(PowerHold(true) == 30);
    SetBattleGap(1);
    CHECK(PowerHold(true) == 30);
    SetBattleGap(30);
    CHECK(PowerHold(true) == 300 && PowerHold(false) == 30);
    SetBattleGap(BattleSettledGap);
    CHECK(Describe(ProbeGate) == "perfgate: probes gated, black check always, battle always");
    CHECK(Describe(0) == "perfgate: probes always, black check always, battle always");
    Set(0xFF);
    CHECK(Get() == (ProbeGate | BlackGate | BattleGate));
    Set(0);
    CHECK(Get() == 0);
}

// "perfgate log on": a line once a second with the menu and the counts of that second; nothing while off.
static void TestLogLine(void)
{
    std::string line;
    SetLog(false);
    CountBattleRead();
    CHECK(!TakeLogLine(5000, line) && line.empty());
    SetLog(true);
    CHECK(!TakeLogLine(10000, line));                 // the second starts here
    NoteMenu(LogMenu::Moves);
    for (int i = 0; i < 4; i++) CountBattleRead();
    for (int i = 0; i < 56; i++) CountBattleThinned();
    for (int i = 0; i < 10; i++) CountFadeRead();
    CHECK(!TakeLogLine(10999, line) && line.empty());
    CHECK(TakeLogLine(11000, line));
    CHECK(line == "perfgate: move list, 1000 ms: battle probe 4 reads, 56 thinned; x menu 0 reads; fade check 10 reads; gap 15");
    NoteMenu(LogMenu::Command);
    CountXMenuRead();
    CHECK(!TakeLogLine(11500, line));
    CHECK(TakeLogLine(12004, line));
    CHECK(line == "perfgate: command menu, 1004 ms: battle probe 0 reads, 0 thinned; x menu 1 reads; fade check 0 reads; gap 15");
    NoteMenu(LogMenu::Other);
    CHECK(TakeLogLine(13004, line) && line.compare(0, 21, "perfgate: other, 1000") == 0);
    SetLog(false);
    CHECK(!TakeLogLine(20000, line));
}

static void TestSettingsKeys(void)
{
    std::vector<std::string> warnings;
    Settings s = ParseSettings("", warnings);
    CHECK(s.probeGate && s.blackGate && s.battleGate);      // on by default
    CHECK(ParseSettings(DefaultSettingsText(), warnings).probeGate);
    s = ParseSettings("[perf]\nprobe_gate = off\nblack_check = always\nbattle_gate = off\n", warnings);
    CHECK(!s.probeGate && !s.blackGate && !s.battleGate);   // the way back
    warnings.clear();
    s = ParseSettings("[perf]\nprobe_gate = on\nblack_check = gated\n", warnings);
    CHECK(warnings.empty());
    CHECK(s.probeGate && s.blackGate);
    s = ParseSettings("[perf]\nbattle_gate = off\n", warnings);
    CHECK(warnings.empty());
    CHECK(!s.battleGate && s.probeGate);
    warnings.clear();
    s = ParseSettings("[perf]\nprobe_gate = yes\nblack_check = sometimes\n", warnings);
    CHECK(warnings.size() == 2);
    CHECK(s.probeGate && s.blackGate);               // a bad value leaves the default
}

int main()
{
    TestGateOff();
    TestField();
    TestFieldSequence();
    TestOtherScenes();
    TestFieldEntry();
    TestFieldCameFrom();
    TestFieldThinning();
    TestFieldEveryFrame();
    TestBattleThinning();
    TestReadPace();
    {
        // The lower screen's window over a lit 30 fps page: a dozen looks a second at most, black for good after two in a row.
        ReadPace p; uint32_t reads = 0;
        for (uint64_t ms = 1000; ms < 2000; ms += 33) reads += p.Due(ms, PanelGap(0, false));
        CHECK(reads >= 9 && reads <= 12);
        CHECK(p.Due(2100, PanelGap(0, false)) && p.Due(2133, PanelGap(1, false)));   // black once: the next picture tells
        CHECK(PanelGap(2, false) == BlackGap && PanelGap(0, true) == ReadGap && PanelGap(5, true) == ReadGap);
    }
    TestBlackWatch();
    TestCommand();
    TestLogLine();
    TestSettingsKeys();
    std::printf("perf_gate_test: %d checks, %d failures\n", s_checks, s_failures);
    return s_failures == 0 ? 0 : 1;
}
