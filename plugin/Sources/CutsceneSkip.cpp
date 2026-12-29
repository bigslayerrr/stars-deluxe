#include "FollowerRules.hpp"
#include "CutsceneSkip.hpp"
#include "CutsceneRules.hpp"
#include "Screens/Dialogue.hpp"
#include "Buttons.hpp"
#include "Encounters.hpp"
#include "FastText.hpp"
#include "Follower.hpp"
#include "Fps60.hpp"
#include "LinkGuard.hpp"
#include "Screens/FestivalPlaza.hpp"
#include "Screens/SkipHint.hpp"
#include "Settings.hpp"

#include <3ds.h>
#include <CTRPluginFramework.hpp>

#include <algorithm>
#include <cstdlib>
#include <cstring>

// No cutscene skip while a Festival Plaza session or a link is up (LinkGuard.hpp).
// 0: as before.
#ifndef SD_LINK_SKIP_GUARD
#define SD_LINK_SKIP_GUARD 1
#endif

using namespace CTRPluginFramework;

extern "C" u32 CutsceneNativePre(u32 fn, u32 amx, s32 *params);
extern "C" u32 CutsceneSequenceUpdate(u32 self);
extern "C" volatile float g_skipStepMul;

// The script interpreter (code.bin 0x53FE00, Ultra Sun v1.2) calls a native with
// "blx r2" (r0 the AMX, r1 its arguments: params[0] their size in bytes, then one cell each).
// Both call sites branch to a cave slot that jumps here: CutsceneNativePre sees the call and
// returns the function to run (the native itself, or a wrapper of ours), which is then entered
// with the original r0, r1 and return address.
__asm__(R"(
    .section .text.cutsceneasm, "ax", %progbits
    .arm
    .align 2
    .global CutsceneNativeThunk
CutsceneNativeThunk:
    push    {r0, r1, r2, lr}
    mov     r0, r2
    ldr     r1, [sp]
    ldr     r2, [sp, #4]
    bl      CutsceneNativePre
    mov     r12, r0
    pop     {r0, r1, r2, lr}
    bx      r12
)");
extern "C" void CutsceneNativeThunk(void);

namespace OneScreen
{
    namespace
    {
        // Field::FieldScript::FieldScriptSystem (code.bin, Ultra Sun v1.2): the instance pointer
        // GetInstance (0x38DDB8) reads; +0x50 the running script object (0 when none, 0x4BAE08);
        // +0xC8 the message update function a message native installed (SetMsgUpdateFunc
        // 0x38EB60, 0 when none: IsMsgUpdateFuncEnd 0x4BAD74).
        const u32 ScriptSystemPtr = 0x6713DC;
        const u32 SysScript = 0x50, SysMsgFunc = 0xC8;
        // FieldRo's native tables are reached through import stubs ("ldr pc, [pc, #-4]"; target)
        // whose getter is "ldr r0, [pc, #k]; bx lr". TalkMsg_Seq keeps its message update
        // function in its literal pool, 0xC8 bytes in ("ldr r1, [pc, #48]" at +0x90).
        const u32 NativeStubs[] = { 0x10F21C, 0x10F224, 0x10F23C };
        const u32 TalkSeqLiteral = 0xC8;
        // The key waits that keep the last message open (LastKeyWait_, ABKeyWait_) hand their
        // callback to SetWaitFunc from their literal pool, 0x3C bytes in. SetWaitFunc keeps it in
        // the running script object (FieldScriptSystem +0x50): callback +0xA4, waiting +0x8A.
        const u32 KeyWaitLiteral = 0x3C;
        const u32 ObjWaitFunc = 0xA4, ObjWaiting = 0x8A;
        // Timers in milliseconds: the plugin's frame rate varies (about 20 a second in scenes).
        u64 s_holdMs = 500;             // how long Y is held before the skip starts ("skip tune hold")
        // A cutscene can be several scripts in a row (a scene, a fade, the next map's scene). For
        // this many frames after a script ends while skipping, the next one is skipped as well,
        // unless the player touches the controls first.
        const u64 ChainMs = 8000;      // map loads between two scripts of one scene take a few seconds

        bool s_enabled = true;
        bool s_field = false;
        bool s_menuState = false;       // the field is in its menu state (4: the X menu, the Poke Finder's camera)
        u32 s_idleMark = 0;             // s_nativeCalls when the script last did something
        u64 s_idleAt = 0;
        const u64 CameraIdleMs = 500;
        bool s_needRelease = false;     // after a stop, Y must be let go before it counts again
        u64 s_runStart = 0;             // when the current script started (0: none running)
        u64 s_lastNow = 0;
        u64 s_playingMs = 0;            // time the script spent playing on its own (no message up)
        u32 s_messages = 0;             // messages it opened
        u32 s_lastMsg = 0;
        u64 s_holdStart = 0;            // when Y went down (0: not held)
        volatile bool s_hintShow = false, s_hintEngaged = false, s_hintPress = false;
        volatile float s_hintProgress = 0.0f;
        // A scene, not a quick word with someone: the hint shows once the script has played on its
        // own (walks, camera, waits) this long, or opened this many messages.
        const u64 HintAfterMs = 2000;
        const u32 HintAfterMessages = 4;
        bool s_engaged = false;
        u32 s_hold = 0;
        u32 s_talkFunc = 0;             // TalkMsg_Seq's message update function, once found
        u32 s_talkFuncFrom = 0;         // the native it was read from (FieldRo can move)
        u32 s_keyWaitFunc = 0;
        u32 s_padWaitFunc = 0;          // SlidePadWait_: the script waits for the player to move
        u32 s_abWaitFunc = 0;           // ABKeyWait_: keeps a message open like LastKeyWait_ (A or B closes it)
        // Natives that put a choice in front of the player (the script polls them each frame with
        // Wait(1), no message or wait callback up): a list ("Of course!" / "I guess...") or yes/no.
        u32 s_menuNatives[3] = {};
        volatile u32 s_menuSeen = 0;    // the frame one was last called (0: never)
        u64 s_chainUntil = 0;           // a new script before this time is skipped too
        u32 s_inputStops = 0, s_chained = 0;
        // Where a script's frames go: message function, wait callback | 1, or 2 (running, no wait).
        struct HistEntry { u32 key, frames; };
        HistEntry s_hist[24] = {};
        bool s_histOn = false;

        // Cut-scene skip 2 (owner, 17 Dec): switches the lead can flip from the command file
        // ("skip tune <name> on|off|<n>"). The ones whose end state the code doesn't prove are off.
        struct Tune
        {
            bool fieldDemo = true;   // CallFieldDemoEvent_ sequences play several steps a frame
            bool appDemo = false;    // CallDemo_ sequences too (field closed; the proc is FieldDemo.cro's)
            bool demoEnd = false;    // a sequence being skipped reports "finished" at once (its rest never plays)
            bool demoA = true;       // A on every other frame while a sequence is skipped (its messages)
            bool zeroWait = false;   // a Wait(n > 1) we cut takes no frame at all (default: one frame)
            bool cover = true;       // the fade-to-black cover over the skipped span (Screens/SkipHint.cpp)
            u32 demoMs = 6;          // per-frame time budget for the extra sequence steps
            u32 demoMax = 24;        // and their count
            int style = -1;          // "skip tune style d|e": 0 D, 1 E; -1 until typed, the UI Style decides (CutsceneSkipLook)
        };
        Tune s_tune;
        // A Wait(n > 1) the skip cut to one frame: the AMX that is in it (zeroWait).
        volatile u32 s_cutAmx = 0;
        volatile u32 s_fadeFramesCut = 0;

        // ---- demo sequences ----
        // GameSys::GameManager (*0x6A59C4): +0x20 the GameEventManager (its +0 is the running event,
        // CallEvent 0x4044A8 pushes onto it), +0x14 the GameProcManager (proc: [[+0x10]+0x0C],
        // 0x4C1208 / 0x363E04). A GameEvent's own step is vtable +0x10; both demo events keep their
        // step number at +0x08.
        const u32 GameManagerPtr = 0x6A59C4;
        const u32 GmEvents = 0x20, GmProcs = 0x14, EvState = 0x08;
        // CallDemo_ (0x388078) pushes App::Event::FieldDemoEvent (vtable 0x647D50, step 0x2DB7A8):
        // step 0 closes the field, 1 calls the demo proc (FieldDemo.cro), 2 waits for it to end,
        // 3 opens the field again.
        const u32 AppDemoVtable = 0x647D50, AppDemoStep = 0x2DB7A8, AppDemoWaiting = 2;
        // CallFieldDemoEvent_ (FieldRo +0x12108) pushes Field::EventFieldDemo (step FieldRo +0x21724,
        // 0xF61C after the native): step 1 news a DemoLib::Sequence::SequenceViewSystem into +0x84,
        // 2 requests the sequence, 3 waits for its load, 4 calls its vtable slot 0 every frame until
        // that returns non-zero, then terminates and deletes it, 5 fades back in.
        const u32 FieldDemoFromNative = 0xF61C, FieldDemoSeq = 0x84, FieldDemoPlaying = 4;
        const u32 FieldDemoStepWords[3] = { 0xE92D4038, 0xE1A04000, 0xE5900008 };
        // SequenceViewSystem's vtable in SequencePlayer.cro (Solstice, US v1.2): slot 0 0x5FA8 (the
        // per-frame update, true once the sequence ended), 1 0x5D90, 2 0x16D4, 3 0x16CC.
        const u32 SeqSlots[4] = { 0x5FA8, 0x5D90, 0x16D4, 0x16CC };
        enum DemoKind : u8 { DemoNone, DemoField, DemoApp };
        u32 s_fieldDemoStep = 0;           // EventFieldDemo's step, once found
        u8 s_demoKind = DemoNone;
        // CallDemo_'s FieldDemoEvent is the running game event (any step: it is pushed before the
        // field closes). A skip running when the field closes for it carries on through the demo.
        bool AppDemoEventRunning(void);
        u32 s_demoEvent = 0, s_demoSeq = 0;
        u32 s_demoScanAt = 0;              // frame of the next proc scan (app demos)
        u32 s_demos = 0, s_demoSwaps = 0;
        // The sequence's own vtable, copied with slot 0 pointing at CutsceneSequenceUpdate: the
        // instance's vtable pointer is set to it (heap memory; no code or CRO page is written).
        // [0] the RTTI word before the vtable, then 16 slots (more than the class has).
        u32 s_seqCopy[17] = {};
        u32 s_seqVtable = 0;
        volatile u32 s_seqOrig = 0;
        volatile bool s_demoBurstOn = false, s_demoEndOn = false;
        volatile u32 s_demoExtra = 0, s_demoEnded = 0, s_demoBudgetTicks = 0;
        u32 s_demoPulse = 0;
        bool s_appHeld = false;            // Y held through a demo outside the field (appDemo)
        u64 s_appHoldStart = 0;

        // ---- the cover and "skip stats" ----
        volatile bool s_coverWant = false;
        u64 s_coverLastMs = 0;            // the last time something was being skipped
        const u64 CoverGraceMs = 700;     // the cover stays this long after (a map load between scripts)
        const u64 StallMs = 3000;         // no script or sequence progress this long: lift the cover
        u32 s_progressMark = 0;
        u64 s_progressAt = 0;
        bool s_bWasDown = false;
        u32 s_cancels = 0;
        // For the hint: how the last skip ended early, and the span being skipped.
        volatile u8 s_stopKind = 0;
        volatile u64 s_stopAt = 0;
        volatile bool s_viewSkipping = false;
        bool s_spanOn = false;
        u32 s_spanChained = 0;
        volatile u32 s_spanLines = 0, s_spanScenes = 0, s_spanFrames = 0;

        struct SceneStat
        {
            u32 id = 0;
            u64 start = 0, last = 0;       // osGetTime: first and last frame a script or demo ran
            u64 engagedAt = 0;             // first frame it was being skipped (0: never)
            u32 waits = 0, pauses = 0, fades = 0, demo = 0, answered = 0, demos = 0, stops = 0;
            bool open = false;
        };
        struct Counters { u32 waits, pauses, fades, demo, answered, demos, stops; };
        SceneStat s_scene;
        Counters s_sceneBase = {};
        Counters s_sceneBase2 = {};   // the hint's span
        SceneStat s_stats[16] = {};
        u32 s_statCount = 0, s_sceneIds = 0;

        void HistAdd(u32 key)
        {
            for (auto &e : s_hist)
                if (e.key == key || e.key == 0) { e.key = key; e.frames++; return; }
        }
        u32 s_pulse = 0;
        u32 s_answered = 0, s_engages = 0, s_choiceStops = 0;

        bool Readable(u32 address) { return address >= 0x100000 && address < 0x40000000 && Process::CheckAddress(address, MEMPERM_READ); }

        u32 Read(u32 address)
        {
            u32 v = 0;
            if (Readable(address)) std::memcpy(&v, (const void *)address, 4);
            return v;
        }

        // The address of FieldRo native `name`, or 0.
        u32 FindNative(const char *name)
        {
            for (u32 stub : NativeStubs)
            {
                if (Read(stub) != 0xE51FF004) continue;
                const u32 getter = Read(stub + 4);
                const u32 op = Read(getter);
                if ((op & 0xFFFFF000) != 0xE59F0000) continue;
                const u32 table = Read(getter + 8 + (op & 0xFFF));
                for (u32 e = table, n = 0; e != 0 && n < 600; e += 8, n++)
                {
                    const u32 entryName = Read(e), fn = Read(e + 4);
                    if (entryName == 0 || !Readable(entryName)) break;
                    if (std::strncmp((const char *)entryName, name, 32) == 0) return fn;
                }
            }
            return 0;
        }

        // The SetWaitFunc callback a key-wait style native (LastKeyWait_, SlidePadWait_) passes.
        u32 WaitLiteral(const char *name)
        {
            const u32 native = FindNative(name);
            if (native == 0) return 0;
            const u32 func = Read(native + KeyWaitLiteral);
            return func > native - 0x100000 && func < native + 0x100000 ? func : 0;
        }

        void ResolveTalkFunc(void)
        {
            if (const u32 f = WaitLiteral("LastKeyWait_")) s_keyWaitFunc = f;
            if (const u32 f = WaitLiteral("SlidePadWait_")) s_padWaitFunc = f;
            if (const u32 f = WaitLiteral("ABKeyWait_")) s_abWaitFunc = f;
            static const char *const menus[3] = { "ListMenuInit_Seq", "ListMenuStart_Seq", "YesNoWin_Seq" };
            for (int i = 0; i < 3; i++)
                if (const u32 f = FindNative(menus[i])) s_menuNatives[i] = f;
            // EventFieldDemo's step, from CallFieldDemoEvent_ (both FieldRo): checked by its first
            // words, as FieldRo can load elsewhere.
            if (const u32 demo = FindNative("CallFieldDemoEvent_"))
            {
                const u32 step = demo + FieldDemoFromNative;
                bool ok = true;
                for (u32 k = 0; k < 3; k++) ok = ok && Read(step + 4 * k) == FieldDemoStepWords[k];
                s_fieldDemoStep = ok ? step : 0;
            }
            const u32 native = FindNative("TalkMsg_Seq");
            if (native == 0 || native == s_talkFuncFrom) return;
            const u32 func = Read(native + TalkSeqLiteral);
            if (func > native - 0x100000 && func < native + 0x100000)   // inside FieldRo
            {
                s_talkFunc = func;
                s_talkFuncFrom = native;
            }
        }

        u32 System(void) { return Read(ScriptSystemPtr); }

        // ---- the native call hook ----
        const u32 CallSites[] = { 0x0053FE20, 0x0053FEA0 };
        const u32 CallWord = 0xE12FFF32;          // blx r2
        const u32 Cave = 0x005BB900;              // zero padding after ShinyOdds' cave
        bool s_hooked = false, s_hookFailed = false;
        u32 s_frame = 0;
        bool s_logOn = false;
        bool s_logQuiet = false;   // "skip log quiet": leave out Wait and FadeWait_ (they fill the ring)
        struct CallEntry { u32 fn, frame, amx, cip; s32 a[4]; };
        const u32 RingSize = 1024;
        CallEntry s_ring[RingSize] = {};
        volatile u32 s_ringPos = 0;
        struct CountEntry { u32 fn, calls; };
        CountEntry s_counts[64] = {};
        // Wait(n) (code.bin 0x1573DC): the script sleeps n frames (script object +0x84 = n - 1).
        const u32 WaitNative = 0x001573DC;
        const u32 FadeInNative = 0x00383880;
        volatile bool s_fast = false;             // read on the game thread: engaged right now
        float s_stepMul = 8.0f;
        float s_forceMul = 0.0f;
        u32 s_waitCut = 0, s_waitFramesCut = 0;
        // A pause: the script called Wait twice in a row with nothing in between (no "is it done
        // yet?" check), so it is only counting frames. The AMX (script object + 4) that is in one.
        volatile u32 s_lastFn = 0, s_lastAmx = 0, s_pauseAmx = 0;
        volatile s32 s_lastArgs[3] = {};
        volatile u32 s_lastWaitAmx = 0, s_altWaits = 0;   // Waits in a row that came from another script than the one before
        // Research: the last script AMX seen, for "skip items" (the field item manager is
        // [[[[amx+0x44]+0x94]+0x30]+0x7C], as FieldItemIsHidden 0x6EED68 reads it: the AMX's
        // +0x44 is the script object, its +0x94 the GameManager; manager +0x43C: 16 item ball
        // actors, actor +0x10 alive, +0x20 its placement record, record +0x2C event ID, +0x30 item).
        volatile u32 s_itemAmx = 0;
        // Field script Update (0x363950, script object in r0): counts the Wait down, else runs
        // the script (Exec, vtable +0x20) until it ends or sleeps (AMX error 12, kept at +0x88).
        const u32 UpdateAddress = 0x00363950, UpdateWord = 0xE5901048;   // ldr r1, [r0, #72]
        Hook s_updateHook;
        const u32 VtInitObject = 0x0064BC14;      // the setup scripts of a zone (CallZoneChange, CallFieldInit, CallFieldRecover)
        const u32 ExecAddress = 0x00363988;       // the script object's vtable +0x20
        u32 s_pauseRuns = 0, s_pauseFramesSaved = 0;
        u32 s_ownSleeps = 0;                      // sleeps of the script's own inside a pause: left to the game (PauseGoesOn)
        u32 s_pauseBurst = 64;                    // script steps per frame inside a pause
        volatile u32 s_nativeCalls = 0;
        u32 s_dbgFirstR = 0, s_dbgErr = 0, s_dbgWait = 0, s_dbgCount = 0, s_dbgPause = 0, s_dbgObj = 0, s_dbgBurstNatives = 0, s_dbgCalls = 0;

        s32 UpdateHook(u32 obj)
        {
            // The follower's model is mid-load or still out: one more frame of this script's own
            // wait count, which Update counts down instead of running the script.
            if (obj != 0)
            {
                u32 &count = *(u32 *)(obj + 0x84);
                u16 &state = *(u16 *)(obj + 0x88);
                FollowerRules::WakeHeldNew(count, state);
                // Not a zone's setup script (InitObject): the game runs it by one single call and deletes it, so a held
                // one never ran (the zone's setup was missing until the next visit).
                const bool once = *(const u32 *)obj == VtInitObject;
                if (!once && FollowerHoldScript()) FollowerRules::HoldScriptFrame(count, state);
            }
            u32 callsBefore = s_nativeCalls;
            s32 r = HookContext::GetCurrent().OriginalFunction<s32>(obj);
            if (!s_fast || obj == 0) return r;
            s_dbgCalls++;
            {
                u16 e = 0, w = 0;
                std::memcpy(&e, (const void *)(obj + 0x88), 2);
                std::memcpy(&w, (const void *)(obj + ObjWaiting), 2);
                s_dbgFirstR = (u32)r; s_dbgErr = e; s_dbgWait = w; s_dbgCount = *(const u32 *)(obj + 0x84); s_dbgPause = s_pauseAmx; s_dbgObj = obj;
            }
            const u32 before = s_nativeCalls;
            // Asleep in a pause: let it count on now instead of on the next frames. With zeroWait, a
            // timed Wait the skip cut to one frame (the script waits, it doesn't poll) takes none.
            for (u32 n = 1; n < s_pauseBurst; n++)
            {
                CutsceneRules::Step step;
                step.result = r;
                std::memcpy(&step.state, (const void *)(obj + 0x88), 2);
                std::memcpy(&step.waiting, (const void *)(obj + ObjWaiting), 2);
                step.count = *(const u32 *)(obj + 0x84);
                step.pausing = s_pauseAmx == obj + 4 || (s_tune.zeroWait && s_cutAmx == obj + 4);
                step.lastWasWait = s_lastFn == WaitNative && s_lastAmx == obj + 4;
                step.callsBefore = callsBefore;
                step.callsAfter = s_nativeCalls;
                if (!CutsceneRules::PauseGoesOn(step))
                {
                    if (step.pausing && step.result == CutsceneRules::Asleep && step.callsAfter == step.callsBefore) s_ownSleeps++;
                    break;
                }
                s_pauseFramesSaved++;
                callsBefore = s_nativeCalls;
                r = ((s32 (*)(u32))ExecAddress)(obj);   // what Update runs once the count is 0
            }
            s_dbgBurstNatives += s_nativeCalls - before;
            return r;
        }

        bool InstallHook(void)
        {
            if (s_hooked) return true;
            if (s_hookFailed) return false;
            s_hookFailed = true;
            for (u32 site : CallSites)
                if (Read(site) != CallWord) return false;
            for (u32 i = 0; i < 8; i += 4)
                if (Read(Cave + i) != 0) return false;
            if (!Process::Patch(Cave, 0xE51FF004) || !Process::Patch(Cave + 4, (u32)&CutsceneNativeThunk)) return false;
            for (u32 site : CallSites)
                if (!Process::Patch(site, 0xEB000000 | (((Cave - site - 8) >> 2) & 0x00FFFFFF))) return false;
            if (Read(UpdateAddress) == UpdateWord)
            {
                s_updateHook.InitializeForMitm(UpdateAddress, (u32)UpdateHook);
                s_updateHook.Enable();
            }
            __asm__ volatile("svc 0x94" ::: "r0", "memory");
            s_hooked = true;
            s_hookFailed = false;
            return true;
        }

        // The FieldRo native at `fn`, by name, or nullptr.
        const char *NativeName(u32 fn)
        {
            for (u32 stub : NativeStubs)
            {
                if (Read(stub) != 0xE51FF004) continue;
                const u32 getter = Read(stub + 4);
                const u32 op = Read(getter);
                if ((op & 0xFFFFF000) != 0xE59F0000) continue;
                const u32 table = Read(getter + 8 + (op & 0xFFF));
                for (u32 e = table, n = 0; e != 0 && n < 600; e += 8, n++)
                {
                    const u32 entryName = Read(e);
                    if (entryName == 0 || !Readable(entryName)) break;
                    if (Read(e + 4) == fn) return (const char *)entryName;
                }
            }
            // code.bin's own tables, packed {name, function} pairs at 2-byte alignment (Ultra Sun
            // v1.2): 0x5CA308 (113, ChrAdd...) and 0x5E9192 (156, FlagGet... ItemAdd 0x459E70).
            static const u32 packed[][2] = { { 0x5CA308, 113 }, { 0x5E9192, 156 } };
            for (const auto &t : packed)
                for (u32 k = 0; k < t[1]; k++)
                {
                    u32 pair[2];
                    std::memcpy(pair, (const void *)(t[0] + k * 8), 8);
                    if (pair[1] == fn && Readable(pair[0])) return (const char *)pair[0];
                }
            return nullptr;
        }

        // ---- demo sequences ----

        // p is a DemoLib::Sequence::SequenceViewSystem (ours already, or SequencePlayer.cro's own
        // vtable: four slots at their offsets from a loaded module named SequencePlayer).
        bool IsSequence(u32 p, u32 &vt)
        {
            if (p < 0x08000000 || (p & 3) != 0 || !Readable(p)) return false;
            vt = Read(p);
            if (vt == (u32)&s_seqCopy[1]) return true;
            if (vt < 0x006D6000 || vt >= 0x01000000 || (vt & 3) != 0) return false;
            const u32 module = Read(vt) - SeqSlots[0];
            if (Read(module + 0x80) != 0x44584946) return false;   // "FIXD": a loaded CRO's header
            for (u32 k = 1; k < 4; k++)
                if (Read(vt + 4 * k) != module + SeqSlots[k]) return false;
            const u32 name = Read(module + 0x84);
            return Readable(name) && std::strncmp((const char *)name, "SequencePlayer", 15) == 0;
        }

        // Points the sequence's vtable pointer at our copy, whose slot 0 is CutsceneSequenceUpdate.
        // A pass-through unless a skip is on; nothing to undo (the game deletes the instance).
        void SwapSequence(u32 p, u32 vt)
        {
            if (vt == (u32)&s_seqCopy[1]) return;
            if (vt != s_seqVtable)
            {
                // A sequence that still uses the copy would read it half-written: only one plays at a
                // time, and the copy is rebuilt only for a different vtable (SequencePlayer reloaded).
                if (!Readable(vt - 4) || !Readable(vt + 4 * 15)) return;
                s_seqCopy[0] = Read(vt - 4);
                for (u32 k = 0; k < 16; k++) s_seqCopy[1 + k] = Read(vt + 4 * k);
                s_seqOrig = s_seqCopy[1];
                s_seqCopy[1] = (u32)&CutsceneSequenceUpdate;
                s_seqVtable = vt;
                __asm__ volatile("" ::: "memory");
            }
            *(volatile u32 *)p = (u32)&s_seqCopy[1];
            s_demoSwaps++;
        }

        // The running game event, and which demo it is (plugin thread, every frame: a few reads).
        u8 FindDemo(u32 &event, u32 &seq)
        {
            event = seq = 0;
            const u32 gm = Read(GameManagerPtr);
            const u32 events = gm ? Read(gm + GmEvents) : 0;
            const u32 ev = events ? Read(events) : 0;
            const u32 vt = ev ? Read(ev) : 0;
            if (vt == 0) return DemoNone;
            const u32 step = Read(vt + 0x10);
            event = ev;
            if (vt == AppDemoVtable && step == AppDemoStep)
            {
                if (Read(ev + EvState) != AppDemoWaiting) return DemoNone;
                // The demo proc (FieldDemo.cro): its sequence, found among its first words. Looked
                // for a few times a second until it turns up (the proc creates it as it starts).
                if (!s_tune.appDemo) return DemoApp;
                if (s_demoKind == DemoApp && s_demoEvent == ev && s_demoSeq != 0)
                {
                    u32 svt = 0;
                    if (IsSequence(s_demoSeq, svt)) { seq = s_demoSeq; return DemoApp; }
                }
                if (s_frame < s_demoScanAt && s_demoEvent == ev) return DemoApp;
                s_demoScanAt = s_frame + 8;
                const u32 procs = Read(gm + GmProcs);
                const u32 holder = procs ? Read(procs + 0x10) : 0;
                const u32 proc = holder ? Read(holder + 0x0C) : 0;
                if (proc == 0 || !Readable(proc) || !Readable(proc + 0x3FC)) return DemoApp;
                for (u32 k = 4; k < 0x400; k += 4)
                {
                    const u32 p = *(const u32 *)(proc + k);
                    u32 svt = 0;
                    if (IsSequence(p, svt)) { seq = p; break; }
                }
                return DemoApp;
            }
            if (s_fieldDemoStep != 0 && step == s_fieldDemoStep)
            {
                for (u32 k = 0; k < 3; k++)
                    if (Read(step + 4 * k) != FieldDemoStepWords[k]) { s_fieldDemoStep = 0; return DemoNone; }
                if (Read(ev + EvState) != FieldDemoPlaying) return DemoNone;
                seq = Read(ev + FieldDemoSeq);
                return DemoField;
            }
            event = 0;
            return DemoNone;
        }

        bool AppDemoEventRunning(void)
        {
            const u32 gm = Read(GameManagerPtr);
            const u32 events = gm ? Read(gm + GmEvents) : 0;
            const u32 ev = events ? Read(events) : 0;
            return ev != 0 && Read(ev) == AppDemoVtable;
        }

        // ---- skip stats ----

        Counters CountersNow(void)
        {
            return Counters{ s_waitFramesCut, s_pauseFramesSaved, s_fadeFramesCut, s_demoExtra, s_answered, s_demos,
                             s_choiceStops + s_inputStops + s_cancels };
        }

        std::string StatLine(const SceneStat &s, bool live)
        {
            const u64 end = s.last > s.start ? s.last : s.start;
            const u32 ms = (u32)(end - s.start);
            const u32 frames = s.waits + s.pauses + s.fades + s.demo;
            std::string line = Utils::Format("skip stats: scene %lu%s %lu.%lu s, %s", (unsigned long)s.id, live ? " (playing)" : "",
                                             (unsigned long)(ms / 1000), (unsigned long)(ms % 1000 / 100),
                                             s.engagedAt != 0 ? "skipped" : "stock");
            if (s.engagedAt != 0)
            {
                const u32 after = (u32)(s.engagedAt - s.start);
                line += Utils::Format(" from %lu.%lu s", (unsigned long)(after / 1000), (unsigned long)(after % 1000 / 100));
            }
            line += Utils::Format("; frames skipped %lu (waits %lu, pauses %lu, fades %lu, demo %lu), messages answered %lu, demos %lu, stops %lu",
                                  (unsigned long)frames, (unsigned long)s.waits, (unsigned long)s.pauses, (unsigned long)s.fades,
                                  (unsigned long)s.demo, (unsigned long)s.answered, (unsigned long)s.demos, (unsigned long)s.stops);
            return line;
        }

        // A scene: from the first frame a script or demo runs to the last, gaps (map loads between
        // two scripts) included until the player moves or ChainMs pass with nothing running.
        void SceneFrame(u64 now, bool live, bool skipping)
        {
            const Counters c = CountersNow();
            if (live)
            {
                if (!s_scene.open)
                {
                    s_scene = SceneStat();
                    s_scene.open = true;
                    s_scene.id = ++s_sceneIds;
                    s_scene.start = now;
                    s_sceneBase = c;
                }
                s_scene.last = now;
            }
            if (!s_scene.open) return;
            if (skipping && s_scene.engagedAt == 0) s_scene.engagedAt = now;
            s_scene.waits = c.waits - s_sceneBase.waits;
            s_scene.pauses = c.pauses - s_sceneBase.pauses;
            s_scene.fades = c.fades - s_sceneBase.fades;
            s_scene.demo = c.demo - s_sceneBase.demo;
            s_scene.answered = c.answered - s_sceneBase.answered;
            s_scene.demos = c.demos - s_sceneBase.demos;
            s_scene.stops = c.stops - s_sceneBase.stops;
            if (live) return;
            const bool moved = s_field && (CaptureRealHeld() & (u32)(Key::A | Key::B | Key::X | Key::DPadUp | Key::DPadDown | Key::DPadLeft | Key::DPadRight | Key::CPad)) != 0;
            if (!(now - s_scene.last > ChainMs || (moved && now - s_scene.last > 300))) return;
            s_scene.open = false;
            if (s_scene.last - s_scene.start >= 2000 || s_scene.engagedAt != 0)
                s_stats[s_statCount++ % 16] = s_scene;
        }
    }

    extern "C" u32 CutsceneNativePre(u32 fn, u32 amx, s32 *params)
    {
        s_nativeCalls++;
        if (fn == s_menuNatives[0] || fn == s_menuNatives[1] || fn == s_menuNatives[2])
            if (fn != 0) s_menuSeen = s_frame;
        // Pause tracking: Wait right after Wait from the same script.
        if (fn == WaitNative)
        {
            s_altWaits = amx == s_lastWaitAmx ? 0 : s_altWaits + 1;
            s_lastWaitAmx = amx;
            if (s_lastAmx == amx && s_lastFn == WaitNative) { if (s_pauseAmx != amx) s_pauseRuns++; s_pauseAmx = amx; }
            else if (s_pauseAmx == amx) s_pauseAmx = 0;
        }
        else if (s_pauseAmx == amx)
            s_pauseAmx = 0;
        if (fn != WaitNative && s_cutAmx == amx)
            s_cutAmx = 0;   // the script did something after its cut Wait: no longer waiting
        s_lastFn = fn;
        s_lastAmx = amx;
        UltraSpaceNativeSeen(fn, params);     // research log, only with "uspace model on"
        if (amx != 0) s_itemAmx = amx;
        {
            const s32 n = params ? params[0] / 4 : 0;
            for (s32 k = 0; k < 3; k++) s_lastArgs[k] = k < n ? params[k + 1] : 0;
        }
        // A fade in (FadeIn_(frames, screen, type), code.bin 0x383880): 4 frames at most.
        if (s_fast && fn == FadeInNative && params != nullptr && params[0] >= 4 && params[1] > 4)
        {
            s_fadeFramesCut += (u32)(params[1] - 4);
            params[1] = 4;
        }
        // A pause in a cutscene being skipped: one frame. (The argument is the script's own stack
        // cell, popped after the call.)
        if (s_fast && fn == WaitNative && params != nullptr && params[0] >= 4 && params[1] > 1)
        {
            s_waitCut++;
            s_waitFramesCut += (u32)(params[1] - 1);
            params[1] = 1;
            s_cutAmx = amx;
        }
        if (s_logOn && !(s_logQuiet && (fn == WaitNative || fn == 0x00383AA4)))
        {
            const u32 i = s_ringPos++ % RingSize;
            CallEntry &c = s_ring[i];
            c.fn = fn;
            c.frame = s_frame;
            c.amx = amx;
            c.cip = amx != 0 ? *(const u32 *)(amx + 0x18) : 0;   // set by the interpreter before the call
            const s32 n = params ? params[0] / 4 : 0;
            for (s32 k = 0; k < 4; k++) c.a[k] = k < n ? params[k + 1] : 0;
            for (auto &e : s_counts)
                if (e.fn == fn || e.fn == 0) { e.fn = fn; e.calls++; break; }
        }
        return fn;
    }

    u32 CutsceneLastNative(s32 args[3])
    {
        for (int k = 0; k < 3; k++) args[k] = s_lastArgs[k];
        return s_lastFn;
    }

    const char *CutsceneNativeName(u32 fn) { return NativeName(fn); }
    u32 CutsceneFindNative(const char *name) { return FindNative(name); }

    bool CutsceneSkipScriptRunning(void)
    {
        const u32 sys = System();
        return sys != 0 && Read(sys + SysScript) != 0;
    }

    void CutsceneSkipSetEnabled(bool on)
    {
        s_enabled = on;
        if (!on) { s_engaged = false; s_hold = 0; }
    }

    float CutsceneSkipProgress(void)
    {
        if (s_engaged) return 1.0f;
        return s_hintProgress;
    }

    CutsceneSkipView CutsceneSkipHint(void)
    {
        CutsceneSkipView v;
        v.show = s_hintShow;
        v.engaged = s_hintEngaged;
        v.press = s_hintPress;
        v.progress = s_hintProgress;
        v.skipping = s_viewSkipping;
        v.stop = s_stopKind;
        const u64 at = s_stopAt, now = osGetTime();
        v.stopAgeMs = at == 0 ? ~0u : (u32)std::min<u64>(now - at, 0xFFFFFFF0u);
        v.lines = s_spanLines;
        v.scenes = s_spanScenes;
        v.savedMs = (u32)((u64)s_spanFrames * 1000 / 30);
        v.style = CutsceneSkipLook(GetSettings().uiStyle == UiStyle::Honeycomb, s_tune.style);
        return v;
    }

    bool CutsceneSkipCoverWanted(void) { return s_coverWant; }

    // A demo sequence's per-frame update (its vtable slot 0, through our copy of the vtable; game
    // thread). While a skip runs it is called again in the same frame until the sequence ends or
    // the frame's budget is spent: every step of the sequence still runs, in order, so it ends as
    // an unskipped one does (sounds, music and objects it sets up included); only fewer frames are
    // drawn. "skip tune demoend on" instead reports it finished at once.
    extern "C" u32 CutsceneSequenceUpdate(u32 self)
    {
        typedef u32 (*UpdateFn)(u32);
        const UpdateFn update = (UpdateFn)s_seqOrig;
        if (s_demoEndOn)
        {
            s_demoEnded++;
            return 1;
        }
        u32 r = update(self);
        if (r != 0 || !s_demoBurstOn) return r;
        const u64 start = svcGetSystemTick();
        const u64 budget = s_demoBudgetTicks;
        const u32 max = s_tune.demoMax;
        u32 n = 0;
        while (r == 0 && n < max && svcGetSystemTick() - start < budget)
        {
            r = update(self);
            n++;
        }
        s_demoExtra += n;
        return r;
    }

    static void CutsceneSkipFrameInner(void);
    static CutsceneRules::StuckWatch s_stuck;
    static std::string s_stuckLine;

    std::string CutsceneSkipTakeLog(void)
    {
        std::string line;
        line.swap(s_stuckLine);
        return line;
    }

    // Nothing of the scene has moved for StuckWatch::LimitMs while the skip ran: only the skip is switched off (as B
    // does), with one line for the log. The scene isn't pushed on, and no key is pressed any more.
    static void StuckFrame(u32 sys, bool demo, u64 now)
    {
        CutsceneRules::Mark mark;
        const bool skipping = s_engaged && s_hooked && !demo;
        if (skipping)
        {
            mark.calls = s_nativeCalls;
            mark.script = Read(sys + SysScript);
            mark.message = Read(sys + SysMsgFunc);
            u16 waiting = 0;
            if (mark.script != 0 && Readable(mark.script + ObjWaiting)) std::memcpy(&waiting, (const void *)(mark.script + ObjWaiting), 2);
            mark.wait = waiting != 0 ? Read(mark.script + ObjWaitFunc) : 0;
        }
        if (!s_stuck.Update(skipping, mark, now)) return;
        s_engaged = false;
        s_chainUntil = 0;
        s_appHeld = false;
        s_needRelease = true;
        s_holdStart = 0;
        const char *name = NativeName(s_lastFn);
        s_stuckLine = Utils::Format("skip: nothing moved for %lu s, skip switched off (last call %s %08lX(%ld, %ld, %ld), message %08lX, wait %08lX)",
                                    (unsigned long)(CutsceneRules::StuckWatch::LimitMs / 1000), name != nullptr ? name : "?", (unsigned long)s_lastFn,
                                    (long)s_lastArgs[0], (long)s_lastArgs[1], (long)s_lastArgs[2], (unsigned long)mark.message, (unsigned long)mark.wait);
    }
    // The demo sequence running now (if any), whether to skip through it, and A for its messages.
    static bool DemoFrame(u64 now, bool yHeld, bool running)
    {
        // Not looked for while the field is free to walk (a demo is always called from a script;
        // CallDemo_'s closes the field).
        u32 ev = 0, seq = 0;
        const bool look = s_enabled && (running || !s_field || s_demoKind != DemoNone || s_chainUntil != 0);
        const u8 kind = look ? FindDemo(ev, seq) : (u8)DemoNone;
        if (kind != s_demoKind || ev != s_demoEvent)
        {
            if (kind != DemoNone) s_demos++;
            s_demoKind = kind;
            s_demoEvent = ev;
            s_demoSeq = 0;
            s_demoScanAt = 0;
            s_appHeld = false;
            s_appHoldStart = 0;
        }
        if (seq != 0) s_demoSeq = seq;
        if (kind == DemoNone) return false;
        // A demo outside the field (CallDemo_): the field's hold doesn't run there, so Y is watched
        // here (appDemo only).
        if (kind == DemoApp && s_tune.appDemo && !s_appHeld && s_chainUntil == 0)
        {
            const bool press = GetSettings().cutsceneSkip == 1;
            const bool y = yHeld && !s_needRelease;
            if (!y) s_appHoldStart = 0;
            else if (s_appHoldStart == 0) s_appHoldStart = now;
            const u64 held = s_appHoldStart == 0 ? 0 : now - s_appHoldStart;
            s_hintShow = true;
            s_hintEngaged = false;
            s_hintPress = press;
            s_hintProgress = s_appHoldStart == 0 ? 0.0f : std::min(1.0f, (float)held / (float)s_holdMs);
            if (s_appHoldStart != 0 && (press || held >= s_holdMs))
            {
                s_appHeld = true;
                s_needRelease = true;
                s_engages++;
            }
        }
        // A skip carries on through the demo and into the script after it.
        if (s_chainUntil != 0 || s_appHeld) s_chainUntil = std::max<u64>(s_chainUntil, now + ChainMs);
        const bool want = kind == DemoField ? s_tune.fieldDemo && (s_engaged || s_chainUntil != 0)
                                            : s_tune.appDemo && (s_chainUntil != 0 || s_appHeld);
        if (!want || s_demoSeq == 0 || !s_hooked) return false;
        u32 vt = 0;
        if (!IsSequence(s_demoSeq, vt)) { s_demoSeq = 0; return false; }
        SwapSequence(s_demoSeq, vt);
        if (kind == DemoApp)
        {
            s_hintShow = true;
            s_hintEngaged = true;
            s_hintProgress = 1.0f;
        }
        // A sequence's own messages wait for a button, as the script's do.
        if (s_tune.demoA && (++s_demoPulse & 1) == 0)
            ButtonsPress((u32)Key::A, 1);
        return true;
    }

    void CutsceneSkipFrame(bool field, bool menuState)
    {
        s_frame++;
        s_field = field;
        s_menuState = menuState;
        const u8 mode = GetSettings().cutsceneSkip;
        // Y is the Plaza's own key (join, the invite's "Press the Y Button"), and a skip presses A
        // on every other frame, ends the trade's demo at once and speeds the script up: none of it
        // in Festival Plaza or a link started from it.
#if SD_LINK_SKIP_GUARD
        const bool link = !LinkGuard::AllowCutsceneSkip(OnlineSessionActive());
#else
        const bool link = false;
#endif
        CutsceneSkipSetEnabled(mode != 2 && !link);
        if (link) { s_chainUntil = 0; s_appHeld = false; s_appHoldStart = 0; }
        if (!s_hooked && !s_hookFailed) InstallHook();
        const u64 now = osGetTime();
        const u32 real = CaptureRealHeld();
        const bool yHeld = !link && ((real | ButtonsGameHeld()) & (u32)Key::Y) != 0;
        // B stops a skip that is running: the player wants to watch after all. (The game gets the
        // B too: at most it turns a page of a message.)
        const bool bDown = (real & (u32)Key::B) != 0, tapped = SkipStopTapped();
        if (((bDown && !s_bWasDown) || tapped) && (s_engaged || s_chainUntil != 0 || s_appHeld))
        {
            s_engaged = false;
            s_chainUntil = 0;
            s_appHeld = false;
            s_needRelease = true;
            s_cancels++;
            s_stopKind = CutsceneStopB;
            s_stopAt = now;
        }
        s_bWasDown = bDown;
        CutsceneSkipFrameInner();
        const u32 sys = System();
        const bool running = s_enabled && sys != 0 && Read(sys + SysScript) != 0;
        const bool burst = DemoFrame(now, yHeld, running);
        StuckFrame(sys, burst || s_demoKind != DemoNone, now);
        const bool fast = s_engaged && s_hooked;
        const bool quick = fast || burst;
        static bool s_quick = false;
        if (quick && !s_quick) Fps60EnsurePatch();
        if (quick != s_quick) FastTextSkipInstant(quick);
        s_quick = quick;
        s_fast = fast;
        s_demoBudgetTicks = s_tune.demoMs * (SYSCLOCK_ARM11 / 1000);
        s_demoEndOn = burst && s_tune.demoEnd;
        s_demoBurstOn = burst;
        g_skipStepMul = quick ? s_stepMul : s_forceMul;

        // The cover: up while something is skipped, kept a moment after (the next script of the
        // scene, a map load), lifted if nothing moves for StallMs (the player can see what waits).
        const u32 mark = s_nativeCalls + s_demoExtra + s_answered;
        if (mark != s_progressMark || !quick) { s_progressMark = mark; s_progressAt = now; }
        if (quick) s_coverLastMs = now;
        // Two scripts waiting side by side (the ending: the scene and its credit lines, about three minutes in all)
        // can't be shortened, and both call something every frame: no cover then, the scene is there to see.
        const bool stalled = quick && (now - s_progressAt > StallMs || s_altWaits > 90);
        s_coverWant = s_tune.cover && s_enabled && !stalled
                   && (quick || (s_chainUntil != 0 && now - s_coverLastMs < CoverGraceMs));

        SceneFrame(now, running || s_demoKind != DemoNone, quick);

        // The span the hint counts: from the frame a skip starts until nothing is skipped or
        // chained any more (several scripts and demos of one scene are one span).
        s_viewSkipping = quick;
        const bool span = quick || s_chainUntil != 0 || s_appHeld;
        const Counters c = CountersNow();
        if (span && !s_spanOn)
        {
            s_spanOn = true;
            s_spanChained = s_chained;
            s_sceneBase2 = c;
        }
        if (!span) s_spanOn = false;
        if (s_spanOn)
        {
            const Counters &b = s_sceneBase2;
            s_spanLines = c.answered - b.answered;
            s_spanScenes = 1 + (s_chained - s_spanChained) + (c.demos - b.demos);
            s_spanFrames = (c.waits - b.waits) + (c.pauses - b.pauses) + (c.fades - b.fades) + (c.demo - b.demo);
        }
    }

    // The script opened a screen of the field's menu state (the Poke Finder's camera in its tutorial)
    // and sits there: it calls nothing, waits for nothing and has no message up until the player
    // is done.
    static bool ScreenOverScript(u32 msgFunc, u16 waiting, u64 now)
    {
        if (!s_hooked || !s_menuState || msgFunc != 0 || waiting != 0 || s_nativeCalls != s_idleMark)
        {
            s_idleMark = s_nativeCalls;
            s_idleAt = now;
            return false;
        }
        return now - s_idleAt >= CameraIdleMs;
    }

    static void CutsceneSkipFrameInner(void)
    {
        const u32 sys = System();
        const bool running = s_enabled && sys != 0 && Read(sys + SysScript) != 0;
        const bool yHeld = ((CaptureRealHeld() | ButtonsGameHeld()) & (u32)Key::Y) != 0;
        if (!yHeld) s_needRelease = false;
        if (!running || !s_field)
        {
            const u64 now = osGetTime();
            s_runStart = 0;
            s_idleAt = now;
            s_holdStart = 0;
            s_playingMs = 0;
            s_messages = 0;
            s_lastMsg = 0;
            s_lastNow = now;
            // Also when CallDemo_ closed the field mid-skip: the scene name is no longer FieldRo
            // there, and without this the skip would end at the demo instead of carrying past it.
            if (s_engaged && (s_field || AppDemoEventRunning())) s_chainUntil = now + ChainMs;
            // Not cleared outside the field: a map load between two scripts isn't the field scene
            // either. A battle outlasts the chain, so it never carries over one.
            if (now >= s_chainUntil) s_chainUntil = 0;
            if (s_chainUntil != 0 && (CaptureRealHeld() & (u32)(Key::A | Key::B | Key::X | Key::DPadUp | Key::DPadDown | Key::DPadLeft | Key::DPadRight | Key::CPad))) s_chainUntil = 0;
            s_hintShow = s_chainUntil != 0 && s_field;
            s_hintEngaged = true;
            s_engaged = false;
            s_hold = 0;
            return;
        }
        const u32 msgFunc = Read(sys + SysMsgFunc);
        // ResolveTalkFunc walks FieldRo's native tables (six names, up to 600 entries a table, three
        // checked reads an entry): twice a second at most, not every frame of a message that isn't
        // TalkMsg's or of a script before FieldRo's tables are found.
        static u64 s_resolveAt = 0;
        if ((s_talkFunc == 0 || (msgFunc != 0 && msgFunc != s_talkFunc)) && osGetTime() >= s_resolveAt)
        {
            ResolveTalkFunc();
            s_resolveAt = osGetTime() + 500;
        }
        const u32 obj = Read(sys + SysScript);
        u16 waiting = 0;
        if (obj != 0 && Readable(obj + ObjWaiting)) std::memcpy(&waiting, (const void *)(obj + ObjWaiting), 2);
        const u32 waitFunc = waiting != 0 ? Read(obj + ObjWaitFunc) : 0;
        if (s_histOn) HistAdd(msgFunc != 0 ? msgFunc : waitFunc != 0 ? (waitFunc | 1) : 2);
        const u64 now = osGetTime();
        if (s_runStart == 0) s_runStart = now;
        const bool keyWaitNow = msgFunc == 0 && waitFunc != 0 && (waitFunc == s_keyWaitFunc || waitFunc == s_abWaitFunc);
        if (msgFunc == 0 && !keyWaitNow && s_lastNow != 0) s_playingMs += std::min<u64>(now - s_lastNow, 200);
        if (msgFunc != 0 && s_lastMsg == 0) s_messages++;
        s_lastMsg = msgFunc;
        s_lastNow = now;
        // The player's turn (a choice, a name, "move the Circle Pad"): nothing to skip right now.
        const bool menuUp = s_menuSeen != 0 && s_frame - s_menuSeen < 3;
        // So is a Poke Mart's list: the shop runs with its script still going. And the Finder's camera.
        const bool screenUp = ScreenOverScript(msgFunc, waiting, now);
        const bool playersTurn = ShopUp() || screenUp || (msgFunc != 0 && msgFunc != s_talkFunc) || (waitFunc != 0 && waitFunc == s_padWaitFunc) || menuUp;
        if (!s_engaged && s_chainUntil != 0 && !playersTurn)
        {
            s_chainUntil = 0;
            s_engaged = true;
            s_chained++;
        }
        if (!s_engaged)
        {
            const bool press = GetSettings().cutsceneSkip == 1;
            s_hintPress = press;
            if (playersTurn) { s_holdStart = 0; s_hintShow = false; s_hintProgress = 0.0f; return; }
            const bool y = yHeld && !s_needRelease;
            if (!y) s_holdStart = 0;
            else if (s_holdStart == 0) s_holdStart = now;
            const u64 held = s_holdStart == 0 ? 0 : now - s_holdStart;
            s_hintProgress = s_holdStart == 0 ? 0.0f : std::min(1.0f, (float)held / (float)s_holdMs);
            s_hintEngaged = false;
            s_hintShow = s_holdStart != 0 || s_playingMs >= HintAfterMs || s_messages >= HintAfterMessages;
            if (s_holdStart != 0 && (press || held >= s_holdMs))
            {
                s_engaged = true;
                s_engages++;
                s_holdStart = 0;
                s_needRelease = true;
                s_hintEngaged = true;
                s_hintProgress = 1.0f;
            }
            return;
        }
        s_hintShow = true;
        s_hintEngaged = true;
        s_hintProgress = 1.0f;
        // A message that isn't a plain talk window (a yes/no or a list): the player answers it.
        if (ShopUp() || screenUp || (msgFunc != 0 && msgFunc != s_talkFunc) || menuUp)
        {
            s_engaged = false;
            s_choiceStops++;
            s_hintShow = false;
            s_stopKind = CutsceneStopTurn;
            s_stopAt = now;
            return;
        }
        // The script waits for the player to move (a "use the Circle Pad" moment): theirs to do.
        if (waitFunc != 0 && waitFunc == s_padWaitFunc)
        {
            s_engaged = false;
            s_inputStops++;
            s_hintShow = false;
            s_stopKind = CutsceneStopTurn;
            s_stopAt = now;
            return;
        }
        // A plain message, or the key wait that keeps the last one open: A on every other frame,
        // the way a player taps through (the game speeds the text up while A is down and takes
        // the next press as "continue").
        const bool keyWait = msgFunc == 0 && waitFunc != 0 && (waitFunc == s_keyWaitFunc || waitFunc == s_abWaitFunc);
        if ((msgFunc != 0 || keyWait) && (++s_pulse & 1) == 0)
        {
            ButtonsPress((u32)Key::A, 1);
            s_answered++;
        }
    }

    std::string CutsceneSkipCommand(const std::string &args)
    {
        if (args == "stats" || args == "stats clear")
        {
            // One line per scene since the last clear (the last 16), stock or skipped, then the one
            // still open. Play a scene once without Y and once with it, then compare.
            if (args == "stats clear")
            {
                s_statCount = 0;
                s_scene.open = false;
                return "skip stats: cleared";
            }
            std::string out;
            const u32 first = s_statCount > 16 ? s_statCount - 16 : 0;
            for (u32 k = first; k < s_statCount; k++)
                out += (out.empty() ? "" : "\n") + StatLine(s_stats[k % 16], false);
            if (s_scene.open) out += (out.empty() ? "" : "\n") + StatLine(s_scene, true);
            return out.empty() ? "skip stats: no scene yet" : out;
        }
        if (args == "demo")
            return Utils::Format("skip demo: %s, event %08lX, sequence %08lX (vtable %08lX, update %08lX), field step %08lX; burst %s, demos %lu, swaps %lu, extra updates %lu, ended early %lu",
                                 s_demoKind == DemoField ? "field (CallFieldDemoEvent_)" : s_demoKind == DemoApp ? "app (CallDemo_)" : "none",
                                 (unsigned long)s_demoEvent, (unsigned long)s_demoSeq, (unsigned long)s_seqVtable, (unsigned long)s_seqOrig,
                                 (unsigned long)s_fieldDemoStep, s_demoBurstOn ? "on" : "off", (unsigned long)s_demos, (unsigned long)s_demoSwaps,
                                 (unsigned long)s_demoExtra, (unsigned long)s_demoEnded);
        if (args == "tune" || args.rfind("tune ", 0) == 0)
        {
            // "skip tune <name> on|off" or "skip tune <name> <number>"; "skip tune" lists them.
            const size_t sp = args.find(' ', 5);
            const std::string name = args.size() > 5 ? args.substr(5, sp == std::string::npos ? std::string::npos : sp - 5) : "";
            const std::string value = sp == std::string::npos ? "" : args.substr(sp + 1);
            const bool on = value == "on" || value == "1";
            const long n = std::atol(value.c_str());
            bool *flag = name == "fielddemo" ? &s_tune.fieldDemo : name == "appdemo" ? &s_tune.appDemo
                       : name == "demoend" ? &s_tune.demoEnd : name == "demoa" ? &s_tune.demoA
                       : name == "zerowait" ? &s_tune.zeroWait : name == "cover" ? &s_tune.cover : nullptr;
            if (flag != nullptr) { if (!value.empty()) *flag = on; }
            else if (name == "demoms" && n >= 1 && n <= 30) s_tune.demoMs = (u32)n;
            else if (name == "demomax" && n >= 1 && n <= 120) s_tune.demoMax = (u32)n;
            else if (name == "hold" && n >= 100 && n <= 2000) s_holdMs = (u64)n;
            else if (name == "style" && (value == "d" || value == "e" || value == "ui")) s_tune.style = value == "ui" ? -1 : value == "e" ? 1 : 0;
            else if (!name.empty()) return "skip tune: unknown or out of range: " + args.substr(5);
            return Utils::Format("skip tune: fielddemo %s, appdemo %s, demoend %s, demoa %s, zerowait %s, cover %s, demoms %lu, demomax %lu, hold %lu, style %s",
                                 s_tune.fieldDemo ? "on" : "off", s_tune.appDemo ? "on" : "off", s_tune.demoEnd ? "on" : "off",
                                 s_tune.demoA ? "on" : "off", s_tune.zeroWait ? "on" : "off", s_tune.cover ? "on" : "off",
                                 (unsigned long)s_tune.demoMs, (unsigned long)s_tune.demoMax, (unsigned long)s_holdMs, s_tune.style < 0 ? "ui" : s_tune.style == 1 ? "e" : "d");
        }
        if (args == "test")
        {
            s_engaged = true;
            s_engages++;
        }
        else if (args == "off")
            s_engaged = false;
        else if (args == "find")
            ResolveTalkFunc();
        else if (args == "hist on" || args == "hist clear")
        {
            std::memset(s_hist, 0, sizeof(s_hist));
            s_histOn = true;
        }
        else if (args == "log on" || args == "log clear")
        {
            s_logQuiet = false;
            std::memset(s_counts, 0, sizeof(s_counts));
            std::memset(s_ring, 0, sizeof(s_ring));
            s_ringPos = 0;
            s_logOn = true;
        }
        else if (args == "log quiet")
        {
            std::memset(s_counts, 0, sizeof(s_counts));
            std::memset(s_ring, 0, sizeof(s_ring));
            s_ringPos = 0;
            s_logOn = s_logQuiet = true;
        }
        else if (args == "log off")
            s_logOn = false;
        else if (args.compare(0, 7, "nameof ") == 0)
        {
            // Research: a native's name from any {name pointer, function} pair in 0x6A0000-0x900000.
            const u32 fn = (u32)std::strtoul(args.c_str() + 7, nullptr, 16);
            std::string out = Utils::Format("skip nameof %08lX:", (unsigned long)fn);
            u32 hits = 0;
            for (u32 a = 0x00600000; a < 0x00900000 && hits < 8; a += 4)
            {
                if ((a & 0xFFF) == 0 && !Readable(a)) { a += 0xFFC; continue; }
                if (*(const u32 *)a != fn) continue;
                const u32 nm = Read(a - 4);
                char name[40] = {};
                if (Readable(nm)) for (int k = 0; k < 39; k++) { const char c = *(const char *)(nm + k); if (c < 32 || c > 126) break; name[k] = c; }
                out += Utils::Format(" [%08lX prev %08lX '%s']", (unsigned long)a, (unsigned long)nm, name);
                hits++;
            }
            return out;
        }
        else if (args == "amx")
        {
            // Research: the last script's own native table (Pawn AMX: header +0x24 natives,
            // +0x28 libraries, +0x0A entry size; entries {address, name offset}), appended to
            // /usum-amx.txt. Names natives the FieldRo registry doesn't list.
            const u32 amx = s_lastAmx;
            const u32 base = amx ? Read(amx) : 0;
            if (!Readable(base) || (Read(base + 4) & 0xFFFF) != 0xF1E0)
                return Utils::Format("skip amx: amx %08lX base %08lX words %08lX %08lX", (unsigned long)amx, (unsigned long)base, (unsigned long)Read(base), (unsigned long)Read(base + 4));
            const u32 defsize = (Read(base + 8) >> 16) & 0xFFFF;
            const u32 nat = base + Read(base + 0x24), lib = base + Read(base + 0x28);
            File file;
            if (File::Open(file, "/usum-amx.txt", File::WRITE | File::CREATE | File::APPEND) != File::SUCCESS)
                return "skip amx: could not write /usum-amx.txt";
            u32 n = 0;
            for (u32 e = nat; defsize >= 8 && e + defsize <= lib && n < 600; e += defsize, n++)
            {
                const u32 nameAt = base + Read(e + 4);
                char name[40] = {};
                if (Readable(nameAt)) std::strncpy(name, (const char *)nameAt, sizeof(name) - 1);
                file.WriteLine(Utils::Format("%08lX %s", (unsigned long)Read(e), name));
            }
            file.Close();
            return Utils::Format("skip amx: %lu natives (defsize %lu) from amx %08lX base %08lX", (unsigned long)n, (unsigned long)defsize, (unsigned long)amx, (unsigned long)base);
        }
        else if (args == "natives")
        {
            // Research: every FieldRo native by name and address, to /usum-natives.txt.
            File file;
            if (File::Open(file, "/usum-natives.txt", File::WRITE | File::CREATE | File::TRUNCATE) != File::SUCCESS)
                return "skip natives: could not write /usum-natives.txt";
            u32 count = 0;
            for (u32 stub : NativeStubs)
            {
                if (Read(stub) != 0xE51FF004) continue;
                const u32 getter = Read(stub + 4);
                const u32 op = Read(getter);
                if ((op & 0xFFFFF000) != 0xE59F0000) continue;
                const u32 table = Read(getter + 8 + (op & 0xFFF));
                file.WriteLine(Utils::Format("table %08lX (stub %08lX)", (unsigned long)table, (unsigned long)stub));
                for (u32 e = table, n = 0; e != 0 && n < 600; e += 8, n++)
                {
                    const u32 entryName = Read(e);
                    if (entryName == 0 || !Readable(entryName)) break;
                    char name[48] = {};
                    std::strncpy(name, (const char *)entryName, sizeof(name) - 1);
                    file.WriteLine(Utils::Format("%08lX %s", (unsigned long)Read(e + 4), name));
                    count++;
                }
            }
            file.Close();
            return Utils::Format("skip natives: %lu written to /usum-natives.txt", (unsigned long)count);
        }
        else if (args == "items")
        {
            u32 a = s_itemAmx;
            const u32 offs[] = { 0x44, 0x94, 0x30, 0x7C };
            u32 user = (a != 0 && Readable(a + 0x44)) ? Read(a + 0x44) : 0;
            for (u32 o : offs) a = (a != 0 && Readable(a + o)) ? Read(a + o) : 0;
            const u32 gm = Read(0x6A59C4);
            std::string out = Utils::Format("skip items: amx user %08lX, GameManager %08lX, script system %08lX", (unsigned long)user, (unsigned long)gm, (unsigned long)System());
            if (a == 0 && gm != 0)
            {
                a = gm;
                for (u32 i = 2; i < 4; i++) a = (a != 0 && Readable(a + offs[i])) ? Read(a + offs[i]) : 0;   // the AMX's +0x44 + 0x94 is the GameManager
                out += " (from the GameManager)";
            }
            if (a == 0)
            {
                // Scan the heap for Field::FieldItemActor objects (vtable 0x7B5334 in FieldRo).
                u32 found = 0;
                for (u32 p = 0x30000000; p < 0x38000000 && found < 24; p += 0x1000)
                {
                    if (!Readable(p) || !Readable(p + 0xFFC)) continue;
                    for (u32 q = p; q < p + 0x1000; q += 4)
                        if (*(const u32 *)q == 0x7B5334 && found < 24)
                        {
                            found++;
                            out += Utils::Format("\nactor %08lX alive %u:", (unsigned long)q, (unsigned)*(const u8 *)(q + 0x10));
                            for (u32 k = 0; k < 0x40; k += 4) out += Utils::Format(" %08lX", (unsigned long)Read(q + k));
                            const u32 data = Read(q + 0x20);
                            if (data != 0 && Readable(data) && Readable(data + 0x3C))
                            {
                                out += Utils::Format("\n  data %08lX:", (unsigned long)data);
                                for (u32 k = 0; k < 0x40; k += 4) out += Utils::Format(" %08lX", (unsigned long)Read(data + k));
                            }
                        }
                }
                return out + Utils::Format("\n%lu item actors", (unsigned long)found);
            }
            out += Utils::Format("\nmanager %08lX", (unsigned long)a);
            for (u32 base : { 0x43Cu, 0x140u })
                for (u32 i = 0; i < (base == 0x43C ? 16u : 24u); i++)
                {
                    const u32 actor = Read(a + base + i * 4);
                    if (actor == 0 || !Readable(actor + 0x20)) continue;
                    const u32 data = Read(actor + 0x20);
                    out += Utils::Format("\n%03lX[%lu] actor %08lX alive %u data %08lX:", (unsigned long)base, (unsigned long)i,
                                         (unsigned long)actor, (unsigned)*(const u8 *)(actor + 0x10), (unsigned long)data);
                    if (data != 0 && Readable(data) && Readable(data + 0x3C))
                        for (u32 k = 0; k < 0x40; k += 4) out += Utils::Format(" %08lX", (unsigned long)Read(data + k));
                }
            return out;
        }
        else if (args == "log" || args == "calls" || args == "tail")
        {
            std::string out = Utils::Format("skip log (hook %s, frame %lu):", s_hooked ? "on" : s_hookFailed ? "FAILED" : "pending", (unsigned long)s_frame);
            if (args == "calls")
            {
                for (const auto &e : s_counts)
                    if (e.fn != 0)
                    {
                        const char *nm = NativeName(e.fn);
                        out += Utils::Format("\n %08lX %s x%lu", (unsigned long)e.fn, nm ? nm : "?", (unsigned long)e.calls);
                    }
                return out;
            }
            const u32 end = s_ringPos;
            if (args == "log")
            {
                File file;
                if (File::Open(file, "/usum-skiplog.txt", File::WRITE | File::CREATE | File::TRUNCATE) != File::SUCCESS)
                    return out + " (could not write /usum-skiplog.txt)";
                for (u32 k = end > RingSize ? end - RingSize : 0; k < end; k++)
                {
                    const CallEntry &c = s_ring[k % RingSize];
                    const char *nm = NativeName(c.fn);
                    file.WriteLine(Utils::Format("f%lu %08lX %05lX %08lX %s (%ld, %ld, %ld, %ld)", (unsigned long)c.frame, (unsigned long)c.amx,
                                                 (unsigned long)c.cip, (unsigned long)c.fn, nm ? nm : "?", (long)c.a[0], (long)c.a[1], (long)c.a[2], (long)c.a[3]));
                }
                file.Close();
                return out + Utils::Format(" %lu calls written to /usum-skiplog.txt", (unsigned long)(end > RingSize ? RingSize : end));
            }
            for (u32 k = end > 48 ? end - 48 : 0; k < end; k++)
            {
                const CallEntry &c = s_ring[k % RingSize];
                const char *nm = NativeName(c.fn);
                out += Utils::Format("\n f%lu %08lX %s (%ld, %ld, %ld, %ld)", (unsigned long)c.frame, (unsigned long)c.fn, nm ? nm : "?",
                                     (long)c.a[0], (long)c.a[1], (long)c.a[2], (long)c.a[3]);
            }
            return out;
        }
        else if (args.rfind("force ", 0) == 0)   // debug: step multiplier outside a skip
        {
            s_forceMul = (float)std::atof(args.c_str() + 6);
            Fps60EnsurePatch();
        }
        else if (args == "dbg")
            return Utils::Format("skip dbg: update calls %lu, last r %ld err %lu waiting %lu count %lu pauseAmx %08lX obj %08lX, natives in bursts %lu, saved %lu, own sleeps %lu",
                                 (unsigned long)s_dbgCalls, (long)(s32)s_dbgFirstR, (unsigned long)s_dbgErr, (unsigned long)s_dbgWait, (unsigned long)s_dbgCount,
                                 (unsigned long)s_dbgPause, (unsigned long)s_dbgObj, (unsigned long)s_dbgBurstNatives, (unsigned long)s_pauseFramesSaved, (unsigned long)s_ownSleeps);
        else if (args.rfind("burst ", 0) == 0)
        {
            const int b = std::atoi(args.c_str() + 6);
            if (b >= 1 && b <= 128) s_pauseBurst = (u32)b;
        }
        else if (args.rfind("mul ", 0) == 0)
        {
            const float m = (float)std::atof(args.c_str() + 4);
            if (m >= 1.0f && m <= 16.0f) s_stepMul = m;
        }
        else if (args == "hist off")
            s_histOn = false;
        else if (args == "hist")
        {
            std::string out = "skip hist (frames by msg func / wait func|1 / 2 = running):";
            for (const auto &e : s_hist)
                if (e.key != 0) out += Utils::Format(" %08lX=%lu", (unsigned long)e.key, (unsigned long)e.frames);
            return out;
        }
        const u32 sys = System();
        const u32 obj = sys ? Read(sys + SysScript) : 0;
        u16 waiting = 0;
        if (obj != 0 && Readable(obj + ObjWaiting)) std::memcpy(&waiting, (const void *)(obj + ObjWaiting), 2);
        return Utils::Format("skip: %s%s, script %s, msg func %08lX (talk %08lX from %08lX), wait %08lX%s (key %08lX), hold %lu; engaged %lu, A %lu, choice stops %lu, pad stops %lu, chained %lu; step x%.1f, waits cut %lu (%lu frames), pauses %lu (%lu frames saved, burst %lu); B stops %lu, cover %s, demo %s",
                             s_enabled ? "on" : "off", s_engaged ? " (engaged)" : "", CutsceneSkipScriptRunning() ? "running" : "none",
                             (unsigned long)(sys ? Read(sys + SysMsgFunc) : 0), (unsigned long)s_talkFunc, (unsigned long)s_talkFuncFrom,
                             (unsigned long)(obj ? Read(obj + ObjWaitFunc) : 0), waiting ? " waiting" : "", (unsigned long)s_keyWaitFunc,
                             (unsigned long)(s_holdStart ? osGetTime() - s_holdStart : 0), (unsigned long)s_engages, (unsigned long)s_answered, (unsigned long)s_choiceStops, (unsigned long)s_inputStops, (unsigned long)s_chained,
                             (double)s_stepMul, (unsigned long)s_waitCut, (unsigned long)s_waitFramesCut,
                             (unsigned long)s_pauseRuns, (unsigned long)s_pauseFramesSaved, (unsigned long)s_pauseBurst,
                             (unsigned long)s_cancels, s_coverWant ? "up" : "down", s_demoBurstOn ? "skipping" : s_demoKind != DemoNone ? "playing" : "none");
    }
}
