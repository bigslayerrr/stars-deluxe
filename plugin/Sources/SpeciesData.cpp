#include "SpeciesData.hpp"

#include <algorithm>
#include <string>

#include <CTRPluginFramework.hpp>

#include "Lang.hpp"
#include "Party.hpp"
#include "UI/Theme.hpp"

// What the game's own tables say about a Pokemon's species and nature (SpeciesData.hpp).

namespace OneScreen
{
    using namespace CTRPluginFramework;
    namespace T = UI::Theme;

    // The game's personal table: 0x54 bytes per entry, types at
    // +6 / +7, an alternate form's entry at +0x1C (u16, first form) with +0x20 forms.
    // The six growth rates' EXP at level n (Gen 3+ formulas, integer as the games floor them).
    static s64 ExpAt(u8 growth, s64 n)
    {
        const s64 n3 = n * n * n;
        switch (growth)
        {
        case 1:   // Erratic
            if (n < 50) return n3 * (100 - n) / 50;
            if (n < 68) return n3 * (150 - n) / 100;
            if (n < 98) return n3 * ((1911 - 10 * n) / 3) / 500;
            return n3 * (160 - n) / 100;
        case 2:   // Fluctuating
            if (n < 15) return n3 * ((n + 1) / 3 + 24) / 50;
            if (n < 36) return n3 * (n + 14) / 50;
            return n3 * (n / 2 + 32) / 50;
        case 3: return 6 * n3 / 5 - 15 * n * n + 100 * n - 140;   // Medium Slow
        case 4: return 4 * n3 / 5;                                 // Fast
        case 5: return 5 * n3 / 4;                                 // Slow
        default: return n3;                                        // Medium Fast
        }
    }

    int LevelForExp(u8 growth, u32 exp)
    {
        if (growth > 5) return 0;
        int level = 1;
        while (level < 100 && ExpAt(growth, level + 1) <= (s64)exp) level++;
        return level;
    }

    void ExpProgress(u8 growth, int level, u32 exp, u32 &toNext, float &frac)
    {
        toNext = 0;
        frac = level >= 100 ? 1.f : 0.f;
        if (growth > 5 || level < 1 || level >= 100) return;
        // Level 1 starts at 0 points (Medium Slow's formula is negative there).
        const s64 from = level == 1 ? 0 : ExpAt(growth, level), to = ExpAt(growth, level + 1);
        const s64 at = std::max<s64>(from, std::min<s64>((s64)exp, to));
        toNext = (u32)(to - at);
        frac = to > from ? (float)(at - from) / (float)(to - from) : 0.f;
    }

    // The entry of a species' form in the personal table, 0 if the table can't be read.
    static u32 PersonalEntry(u16 species, u8 form)
    {
        static const u32 PersonalTablePtr = 0x692754, PersonalSize = 0x54;
        u32 table = 0;
        u8 check = 0xFF;
        if (species == 0 || species > 807 || !Process::Read32(PersonalTablePtr, table) || table < 0x30000000 || table >= 0x40000000
            || !Process::Read8(table + 1 * PersonalSize + 6, check) || check != 11)
            return 0;
        u32 entry = species;
        if (form != 0)
        {
            u16 first = 0;
            u8 forms = 0;
            Process::Read16(table + species * PersonalSize + 0x1C, first);
            Process::Read8(table + species * PersonalSize + 0x20, forms);
            if (first != 0 && form < forms) entry = first + form - 1;
        }
        return table + entry * PersonalSize;
    }

    u8 SpeciesGrowth(u16 species, u8 form)
    {
        const u32 entry = PersonalEntry(species, form);
        u8 growth = 0xFF;
        if (entry == 0 || !Process::Read8(entry + 0x15, growth) || growth > 5) return 0xFF;
        return growth;
    }

    bool SpeciesBase(u16 species, u8 form, u8 base[6])
    {
        // Stored HP, Atk, Def, Spe, SpA, SpD.
        static const u8 at[6] = { 0, 1, 2, 4, 5, 3 };
        const u32 entry = PersonalEntry(species, form);
        for (int i = 0; i < 6; i++)
            if (entry == 0 || !Process::Read8(entry + at[i], base[i])) return false;
        return true;
    }

    int SpeciesLevel(u16 species, u8 form, u32 exp)
    {
        return LevelForExp(SpeciesGrowth(species, form), exp);     // 0 for growth 0xFF
    }

    bool SpeciesTypes(u16 species, u8 form, u8 types[2])
    {
        static const u32 PersonalTablePtr = 0x692754, PersonalSize = 0x54;
        u32 table = 0;
        if (species == 0 || species > 807 || !Process::Read32(PersonalTablePtr, table) || table < 0x30000000 || table >= 0x40000000)
            return false;
        u32 entry = species;
        if (form != 0)
        {
            u16 first = 0;
            u8 forms = 0;
            Process::Read16(table + species * PersonalSize + 0x1C, first);
            Process::Read8(table + species * PersonalSize + 0x20, forms);
            if (first != 0 && form < forms) entry = first + form - 1;
        }
        u8 a = 0xFF, b = 0xFF, check = 0xFF;
        // Bulbasaur Grass (11) first: the table checks out.
        if (!Process::Read8(table + 1 * PersonalSize + 6, check) || check != 11) return false;
        if (!Process::Read8(table + entry * PersonalSize + 6, a) || !Process::Read8(table + entry * PersonalSize + 7, b)) return false;
        if (a >= T::TypeCount) return false;
        types[0] = a;
        types[1] = b < T::TypeCount && b != a ? b : 0xFF;
        return true;
    }

    // Names the summary's loader has: from the resident message cache when it holds the file
    // (Party.cpp: MsgCacheTable, 8 slots of {+8 dat, +0xC MsgData*}); empty otherwise.
    std::string CachedLine(u32 dat, u32 line)
    {
        static const u32 MsgCacheTable = 0x6A7368;
        for (u32 i = 0; i < 8; i++)
        {
            u16 have = 0;
            u32 msg = 0;
            if (!Process::Read16(MsgCacheTable + i * 0x10 + 8, have) || have != dat) continue;
            if (!Process::Read32(MsgCacheTable + i * 0x10 + 0xC, msg)) return std::string();
            return MsgLine(msg, dat, line);
        }
        return std::string();
    }

    std::string NatureName(u8 nature)
    {
        const std::string cached = CachedLine(SummaryNatureDat, nature);
        if (!cached.empty()) return cached;
        switch (nature)
        {
        case 0: return TR("nature.hardy", "Hardy", "Nature name. Max 12");
        case 1: return TR("nature.lonely", "Lonely", "Nature name. Max 12");
        case 2: return TR("nature.brave", "Brave", "Nature name. Max 12");
        case 3: return TR("nature.adamant", "Adamant", "Nature name. Max 12");
        case 4: return TR("nature.naughty", "Naughty", "Nature name. Max 12");
        case 5: return TR("nature.bold", "Bold", "Nature name. Max 12");
        case 6: return TR("nature.docile", "Docile", "Nature name. Max 12");
        case 7: return TR("nature.relaxed", "Relaxed", "Nature name. Max 12");
        case 8: return TR("nature.impish", "Impish", "Nature name. Max 12");
        case 9: return TR("nature.lax", "Lax", "Nature name. Max 12");
        case 10: return TR("nature.timid", "Timid", "Nature name. Max 12");
        case 11: return TR("nature.hasty", "Hasty", "Nature name. Max 12");
        case 12: return TR("nature.serious", "Serious", "Nature name. Max 12");
        case 13: return TR("nature.jolly", "Jolly", "Nature name. Max 12");
        case 14: return TR("nature.naive", "Naive", "Nature name. Max 12");
        case 15: return TR("nature.modest", "Modest", "Nature name. Max 12");
        case 16: return TR("nature.mild", "Mild", "Nature name. Max 12");
        case 17: return TR("nature.quiet", "Quiet", "Nature name. Max 12");
        case 18: return TR("nature.bashful", "Bashful", "Nature name. Max 12");
        case 19: return TR("nature.rash", "Rash", "Nature name. Max 12");
        case 20: return TR("nature.calm", "Calm", "Nature name. Max 12");
        case 21: return TR("nature.gentle", "Gentle", "Nature name. Max 12");
        case 22: return TR("nature.sassy", "Sassy", "Nature name. Max 12");
        case 23: return TR("nature.careful", "Careful", "Nature name. Max 12");
        case 24: return TR("nature.quirky", "Quirky", "Nature name. Max 12");
        default: return std::string();
        }
    }
}
