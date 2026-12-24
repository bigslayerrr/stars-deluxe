#include "Screens/BattleFastInput.hpp"

// See BattleFastInput.hpp.

#include <algorithm>
#include <cstdio>
#include <cstdlib>

namespace OneScreen
{
namespace Screens
{
namespace FastInput
{
    static bool Number(const std::string &s, unsigned long &out)
    {
        if (s.empty()) return false;
        char *end = nullptr;
        out = std::strtoul(s.c_str(), &end, 0);
        return end && *end == 0;
    }

    static std::string Trim(const std::string &s)
    {
        size_t a = 0, b = s.size();
        while (a < b && (s[a] == ' ' || s[a] == '\t')) a++;
        while (b > a && (s[b - 1] == ' ' || s[b - 1] == '\t')) b--;
        return s.substr(a, b - a);
    }

    bool ParseReadyByte(const std::string &text, ReadyByte &out)
    {
        const std::string t = Trim(text);
        if (t.empty()) { out = ReadyByte(); return true; }
        const size_t eq = t.find('=');
        if (eq == std::string::npos) return false;
        std::string left = Trim(t.substr(0, eq));
        const std::string right = Trim(t.substr(eq + 1));
        unsigned long off = 0, mask = 0xFF, value = 0;
        const size_t amp = left.find('&');
        if (amp != std::string::npos)
        {
            if (!Number(Trim(left.substr(amp + 1)), mask) || mask == 0 || mask > 0xFF) return false;
            left = Trim(left.substr(0, amp));
        }
        if (!Number(left, off) || off >= 0x400) return false;
        if (!Number(right, value) || value > 0xFF || (value & ~mask) != 0) return false;
        ReadyByte b;
        b.offset = (uint16_t)off;
        b.mask = (uint8_t)mask;
        b.value = (uint8_t)value;
        b.set = true;
        out = b;
        return true;
    }

    std::string ReadyByteText(const ReadyByte &b)
    {
        if (!b.set) return "";
        char buf[40];
        if (b.mask == 0xFF) std::snprintf(buf, sizeof buf, "0x%X=%u", (unsigned)b.offset, (unsigned)b.value);
        else std::snprintf(buf, sizeof buf, "0x%X&0x%X=%u", (unsigned)b.offset, (unsigned)b.mask, (unsigned)b.value);
        return buf;
    }

    const char *ByName(By by)
    {
        return by == By::Byte ? "byte" : by == By::Fallback ? "fallback" : "none";
    }

    bool Arrival::Step(const ReadyByte &cfg, bool byteValid, uint8_t byte, uint32_t fallback)
    {
        if (frames < 0xFFFF) frames++;
        if (ready) return true;
        if (frames >= MinFrames && byteValid && cfg.Matches(byte))
        {
            ready = true;
            by = By::Byte;
        }
        else if (frames >= fallback)
        {
            // The byte never said so (or isn't known): the old still-frame wait, so the fast
            // path is never slower than today.
            ready = true;
            by = By::Fallback;
        }
        return ready;
    }

    std::string Timing::Line(const char *page, uint32_t sentAt, By by, bool fast) const
    {
        char buf[120];
        const long shownToPress = shown && pressed ? (long)pressAt - (long)shownAt : -1;
        const long pressToTap = pressed ? (long)sentAt - (long)pressAt : -1;
        std::snprintf(buf, sizeof buf, "fast-input: %s shown->press %ldf, press->tap %ldf (%s%s)", page, shownToPress, pressToTap,
                      fast ? "" : "off, ", fast ? ByName(by) : "still frames");
        return buf;
    }

    std::vector<Candidate> ReadyCandidates(const std::vector<std::vector<uint8_t>> &frames, size_t max)
    {
        std::vector<Candidate> out;
        if (frames.size() < 4) return out;
        size_t n = frames[0].size();
        for (const auto &f : frames) n = std::min(n, f.size());
        const uint32_t last = (uint32_t)frames.size() - 1;
        for (size_t off = 0; off < n; off++)
        {
            const uint8_t final = frames[last][off];
            // From which frame on it holds its final value to the end.
            uint32_t from = last;
            while (from > 0 && frames[from - 1][off] == final) from--;
            if (from == 0) continue;   // never changed: not a state
            // It must hold for the last quarter at least (a counter still running isn't "arrived"),
            // and not flicker: a byte that changes more than 16 times is a timer or an address.
            if (last - from < frames.size() / 4) continue;
            uint32_t changes = 0;
            for (uint32_t i = 1; i <= from; i++) if (frames[i][off] != frames[i - 1][off]) changes++;
            if (changes > 16) continue;
            out.push_back(Candidate{ (uint16_t)off, final, from });
        }
        std::stable_sort(out.begin(), out.end(), [](const Candidate &a, const Candidate &b) { return a.from < b.from; });
        if (out.size() > max) out.resize(max);
        return out;
    }

    std::string CandidatesLine(const char *page, const std::vector<Candidate> &c)
    {
        std::string s = std::string("fast-input: ready candidates (") + page + "):";
        if (c.empty()) return s + " none";
        char buf[32];
        for (const Candidate &k : c)
        {
            std::snprintf(buf, sizeof buf, " +0x%X=%u@f%u", (unsigned)k.offset, (unsigned)k.value, (unsigned)k.from);
            s += buf;
        }
        return s;
    }
}
}
}
