// Host tests for the follower's lifecycle rules (Includes/FollowerRules.hpp).
// Build and run: make -C tests

#include "FollowerRules.hpp"

#include <cmath>
#include <cstdio>
#include <initializer_list>

using namespace OneScreen::FollowerRules;

static int s_failures = 0, s_checks = 0;
#define CHECK(cond)                                                                 \
    do { s_checks++; if (!(cond)) { s_failures++; std::printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); } } while (0)

static Slot MakeSlot(uint8_t state, bool ready, bool owned, bool shown, bool ticking)
{
    Slot s; s.state = state; s.ready = ready; s.owned = owned; s.shown = shown; s.ticking = ticking; return s;
}

// A teardown that never ends: the talk that waits for it goes on after TeardownMax frames, the next one at once.
static void TestStuckTeardown()
{
    Hold h; uint32_t tear = 0, held = 0, frame = 100;
    for (int i = 0; i < 1000; i++, frame++) { tear++; if (WorthWaiting(false, tear) && HoldOn(h, frame)) held++; }
    CHECK(held > 0 && held < TeardownMax && TeardownMax < HoldMax);
    uint32_t next = 0;
    frame += 500;   // another talk, later: before, it waited HoldMax frames of its own
    for (int i = 0; i < 1000; i++, frame++) { tear++; if (WorthWaiting(false, tear) && HoldOn(h, frame)) next++; }
    CHECK(next == 0);
    // A normal one (3 frames, or a slow file thread's 60) is waited for to its end.
    for (uint32_t t = 0; t <= 60; t++) CHECK(WorthWaiting(false, t));
    // A stuck load is waited for by nobody.
    CHECK(!WorthWaiting(true, 0) && !WorthWaiting(true, TeardownMax));
    // It ends after all: a follower again, but not the third time, nor after a load that never ended; and an ordinary
    // teardown doesn't lift a "no more" that has another reason.
    CHECK(MayTryAgain(TeardownMax, 1, 0) && MayTryAgain(5000, 2, 0));
    CHECK(!MayTryAgain(5000, 3, 0) && !MayTryAgain(5000, 1, 1) && !MayTryAgain(3, 0, 0) && !MayTryAgain(TeardownMax - 1, 0, 0));
}

// What a scene left in the loader.
static void TestLeftover()
{
    CHECK(!MayClearLeftover(0, 1, 100000, false) && !MayClearLeftover(0, 2, 100000, false));   // it stands there: never
    CHECK(MayClearLeftover(0, 0, QuietFrames + 1, false) && !MayClearLeftover(0, 0, QuietFrames, false));   // empty: once it is quiet
    CHECK(MayClearLeftover(7, 1, QuietFrames + 1, false) && MayClearLeftover(9, 0, 100, false));            // half torn down: to its end
    for (uint8_t st = 1; st <= 6; st++) CHECK(!MayClearLeftover(st, 0, 100000, false) && !MayClearLeftover(st, 0, 100000, true));   // mid-load: never
    CHECK(MayClearLeftover(0, 1, QuietFrames + 1, true));   // something else needs the slot
}

static void TestLook()
{
    Look a; a.species = 158; a.pid = 1; Look b = a; b.pid = 2;
    CHECK(SameLook(a, a) && SameLook(a, b));   // Totodile: the personality value doesn't show
    a.species = b.species = Spinda;
    CHECK(!SameLook(a, b)); b.pid = 1; CHECK(SameLook(a, b));
    b.shiny = true; CHECK(!SameLook(a, b)); b = a; b.sex = 1; CHECK(!SameLook(a, b)); b = a; b.form = 1; CHECK(!SameLook(a, b));
}

// --- Blinking: a run played through the rules as they were before and as they are now ---
// What Follower.cpp does with the rules, without the game: the model is unloaded for an event or a ride and loaded
// again after 20 quiet frames (a load takes 5), and out of its ball it goes back in for a tight place and comes out again.
struct Replay
{
    static constexpr float Dt = 1.0f / 30.0f;
    bool now;                 // the rules as they are now
    bool groundRide;          // the ground tells a ride: the old mistake, and still the way when the table can't be read
    explicit Replay(bool n, bool g) : now(n), groundRide(g) {}
    enum { Gone, Loading, Loaded } model = Gone;
    enum { Out, Going, Away, Coming } rec = Out;
    Calm c; Ride r;
    float t = 0, recT = 0, blockT = 0, fitT = 0, outSince = 0;
    int quiet = 0, load = 0, shows = 0;
    bool was = false;
    float shownAt[64] = {}, goneAt[64] = {};
    bool Seen() const { return model == Loaded && rec != Away; }
    // tight: its place is taken now; event: a door, a battle, a talk or a script.
    void Step(float x, float z, uint32_t ground, bool tight = false, bool event = false, uint16_t zone = 1)
    {
        const uint32_t table = groundRide ? 0 : VtOnFoot;
        const bool ride = now ? RideNow(r, table, ground, true, true) : Rides(table, ground, true, true);
        if (now)
        {
            CalmIn in; in.dt = Dt; in.x = x; in.z = z; in.zone = zone; in.event = event; in.ride = ride; in.out = Seen();
            in.blocked = model == Loaded && rec == Away && tight;
            CalmStep(c, in);
        }
        if (event || ride) { quiet = 0; model = Gone; rec = Out; blockT = 0; }
        else
        {
            quiet++;
            if (model == Gone && quiet > (int)QuietFrames && (!now || CalmMayCome(c, 0, 0.3f))) { model = Loading; load = 0; }
            else if (model == Loading && ++load >= 5) { model = Loaded; rec = Out; }
        }
        if (model == Loaded)
        {
            blockT = tight ? 10.0f : 0.0f;    // "nowhere safe to stand"
            if (rec == Out && blockT > 0.2f && (!now || CalmMayGo(c))) { rec = Going; recT = 0; }
            if (rec == Going && (recT += Dt) >= 0.4f) { rec = Away; fitT = 0; }
            else if (rec == Away)
            {
                fitT = tight ? 0 : fitT + Dt;
                if (now ? !tight && CalmMayCome(c, 1.0f) : fitT > 1.0f) { rec = Coming; recT = 0; }
            }
            else if (rec == Coming && (recT += Dt) >= 0.35f) rec = Out;
        }
        t += Dt;
        if (Seen() != was)
        {
            was = !was;
            if (was) { if (shows < 64) { shownAt[shows] = t; goneAt[shows] = 0; } shows++; }
            else if (shows <= 64) goneAt[shows - 1] = t;
        }
    }
    void Print(const char *what) const
    {
        std::printf("  %-58s", what);
        if (shows == 0) std::printf(" never out");
        for (int i = 0; i < shows && i < 64; i++)
            if (goneAt[i] > 0) std::printf(" %.2f-%.2f", (double)shownAt[i], (double)goneAt[i]);
            else std::printf(" %.2f-", (double)shownAt[i]);
        std::printf("\n");
    }
};

// The clip of 23 Dec (Route 1, a Totodile), read off it frame by frame: they stand on the edge of the path,
// runs onto the grass, back onto the path, onto the grass again, back, and stands on the path. x: metres off the path.
static float ClipX(float t)
{
    const float v = 3.0f;
    if (t < 1.05f) return -0.3f;
    if (t < 1.86f) return -0.3f + v * (t - 1.05f);     // onto the grass at 1.15
    if (t < 3.46f) return 2.13f - v * (t - 1.86f);     // on the path again at 2.57
    if (t < 5.11f) return -2.67f + v * (t - 3.46f);    // the grass at 4.35
    if (t < 6.10f) return 2.28f - v * (t - 5.11f);     // the path at 5.87
    return -0.69f;                                     // stands
}
static uint32_t ClipGround(float x) { return x > 0 ? 1 : 5; }   // grass / this path (as at Paniola Ranch)

static void TestBlink()
{
    std::printf("the clip of 23 Dec (seen in it: 1.97-2.57 5.22-5.88):\n");
    Replay old(false, true);
    while (old.t < 7.66f) old.Step(ClipX(old.t), 0, ClipGround(ClipX(old.t)));
    old.Print("test.15, the path taken for a ride");
    // The two short appearances of the clip, to within three frames: the rules as they were explain all of it.
    CHECK(old.shows == 2);
    CHECK(std::fabs(old.shownAt[0] - 1.97f) < 0.1f && std::fabs(old.goneAt[0] - 2.57f) < 0.1f);
    CHECK(std::fabs(old.shownAt[1] - 5.22f) < 0.1f && std::fabs(old.goneAt[1] - 5.88f) < 0.1f);

    Replay foot(true, false);
    while (foot.t < 7.66f) foot.Step(ClipX(foot.t), 0, ClipGround(ClipX(foot.t)));
    foot.Print("now");
    CHECK(foot.shows == 1 && foot.goneAt[0] == 0 && foot.shownAt[0] < 1.0f);   // out from the start, and it stays

    // The same reason still coming and going (whatever the next mistake is): it stays away until they stand on the grass.
    Replay worst(true, true);
    for (int i = 0; i < 60; i++) worst.Step(2, 0, 1);                          // it is out at first
    CHECK(worst.shows == 1);
    const float t0 = worst.t;
    while (worst.t < t0 + 7.66f) { const float x = ClipX(worst.t - t0); worst.Step(x, 0, ClipGround(x)); }
    CHECK(worst.shows == 1 && worst.goneAt[0] > 0);
    const float run = worst.t;
    for (int i = 0; i < 30; i++) worst.Step(-0.69f + 0.1f * i, 0, ClipGround(-0.69f + 0.1f * i));   // a second's walk onto the grass
    CHECK(worst.shows == 1);
    const float stands = worst.t;
    for (int i = 0; i < 60; i++) worst.Step(2.3f, 0, 1);
    worst.Print("now, if the path still counted as one (stands on grass at the end)");
    CHECK(worst.shows == 2 && worst.goneAt[1] == 0 && run < stands && worst.shownAt[1] - stands < 1.5f);

    // Up and down beside a fence with a wide one: its place is taken for a moment again and again.
    std::printf("up and down beside a fence, 20 s, then she stands on open ground:\n");
    Replay fo(false, false), fn(true, false);
    for (Replay *p : { &fo, &fn })
    {
        for (int i = 0; i < 40; i++) p->Step(0, 0, 1);
        const float from = p->t;
        while (p->t < from + 20.0f)
        {
            const float ph = std::fmod(p->t - from, 3.2f), x = ph < 1.6f ? 3 * ph : 3 * (3.2f - ph);
            p->Step(x, 0, 1, x > 1.0f && x < 1.9f);     // a post
        }
        for (int i = 0; i < 90; i++) p->Step(1, 5, 1);
        p->Print(p == &fo ? "before" : "now");
        CHECK(p->goneAt[p->shows - 1] == 0);           // out at the end
    }
    CHECK(fn.shows < fo.shows);
    for (int i = 0; i + 1 < fn.shows; i++) CHECK(fn.goneAt[i] - fn.shownAt[i] >= CalmMinOut && fn.shownAt[i + 1] - fn.shownAt[i] >= CalmGap - 0.05f);
    CHECK(fn.t - fn.shownAt[fn.shows - 1] > 1.4f);     // within 1.6 s of standing there

    // Whatever comes: never two appearances within CalmGap but after a door, a battle or a talk; never put away for a tight
    // place before CalmMinOut; back within 1.5 s of standing on open ground.
    uint32_t seed = 12345;
    auto rnd = [&](uint32_t n) { seed = seed * 1103515245u + 12345u; return (seed >> 16) % n; };
    int oldShort = 0, shows = 0, tightGo = 0;
    for (int run2 = 0; run2 < 400; run2++)
    {
        Replay a(true, true), b(false, true);
        float x = 0; int left = 0, evLeft = 0; bool tight = false, ride = false, talk = false; float v = 0;
        int seenShows = 0; float lastShow = -100, lastTalkEnd = -100;
        for (int i = 0; i < 1800; i++)
        {
            if (left-- <= 0) { left = 5 + (int)rnd(60); tight = rnd(4) == 0; ride = rnd(5) == 0; v = rnd(3) == 0 ? 0.0f : rnd(2) ? 3.0f : -3.0f; }
            if (evLeft-- <= 0 && rnd(200) == 0) { talk = rnd(2) == 0; evLeft = talk ? 60 : 1 + (int)rnd(8); }
            const bool ev = evLeft > 0;
            if (talk && ev) lastTalkEnd = a.t;
            x += ev ? 0 : v * Replay::Dt;
            const auto rec = a.rec; const bool out = a.Seen();
            a.Step(x, 0, ride ? 5 : 1, tight, ev); b.Step(x, 0, ride ? 5 : 1, tight, ev);
            if (a.shows != seenShows)
            {
                seenShows = a.shows; shows++;
                const float at = a.t;
                CHECK(at - lastShow >= CalmGap - 0.4f || lastTalkEnd > lastShow || lastShow < 0);
                lastShow = at;
            }
            else if (out && a.model == Replay::Loaded && rec == Replay::Out && a.rec == Replay::Going) { tightGo++; CHECK(a.t - lastShow >= CalmMinOut - 0.1f); }
        }
        for (int i = 0; i + 1 < b.shows && i < 63; i++) if (b.shownAt[i + 1] - b.shownAt[i] < 2.0f) oldShort++;
        for (int i = 0; i < 80 && !a.Seen(); i++) a.Step(x + 1, 0, 1);
        CHECK(a.Seen());
    }
    CHECK(shows > 1000 && oldShort > 100 && tightGo > 300);
    // In the very frame it goes it can't come out again; a battle puts everything back to "at once"; a script of a few
    // frames doesn't.
    Calm k; CalmIn in; in.dt = Replay::Dt; in.zone = 1;
    auto steps = [&](int n) { for (int i = 0; i < n; i++) { in.x += 0.1f; CalmStep(k, in); } };
    CHECK(CalmMayCome(k, 0)); in.out = true; steps(100); CHECK(!CalmMayCome(k, 0) && CalmMayGo(k));
    in.out = false; in.event = true; steps(3); in.event = false; steps(30); CHECK(!CalmMayCome(k, 0));
    in.event = true; steps(30); in.event = false; steps(1); CHECK(CalmMayCome(k, 0) && !CalmMayCome(k, 1.0f)); steps(31); CHECK(CalmMayCome(k, 1.0f));
    in.out = true; steps(5); in.out = false; in.event = true; steps(3); in.event = false; in.zone = 2; steps(1); CHECK(CalmMayCome(k, 0));   // a door, however quick
    in.out = true; steps(5); in.out = false; steps(3); CHECK(!CalmMayCome(k, 0)); in.dt = 5; steps(1); CHECK(k.fresh);                      // no field for 5 s
    // From the longest wait there is (it was out for a moment only): they stand, and it is back within 1.5 s of that or
    // CalmGap of its last coming out.
    Replay s(true, true);
    for (int i = 0; i < 60; i++) s.Step(0.1f * i, 0, 1);
    for (int i = 0; i < 90; i++) s.Step(6 + 0.1f * i, 0, 5);
    int wait = 0;
    while (!s.Seen() && wait < 1000) { s.Step(20, 0, 1); wait++; }
    CHECK(wait * Replay::Dt < 1.5f);
    // One frame's odd read, or a frame that can't be read, takes nothing away.
    Ride r;
    for (int i = 0; i < 300; i++) CHECK(!RideNow(r, i % 10 == 0 ? 0x12345678 : i % 7 == 0 ? 0 : VtOnFoot, 5, true, true));
    CHECK(!RideNow(r, 0x12345678, 1, true, true) && !RideNow(r, 0x12345678, 1, true, true) && RideNow(r, 0x12345678, 1, true, true));
    for (int i = 0; i < 20; i++) CHECK(RideNow(r, 0, 1, true, true));   // on it, unread: still on it
    CHECK(!RideNow(r, VtOnFoot, 5, true, true));                        // off it: at once
    for (uint32_t i = 0; i < RideUnread; i++) CHECK(!RideNow(r, 0, 0x15, true, true));
    bool water = false; for (int i = 0; i < 5; i++) water = RideNow(r, 0, 0x15, true, true);
    CHECK(water);                                                       // unreadable for good: the ground tells
}

static void TestStale()
{
    // Normal life: nothing stale.
    CHECK(!StaleFlags(MakeSlot(0, false, false, false, false)));   // never loaded
    CHECK(!StaleFlags(MakeSlot(1, false, true, false, true)));     // our load running
    CHECK(!StaleFlags(MakeSlot(0, true, true, false, false)));     // loaded, not shown yet
    CHECK(!StaleFlags(MakeSlot(0, true, true, true, false)));      // out and following
    CHECK(!StaleFlags(MakeSlot(7, true, true, false, true)));      // tearing down
    CHECK(!StaleFlags(MakeSlot(0, false, true, false, true)));     // load asked, first tick not yet run
    CHECK(!StaleFlags(MakeSlot(3, false, false, false, false)));   // a scene's own load: not ours, nothing to undo
    // The loader is empty but we think ours is there.
    CHECK(StaleFlags(MakeSlot(0, false, true, true, false)));      // soft reset with it out
    CHECK(StaleFlags(MakeSlot(0, false, true, false, false)));     // loaded, reset before it showed
    CHECK(StaleFlags(MakeSlot(0, false, false, true, false)));     // shown flag alone
    // Every state/ready/flag combination: stale only with an idle, empty loader, or one that loads, and no tick of ours.
    for (int st = 0; st < 10; st++)
        for (int bits = 0; bits < 16; bits++)
        {
            const Slot s = MakeSlot((uint8_t)st, bits & 1, bits & 2, bits & 4, bits & 8);
            const bool expect = ((st == 0 && !(bits & 1)) || (st >= 1 && st <= 6)) && !(bits & 8) && ((bits & 2) || (bits & 4));
            CHECK(StaleFlags(s) == expect);
        }
}

static void TestPlaza()
{
    PlazaMemo m;
    CHECK(PlazaMayTry(m, 100, 5));
    PlazaRemember(m, 100, 1000);
    CHECK(!PlazaMayTry(m, 100, 1001));
    CHECK(!PlazaMayTry(m, 100, 1000 + PlazaRetry - 1));
    CHECK(PlazaMayTry(m, 100, 1000 + PlazaRetry));    // asked again now and then
    CHECK(PlazaMayTry(m, 101, 1001));                 // another zone: left the Plaza, at once
    CHECK(!PlazaMayTry(m, 0, 1001));                  // zone unknown: the wait applies
    PlazaMemo z;
    PlazaRemember(z, 0, 50);                          // refused with the zone unknown
    CHECK(!PlazaMayTry(z, 7, 51));
    CHECK(PlazaMayTry(z, 7, 50 + PlazaRetry));
    PlazaMemo f;
    PlazaRemember(f, 3, 0);                           // frame 0 still counts as a refusal
    CHECK(!PlazaMayTry(f, 3, 1));
    PlazaMemo w;                                      // the frame counter wraps
    PlazaRemember(w, 3, 0xFFFFFFF0u);
    CHECK(!PlazaMayTry(w, 3, 0xFFFFFFF8u));
    CHECK(PlazaMayTry(w, 3, 0xFFFFFFF0u + PlazaRetry));
}

static void TestSwap()
{
    CHECK(LeadSwap(false, true, 0, 0) == Swap::UnloadNow);   // switch off: as before
    CHECK(LeadSwap(true, false, 0, 0) == Swap::UnloadNow);   // not following (actor, not shown)
    CHECK(LeadSwap(true, true, 0, 0) == Swap::Recall);
    CHECK(LeadSwap(true, true, 1, 5) == Swap::Wait);
    CHECK(LeadSwap(true, true, 3, 5) == Swap::Wait);
    CHECK(LeadSwap(true, true, 2, 5) == Swap::UnloadNow);    // in its ball
    CHECK(LeadSwap(true, true, 1, SwapWaitMax) == Swap::UnloadNow);   // never stuck on the old lead
    CHECK(LeadSwap(true, true, 0, SwapWaitMax + 100) == Swap::UnloadNow);
}

static void TestLead()
{
    Member p[6];
    CHECK(PickLead(p, 6, false) == -1);
    p[0].present = true; p[0].egg = true;
    p[1].present = true; p[1].statsKnown = true; p[1].maxHp = 40; p[1].hp = 0;    // fainted
    p[2].present = true; p[2].statsKnown = true; p[2].maxHp = 50; p[2].hp = 12;
    CHECK(PickLead(p, 6, false) == 1);    // walk: the first that isn't an egg, fainted or not
    CHECK(PickLead(p, 6, true) == 2);     // skip: the first that can battle
    p[2].hp = 0;
    CHECK(PickLead(p, 6, true) == 1);     // all fainted: the first, as before
    p[1].statsKnown = false;              // stats unreadable: never counted as fainted
    CHECK(PickLead(p, 6, true) == 1);
    CHECK(PickLead(p, 0, true) == -1);
    CHECK(PickLead(p, 99, true) == 1);    // count capped at six
}

static void TestWater()
{
    CHECK(!OnWater(1) && !OnWater(5));      // on foot, Tauros and Stoutland
    CHECK(OnWater(0x15));                   // Lapras and Sharpedo
    CHECK(!OnWater(0) && !OnWater(0xFFFFFFFF) && !OnWater(0x33F81E30));   // unread, or not a mask
}

static void TestNet()
{
    // Rides and water, and what isn't either (1 on foot, all bits set: no mask read).
    CHECK(OnRide(5)); CHECK(!OnRide(1)); CHECK(!OnRide(0)); CHECK(!OnRide(0xFFFFFFFF)); CHECK(OnWater(0x15)); CHECK(!OnWater(5));
    {   // A script held on its first frames: never 0 after an Update (the game takes that for its end), new again after.
        uint32_t count = 0; uint16_t state = 0;
        for (int i = 0; i < 5; i++)
        {
            WakeHeldNew(count, state); CHECK(count == 0 && state == 0);
            HoldScriptFrame(count, state); CHECK(count > 0 && state == ScriptAsleep);
            count--;                                        // the game's Update
            CHECK(state != 0);
        }
        WakeHeldNew(count, state); CHECK(count == 0 && state == 0);
        // One that sleeps, or waits 3 frames: only a frame more.
        count = 0; state = 12; WakeHeldNew(count, state); HoldScriptFrame(count, state); CHECK(count == 1 && state == 12);
        count = 3; HoldScriptFrame(count, state); WakeHeldNew(count, state); CHECK(count == 4 && state == 12);
    }
    // On foot whatever the ground says (5 at Paniola Ranch); on a ride even in tall grass (0).
    CHECK(!Rides(VtOnFoot, 5, true, true) && !Rides(VtOnFoot, 0x15, true, true) && !Rides(VtOnFoot, 0, true, true));
    CHECK(Rides(0x0064C950, 0, true, true) && Rides(0x0064C6B0, 5, true, true) && Rides(0x0064C7D0, 0x15, true, true));
    CHECK(!Rides(0x0064C950, 5, true, false) && !Rides(0x0064C7D0, 0x15, false, true));   // the switches
    CHECK(Rides(0, 5, true, true) && Rides(0, 0x15, true, true) && !Rides(0, 1, true, true) && !Rides(0, 0, true, true));   // unread
    // A load: state 1 is called off after a while, or at once when a scene starts; files get longer and are never cut.
    CHECK(JudgeLoad(1, 0, false) == LoadFate::GoOn);
    CHECK(JudgeLoad(1, HeapWaitMax, false) == LoadFate::GoOn);
    CHECK(JudgeLoad(1, HeapWaitMax + 1, false) == LoadFate::CallOff);
    CHECK(JudgeLoad(1, 0, true) == LoadFate::CallOff);
    for (uint8_t st = 2; st <= 6; st++)
    {
        CHECK(JudgeLoad(st, LoadMax, true) == LoadFate::GoOn);
        CHECK(JudgeLoad(st, LoadMax + 1, false) == LoadFate::Stuck);
    }
    CHECK(JudgeLoad(0, 100000, true) == LoadFate::GoOn);
    CHECK(JudgeLoad(7, 100000, true) == LoadFate::GoOn);
    // A script's hold: counted in frames, however many scripts ask; the next script gets its own.
    Hold h; uint32_t f = 1000, held = 0;
    for (uint32_t i = 0; i < 2 * HoldMax; i++, f++) { const bool a = HoldOn(h, f), b = HoldOn(h, f); CHECK(a == b); held += a; }
    CHECK(held == HoldMax);
    CHECK(!HoldOn(h, f + HoldGap - 1));
    CHECK(HoldOn(h, f + 2 * HoldGap + 1));
    // Pushing the stick without moving. A wall, with what is left beside a loan of LendSize: said once, never put away.
    const uint32_t wall = 820 * 1024, lapras = 20 * 1024;
    Push p; int says = 0, aways = 0, at = -1;
    for (int i = 0; i < 2000; i++)
    {
        const PushDo d = PushStep(p, 100, 100, 0, 150, true, wall);
        if (d == PushDo::Say) { says++; at = i; } else if (d == PushDo::PutAway) aways++;
    }
    CHECK(says == 1 && aways == 0 && at == (int)PushMax); CHECK(p.said && !p.away);
    CHECK(PushStep(p, 100, 200, 0, 150, true, wall) == PushDo::Nothing); CHECK(!p.said);   // moved on: another wall is said again
    // Lapras with 20 KB left: put away once, and it may come back when they have moved half a metre on.
    Push q; aways = says = 0; at = -1;
    for (int i = 0; i < 2000; i++)
    {
        const PushDo d = PushStep(q, 100, 100, 0, 150, aways == 0, lapras);
        if (d == PushDo::PutAway) { aways++; at = i; } else if (d == PushDo::Say) says++;
    }
    CHECK(aways == 1 && says == 0 && at == (int)PushMax && q.away);
    PushStep(q, 100, 140, 0, 150, false, wall); CHECK(q.away);     // 23 cm: not yet
    PushStep(q, 100, 190, 0, 150, false, wall); CHECK(!q.away);    // 53 cm
    for (int i = 0; i < 500; i++) CHECK(PushStep(q, 100, 190.0f + 5 * i, 0, 150, true, lapras) == PushDo::Nothing);   // swimming: never
    // It runs short only while they already stand there: put away at the next look, though it was said before.
    Push s; for (int i = 0; i < 200; i++) PushStep(s, 0.5f, 0.5f, 150, 0, true, wall);
    CHECK(s.said); aways = 0;
    for (uint32_t i = 0; i < PushMax; i++) aways += PushStep(s, 0.5f, 0.5f, 150, 0, true, lapras) == PushDo::PutAway;
    CHECK(aways == 1);
    // Said at a wall, then 20 cm along it and stuck there, short by now: the net still works.
    Push m; for (int i = 0; i < 200; i++) PushStep(m, 0, 0, 150, 0, true, wall);
    aways = 0; for (int i = 0; i < 200; i++) aways += PushStep(m, 35, 0, 150, 0, true, lapras) == PushDo::PutAway;
    CHECK(aways == 1);
    // The line itself: over the one need measured, well under what a loan of 3600 KB leaves; unknown is not short.
    CHECK(PushShort > 320 * 1024 && PushShort < wall && PushShort < (4424u - 3600u) * 1024 / 2);
    for (uint32_t left : { PushShort, wall, PushUnknown })
    { Push u; for (int i = 0; i < 500; i++) CHECK(PushStep(u, 5, 5, 0, 150, true, left) != PushDo::PutAway); }
    Push r;                                                        // stick at rest, walking, or none out: never
    for (int i = 0; i < 500; i++) CHECK(PushStep(r, 5, 5, 10, 10, true, lapras) == PushDo::Nothing);
    for (int i = 0; i < 500; i++) CHECK(PushStep(r, 5, 5.0f + 5 * i, 0, 150, true, lapras) == PushDo::Nothing);
    for (int i = 0; i < 500; i++) CHECK(PushStep(r, 5, 5, 0, 150, false, lapras) == PushDo::Nothing);
    CHECK(Loadable(1, 0)); CHECK(Loadable(807, 31)); CHECK(!Loadable(0, 0)); CHECK(!Loadable(808, 0)); CHECK(!Loadable(25, 32));
}

static int Print(char *out, size_t n, const char *fmt, ...)
{
    va_list ap; va_start(ap, fmt); const int r = Text(out, n, fmt, ap); va_end(ap); return r;
}
#define SAME(...) do { char a[200], b[200]; Print(a, sizeof a, __VA_ARGS__); std::snprintf(b, sizeof b, __VA_ARGS__); \
                       CHECK(std::strcmp(a, b) == 0); if (std::strcmp(a, b)) std::printf("  '%s' / '%s'\n", a, b); } while (0)
static void TestText()
{
    // The same text as the C library for what Follower.cpp prints.
    SAME("recall (blocked %.2f s)", 1.375);
    SAME("step aside %+.0f (%.2f m ahead of her, %.2f off her line%s)", -1.0, 0.123, -0.456, ", stick");
    SAME("%+.0f %+.2f %.1f %.3f", 1.0, 0.0, -12.34, 999999.123);
    SAME("cut? arc %.2f aside %d line %d%%", 3.14159, 1, -7);
    SAME("%08lX %lu %u %ld %c", 0x20A7000ul, 4000000000ul, 7u, -2000000000l, 'x');
    SAME("%5d|%05d|%5.1f|%x", 42, -42, 1.26, 255u);
    for (int i = -5000; i <= 5000; i += 7) SAME("%.2f %+.1f %d", i / 64.0 + 0.001, i / 8.0 + 0.03, i);
    char o[8];
    CHECK(Print(o, sizeof o, "%s", "a long text") == 7 && std::strcmp(o, "a long ") == 0);   // cut, and always ended
    CHECK(Print(o, sizeof o, "%.2f", 0.0 / 0.0 * 1.0) == 1 && o[0] == '?');
    CHECK(Print(o, sizeof o, "%.2f", 1e30) == 1 && o[0] == '?');
    CHECK(Print(o, 1, "%d", 5) == 0 && o[0] == 0);
    // The log's lines, in order; a full ring drops new ones and goes on afterwards.
    static LogRing r; char line[LogRing::Len];
    CHECK(!r.Take(line));
    for (int round = 0; round < 5; round++)
    {
        for (int i = 0; i < 12; i++) r.Say("line %d", i);
        for (int i = 0; i < 8; i++) { char want[16]; std::snprintf(want, sizeof want, "line %d", i); CHECK(r.Take(line) && std::strcmp(line, want) == 0); }
        CHECK(!r.Take(line));
    }
}

// A heap full to the last byte is short of memory, not 4 GB large.
static void TestFullHeap()
{
    CHECK(LargestPiece(0u - 32u) == 1);
    CHECK(LargestPiece(0) == 0);                                    // can't be read
    for (uint32_t kb : { 1u, 20u, 400u, 4400u, 20u * 1024u, 128u * 1024u }) CHECK(LargestPiece(kb * 1024) == kb * 1024);
    // Pushing against it puts the follower away, as with any other small rest.
    Push p;
    PushDo last = PushDo::Nothing;
    for (uint32_t i = 0; i <= PushMax && last == PushDo::Nothing; i++) last = PushStep(p, 0, 0, 100, 0, true, LargestPiece(0u - 32u));
    CHECK(last == PushDo::PutAway);
}

// Ultra Moon has the functions following calls at other addresses.
static void TestGame()
{
    CHECK(GameFits(0x00040000001B5000ull));
    CHECK(!GameFits(0x00040000001B5100ull));
}

// Slopes. A straight trail of points every 0.12 m along +z over a ground given by its height and its slope.
static bool Near(float a, float b, float by = 0.002f) { return std::fabs(a - b) <= by; }
template <class H> static uint32_t Walk(TrailPoint *t, uint32_t size, float length, float gx, float gz, H height)
{
    uint32_t n = 0;
    for (float s = 0; s <= length; s += 0.12f, n++) t[n % size] = { 0, height(s), s, s, gx, gz };
    return n;
}
// A disc under a body whose middle is at arc `at`, `along` ahead of it, radius r (facing +z).
static Disc DiscAt(const TrailPoint *t, uint32_t size, uint32_t n, float at, float along, float r)
{
    const uint32_t count = n < size ? n : size, head = n % size;
    auto look = [&](float z) { return GroundNear(t, size, head, count, 0, z, z - 1, z + 1); };
    const float body = look(at).Height();
    const Ground m = look(at + along);
    return DiscOn(m.Height() - body, look(at + along + r).Height() - body, look(at + along - r).Height() - body, r, m.gz, m.gx);
}
// How far the ground rises through a disc anywhere along it (the game leaves 3 units, 1.75 cm, between the two).
template <class H> static float Cut(const Disc &d, float at, float along, float r, H height)
{
    float worst = -9;
    for (int i = -20; i <= 20; i++)
    {
        const float o = r * i / 20.0f, over = height(at + along + o) - height(at) - (d.y + d.along * o);
        if (over > worst) worst = over;
    }
    return worst;
}
static void TestSlopes()
{
    static TrailPoint t[64];
    const float tan5 = 0.0875f, r = 0.7f;
    float gx = 9, gz = 9;
    // The game's normal as a slope: flat, uphill toward +z, a wall, nothing sensible.
    const float up[3] = { 0, 1, 0 }, l = 1.0f / std::sqrt(1 + tan5 * tan5), hill[3] = { 0, l, -tan5 * l }, wall[3] = { 1, 0, 0 }, none[3] = { 0, 0, 0 }, nan[3] = { NAN, 1, 0 };
    SlopeOf(up, gx, gz); CHECK(gx == 0 && gz == 0);
    SlopeOf(hill, gx, gz); CHECK(gx == 0 && Near(gz, tan5, 1e-5f));
    for (const float *n : { wall, none, nan }) { gx = gz = 9; SlopeOf(n, gx, gz); CHECK(gx == 0 && gz == 0); }

    // Flat: exactly the player's height, on the trail and beside it; no lift, no tilt, the rotation as before.
    {
        auto h = [](float) { return 3.217f; };
        const uint32_t n = Walk(t, 64, 5, 0, 0, h);
        for (float z = 1; z < 4; z += 0.037f) for (float x : { 0.0f, 0.4f, -1.5f })
        {
            const Ground g = GroundNear(t, 64, n % 64, n, x, z, z - 2, z + 1);
            CHECK(g.ok && g.y == 3.217f && g.rise == 0 && g.gx == 0 && g.gz == 0);
        }
        const Disc d = DiscAt(t, 64, n, 2.5f, 0.55f, r);
        CHECK(d.y == 0 && d.along == 0 && d.across == 0);
        CHECK(SlopeLift(0, 0, 0.5f, 0, 0.3f, 1.4f) == 0);
        float q[4]; TiltedYaw(0.7f, 0, 0, q);
        CHECK(q[0] == 0 && q[1] == std::sin(0.35f) && q[2] == 0 && q[3] == std::cos(0.35f));
    }
    // Its idle not known yet (it hasn't stood still since it came out): up to the ground, never down.
    {
        float target = 9, floorLift = 9;
        LiftBeforeIdle(-18, -18.4f, 50, target, floorLift);          // Rowlet's run
        CHECK(Near(target, 18.4f) && Near(floorLift, 17));
        LiftBeforeIdle(-10, 0, 50, target, floorLift);               // a motion that isn't known either: this picture's own joint
        CHECK(target == 0 && Near(floorLift, 9));
        LiftBeforeIdle(30, 12, 50, target, floorLift);               // one that hovers stays up there
        CHECK(target == 0 && floorLift < 0);
    }
    // Up and down: the right height, both discs of a long body lie on the ground; flat ones went 5 cm and more into it.
    for (float g : { tan5, -tan5, 0.25f })
    {
        auto h = [&](float s) { return 1 + g * s; };
        const uint32_t n = Walk(t, 64, 6, 0, g, h);
        const Ground b = GroundNear(t, 64, n % 64, n, 0, 3.05f, 1, 4);
        CHECK(b.ok && Near(b.Height(), h(3.05f)) && Near(b.gz, g));
        for (float along : { -0.55f, 0.0f, 0.55f })
        {
            const Disc d = DiscAt(t, 64, n, 3, along, r);
            CHECK(Near(d.y, g * along) && Near(d.along, g) && Cut(d, 3, along, r, h) < 0.003f);
        }
        CHECK(Cut(Disc(), 3, g > 0 ? 0.55f : -0.55f, r, h) > 0.05f);
        // The body: its uphill end as far off the ground as on flat ground, or as far as its height allows.
        const float lift = SlopeLift(g * 0.5f, -g * 0.5f, 0.5f, 0, 0.3f, 1.4f), rise = std::fabs(g) * 0.5f;
        CHECK(Near(lift, rise < 0.084f ? rise : 0.084f));
    }
    // Across: the player walks along the hillside, it stands 0.6 m up the hill: the ground there, not theirs.
    {
        auto h = [](float) { return 2.0f; };
        const uint32_t n = Walk(t, 64, 5, tan5, 0, h);
        CHECK(Near(GroundNear(t, 64, n % 64, n, 0.6f, 3, 1, 4).Height(), 2 + 0.6f * tan5));
        CHECK(Near(GroundNear(t, 64, n % 64, n, -0.6f, 3, 1, 4).Height(), 2 - 0.6f * tan5));
        const Disc d = DiscAt(t, 64, n, 3, 0, r);
        CHECK(d.along == 0 && Near(d.across, tan5) && Near(d.y, 0));
        CHECK(Near(SlopeLift(0, 0, 0.5f, tan5, 0.3f, 1.4f), 0.3f * tan5) && SlopeLift(0, 0, 0.5f, tan5, 0.3f, 1.4f) == SlopeLift(0, 0, 0.5f, -tan5, 0.3f, 1.4f));
        // Beyond the end of the player's trail, and far off it: believed only so far.
        CHECK(Near(RiseAt(tan5, 0, 50, 0), tan5 * SlopeReach) && Near(RiseAt(tan5, 0, 2, 0, 2), tan5 * 2) && RiseAt(0.9f, 0, 1.2f, 0) == SlopeRise && RiseAt(-0.9f, 0, 1.2f, 0) == -SlopeRise);
    }
    // The foot and the top of a slope: a disc over the bend isn't cut and hardly leaves the ground.
    for (float g : { 0.12f, -0.12f })
    {
        auto h = [&](float s) { return s < 3 ? 0.0f : g * (s - 3); };
        const uint32_t n = Walk(t, 64, 6, 0, 0, h);
        for (float at = 2; at < 4; at += 0.1f)
        {
            const Disc d = DiscAt(t, 64, n, at, 0, r);
            CHECK(Cut(d, at, 0, r, h) < 0.0175f && d.y >= -0.001f && d.y < 0.05f);
        }
    }
    // A step the player walked up at 3 m: the body has a height on it or below it, never above the upper one; no more lift than allowed.
    {
        auto h = [](float s) { return s < 3 ? 0.0f : 0.3f; };
        const uint32_t n = Walk(t, 64, 6, 0, 0, h);
        for (float z = 2; z < 4; z += 0.03f)
        {
            const Ground g = GroundNear(t, 64, n % 64, n, 0, z, z - 2, z + 1);
            CHECK(g.ok && g.rise == 0 && g.y >= 0 && g.y <= 0.3f);
        }
        CHECK(SlopeLift(0.3f, 0, 0.1f, 0, 0.1f, 0.4f) == 0);                  // steeper than a slope: a step
        CHECK(SlopeLift(0.3f, 0, 0.6f, 0, 0.3f, 1.4f) <= SlopeLiftMax * 1.4f);
        CHECK(SlopeLift(-0.3f, 0, 0.6f, 0, 0.3f, 1.4f) == 0);                 // the lower side only: it stays on the upper one
    }
    // A ledge: the player jumped down a metre at 3 m. The disc on top stays flat on top.
    {
        auto h = [](float s) { return s < 3 ? 1.0f : 0.0f; };
        const uint32_t n = Walk(t, 64, 6, 0, 0, h);
        const Disc d = DiscAt(t, 64, n, 2.6f, 0, 0.6f);
        CHECK(d.y == 0 && d.along == 0);
        CHECK(SlopeOr(-1, 0.6f, 0) == 0 && SlopeOr(-0.3f, 0.6f, 0) == -0.3f);
        CHECK(SlopeLift(-1, 0, 0.5f, 0, 0.3f, 1.4f) == 0 && SlopeLift(1, 0, 0.5f, 0, 0.3f, 1.4f) == 0);
        // Beside it (flat ground, a drop to the side they never walked): nothing changes.
        CHECK(GroundNear(t, 64, n % 64, n, 0.8f, 2, 1, 2.5f).Height() == 1.0f);
    }
    // Nothing to go by: no trail, one point, no slope kept, not a number.
    {
        CHECK(!GroundNear(t, 64, 0, 0, 0, 0, -1, 1).ok);
        TrailPoint one[4] = { { 1, 7, 1, 5 } };
        const Ground g = GroundNear(one, 4, 1, 1, 1.5f, 1, 100, 200);
        CHECK(g.ok && g.Height() == 7);
        auto h = [&](float s) { return tan5 * s; };
        const uint32_t n = Walk(t, 64, 6, 0, 0, h);                           // a slope the game told us nothing of: their heights do
        CHECK(Near(DiscAt(t, 64, n, 3, 0.55f, r).along, tan5));
        CHECK(SlopeLift(NAN, NAN, 0.5f, 0, 0.3f, 1.4f) == 0 && RiseAt(NAN, 0, 1, 0) == 0);
        const Disc d = DiscOn(0, NAN, NAN, r, 0, 0);
        CHECK(d.y == 0 && d.along == 0);
    }
    // A long walk: the ring has gone round, places far back and far ahead of the window still answer.
    {
        auto h = [&](float s) { return tan5 * s; };
        const uint32_t n = Walk(t, 64, 30, 0, tan5, h);
        CHECK(n > 128 && Near(GroundNear(t, 64, n % 64, 64, 0, 27, 26, 28).Height(), h(27)));
        CHECK(GroundNear(t, 64, n % 64, 64, 0, 27, 90, 95).ok && GroundNear(t, 64, n % 64, 64, 0, 27, 0, 1).ok);
    }
    // The rotation: up becomes the ground's normal, forward stays over the yaw's direction, length 1.
    for (float yaw : { 0.0f, 0.8f, 2.5f, -1.9f }) for (float sx : { 0.0f, 0.3f }) for (float sz : { 0.1f, -0.5f })
    {
        float q[4]; TiltedYaw(yaw, sx, sz, q);
        const float x = q[0], y = q[1], z = q[2], w = q[3], c = 1 / std::sqrt(1 + sx * sx + sz * sz);
        CHECK(Near(x * x + y * y + z * z + w * w, 1, 1e-5f));
        CHECK(Near(2 * (x * y - w * z), -sx * c, 1e-5f) && Near(1 - 2 * (x * x + z * z), c, 1e-5f) && Near(2 * (y * z + w * x), -sz * c, 1e-5f));
        const float fx = 2 * (x * z + w * y), fy = 2 * (y * z - w * x), fz = 1 - 2 * (x * x + y * y);
        CHECK(Near(fy, sx * fx + sz * fz, 1e-5f) && fx * std::sin(yaw) + fz * std::cos(yaw) > 0.8f);   // forward lies on the slope
    }
    // Easing ends on the value itself.
    float v = 0.05f;
    for (int i = 0; i < 60; i++) EaseTo(v, 0, 0.3f);
    CHECK(v == 0);
}

static void TestHeld()
{
    Held h; int n = 0; float s = 0;
    // Following well, or far behind but running after them: never.
    for (int i = 0; i < 600; i++) { s += 0.09f; n += HeldStep(h, s, 0.8f, 1 / 60.0f); }
    for (int i = 0; i < 600; i++) { s += 0.09f; n += HeldStep(h, s, 6.0f, 1 / 60.0f); }
    CHECK(n == 0);
    // Stopped at a gap, jittering on the spot, while they run on at 5.5 m/s: once, well before 10 m.
    float behind = 0.8f, at = 0;
    for (int i = 0; i < 90 && !n; i++) { behind += 5.5f / 60; if (HeldStep(h, s + (i % 3) * 0.1f, behind, 1 / 60.0f)) { n++; at = behind; } }
    CHECK(n == 1 && at > 3.0f && at < 7.5f);
    // Waiting close by: never.
    for (int i = 0; i < 600; i++) CHECK(!HeldStep(h, s, 2.9f, 1 / 60.0f));
    // The rule for close by: after 1.2 s without getting on, then twice a second; not at its place, not while it comes.
    Held c; n = 0; int first = 0;
    for (int i = 0; i < 120; i++) if (HeldStep(c, s, 1.5f, 1 / 60.0f, NearGap, NearTime, 0.5f)) { if (!n++) first = i; }
    CHECK(n == 2 && first >= 70 && first <= 74);
    c = {}; for (int i = 0; i < 600; i++) CHECK(!HeldStep(c, s, 0.7f, 1 / 60.0f, NearGap, NearTime, 0.5f));
    c = {}; for (int i = 0; i < 600; i++) { s += 0.01f; CHECK(!HeldStep(c, s, 2.0f, 1 / 60.0f, NearGap, NearTime, 0.5f)); }
}

int main()
{
    TestHeld();
    TestSlopes();
    TestFullHeap();
    TestGame();
    TestWater();
    TestStuckTeardown();
    TestLeftover();
    TestLook();
    TestBlink();
    TestStale();
    TestPlaza();
    TestNet();
    TestText();
    TestSwap();
    TestLead();
    std::printf("follower_rules_test: %d checks, %d failures\n", s_checks, s_failures);
    return s_failures == 0 ? 0 : 1;
}
