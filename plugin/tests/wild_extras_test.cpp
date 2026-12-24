// Host tests for WildExtras (owner, 13 Dec: a sprinkle of missing Pokémon and every starter).
// Build and run: make -C tests.

#include "WildExtras.hpp"

#include <cstdio>
#include <set>

using namespace OneScreen::WildExtras;

static int s_failures = 0;

#define CHECK(cond) \
    do { if (!(cond)) { std::printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); s_failures++; } } while (0)

static void CheckLines(const Line *lines, unsigned n, std::set<unsigned> &seen)
{
    for (unsigned i = 0; i < n; i++)
    {
        const Line &l = lines[i];
        // Kanto to Kalos only (no future-generation Pokémon), Alola's starters aside.
        CHECK(l.base >= 1 && l.base <= 730);
        CHECK(l.base <= 721 || (l.base >= 722 && l.base <= 730));
        CHECK(seen.insert(l.base).second);   // each line once
        if (l.mid != 0) CHECK(l.mid > l.base && l.midLevel >= 2 && l.midLevel <= 60);
        if (l.last != 0) CHECK(l.mid != 0 && l.last > l.mid && l.lastLevel > l.midLevel && l.lastLevel <= 60);
        CHECK(StageFor(l.base, 1) == l.base);
        if (l.mid != 0) CHECK(StageFor(l.base, l.midLevel) == l.mid);
        if (l.last != 0) CHECK(StageFor(l.base, 100) == l.last);
        CHECK(!IsWater(l.base));
    }
}

int main()
{
    std::set<unsigned> seen;
    unsigned land = 0, water = 0, starters = 0;
    CheckLines(LandLines(land), land, seen);
    CheckLines(WaterLines(water), water, seen);
    CheckLines(StarterLines(starters), starters, seen);
    CHECK(land >= 80 && water >= 10 && starters == 21);

    // The zone's picks never change, and they're spread out.
    std::set<unsigned> zoneLand;
    for (unsigned z = 0; z < 320; z++)
    {
        CHECK(ZoneLand((uint16_t)z) == ZoneLand((uint16_t)z));
        zoneLand.insert(ZoneLand((uint16_t)z));
    }
    CHECK(zoneLand.size() >= land * 3 / 4);

    // Rates: land, water and starter.
    Kind kind;
    const uint16_t pikipek = 731, magikarp = 129;
    CHECK(Pick(5, pikipek, 0, 0, kind) == ZoneLand(5) && kind == Kind::Zone);
    CHECK(Pick(5, magikarp, 0, 0, kind) == ZoneWater(5) && kind == Kind::Water);
    CHECK(Pick(5, pikipek, ZoneRate, 3, kind) == StarterLines(starters)[3].base && kind == Kind::Starter);
    CHECK(Pick(5, magikarp, ZoneRate, 3, kind) == 0 && kind == Kind::None);   // no starters on the water
    CHECK(Pick(5, pikipek, ZoneRate + StarterRate, 0, kind) == 0);
    CHECK(Pick(5, pikipek, 999, 0, kind) == 0);
    // Every starter can turn up.
    std::set<unsigned> st;
    for (unsigned e = 0; e < 100; e++)
        st.insert(Pick(1, pikipek, ZoneRate, e, kind));
    CHECK(st.size() == starters);

    // Island Scan: 28 spots, each zone once per side, each species once; a scan roll there
    // gives it as is, a scan roll elsewhere gives nothing.
    {
        unsigned n = 0;
        const ScanSpot *spots = ScanSpots(n);
        CHECK(n == 28);
        std::set<unsigned> species, keys;
        for (unsigned i = 0; i < n; i++)
        {
            CHECK(species.insert(spots[i].species).second);
            CHECK(keys.insert(spots[i].zone * 2u + (spots[i].water ? 1u : 0u)).second);
            CHECK(ScanSpecies(spots[i].zone, spots[i].water) == spots[i].species);
            const uint16_t drawn = spots[i].water ? 129 : 10;   // Magikarp / Caterpie: some slot of that kind
            Kind kind = Kind::None;
            const uint16_t got = Pick(spots[i].zone, drawn, ZoneRate + StarterRate, 0, kind);
            CHECK(got == spots[i].species && kind == Kind::Scan);
        }
        Kind kind = Kind::None;
        CHECK(Pick(999, 10, ZoneRate + StarterRate, 0, kind) == 0 && kind == Kind::None);
        CHECK(Pick(6, 10, ZoneRate + StarterRate + ScanRate, 0, kind) == 0);
    }

    if (s_failures == 0)
        std::printf("wild_extras_test: all passed (%u land, %u water, %u starters)\n", land, water, starters);
    return s_failures == 0 ? 0 : 1;
}
