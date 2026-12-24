#include "MoveData.hpp"

namespace OneScreen
{
    const char *const MoveDataGarc = "a/0/1/1";
    const char *const LearnsetGarc = "a/0/1/3";
    const char *const PersonalGarc = "a/0/1/7";

    static u16 Get16(const u8 *p) { return (u16)(p[0] | (p[1] << 8)); }
    static u32 Get32(const u8 *p) { return (u32)p[0] | ((u32)p[1] << 8) | ((u32)p[2] << 16) | ((u32)p[3] << 24); }

    bool ParseMovePack(const std::vector<u8> &pack, std::vector<MoveInfo> &moves, std::string &error)
    {
        moves.clear();
        if (pack.size() < 4 || pack[0] != 'W' || pack[1] != 'D')
        {
            error = "move data: not a WD pack";
            return false;
        }
        const u32 count = Get16(&pack[2]);
        if (count == 0 || 4 + (count + 1) * 4 > pack.size())
        {
            error = "move data: bad record count";
            return false;
        }
        moves.resize(count);
        for (u32 i = 0; i < count; i++)
        {
            const u32 start = Get32(&pack[4 + i * 4]), end = Get32(&pack[8 + i * 4]);
            if (start > end || end > pack.size() || end - start < 6)
            {
                moves.clear();
                error = "move data: bad record offsets";
                return false;
            }
            const u8 *r = &pack[start];
            MoveInfo &m = moves[i];
            m.known = true;
            m.type = r[0];
            m.category = r[2];
            m.power = r[3];
            m.accuracy = r[4];
            m.pp = r[5];
        }
        return true;
    }

    bool ReadMoveData(const RomfsRead &read, std::vector<MoveInfo> &moves, std::string &error)
    {
        uint64_t garc = 0, garcSize = 0;
        if (!RomfsFind(read, MoveDataGarc, garc, garcSize, error))
            return false;
        uint64_t offset = 0;
        u32 size = 0;
        if (!GarcEntry(read, garc, 0, offset, size, error))
            return false;
        if (size > 0x20000)
        {
            error = "move data: entry too large";
            return false;
        }
        std::vector<u8> pack(size);
        if (size == 0 || !read(offset, pack.data(), size))
        {
            error = "move data: read failed";
            return false;
        }
        return ParseMovePack(pack, moves, error);
    }

    const char *MoveCategoryName(u8 category)
    {
        switch (category)
        {
        case 0:  return "Status";
        case 1:  return "Physical";
        case 2:  return "Special";
        default: return "?";
        }
    }

    bool ParseLearnset(const std::vector<u8> &entry, std::vector<LevelMove> &moves)
    {
        moves.clear();
        for (size_t at = 0; at + 4 <= entry.size(); at += 4)
        {
            const u16 move = Get16(&entry[at]);
            if (move == 0xFFFF) return true;
            moves.push_back(LevelMove{ move, Get16(&entry[at + 2]) });
        }
        return !moves.empty();      // no end mark: keep what was read
    }

    u32 LearnsetIndex(u16 species, u8 form, const std::vector<u8> &personal)
    {
        if (form == 0 || personal.size() < 0x21) return species;
        const u16 first = Get16(&personal[0x1C]);
        const u8 count = personal[0x20];
        return first != 0 && form < count ? (u32)first + form - 1 : species;
    }

    static bool GarcBytes(const RomfsRead &read, uint64_t garc, u32 index, u32 maxSize, std::vector<u8> &out, std::string &error)
    {
        uint64_t offset = 0;
        u32 size = 0;
        if (!GarcEntry(read, garc, index, offset, size, error)) return false;
        if (size == 0 || size > maxSize)
        {
            error = "learnset: entry size";
            return false;
        }
        out.resize(size);
        if (!read(offset, out.data(), size))
        {
            error = "learnset: read failed";
            return false;
        }
        return true;
    }

    bool ReadLearnset(const RomfsRead &read, u16 species, u8 form, std::vector<LevelMove> &moves, std::string &error)
    {
        moves.clear();
        uint64_t personalGarc = 0, learnGarc = 0, size = 0;
        if (!RomfsFind(read, PersonalGarc, personalGarc, size, error) || !RomfsFind(read, LearnsetGarc, learnGarc, size, error))
            return false;
        std::vector<u8> personal, entry;
        if (form != 0 && !GarcBytes(read, personalGarc, species, 0x100, personal, error))
            personal.clear();       // the species' own entry then
        if (!GarcBytes(read, learnGarc, LearnsetIndex(species, form, personal), 0x400, entry, error))
            return false;
        if (!ParseLearnset(entry, moves))
        {
            error = "learnset: empty";
            return false;
        }
        return true;
    }

    u16 LearnLevel(const std::vector<LevelMove> &moves, u16 move, u16 level)
    {
        u16 best = 0;
        for (const LevelMove &m : moves)
            if (m.move == move && m.level <= level && m.level > best) best = m.level;
        return best;
    }

    int PickLearner(const std::vector<LearnCandidate> &party, u16 move)
    {
        int exact = -1, exactCount = 0, any = -1, anyCount = 0;
        for (const LearnCandidate &c : party)
        {
            bool full = true, knows = false;
            for (int i = 0; i < 4; i++)
            {
                if (c.moves[i] == 0) full = false;
                if (c.moves[i] == move) knows = true;
            }
            if (!full || knows || c.learnLevel == 0) continue;
            any = c.id;
            anyCount++;
            if (c.learnLevel == c.level)
            {
                exact = c.id;
                exactCount++;
            }
        }
        if (exactCount == 1) return exact;
        if (exactCount == 0 && anyCount == 1) return any;
        return anyCount > 1 ? LearnerUnclear : -1;
    }
}
