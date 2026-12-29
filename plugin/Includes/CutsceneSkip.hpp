#pragma once
#include <3ds/types.h>

#include <string>

namespace OneScreen
{
    // Cut-scene skip (owner, 13 Dec: "hold a button to skip the whole cutscene"; it has to work
    // in the game's own logic, not by running the emulator faster).
    // While a field script runs, holding Y for about half a second engages the skip until the
    // script ends. Engaged, it answers each plain message the moment the game can take it (the
    // script runs every step it would anyway, so flags, items and warps come out the same), and
    // it lets go at any choice (yes/no, list) so the player picks.
    // Every plugin frame; `field` is false outside the field scene (battles, menus' own scenes).
    void CutsceneSkipFrame(bool field, bool menuState);
    // A line for the log since the last call (the skip let go of a scene that no longer moved), else empty.
    std::string CutsceneSkipTakeLog(void);
    // 0..1 while Y is held before the skip engages (for the ring), 1 while engaged, 0 otherwise.
    float CutsceneSkipProgress(void);
    bool CutsceneSkipScriptRunning(void);
    // The last script native called (its address, 0 if none yet) and its first three arguments.
    u32 CutsceneLastNative(s32 args[3]);
    // A FieldRo native's name, or nullptr.
    const char *CutsceneNativeName(u32 fn);
    // A FieldRo native's address by name, or 0.
    u32 CutsceneFindNative(const char *name);
    // What the on-screen hint shows (Screens/SkipHint.cpp, drawing thread).
    struct CutsceneSkipView
    {
        bool show = false, engaged = false, press = false;
        float progress = 0.0f;
        // The overhauled hint: something is being skipped this frame (a script engaged
        // or a demo burst), not just a chain waiting for the next script.
        bool skipping = false;
        // How the last skip ended early: StopNone, StopB (the player pressed B) or StopTurn (a
        // choice or the Circle Pad: the player's turn), and how long ago (ms; ~0u: never).
        u8 stop = 0;
        u32 stopAgeMs = ~0u;
        // The current (or last) skipped span: messages answered, scenes (scripts and demos) it went
        // through, and the frames it didn't have to play, as milliseconds at 30 frames a second.
        u32 lines = 0, scenes = 0, savedMs = 0;
        // The look: 0 D "Alola Edge", 1 E "Hau'oli Honeycomb" (CutsceneSkipLook).
        u8 style = 0;
    };
    // The hint and cover's look: Honeycomb's own with the UI Style Honeycomb, else Alola Edge's (Classic too).
    // `typed`: "skip tune style d|e" (0 or 1) overrides it once typed, -1 until then.
    inline u8 CutsceneSkipLook(bool honeycomb, int typed) { return typed >= 0 ? (u8)typed : honeycomb ? 1 : 0; }
    enum : u8 { CutsceneStopNone = 0, CutsceneStopB = 1, CutsceneStopTurn = 2 };
    CutsceneSkipView CutsceneSkipHint(void);
    void CutsceneSkipSetEnabled(bool on);
    // Harness: "skip" (status), "skip test" (engage now, as if Y had been held), "skip off".
    std::string CutsceneSkipCommand(const std::string &args);
}
