#pragma once
// Stars Deluxe HD overlay: display lists.
//
// When the host emulator says it draws the plugin's UI (HostDraws), a Layer does
// not rasterise into its 400x240 buffer. Its Canvas records what was drawn
// (rectangles, lines, text as strings, images by address) into a slot of one
// fixed block of plugin memory. The host finds the block by its magic, reads the
// slots that are being presented, and draws them at the display's resolution.
// The plugin stays the owner of layout, logic and input; only the pixels move.
//
// Everything is little-endian. Coordinates are s16 in 1/8 screen pixel, in the
// top screen's 400x240 space. Colours are r | g<<8 | b<<16 | a<<24.
// Bump Version on any layout change; the host side is emulator/stars-deluxe.patch
// (jni/native.cpp starsOverlayBlock, overlay/StarsOverlayView.kt).
#include <cstdint>
#include <string>

namespace OneScreen
{
namespace UI
{
    struct Rect;
    struct Color;
    struct ImageView;

    namespace Record
    {
        constexpr uint32_t Version = 3;
        constexpr uint32_t Slots = 8;
        constexpr uint32_t SlotBytes = 32768;   // party or bag: 6-10 KB of commands; a full PC box: 15 KB
        constexpr uint32_t SlotHeader = 24;
        constexpr uint32_t BlockHeader = 32;

        // Every command starts with: u8 op, u8 size in 4-byte words, then 2 bytes of op data.
        enum Op : uint8_t
        {
            OpFillRect = 1,   // s16 radius | x y | w h | colour                       (16 bytes)
            OpStrokeRect = 2, // s16 radius | x y | w h | colour | s16 thickness, pad  (20)
            OpLine = 3,       // s16 width  | x0 y0 | x1 y1 | colour                   (16)
            OpTriangle = 4,   // pad        | ax ay | bx by | cx cy | colour           (20)
            OpText = 5,       // u8 font, u8 length | x y | w h | colour | outline | utf-8, padded
            OpImage = 6,      // u8 format, u8 flags | dst x y | dst w h | src x y (px) | src w h (px)
                              //   | u32 address | u16 width, u16 height | u16 stride, pad | tint   (36)
            OpClip = 7,       // radius u8 pad | x y | w h (radius > 0: rounded)          (12)
            OpStrips = 8,     // u8 columns?, u8 count | x y | w h (of the first) | count colours
                              //   equal rectangles side by side (columns) or stacked (rows):
                              //   how gradients and bars arrive, 4 bytes each instead of 16
            OpFont = 10,      // pad | u32 address of a FontInfo (UI/GameAssets.hpp)   (8)
                              //   at the start of every list once the game font is loaded: the
                              //   host draws game-font text with those glyphs, in HD
            OpShadow = 11,    // s16 radius | x y | w h                              (12)
                              //   a soft drop shadow under a panel, drawn by the host before
                              //   the layer (outside its clip)
            OpGradient = 12,  // s16 radius | x y | w h | top | mid | bottom colours   (24)
                              //   a rounded rect with a vertical three-stop gradient, drawn
                              //   smooth and anti-aliased by the host
            OpArt = 13,       // u16 art id | x y | w h | u32 flags | u32 pad              (20)
                              //   a whole scene the host draws itself at display resolution
                              //   (ArtTitle: the Stars Deluxe title screen, over the full
                              //   16:9 screen); flags ArtLeaving: play the exit motion
            OpPath = 15,      // u16 point count | colour | count x (x y)                 (8 + 4n)
                              //   a closed polygon filled smooth and anti-aliased by the host
                              //   (flower and leaf art, icons): one shape, no seams
            OpScale = 14,     // u16 scale x1000 | pivot x y | pad                       (12)
                              //   the whole layer drawn scaled around the pivot (screen
                              //   coordinates): the battle HUD's "small" size. First in a
                              //   list; hosts that don't know it draw at normal size.
            OpAsset = 16,     // u8 mode (1: 3-slice in width), u8 name length | x y | w h | colour
                              //   (alpha = opacity) | u16 inset left, u16 inset right (PNG px) | name
                              //   a pre-rendered panel or plate the host carries (assets/ui/NAME.png),
                              //   stretched to the rect, or its end caps kept (Style D, UI/Design)
            OpText2 = 17,     // u8 flags (Font left/right/fit, 1: italic), u8 length | x, baseline y |
                              //   box w (0: starts at x), font size | colour | outline colour | u8
                              //   weight/10, rim x10, drop x10, letter-spacing x10 (1080p px) | utf-8
                              //   text as the mockups' CSS sets it on Nunito (UI/Design)
            OpWide = 18,      // header only: the list may draw across the whole 16:9 picture; only
                              //   the layer's top and bottom clip it (1080p design grid, UI/Design)
            // 16 is OpAsset's; this is the next free number.
            OpSlice = 19,     // u8 alpha, u8 name length | x y | w h | src x y w h (png px, u16)
                              //   | name (utf-8, padded)                                 (20 + name)
                              //   a UI-only PNG the host bundles (its assets' stars-ui/<name>.png,
                              //   from plugin/art/ui): the battle D slices. Drawn
                              //   src-over, filtered, at `alpha` (255 = opaque); a host that
                              //   doesn't know the op or the name skips it. Only sent when the
                              //   host sets HostSlices (the plugin draws its kit look otherwise).
            OpTag = 9,        // u16 id | u16 duration ms, u8 kind, u8 extra           (8)
                              //   kind 1 (HP fill): + s16 track width | pad | 3 colours   (24)
                              //     the host colours the moving fill by its share of the track
                              //   kind 2 (number): the next text's first number counts to
                              //     its new value instead of jumping
                              //   names the next element across lists: when a later list puts
                              //   the same id somewhere else, the host moves it there over
                              //   `duration` (a cursor glides, a bar drains)
        };
        enum Font : uint8_t { FontSystem = 0, FontGame = 1, FontMask = 0x0F,
                              // Alignment of the run in its box, for when the host's font cannot
                              // be stretched to the measured width: 0 centre, 0x10 left, 0x20 right.
                              FontLeft = 0x10, FontRight = 0x20,
                              // The run must stay inside its box (a type name in its plate):
                              // the host shrinks it to the recorded width.
                              FontFit = 0x40,
                              FontReveal = 0x80 };   // flag: the host types this text out
        enum Art : uint16_t { ArtTitle = 1 };
        // ArtCard: the title scene as a logo card (no prompt, footer or title music): the opening
        // movie's game logo moment.
        // ArtSetup: the first-time setup is up, its Next button lies where the host draws the app's version number: none meanwhile.
        enum ArtFlags : uint32_t { ArtLeaving = 1, ArtMenu = 2, ArtCard = 4, ArtSetup = 8 };
        enum ImageFlags : uint8_t { ImageBilinear = 1, ImageRotate = 2 };
        enum SlotFlags : uint8_t { SlotBuilding = 1, SlotOverflow = 2 };
        // HostCommandWaiting: the test harness's command file is there; HostWatchesCommands:
        // the host looks for it (so the plugin need not ask the file system, which stalls the game).
        enum HostFlags : uint32_t { HostDraws = 1, HostCommandWaiting = 2, HostWatchesCommands = 4,
                                   // the game's touch screen spans the picture (phones, Mac): taps
                                   // need mapping onto the HD layers; not with a second screen
                                   HostTouchSpansPicture = 8,
                                   // the picture follows [display] aspect in the ini (Android):
                                   // 21:9 fills a wide screen and the host sends the exact shape
                                   HostAspectFlag = 16,
                                   // the host draws OpSlice from its bundled stars-ui PNGs
                                   HostSlices = 32,
                                   // Set by the host: it knows panel value 4 (the flying map at the top right).
                                   HostFlyingMap = 64,
                                   // the screen is wider than 16:9 (Android): the first-time setup asks for the shape.
                                   // Without HostAspectFlag (Windows on a wide monitor): only Options offers it.
                                   HostWideFlag = 128,
                                   // Set by the host: it knows panel value 5 (Poké Pelago's window, above Mohn's speech bubble).
                                   HostPelagoPlace = 256,
                                   // The app's last second ran below 92 % speed, and not because it built shaders (Fps60Pace.hpp).
                                   HostRunsSlow = 1 << 29 };

        struct Slot
        {
            uint32_t seq;       // +1 each time a new list is finished
            uint32_t presents;  // +1 on every frame the layer is presented
            int16_t x, y, w, h; // the layer's area, in whole screen pixels
            uint16_t radius;    // the layer's corner radius
            uint16_t used;      // bytes of commands in data
            uint8_t flags;      // SlotFlags
            uint8_t level;      // stacking level: higher levels draw above lower ones (pop-ups 1)
            uint16_t order;     // a global counter at the last Present: later = drawn on top (same level)
            uint8_t data[SlotBytes - SlotHeader];
        };

        struct Block
        {
            char magic[8];      // "SDXOVL3\0"
            uint32_t version;
            uint32_t hostFlags; // written by the host
            uint32_t slots;     // 0 until the plugin is running (Init)
            uint32_t slotBytes;
            // The bottom-screen fallback the plugin wants shown, for the host to present itself
            // at display resolution (it does not copy the bottom screen at 400x240 meanwhile).
            uint8_t panel;      // 0 off, 1 corner panel, 2 large at the right, 3 large and centred, 4 the flying map,
                                // 5 Poké Pelago (as 2, but it ends above the game's speech bubble)
            uint8_t touching;   // the plugin's touch cursor is pressing
            int16_t cursorX;    // in bottom-screen pixels (320x240)
            int16_t cursorY;
            uint8_t textSpeed;  // the game's Text Speed for the host's type-on: 0 unknown, 1 Slow, 2 Normal,
                                // 3 Fast, 4 instant (instant_text = on)
            uint8_t touchBlock; // 1: the host should not pass screen touches to the game (its hidden
                                // bottom screen has Run / the Pokedex under every tap: battle, field)
            Slot slot[Slots];
        };

        // Call once when the plugin starts: announces the block to the host.
        void Init(void);
        bool HostActive(void);
        void SetTextSpeed(uint8_t speed);
        uint8_t TextSpeed(void);
        // Bits of the text-speed byte, set = that built-in recolour of the host's is off: 0x40 crystal
        // Onix & Steelix, 0x10 white Gengar, 0x20 blue Dragonite, 0x80 purple Garchomp. Hosts mask
        // the speed with 0x0F.
        void SetShinyLooks(bool crystal, bool whiteGengar, bool blueDragonite, bool purpleGarchomp,
                           bool lavenderSlowpoke);
        void SetTouchBlock(bool block);
        bool HostWatchesCommandFile(void);
        // The host's touch screen spans the picture (flag 8): taps are mapped onto HD layers.
        bool HostTapsOnPicture(void);
        // The host's picture follows [display] aspect (flag 16): Options > Screen Shape is offered.
        bool HostFollowsAspect(void);
        // Options offers Screen Shape: every phone, and a PC with a wide monitor.
        bool HostOffersShape(void);
        // The screen is wider than the game's 16:9 (flag 128): with it, the first-time setup asks for the shape.
        bool HostWide(void);
        bool HostSlow(void);
        // The host draws OpSlice (flag 32): the battle D slices are used, else the kit look.
        bool HostDrawsSlices(void);
        // It knows panel value 4, the flying map's place.
        bool HostPlacesFlyingMap(void);
        // It knows panel value 5, Poké Pelago's place.
        bool HostPlacesPelago(void);
        bool HostCommandFileWaiting(void);
        // A slot for this owner (a Layer), emptied and marked as building; -1 if none is free.
        int Begin(const void *owner, const Rect &area, int32_t radius);
        // How many times a layer that wasn't up got a slot, and the last one's area (the
        // "latency" probe: button press -> first HD frame of a new screen).
        uint32_t NewLayerCount(Rect *area);
        // How many screen-sized layers (at least 280 x 200: the Pokedex is 304 x 224) that weren't
        // up got a slot: a screen opening (the X menu's opening card waits for the next one).
        uint32_t NewScreenLayerCount(void);
        // +1 each time a screen-sized layer (280 x 200 or more) is presented, except the owner's
        // given here (the X menu's card): when it stops, the HD screen has closed.
        uint32_t ScreenPresentCount(void);
        void IgnoreScreenOwner(const void *owner);
        // The list is complete (first call after Begin) and shown this frame.
        void Present(int slot, uint8_t level = 0);
        // The last plain motion tag id found twice in one list as it was finished (0 none);
        // clears it. The plugin logs it, so a soak shows a clash in any screen.
        uint16_t TakeDuplicateTag(void);
        void Hide(const void *owner);
        // The line on the screen now that names the bottom screen's keys, "(L+R shows it)": `keys` as they are written there
        // ("LB+RB"), or "L+R". Its place with a finger's room above and below. The newest list's, if several have one. A button hint
        // that opens something itself ("Open (L+R)", the X menu without the host) never meets a host's taps.
        bool PanelLine(const std::string &keys, Rect &at);
        // Another full-screen slot (at least 360 x 200) has been presented after `slot` was.
        bool NewerFullSlot(int slot);
        // The fallback panel's mode and the touch cursor, every top-screen frame.
        void SetPanel(uint8_t mode, bool touching, int32_t cursorX, int32_t cursorY);

        void FillRect(int slot, const Rect &r, int32_t radius, Color c);
        void StrokeRect(int slot, const Rect &r, int32_t radius, Color c, int32_t thickness);
        void Line(int slot, float x0, float y0, float x1, float y1, float width, Color c);
        void Triangle(int slot, float ax, float ay, float bx, float by, float cx, float cy, Color c);
        // The layer drawn scaled around a pivot (OpScale), emitted first in its list.
        void Scale(int slot, float scale, float pivotX, float pivotY);
        // Everything recorded between Mark and Nest becomes a picture inside the picture: scaled by `k`, so that its point
        // (fromX, fromY) lands on (toX, toY), kept inside a window (rounded corners by `radius`), as strong as `alpha`.
        // A clip inside it is cut to the window too. What belongs to the whole list (OpWide, OpScale, motion tags,
        // shadows) is left out. The caller sets its own clip again afterwards; a Nest may lie in another one.
        struct Nesting { float k = 1.f, fromX = 0.f, fromY = 0.f, toX = 0.f, toY = 0.f, x = -200.f, y = 0.f, w = 800.f, h = 240.f; int radius = 0; float alpha = 1.f; };
        uint32_t Mark(int slot);
        void Nest(int slot, uint32_t mark, const Nesting &n);
        void Text(int slot, const std::string &text, int32_t x, int32_t y, int32_t w, int32_t h,
                  Color c, Color outline, Font font);
        // The same at fractions of a pixel and without an outline: Design::DrawText for an app that doesn't know OpText2.
        void TextF(int slot, const std::string &text, float x, float y, float w, float h, Color c, Font font);
        void Image(int slot, const ImageView &image, const Rect &src, const Rect &dst, bool bilinear,
                   Color tint, bool rotate);
        void Clip(int slot, const Rect &r, int radius = 0);
        // A bundled UI slice (OpSlice): `name` without ".png", at x y w h (screen pixels, any
        // fraction to 1/8), from the PNG's source rect `src` (its own pixels; w 0 = whole).
        void Slice(int slot, const char *name, float x, float y, float w, float h, const Rect &src, uint8_t alpha);
        void ArtScene(int slot, const Rect &r, uint16_t art, uint32_t flags);
        void Shadow(int slot, const Rect &r, int32_t radius);
        void Gradient(int slot, const Rect &r, int32_t radius, Color top, Color mid, Color bottom);
        void GradientF(int slot, float x, float y, float w, float h, float radius, Color top, Color mid, Color bottom);
        // Style D (UI/Design.hpp): coordinates in screen px as floats.
        void FillRectF(int slot, float x, float y, float w, float h, float radius, Color c);
        void StrokeRectF(int slot, float x, float y, float w, float h, float radius, Color c, float thickness);
        void Asset(int slot, const char *name, float x, float y, float w, float h, uint8_t alpha,
                   bool threeSlice, uint16_t insetLeft, uint16_t insetRight);
        void Text2(int slot, const std::string &text, float x, float baseline, float w, float size, Color c,
                   Color outline, uint8_t flags, uint16_t weight, float rim, float drop, float spacing);
        void Wide(int slot);
        // From here on in this list (until the next Begin), every x is drawn at x * a + b and every
        // width at w * a; also marks the list Wide. Alola Edge's battle layers (laid out at the
        // 1080p mockups' x / 4.8) onto the whole 16:9 picture the hosts show (x / 4.5 - 13.33).
        void StretchX(int slot, float a, float b);
        // The same without marking the list wide, to turn a StretchX off (1, 0) for one item and on again.
        void SetStretch(int slot, float a, float b);
        // Everything recorded from here on moves right by `dx` (screen px, negative: left), whatever its
        // StretchX: a layer docked to the picture's edge on a picture wider than 16:9 (Design::Side).
        void Dock(int slot, float dx);
        // The same for y (negative: up). The layer's own box must reach that far.
        void Lift(int slot, float dy);
        // The slot's StretchX (a 1, b 0: none), for tests.
        void StretchOf(int slot, float &a, float &b);
        // A closed polygon (xy pairs, screen coordinates), at most 250 points.
        void Path(int slot, const float *xy, int count, Color c);
        // TagPage: the list's page (id), first in the list; a new page cross-fades on the host.
        enum TagKind : uint8_t { TagPlain = 0, TagHpFill = 1, TagNumber = 2, TagPage = 3, TagGroup = 4 };
        // `extra`: the tag's last byte (0 before). TagGroup: where the group enters from and
        // its delay; TagPage: how the page replaces the one before (UI/Entrance.hpp).
        void Tag(int slot, uint16_t id, uint16_t durationMs, TagKind kind = TagPlain, uint8_t extra = 0);
        // The address of the game font's FontInfo, put at the start of every list (0: none).
        void SetFontInfo(uint32_t address);
        void Tag(int slot, uint16_t id, uint16_t durationMs, TagKind kind, int32_t track,
                 Color high, Color half, Color low);

        std::string Status(void);
        Block &BlockForTest(void);
    }
}
}
