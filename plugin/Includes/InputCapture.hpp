#pragma once

// Input capture for plugin-owned menus: while a menu is open, the keys it uses
// (and optionally the circle pad and touch) are removed from what the game's
// pad and touch readers return. This header holds the pure masking logic, with
// no CTRPF dependency, so tests/ can build it on the PC.

#ifdef __3DS__
#include <3ds/types.h>
#else
#include <cstdint>
typedef uint8_t  u8;
typedef uint16_t u16;
typedef uint32_t u32;
typedef int16_t  s16;
typedef int32_t  s32;
#endif

namespace OneScreen
{
    // A capture request is one word of HID key bits, so the hooks can read it
    // with a single load. The circle pad direction bits stand for the stick and
    // the touchpad bit for touch (same values as CTRPF's Key::CPad / Key::Touchpad).
    const u32 CaptureStickBits = 0xF0000000;
    const u32 CaptureTouchBit  = 1u << 20;

    // Who began the request. There is one request for every screen, so a screen that
    // ended "its" capture also ended the one another screen had begun since. A screen that can be up
    // together with another one names itself, and its End then leaves the other's request alone.
    // CaptureAnyone (no name given) begins and ends as before.
    enum CaptureOwner : u32 { CaptureAnyone = 0, CaptureOnlineFlow, CaptureOnlinePlaza };

    // Whether `owner`'s End ends a request begun by `holder`. A request put back by the screens that
    // borrow it (Actions, PhotoMode) has no name, and anyone's End ends it.
    inline bool CaptureEndEnds(u32 holder, u32 owner)
    {
        return owner == CaptureAnyone || holder == CaptureAnyone || holder == owner;
    }

    // One pad sample as the game's reader at 0x282548 writes it.
    struct PadSample
    {
        u32 held;
        u32 pressed;
        u32 released;
        s16 stickX;
        s16 stickY;
    };

    // One touch sample as the game's reader at 0x2826F0 writes it.
    struct TouchSample
    {
        u16 x;
        u16 y;
        u8  touching;
        u8  pad[3];
    };

    // Kept by the pad hook between reads. `suppressed` holds keys that were
    // captured and still held when capture ended: they stay hidden until a
    // read shows them released, so the game never sees a fresh press.
    struct PadCaptureState
    {
        u32 applied = 0;
        u32 suppressed = 0;
    };

    struct TouchCaptureState
    {
        bool applied = false;
        bool suppressed = false;
    };

    // A part of the touch screen (its px).
    struct TouchArea { u16 x, y, w, h; };

    struct TouchAreaState
    {
        bool touching = false;
        bool hidden = false;    // the touch going on began outside
    };

    // While `area` is given, a touch that begins outside it is hidden until it is lifted; one that began inside goes on
    // wherever it moves. Call it on every read (null: no limit), so a touch going on when the limit comes stays seen.
    void LimitTouchSamples(TouchAreaState &state, const TouchArea *area, TouchSample *samples, s32 count);

    // Ends the hiding of `keys` held when they left the request: from the next read the game
    // sees them as held (no new press edge for a key held throughout). For walking keys after a
    // plugin menu closes (the X menu's B): a direction still held then went on being hidden
    // until it was let go. Call before MaskPadSamples.
    void LetGoPadKeys(PadCaptureState &state, u32 keys);

    // Applies `request` to the `count` samples of one read, in place.
    void MaskPadSamples(PadCaptureState &state, u32 request, PadSample *samples, s32 count);
    void MaskTouchSamples(TouchCaptureState &state, u32 request, TouchSample *samples, s32 count);
}
