#include "ScriptProbe.hpp"

#include <3ds.h>
#include <CTRPluginFramework.hpp>

#include <cstring>

using namespace CTRPluginFramework;

// Research probe for the cut-scene skip (debug only, off until "scriptprobe on"). Two hooks,
// addresses from the game's exported symbols (Solstice):
//  - PawnBase::RegisterPawnFunction(table) 0x540694: every table of script natives (name +
//    function) a script is bound against; kept so "scriptprobe natives" can list them;
//  - FieldScriptSystem::SetWaitFunc(amx, func, label, work) 0x38DDEC: every wait a native starts;
//    counted per callback, with the last few in order.
namespace OneScreen
{
    namespace
    {
        const u32 RegisterPawnFunction = 0x540694, SetWaitFunc = 0x38DDEC;
        Hook s_register, s_wait;
        volatile bool s_on = false;
        bool s_installed = false;

        const u32 MaxTables = 48;
        volatile u32 s_tables[MaxTables];
        volatile u32 s_tableCount = 0;

        struct WaitStat { u32 func, count, label, work, frame; };
        const u32 MaxWaits = 96;
        WaitStat s_waits[MaxWaits];
        volatile u32 s_waitCount = 0;
        const u32 RecentN = 24;
        u32 s_recent[RecentN];
        volatile u32 s_recentAt = 0;

        u32 RegisterHook(u32 self, u32 table)
        {
            if (s_on && table != 0)
            {
                bool seen = false;
                for (u32 i = 0; i < s_tableCount; i++)
                    if (s_tables[i] == table) { seen = true; break; }
                if (!seen && s_tableCount < MaxTables)
                {
                    s_tables[s_tableCount] = table;
                    s_tableCount = s_tableCount + 1;
                }
            }
            return HookContext::GetCurrent().OriginalFunction<u32>(self, table);
        }

        u32 WaitHook(u32 self, u32 amx, u32 func, u32 label, u32 work)
        {
            if (s_on)
            {
                u32 i = 0;
                for (; i < s_waitCount; i++)
                    if (s_waits[i].func == func) break;
                if (i == s_waitCount && s_waitCount < MaxWaits)
                {
                    s_waits[i] = WaitStat{ func, 0, 0, 0, 0 };
                    s_waitCount = s_waitCount + 1;
                }
                if (i < s_waitCount)
                {
                    s_waits[i].count++;
                    s_waits[i].label = label;
                    s_waits[i].work = work;
                    s_waits[i].frame = (u32)osGetTime();
                }
                s_recent[s_recentAt % RecentN] = func;
                s_recentAt = s_recentAt + 1;
            }
            return HookContext::GetCurrent().OriginalFunction<u32>(self, amx, func, label, work);
        }

        bool Install(Hook &hook, u32 address, u32 expect, u32 callback, const char *name, std::string &report)
        {
            u32 w = 0;
            if (!Process::Read32(address, w) || w != expect)
            {
                report += Utils::Format(" %s code %08lX unexpected;", name, (unsigned long)w);
                return false;
            }
            hook.InitializeForMitm(address, callback);
            if (hook.Enable() != HookResult::Success)
            {
                report += Utils::Format(" %s:fail;", name);
                return false;
            }
            return true;
        }

        // Nearest native at or below `address` (wait callbacks sit next to their native).
        std::string NearestNative(u32 address)
        {
            u32 best = 0;
            const char *bestName = nullptr;
            for (u32 t = 0; t < s_tableCount; t++)
            {
                for (u32 e = s_tables[t]; ; e += 8)
                {
                    u32 name, fn; std::memcpy(&name, (const void *)e, 4); std::memcpy(&fn, (const void *)(e + 4), 4);
                    if (name == 0) break;
                    if (fn <= address && fn > best) { best = fn; bestName = (const char *)name; }
                }
            }
            if (bestName == nullptr) return "?";
            return Utils::Format("%.40s+%lX", bestName, (unsigned long)(address - best));
        }
    }

    std::string ScriptProbeCommand(const std::string &args)
    {
        if (args == "on" || args == "off")
        {
            if (args == "on" && !s_installed)
            {
                std::string report;
                bool ok = Install(s_register, RegisterPawnFunction, 0xE3E02000, (u32)RegisterHook, "register", report);
                ok = Install(s_wait, SetWaitFunc, 0xE1A0C002, (u32)WaitHook, "wait", report) && ok;
                s_installed = true;
                if (!ok) return "scriptprobe:" + report;
            }
            s_on = args == "on";
            return std::string("scriptprobe: ") + (s_on ? "on" : "off");
        }
        if (args == "clear")
        {
            s_waitCount = 0;
            s_recentAt = 0;
            return "scriptprobe: cleared waits";
        }
        if (args == "natives")
        {
            // Tables bound through CRO import stubs (ldr pc, [pc, #-4]; target), resolved now:
            // the getter there is "ldr r0, [pc, #k]; bx lr".
            const u32 stubs[] = { 0x10F21C, 0x10F224, 0x10F23C };
            for (u32 stub : stubs)
            {
                if (*(const u32 *)stub != 0xE51FF004) continue;
                const u32 target = *(const u32 *)(stub + 4);
                const u32 op = target ? *(const u32 *)target : 0;
                if ((op & 0xFFFFF000) != 0xE59F0000) continue;
                const u32 table = *(const u32 *)(target + 8 + (op & 0xFFF));
                bool seen = false;
                for (u32 i = 0; i < s_tableCount; i++)
                    if (s_tables[i] == table) seen = true;
                if (!seen && table != 0 && s_tableCount < MaxTables)
                {
                    s_tables[s_tableCount] = table;
                    s_tableCount = s_tableCount + 1;
                }
            }
            std::string out = Utils::Format("scriptprobe: %lu native tables", (unsigned long)s_tableCount);
            for (u32 t = 0; t < s_tableCount; t++)
            {
                out += Utils::Format("\n table %08lX:", (unsigned long)s_tables[t]);
                u32 n = 0;
                for (u32 e = s_tables[t]; n < 400; e += 8, n++)
                {
                    u32 name, fn; std::memcpy(&name, (const void *)e, 4); std::memcpy(&fn, (const void *)(e + 4), 4);
                    if (name == 0) break;
                    out += Utils::Format("\n  %08lX %.48s", (unsigned long)fn, (const char *)name);
                }
            }
            return out;
        }
        std::string out = Utils::Format("scriptprobe: %s, %lu tables, %lu wait callbacks, %lu waits",
                                        s_on ? "on" : "off", (unsigned long)s_tableCount, (unsigned long)s_waitCount,
                                        (unsigned long)s_recentAt);
        for (u32 i = 0; i < s_waitCount; i++)
            out += Utils::Format("\n  func %08lX x%lu label %08lX work %08lX ms %lu near %s", (unsigned long)s_waits[i].func,
                                 (unsigned long)s_waits[i].count, (unsigned long)s_waits[i].label, (unsigned long)s_waits[i].work,
                                 (unsigned long)s_waits[i].frame, NearestNative(s_waits[i].func).c_str());
        out += "\n  recent:";
        const u32 n = s_recentAt < RecentN ? s_recentAt : RecentN;
        for (u32 k = 0; k < n; k++)
            out += Utils::Format(" %08lX", (unsigned long)s_recent[(s_recentAt - n + k) % RecentN]);
        return out;
    }

}
