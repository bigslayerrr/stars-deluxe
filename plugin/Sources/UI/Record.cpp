#include "UI/Record.hpp"
#include "UI/Raster.hpp"

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <string_view>

namespace OneScreen
{
namespace UI
{
namespace Record
{
    // In .data: the magic exists once in the plugin image, and the host scans for it.
    // `slots` stays 0 until Init runs: the host must not write to the plugin's memory before
    // the plugin is running (the 3GX loader checksums the image), and it waits for that.
    // Aligned so the 8-byte magic can never straddle a page: the host scans page by page.
    alignas(16) static Block s_block = { { 'S', 'D', 'X', 'O', 'V', 'L', '3', 0 }, Version, 0, 0, SlotBytes, 0, 0, 0, 0, 0, 0, {} };
    static const void *s_owner[Slots] = {};
    static uint16_t s_order = 0;
    static uint16_t s_last[Slots] = {};   // offset+1 of the slot's last fill command, 0: none

    Block &BlockForTest(void) { return s_block; }

    void Init(void) { s_block.slots = Slots; }

    bool HostActive(void) { return (s_block.hostFlags & HostDraws) != 0; }
    bool HostWatchesCommandFile(void) { return (s_block.hostFlags & HostWatchesCommands) != 0; }
    bool HostTapsOnPicture(void) { return (s_block.hostFlags & HostTouchSpansPicture) != 0; }
    bool HostFollowsAspect(void) { return (s_block.hostFlags & HostAspectFlag) != 0; }
    bool HostOffersShape(void) { return (s_block.hostFlags & (HostAspectFlag | HostWideFlag)) != 0; }
    bool HostSlow(void) { return (s_block.hostFlags & HostRunsSlow) != 0; }
    bool HostWide(void) { return (s_block.hostFlags & HostWideFlag) != 0; }
    bool HostDrawsSlices(void) { return (s_block.hostFlags & HostDraws) != 0 && (s_block.hostFlags & HostSlices) != 0; }
    bool HostPlacesFlyingMap(void) { return HostDrawsSlices() && (s_block.hostFlags & HostFlyingMap) != 0; }
    bool HostPlacesPelago(void) { return HostActive() && (s_block.hostFlags & HostPelagoPlace) != 0; }
    bool HostCommandFileWaiting(void) { return (s_block.hostFlags & HostCommandWaiting) != 0; }

    static int16_t Fx(float v)
    {
        const float scaled = v * 8.0f;
        if (scaled > 32767.0f) return 32767;
        if (scaled < -32768.0f) return -32768;
        return (int16_t)(scaled < 0 ? scaled - 0.5f : scaled + 0.5f);
    }
    static uint32_t Pack(Color c)
    {
        return (uint32_t)c.r | ((uint32_t)c.g << 8) | ((uint32_t)c.b << 16) | ((uint32_t)c.a << 24);
    }

    // StretchX: per slot, x' = x * a + b, w' = w * a (a = 1, b = 0: none). Reset by Begin.
    static float s_xa[Slots], s_xb[Slots];
    static float s_dock[Slots];     // Dock: added to every x, stretched or not
    static float s_lift[Slots];     // Lift: added to every y
    static bool s_wide[Slots];      // the list draws past the layer's sides (OpWide)
    static bool Stretched(int slot) { return slot >= 0 && slot < (int)Slots && s_xa[slot] != 0.f && s_xa[slot] != 1.f; }
    static float XP(int slot, float x) 
    {
        const float dock = slot >= 0 && slot < (int)Slots ? s_dock[slot] : 0.f;
        return (Stretched(slot) ? x * s_xa[slot] + s_xb[slot] : x) + dock;
    }
    static float YP(int slot, float y) { return slot >= 0 && slot < (int)Slots ? y + s_lift[slot] : y; }
    static float XW(int slot, float w) { return Stretched(slot) ? w * s_xa[slot] : w; }
    // x and width of a box at p / p + 4 (bytes): stretched, both edges are rounded on their own
    // and the width is their difference, so boxes that only touched still only touch.
    static void PutXW(int slot, uint8_t *p, float x, float w);

    // Reserves `bytes` (a multiple of 4) and writes the 2-byte command header.
    static uint8_t *Emit(int slot, Op op, uint32_t bytes)
    {
        if (slot < 0 || slot >= (int)Slots)
            return nullptr;
        Slot &s = s_block.slot[slot];
        if (bytes > 255 * 4 || s.used + bytes > sizeof(s.data))
        {
            s.flags |= SlotOverflow;
            return nullptr;
        }
        uint8_t *p = s.data + s.used;
        std::memset(p, 0, bytes);
        p[0] = (uint8_t)op;
        p[1] = (uint8_t)(bytes / 4);
        s.used = (uint16_t)(s.used + bytes);
        return p;
    }
    static void Put16(uint8_t *p, int16_t v) { std::memcpy(p, &v, 2); }
    static void Put32(uint8_t *p, uint32_t v) { std::memcpy(p, &v, 4); }
    static void PutXW(int slot, uint8_t *p, float x, float w)
    {
        if (!Stretched(slot)) { Put16(p, Fx(XP(slot, x))); Put16(p + 4, Fx(w)); return; }
        const int16_t l = Fx(XP(slot, x)), r = Fx(XP(slot, x + w));
        Put16(p, l); Put16(p + 4, (int16_t)(r - l));
    }
    // A rect, through the slot's StretchX.
    static void PutRect(int slot, uint8_t *p, const Rect &r)
    {
        PutXW(slot, p, (float)r.x, (float)r.w);
        Put16(p + 2, Fx(YP(slot, (float)r.y))); Put16(p + 6, Fx((float)r.h));
    }

    static uint32_t s_fontInfo = 0;
    void SetFontInfo(uint32_t address) { s_fontInfo = address; }

    static volatile uint32_t s_newLayers = 0;
    static Rect s_newArea = {};
    static volatile uint32_t s_newScreenLayers = 0;
    uint32_t NewScreenLayerCount(void) { return s_newScreenLayers; }

    uint32_t NewLayerCount(Rect *area)
    {
        if (area != nullptr) *area = s_newArea;
        return s_newLayers;
    }

    int Begin(const void *owner, const Rect &area, int32_t radius)
    {
        int slot = -1;
        for (uint32_t i = 0; i < Slots; i++)
            if (s_owner[i] == owner) { slot = (int)i; break; }
        if (slot < 0)
            for (uint32_t i = 0; i < Slots; i++)
                if (s_owner[i] == nullptr) { slot = (int)i; break; }
        if (slot < 0)
            return -1;
        if (s_owner[slot] != owner)
        {
            // A layer that wasn't up: counted for the "latency" probe (press -> first HD frame).
            s_newLayers++;
            s_newArea = area;
            if (area.w >= 280 && area.h >= 200)
                s_newScreenLayers++;
        }
        s_owner[slot] = owner;
        Slot &s = s_block.slot[slot];
        s.flags = SlotBuilding;
        s.used = 0;
        s_last[slot] = 0;
        s.x = (int16_t)area.x; s.y = (int16_t)area.y; s.w = (int16_t)area.w; s.h = (int16_t)area.h;
        s.radius = (uint16_t)(radius < 0 ? 0 : radius);
        s_xa[slot] = 1.f; s_xb[slot] = 0.f;
        s_dock[slot] = 0.f;
        s_lift[slot] = 0.f;
        s_wide[slot] = false;
        if (s_fontInfo != 0)
            if (uint8_t *p = Emit(slot, OpFont, 8))
                std::memcpy(p + 4, &s_fontInfo, 4);
        return slot;
    }

    // A plain motion tag id used twice in one list: the last one found (0 none). Two
    // elements with one id share one target on the host and one vanishes while it moves.
    static volatile uint16_t s_duplicateTag = 0;
    uint16_t TakeDuplicateTag(void)
    {
        const uint16_t id = s_duplicateTag;
        s_duplicateTag = 0;
        return id;
    }

    static void CheckTags(const Slot &s)
    {
        uint16_t ids[64];
        int count = 0;
        for (uint32_t at = 0; at + 4 <= s.used;)
        {
            const uint32_t size = (uint32_t)s.data[at + 1] * 4;
            if (size < 4 || at + size > s.used)
                return;
            if (s.data[at] == OpTag && size >= 8 && s.data[at + 6] != TagGroup && s.data[at + 6] != TagPage)
            {
                uint16_t id;
                std::memcpy(&id, s.data + at + 2, 2);
                for (int i = 0; i < count; i++)
                    if (ids[i] == id)
                    {
                        s_duplicateTag = id;
                        return;
                    }
                if (count < 64)
                    ids[count++] = id;
            }
            at += size;
        }
    }

    static volatile uint32_t s_screenPresents = 0;
    static const void *volatile s_ignoredOwner = nullptr;
    uint32_t ScreenPresentCount(void) { return s_screenPresents; }
    void IgnoreScreenOwner(const void *owner) { s_ignoredOwner = owner; }

    void Present(int slot, uint8_t level)
    {
        if (slot < 0 || slot >= (int)Slots)
            return;
        Slot &s = s_block.slot[slot];
        s.level = level;
        if (s.flags & SlotBuilding)
        {
            CheckTags(s);
            s.flags = (uint8_t)(s.flags & ~SlotBuilding);
            s.seq = s.seq + 1;
        }
        s.presents = s.presents + 1;
        s.order = ++s_order;
        if (s.w >= 280 && s.h >= 200 && s_owner[slot] != s_ignoredOwner)
            s_screenPresents++;
    }

    bool NewerFullSlot(int slot)
    {
        if (slot < 0 || slot >= (int)Slots)
            return false;
        const uint16_t mine = s_block.slot[slot].order;
        for (uint32_t i = 0; i < Slots; i++)
        {
            const Slot &s = s_block.slot[i];
            if ((int)i != slot && s_owner[i] != nullptr && s.w >= 360 && s.h >= 200 && s.used > 0
                && (int16_t)(s.order - mine) > 0)
                return true;
        }
        return false;
    }

    void Hide(const void *owner)
    {
        for (uint32_t i = 0; i < Slots; i++)
            if (s_owner[i] == owner)
            {
                s_owner[i] = nullptr;
                Slot &s = s_block.slot[i];
                s.used = 0;
                s.flags = 0;
                s.seq = s.seq + 1;
            }
    }

    static int16_t Get16(const uint8_t *p) { int16_t v; std::memcpy(&v, p, 2); return v; }

    // One finished list: looked through once, its line remembered by its number.
    static bool FindPanelLine(const Slot &s, std::string_view keys, Rect &at)
    {
        for (uint32_t i = 0; i + 4 <= s.used;)
        {
            const uint8_t *p = s.data + i;
            const uint32_t size = (uint32_t)p[1] * 4;
            if (size < 4 || i + size > s.used) return false;
            i += size;
            const bool two = p[0] == OpText2;
            const uint32_t head = two ? 24 : 20;
            if ((p[0] != OpText && !two) || size < head + 4 || p[3] > size - head) continue;
            const std::string_view text((const char *)p + head, p[3]);
            if (text.find(keys) == text.npos && text.find("(L+R") == text.npos) continue;
            float x = (float)Get16(p + 4) / 8.f, y = (float)Get16(p + 6) / 8.f, w = (float)Get16(p + 8) / 8.f, h = (float)Get16(p + 10) / 8.f;
            if (two)
            {
                // From its baseline and font size; about as long as its letters.
                int letters = 0;
                for (const char c : text) letters += ((uint8_t)c & 0xC0) != 0x80;
                const float own = 0.55f * h * (float)letters;
                if (w <= 0.f) w = own;
                else if (own < w)
                {
                    if (p[2] & FontRight) x += w - own;
                    else if (!(p[2] & FontLeft)) x += (w - own) / 2.f;
                    w = own;
                }
                y -= h;
                h *= 1.25f;
            }
            // A finger's room above it, next to none below: answers may stand right under a question.
            at.x = (int32_t)(x + 0.5f); at.y = (int32_t)(y - 5.f);
            at.w = (int32_t)(w + 2.f); at.h = (int32_t)(h + 6.f);
            if (at.w < 72) { at.x -= (72 - at.w) / 2; at.w = 72; }
            if (at.h < 24) { at.y -= 24 - at.h; at.h = 24; }
            return true;
        }
        return false;
    }

    bool PanelLine(const std::string &keys, Rect &at)
    {
        static struct { uint32_t seq = 0, presents = 0, still = 0; bool known = false, has = false; Rect at{ 0, 0, 0, 0 }; } s_seen[Slots];
        static std::string s_keys;
        const bool other = keys != s_keys;
        s_keys = keys;
        bool found = false;
        uint16_t newest = 0;
        for (uint32_t i = 0; i < Slots; i++)
        {
            const Slot &s = s_block.slot[i];
            auto &v = s_seen[i];
            if (s_owner[i] == nullptr) { v.known = v.has = false; continue; }
            if (!(s.flags & SlotBuilding) && (other || !v.known || v.seq != s.seq))
            {
                v.known = true;
                v.seq = s.seq;
                v.has = FindPanelLine(s, "(" + keys, v.at);
            }
            // Only while its layer is shown: presented again within the last few calls.
            v.still = v.presents != s.presents ? 0 : v.still < 100 ? v.still + 1 : v.still;
            v.presents = s.presents;
            if (!v.has || v.still > 8) continue;
            if (found && (int16_t)(s.order - newest) < 0) continue;
            found = true; newest = s.order; at = v.at;
        }
        return found;
    }

    // Appends r to the strip run that ends the slot, or turns the plain rectangle that ends
    // it into a run of two. True if r was taken.
    static bool Continue(int slot, const Rect &r, Color c)
    {
        Slot &s = s_block.slot[slot];
        if (s_last[slot] == 0) return false;
        uint8_t *p = s.data + (s_last[slot] - 1);
        const uint32_t bytes = (uint32_t)p[1] * 4;
        if ((uint32_t)(p - s.data) + bytes != s.used) return false;   // something came after it
        const int x = Get16(p + 4), y = Get16(p + 6), w = Get16(p + 8), h = Get16(p + 10);
        const int rx = Fx((float)r.x), ry = Fx(YP(slot, (float)r.y)), rw = Fx((float)r.w), rh = Fx((float)r.h);
        if (rw != w || rh != h) return false;
        if (p[0] == OpFillRect)
        {
            if (Get16(p + 2) != 0) return false;                      // rounded
            const bool columns = ry == y && rx == x + w, rows = rx == x && ry == y + h;
            if ((!columns && !rows) || (size_t)s.used + 4 > sizeof(s.data)) return false;
            uint32_t first; std::memcpy(&first, p + 12, 4);
            p[0] = OpStrips; p[1] = 5; p[2] = columns ? 1 : 0; p[3] = 2;
            Put32(p + 12, first);
            Put32(p + 16, Pack(c));
            s.used = (uint16_t)(s.used + 4);
            return true;
        }
        if (p[0] != OpStrips) return false;
        const int count = p[3];
        const bool columns = p[2] != 0;
        if (count >= 250 || (size_t)s.used + 4 > sizeof(s.data)) return false;
        if (columns ? (ry != y || rx != x + w * count) : (rx != x || ry != y + h * count)) return false;
        Put32(p + 12 + count * 4, Pack(c));
        p[3] = (uint8_t)(count + 1);
        p[1] = (uint8_t)(p[1] + 1);
        s.used = (uint16_t)(s.used + 4);
        return true;
    }

    void SetTextSpeed(uint8_t speed)
    {
        s_block.textSpeed = (uint8_t)((s_block.textSpeed & 0xF8) | (speed & 0x07));
    }

    uint8_t TextSpeed(void) { return s_block.textSpeed & 0x07; }

    void SetShinyLooks(bool crystal, bool whiteGengar, bool blueDragonite, bool purpleGarchomp, bool lavenderSlowpoke)
    {
        // Speeds are 0-4, so bit 3 is free for the fifth look.
        const uint8_t off = (uint8_t)((crystal ? 0 : 0x40) | (whiteGengar ? 0 : 0x10) | (blueDragonite ? 0 : 0x20)
                                      | (purpleGarchomp ? 0 : 0x80) | (lavenderSlowpoke ? 0 : 0x08));
        s_block.textSpeed = (uint8_t)((s_block.textSpeed & 0x07) | off);
    }

    void SetTouchBlock(bool block)
    {
        s_block.touchBlock = block ? 1 : 0;
    }

    void SetPanel(uint8_t mode, bool touching, int32_t cursorX, int32_t cursorY)
    {
        s_block.cursorX = (int16_t)cursorX;
        s_block.cursorY = (int16_t)cursorY;
        s_block.touching = touching ? 1 : 0;
        s_block.panel = mode;
    }

    void FillRect(int slot, const Rect &r, int32_t radius, Color c)
    {
        if (r.Empty() || c.a == 0) return;
        if (slot < 0 || slot >= (int)Slots) return;
        if (radius <= 0 && !Stretched(slot) && Continue(slot, r, c)) return;
        if (uint8_t *p = Emit(slot, OpFillRect, 16))
        {
            Put16(p + 2, Fx((float)(radius < 0 ? 0 : radius)));
            PutRect(slot, p + 4, r);
            Put32(p + 12, Pack(c));
            s_last[slot] = (uint16_t)((p - s_block.slot[slot].data) + 1);
        }
    }

    void StrokeRect(int slot, const Rect &r, int32_t radius, Color c, int32_t thickness)
    {
        if (r.Empty() || c.a == 0 || thickness <= 0) return;
        if (uint8_t *p = Emit(slot, OpStrokeRect, 20))
        {
            Put16(p + 2, Fx((float)radius));
            PutRect(slot, p + 4, r);
            Put32(p + 12, Pack(c));
            Put16(p + 16, Fx((float)thickness));
        }
    }

    void Line(int slot, float x0, float y0, float x1, float y1, float width, Color c)
    {
        if (uint8_t *p = Emit(slot, OpLine, 16))
        {
            Put16(p + 2, Fx(width));
            Put16(p + 4, Fx(XP(slot, x0))); Put16(p + 6, Fx(YP(slot, y0))); Put16(p + 8, Fx(XP(slot, x1))); Put16(p + 10, Fx(YP(slot, y1)));
            Put32(p + 12, Pack(c));
        }
    }

    void Triangle(int slot, float ax, float ay, float bx, float by, float cx, float cy, Color c)
    {
        if (uint8_t *p = Emit(slot, OpTriangle, 20))
        {
            Put16(p + 4, Fx(XP(slot, ax))); Put16(p + 6, Fx(YP(slot, ay))); Put16(p + 8, Fx(XP(slot, bx))); Put16(p + 10, Fx(YP(slot, by)));
            Put16(p + 12, Fx(XP(slot, cx))); Put16(p + 14, Fx(YP(slot, cy)));
            Put32(p + 16, Pack(c));
        }
    }

    static uint8_t Tenths(float v)
    {
        const float t = v * 10.f + 0.5f;
        return t <= 0.f ? 0 : t >= 255.f ? 255 : (uint8_t)t;
    }

    void FillRectF(int slot, float x, float y, float w, float h, float radius, Color c)
    {
        if (w <= 0.f || h <= 0.f || c.a == 0) return;
        if (uint8_t *p = Emit(slot, OpFillRect, 16))
        {
            Put16(p + 2, Fx(radius < 0.f ? 0.f : radius));
            PutXW(slot, p + 4, x, w); Put16(p + 6, Fx(YP(slot, y))); Put16(p + 10, Fx(h));
            Put32(p + 12, Pack(c));
        }
    }

    void StrokeRectF(int slot, float x, float y, float w, float h, float radius, Color c, float thickness)
    {
        if (w <= 0.f || h <= 0.f || c.a == 0 || thickness <= 0.f) return;
        if (uint8_t *p = Emit(slot, OpStrokeRect, 20))
        {
            Put16(p + 2, Fx(radius < 0.f ? 0.f : radius));
            PutXW(slot, p + 4, x, w); Put16(p + 6, Fx(YP(slot, y))); Put16(p + 10, Fx(h));
            Put32(p + 12, Pack(c));
            Put16(p + 16, Fx(thickness));
        }
    }

    void Asset(int slot, const char *name, float x, float y, float w, float h, uint8_t alpha,
               bool threeSlice, uint16_t insetLeft, uint16_t insetRight)
    {
        const size_t n = name == nullptr ? 0 : std::strlen(name);
        if (n == 0 || n > 60 || w <= 0.f || h <= 0.f || alpha == 0) return;
        if (uint8_t *p = Emit(slot, OpAsset, (uint32_t)((20 + n + 3) & ~(size_t)3)))
        {
            p[2] = threeSlice ? 1 : 0;
            p[3] = (uint8_t)n;
            PutXW(slot, p + 4, x, w); Put16(p + 6, Fx(YP(slot, y))); Put16(p + 10, Fx(h));
            Put32(p + 12, Pack(Color{ 255, 255, 255, alpha }));
            Put16(p + 16, (int16_t)insetLeft); Put16(p + 18, (int16_t)insetRight);
            std::memcpy(p + 20, name, n);
        }
    }

    // The game's own codes as signs every font knows. It writes its money sign as "$" and its font draws
    // that one as the Pokemon Dollar; the new looks' font has a real "$" there ("I can pay $100"). In
    // typed names the male and female signs and the ellipsis are private codes, E08E, E08F and E08D. Its French
    // writes the small "er" and "e" of "1er", "2e" as E08A and E0A6; Italian, Spanish and French use E092, a heart,
    // and E09A, a note.
    static std::string Shown(const std::string &text)
    {
        std::string out;
        for (size_t i = 0; i < text.size(); i++)
        {
            if (text[i] == '$') { out += "\xE2\x82\xBD"; continue; }
            if (text.compare(i, 2, "\xEE\x82") == 0 && i + 2 < text.size())
            {
                const unsigned char c = (unsigned char)text[i + 2];
                const char *sign = c == 0x8E ? "\xE2\x99\x82" : c == 0x8F ? "\xE2\x99\x80" : c == 0x8D ? "\xE2\x80\xA6"
                                   : c == 0x8A ? "er" : c == 0xA6 ? "e" : c == 0x92 ? "\xE2\x99\xA5" : c == 0x9A ? "\xE2\x99\xAA" : nullptr;
                if (sign != nullptr) { out += sign; i += 2; continue; }
            }
            // The narrow space French sets before "!" and "?" (the game's own code E07F, or U+202F): not in the new
            // looks' font, whose stand-in is a little sign ("L'aventure commence !", 23 Dec).
            if (text.compare(i, 3, "\xEE\x81\xBF") == 0 || text.compare(i, 3, "\xE2\x80\xAF") == 0) { out += "\xC2\xA0"; i += 2; continue; }
            out += text[i];
        }
        return out;
    }

    void Text2(int slot, const std::string &asked, float x, float baseline, float w, float size, Color c,
               Color outline, uint8_t flags, uint16_t weight, float rim, float drop, float spacing)
    {
        const std::string own = asked.find('$') != std::string::npos || asked.find("\xEE\x82") != std::string::npos
                                || asked.find("\xEE\x81\xBF") != std::string::npos || asked.find("\xE2\x80\xAF") != std::string::npos ? Shown(asked) : std::string();
        const std::string &text = own.empty() ? asked : own;
        const size_t n = text.size() > 200 ? 200 : text.size();
        if (n == 0 || size <= 0.f || c.a == 0) return;
        if (uint8_t *p = Emit(slot, OpText2, (uint32_t)((24 + n + 3) & ~(size_t)3)))
        {
            p[2] = flags;
            p[3] = (uint8_t)n;
            PutXW(slot, p + 4, x, w < 0.f ? 0.f : w); Put16(p + 6, Fx(YP(slot, baseline))); Put16(p + 10, Fx(size));
            Put32(p + 12, Pack(c));
            Put32(p + 16, Pack(outline));
            p[20] = (uint8_t)(weight / 10 > 255 ? 255 : weight / 10);
            p[21] = Tenths(rim); p[22] = Tenths(drop); p[23] = Tenths(spacing);
            std::memcpy(p + 24, text.data(), n);
        }
    }

    void Wide(int slot)
    {
        if (Emit(slot, OpWide, 4) != nullptr) s_wide[slot] = true;
    }

    void StretchX(int slot, float a, float b)
    {
        if (slot < 0 || slot >= (int)Slots || a <= 0.f) return;
        if (!Stretched(slot)) Wide(slot);
        s_xa[slot] = a; s_xb[slot] = b;
    }

    void SetStretch(int slot, float a, float b)
    {
        if (slot < 0 || slot >= (int)Slots || a <= 0.f) return;
        s_xa[slot] = a; s_xb[slot] = b;
    }

    void Dock(int slot, float dx)
    {
        if (slot < 0 || slot >= (int)Slots || dx == 0.f) return;
        Wide(slot);     // it leaves the layer's own box
        s_dock[slot] = dx;
    }

    void Lift(int slot, float dy)
    {
        if (slot >= 0 && slot < (int)Slots) s_lift[slot] = dy;
    }

    void StretchOf(int slot, float &a, float &b)
    {
        a = Stretched(slot) ? s_xa[slot] : 1.f;
        b = Stretched(slot) ? s_xb[slot] : 0.f;
    }

    void Scale(int slot, float scale, float pivotX, float pivotY)
    {
        if (scale <= 0.f || scale > 4.f) return;
        if (uint8_t *p = Emit(slot, OpScale, 12))
        {
            const uint16_t milli = (uint16_t)(scale * 1000.f + 0.5f);
            std::memcpy(p + 2, &milli, 2);
            Put16(p + 4, Fx(pivotX)); Put16(p + 6, Fx(pivotY));
        }
    }

    void Text(int slot, const std::string &text, int32_t x, int32_t y, int32_t w, int32_t h,
              Color c, Color outline, Font font)
    {
        const size_t n = text.size() > 200 ? 200 : text.size();
        if (n == 0) return;
        const uint32_t bytes = (uint32_t)((20 + n + 3) & ~(size_t)3);
        if (uint8_t *p = Emit(slot, OpText, bytes))
        {
            p[2] = (uint8_t)font;
            p[3] = (uint8_t)n;
            PutRect(slot, p + 4, Rect{ x, y, w, h });
            Put32(p + 12, Pack(c));
            Put32(p + 16, Pack(outline));
            std::memcpy(p + 20, text.data(), n);
        }
    }

    void TextF(int slot, const std::string &text, float x, float y, float w, float h, Color c, Font font)
    {
        const size_t n = text.size() > 200 ? 200 : text.size();
        if (n == 0 || w <= 0.f || h <= 0.f || c.a == 0) return;
        if (uint8_t *p = Emit(slot, OpText, (uint32_t)((20 + n + 3) & ~(size_t)3)))
        {
            p[2] = (uint8_t)font;
            p[3] = (uint8_t)n;
            PutXW(slot, p + 4, x, w); Put16(p + 6, Fx(YP(slot, y))); Put16(p + 10, Fx(h));
            Put32(p + 12, Pack(c));
            std::memcpy(p + 20, text.data(), n);
        }
    }

    void Image(int slot, const ImageView &image, const Rect &src, const Rect &dst, bool bilinear,
               Color tint, bool rotate)
    {
        if (image.pixels == nullptr || src.Empty() || dst.Empty()) return;
        if (uint8_t *p = Emit(slot, OpImage, 36))
        {
            p[2] = (uint8_t)image.format;
            p[3] = (uint8_t)((bilinear ? ImageBilinear : 0) | (rotate ? ImageRotate : 0));
            PutRect(slot, p + 4, dst);
            Put16(p + 12, (int16_t)src.x); Put16(p + 14, (int16_t)src.y);
            Put16(p + 16, (int16_t)src.w); Put16(p + 18, (int16_t)src.h);
            Put32(p + 20, (uint32_t)(uintptr_t)image.pixels);
            Put16(p + 24, (int16_t)image.width); Put16(p + 26, (int16_t)image.height);
            Put16(p + 28, (int16_t)image.stride);
            Put32(p + 32, Pack(tint));
        }
    }

    void Slice(int slot, const char *name, float x, float y, float w, float h, const Rect &src, uint8_t alpha)
    {
        if (name == nullptr || alpha == 0 || w <= 0.f || h <= 0.f) return;
        const size_t n = std::strlen(name);
        if (n == 0 || n > 64) return;
        const uint32_t bytes = (uint32_t)((20 + n + 3) & ~(size_t)3);
        if (uint8_t *p = Emit(slot, OpSlice, bytes))
        {
            p[2] = alpha;
            p[3] = (uint8_t)n;
            // The width as the difference of both rounded edges: a pill's three parts then share theirs
            // (x and w rounded apart left up to an eighth between them: thin see-through lines).
            const int16_t left = Fx(XP(slot, x)), right = Fx(XP(slot, x + w));
            Put16(p + 4, left); Put16(p + 8, (int16_t)std::max(1, right - left));
            Put16(p + 6, Fx(YP(slot, y))); Put16(p + 10, Fx(h));
            Put16(p + 12, (int16_t)src.x); Put16(p + 14, (int16_t)src.y);
            Put16(p + 16, (int16_t)src.w); Put16(p + 18, (int16_t)src.h);
            std::memcpy(p + 20, name, n);
        }
    }

    void Shadow(int slot, const Rect &r, int32_t radius)
    {
        if (uint8_t *p = Emit(slot, OpShadow, 12))
        {
            Put16(p + 2, (int16_t)(radius * 8));
            PutRect(slot, p + 4, r);
        }
    }

    void Gradient(int slot, const Rect &r, int32_t radius, Color top, Color mid, Color bottom)
    {
        if (r.Empty() || slot < 0 || slot >= (int)Slots) return;
        if (uint8_t *p = Emit(slot, OpGradient, 24))
        {
            Put16(p + 2, Fx((float)(radius < 0 ? 0 : radius)));
            PutRect(slot, p + 4, r);
            Put32(p + 12, Pack(top));
            Put32(p + 16, Pack(mid));
            Put32(p + 20, Pack(bottom));
        }
    }

    void GradientF(int slot, float x, float y, float w, float h, float radius, Color top, Color mid, Color bottom)
    {
        if (w <= 0.f || h <= 0.f || (top.a | mid.a | bottom.a) == 0) return;
        if (uint8_t *p = Emit(slot, OpGradient, 24))
        {
            Put16(p + 2, Fx(radius < 0.f ? 0.f : radius));
            PutXW(slot, p + 4, x, w); Put16(p + 6, Fx(YP(slot, y))); Put16(p + 10, Fx(h));
            Put32(p + 12, Pack(top)); Put32(p + 16, Pack(mid)); Put32(p + 20, Pack(bottom));
        }
    }

    void Path(int slot, const float *xy, int count, Color c)
    {
        if (count < 3 || count > 250 || c.a == 0) return;
        if (uint8_t *p = Emit(slot, OpPath, (uint32_t)(8 + 4 * count)))
        {
            Put16(p + 2, (int16_t)count);
            Put32(p + 4, Pack(c));
            for (int i = 0; i < count; i++)
            {
                Put16(p + 8 + 4 * i, Fx(XP(slot, xy[2 * i])));
                Put16(p + 10 + 4 * i, Fx(YP(slot, xy[2 * i + 1])));
            }
        }
    }

    void ArtScene(int slot, const Rect &r, uint16_t art, uint32_t flags)
    {
        if (uint8_t *p = Emit(slot, OpArt, 20))
        {
            Put16(p + 2, (int16_t)art);
            PutRect(slot, p + 4, r);
            Put32(p + 12, flags);
            Put32(p + 16, 0);
        }
    }

    void Clip(int slot, const Rect &asked, int radius)
    {
        // A wide list's clip that ends at the layer's side doesn't end there: a clip put back after an
        // inner one is the layer's box, and what Edge's Stars menu draws beyond it (its R button, the
        // footer's right end) was cut off from then on.
        Rect r = asked;
        if (slot >= 0 && slot < (int)Slots && s_wide[slot] && radius == 0)
        {
            const Slot &box = s_block.slot[slot];
            if (r.x <= box.x) { r.w += r.x + 200; r.x = -200; }
            if (asked.Right() >= box.x + box.w) r.w = 600 - r.x;
        }
        if (uint8_t *p = Emit(slot, OpClip, 12))
        {
            p[2] = (uint8_t)std::max(0, std::min(radius, 255));
            PutRect(slot, p + 4, r);
        }
    }

    uint32_t Mark(int slot)
    {
        if (slot < 0 || slot >= (int)Slots) return 0;
        const uint32_t mark = s_block.slot[slot].used;
        Emit(slot, OpClip, 12);     // the window's: Nest fills it in
        return mark;
    }

    static uint32_t Weaker(uint32_t packed, float alpha)
    {
        return (packed & 0xFFFFFF) | (uint32_t)((float)(packed >> 24) * alpha + 0.5f) << 24;
    }

    void Nest(int slot, uint32_t mark, const Nesting &n)
    {
        if (slot < 0 || slot >= (int)Slots) return;
        Slot &s = s_block.slot[slot];
        s_last[slot] = 0;           // a strip run doesn't go on across the seam
        if (mark + 12 > s.used) return;
        const float alpha = n.alpha < 0.f ? 0.f : n.alpha > 1.f ? 1.f : n.alpha;
        if (alpha <= 0.002f) { s.used = (uint16_t)mark; return; }

        const auto at = [](const uint8_t *p) { return (float)Get16(p) / 8.f; };
        const auto x = [&](uint8_t *p) { Put16(p, Fx(n.toX + (at(p) - n.fromX) * n.k)); };
        const auto y = [&](uint8_t *p) { Put16(p, Fx(n.toY + (at(p) - n.fromY) * n.k)); };
        const auto len = [&](uint8_t *p) { const int16_t v = Get16(p); Put16(p, v > 0 ? std::max<int16_t>(1, Fx((float)v / 8.f * n.k)) : v); };
        // Both edges are moved, not the size: what touched still touches.
        const auto box = [&](uint8_t *p) {
            const float r = at(p) + at(p + 4), b = at(p + 2) + at(p + 6);
            x(p); y(p + 2);
            Put16(p + 4, std::max<int16_t>(1, (int16_t)(Fx(n.toX + (r - n.fromX) * n.k) - Get16(p))));
            Put16(p + 6, std::max<int16_t>(1, (int16_t)(Fx(n.toY + (b - n.fromY) * n.k) - Get16(p + 2))));
        };
        const auto colour = [&](uint8_t *p) { uint32_t c; std::memcpy(&c, p, 4); Put32(p, Weaker(c, alpha)); };
        const auto tenths = [&](uint8_t *p) { if (*p != 0) *p = (uint8_t)std::max(1.f, *p * n.k + 0.5f); };

        uint8_t *window = s.data + mark;
        window[2] = (uint8_t)std::max(0, std::min(n.radius, 255));
        const int16_t wl = Fx(n.x), wt = Fx(n.y), wr = Fx(n.x + n.w), wb = Fx(n.y + n.h);
        Put16(window + 4, wl); Put16(window + 6, wt); Put16(window + 8, (int16_t)(wr - wl)); Put16(window + 10, (int16_t)(wb - wt));

        uint32_t to = mark + 12;
        for (uint32_t from = to; from + 4 <= s.used;)
        {
            const uint32_t size = (uint32_t)s.data[from + 1] * 4;
            if (size < 4 || from + size > s.used) break;
            uint8_t *p = s.data + to;
            const uint8_t op = s.data[from];
            const bool out = op == OpWide || op == OpScale || op == OpTag || op == OpShadow || op == OpFont || op == OpArt;
            if (!out && to != from) std::memmove(p, s.data + from, size);
            from += size;
            if (out) continue;
            to += size;
            switch (op)
            {
            case OpFillRect: len(p + 2); box(p + 4); colour(p + 12); break;
            case OpStrokeRect: len(p + 2); box(p + 4); colour(p + 12); len(p + 16); break;
            case OpLine: len(p + 2); x(p + 4); y(p + 6); x(p + 8); y(p + 10); colour(p + 12); break;
            case OpTriangle: for (int i = 4; i < 16; i += 4) { x(p + i); y(p + i + 2); } colour(p + 16); break;
            case OpText: box(p + 4); colour(p + 12); colour(p + 16); break;
            case OpImage: box(p + 4); colour(p + 32); break;
            case OpAsset: box(p + 4); colour(p + 12); break;
            case OpStrips: x(p + 4); y(p + 6); len(p + 8); len(p + 10); for (int i = 0; i < p[3]; i++) colour(p + 12 + 4 * i); break;
            case OpGradient: len(p + 2); box(p + 4); colour(p + 12); colour(p + 16); colour(p + 20); break;
            case OpPath:
                colour(p + 4);
                for (uint32_t i = 8; i + 4 <= size; i += 4) { x(p + i); y(p + i + 2); }
                break;
            case OpText2:
            {
                const float r = at(p + 4) + at(p + 8);
                x(p + 4); y(p + 6);
                if (Get16(p + 8) != 0) Put16(p + 8, (int16_t)(Fx(n.toX + (r - n.fromX) * n.k) - Get16(p + 4)));
                len(p + 10); colour(p + 12); colour(p + 16);
                tenths(p + 21); tenths(p + 22); tenths(p + 23);
                break;
            }
            case OpSlice: p[2] = (uint8_t)(p[2] * alpha + 0.5f); box(p + 4); break;
            case OpClip:
            {
                // The window holds for what is inside a clip too. A rounded one is only kept where the window doesn't cut it.
                box(p + 4);
                const int16_t l = std::max(Get16(p + 4), wl), t = std::max(Get16(p + 6), wt);
                const int16_t r = std::min((int16_t)(Get16(p + 4) + Get16(p + 8)), wr), b = std::min((int16_t)(Get16(p + 6) + Get16(p + 10)), wb);
                const bool whole = l == wl && t == wt && r == wr && b == wb;
                p[2] = whole ? window[2] : (uint8_t)((float)p[2] * n.k + 0.5f);
                Put16(p + 4, l); Put16(p + 6, t); Put16(p + 8, std::max<int16_t>(0, (int16_t)(r - l))); Put16(p + 10, std::max<int16_t>(0, (int16_t)(b - t)));
                break;
            }
            default: break;
            }
        }
        s.used = (uint16_t)to;
    }

    void Tag(int slot, uint16_t id, uint16_t durationMs, TagKind kind, uint8_t extra)
    {
        if (uint8_t *p = Emit(slot, OpTag, 8))
        {
            std::memcpy(p + 2, &id, 2);
            std::memcpy(p + 4, &durationMs, 2);
            p[6] = (uint8_t)kind;
            p[7] = extra;
        }
    }

    void Tag(int slot, uint16_t id, uint16_t durationMs, TagKind kind, int32_t track, Color high, Color half, Color low)
    {
        if (uint8_t *p = Emit(slot, OpTag, kind == TagHpFill ? 24 : 8))
        {
            std::memcpy(p + 2, &id, 2);
            std::memcpy(p + 4, &durationMs, 2);
            p[6] = (uint8_t)kind;
            if (kind == TagHpFill)
            {
                Put16(p + 8, Fx(XW(slot, (float)track)));
                Put32(p + 12, Pack(high));
                Put32(p + 16, Pack(half));
                Put32(p + 20, Pack(low));
            }
        }
    }

    std::string Status(void)
    {
        char text[160];
        std::snprintf(text, sizeof(text), "overlay: block at %08lX, host flags %lu, touch block %u, slots",
                      (unsigned long)(uintptr_t)&s_block, (unsigned long)s_block.hostFlags, (unsigned)s_block.touchBlock);
        std::string out = text;
        for (uint32_t i = 0; i < Slots; i++)
        {
            const Slot &s = s_block.slot[i];
            if (s_owner[i] == nullptr && s.used == 0) continue;
            std::snprintf(text, sizeof(text), " [%lu: %d,%d %dx%d %u bytes seq %lu shown %lu%s ops", (unsigned long)i,
                          s.x, s.y, s.w, s.h, (unsigned)s.used, (unsigned long)s.seq, (unsigned long)s.presents,
                          (s.flags & SlotOverflow) ? " OVERFLOW" : "");
            out += text;
            // The first ops (debug: is the battle HUD's OpScale there?).
            uint32_t at = 0;
            for (int k = 0; k < 3 && at + 4 <= s.used; k++)
            {
                const uint32_t size = (uint32_t)s.data[at + 1] * 4;
                if (size < 4) break;
                std::snprintf(text, sizeof(text), " %u", (unsigned)s.data[at]);
                out += text;
                at += size;
            }
            out += "]";
        }
        return out;
    }
}
}
}
