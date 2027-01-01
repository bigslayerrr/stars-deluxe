// A probe the gate skips ([perf] probe_gate / battle_gate, PerfGate.cpp) leaves no stale result. The shipped
// Actions.cpp runs here with the game behind it stubbed: each frame is the plugin thread's ActionsUpdate (which
// asks PerfGate which probes run), the battle screen's word on the move list, then the OSD callback on a fake
// bottom screen painted with the probes' own tables. Checked through ActionProbeFlags / ActionPowerIsBurst:
//   SKIP   a probe that doesn't run reads as not seen (X menu, page 2, Party list)
//   AGE    a Mega / Z / Burst result and the Z rows count for 2 frames after the battle probe last ran
//   RESTART after more than MovesLinger frames without the battle probe, its 3-frame confirmation starts over;
//          a shorter gap keeps it
//   REFRESH Pokémon Refresh's own probe runs in Refresh and its picker only, whether or not an action runs
//   THIN   a frame the gate thins out (gate open, read skipped: PerfGate::ThinEvery) keeps the X menu and battle
//          results; a menu that goes meanwhile is noticed within 3 frames; no entry window after a battle
//   SAME   the X menu (opened in a conversation) and the battle button (from the move list coming up, after R) show
//          after as many frames as with every frame read; the battle button's confirmation counts reads
//   SLOW   the battle probe, settled on the move list, reads 1 in PerfGate::BattleGap (15, "perfgate gap N"); the
//          X menu stays at 1 in 3; a settled Z with its shine low holds as many reads as at 1 in 3
//   FORCE  every frame again, from the pass it shows, for PowerSettleFrames: the list coming up, back from the
//          target choice, the second Pokémon's list in a double, R / a touch / the move details closing, an action;
//          and a settled read that disagrees, until 3 reads agree
// Build and run: make -C tests

#include <3ds/types.h>
#include <string>

// The console-only declarations Actions.cpp calls (#ifdef __3DS__ in their headers); stubbed below.
namespace OneScreen
{
    bool PelagoDetected(u32 sceneManager, const std::string &scene);
    bool FestivalPlazaDetected(u32 sceneManager, const std::string &scene);
    bool FestivalPlazaWatchActive(void);
    bool OnlineSessionActive(void);
    bool OnlineFlowPlazaQuitAsked(void);
}

static u64 g_ms = 1000;           // the console's clock: a frame of 60 fps later each frame
static u64 osGetTime(void) { return g_ms; }

#include "../Sources/Actions.cpp"

#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

using namespace OneScreen;

static int s_checks = 0, s_failures = 0;
#define CHECK(cond)                                                                       \
    do                                                                                    \
    {                                                                                     \
        s_checks++;                                                                       \
        if (!(cond))                                                                      \
        {                                                                                 \
            s_failures++;                                                                 \
            std::printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond);                   \
        }                                                                                 \
    } while (0)

// --- the game behind Actions.cpp ------------------------------------------------------------
static std::string g_scene = "";
static int g_fieldState = 0;      // FieldState() in the field: 0 walking, 0x11 talking
static u32 g_xPresses = 0;        // X presses the game has seen
static u8 g_bottom[320 * 240 * 3];

namespace OneScreen
{
    std::string SceneModule(u32) { return g_scene; }
    int FieldState(u32) { return g_scene == SceneField ? g_fieldState : -1; }
    BattleState ReadBattle(u32) { return BattleState(); }
    u32 MoveLearnWorldFlags(u32) { return 0; }
    u32 QuickSaveWorldFlags(u32) { return 0; }
    bool QuickSaveRunning(void) { return false; }
    u32 BoxWorldFlags(u32) { return 0; }
    void ButtonsStick(s32, s32, u32) {}
    u32 ButtonsXPresses(void) { return g_xPresses; }
    void ButtonsActionSet(u32) {}
    void InputCaptureBegin(u32, bool, bool, u32) {}
    void InputCaptureEnd(u32) {}
    u32 InputCaptureRequest(void) { return 0; }
    void CursorActionTouch(bool, u32, u32) {}
    float WidescreenSqueeze(void) { return 1.0f; }
    namespace UI { namespace Record { void Init(void) {} } }
    const Settings &GetSettings(void) { static Settings s; return s; }
    static const ActionDef s_noAction = { "none", "", ActionCond(), {} };
    const ActionDef &QuickSaveAction(void) { return s_noAction; }
    const ActionDef &QuickSaveFromMenuAction(void) { return s_noAction; }
    bool PelagoDetected(u32, const std::string &) { return false; }
    u32 PelagoBottomProbe::Update(u32) { m_candidate = m_hits = m_askHits = m_askAge = 0; return 0; }   // never watching here
    u32 PelagoBottomFlagsAt(const Match::Source &, bool) { return 0; }
    bool PelagoMessageAt(const Match::Source &, float, bool) { return false; }
    const ActionDef &PelagoLeaveAction(bool) { return s_noAction; }
    bool FestivalPlazaDetected(u32, const std::string &) { return false; }
    bool FestivalPlazaWatchActive(void) { return false; }
    const std::vector<SamplePoint> &FestivalPlazaSamplePoints() { static std::vector<SamplePoint> v; return v; }
    u32 FestivalPlazaProbe::Update(FestivalView) { m_hubHits = m_quitHits = m_quitAge = 0; return 0; }
    FestivalView DecodeFestivalPlazaAt(const Match::Source &, bool) { return FestivalView::Other; }
    bool OnlineSessionActive(void) { return false; }
    bool OnlineFlowPlazaQuitAsked(void) { return false; }
}

// --- the bottom screen ----------------------------------------------------------------------
static void Clear(void)
{
    // A purple no probe takes for anything.
    for (u32 i = 0; i < 320 * 240; i++)
        EncodePixel(g_bottom + i * 3, GSP_BGR8_OES, 128, 0, 128);
}
static void Put(int x, int y, u8 r, u8 g, u8 b) { EncodePixel(g_bottom + (y * 320 + x) * 3, GSP_BGR8_OES, r, g, b); }
static void Put(const PixelProbe &p) { Put(p.x, p.y, p.r, p.g, p.b); }

static void PaintXMenu(void)   // page 2: its arrow too
{
    for (const PixelProbe &p : XMenuProbe) Put(p);
    Put(XMenuBackground[0]);
    Put(XMenuPage2Probe);
}
static void PaintPartyList(void)
{
    for (const Match::Want &p : PartyListPoints) Put(p.x, p.y, p.target.r, p.target.g, p.target.b);
}
static void PaintMega(void)
{
    for (int i = 0; i < 8; i++)
    {
        const BattlePowerPixel &c = BattlePowerReference[0][i];
        Put(BattlePowerPoints[0][i].x, BattlePowerPoints[0][i].y, c.r, c.g, c.b);
    }
}
static void PaintBurst(void)
{
    for (int i = 0; i < 12; i++)
    {
        const BattlePowerPixel &c = BattleBurstReference[i];
        Put(BattleBurstPoints[i].x, BattleBurstPoints[i].y, c.r, c.g, c.b);
    }
}
static void PaintZ(int points)    // the Z button, its first `points` of 8 (a shine frame: fewer)
{
    for (int i = 0; i < points && i < 8; i++)
    {
        const BattlePowerPixel &c = BattlePowerReference[1][i];
        Put(BattlePowerPoints[1][i].x, BattlePowerPoints[1][i].y, c.r, c.g, c.b);
    }
}
static void PaintZRows(u8 rows)   // the Moves menu's gold Z rows
{
    for (int row = 0; row < 4; row++)
        if ((rows >> row) & 1)
            for (int col = 0; col < 3; col++)
                Put(BattleZPoints[row][col].x, BattleZPoints[row][col].y, 240, 190, 60);
}

// --- one frame --------------------------------------------------------------------------------
// moveList: the battle screen's word on the game's move list this pass (-1: nothing said).
static void Frame(int moveList = -1)
{
    std::vector<std::string> log;
    g_ms += 17;
    ActionsUpdate(0, log);
    if (moveList >= 0)
        ActionMoveListUp(moveList != 0);
    CTRPluginFramework::Screen bottom;
    bottom.IsTop = false;
    bottom.pixels = g_bottom;
    CTRPluginFramework::OSD::s_callback(bottom);
}
static void Frames(int n, int moveList = -1)
{
    for (int i = 0; i < n; i++) Frame(moveList);
}
// The battle screen's view: it reads the flags in its own update, after ActionsUpdate and its word on the move
// list, and the game may present (the OSD callback) only after that. `before`: ActionProbeFlags at that point.
static void FrameSampled(int moveList, u32 &before)
{
    std::vector<std::string> log;
    g_ms += 17;
    ActionsUpdate(0, log);
    if (moveList >= 0)
        ActionMoveListUp(moveList != 0);
    before = ActionProbeFlags();
    CTRPluginFramework::Screen bottom;
    bottom.IsTop = false;
    bottom.pixels = g_bottom;
    CTRPluginFramework::OSD::s_callback(bottom);
}
// As the shipped code runs: the battle screen's snapshot (its word on the list: up, the game's list object, the
// Pokémon it asks) every second pass, after ActionsUpdate; `input`: R, a new touch or the move details closing
// this pass (BattleScreenUpdate's ActionPowerInput, after ActionsUpdate, before the game presents).
// `before`: ActionProbeFlags where the battle screen reads them (FrameSampled).
static void FrameSaid(int moveList, u32 list = 0, u8 chooser = 0, bool input = false, u32 *before = nullptr)
{
    std::vector<std::string> log;
    ActionsUpdate(0, log);
    if (s_frames % 2 == 0)
        ActionMoveListUp(moveList != 0, true, moveList ? list : 0, moveList ? chooser : 0);
    if (input) ActionPowerInput();
    if (before) *before = ActionProbeFlags();
    CTRPluginFramework::Screen bottom;
    bottom.IsTop = false;
    bottom.pixels = g_bottom;
    CTRPluginFramework::OSD::s_callback(bottom);
}
// What the gate asked of the probes this frame.
static bool Read(u32 want) { return (s_probeWant & want) != 0; }
static bool Thinned(u32 thin) { return (s_probeWant & thin) != 0; }
static bool Has(u32 bits) { return (ActionProbeFlags() & bits) == bits; }
static bool HasAny(u32 bits) { return (ActionProbeFlags() & bits) != 0; }
static const u32 XBits = WorldXMenu | WorldXMenuPage2;
static const u32 ZRowsBits = WorldBattleZList | (0x05u << 12);   // rows 0 and 2

// SKIP: the frame after one that saw them, the probes are skipped with the menus still on the screen.
static void TestSkippedReadsFalse(void)
{
    // want == 0: all three. Gate off, every probe runs; then "perfgate probes on" in a scene that needs none.
    PerfGate::Set(0);
    g_scene = "Zukan";
    Clear();
    PaintXMenu();
    PaintPartyList();
    Frame();
    CHECK(Has(XBits | WorldPartyList));
    PerfGate::Set(PerfGate::ProbeGate);
    Frame();
    CHECK(!HasAny(XBits | WorldPartyList));
    Frame();
    CHECK(!HasAny(XBits | WorldPartyList));

    // No WantXMenu (the Party screen): X menu and page 2 false. The field just came up: the X menu probe runs.
    g_scene = SceneField;
    Clear();
    PaintXMenu();
    Frame();
    CHECK(Has(XBits));
    g_scene = SceneParty;
    Frame();
    CHECK(!HasAny(XBits));
    CHECK(!HasAny(WorldPartyList));   // that probe ran and saw no list

    // No WantParty (back in the field): the Party list false.
    Clear();
    PaintPartyList();
    Frame();
    CHECK(Has(WorldPartyList));
    g_scene = SceneField;
    Frame();
    CHECK(!HasAny(WorldPartyList));
    CHECK(!HasAny(XBits));            // that probe ran and saw no menu
}

// Confirms `paint`'s button with the move list up (3 frames), then takes the list away: the probe runs
// MovesLinger - 1 more frames on the same screen, then the gate skips it. Leaves it at the last frame it ran.
static void ConfirmThenListGone(void (*paint)(void), u8 zRows)
{
    Clear();
    paint();
    PaintZRows(zRows);
    Frames(3, 1);
    Frames(PerfGate::MovesLinger - 1, 0);
}

// AGE: frames after the battle probe last ran, the results count at 1 and 2, not from 3.
static void TestAgeLimit(void)
{
    PerfGate::Set(PerfGate::ProbeGate | PerfGate::BattleGate);
    g_scene = SceneBattle;
    ActionSetBurstAllowed(false);

    ConfirmThenListGone(PaintMega, 0x05);
    CHECK(Has(WorldBattleMega | ZRowsBits));      // fresh (age 0)
    CHECK(!ActionPowerIsBurst());
    for (int age = 1; age <= 8; age++)
    {
        Frame(0);
        if (age <= 2)
            CHECK(Has(WorldBattleMega | ZRowsBits));
        else
            CHECK(!HasAny(WorldBattleMega | WorldBattleZ | WorldBattleZList | WorldBattleZSlotMask));
    }

    // Ultra Burst: the Mega flag and ActionPowerIsBurst.
    ConfirmThenListGone(PaintBurst, 0);
    CHECK(ActionPowerIsBurst());
    CHECK(Has(WorldBattleMega));
    for (int age = 1; age <= 8; age++)
    {
        Frame(0);
        CHECK(ActionPowerIsBurst() == (age <= 2));
        CHECK(Has(WorldBattleMega) == (age <= 2));
    }
}

// RESTART: seen again `age` frames after the probe last ran. Returns the frames the first sightings
// take until the Mega flag reads (1: at once, as before the gap; 3: confirmed afresh).
static int FramesToSeeAgain(u32 age)
{
    ConfirmThenListGone(PaintMega, 0);
    if (!Has(WorldBattleMega)) return -1;
    Frames(age - 1, 0);   // skipped: the list is gone
    for (int n = 1; n <= 5; n++)
    {
        Frame(1);         // the list is back: the probe runs this pass
        if (Has(WorldBattleMega)) return n;
    }
    return 99;
}

static void TestConfirmationRestart(void)
{
    PerfGate::Set(PerfGate::ProbeGate | PerfGate::BattleGate);
    g_scene = SceneBattle;
    ActionSetBurstAllowed(false);

    // The first sighting takes 3 frames.
    Clear();
    Frames(PerfGate::MovesLinger + 5, 0);
    PaintMega();
    Frame(1);
    CHECK(!HasAny(WorldBattleMega));
    Frame(1);
    CHECK(!HasAny(WorldBattleMega));
    Frame(1);
    CHECK(Has(WorldBattleMega));

    // Off longer than MovesLinger: the full 3 frames again.
    const int longGap = FramesToSeeAgain(PerfGate::MovesLinger + 1);
    CHECK(longGap == 3);
    const int longerGap = FramesToSeeAgain(PerfGate::MovesLinger + 40);
    CHECK(longerGap == 3);
    // Off for MovesLinger frames or fewer: the confirmation holds, seen at once.
    const int atLinger = FramesToSeeAgain(PerfGate::MovesLinger);
    CHECK(atLinger == 1);
    const int shortGap = FramesToSeeAgain(5);
    CHECK(shortGap == 1);
    std::printf("restart: seen again after %u frames off: %d frame(s); %u: %d; %u: %d; 5: %d\n",
                PerfGate::MovesLinger + 1, longGap, PerfGate::MovesLinger + 40, longerGap,
                PerfGate::MovesLinger, atLinger, shortGap);
}

// REFRESH: no action runs here, as after the one that opened Refresh has ended. The screen keeps the back
// icon's colours, so a probe that goes on after leaving would still see it.
static void TestRefreshStops(void)
{
    PerfGate::Set(PerfGate::ProbeGate | PerfGate::BattleGate);
    Clear();
    Put(22, 216, 139, 212, 255);
    Put(6, 228, 97, 195, 255);
    for (const char *scene : { "Kawaigari", "ParurePokeList" })
    {
        g_scene = scene;
        Frame();
        CHECK(s_refresh.page && RefreshIconShown(1));
        g_scene = "";           // between the two scenes
        Frame();
        CHECK(!s_refresh.page && !RefreshIconShown(1));
        g_scene = SceneField;
        Frame();
        CHECK(!s_refresh.page && !RefreshIconShown(1));
    }
}

// Into the field from a battle (no entry window), in a conversation: the X menu probe's gate is open and settles
// to one read in 3. Leaves the X menu painted, seen, and the last frame a read.
static bool FieldConversationThinned(void)
{
    PerfGate::Set(PerfGate::ProbeGate | PerfGate::BattleGate);
    g_fieldState = 0x11;
    g_scene = SceneBattle;
    Clear();
    Frames((int)PerfGate::XPressFrames + 5, 0);   // no X press in the window either
    g_scene = SceneField;
    PaintXMenu();
    for (int i = 0; i < 12; i++)
    {
        Frame();
        if (Read(PerfGate::WantXMenu) && i >= 6) return Has(XBits);
    }
    return false;
}

static void TestThinnedKeeps(void)
{
    // After a battle the field's first frames don't read the X menu (walking).
    PerfGate::Set(PerfGate::ProbeGate | PerfGate::BattleGate);
    g_fieldState = 0;
    g_scene = SceneBattle;
    Clear();
    PaintXMenu();
    Frames((int)PerfGate::XPressFrames + 5, 0);   // no X press in the window
    g_scene = SceneField;
    Frame();
    CHECK(s_probeWant == 0);
    CHECK(!HasAny(XBits));
    // Back from a screen the menu opened (the Bag): they do.
    g_scene = "Bag";
    Frame();
    g_scene = SceneField;
    Frame();
    CHECK(Read(PerfGate::WantXMenu));
    CHECK(Has(XBits));

    // X menu: settled in a conversation, 1 in 3, seen on every frame, thinned ones too; party closed (false).
    CHECK(FieldConversationThinned());
    int reads = 0, thinned = 0;
    for (int i = 0; i < 30; i++)
    {
        Frame();
        reads += Read(PerfGate::WantXMenu) ? 1 : 0;
        thinned += Thinned(PerfGate::ThinXMenu) ? 1 : 0;
        CHECK(Has(XBits));
        CHECK(!HasAny(WorldPartyList));
    }
    CHECK(reads == 10 && thinned == 20);
    std::printf("thin: X menu in a conversation, 30 frames: %d reads, %d thinned\n", reads, thinned);

    // The menu goes right after a read: kept on the thinned frames, false at the next read, within 3 frames.
    CHECK(FieldConversationThinned());
    Clear();
    int noticed = 0, keptOnThinned = 0, thinFrames = 0;
    for (int n = 1; n <= 6 && !noticed; n++)
    {
        Frame();
        if (Thinned(PerfGate::ThinXMenu)) { thinFrames++; keptOnThinned += Has(XBits) ? 1 : 0; }
        if (!HasAny(XBits)) noticed = n;
    }
    CHECK(thinFrames == 2 && keptOnThinned == 2);
    CHECK(noticed >= 1 && noticed <= 3);
    std::printf("thin: a menu gone during thinning noticed after %d frame(s)\n", noticed);

    // A closed gate still writes false at once: from the thinned field into the Party screen.
    CHECK(FieldConversationThinned());
    g_scene = SceneParty;
    Frame();
    CHECK(!HasAny(XBits));
    g_scene = SceneField;

    // Battle: the button confirmed, the list up past PowerSettleFrames: 1 in 3, and the Mega flag and Z rows
    // stand on every frame, also where the battle screen reads them (before the game presents).
    g_scene = SceneBattle;
    Clear();
    Frames((int)PerfGate::MovesLinger + 5, 0);
    PaintMega();
    PaintZRows(0x05);
    Frames((int)PerfGate::PowerSettleFrames + 5, 1);
    CHECK(Has(WorldBattleMega | ZRowsBits));
    reads = thinned = 0;
    int keptBefore = 0, keptAfter = 0;
    for (int i = 0; i < 30; i++)
    {
        u32 before = 0;
        FrameSampled(1, before);
        reads += Read(PerfGate::WantBattle) ? 1 : 0;
        thinned += Thinned(PerfGate::ThinBattle) ? 1 : 0;
        keptBefore += (before & (WorldBattleMega | ZRowsBits)) == (WorldBattleMega | ZRowsBits) ? 1 : 0;
        keptAfter += Has(WorldBattleMega | ZRowsBits) ? 1 : 0;
    }
    CHECK(reads == (int)(30 / PerfGate::BattleGap()) && thinned == 30 - reads);   // 1 in 15 (SLOW)
    CHECK(keptBefore == 30 && keptAfter == 30);
    std::printf("thin: move list, 30 frames: %d reads, %d thinned, Mega seen %d/%d (battle screen's view / after)\n",
                reads, thinned, keptBefore, keptAfter);
    // Burst the same: ActionPowerIsBurst through the thinned frames.
    ActionSetBurstAllowed(true);
    Clear();
    PaintBurst();
    ActionPowerInput();                           // the change came with R (a new button needs no less)
    Frames((int)PerfGate::PowerSettleFrames + 5, 1);
    int burst = 0;
    for (int i = 0; i < 9; i++) { Frame(1); burst += ActionPowerIsBurst() ? 1 : 0; }
    CHECK(burst == 9);
    ActionSetBurstAllowed(false);
    // The list goes: the gate closes MovesLinger frames later and the results expire 2 frames after (AGE).
    Frames((int)PerfGate::MovesLinger, 0);
    CHECK(s_probeWant == 0);
    Frames(2, 0);
    CHECK(!HasAny(WorldBattleMega | WorldBattleZ | WorldBattleZList));
}

// Frames from the move list coming up until the Mega flag reads, the button painted `paintAt` frames after it.
static int FramesToButton(int paintAt)
{
    g_scene = SceneBattle;
    Clear();
    Frames((int)PerfGate::MovesLinger + 5, 0);    // the command menu: closed, confirmation gone
    for (int n = 1; n <= 200; n++)
    {
        if (n == paintAt + 1) PaintMega();
        Frame(1);
        if (Has(WorldBattleMega)) return n - paintAt;
    }
    return -1;
}

// Thinning on the move list (no button), then `paint` changes the screen: frames until `bits` read.
// `withR`: the change came with R / a touch (ActionPowerInput, as the battle screen calls it).
static int FramesToChange(void (*paint)(void), u32 bits, bool withR)
{
    g_scene = SceneBattle;
    Clear();
    Frames((int)PerfGate::MovesLinger + 5, 0);
    Frames((int)PerfGate::PowerSettleFrames + 5, 1);
    while (!Read(PerfGate::WantBattle)) Frame(1);  // the last frame read: the next two are thinned
    paint();
    if (withR) ActionPowerInput();
    for (int n = 1; n <= 30; n++)
    {
        Frame(1);
        if (Has(bits)) return n;
    }
    return -1;
}

static void TestSameDelays(void)
{
    PerfGate::Set(PerfGate::ProbeGate | PerfGate::BattleGate);
    ActionSetBurstAllowed(false);
    // The move list comes up with its button (at once, or sliding in later): one frame in ThinEvery until the first
    // sighting, then every frame: 3 to 5 frames from the button (every frame read: 3).
    const int soon = 3 + (int)PerfGate::ThinEvery - 1;
    const int at[] = { 0, 1, 5, 20, 45, (int)PerfGate::PowerSettleFrames - 3 };
    for (int paintAt : at)
    {
        const int n = FramesToButton(paintAt);
        CHECK(n >= 3 && n <= soon);
        std::printf("same: button painted %d frame(s) after the move list: Mega flag after %d\n", paintAt, n);
    }
    // R (or a tap) and the button changes: the same.
    ActionSetBurstAllowed(true);
    const int r = FramesToChange(PaintBurst, WorldBattleMega, true);
    CHECK(r >= 3 && r <= soon && ActionPowerIsBurst());
    ActionSetBurstAllowed(false);
    // A sighting during thinning (none expected without R or a new list): confirmed 2 frames after the read that
    // first saw it, so within 2 + 3 frames, not 3 thinned reads (up to 9).
    const int late = FramesToChange(PaintMega, WorldBattleMega, false);
    CHECK(late >= 3 && late <= (int)(PerfGate::BattleGap() - 1 + 3));
    std::printf("same: after R %d frames; a sighting during thinning confirmed after %d\n", r, late);

    // The X menu opening in a conversation: X pressed, the menu slides in `d` frames later; seen on its first frame.
    const int slide[] = { 0, 1, 4, 12 };
    for (int d : slide)
    {
        CHECK(FieldConversationThinned());
        Clear();
        Frames(9);                                 // the conversation, thinned again, the menu not up
        CHECK(!HasAny(XBits));
        g_xPresses++;
        int seen = -1;
        for (int n = 1; n <= 30 && seen < 0; n++)
        {
            if (n == d + 1) PaintXMenu();
            Frame();
            if (Has(XBits)) seen = n - d;
        }
        CHECK(seen == 1);
        std::printf("same: X menu sliding in %d frame(s) after X in a conversation: seen on frame %d of it\n", d, seen);
    }
    g_fieldState = 0;
}

// --- SLOW / FORCE ------------------------------------------------------------------------------
static const u32 ListA = 0x30001000, ListB = 0x30002000;   // the game's move list objects
static bool SettledRead(void) { return Read(PerfGate::WantBattle) && (s_probeWant & PerfGate::SettledBattle); }
static bool Watchful(void) { return (Read(PerfGate::WantBattle) || Thinned(PerfGate::ThinBattle)) && !(s_probeWant & PerfGate::SettledBattle); }
static bool EveryFrameRead(void) { return Read(PerfGate::WantBattle) && !(s_probeWant & PerfGate::SettledBattle); }

// The move list up with `paint`'s button, settled: confirmed and past PowerSettleFrames. Ends on a settled read.
static void SettleOnList(void (*paint)(void), u32 list = ListA, u8 chooser = 0)
{
    g_scene = SceneBattle;
    Clear();
    for (int i = 0; i < (int)PerfGate::MovesLinger + 5; i++) FrameSaid(0);   // the command menu: closed
    paint();
    for (int i = 0; i < (int)PerfGate::PowerSettleFrames + 5; i++) FrameSaid(1, list, chooser);
    while (!SettledRead()) FrameSaid(1, list, chooser);
}
// Battle probe reads in `frames` frames of the list (and how many of them settled ones).
static int ReadsOver(int frames, u32 list = ListA, u8 chooser = 0, int *thinned = nullptr)
{
    int reads = 0;
    for (int i = 0; i < frames; i++)
    {
        FrameSaid(1, list, chooser);
        reads += Read(PerfGate::WantBattle) ? 1 : 0;
        if (thinned) *thinned += Thinned(PerfGate::ThinBattle) ? 1 : 0;
    }
    return reads;
}
// From the frame after a forced one: frames read 1 in ThinEvery, until the first settled frame (up to 200); -1: a longer gap.
static int WatchfulRun(u32 list = ListA, u8 chooser = 0)
{
    int gap = 0;
    for (int n = 0; n < 200; n++)
    {
        FrameSaid(1, list, chooser);
        if (!Watchful()) return n;
        gap = Read(PerfGate::WantBattle) ? 0 : gap + 1;
        if (gap >= (int)PerfGate::ThinEvery) return -1;
    }
    return 200;
}
// After the forcing pass: it read, PowerSettleFrames frames in all read 1 in ThinEvery, then 1 in BattleGap again.
static bool ForcedWindow(const char *what, u32 list = ListA, u8 chooser = 0)
{
    const bool first = EveryFrameRead();
    const int run = WatchfulRun(list, chooser);
    const bool settled = (s_probeWant & PerfGate::SettledBattle) != 0;
    // The frame that ended the run is thinned, 1 to 3 after the last read: the next 2 gaps' frames have 2 settled reads.
    const int after = ReadsOver(2 * (int)PerfGate::BattleGap() - 1, list, chooser);
    const bool ok = first && run == (int)PerfGate::PowerSettleFrames - 1 && settled && after == 2;
    std::printf("force: %s: read at once %s, watched %d frames, then %d read(s) in the next %u\n", what,
                first ? "yes" : "NO", run + 1, after, 2 * PerfGate::BattleGap() - 1);
    return ok;
}

static void TestSlowCadence(void)
{
    PerfGate::Set(PerfGate::ProbeGate | PerfGate::BattleGate);
    ActionSetBurstAllowed(false);
    CHECK(PerfGate::BattleGap() == PerfGate::BattleSettledGap && PerfGate::BattleSettledGap == 15);
    // Settled: 1 in 15, the Mega flag on every frame (the battle screen's view too), thinned frames settled ones.
    SettleOnList(PaintMega);
    int reads = 0, thinned = 0, kept = 0, settled = 0, maxGap = 0, gap = 0;
    for (int i = 0; i < 90; i++)
    {
        u32 before = 0;
        FrameSaid(1, ListA, 0, false, &before);
        reads += Read(PerfGate::WantBattle) ? 1 : 0;
        thinned += Thinned(PerfGate::ThinBattle) ? 1 : 0;
        settled += (s_probeWant & PerfGate::SettledBattle) ? 1 : 0;
        kept += (before & WorldBattleMega) && Has(WorldBattleMega) ? 1 : 0;
        if (Read(PerfGate::WantBattle)) gap = 0; else if (++gap > maxGap) maxGap = gap;
    }
    CHECK(reads == 6 && thinned == 84 && settled == 90 && kept == 90 && maxGap == 14);
    std::printf("slow: settled move list, 90 frames: %d reads, %d thinned, Mega seen %d/90, longest gap %d\n",
                reads, thinned, kept, maxGap);
    // "perfgate gap N", live: 1 in 30, 1 in 3, every frame; back to 15.
    uint32_t bits = PerfGate::Get();
    std::string reply;
    const struct { const char *cmd; int gapN; } gaps[] = { { "gap 30", 30 }, { "gap 3", 3 }, { "gap 1", 1 }, { "gap 15", 15 } };
    for (const auto &g : gaps)
    {
        CHECK(PerfGate::ParseCommand(g.cmd, bits, &reply) && (int)PerfGate::BattleGap() == g.gapN);
        ReadsOver(2 * g.gapN);                                   // the old gap's last stretch
        const int n = ReadsOver(4 * g.gapN);
        CHECK(n == 4);
        int kept2 = 0;
        for (int i = 0; i < g.gapN; i++) { FrameSaid(1, ListA); kept2 += Has(WorldBattleMega) ? 1 : 0; }
        CHECK(kept2 == g.gapN);
        std::printf("slow: %s: %d reads in %d frames (%s)\n", g.cmd, n, 4 * g.gapN, reply.c_str());
    }
    // The X menu's cadence is its own: 1 in 3 in a conversation, whatever the battle gap.
    CHECK(PerfGate::ParseCommand("gap 30", bits, &reply));
    CHECK(FieldConversationThinned());
    int xreads = 0, xthin = 0;
    for (int i = 0; i < 30; i++)
    {
        Frame();
        xreads += Read(PerfGate::WantXMenu) ? 1 : 0;
        xthin += Thinned(PerfGate::ThinXMenu) ? 1 : 0;
    }
    CHECK(xreads == 10 && xthin == 20 && Has(XBits));
    CHECK(PerfGate::ParseCommand("gap 15", bits, &reply));
    g_fieldState = 0;

    // Z, settled, its shine down to 2 of 8 points (none by pixels): the hold covers 10 settled reads (150 frames at
    // 1 in 15), as 30 frames did at 1 in 3; at 1 in 3 still 30 frames.
    const struct { int gapN; int drop; } holds[] = { { 15, 150 }, { 3, 30 } };
    for (const auto &h : holds)
    {
        PerfGate::SetBattleGap((u32)h.gapN);
        SettleOnList([] { PaintZ(8); });
        CHECK(Has(WorldBattleZ));
        Clear();
        PaintZ(2);
        int dropAt = -1;
        for (int n = 1; n <= 200 && dropAt < 0; n++)
        {
            FrameSaid(1, ListA);
            if (!Has(WorldBattleZ)) dropAt = n;
        }
        CHECK(dropAt == h.drop);
        std::printf("slow: Z with a low shine at 1 in %d: kept %d frames\n", h.gapN, dropAt - 1);
    }
    PerfGate::SetBattleGap(PerfGate::BattleSettledGap);
}

static void TestForcing(void)
{
    PerfGate::Set(PerfGate::ProbeGate | PerfGate::BattleGate);
    ActionSetBurstAllowed(false);

    // The list comes up (after the command menu, the gate closed): read on the first pass the battle screen says it.
    SettleOnList(PaintMega);
    for (int i = 0; i < (int)PerfGate::MovesLinger + 5; i++) FrameSaid(0);
    CHECK(s_probeWant == 0);
    FrameSaid(1, ListA);
    if (s_frames % 2 != 0) { CHECK(!Read(PerfGate::WantBattle)); FrameSaid(1, ListA); }   // not said this pass
    CHECK(ForcedWindow("list comes up"));

    // Back from the target choice (the game's menu Target a moment, the gate still open): as the list coming up.
    for (int away : { 2, 6, 12 })
    {
        SettleOnList(PaintMega);
        for (int i = 0; i < away; i++) FrameSaid(0);            // the battle screen says "not up" at least once
        if (s_frames % 2 == 0) FrameSaid(0);                    // the list back on a pass it is said
        FrameSaid(1, ListA);
        CHECK(ForcedWindow("back from the target choice"));
    }

    // A double: the second Pokémon's list after the first's. With the command menu between (read or not), and its
    // list object or the Pokémon asked told apart.
    SettleOnList(PaintMega, ListA, 0);
    for (int i = 0; i < 20; i++) FrameSaid(0);                // the command menu for the second
    if (s_frames % 2 == 0) FrameSaid(0);
    FrameSaid(1, ListB, 1);
    CHECK(ForcedWindow("double, second list after the command menu", ListB, 1));
    const struct { u32 list; u8 chooser; const char *what; } seconds[] = {
        { ListB, 1, "double, second list, no menu read between" },
        { ListA, 1, "double, same list object, the other Pokémon asked" },
        { ListB, 0, "double, another list object" },
    };
    for (const auto &sec : seconds)
    {
        SettleOnList(PaintMega, ListA, 0);
        if (s_frames % 2 == 0) FrameSaid(1, ListA, 0);
        FrameSaid(1, sec.list, sec.chooser);                  // said on this pass: straight from the first's list
        CHECK(ForcedWindow(sec.what, sec.list, sec.chooser));
    }
    // The same list, said again: nothing new.
    SettleOnList(PaintMega, ListA, 1);
    int same = ReadsOver(30, ListA, 1);
    CHECK(same == 2);

    // R, a new touch, the move details closing (BattleScreenUpdate calls ActionPowerInput for each): this pass.
    SettleOnList(PaintMega);
    for (int i = 0; i < 5; i++) FrameSaid(1, ListA);          // in the middle of the thinned frames
    CHECK(Thinned(PerfGate::ThinBattle));
    FrameSaid(1, ListA, 0, true);
    CHECK(ForcedWindow("R / touch / details closed"));
    // ... also right after a settled read (the thinned frames that would follow read).
    SettleOnList(PaintMega);
    FrameSaid(1, ListA);
    CHECK(Thinned(PerfGate::ThinBattle));
    FrameSaid(1, ListA, 0, true);
    CHECK(ForcedWindow("R right after a settled read"));

    // An action (a step may tap the game's button): every frame while it runs, 1 in ThinEvery for PowerSettleFrames after.
    static ActionDef waitAction = { "wait", "", ActionCond(), {} };
    if (waitAction.steps.empty())
    {
        ActionStep w;
        w.kind = StepKind::Wait;
        w.frames = 10;
        waitAction.steps.push_back(w);
    }
    SettleOnList(PaintMega);
    std::vector<std::string> log;
    CHECK(ActionStart(waitAction, 0, log));
    int during = 0, runFrames = 0;
    for (int n = 0; n < 40 && ActionRunning(); n++)
    {
        FrameSaid(1, ListA);
        runFrames++;
        during += EveryFrameRead() ? 1 : 0;
    }
    CHECK(!ActionRunning() && runFrames >= 10 && during == runFrames);
    const int afterAction = WatchfulRun();
    CHECK(afterAction >= (int)PerfGate::PowerSettleFrames - 2 && afterAction <= (int)PerfGate::PowerSettleFrames);
    std::printf("force: an action: every frame its %d frames and %d after\n", runFrames, afterAction);

    // A settled read that disagrees (the button gone, nothing said): every frame until 3 reads agree, then settled.
    SettleOnList(PaintMega);
    Clear();
    int toRead = 0;
    do { FrameSaid(1, ListA); toRead++; } while (!Read(PerfGate::WantBattle) && toRead < 40);
    CHECK(toRead == (int)PerfGate::BattleGap() && (s_probeWant & PerfGate::SettledBattle));   // a settled read saw none
    CHECK(!HasAny(WorldBattleMega));
    int confirmReads = 0;
    while (confirmReads < 10) { FrameSaid(1, ListA); if (!EveryFrameRead()) break; confirmReads++; }
    CHECK(confirmReads == 2 && Thinned(PerfGate::ThinBattle));    // reads 2 and 3 on the next two frames
    std::printf("disagree: the button gone, seen by a settled read: %d more read(s) every frame, then settled\n",
                confirmReads);
    // The button gone exactly for one settled read, back right after it: each change starts the 3 reads over.
    SettleOnList(PaintMega);                                  // (just read: settled, Mega)
    for (int i = 0; i < (int)PerfGate::BattleGap() - 1; i++) FrameSaid(1, ListA);
    Clear();
    FrameSaid(1, ListA);
    CHECK(SettledRead() && !HasAny(WorldBattleMega));
    PaintMega();
    int again = 0;
    while (again < 10) { FrameSaid(1, ListA); if (!EveryFrameRead()) break; again++; }
    CHECK(again == 3 && Has(WorldBattleMega));                // 3 agreeing reads in a row, every frame
    std::printf("disagree: a one-read glitch: %d reads every frame, Mega back\n", again);
}

int main(int argc, char **argv)
{
    const std::string only = argc > 1 ? argv[1] : "";
    StartActions();
    CHECK(CTRPluginFramework::OSD::s_callback != nullptr);
    if (CTRPluginFramework::OSD::s_callback == nullptr) return 1;
    if (only.empty() || only == "SKIP") TestSkippedReadsFalse();
    if (only.empty() || only == "AGE") TestAgeLimit();
    if (only.empty() || only == "RESTART") TestConfirmationRestart();
    if (only.empty() || only == "REFRESH") TestRefreshStops();
    if (only.empty() || only == "THIN") TestThinnedKeeps();
    if (only.empty() || only == "SAME") TestSameDelays();
    if (only.empty() || only == "SLOW") TestSlowCadence();
    if (only.empty() || only == "FORCE") TestForcing();
    std::printf("probe_stale_test: %d checks, %d failures\n", s_checks, s_failures);
    return s_failures == 0 ? 0 : 1;
}
