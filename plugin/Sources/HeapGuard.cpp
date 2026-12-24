#include "HeapGuard.hpp"

#include <reent.h>
#include <cstdint>
#include <cstdio>
#include <cstring>

// libctru's sbrk hands out [fake_heap_start, fake_heap_end).
extern "C" char *fake_heap_start;
extern "C" char *fake_heap_end;

namespace OneScreen
{
    // newlib keeps one list per size class k (Kmax 15 -> 16 heads): each node's first word
    // is the next node.
    static const int Heads = 16;
    static const int MaxWalk = 64;
    static uint32_t s_damaged = 0, s_cleared = 0;

    static bool HeapKnown(void)
    {
        return fake_heap_start != nullptr && fake_heap_end > fake_heap_start;
    }

    // A node must lie inside the heap (when its bounds are known: then the walk only ever
    // reads heap memory); otherwise near the array itself, and then only heads are checked.
    static bool Plausible(uint32_t p, uint32_t anchor)
    {
        if (p == 0)
            return true;
        if (p & 3)
            return false;
        if (HeapKnown())
            return p >= (uint32_t)(uintptr_t)fake_heap_start && p + 8 <= (uint32_t)(uintptr_t)fake_heap_end;
        const uint32_t d = p > anchor ? p - anchor : anchor - p;
        return d < 0x00400000u;
    }

    static bool ListOk(void **heads, int &badHead, uint32_t &badValue)
    {
        const uint32_t anchor = (uint32_t)(uintptr_t)heads;
        for (int k = 0; k < Heads; k++)
        {
            uint32_t p = (uint32_t)(uintptr_t)heads[k];
            for (int n = 0; n < (HeapKnown() ? MaxWalk : 1) && p != 0; n++)
            {
                if (!Plausible(p, anchor))
                {
                    badHead = k;
                    badValue = p;
                    return false;
                }
                if (!HeapKnown())
                    break;
                p = *(const uint32_t *)(uintptr_t)p;
            }
        }
        return true;
    }

    static std::string Dump(const uint8_t *from, int bytes)
    {
        std::string hex, text;
        char b[4];
        for (int i = 0; i < bytes; i++)
        {
            std::snprintf(b, sizeof(b), "%02X", from[i]);
            hex += b;
            if ((i & 3) == 3) hex += ' ';
            text += from[i] >= 0x20 && from[i] < 0x7F ? (char)from[i] : '.';
        }
        return hex + "|" + text;
    }

    // The pointers in the C library's own state: the list array, the cached powers of 5 and
    // the last result. A player (Windows beta.25, 15 Dec): the list array pointer itself held
    // text (00740066, UTF-16 "ft"); once the game's field code was loaded there, the library
    // wrote into it and the game stopped on an undefined instruction. Such a pointer is never
    // followed: it is logged and dropped (the library makes a new array).
    static bool PointerOk(uint32_t p, uint32_t bytes)
    {
        if (p == 0)
            return true;
        if (p & 3)
            return false;
        if (!HeapKnown())
            return p >= 0x06000000u && p < 0x08000000u;   // the plugin's own memory
        return p >= (uint32_t)(uintptr_t)fake_heap_start && p + bytes <= (uint32_t)(uintptr_t)fake_heap_end;
    }

    static std::string Around(const char *which, const char *what, const void *field, uint32_t value)
    {
        char head[160];
        std::snprintf(head, sizeof(head), "heapguard: %s %s pointer at %08lX was %08lX, dropped; around it:",
                      which, what, (unsigned long)(uintptr_t)field, (unsigned long)value);
        std::string out = head;
        const uint8_t *base = (const uint8_t *)field;
        for (int off = -96; off < 64; off += 32)
        {
            char at[24];
            std::snprintf(at, sizeof(at), "\n  %+4d ", off);
            out += at + Dump(base + off, 32);
        }
        return out;
    }

    static std::string CheckPointers(struct _reent *r, const char *which)
    {
        std::string out;
        const uint32_t lists = (uint32_t)(uintptr_t)_REENT_MP_FREELIST(r);
        if (!PointerOk(lists, Heads * 4))
        {
            s_damaged++;
            if (s_damaged <= 3) out += Around(which, "number lists", &_REENT_MP_FREELIST(r), lists);
            _REENT_MP_FREELIST(r) = nullptr;
            s_cleared++;
        }
        const uint32_t p5s = (uint32_t)(uintptr_t)_REENT_MP_P5S(r);
        if (!PointerOk(p5s, 8))
        {
            s_damaged++;
            if (s_damaged <= 3) out += (out.empty() ? "" : "\n") + Around(which, "powers of 5", &_REENT_MP_P5S(r), p5s);
            _REENT_MP_P5S(r) = nullptr;
            s_cleared++;
        }
        const uint32_t result = (uint32_t)(uintptr_t)_REENT_MP_RESULT(r);
        if (!PointerOk(result, 8))
        {
            s_damaged++;
            if (s_damaged <= 3) out += (out.empty() ? "" : "\n") + Around(which, "last number", &_REENT_MP_RESULT(r), result);
            _REENT_MP_RESULT(r) = nullptr;
            s_cleared++;
        }
        return out;
    }

    static std::string Check(struct _reent *r, const char *which)
    {
        if (r == nullptr)
            return "";
        const std::string pointers = CheckPointers(r, which);
        void **heads = (void **)_REENT_MP_FREELIST(r);
        if (heads == nullptr)
            return pointers;
        int k = -1;
        uint32_t v = 0;
        if (ListOk(heads, k, v))
            return pointers;
        s_damaged++;
        std::string out;
        if (s_damaged <= 3)
        {
            char head[160];
            std::snprintf(head, sizeof(head), "heapguard: %s number lists at %08lX damaged (head %d -> %08lX), cleared; around them:",
                          which, (unsigned long)(uintptr_t)heads, k, (unsigned long)v);
            out = head;
            // 192 bytes before (the block that ran over, or the one written through a stale
            // pointer), then the 64-byte array itself.
            const uint8_t *base = (const uint8_t *)heads;
            const int from = HeapKnown() && base - 192 < (const uint8_t *)fake_heap_start ? 0 : -192;
            for (int off = from; off < 64; off += 32)
            {
                char at[24];
                std::snprintf(at, sizeof(at), "\n  %+4d ", off);
                out += at + Dump(base + off, 32);
            }
        }
        for (int i = 0; i < Heads; i++)
            heads[i] = nullptr;
        s_cleared++;
        return pointers.empty() ? out : out.empty() ? pointers : pointers + "\n" + out;
    }

    std::string HeapGuardFrame(void)
    {
        std::string a = Check(_REENT, "thread");
        if (_GLOBAL_REENT != _REENT)
        {
            const std::string b = Check(_GLOBAL_REENT, "global");
            if (!b.empty()) a += (a.empty() ? "" : "\n") + b;
        }
        return a;
    }

    std::string HeapGuardStatus(void)
    {
        char t[200];
        std::snprintf(t, sizeof(t), "heapguard: thread lists %08lX, global %08lX, heap %08lX-%08lX, damage found %lu, cleared %lu",
                      (unsigned long)(uintptr_t)_REENT_MP_FREELIST(_REENT), (unsigned long)(uintptr_t)_REENT_MP_FREELIST(_GLOBAL_REENT),
                      (unsigned long)(uintptr_t)fake_heap_start, (unsigned long)(uintptr_t)fake_heap_end,
                      (unsigned long)s_damaged, (unsigned long)s_cleared);
        return t;
    }

    void HeapGuardBreakPointerForTest(void)
    {
        // As a player's log: the list array pointer overwritten with UTF-16 text.
        _REENT_MP_FREELIST(_REENT) = (struct _Bigint **)(uintptr_t)0x00740066u;
    }

    void HeapGuardBreakForTest(void)
    {
        void **heads = (void **)_REENT_MP_FREELIST(_REENT);
        if (heads != nullptr)
            std::memcpy(&heads[1], "nSeassio", 8);
    }
}
