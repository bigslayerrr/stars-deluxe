// Host test for GpuQuad's shadow gate: the rules (Includes/UI/ShadowGate.hpp), and the shipped walk of
// the game's command lists (cut out of Sources/UI/GpuQuad.cpp) paused and started again: what it
// then knows of the GPU's registers must be what a walk that never paused knows.
// Build and run: make -C tests
#include "UI/ShadowGate.hpp"

#include <atomic>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <vector>

using u8 = uint8_t; using u32 = uint32_t; using s32 = int32_t; using u64 = uint64_t;
// The PICA registers the walk itself looks at (public hardware documentation).
enum : u32
{
    GPUREG_DRAWARRAYS = 0x22E, GPUREG_DRAWELEMENTS = 0x22F, GPUREG_CMDBUF_SIZE0 = 0x238, GPUREG_CMDBUF_ADDR0 = 0x23A,
    GPUREG_CMDBUF_JUMP0 = 0x23C, GPUREG_CMDBUF_JUMP1 = 0x23D, GPUREG_VSH_CODETRANSFER_CONFIG = 0x2CB,
    GPUREG_VSH_CODETRANSFER_DATA = 0x2CC, GPUREG_VSH_OPDESCS_CONFIG = 0x2D5, GPUREG_VSH_OPDESCS_DATA = 0x2D6
};
struct RecursiveLock {};
struct Hook {};
using OneScreen::UI::ShadowGate;
#pragma GCC diagnostic ignored "-Wint-to-pointer-cast"
#pragma GCC diagnostic ignored "-Wunused-variable"
#pragma GCC diagnostic ignored "-Wunused-function"
#include "build/shadow_gate_walk.inc"

static int s_failures = 0, s_checksRun = 0;
#define CHECK(c) do { s_checksRun++; if (!(c)) { s_failures++; std::printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #c); } } while (0)

static void Rules()
{
    ShadowGate g;
    for (int i = 0; i < 200; i++) CHECK(g.Frame(true, 0));      // the plugin draws itself: as before, every frame
    for (u32 i = 1; i < ShadowGate::LingerFrames; i++) { CHECK(!g.Frame(false, 0)); CHECK(g.following); }
    CHECK(g.Frame(true, 0));                                    // a short gap costs nothing
    for (u32 i = 0; i < ShadowGate::LingerFrames; i++) g.Frame(false, 0);
    CHECK(!g.following && g.stops == 1);
    for (int i = 0; i < 5000; i++) CHECK(!g.Frame(false, 0) && !g.following);
    CHECK(!g.Frame(true, 0) && g.following);                    // starts again, draws nothing yet
    u32 waited = 0;
    while (!g.Frame(true, 0)) waited++;
    CHECK(waited == ShadowGate::WarmFrames - 1 && g.late == 0);
    CHECK(g.Frame(true, 99));                                   // once known, it stays known
    for (u32 i = 0; i < ShadowGate::LingerFrames; i++) g.Frame(false, 0);
    g.Frame(true, 0);
    waited = 0;
    while (!g.Frame(true, 2)) waited++;                         // two registers the game doesn't set again
    CHECK(waited == ShadowGate::MaxWarmFrames - 1 && g.late == 1 && g.lateMissing == 2);
    // Dropped again while warming up: no draw from a half-known state.
    for (u32 i = 0; i < ShadowGate::LingerFrames; i++) g.Frame(false, 0);
    g.Frame(true, 0); g.Frame(true, 0);
    for (u32 i = 0; i < ShadowGate::LingerFrames; i++) CHECK(!g.Frame(false, 0));
    CHECK(!g.following && !g.warm);
}

static u32 s_random = 12345;
static u32 Random() { s_random = s_random * 1664525u + 1013904223u; return s_random >> 3; }

int main()
{
    Rules();

    // A game of 120 followed registers: most set every frame, some every third frame, ten only once, at
    // the start; and as many again that nothing follows.
    std::memset(s_track, 0, sizeof(s_track));
    std::vector<u32> ids, others;
    for (u32 id = 0x40; ids.size() < 120; id += 3) { ids.push_back(id); s_track[id] = 1; others.push_back(id + 1); }
    std::vector<u32> truth(RegCount, 0);
    ShadowGate gate;
    u64 walkedOff = 0, walkedOn = 0;
    int draws = 0;
    for (int frame = 0; frame < 3000; frame++)
    {
        std::vector<u32> list;
        const auto set = [&](u32 id, u32 value) { list.push_back(value); list.push_back(0xFu << 16 | id); };
        for (size_t i = 0; i < ids.size(); i++)
        {
            if (i % 12 == 0 ? frame != 0 : i % 3 == 0 && frame % 3 != 0) continue;
            truth[ids[i]] = Random();
            set(ids[i], truth[ids[i]]);
            set(others[i], Random());
        }
        // Drawn with at the start, in the middle and at the end; not in between.
        const bool wanted = frame < 100 || (frame > 1000 && frame < 1200) || frame > 2500;
        if (gate.following) (wanted ? walkedOn : walkedOff) += Walk(Shadow(), list.data(), (u32)list.size(), true, s_track);
        u32 missing = 0;
        for (u32 id = 0; id < RegCount; id++) if (s_track[id] == 1 && (s_seen[id] & ~s_fresh[id]) != 0) missing++;
        const bool was = gate.following, draw = gate.Frame(wanted, gate.following && !gate.warm ? missing : 0);
        if (gate.following && !was) std::memset(s_fresh, 0, sizeof(s_fresh));
        CHECK(!draw || wanted);
        if (!draw) continue;
        draws++;
        bool same = true;
        for (u32 id : ids) same = same && s_reg[id] == truth[id];
        CHECK(same);        // what goes back to the GPU is what the game had there
    }
    CHECK(gate.stops == 2 && gate.starts == 2);
    CHECK(draws > 100 + 199 - 40 + 499 - 40);
    CHECK(walkedOff > 0 && walkedOff < walkedOn);       // only the linger's 60 frames, twice
    std::printf("shadow_gate_test: %d checks, %d failures (%d frames drawn, all with the game's own state)\n", s_checksRun, s_failures, draws);
    return s_failures != 0;
}
