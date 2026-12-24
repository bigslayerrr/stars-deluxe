#include "UI/IconService.hpp"

#include <CTRPluginFramework.hpp>

#include <cstring>

namespace OneScreen
{
namespace UI
{
namespace Icons
{
    using namespace CTRPluginFramework;

    static PokeIconArchive s_archive;
    static PokeIconCache s_cache(DefaultIcons);
    static u32 s_decoded = 0, s_failedCount = 0;
    static u64 s_ticksTotal = 0, s_ticksWorst = 0;
    static PokeIconTable s_table;
    static Mutex s_lock;
    static Handle s_romfs = 0;
    static bool s_open = false, s_failed = false;

    static bool ReadGame(u32 address, void *dst, u32 size)
    {
        if (size == 0 || !Process::CheckAddress(address, MEMPERM_READ)
            || !Process::CheckAddress(address + size - 1, MEMPERM_READ))
            return false;
        std::memcpy(dst, (const void *)address, size);
        return true;
    }

    static bool Open(std::vector<std::string> &log)
    {
        if (s_open || s_failed)
            return s_open;
        std::string error;
        if (!FindPokeIconTable(ReadGame, s_table, error))
        {
            s_failed = true;
            log.push_back("icons: no icon table (" + error + ")");
            return false;
        }
        static const u32 lowPath[3] = { 0, 0, 0 };
        const FS_Path archive = { PATH_EMPTY, 1, "" };
        const FS_Path file = { PATH_BINARY, sizeof(lowPath), lowPath };
        if (R_FAILED(FSUSER_OpenFileDirectly(&s_romfs, ARCHIVE_ROMFS, archive, file, FS_OPEN_READ, 0)))
        {
            s_romfs = 0;
            s_failed = true;
            log.push_back("icons: can't open the RomFS");
            return false;
        }
        const Handle handle = s_romfs;
        const RomfsRead read = [handle](uint64_t offset, void *dst, u32 size) {
            u32 got = 0;
            return R_SUCCEEDED(FSFILE_Read(handle, &got, offset, dst, size)) && got == size;
        };
        if (!s_archive.Open(read, error))
        {
            FSFILE_Close(s_romfs);
            s_romfs = 0;
            s_failed = true;
            log.push_back("icons: a/0/6/2: " + error);
            return false;
        }
        s_open = true;
        log.push_back(Utils::Format("icons: open, %lu entries", s_archive.Count()));
        return true;
    }

    u16 Index(u16 species, u8 form, u8 gender, bool egg, std::vector<std::string> &log)
    {
        if (species == 0 || !Open(log))
            return 0;
        const u32 index = PokeIconIndex(ReadGame, s_table, species, form, gender, egg);
        return index < s_archive.Count() && index <= 0xFFFF ? (u16)index : 0;
    }

    u16 Index(u16 species, u8 form, u8 gender, bool egg)
    {
        std::vector<std::string> ignored;
        return Index(species, form, gender, egg, ignored);
    }

    bool LoadAndCheck(const u16 *wanted, bool *ready, u32 count, std::vector<std::string> &log)
    {
        const bool any = Load(wanted, count, log);
        s_lock.Lock();
        for (u32 i = 0; i < count; i++)
            ready[i] = wanted[i] != 0 && s_cache.Find(wanted[i]) != nullptr;
        s_lock.Unlock();
        return any;
    }

    bool Load(const u16 *wanted, u32 count, std::vector<std::string> &log)
    {
        if (!s_open || count == 0)
            return false;
        u32 list[MaxIcons];
        if (count > MaxIcons) count = MaxIcons;
        for (u32 i = 0; i < count; i++)
            list[i] = wanted[i] != 0 ? wanted[i] : PokeIconNone;
        static PokeIcon scratch;
        bool any = false;
        const u64 start = svcGetSystemTick();
        for (int n = 0; n < 2; n++)     // two a frame at most
        {
            const u32 index = s_cache.Next(list, count);
            if (index == PokeIconNone)
                break;
            std::string error;
            bool ok = s_archive.Load(index, scratch, error);
            if (ok)
            {
                s_lock.Lock();
                ok = s_cache.Store(scratch);
                s_lock.Unlock();
            }
            if (!ok)
            {
                s_cache.Fail(index);
                s_failedCount++;
                log.push_back(Utils::Format("icons: %lu not loaded (%s)", index, error.c_str()));
            }
            else
            {
                any = true;
                s_decoded++;
            }
        }
        const u64 spent = svcGetSystemTick() - start;
        s_ticksTotal += spent;
        if (spent > s_ticksWorst) s_ticksWorst = spent;
        return any;
    }

    void Lock(void) { s_lock.Lock(); }
    void Unlock(void) { s_lock.Unlock(); }
    const PokeIcon *Find(u16 index) { return index != 0 ? s_cache.Find(index) : nullptr; }

    void Reserve(u32 count)
    {
        const u32 want = count < DefaultIcons ? DefaultIcons : count > MaxIcons ? MaxIcons : count;
        if (want == s_cache.Capacity()) return;
        s_lock.Lock();
        s_cache.SetCapacity(want);
        s_lock.Unlock();
    }

    Stats GetStats(void)
    {
        s_lock.Lock();
        const Stats s{ s_cache.Capacity(), s_cache.Size(), s_decoded, s_failedCount, s_ticksTotal, s_ticksWorst };
        s_lock.Unlock();
        return s;
    }
}
}
}
