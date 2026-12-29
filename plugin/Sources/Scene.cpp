#include "Scene.hpp"

#include <CTRPluginFramework.hpp>

namespace OneScreen
{
    using namespace CTRPluginFramework;

    // A loaded CRO has "FIXD" at +0x80 (the loader replaces "CRO0") and an
    // absolute pointer to its name at +0x84.
    static const u32 CroMagicFixed = 0x44584946;   // "FIXD"
    static const u32 CroArea       = 0x006D6000;   // modules load above the main image's bss

    // Found modules, remembered by the address asked about: a walk below costs up to 512 checked
    // reads, and the scene, Ride Pager and position code ask every frame (the "prof" command,
    // 5 Dec). A remembered module is re-checked with two reads (its FIXD header and its size at +0x90, so
    // the address still lies inside it) before it is used; a module unloaded since fails that.
    static u32 CroModuleOfUncached(u32 address);
    static const int CroCacheSize = 32;
    static u32 s_croAddr[CroCacheSize], s_croPage[CroCacheSize];
    static u32 s_croNext = 0;
    static Mutex s_croLock;

    static bool CroStillHolds(u32 page, u32 address)
    {
        u32 magic = 0, size = 0;
        return Process::Read32(page + 0x80, magic) && magic == CroMagicFixed
            && Process::Read32(page + 0x90, size) && size != 0 && address - page < size;
    }

    u32 CroModuleOf(u32 address)
    {
        if (address < CroArea)
            return 0;
        {
            Lock lock(s_croLock);
            for (int i = 0; i < CroCacheSize; i++)
                if (s_croAddr[i] == address && s_croPage[i] != 0)
                {
                    if (CroStillHolds(s_croPage[i], address))
                        return s_croPage[i];
                    s_croAddr[i] = 0;
                    s_croPage[i] = 0;
                    break;
                }
        }
        const u32 page = CroModuleOfUncached(address);
        if (page != 0)
        {
            Lock lock(s_croLock);
            const u32 slot = s_croNext++ % CroCacheSize;
            s_croAddr[slot] = address;
            s_croPage[slot] = page;
        }
        return page;
    }

    static u32 CroModuleOfUncached(u32 address)
    {
        if (address < CroArea)
            return 0;
        // Modules are page aligned; walk back to the header of the one that
        // contains the address (no module seen so far is larger than 2 MB).
        for (u32 page = address & ~0xFFFu; page >= CroArea && address - page < 0x200000; page -= 0x1000)
        {
            u32 magic = 0;
            if (Process::Read32(page + 0x80, magic) && magic == CroMagicFixed)
                return page;
        }
        return 0;
    }

    std::string CroModuleName(u32 module)
    {
        u32 namePtr = 0;
        if (module == 0 || !Process::Read32(module + 0x84, namePtr))
            return "";
        std::string name;
        // One checked read per word of the name, not per letter: names are read for every module and
        // scene check, each pass.
        u32 word = 0;
        for (u32 i = 0; i < 32; i++)
        {
            if ((i == 0 || ((namePtr + i) & 3) == 0) && !Process::Read32((namePtr + i) & ~3u, word))
                break;
            const char c = (char)(word >> (((namePtr + i) & 3) * 8));
            if (c == '\0')
                break;
            name += c;
        }
        return name;
    }

    volatile u32 g_framePass = 0;
    static Mutex s_sceneCacheLock;
    static u32 s_sceneCachePass = ~0u, s_sceneCacheArg = 0;
    static std::string s_sceneCache;
    static std::string SceneModuleUncached(u32 sceneManager);

    std::string SceneModule(u32 sceneManager)
    {
        const u32 pass = g_framePass;
        {
            Lock lock(s_sceneCacheLock);
            if (pass == s_sceneCachePass && sceneManager == s_sceneCacheArg)
                return s_sceneCache;
        }
        std::string name = SceneModuleUncached(sceneManager);
        Lock lock(s_sceneCacheLock);
        s_sceneCachePass = pass;
        s_sceneCacheArg = sceneManager;
        s_sceneCache = name;
        return name;
    }

    static std::string SceneModuleUncached(u32 sceneManager)
    {
        u32 manager = 0, scene = 0, vtable = 0;
        if (!Process::Read32(sceneManager, manager) || manager == 0
            || !Process::Read32(manager, scene) || scene == 0
            || !Process::Read32(scene, vtable))
            return "";

        // Some scenes (Party, Bag) are classes in the main image, not a CRO;
        // name those by their vtable address.
        if (vtable < CroArea)
            return Utils::Format("main:%08lX", vtable);

        return CroModuleName(CroModuleOf(vtable));
    }

    // The field state is the word at +4 of an object with the vtable FieldRo +0xD735C. The way
    // there from the game's manager: *0x6A59C4 +0x2C field resident +0xC0 event list (FieldRo
    // +0xD7248) +0x24 player event (+0xD7148) +0xE0 the state object. Every class word is checked.
    // Up to 0.2.2 it was only looked for by its vtable in the 0x800 bytes from the scene object:
    // that object is much smaller, the state object just lies close behind it on the heap most of
    // the time (+0x618 in the Route 2 Pokemon Center, +0x3DC on Route 2). When the
    // loading order was another one (seen at +0x4AA4) it was never found: no 60 FPS, no side
    // panels, saving refused. That search is still there for a field without the way above.
    static const u32 FieldStateVtable = 0xD735C;
    static const u32 GameManagerPtr = 0x6A59C4;
    static const u32 FieldEventListVtable = 0xD7248, FieldPlayerEventVtable = 0xD7148;
    static const u32 FieldStateSearch = 0x800;
    static const u32 FieldStateRetry = 15;

    // Finding the module walks pages and finding the object scans the
    // scene, so FieldState remembers both per scene vtable / scene object,
    // and retries a failed scan only every FieldStateRetry calls.
    static u32 s_vtable = 0, s_module = 0;
    static u32 s_scene = 0, s_offset = 0, s_retry = 0;

    // A field state is a small number (0 free, 4 X menu, 30 loading...) or -1. During Mallow's
    // trial (Lush Jungle, 14 Dec) the scene held another object with the same vtable word first,
    // followed by a pointer (0x64B130): saving was refused as "field busy (state 6598960)".
    static bool PlausibleState(u32 v) { return v < 0x100 || v == 0xFFFFFFFFu; }

    static u32 FieldStateByPath(u32 module)
    {
        u32 manager = 0, resident = 0, list = 0, player = 0, object = 0, vtable = 0;
        if (!Process::Read32(GameManagerPtr, manager) || manager == 0
            || !Process::Read32(manager + 0x2C, resident) || resident == 0
            || !Process::Read32(resident + 0xC0, list) || list == 0
            || !Process::Read32(list, vtable) || vtable != module + FieldEventListVtable
            || !Process::Read32(list + 0x24, player) || player == 0
            || !Process::Read32(player, vtable) || vtable != module + FieldPlayerEventVtable
            || !Process::Read32(player + 0xE0, object) || object == 0
            || !Process::Read32(object, vtable) || vtable != module + FieldStateVtable)
            return 0;
        return object;
    }

    // The search by its vtable close behind the scene object (see above): 0 when it isn't there.
    static u32 FieldStateBySearch(u32 scene)
    {
        u32 object = 0, state = 0;
        if (scene == s_scene && s_offset == 0 && s_retry > 0)
        {
            s_retry--;
            return 0;
        }
        if (scene != s_scene || s_offset == 0 || !Process::Read32(scene + s_offset, object) || object != s_module + FieldStateVtable
            || !Process::Read32(scene + s_offset + 4, state) || !PlausibleState(state))
        {
            s_scene = scene;
            s_offset = 0;
            for (u32 offset = 4; offset < FieldStateSearch; offset += 4)
                if (Process::Read32(scene + offset, object) && object == s_module + FieldStateVtable
                    && Process::Read32(scene + offset + 4, state) && PlausibleState(state))
                {
                    s_offset = offset;
                    break;
                }
            if (s_offset == 0)
            {
                s_retry = FieldStateRetry;
                return 0;
            }
        }
        return scene + s_offset;
    }

    // The scene object while the scene is FieldRo (and s_module its module), else 0.
    static u32 FieldScene(u32 sceneManager)
    {
        u32 manager = 0, scene = 0, vtable = 0;
        if (!Process::Read32(sceneManager, manager) || manager == 0
            || !Process::Read32(manager, scene) || scene == 0
            || !Process::Read32(scene, vtable) || vtable < CroArea)
            return 0;
        if (vtable != s_vtable)
        {
            const u32 module = CroModuleOf(vtable);
            const std::string name = CroModuleName(module);
            s_vtable = name.empty() ? 0 : vtable;   // empty: still loading, ask again
            s_module = name == "FieldRo" ? module : 0;
            s_scene = 0;
        }
        return s_module != 0 ? scene : 0;
    }

    static u32 FieldStateFind(u32 sceneManager, int &state)
    {
        state = -1;
        const u32 scene = FieldScene(sceneManager);
        if (scene == 0)
            return 0;
        // Followed once a pass (it is asked for several times in one), the state read each time.
        static u32 s_pathPass = ~0u, s_pathModule = 0, s_pathObject = 0;
        if (s_pathPass != g_framePass || s_pathModule != s_module)
        {
            s_pathObject = FieldStateByPath(s_module);
            s_pathPass = g_framePass;
            s_pathModule = s_module;
        }
        u32 value = 0;
        const u32 object = s_pathObject != 0 ? s_pathObject : FieldStateBySearch(scene);
        if (object == 0 || !Process::Read32(object + 4, value) || !PlausibleState(value))
            return 0;
        state = (int)value;
        return object;
    }

    int FieldState(u32 sceneManager)
    {
        int state = -1;
        FieldStateFind(sceneManager, state);
        return state;
    }

    u32 FieldStateObject(u32 sceneManager, u32 &vtable)
    {
        int state = -1;
        const u32 object = FieldStateFind(sceneManager, state);
        if (object == 0 || state < 0)
            return 0;
        vtable = s_module + FieldStateVtable;
        return object;
    }

    // QA: both ways side by side. Empty while neither value changed since the last call.
    std::string CompareFieldState(u32 sceneManager, bool always)
    {
        static u32 s_last[4] = {};
        const u32 scene = FieldScene(sceneManager);
        u32 now[4] = {};   // path object, its state, search object, its state
        if (scene != 0)
        {
            now[0] = FieldStateByPath(s_module);
            now[2] = FieldStateBySearch(scene);
        }
        for (int i = 0; i < 4; i += 2)
            if (now[i] == 0 || !Process::Read32(now[i] + 4, now[i + 1]))
                now[i + 1] = ~0u;
        if (!always && now[0] == s_last[0] && now[1] == s_last[1] && now[2] == s_last[2] && now[3] == s_last[3])
            return "";
        for (int i = 0; i < 4; i++) s_last[i] = now[i];
        return Utils::Format("field state: way %08lX %ld, search %08lX %ld, %s", now[0], (long)now[1], now[2], (long)now[3],
                             now[0] == now[2] && now[1] == now[3] ? "same" : now[0] == 0 ? "DIFFER no way" : now[2] == 0 ? "DIFFER no search" : "DIFFER");
    }
}
