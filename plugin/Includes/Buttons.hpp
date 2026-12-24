#pragma once

#include <string>

#include <3ds/types.h>

namespace OneScreen
{
    // Button presses injected into the game's pad reader, for testing without a
    // controller. Uses the HID key bits (A = 1, B = 2, Select = 4, Start = 8, ...).

    // Hooks the game's pad sample reader at `padReadAddress`.
    bool StartButtons(u32 padReadAddress, std::string &report);

    // Per-frame countdown for timed presses, from the plugin thread.
    void ButtonsUpdate(void);

    // Holds `keys` for `frames` frames (0 = until released).
    void ButtonsPress(u32 keys, u32 frames);
    void ButtonsRelease(u32 keys);

    // Holds the circle pad at (x, y) for `frames` frames. Up is +y; full tilt
    // is about 156 each way.
    void ButtonsStick(s32 x, s32 y, u32 frames);

    // Parses a key name ("a", "start", "up", "zl", ...); 0 if unknown.
    u32 ButtonFromName(const std::string &name);

    std::string ButtonsStatus(void);
    void ButtonsRealPress(u32 key, u32 delayReads, u32 holdReads);
    std::string ButtonsPadLog(void);
    void ButtonsDeferSet(bool on);

    // Keys held in the game's latest pad read: real input plus anything
    // injected, after capture. Used to follow what the game itself reacts to.
    u32 ButtonsGameHeld(void);
    // The circle pad (about -156..156 each way) in the game's latest pad read, injected moves included.
    void ButtonsGameStick(s16 &x, s16 &y);
    u32 ButtonsXPresses(void);   // X presses the game has seen so far (counter)
    u32 ButtonsAPresses(void);   // A presses, the same

    // Input capture for plugin menus: while begun, the game's pad and touch
    // readers no longer see `keys`, the circle pad (zeroed, direction bits
    // cleared) and/or touch. Injected test input is captured the same way.
    // Calling Begin again replaces the set. A key still held when it leaves
    // the set stays hidden until it is released, so the game never sees a
    // fresh press of it; touch likewise until lifted.
    // `owner` (CaptureOwner, InputCapture.hpp): an End with a name leaves another screen's request
    // alone; without one, both do what they always did.
    void InputCaptureBegin(u32 keys, bool captureStick, bool captureTouch, u32 owner = 0);
    void InputCaptureEnd(u32 owner = 0);
    // Ends capture, and `keys` still held are not hidden until released (LetGoPadKeys): for
    // walking keys once a menu closes. The next Begin or End ends the exception.
    void InputCaptureEndLetGo(u32 keys);

    // A screen over whatever else is up (the Stars menu: over a battle, the X menu, the other HD
    // screens). Until it closes, the game sees no input and every other screen reads no presses,
    // held keys, stick or touch (they read the pad behind its back: a menu under it moved and chose
    // too); what they ask to capture meanwhile is kept and stands once it closes.
    // Its own reads go inside an InputModalScope. The frame that closes it is still its own.
    void InputModalOpen(void);
    void InputModalClose(void);
    bool InputModalBlocks(void);    // true for a caller outside the scope while it is open
    struct InputModalScope { InputModalScope(); ~InputModalScope(); };

    // The current request as one word: keys, plus CaptureStickBits and
    // CaptureTouchBit (InputCapture.hpp). Read by the touch hook.
    u32 InputCaptureRequest(void);

    // Real input for plugin menus while captured: the game's latest pad read
    // before masking, so injected `press`/`stick` commands drive menus too.
    // Pressed is the edge since the previous ButtonsUpdate. These follow the
    // game's own reads; if the game stops reading the pad they go stale, and
    // Controller (CTRPF, reads HID directly) is the fallback.
    u32 CaptureRealHeld(void);
    u32 CaptureRealPressed(void);
    void CaptureRealStick(s32 &x, s32 &y);

    // A combo the plugin takes for itself (pc_key): the pad hook counts each
    // time all of `keys` become held together, and hides those keys from the
    // game from then until each is released. 0 turns it off. The count only
    // grows; compare it with the last value seen.
    void ButtonsSetPhotoCombo(u32 keys);
    u32 ButtonsPhotoComboHits(void);
    // Reads counted by the photo combo path; verifies capture before freezing.
    u32 ButtonsPhotoComboReads(void);
    void ButtonsSetSaveCombo(u32 keys);
    u32 ButtonsSaveComboHits(void);
    // Keys the plugin acts on itself for now (Rotom's badge: Up), hidden from the game like a combo's.
    void ButtonsSetTalkKey(u32 keys);
    // The same for a HD page that uses a key itself (the Pokedex entry: R). CaptureRealHeld still has it.
    void ButtonsSetPageKey(u32 keys);
    void ButtonsSetCombo(u32 keys);
    u32 ButtonsComboHits(void);

    // Keys held by the action layer (Actions.hpp), 0 = none. Applied after
    // capture, so an action can press keys while the player's are captured.
    void ButtonsActionSet(u32 keys);
}
