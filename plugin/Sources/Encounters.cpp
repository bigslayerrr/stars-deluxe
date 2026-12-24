#include "Encounters.hpp"
#include "WildExtras.hpp"
#include "BattleRules.hpp"
#include "Where.hpp"
#include "Settings.hpp"
#include "CutsceneSkip.hpp"
#include "Follower.hpp"
#include "Scene.hpp"

#include <cstring>

#include <3ds.h>
#include <CTRPluginFramework.hpp>

// Stars Deluxe: Ultra Moon exclusives and rare SOS answers (owner,
// 11 Dec). Ultra Sun v1.2 addresses (static.crs exports and the
// code at each):
//
// A zone's wild table (world data "EA" entries, copied into Field::Encount::PokeSet at +0x21C)
// is 0x180 bytes per time of day: levels, 10 slot rates, then 9 blocks of 10 slots, each slot a
// u32 whose low u16 is species | form << 11. Block 0 is the grass (or water, fishing...), blocks
// 1-7 the SOS allies, which run parallel to it, block 8 other data.
//
// 0x3A8580(pokeSet, out, levelMax*, slot*, minLevel, maxLevel, ?, random) makes the Pokémon from
// the slot the game drew: it reads only the slot's u16 (species to out+0, level to out+4, form
// to out+5). It is called for a wild encounter (0x3A84C0, from SetNormalEncountData) and for an
// SOS ally (0x3A8EC0, 0x3A91FC, 0x3A9420, all under PokeSet::SetupLotteryIntruderPokeParam
// 0x3A922C). The hook passes a slot of its own when it swaps.

namespace OneScreen
{
    using namespace CTRPluginFramework;

    namespace
    {
        const u32 MakeFromSlot = 0x3A8580, IntruderLottery = 0x3A922C;

        // Field scripts ask the game's version through the native "RomGetVersion": the table of
        // {name, function} at 0x5E9310.. has it at 0x5E9352 (name 0x656798), its function
        // 0x3801B8 returns 32 (Ultra Sun; Ultra Moon is 33). The fossil shop (one list per
        // version) and the Ultra Space legend dens ask it; the plugin answers per zone.
        const u32 VersionEntry = 0x5E9352, VersionName = 0x656798, VersionFunc = 0x3801B8;
        const u32 RomUltraSun = 32, RomUltraMoon = 33;
        const u32 GameManagerPtr = 0x6A59C4, GmLocation = 0x2C, LocWork = 0x88, WorkZone = 0x1C;

        // Where the answer changes (owner, 11 Dec):
        //  - Ultra Space: the Ultra Beast worlds (zones 326-332, Ultra Jungle .. Ultra Ruin) and the
        //    Ultra Space Wilds (333-336, the legend dens): each visit is Ultra Moon half the time,
        //    so a den holds Lugia instead of Ho-Oh, Pheromosa instead of Buzzwole, and so on.
        //  - Olivia's fossil shop (Konikoni): its stock alternates on each visit, Ultra Sun's
        //    fossils, then Ultra Moon's.
        const u16 UltraSpaceFirst = 326, UltraSpaceLast = 336;
        // Konikoni City (place name 72): the street (91) and its buildings. The fossil seller is in Olivia's
        // house (zones 120-122); any Konikoni zone whose script asks for the version takes turns: Ultra Sun on one visit, Ultra Moon on
        // the next. A building that never asks never uses up a turn.
        bool KonikoniBuilding(u32 zone)
        {
            return zone == 91 || (zone >= 114 && zone <= 122) || zone == 144 || zone == 145 || zone == 153 || zone == 154 || zone == 161;
        }

        constexpr u16 Mon(u16 species, u16 form = 0) { return (u16)(species | (form << 11)); }

        // One table: a slot's Pokémon -> another, with a chance, for wild Pokémon, SOS allies or
        // both; first matching rule whose roll comes up wins. More rows are cheap to add.
        enum Where : u8 { Wild = 1, Sos = 2, Both = 3 };
        enum Kind : u8 { UltraMoonSwap, RareAnswer, NewSpawn };
        struct Rule
        {
            u16 from, to;
            u8 percent;
            u8 where;
            u8 kind;
            u8 minLevel;    // the level is raised to at least this (0: the table's)
            u8 levelBonus;  // and this is added to it
            bool anySize;   // Pumpkaboo / Gourgeist: a random size
        };
        const Rule Rules[] = {
            // Ultra Sun exclusive -> its Ultra Moon counterpart in the same slot, half the time
            // (Ultra Moon's tables are Ultra Sun's with these swapped). Golurk, Whimsicott,
            // Clauncher and Houndour are not in Ultra Sun's wild tables; their rows only matter
            // where the game has them.
            { Mon(37, 1), Mon(27, 1), 50, Both, UltraMoonSwap, 0, 0, false },   // Alolan Vulpix -> Alolan Sandshrew
            { Mon(38, 1), Mon(28, 1), 50, Both, UltraMoonSwap, 0, 0, false },   // Alolan Ninetales -> Alolan Sandslash
            { Mon(228), Mon(309), 50, Both, UltraMoonSwap, 0, 0, false },       // Houndour -> Electrike
            { Mon(229), Mon(310), 50, Both, UltraMoonSwap, 0, 0, false },       // Houndoom -> Manectric
            { Mon(622), Mon(343), 50, Both, UltraMoonSwap, 0, 0, false },       // Golett -> Baltoy
            { Mon(623), Mon(344), 50, Both, UltraMoonSwap, 0, 0, false },       // Golurk -> Claydol
            { Mon(546), Mon(548), 50, Both, UltraMoonSwap, 0, 0, false },       // Cottonee -> Petilil
            { Mon(547), Mon(549), 50, Both, UltraMoonSwap, 0, 0, false },       // Whimsicott -> Lilligant
            { Mon(550, 0), Mon(550, 1), 50, Both, UltraMoonSwap, 0, 0, false }, // Basculin Red-Striped -> Blue-Striped
            { Mon(627), Mon(629), 50, Both, UltraMoonSwap, 0, 0, false },       // Rufflet -> Vullaby
            { Mon(628), Mon(630), 50, Both, UltraMoonSwap, 0, 0, false },       // Braviary -> Mandibuzz
            { Mon(692), Mon(690), 50, Both, UltraMoonSwap, 0, 0, false },       // Clauncher -> Skrelp
            { Mon(693), Mon(691), 50, Both, UltraMoonSwap, 0, 0, false },       // Clawitzer -> Dragalge
            { Mon(766), Mon(765), 50, Both, UltraMoonSwap, 0, 0, false },       // Passimian -> Oranguru
            { Mon(776), Mon(780), 50, Both, UltraMoonSwap, 0, 0, false },       // Turtonator -> Drampa

            // An SOS ally that is a middle (or, where the middle stage is not wild, first) stage
            // answers as its final stage 1 in 100 (owner, 11 Dec).
            { Mon(63), Mon(65), 1, Sos, RareAnswer, 0, 0, false },              // Abra -> Alakazam
            { Mon(64), Mon(65), 1, Sos, RareAnswer, 0, 0, false },              // Kadabra -> Alakazam
            { Mon(67), Mon(68), 1, Sos, RareAnswer, 0, 0, false },              // Machoke -> Machamp
            { Mon(75, 1), Mon(76, 1), 1, Sos, RareAnswer, 0, 0, false },        // Alolan Graveler -> Alolan Golem
            { Mon(93), Mon(94), 1, Sos, RareAnswer, 0, 0, false },              // Haunter -> Gengar
            { Mon(525), Mon(526), 1, Sos, RareAnswer, 0, 0, false },            // Boldore -> Gigalith
            { Mon(532), Mon(534), 1, Sos, RareAnswer, 0, 0, false },            // Timburr -> Conkeldurr
            { Mon(533), Mon(534), 1, Sos, RareAnswer, 0, 0, false },            // Gurdurr -> Conkeldurr
            { Mon(708), Mon(709), 1, Sos, RareAnswer, 0, 0, false },            // Phantump -> Trevenant
            { Mon(710), Mon(711), 1, Sos, RareAnswer, 0, 0, true },             // Pumpkaboo -> Gourgeist

            // New wild spawns for the trade evolvers Ultra Sun only has by evolution (owner,
            // 11 Dec): Kadabra next to Abra (Route 2, Hau'oli outskirts) at Lv16+, Timburr next to
            // Machop (Ten Carat Hill), Gurdurr next to Machoke (Vast Poni Canyon), Pumpkaboo
            // next to Gastly (Hau'oli Cemetery, Memorial Hill). They answer SOS calls there too.
            { Mon(63), Mon(64), 15, Both, NewSpawn, 16, 8, false },             // Abra -> Kadabra
            { Mon(66), Mon(532), 25, Both, NewSpawn, 0, 0, false },             // Machop -> Timburr
            { Mon(67), Mon(533), 25, Both, NewSpawn, 0, 0, false },             // Machoke -> Gurdurr
            { Mon(92), Mon(710), 25, Both, NewSpawn, 0, 0, true },              // Gastly -> Pumpkaboo
        };

        Hook s_make, s_intruder;
        bool s_ready = false, s_force = false;
        volatile int s_inIntruder = 0;
        volatile u32 s_wild = 0, s_sos = 0, s_swapped = 0, s_rare = 0, s_spawned = 0;
        volatile u16 s_lastFrom = 0, s_lastTo = 0;
        volatile u32 s_set = 0;
        u16 s_testMon = 0;  // test only: every slot reads as this Pokémon
        u32 s_slot = 0;   // the slot handed to the game instead of the table's
        bool s_moon = false;                       // test only: answer Ultra Moon everywhere
        volatile u16 s_zoneSeen = 0xFFFF;          // the zone the frame poll saw last
        volatile bool s_visitMoon = false;         // this visit's answer in a policy zone
        volatile u32 s_fossilVisits = 0, s_spaceVisits = 0, s_spaceMoon = 0;
        volatile bool s_konikoniMoonNext = false;  // the answer for the next visit that asks
        volatile bool s_konikoniAsked = false;     // this Konikoni visit asked at least once
        volatile u16 s_decidedZone = 0xFFFF;       // the visit whose answer is already fixed
        volatile bool s_freshDecision = false;     // fixed since the last frame poll
        volatile u32 s_versionCalls = 0, s_versionMoon = 0;
        volatile u16 s_versionZones[6] = {};       // the last zones whose scripts asked
        u32 s_rand = 0;
        // Wild extras (WildExtras.hpp): off unless wild_extras = on.
        volatile bool s_extras = false;
        volatile u32 s_extraZone = 0, s_extraWater = 0, s_extraStarter = 0, s_extraScan = 0;
        volatile u16 s_extraLast = 0, s_extraLastZone = 0xFFFF;
        volatile u8 s_extraLastLevel = 0;
        volatile u32 s_extraForce = 0;   // test only: 1 zone pick, 2 starter, every wild battle

        // The plugin's own random numbers, so the game's own sequence is left as it is.
        u32 Next(void)
        {
            if (s_rand == 0)
                s_rand = (u32)svcGetSystemTick() | 1;
            s_rand ^= s_rand << 13;
            s_rand ^= s_rand >> 17;
            s_rand ^= s_rand << 5;
            return s_rand;
        }

        bool Chance(u32 percent) { return s_force || (Next() % 100) < percent; }

        // Pumpkaboo's sizes: Small 30%, Average 40%, Large 20%, Super Size 10%.
        u16 Size(void)
        {
            const u32 r = Next() % 100;
            return r < 30 ? 1 : r < 70 ? 0 : r < 90 ? 2 : 3;
        }

        u32 ZoneNow(void);

        u32 MakeHook(u32 set, u32 out, u32 levelMax, u32 slot, u32 a4, u32 a5, u32 a6, u32 a7)
        {
            const bool sos = s_inIntruder > 0;
            if (sos) s_sos++; else s_wild++;
            s_set = set;
            const Rule *hit = nullptr;
            if (slot != 0)
            {
                const u16 mon = s_testMon != 0 ? s_testMon : *(const u16 *)slot;
                const u16 base = (mon & 0x7FF) == 710 ? (u16)710 : mon;   // any Pumpkaboo size
                u16 to = 0;
                for (const Rule &r : Rules)
                {
                    if (r.from != base || (r.where & (sos ? Sos : Wild)) == 0 || !Chance(r.percent))
                        continue;
                    hit = &r;
                    to = r.anySize ? Mon(r.to, (r.from == base && base == 710) ? (u16)(mon >> 11) : Size()) : r.to;
                    if (r.kind == UltraMoonSwap) s_swapped++;
                    else if (r.kind == RareAnswer) s_rare++;
                    else s_spawned++;
                    break;
                }
                if (to == 0 && s_testMon != 0)
                    to = s_testMon;
                if (to != 0)
                {
                    s_lastFrom = mon;
                    s_lastTo = to;
                    s_slot = (*(const u32 *)slot & 0xFFFF0000u) | to;
                    slot = (u32)&s_slot;
                }
            }
            // Wild extras: a Pokémon Ultra Sun has no wild slot for, now and then (not for SOS
            // allies, not in Ultra Space, not over a swap above).
            u16 extra = 0;
            bool asIs = false;   // an Island Scan Pokemon keeps its species at any level
            if (hit == nullptr && !sos && slot != 0 && s_testMon == 0 && (s_extras || s_extraForce != 0))
            {
                const u32 zone = ZoneNow();
                if (zone < UltraSpaceFirst || zone > UltraSpaceLast)
                {
                    const u32 roll = s_extraForce == 1 ? 0 : s_extraForce == 2 ? WildExtras::ZoneRate
                                     : s_extraForce == 3 ? WildExtras::ZoneRate + WildExtras::StarterRate : Next() % 1000;
                    WildExtras::Kind kind;
                    extra = WildExtras::Pick(ZoneAreaKey((u16)zone), *(const u16 *)slot, roll, Next(), kind);
                    if (extra != 0)
                    {
                        asIs = kind == WildExtras::Kind::Scan;
                        if (kind == WildExtras::Kind::Scan) s_extraScan++;
                        else if (kind == WildExtras::Kind::Starter) s_extraStarter++;
                        else if (kind == WildExtras::Kind::Water) s_extraWater++;
                        else s_extraZone++;
                        s_extraLastZone = (u16)zone;
                    }
                }
            }
            const u32 result = HookContext::GetCurrent().OriginalFunction<u32>(set, out, levelMax, slot, a4, a5, a6, a7);
            if (extra != 0 && out != 0)
            {
                // The game has made the slot's Pokémon (species +0, level +4, form +5): the
                // extra one takes its place at the same level, at the stage that level reaches.
                const u8 level = *(volatile u8 *)(out + 4);
                const u16 made = asIs ? extra : WildExtras::StageFor(extra, level);
                *(volatile u16 *)out = made;
                *(volatile u8 *)(out + 5) = 0;
                s_extraLast = made;
                s_extraLastLevel = level;
            }
            if (hit != nullptr && out != 0 && (hit->minLevel != 0 || hit->levelBonus != 0))
            {
                u32 level = *(volatile u8 *)(out + 4) + hit->levelBonus;
                if (level < hit->minLevel) level = hit->minLevel;
                if (level > 100) level = 100;
                *(volatile u8 *)(out + 4) = (u8)level;
            }
            return result;
        }

        u32 ZoneNow(void)
        {
            const u32 gm = *(const u32 *)GameManagerPtr;
            const u32 location = gm ? *(const u32 *)(gm + GmLocation) : 0;
            const u32 work = location ? *(const u32 *)(location + LocWork) : 0;
            return work ? *(const u32 *)(work + WorkZone) : 0xFFFF;
        }

        u32 RomVersionNative(u32 amx, u32 params)
        {
            (void)amx;
            (void)params;
            const u16 zone = (u16)ZoneNow();
            s_versionCalls++;
            if (s_versionZones[0] != zone)
            {
                for (int i = 5; i > 0; i--)
                    s_versionZones[i] = s_versionZones[i - 1];
                s_versionZones[0] = zone;
            }
            const bool space = zone >= UltraSpaceFirst && zone <= UltraSpaceLast;
            const bool konikoni = KonikoniBuilding(zone);
            if ((space || konikoni) && s_decidedZone != zone)
            {
                // The first question in a new visit fixes the answer for the whole visit. Decided
                // here, on the game thread, because a zone's scripts can ask before the plugin's
                // frame poll has seen the zone change.
                s_visitMoon = space ? (Next() & 1) != 0 : s_konikoniMoonNext;
                s_decidedZone = zone;
                s_freshDecision = true;
                if (space) { s_spaceVisits++; if (s_visitMoon) s_spaceMoon++; }
            }
            if (konikoni)
                s_konikoniAsked = true;
            const bool moon = s_moon || ((space || konikoni) && s_visitMoon);
            if (moon)
                s_versionMoon++;
            return moon ? RomUltraMoon : RomUltraSun;
        }

        u32 IntruderHook(u32 set, u32 param, u32 random, u32 type, u32 arg4)
        {
            s_inIntruder++;
            const u32 r = HookContext::GetCurrent().OriginalFunction<u32>(set, param, random, type, arg4);
            s_inIntruder--;
            return r;
        }

        bool Install(Hook &hook, u32 address, u32 callback, const char *name, std::string &report)
        {
            hook.InitializeForMitm(address, callback);
            if (hook.Enable() != HookResult::Success)
            {
                report += Utils::Format(" %s:fail", name);
                return false;
            }
            return true;
        }

        const char *Name(u16 mon)
        {
            switch (mon & 0x7FF)
            {
                case 27: return "Alolan Sandshrew";
                case 28: return "Alolan Sandslash";
                case 309: return "Electrike";
                case 310: return "Manectric";
                case 343: return "Baltoy";
                case 344: return "Claydol";
                case 548: return "Petilil";
                case 549: return "Lilligant";
                case 550: return "Basculin";
                case 629: return "Vullaby";
                case 630: return "Mandibuzz";
                case 690: return "Skrelp";
                case 691: return "Dragalge";
                case 765: return "Oranguru";
                case 780: return "Drampa";
                case 65: return "Alakazam";
                case 68: return "Machamp";
                case 76: return "Alolan Golem";
                case 94: return "Gengar";
                case 526: return "Gigalith";
                case 534: return "Conkeldurr";
                case 709: return "Trevenant";
                case 711: return "Gourgeist";
                case 64: return "Kadabra";
                case 532: return "Timburr";
                case 533: return "Gurdurr";
                case 710: return "Pumpkaboo";
                default: return "?";
            }
        }
    }

    // Ultra Space (owner, 11-12 Dec): Ultra Moon's wormhole legendaries and Ultra Beasts in Ultra
    // Sun. Each Pokémon the game makes from a spec passes CoreSpecHook, which swaps the species:
    // a den's Ultra Sun legendary becomes its Ultra Moon partner half the time (never a partner
    // already caught), Buzzwole and Kartana become Pheromosa and Celesteela half the time and
    // Stakataka now and then. The shiny roll comes after, so the odds setting and the Shiny Charm
    // apply as to anything else. A swapped Pokémon gets its own moves from the static encounter
    // table: 0x38-byte records in the heap (about 236, loaded with the field near 0x3000C000)
    // holding BOTH versions' wormhole Pokémon; +8 species u16, +0xA form, +0xB level, +0x14 four
    // moves. Found by Articuno's record, which both versions share.
    namespace
    {
        const u32 RecordSize = 0x38;
        // Anchor: Articuno's record (in both versions, never swapped): species 144 Lv 60, no item.
        const u32 AnchorWord0 = 0x3C000090, AnchorWord1 = 0x0110FFFF;
        const u32 ScanFrom = 0x30000000, ScanTo = 0x30080000;
        const int RecordsBefore = 200, RecordsAfter = 120;     // around the anchor (table ~236)

        u32 s_anchor = 0;                // address of the anchor record (0: not found)
        u32 s_scanWait = 0, s_scanMisses = 0, s_scans = 0, s_tableLoads = 0;
        u16 s_testFrom = 0, s_testTo = 0;   // test: every `from` record reads as `to`

        bool ReadRecord(u32 at, u8 *out)
        {
            for (u32 i = 0; i < RecordSize; i += 4)
            {
                u32 w = 0;
                if (!Process::Read32(at + i, w)) return false;
                std::memcpy(out + i, &w, 4);
            }
            return true;
        }

        u16 RecordSpecies(u32 at)
        {
            u32 w = 0;
            return Process::Read32(at + 8, w) ? (u16)w : 0;
        }

        bool AnchorValid(u32 at)
        {
            u32 a = 0, b = 0;
            return at != 0 && Process::Read32(at + 8, a) && Process::Read32(at + 12, b) && a == AnchorWord0 && b == AnchorWord1;
        }

        // Scan the low heap for the anchor; the neighbours must look like records too.
        u32 FindAnchor(void)
        {
            s_scans++;
            for (u32 page = ScanFrom; page < ScanTo; page += 0x1000)
            {
                if (!Process::CheckAddress(page, MEMPERM_READ)) continue;
                const volatile u32 *w = reinterpret_cast<const volatile u32 *>(page);
                for (u32 i = 0; i < 0x1000 / 4 - 1; i++)
                {
                    if (w[i] != AnchorWord0 || w[i + 1] != AnchorWord1) continue;
                    const u32 rec = page + i * 4 - 8;
                    const u16 before = RecordSpecies(rec - RecordSize), after = RecordSpecies(rec + RecordSize);
                    if (before >= 1 && before <= 1024 && after >= 1 && after <= 1024)
                        return rec;
                }
            }
            return 0;
        }

        // Every record of `species` in the table (up to max), by address.
        u32 RecordsOf(u16 species, u32 *out, u32 max)
        {
            u32 n = 0;
            for (int k = -RecordsBefore; k <= RecordsAfter && n < max; k++)
            {
                const u32 at = s_anchor + k * (int)RecordSize;
                if (RecordSpecies(at) == species) out[n++] = at;
            }
            return n;
        }

        // Every Pokémon the game makes from an "initial spec" (wild, static, gift...) goes through
        // CoreParam::CoreParam(heap, InitialSpec const&) at 0x3267F0 (PokemonParam's constructor
        // 0x3207A8 calls it). The spec is 0x38 bytes, copied whole (0x320C4C): +0 personality
        // (-1 random), +8 shiny mode, +0x10 ID, +0x18 species (u16), form, level, +0x23 the shiny
        // roll count. The shiny roll (ShinyOdds) runs on the spec after this, so a swapped Pokémon
        // gets the odds setting and the Shiny Charm like any other.
        const u32 CoreFromSpec = 0x3267F0, SpecSize = 0x38, SpecSpecies = 0x18;
        Hook s_specHook;
        struct SpecSeen { u16 zone, species, made; u8 form, level, rolls; u32 rare, rareHi; u32 native; s32 args[3]; bool script; u32 calls[8]; };

        // Return addresses on the stack (a word in code whose previous instruction is a BL or
        // BLX): the call chain that is making this Pokémon, nearest first.
        bool CodeAddress(u32 w) { return (w >= 0x100000 && w < 0x600000) || (w >= 0x6E0000 && w < 0x900000); }
        u32 CallChain(u32 sp, u32 *out, u32 max)
        {
            u32 n = 0;
            for (u32 a = sp; a < sp + 0x600 && n < max; a += 4)
            {
                if ((a & 0xFFF) == 0 && !Process::CheckAddress(a, MEMPERM_READ)) break;
                const u32 w = *(const u32 *)a;
                if (!CodeAddress(w) || (w & 3) != 0 || !Process::CheckAddress(w - 4, MEMPERM_READ)) continue;
                const u32 ins = *(const u32 *)(w - 4);
                if ((ins & 0x0F000000) == 0x0B000000 || (ins & 0xFE000000) == 0xFA000000 || (ins & 0x0FFFFFF0) == 0x012FFF30)
                    out[n++] = w;
            }
            return n;
        }
        SpecSeen s_specs[8];
        volatile u32 s_specCount = 0, s_specSwaps = 0, s_movesFixed = 0;
        // The Pokémon made by the last swap: the caller then sets its moves from the original's
        // data (a den gives Ho-Oh Sacred Fire, ...), which SetWazaHook maps to the new one's.
        volatile u32 s_swapSelf = 0;
        volatile u16 s_swapFrom = 0, s_swapTo = 0;
        // A static (symbol) battle's Pokemon, from its call chain (return addresses on the stack,
        // Ultra Sun v1.2 code.bin): 3207B4 <- 4BC664 <- 399C18 <- 399610 <- 3A7DF8.
        const u32 StaticCaller = 0x399610;

        [[maybe_unused]] bool Has(const u32 *chain, u32 n, u32 addr) { for (u32 i = 0; i < n; i++) if (chain[i] == addr) return true; return false; }

        const u32 SetWazaAt = 0x3262C0;          // CoreParam::SetWaza(slot, WazaNo)
        const u32 MovesAt = 0x14;                // four u16 moves in a static record
        Hook s_wazaHook;

        // Record moves, cached while the table is loaded (it is gone during a battle).
        struct MoveCache { u16 species; u16 moves[4]; };
        MoveCache s_moveCache[112];
        volatile u32 s_moveCacheCount = 0;
        volatile u32 s_wazaCalls = 0;

        // Every record of the species (some have more than one, with different moves).
        void CacheMoves(u16 species)
        {
            if (species == 0 || !AnchorValid(s_anchor)) return;
            for (u32 i = 0; i < s_moveCacheCount; i++)
                if (s_moveCache[i].species == species) return;
            u32 at[4];
            const u32 n = RecordsOf(species, at, 4);
            for (u32 r = 0; r < n && s_moveCacheCount < sizeof(s_moveCache) / sizeof(s_moveCache[0]); r++)
            {
                u32 a = 0, b = 0;
                Process::Read32(at[r] + MovesAt, a);
                Process::Read32(at[r] + MovesAt + 4, b);
                // Filled first, counted after: the game thread's MovesCached / move mapping read the
                // count without a lock, and must never see an entry whose moves aren't written yet.
                MoveCache &c = s_moveCache[s_moveCacheCount];
                c.species = species;
                c.moves[0] = (u16)a; c.moves[1] = (u16)(a >> 16); c.moves[2] = (u16)b; c.moves[3] = (u16)(b >> 16);
                __sync_synchronize();
                s_moveCacheCount = s_moveCacheCount + 1;
            }
        }

        // The `to` species' move for this slot when `waza` is the `from` species' move there (in any
        // of its records); 0 when it isn't.
        u16 MappedMove(u16 from, u16 to, u32 slot, u16 waza)
        {
            bool fromHas = false;
            const u16 *toMoves = nullptr;
            for (u32 i = 0; i < s_moveCacheCount; i++)
            {
                if (s_moveCache[i].species == from && s_moveCache[i].moves[slot] == waza) fromHas = true;
                if (s_moveCache[i].species == to && toMoves == nullptr) toMoves = s_moveCache[i].moves;
            }
            return fromHas && toMoves != nullptr ? toMoves[slot] : 0;
        }

        // Ultra Wormhole dens: the Ultra Sun legendary and its Ultra Moon partner (owner's list).
        struct Pair { u16 sun, moon; };
        const Pair LegendPairs[] = {
            { 250, 249 },   // Ho-Oh -> Lugia
            { 243, 244 },   // Raikou -> Entei
            { 381, 380 },   // Latios -> Latias
            { 383, 382 },   // Groudon -> Kyogre
            { 483, 484 },   // Dialga -> Palkia
            { 485, 486 },   // Heatran -> Regigigas
            { 641, 642 },   // Tornadus -> Thundurus
            { 643, 644 },   // Reshiram -> Zekrom
            { 716, 717 },   // Xerneas -> Yveltal
        };
        // Ultra Beast worlds: half the time the Ultra Moon one, now and then Stakataka.
        const Pair BeastPairs[] = {
            { 794, 795 },   // Buzzwole -> Pheromosa (Ultra Jungle)
            { 798, 797 },   // Kartana -> Celesteela (Ultra Forest)
        };
        const u16 Stakataka = 805;
        const u32 StakatakaPercent = 5, SwapPercent = 50;
        // The owner's setting (12 Dec, for shiny hunts by soft reset): 0 mixed (half and half),
        // 1 Ultra Sun only (as in the game), 2 Ultra Moon only (unless that one is caught).
        volatile u32 s_uspaceMode = 0;

        // The save (GameData's) with its signatures checked; 0 when it can't be read now. The
        // Pokédex is at +0x23DC (caught bits at +0x8C), the event work at +0x15DC (1000 u16
        // values, then the flag bits at +0x7D0; the same layout as the save file's block).
        u32 SaveNow(void)
        {
            const auto read32 = [](u32 at) { u32 v = 0; Process::Read32(at, v); return v; };
            const u32 manager = read32(GameManagerPtr);
            const u32 game = manager ? read32(manager + 0x24) : 0;
            const u32 save = game ? read32(game + 4) : 0;
            if (!save || read32(save) != 0x64F4A0 || read32(save + 0x23DC) != 0x64F550 || read32(save + 0x23E0) != 0x2F120F17)
                return 0;
            return save;
        }
        const u32 SaveDex = 0x23DC + 0x8C, SaveWork = 0x15DC, WorkFlags = 0x7D0, FlagCount = 4960;

        int CaughtOf(u16 species)
        {
            const u32 save = SaveNow();
            u8 byte = 0;
            if (!save || species < 1 || species > 807 || !Process::Read8(save + SaveDex + CaughtByte(species), byte))
                return -1;
            return CaughtBit(species, byte) ? 1 : 0;
        }

        u16 WorkOf(u32 save, u32 n)
        {
            u16 v = 0;
            return Process::Read16(save + SaveWork + n * 2, v) ? v : 0;
        }

        bool FlagOf(u32 save, u32 n)
        {
            u8 b = 0;
            return n < FlagCount && Process::Read8(save + SaveWork + WorkFlags + n / 8, b) && (b & (1u << (n & 7))) != 0;
        }

        void ClearFlag(u32 save, u32 n)
        {
            u8 b = 0;
            if (n < FlagCount && Process::Read8(save + SaveWork + WorkFlags + n / 8, b))
                Process::Write8(save + SaveWork + WorkFlags + n / 8, (u8)(b & ~(1u << (n & 7))));
        }

        // A den battle with a paired legendary. The den keeps its Pokémon in event work 2 and the
        // two flags a capture sets in works 3 and 4 (4423 and 4529 for Mewtwo); the game sets them
        // for the work-2 species whatever was caught. So after a capture the flags are cleared
        // again unless both of the pair are caught now: the other one keeps coming (always the one
        // still missing, see DenSwap), and once both are caught the den is done as in the game.
        struct DenBattle { u16 sun, moon, battled, zone; u16 flags[2]; bool wasCaught, captured; u32 away; };
        DenBattle s_den = {};
        volatile u32 s_denFlagsCleared = 0;

        bool MovesCached(u16 species)
        {
            for (u32 i = 0; i < s_moveCacheCount; i++)
                if (s_moveCache[i].species == species) return true;
            return false;
        }

        // Whether this den legendary becomes its partner: never a partner already caught; always
        // when only the Ultra Sun one is caught; otherwise half the time.
        // (The test command's pair counts as one more, always swapped while its partner is free.)
        u16 DenSwap(u16 species, u32 save)
        {
            const Pair test = { s_testFrom, s_testTo };
            for (u32 i = 0; i <= sizeof(LegendPairs) / sizeof(LegendPairs[0]); i++)
            {
                const bool isTest = i == sizeof(LegendPairs) / sizeof(LegendPairs[0]);
                const Pair &p = isTest ? test : LegendPairs[i];
                if (p.sun == 0 || p.sun != species) continue;
                const int sun = CaughtOf(p.sun), moon = CaughtOf(p.moon);
                if (s_uspaceMode == 1 && !isTest) return 0;
                const bool swap = moon == 0 && MovesCached(p.sun) && MovesCached(p.moon) && (isTest || s_uspaceMode == 2 || sun == 1 || Chance(SwapPercent));
                s_den.sun = p.sun;
                s_den.moon = p.moon;
                s_den.battled = swap ? p.moon : p.sun;
                s_den.zone = (u16)ZoneNow();
                s_den.flags[0] = WorkOf(save, 3);
                s_den.flags[1] = WorkOf(save, 4);
                s_den.wasCaught = CaughtOf(s_den.battled) == 1;
                s_den.captured = false;
                s_den.away = 0;
                return swap ? p.moon : 0;
            }
            return 0;
        }

        // From the field loop: undo the den's capture flags after a partner capture (see above).
        void DenFrame(void)
        {
            if (s_den.battled == 0) return;
            const u32 save = SaveNow();
            if (!save) return;
            if (!s_den.captured && !s_den.wasCaught && CaughtOf(s_den.battled) == 1)
                s_den.captured = true;
            if (s_den.captured && !(CaughtOf(s_den.sun) == 1 && CaughtOf(s_den.moon) == 1))
                for (u16 f : s_den.flags)
                    if (f != 0 && FlagOf(save, f))
                    {
                        ClearFlag(save, f);
                        s_denFlagsCleared = s_denFlagsCleared + 1;
                    }
            // The den's script sets the flags after the battle; watch until well out of the den.
            if ((u16)ZoneNow() != s_den.zone && ++s_den.away > 600)
                s_den = {};
        }

        // What an Ultra Sun Ultra Beast becomes (0: stays), by the setting.
        u16 BeastRoll(const Pair &p)
        {
            if (s_uspaceMode == 1 || !MovesCached(p.sun)) return 0;
            if (MovesCached(Stakataka) && Chance(StakatakaPercent)) return Stakataka;
            return MovesCached(p.moon) && (s_uspaceMode == 2 || Chance(SwapPercent)) ? p.moon : 0;
        }

        u16 BeastSwap(u16 species)
        {
            for (const Pair &p : BeastPairs)
                if (p.sun == species)
                    return BeastRoll(p);
            return 0;
        }

        // The Ultra Beast standing in its world showed
        // Ultra Sun's beast when the battle was Ultra Moon's. The swap above is rolled when the
        // battle's Pokémon is made (CoreSpecHook), long after the world's script has made the
        // beast's model from the Ultra Sun species. With "uspace model on" (off by default):
        //  1. The visit's roll is made once, by BeastRoll with the same odds and setting, the first
        //     time the beast is asked about in that world (its model, or its battle), and every
        //     battle of the visit uses it (fleeing and coming back meets the same beast).
        //  2. Cosmetic only: when the script's trial model (FieldScriptSystem's ScriptTrialModel,
        //     Follower.cpp: the BtlPokeMdl* natives load Pokémon through it) creates a model of the
        //     Ultra Sun beast in a beast world, the model is made as the visit's beast instead. The
        //     battle's species still comes only from step 1 in CoreSpecHook, as without this switch.
        //     [inferred] That the world's beast is a trial model is not verified: if "uspace" shows
        //     "models seen 0" there, the beast is placed another way, and the natives logged below
        //     (calls carrying the beast's species) say which one.
        const u16 BeastWorldFirst = 326, BeastWorldLast = 332;   // Ultra Jungle .. Ultra Ruin (see UltraSpaceFirst)
        bool BeastWorld(u32 zone) { return zone >= BeastWorldFirst && zone <= BeastWorldLast; }
        volatile bool s_beastModel = false;
        // The visit's plan (game thread; the plugin thread only clears it on a zone change).
        volatile u16 s_planZone = 0xFFFF, s_planFrom = 0, s_planTo = 0;
        volatile u32 s_planRolls = 0, s_planUses = 0;

        // What Ultra Sun beast `species` becomes in this visit (0: stays); outside the beast
        // worlds a fresh roll, as BeastSwap.
        u16 PlannedBeast(u16 species)
        {
            const Pair *pair = nullptr;
            for (const Pair &p : BeastPairs)
                if (p.sun == species)
                    pair = &p;
            if (pair == nullptr)
                return 0;
            const u16 zone = (u16)ZoneNow();
            if (!BeastWorld(zone))
                return BeastRoll(*pair);
            if (s_planZone != zone || s_planFrom != species)
            {
                s_planTo = BeastRoll(*pair);
                s_planFrom = species;
                s_planZone = zone;
                s_planRolls = s_planRolls + 1;
            }
            s_planUses = s_planUses + 1;
            return s_planTo;
        }

        // The trial model's CreateModel goes through code.bin's import thunk 0x10F54C (literal
        // 0x10F550 -> FieldRo), with r2 the PokeModel simple param: +0 species u16, +2 form
        // (Follower.cpp, CreateShim). Follower.cpp points the literal at its own shim while it
        // loads the following Pokémon; it keeps whatever it found there and puts it back after.
        const u32 ModelThunkLiteral = 0x10F550;
        volatile u32 s_modelOrig = 0;
        volatile u32 s_modelSeen = 0, s_modelSwaps = 0;
        volatile u16 s_modelLastFrom = 0, s_modelLastTo = 0, s_modelLastZone = 0;

        u32 BeastModelShim(u32 a0, u32 a1, u32 param, u32 option)
        {
            // FollowerLoadingModel: the call is the following Pokémon's own load, never touched.
            if (s_beastModel && param != 0 && !FollowerLoadingModel())
            {
                const u16 zone = (u16)ZoneNow();
                if (BeastWorld(zone))
                {
                    const u16 species = *(volatile u16 *)param;
                    s_modelSeen = s_modelSeen + 1;
                    s_modelLastFrom = species;
                    s_modelLastZone = zone;
                    const u16 to = PlannedBeast(species);
                    if (to != 0)
                    {
                        *(volatile u16 *)param = to;
                        *(volatile u8 *)(param + 2) = 0;    // form 0 (all three have one form)
                        s_modelSwaps = s_modelSwaps + 1;
                        s_modelLastTo = to;
                    }
                }
            }
            return ((u32 (*)(u32, u32, u32, u32))s_modelOrig)(a0, a1, param, option);
        }

        // Each frame while the switch is on: the literal points at FieldRo's CreateModel again after
        // every FieldRo load, so the shim goes back in whenever it does (never over Follower's).
        // Game thread only (UltraSpaceModelTick, from FollowerGameTick): Follower's InstallShim
        // patches the same literal on that thread, so the two never interleave. From the plugin
        // thread, a Follower install landing between the read and the Patch below was overwritten,
        // and that follower load ran without its CreateShim.
        void BeastModelInstall(void)
        {
            u32 cur = 0;
            if (!Process::Read32(ModelThunkLiteral, cur) || cur == 0 || cur == (u32)&BeastModelShim)
                return;
            const u32 module = CroModuleOf(cur);
            if (module == 0 || CroModuleName(module) != "FieldRo")
                return;             // Follower's shim is in (it hands on to what it found), or not linked yet
            s_modelOrig = cur;
            Process::Patch(ModelThunkLiteral, (u32)&BeastModelShim);
        }

        // Research, game thread (CutsceneSkip's native hook): in a beast world, the last script
        // natives called with an Ultra Sun beast's species among their first three arguments.
        struct BeastNative { u32 fn; u16 zone, species; u8 arg; };
        BeastNative s_beastNatives[4] = {};
        volatile u32 s_beastNativeCount = 0;

        u32 CoreSpecHook(u32 self, u32 heap, u32 spec)
        {
            u32 sp;
            __asm__ volatile("mov %0, sp" : "=r"(sp));
            u32 chain[8] = {};
            [[maybe_unused]] const u32 chainCount = CallChain(sp, chain, 8);
            u8 copy[SpecSize];
            std::memcpy(copy, (const void *)spec, SpecSize);
            u16 species;
            std::memcpy(&species, copy + SpecSpecies, 2);
            u16 to = 0;
            const u32 save = SaveNow();
            // The den's own Pokémon (event work 2) in its zone (work 0).
            if (save && species == WorkOf(save, 2) && WorkOf(save, 0) == (u16)ZoneNow())
                to = DenSwap(species, save);
            else if (s_testFrom != 0 && species == s_testFrom)
                to = s_testTo;
            else if (save)
                to = s_beastModel ? PlannedBeast(species) : BeastSwap(species);
            SpecSeen &seen = s_specs[s_specCount % 8];
            seen.zone = (u16)ZoneNow();
            seen.species = species;
            seen.made = to != 0 ? to : species;
            seen.form = copy[SpecSpecies + 2];
            seen.level = copy[SpecSpecies + 3];
            seen.rolls = copy[0x23];
            seen.native = CutsceneLastNative(seen.args);   // research: which script call made it
            seen.script = CutsceneSkipScriptRunning();
            std::memcpy(seen.calls, chain, sizeof(chain));
            std::memcpy(&seen.rare, copy + 8, 4);
            std::memcpy(&seen.rareHi, copy + 12, 4);
            s_specCount = s_specCount + 1;
            if (to != 0)
            {
                std::memcpy(copy + SpecSpecies, &to, 2);
                s_specSwaps = s_specSwaps + 1;
                s_swapFrom = species;
                s_swapTo = to;
                s_swapSelf = self;
                return HookContext::GetCurrent().OriginalFunction<u32>(self, heap, (u32)copy);
            }
            if (self == s_swapSelf)
                s_swapSelf = 0;              // that object is something else now
            return HookContext::GetCurrent().OriginalFunction<u32>(self, heap, spec);
        }

        // A move from the original's static record, in the same slot, becomes the new one's.
        u32 SetWazaHook(u32 self, u32 slot, u32 waza)
        {
            if (self != 0 && self == s_swapSelf && slot < 4)
            {
                s_wazaCalls = s_wazaCalls + 1;
                const u16 now = MappedMove(s_swapFrom, s_swapTo, slot, (u16)waza);
                if (now != 0)
                {
                    waza = now;
                    s_movesFixed = s_movesFixed + 1;
                }
            }
            return HookContext::GetCurrent().OriginalFunction<u32>(self, slot, waza);
        }
    }

    bool StartEncounters(std::string &report)
    {
        report = "encounters:";
        const u32 expect[][2] = { { MakeFromSlot, 0xE92D5FF0 }, { IntruderLottery, 0xE92D4FFF } };
        for (const auto &e : expect)
        {
            u32 w = 0;
            if (!Process::Read32(e[0], w) || w != e[1])
            {
                report += Utils::Format(" code at %08lX is %08lX, not Ultra Sun v1.2's; off", (unsigned long)e[0], (unsigned long)w);
                return false;
            }
        }
        bool ok = Install(s_make, MakeFromSlot, (u32)MakeHook, "slot", report);
        {
            u32 w = 0;
            if (Process::Read32(CoreFromSpec, w) && w == 0xE92D4070)
                ok = Install(s_specHook, CoreFromSpec, (u32)CoreSpecHook, "spec", report) && ok;
            else
                report += Utils::Format(" spec code %08lX unexpected;", (unsigned long)w);
            if (Process::Read32(SetWazaAt, w) && w == 0xE92D41F0)
                ok = Install(s_wazaHook, SetWazaAt, (u32)SetWazaHook, "moves", report) && ok;
            else
                report += Utils::Format(" moves code %08lX unexpected;", (unsigned long)w);
        }
        ok &= Install(s_intruder, IntruderLottery, (u32)IntruderHook, "sos", report);
        // The version native: the entry is only 2-aligned, so it is read and written in halves.
        u16 h[4] = {};
        for (int i = 0; i < 4; i++)
            Process::Read16(VersionEntry + i * 2, h[i]);
        const u32 name = h[0] | (h[1] << 16), func = h[2] | (h[3] << 16);
        if (name == VersionName && func == VersionFunc)
        {
            u32 mine = (u32)RomVersionNative;
            ok &= Process::Patch(VersionEntry + 4, &mine, 4);
            report += " version native in;";
        }
        else if (func == (u32)RomVersionNative)
            report += " version native already in;";
        else
        {
            report += Utils::Format(" version native entry %08lX %08lX unexpected;", (unsigned long)name, (unsigned long)func);
            ok = false;
        }
        s_ready = ok;
        report += ok ? Utils::Format(" %u rules (Ultra Moon exclusives 50/50, rare SOS answers 1%%, new spawns), hooks in", (unsigned)(sizeof(Rules) / sizeof(Rules[0]))) : " hooks PARTLY in";
        return ok;
    }

    // New wild species that are not wild in Alola have an SOS call rate of 0 in the species table
    // (byte 0x1B of each 0x54-byte entry), so they would never call for help and the rare
    // Conkeldurr / Gourgeist answers could not happen. Give them their Alolan neighbours' rates.
    namespace
    {
        const u32 PersonalTablePtr = 0x692754, PersonalSize = 0x54, CallRate = 0x1B;
        struct CallRateFix { u16 entry; u8 rate; };
        const CallRateFix CallRateFixes[] = {
            {532, 9}, {533, 6},                         // Timburr as Machop, Gurdurr as Machoke
            {710, 9}, {876, 9}, {877, 9}, {878, 9},     // Pumpkaboo, all four sizes, as Gastly
        };
        u32 s_callRateTable = 0;

        u8 ReadCallRate(u32 table, u16 entry)
        {
            u32 word = 0;
            const u32 at = table + entry * PersonalSize + CallRate;
            return Process::Read32(at & ~3u, word) ? (u8)(word >> ((at & 3) * 8)) : 0xFF;
        }
    }

    static std::string FixCallRates(void)
    {
        u32 table = 0;
        if (!Process::Read32(PersonalTablePtr, table) || table < 0x30000000 || table >= 0x40000000)
            return "";
        // Signature: Abra 9, Machop 9, Machoke 6, Timburr 0 or already ours.
        if (ReadCallRate(table, 63) != 9 || ReadCallRate(table, 66) != 9 || ReadCallRate(table, 67) != 6)
            return "";
        if (ReadCallRate(table, 532) == 9 && table == s_callRateTable)
            return "";
        u32 fixed = 0;
        for (const CallRateFix &f : CallRateFixes)
        {
            const u8 now = ReadCallRate(table, f.entry);
            if (now == 0 && Process::Write8(table + f.entry * PersonalSize + CallRate, f.rate))
                fixed++;
        }
        s_callRateTable = table;
        return fixed ? Utils::Format("encounters: SOS call rates set for %lu new species entries (table %08lX)", (unsigned long)fixed, (unsigned long)table) : "";
    }


    // Each frame from EncountersFrame (the field is loaded): keep track of the table and apply.
    static std::string UltraSpaceFrame(void)
    {
        std::string report;
        DenFrame();
        if (!AnchorValid(s_anchor))
        {
            if (s_anchor != 0)
            {
                s_anchor = 0;
                s_scanMisses = 0;
            }
            if (s_scanWait > 0) { s_scanWait--; return ""; }
            s_anchor = FindAnchor();
            if (s_anchor == 0)
            {
                // Right after a load it appears within frames; after that, look twice a second.
                if (++s_scanMisses > 120) s_scanWait = 30;
                return "";
            }
            s_tableLoads++;
            CacheMoves(s_testFrom);
            CacheMoves(s_testTo);
            for (const Pair &p : LegendPairs) { CacheMoves(p.sun); CacheMoves(p.moon); }
            for (const Pair &p : BeastPairs) { CacheMoves(p.sun); CacheMoves(p.moon); }
            CacheMoves(Stakataka);
            report = Utils::Format("ultra space: static encounter table found (Articuno's record at %08lX, load %lu, %lu scans)",
                                   (unsigned long)s_anchor, (unsigned long)s_tableLoads, (unsigned long)s_scans);
        }
        return report;
    }

    std::string EncountersFrame(void)
    {
        const std::string callRates = FixCallRates();
        if (!callRates.empty())
            return callRates;
        // A new visit starts whenever the zone changes. The answer for a visit is fixed by its first
        // version question (RomVersionNative); here the plugin only ends visits and reports.
        u32 gm = 0, location = 0, work = 0, zone = 0;
        if (!Process::Read32(GameManagerPtr, gm) || gm == 0 || !Process::Read32(gm + GmLocation, location) || location == 0 ||
            !Process::Read32(location + LocWork, work) || work == 0 || !Process::Read32(work + WorkZone, zone))
            return "";
        std::string report = UltraSpaceFrame();
        // A beast world's plan lasts for the visit: forgotten once the player is in another zone.
        if (s_planZone != 0xFFFF && s_planZone != (u16)zone)
            s_planZone = 0xFFFF;
        if ((u16)zone != s_zoneSeen)
        {
            if (KonikoniBuilding(s_zoneSeen) && s_konikoniAsked)
            {
                s_konikoniMoonNext = !s_konikoniMoonNext;
                s_fossilVisits++;
                if (!report.empty()) report += '\n';
                report += Utils::Format("encounters: left Konikoni zone %u after it asked; next visit there is %s", (unsigned)s_zoneSeen, s_konikoniMoonNext ? "Ultra Moon" : "Ultra Sun");
            }
            s_konikoniAsked = false;
            s_zoneSeen = (u16)zone;
            // A decision made for this zone since the last poll belongs to this visit; any older
            // one is from an earlier visit.
            if (!(s_freshDecision && s_decidedZone == (u16)zone))
                s_decidedZone = 0xFFFF;
        }
        if (s_freshDecision)
        {
            s_freshDecision = false;
            if (!report.empty())
                report += '\n';
            report += Utils::Format("encounters: zone %u asked the version; this visit is %s", (unsigned)s_decidedZone, s_visitMoon ? "Ultra Moon" : "Ultra Sun");
        }
        return report;
    }

    void EncountersForce(bool always) { s_force = always; }
    void WildExtrasSetEnabled(bool on) { s_extras = on; }
    void WildExtrasForce(unsigned mode) { s_extraForce = mode <= 3 ? mode : 0; }
    std::string WildExtrasStatus(void)
    {
        const u16 zone = s_extraLastZone != 0xFFFF ? s_extraLastZone : (u16)ZoneNow();
        const u16 key = ZoneAreaKey((u16)ZoneNow());
        return Utils::Format("wild extras: %s%s, zone %u (area %u) land #%u water #%u scan #%u/#%u; made %lu zone, %lu water, %lu starters, %lu scan; last #%u Lv %u in zone %u",
                             s_extras ? "on" : "off", s_extraForce == 1 ? " (test: zone pick always)" : s_extraForce == 2 ? " (test: starter always)"
                             : s_extraForce == 3 ? " (test: Island Scan always)" : "",
                             (unsigned)ZoneNow(), (unsigned)key, (unsigned)WildExtras::ZoneLand(key), (unsigned)WildExtras::ZoneWater(key),
                             (unsigned)WildExtras::ScanSpecies(key, false), (unsigned)WildExtras::ScanSpecies(key, true),
                             (unsigned long)s_extraZone, (unsigned long)s_extraWater, (unsigned long)s_extraStarter, (unsigned long)s_extraScan,
                             (unsigned)s_extraLast, (unsigned)s_extraLastLevel, (unsigned)zone);
    }
    void EncountersMoon(bool on) { s_moon = on; }
    void EncountersTest(u16 species, u16 form) { s_testMon = species == 0 ? 0 : Mon(species, form); }

    std::string EncountersStatus(void)
    {
        std::string out = Utils::Format("encounters: %s%s%s, set %08lX, wild %lu, sos %lu, Ultra Moon swaps %lu, rare answers %lu, new spawns %lu, last %u/%u -> %s %u/%u",
                             s_ready ? "on" : "off", s_force ? " (forced)" : "", s_testMon ? " (test mon)" : "", (unsigned long)s_set, (unsigned long)s_wild, (unsigned long)s_sos,
                             (unsigned long)s_swapped, (unsigned long)s_rare, (unsigned long)s_spawned, s_lastFrom & 0x7FF, s_lastFrom >> 11,
                             Name(s_lastTo), s_lastTo & 0x7FF, s_lastTo >> 11) +
               Utils::Format("; Ultra Space visits %lu (Ultra Moon %lu), fossil visits %lu; version asked %lu (Ultra Moon %lu%s), zones %u %u %u %u %u %u", (unsigned long)s_spaceVisits, (unsigned long)s_spaceMoon, (unsigned long)s_fossilVisits,
                             (unsigned long)s_versionCalls, (unsigned long)s_versionMoon, s_moon ? ", test: Ultra Moon everywhere" : "", s_versionZones[0], s_versionZones[1],
                             s_versionZones[2], s_versionZones[3], s_versionZones[4], s_versionZones[5]);
        return out;
    }
    void UltraSpaceTest(u16 from, u16 to)
    {
        s_testFrom = from;
        s_testTo = to;
        CacheMoves(from);
        CacheMoves(to);
    }

    void UltraSpaceSetMode(unsigned mode) { s_uspaceMode = mode <= 2 ? mode : 0; }

    void UltraSpaceBeastModel(bool on)
    {
        s_beastModel = on;   // the shim goes in on the next game frame (UltraSpaceModelTick)
        // Off: the shim stays where it is and only passes calls on (taking it out while
        // Follower's shim holds what it found would leave Follower handing on to nothing).
    }

    void UltraSpaceModelTick(void)
    {
        if (s_beastModel)
            BeastModelInstall();
    }

    void UltraSpaceNativeSeen(u32 fn, const s32 *params)
    {
        if (!s_beastModel || params == nullptr)
            return;
        const s32 n = params[0] / 4;
        for (s32 k = 0; k < n && k < 3; k++)
        {
            const s32 v = params[k + 1];
            if (v != BeastPairs[0].sun && v != BeastPairs[1].sun)
                continue;
            const u16 zone = (u16)ZoneNow();
            if (!BeastWorld(zone))
                return;
            const u32 i = s_beastNativeCount;
            s_beastNatives[i % 4] = BeastNative{ fn, zone, (u16)v, (u8)k };
            s_beastNativeCount = i + 1;
            return;
        }
    }

    unsigned long GameSaveBase(void) { return SaveNow(); }
    unsigned short GameWork(unsigned n) { const u32 save = SaveNow(); return save && n < 1000 ? WorkOf(save, n) : 0; }
    bool GameFlag(unsigned n) { const u32 save = SaveNow(); return save && FlagOf(save, n); }
    void SetGameWork(unsigned n, unsigned short value)
    {
        const u32 save = SaveNow();
        if (save && n < 1000)
            Process::Write16(save + SaveWork + n * 2, value);
    }
    unsigned GameZone(void) { return ZoneNow(); }
    int GameCaught(unsigned short species) { return CaughtOf(species); }

    std::string UltraSpaceStatus(void)
    {
        std::string out = Utils::Format("ultra space: mode %s; table %s%08lX, loads %lu, scans %lu, SetWaza calls %lu, moves mapped %lu, cached %lu, test #%u -> #%u",
                                        s_uspaceMode == 1 ? "Ultra Sun only" : s_uspaceMode == 2 ? "Ultra Moon only" : "mixed",
                                        AnchorValid(s_anchor) ? "at " : "lost, last ", (unsigned long)s_anchor, (unsigned long)s_tableLoads,
                                        (unsigned long)s_scans, (unsigned long)s_wazaCalls, (unsigned long)s_movesFixed, (unsigned long)s_moveCacheCount, (unsigned)s_testFrom, (unsigned)s_testTo);
        out += Utils::Format("; specs %lu (swapped %lu), last:", (unsigned long)s_specCount, (unsigned long)s_specSwaps);
        for (u32 i = 0; i < 8 && i < s_specCount; i++)
        {
            const SpecSeen &e = s_specs[(s_specCount - 1 - i) % 8];
            const char *nm = CutsceneNativeName(e.native);
            out += Utils::Format(" [z%u #%u->#%u f%u L%u rolls %u shiny-mode %08lX:%08lX script %d last %08lX %s(%ld,%ld,%ld)]", (unsigned)e.zone, (unsigned)e.species, (unsigned)e.made,
                                 (unsigned)e.form, (unsigned)e.level, (unsigned)e.rolls, (unsigned long)e.rareHi, (unsigned long)e.rare, e.script ? 1 : 0, (unsigned long)e.native,
                                 nm ? nm : "?", (long)e.args[0], (long)e.args[1], (long)e.args[2]);
            out += " calls";
            for (u32 c : e.calls) out += Utils::Format(" %lX", (unsigned long)c);
        }
        out += Utils::Format("; beast model %s: plan zone %u #%u -> #%u (rolls %lu, uses %lu), models seen %lu swapped %lu (last #%u -> #%u in zone %u), literal %08lX",
                             s_beastModel ? "on" : "off", (unsigned)s_planZone, (unsigned)s_planFrom, (unsigned)s_planTo,
                             (unsigned long)s_planRolls, (unsigned long)s_planUses, (unsigned long)s_modelSeen, (unsigned long)s_modelSwaps,
                             (unsigned)s_modelLastFrom, (unsigned)s_modelLastTo, (unsigned)s_modelLastZone,
                             (unsigned long)[] { u32 v = 0; Process::Read32(ModelThunkLiteral, v); return v; }());
        out += Utils::Format(", natives with the beast %lu:", (unsigned long)s_beastNativeCount);
        for (u32 i = 0; i < 4 && i < s_beastNativeCount; i++)
        {
            const BeastNative &n = s_beastNatives[(s_beastNativeCount - 1 - i) % 4];
            const char *nm = CutsceneNativeName(n.fn);
            out += Utils::Format(" [%08lX %s arg %u #%u zone %u]", (unsigned long)n.fn, nm ? nm : "?", (unsigned)n.arg,
                                 (unsigned)n.species, (unsigned)n.zone);
        }
        out += Utils::Format("; den: #%u/#%u battled #%u zone %u flags %u,%u was-caught %d captured %d, flag clears %lu",
                             (unsigned)s_den.sun, (unsigned)s_den.moon, (unsigned)s_den.battled, (unsigned)s_den.zone, (unsigned)s_den.flags[0],
                             (unsigned)s_den.flags[1], s_den.wasCaught ? 1 : 0, s_den.captured ? 1 : 0, (unsigned long)s_denFlagsCleared);
        return out;
    }

    std::string UltraSpaceList(u16 species)
    {
        if (!AnchorValid(s_anchor)) return "ultra space: table not found";
        u32 at[24];
        const u32 n = RecordsOf(species, at, 24);
        std::string out = Utils::Format("ultra space: #%u has %lu record(s)", (unsigned)species, (unsigned long)n);
        for (u32 i = 0; i < n; i++)
        {
            u8 r[RecordSize];
            if (!ReadRecord(at[i], r)) continue;
            out += Utils::Format("\n  %08lX (#%ld):", (unsigned long)at[i], (long)(((int)at[i] - (int)s_anchor) / (int)RecordSize));
            for (u32 k = 8; k < RecordSize; k += 4)
                out += Utils::Format(" %02X%02X%02X%02X", r[k], r[k + 1], r[k + 2], r[k + 3]);
        }
        return out;
    }
}
