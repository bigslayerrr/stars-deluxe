// NPC / object pop-in in the widened field view. Host tests for the pure rules
// (Includes/FieldNpcRules.hpp) and their settings ([field] npc_radius / npc_fade, the edge fade
// in Settings.cpp's filter quads), plus a small walk-through sim of the extra-actor heap guard.
// Build and run: make -C tests

#include "FieldNpcRules.hpp"
#include "Settings.hpp"
#include "Widescreen.hpp"

#include <cmath>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

using namespace OneScreen;
using namespace OneScreen::FieldNpc;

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

static bool Near(float a, float b, float eps = 1e-4f) { return std::fabs(a - b) <= eps; }
static uint32_t Bits(float f) { uint32_t b; std::memcpy(&b, &f, 4); return b; }

// --- settings ---------------------------------------------------------------------------------
static void TestSettings(void)
{
    std::vector<std::string> w;
    CHECK(Settings{}.npcRadius == 0.0f && Settings{}.npcFade == 0);
    const Settings defaults = ParseSettings(DefaultSettingsText(), w);
    CHECK(w.empty());
    CHECK(defaults.npcRadius == 0.0f && defaults.npcFade == 0);
    CHECK(DefaultSettingsText().find("[field]") != std::string::npos);
    CHECK(DescribeSettings(Settings{}).find("npc_radius off, npc_fade off") != std::string::npos);

    struct R { const char *text; float want; };
    for (R r : { R{"on", RadiusOn}, R{"ON", RadiusOn}, R{"off", 0.0f}, R{"0", 0.0f}, R{"1", 1.0f}, R{"1.0", 1.0f},
                 R{" 1.2 ", 1.2f}, R{"1.25", 1.25f}, R{"1.1", 1.1f} })
    {
        w.clear();
        const Settings s = ParseSettings(std::string("[field]\nnpc_radius = ") + r.text, w);
        CHECK(w.empty());
        CHECK(Near(s.npcRadius, r.want));
    }
    for (const char *bad : { "1.26", "0.99", "0.5", "2", "-1", "nan", "inf", "1.2x", "1:1", "yes", "1e9" })
    {
        w.clear();
        const Settings s = ParseSettings(std::string("[field]\nnpc_radius = ") + bad, w);
        CHECK(w.size() == 1);
        CHECK(s.npcRadius == 0.0f);
        float keep = 1.2f;
        CHECK(!ParseNpcRadius(bad, keep) && keep == 1.2f);
    }
    struct F { const char *text; int want; };
    for (F f : { F{"on", FadeOn}, F{"off", 0}, F{"0", 0}, F{"1", 1}, F{"35", 35}, F{"100", 100}, F{" On ", FadeOn} })
    {
        w.clear();
        const Settings s = ParseSettings(std::string("[field]\nnpc_fade = ") + f.text, w);
        CHECK(w.empty());
        CHECK(s.npcFade == f.want);
    }
    for (const char *bad : { "101", "-5", "abc", "1.5", "1000", "50%", "" })
    {
        int keep = 7;
        CHECK(!ParseNpcFade(bad, keep) && keep == 7);
    }
    w.clear();
    CHECK(ParseSettings("[field]\nnpc_fade = 101", w).npcFade == 0 && w.size() == 1);
    // [field] is a known section; the keys also work under another header (keys are unique).
    w.clear();
    const Settings both = ParseSettings("[field]\nnpc_radius = 1.2\nnpc_fade = on\n[display]\nfield_fov = 1.2", w);
    CHECK(w.empty());
    CHECK(Near(both.npcRadius, 1.2f) && both.npcFade == FadeOn && Near(both.fieldFov, 1.2f));
    CHECK(DescribeSettings(both).find("npc_radius 1.20, npc_fade 60") != std::string::npos);
    w.clear();
    CHECK(Near(ParseSettings("[display]\nnpc_radius = on", w).npcRadius, RadiusOn) && w.empty());
}

// --- the view ---------------------------------------------------------------------------------
static float DrawnTan(float fovy, float active, float scale)
{
    const float a = PerspectiveAspect(StockAspect, active);
    return TanX(a, FieldFovY(fovy, scale, StockAspect));
}

static void TestViewMath(void)
{
    CHECK(TanX(0, 0.8f) == 0 && TanX(StockAspect, 0) == 0 && TanX(StockAspect, 3.2f) == 0 && TanX(NAN, 0.8f) == 0);
    const float actives[] = { 0.0f, 16.0f / 9.0f, 21.0f / 9.0f };
    for (float fovy : { 0.5f, 0.8f, 1.0f })
    {
        const float stock = TanX(StockAspect, fovy);
        // Aspect alone: screen x is proportional to tan, so the band does not depend on fovy.
        CHECK(Near(EdgeBandPx(stock, DrawnTan(fovy, 0.0f, 1.0f)), 0.0f));
        CHECK(Near(EdgeBandPx(stock, DrawnTan(fovy, 16.0f / 9.0f, 1.0f)), 12.5f, 1e-3f));
        CHECK(Near(EdgeBandPx(stock, DrawnTan(fovy, 21.0f / 9.0f, 1.0f)), 200.0f * (1.0f - (5.0f / 3.0f) / (21.0f / 9.0f)), 1e-3f));
        for (float active : actives)
            for (float scale : { 0.8f, 1.0f, 1.2f, 1.5f })
            {
                const float drawn = DrawnTan(fovy, active, scale);
                const float band = EdgeBandPx(stock, drawn);
                CHECK(band >= 0.0f && band <= (float)BandMaxPx);
                const float reach = CornerReach(stock, drawn);
                CHECK(reach >= 1.0f && reach < 2.0f);
                for (float margin : { 1.0f, 1.1f, 1.25f })
                {
                    const float cull = CullAspect(fovy, drawn, margin);
                    CHECK(cull >= StockAspect && cull <= CullAspectMax);
                    // Unclamped: the camera's own fovy with this aspect covers exactly the drawn
                    // width (times the margin).
                    const float exact = drawn / std::tan(fovy * 0.5f) * margin;
                    if (exact >= StockAspect && exact <= CullAspectMax)
                        CHECK(Near(cull * std::tan(fovy * 0.5f), drawn * margin, 1e-4f));
                    const float r = RadiusNeeded(reach, margin);
                    CHECK(r >= 1.0f && r <= RadiusMax);
                }
            }
        // 16:9, field_fov 1, no margin: exactly 16:9.
        CHECK(Near(CullAspect(fovy, DrawnTan(fovy, 16.0f / 9.0f, 1.0f), 1.0f), 16.0f / 9.0f, 1e-5f));
        CHECK(Near(CullAspect(fovy, DrawnTan(fovy, 16.0f / 9.0f, 1.0f), 1.1f), 16.0f / 9.0f * 1.1f, 1e-4f));
        // 21:9 at field_fov 1.5 with the widest margin is capped.
        CHECK(CullAspect(fovy, DrawnTan(fovy, 21.0f / 9.0f, 1.5f), 1.25f) == CullAspectMax);
    }
    // Nonsense in: the game's own value out.
    CHECK(CullAspect(0.8f, NAN, 1.1f) == StockAspect && CullAspect(0.0f, 1.0f, 1.1f) == StockAspect);
    CHECK(CullAspect(0.8f, 1.0f, 0.9f) == StockAspect && CullAspect(0.8f, 1.0f, NAN) == StockAspect);
    CHECK(Near(CullAspect(0.8f, TanX(16.0f / 9.0f, 0.8f), 9.0f), 16.0f / 9.0f * RadiusMax, 1e-4f));
    CHECK(CornerReach(0.7f, 0.7f) == 1.0f && CornerReach(0.7f, 0.5f) == 1.0f && CornerReach(0, 1) == 1.0f);
    CHECK(RadiusNeeded(1.3f, 1.1f) == RadiusMax && RadiusNeeded(1.0f, 0.5f) == 1.0f && RadiusNeeded(0.5f, 1.0f) == 1.0f);
    // Ours: strictly above 5:3, no wider than written. Never the bottom 4:3 or the game's 5:3.
    CHECK(!OurAspect(StockAspect, 2.0f) && !OurAspect(4.0f / 3.0f, 2.0f) && !OurAspect(1.9f, 0.0f));
    CHECK(OurAspect(1.9f, 2.0f) && OurAspect(2.0f, 2.0f) && !OurAspect(2.01f, 2.0f) && !OurAspect(NAN, 2.0f));
}

// --- the camera mirror ------------------------------------------------------------------------
// A model of the game: each frame its camera code calls the builder with the camera's fovy and
// its aspect field; our hook (as Widescreen.cpp FieldPerspectiveHook with FieldNpc.cpp) then
// builds the picture and may write the field. What the picture is built from must be exactly
// what it is without the mirror, every frame.
struct Cam { float fovy = 0.8f, field = StockAspect; };
struct Built { float aspect, fovy; };

static Built Frame(Cam &cam, Mirror &m, bool on, float active, float scale, float margin, bool mirrorOn = true)
{
    float aspect = mirrorOn ? m.Incoming(cam.field) : cam.field;
    const float fovy = FieldFovY(cam.fovy, scale, aspect);
    const Built b = { PerspectiveAspect(aspect, active), fovy };
    if (mirrorOn)
    {
        float write = 0;
        if (m.After(on, aspect, cam.fovy, TanX(b.aspect, b.fovy), margin, cam.field, write))
            cam.field = write;
    }
    return b;
}

static void TestMirror(void)
{
    struct Step { bool on; float active, scale, margin; int frames; };
    const Step plan[] = {
        { true, 16.0f / 9.0f, 1.0f, 1.10f, 40 },
        { false, 16.0f / 9.0f, 1.0f, 1.10f, 5 },     // a menu / script: gated off
        { true, 16.0f / 9.0f, 1.2f, 1.10f, 30 },     // field_fov 1.2 too
        { true, 21.0f / 9.0f, 1.5f, 1.25f, 30 },     // capped
        { true, 0.0f, 1.0f, 1.25f, 10 },             // aspect off: margin only
        { true, 0.0f, 1.0f, 1.0f, 10 },              // nothing to widen: the game's value back
        { true, 16.0f / 9.0f, 1.0f, 1.0f, 10 },
        { false, 16.0f / 9.0f, 1.0f, 1.0f, 10 },     // setting off
    };
    Cam cam, ref;
    Mirror m, unused;
    int frame = 0;
    for (const Step &st : plan)
        for (int i = 0; i < st.frames; i++, frame++)
        {
            const Built a = Frame(cam, m, st.on, st.active, st.scale, st.margin);
            const Built b = Frame(ref, unused, st.on, st.active, st.scale, st.margin, false);
            CHECK(Bits(a.aspect) == Bits(b.aspect) && Bits(a.fovy) == Bits(b.fovy));   // the picture never changes
            const float want = CullAspect(cam.fovy, TanX(b.aspect, b.fovy), st.margin);
            if (st.on && want > StockAspect + AspectEps)
                CHECK(cam.field == want);                       // the game sees the wide view, no creep
            else
                CHECK(Bits(cam.field) == Bits(StockAspect));    // put back, bit for bit, at once
        }
    CHECK(frame == 145);

    // An event camera blends from whatever the field holds to its own 5:3 over 12 frames, gated
    // off: no frame of the blend is drawn stretched.
    {
        Cam c;
        Mirror mm;
        for (int i = 0; i < 5; i++) Frame(c, mm, true, 21.0f / 9.0f, 1.0f, 1.25f);
        const float from = c.field;
        CHECK(from > 2.9f);
        for (int i = 0; i <= 12; i++)
        {
            c.field = from + (StockAspect - from) * (float)i / 12.0f;   // the game's blend writes it
            const Built b = Frame(c, mm, false, 21.0f / 9.0f, 1.0f, 1.25f);
            CHECK(Near(b.aspect, 21.0f / 9.0f, 1e-6f));
        }
        CHECK(Bits(c.field) == Bits(StockAspect));
    }
    // The bottom screen's 4:3 and other aspects pass through and are never written.
    {
        Mirror mm;
        Cam bottom; bottom.field = 4.0f / 3.0f;
        for (int i = 0; i < 5; i++)
        {
            const Built b = Frame(bottom, mm, true, 16.0f / 9.0f, 1.0f, 1.25f);
            CHECK(Bits(b.aspect) == Bits(4.0f / 3.0f) && Bits(bottom.field) == Bits(4.0f / 3.0f));
        }
    }
    // The game's own 5:3 as it came in (a value 0.0005 off) is what is put back.
    {
        Mirror mm;
        Cam c; c.field = StockAspect + 0.0005f;
        const float own = c.field;
        Frame(c, mm, true, 16.0f / 9.0f, 1.0f, 1.1f);
        CHECK(c.field > 1.9f);
        Frame(c, mm, false, 16.0f / 9.0f, 1.0f, 1.1f);
        CHECK(Bits(c.field) == Bits(own));
    }
}

// --- the edge fade ----------------------------------------------------------------------------
static void TestEdgeFade(void)
{
    for (unsigned i = 0; i < EdgeQuads; i++)
    {
        CHECK(EdgeStrip(i, 0.0f, 60).w == 0);
        CHECK(EdgeStrip(i, 12.5f, 0).w == 0);
        CHECK(EdgeStrip(i, 1.5f, 60).w == 0);     // under 2 px: nothing
        CHECK(EdgeStrip(i, NAN, 60).w == 0);
    }
    CHECK(EdgeStrip(EdgeQuads, 20.0f, 60).w == 0);
    for (float band : { 2.0f, 12.5f, 33.0f, 57.14f, 60.0f, 500.0f })
        for (int fade : { 1, 35, 60, 100, 250 })
        {
            const int px = (int)(std::fmin(band, 60.0f) + 0.5f);
            int left = 0, right = 400, prevAlpha = 256;
            for (int k = 0; k < Strips; k++)
            {
                const Strip l = EdgeStrip((unsigned)k, band, fade), r = EdgeStrip((unsigned)(Strips + k), band, fade);
                CHECK(l.x == left);                      // contiguous from the left edge inward
                left += l.w;
                CHECK(r.x + r.w == right);               // and from the right edge inward
                right = r.x;
                CHECK(l.w == r.w && l.alpha == r.alpha); // symmetric
                CHECK((int)l.alpha <= prevAlpha);        // strongest at the edge
                CHECK(l.alpha <= AlphaMax);
                prevAlpha = l.alpha;
            }
            CHECK(left == px && right == 400 - px);      // exactly the band, capped at 60
            CHECK(EdgeStrip(0, band, fade).alpha > 0);
        }
    // Strength scales the alpha.
    CHECK(EdgeStrip(0, 12.5f, 100).alpha > EdgeStrip(0, 12.5f, 50).alpha);
    CHECK(EdgeStrip(0, 12.5f, 100).alpha <= AlphaMax);

    // Through Settings.cpp's filter quads.
    Settings plain;
    SetSettings(plain);
    SetEdgeFade(0.0f, 0);
    CHECK(GetScreenFilter() == ScreenFilter::Off && ScreenFilterQuadCount(ScreenFilter::Off) == 0);
    SetEdgeFade(12.5f, 60);
    CHECK(GetScreenFilter() == ScreenFilter::Edge);
    CHECK(ScreenFilterQuadCount(ScreenFilter::Edge) == EdgeQuads);
    for (unsigned i = 0; i < EdgeQuads; i++)
    {
        const FilterQuad q = ScreenFilterQuad(ScreenFilter::Edge, i);
        const Strip s = EdgeStrip(i, 13.0f, 60);   // the band is kept in whole px
        CHECK(q.x == s.x && q.w == s.w && q.y == 0 && q.h == 240 && q.colour == (uint32_t)s.alpha << 24);
    }
    CHECK(ScreenFilterQuad(ScreenFilter::Edge, EdgeQuads).w == 0);
    CHECK(std::string(ScreenFilterName(ScreenFilter::Edge)) == "edge");
    // With a chosen filter: its own quads first, then the strips.
    plain.filter = ScreenFilter::Warm;
    SetSettings(plain);
    CHECK(GetScreenFilter() == ScreenFilter::Warm);
    CHECK(ScreenFilterQuadCount(ScreenFilter::Warm) == 1 + EdgeQuads);
    CHECK(ScreenFilterQuad(ScreenFilter::Warm, 0).w == 400 && ScreenFilterQuad(ScreenFilter::Warm, 1).x == 0);
    // Vignette already darkens the edges: no strips, and never more quads than before.
    plain.filter = ScreenFilter::Vignette;
    SetSettings(plain);
    CHECK(ScreenFilterQuadCount(ScreenFilter::Vignette) == 20);
    // Under 2 px, or strength 0: off.
    SetEdgeFade(1.0f, 60);
    plain.filter = ScreenFilter::Off;
    SetSettings(plain);
    CHECK(GetScreenFilter() == ScreenFilter::Off);
    SetEdgeFade(30.0f, 0);
    CHECK(GetScreenFilter() == ScreenFilter::Off);
    SetEdgeFade(1e9f, 999);   // capped, not wrapped
    CHECK(GetScreenFilter() == ScreenFilter::Edge && ScreenFilterQuad(ScreenFilter::Edge, 3).x + ScreenFilterQuad(ScreenFilter::Edge, 3).w == BandMaxPx);
    SetEdgeFade(0.0f, 0);
    CHECK(GetScreenFilter() == ScreenFilter::Off);
}

// --- extra ambient actors: the heap guard, the slot table, keep-alive -------------------------
static void TestHeapGuard(void)
{
    const uint32_t need = ExtraActorBytes(96 * 1024);
    CHECK(need == 0x20000 + 0x7C0 + 96 * 1024);
    CHECK(ExtraActorBytes(0xFFFFFFF0u) == 0xFFFFFFFFu);
    CHECK(!LoadFits(need + HeapReserve - 1, need) && LoadFits(need + HeapReserve, need));
    CHECK(!LoadFits(0xFFFFFFFFu, 0xFFFFFFFFu) && !LoadFits(0xFFFFFFFFu, 0xFFFFFFFFu - HeapReserve + 1));
    // Every heap size within 64 KB of the edge: a load is never let through without the room.
    for (uint32_t largest = need + HeapReserve - 0x10000; largest <= need + HeapReserve + 0x10000; largest += 0x40)
    {
        Budget b; b.largest = largest; b.need = need; b.freeSlots = 4; b.extraCap = 4;
        const Admit a = AdmitActor(Kind::Ambient, b);
        CHECK((a == Admit::Load) == (largest >= need + HeapReserve));
        CHECK(a != Admit::Skip);
    }
    // Story and scripted actors are never refused or put off, whatever the heap or the table.
    for (Kind k : { Kind::Story, Kind::Scripted })
    {
        Budget b;
        CHECK(AdmitActor(k, b) == Admit::Load);
        b.largest = 0xFFFFFFFFu; b.need = 1;
        CHECK(AdmitActor(k, b) == Admit::Load);
        CHECK(!Keep(k, 101.0f, 100.0f, 1.25f) && Keep(k, 100.0f, 100.0f, 1.25f));
    }
    Budget full; full.largest = 64 << 20; full.need = need; full.freeSlots = 0; full.extraCap = 8;
    CHECK(AdmitActor(Kind::Ambient, full) == Admit::Skip);
    full.freeSlots = 3; full.extraNow = 8;
    CHECK(AdmitActor(Kind::Ambient, full) == Admit::Skip);
    CHECK(Keep(Kind::Ambient, 114.0f, 100.0f, 1.15f) && !Keep(Kind::Ambient, 116.0f, 100.0f, 1.15f));
    CHECK(!Keep(Kind::Ambient, 126.0f, 100.0f, 9.0f) && Keep(Kind::Ambient, 124.0f, 100.0f, 9.0f));   // capped at 1.25
    CHECK(Keep(Kind::Ambient, 100.0f, 100.0f, 0.5f) && !Keep(Kind::Ambient, 101.0f, 100.0f, 0.5f));    // never below the game's
}

// A walk through a town: people at fixed spots on a line, the player walking back and forth.
// The game keeps everyone within R (story and scripted always, ambient while it has slots). An
// option would add extra ambient people out to R * radius, each through AdmitActor, and keep
// them until R * radius * keep. The heap's largest block shrinks by `need` per extra and grows
// back on unload; a scene takes a big block for a while.
struct SimResult { unsigned loads = 0, unloads = 0, deferred = 0, maxExtra = 0, storyMissed = 0, overBudget = 0, overSlots = 0; };

static uint32_t s_rng = 12345;
static uint32_t Rand(void) { s_rng = s_rng * 1103515245u + 12345u; return s_rng >> 8; }

static SimResult Walk(float radius, float keep, uint32_t heapStart, unsigned cap, bool eventSpike)
{
    struct Person { float x; Kind kind; bool game = false, extra = false; };
    std::vector<Person> people;
    s_rng = 12345;
    for (int i = 0; i < 46; i++)
        people.push_back({ (float)(Rand() % 4000), i < 4 ? Kind::Story : i < 8 ? Kind::Scripted : Kind::Ambient });
    const float R = 600.0f;
    const uint32_t need = ExtraActorBytes(64 * 1024);
    uint32_t largest = heapStart;
    SimResult out;
    float px = 0.0f, v = 9.0f;
    for (int frame = 0; frame < 3000; frame++)
    {
        px += v;
        if (px > 4000.0f || px < 0.0f) v = -v;
        const bool spike = eventSpike && frame >= 1000 && frame < 1300;
        const uint32_t spikeBytes = spike ? 2u << 20 : 0u;
        unsigned used = 1, extras = 0;   // slot 0: the player
        for (const Person &p : people) used += p.game || p.extra ? 1 : 0;
        for (Person &p : people)
        {
            const float d = std::fabs(p.x - px);
            // The game's own: story / scripted always, ambient only into a free slot.
            if (d <= R && !p.game && !p.extra)
            {
                if (p.kind != Kind::Ambient || used < MoveModelSlots) { p.game = true; used++; }
            }
            else if (d > R && p.game) { p.game = false; used--; }
            if (p.kind != Kind::Ambient && d <= R && !p.game) out.storyMissed++;
        }
        for (const Person &p : people) extras += p.extra ? 1 : 0;
        for (Person &p : people)
        {
            if (p.kind != Kind::Ambient || p.game) continue;
            const float d = std::fabs(p.x - px);
            if (p.extra)
            {
                if (!Keep(Kind::Ambient, d, R * radius, keep)) { p.extra = false; extras--; used--; largest += need; out.unloads++; }
                continue;
            }
            if (d <= R || d > R * radius) continue;
            Budget b; b.largest = largest > spikeBytes ? largest - spikeBytes : 0; b.need = need;
            b.freeSlots = MoveModelSlots - used; b.extraNow = extras; b.extraCap = cap;
            const Admit a = AdmitActor(Kind::Ambient, b);
            if (a == Admit::Defer) out.deferred++;
            if (a != Admit::Load) continue;
            if (b.largest < need + HeapReserve) out.overBudget++;
            p.extra = true; extras++; used++; largest -= need; out.loads++;
        }
        // An extra that the game's radius reaches becomes the game's own (no second load).
        for (Person &p : people)
            if (p.extra && std::fabs(p.x - px) <= R) { p.extra = false; p.game = true; largest += need; }
        if (extras > out.maxExtra) out.maxExtra = extras;
        if (used > MoveModelSlots) out.overSlots++;
    }
    return out;
}

static void TestWalkSim(void)
{
    const uint32_t need = ExtraActorBytes(64 * 1024);
    // Room for everything: extras load, the cap holds, story never missed.
    const SimResult roomy = Walk(1.15f, 1.0f, 16u << 20, 6, false);
    CHECK(roomy.loads > 0 && roomy.maxExtra <= 6 && roomy.storyMissed == 0 && roomy.overBudget == 0 && roomy.overSlots == 0);
    // A heap with less than one extra's need plus the reserve: nothing extra ever loads, all deferred.
    const SimResult tight = Walk(1.15f, 1.0f, need + HeapReserve - 1, 6, false);
    CHECK(tight.loads == 0 && tight.deferred > 0 && tight.storyMissed == 0 && tight.overBudget == 0);
    // Room for exactly two: never a third at once.
    const SimResult two = Walk(1.25f, 1.0f, 2 * need + HeapReserve, 6, false);
    CHECK(two.maxExtra <= 2 && two.loads > 0 && two.overBudget == 0 && two.storyMissed == 0);
    // A scene takes 2 MB for 300 frames: extras wait, the story is untouched.
    const SimResult spike = Walk(1.25f, 1.0f, (2u << 20) + 3 * need, 6, true);
    CHECK(spike.deferred > 0 && spike.overBudget == 0 && spike.storyMissed == 0 && spike.overSlots == 0);
    // Off (radius 1): no extras at all.
    const SimResult off = Walk(1.0f, 1.0f, 16u << 20, 6, false);
    CHECK(off.loads == 0 && off.storyMissed == 0);
    // Cap 0: none.
    CHECK(Walk(1.25f, 1.0f, 16u << 20, 0, false).loads == 0);
    std::printf("field npc sim: roomy %u loads (max %u at once), tight %u deferred, two %u loads (max %u), spike %u deferred\n",
                roomy.loads, roomy.maxExtra, tight.deferred, two.loads, two.maxExtra, spike.deferred);

    // Keep-alive at the edge: someone standing just past the radius while the player steps back
    // and forth over 10 units. Without hysteresis it loads and unloads all the time.
    {
        const float R = 600.0f, spot = 600.0f * 1.15f + 4.0f;
        unsigned churn[2] = {};
        const float keeps[2] = { 1.0f, 1.1f };
        for (int k = 0; k < 2; k++)
        {
            bool in = false;
            for (int f = 0; f < 600; f++)
            {
                const float px = (f / 20) % 2 ? 10.0f : 0.0f;   // a step back and forth every 20 frames
                const float d = spot - px;
                if (!in && d <= R * 1.15f) { in = true; churn[k]++; }
                else if (in && !Keep(Kind::Ambient, d, R * 1.15f, keeps[k])) { in = false; churn[k]++; }
            }
        }
        CHECK(churn[0] >= 20 && churn[1] == 1);
        std::printf("field npc keep-alive: %u loads/unloads at keep 1.0, %u at keep 1.1\n", churn[0], churn[1]);
    }
}

int main()
{
    TestSettings();
    TestViewMath();
    TestMirror();
    TestEdgeFade();
    TestHeapGuard();
    TestWalkSim();
    if (s_failures != 0)
    {
        std::printf("field npc: %d of %d checks failed\n", s_failures, s_checks);
        return 1;
    }
    std::printf("field npc: settings, view math, camera mirror, edge fade, heap guard and walk sim: %d checks passed\n", s_checks);
    return 0;
}
