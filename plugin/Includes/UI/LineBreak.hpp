#pragma once

// Where a line of game text may end, for Chinese, Japanese and Korean as well: those run without
// spaces, so a line may also end between two of their characters (not before a closing mark such as
// 。、」！？ nor after an opening one such as 「『（). Text with none of those characters breaks only at
// its spaces, exactly as before. UTF-8 throughout: a break is always at the start of a character,
// never inside one. Pure code: tests/ build it.

#include <cstddef>
#include <string>

namespace OneScreen
{
namespace UI
{
namespace LineBreak
{
    // The code point at `i` (UTF-8), `i` moved past it. A byte that doesn't start a whole character
    // is one U+FFFD; a character is never read past a byte that doesn't continue it.
    inline unsigned Next(const std::string &s, size_t &i)
    {
        const unsigned c = (unsigned char)s[i++];
        if (c < 0x80) return c;
        const int more = c >= 0xF8 ? -1 : c >= 0xF0 ? 3 : c >= 0xE0 ? 2 : c >= 0xC0 ? 1 : -1;
        if (more < 0) return 0xFFFD;
        unsigned cp = more == 3 ? c & 0x07 : more == 2 ? c & 0x0F : c & 0x1F;
        for (int k = 0; k < more; k++)
        {
            if (i >= s.size() || ((unsigned char)s[i] & 0xC0) != 0x80) return 0xFFFD;
            cp = (cp << 6) | ((unsigned char)s[i++] & 0x3F);
        }
        return cp;
    }

    // Full-width (East Asian Wide / Fullwidth): CJK ideographs and punctuation, kana, Hangul, the
    // full-width forms. The system font the apps fall back on for these (Nunito has none) sets each
    // one em wide.
    inline bool IsWide(unsigned cp)
    {
        return (cp >= 0x1100 && cp <= 0x115F)      // Hangul Jamo, leading
            || (cp >= 0x2E80 && cp <= 0x303E)      // CJK radicals, Kangxi, CJK symbols and punctuation
            || (cp >= 0x3041 && cp <= 0x33FF)      // kana, Bopomofo, Hangul compatibility Jamo, CJK compatibility
            || (cp >= 0x3400 && cp <= 0x4DBF)      // CJK extension A
            || (cp >= 0x4E00 && cp <= 0x9FFF)      // CJK ideographs
            || (cp >= 0xA000 && cp <= 0xA4CF)      // Yi
            || (cp >= 0xA960 && cp <= 0xA97F)      // Hangul Jamo extended A
            || (cp >= 0xAC00 && cp <= 0xD7A3)      // Hangul syllables
            || (cp >= 0xF900 && cp <= 0xFAFF)      // CJK compatibility ideographs
            || (cp >= 0xFE10 && cp <= 0xFE19)      // vertical forms
            || (cp >= 0xFE30 && cp <= 0xFE6F)      // CJK compatibility forms, small form variants
            || (cp >= 0xFF01 && cp <= 0xFF60)      // full-width forms
            || (cp >= 0xFFE0 && cp <= 0xFFE6)      // full-width signs
            || (cp >= 0x20000 && cp <= 0x3FFFD);   // CJK extensions B and on
    }

    // A character a line may break before or after without a space: the full-width ones and the
    // half-width kana and Hangul.
    inline bool IsCjk(unsigned cp) { return IsWide(cp) || (cp >= 0xFF61 && cp <= 0xFFDC); }

    // Never at the start of a line: closing brackets and quotes, stops, commas, marks, the small kana,
    // the long-vowel and iteration marks, the ideographic space (it stays at the end of the line).
    inline bool NoBreakBefore(unsigned cp)
    {
        switch (cp)
        {
        case '!': case ')': case ',': case '.': case ':': case ';': case '?': case ']': case '}': case '%':
        case 0x2019: case 0x201D: case 0x2025: case 0x2026: case 0x203C: case 0x2047: case 0x2048: case 0x2049:
        case 0x3000: case 0x3001: case 0x3002: case 0x3005: case 0x3009: case 0x300B: case 0x300D: case 0x300F:
        case 0x3011: case 0x3015: case 0x3017: case 0x3019: case 0x301B: case 0x301C: case 0x301E: case 0x301F:
        case 0x303B: case 0x309B: case 0x309C: case 0x309D: case 0x309E: case 0x30A0: case 0x30FB: case 0x30FC:
        case 0x30FD: case 0x30FE:
        case 0x3041: case 0x3043: case 0x3045: case 0x3047: case 0x3049: case 0x3063: case 0x3083: case 0x3085:
        case 0x3087: case 0x308E: case 0x3095: case 0x3096:
        case 0x30A1: case 0x30A3: case 0x30A5: case 0x30A7: case 0x30A9: case 0x30C3: case 0x30E3: case 0x30E5:
        case 0x30E7: case 0x30EE: case 0x30F5: case 0x30F6:
        case 0xFE50: case 0xFE51: case 0xFE52: case 0xFE54: case 0xFE55: case 0xFE56: case 0xFE57: case 0xFE5A:
        case 0xFE5C: case 0xFE5E:
        case 0xFF01: case 0xFF05: case 0xFF09: case 0xFF0C: case 0xFF0E: case 0xFF1A: case 0xFF1B: case 0xFF1F:
        case 0xFF3D: case 0xFF5D: case 0xFF60: case 0xFF61: case 0xFF63: case 0xFF64: case 0xFF65: case 0xFF70:
        case 0xFF9E: case 0xFF9F:
            return true;
        default:
            return cp >= 0x31F0 && cp <= 0x31FF;   // small katakana for Ainu
        }
    }

    // Never at the end of a line: opening brackets and quotes.
    inline bool NoBreakAfter(unsigned cp)
    {
        switch (cp)
        {
        case '(': case '[': case '{':
        case 0x2018: case 0x201C:
        case 0x3008: case 0x300A: case 0x300C: case 0x300E: case 0x3010: case 0x3014: case 0x3016: case 0x3018:
        case 0x301A: case 0x301D:
        case 0xFE59: case 0xFE5B: case 0xFE5D:
        case 0xFF08: case 0xFF3B: case 0xFF5B: case 0xFF5F: case 0xFF62:
            return true;
        default:
            return false;
        }
    }

    // Hangul: Korean puts spaces between its words and breaks only there, so its syllables are no break.
    inline bool IsHangul(unsigned cp)
    {
        return (cp >= 0x1100 && cp <= 0x11FF) || (cp >= 0x3130 && cp <= 0x318F) || (cp >= 0xA960 && cp <= 0xA97F)
            || (cp >= 0xAC00 && cp <= 0xD7A3) || (cp >= 0xD7B0 && cp <= 0xD7FF) || (cp >= 0xFFA0 && cp <= 0xFFDC);
    }

    // Glue: no-break spaces and joiners, the plain quotes (which side opens is unknown), and the kana
    // voicing marks that belong to the character before them.
    inline bool IsGlue(unsigned cp)
    {
        return cp == 0x00A0 || cp == 0x202F || cp == 0x2060 || cp == 0xFEFF || cp == '"' || cp == '\''
            || cp == 0x3099 || cp == 0x309A || (cp >= 0x302A && cp <= 0x302F);
    }

    // May a line end between `a` and `b` (no space between them)? Only next to a Chinese or Japanese
    // character.
    inline bool CanBreak(unsigned a, unsigned b)
    {
        if (a == ' ' || b == ' ' || a == '\n' || b == '\n') return false;   // spaces are the callers' own breaks
        if (IsGlue(a) || IsGlue(b) || IsHangul(a) || IsHangul(b)) return false;
        return (IsCjk(a) || IsCjk(b)) && !NoBreakBefore(b) && !NoBreakAfter(a);
    }

    // The first place in s[from, to) after its first character where a line may end without a space, or
    // `to`. `from` and `to` start characters.
    inline size_t NextBreak(const std::string &s, size_t from, size_t to)
    {
        if (from >= to) return to;
        size_t i = from;
        unsigned a = Next(s, i);
        while (i < to)
        {
            const size_t at = i;
            const unsigned b = Next(s, i);
            if (CanBreak(a, b)) return at;
            a = b;
        }
        return to;
    }

    // May a line end just before s[at] (no space there)? `at` > 0 starts a character.
    inline bool BreakAt(const std::string &s, size_t at)
    {
        if (at == 0 || at >= s.size() || ((unsigned char)s[at] & 0xC0) == 0x80) return false;
        size_t start = at - 1;
        while (start > 0 && ((unsigned char)s[start] & 0xC0) == 0x80) start--;
        size_t i = start, j = at;
        const unsigned a = Next(s, i);
        if (i != at) return false;   // a broken character: no break inside it
        return CanBreak(a, Next(s, j));
    }

    // The last place a line may end in `s`: a space (to drop with what follows) or between two
    // characters (keep what is before), whichever is later; npos for neither. With no CJK
    // character it is s.rfind(' ').
    inline size_t LastBreak(const std::string &s)
    {
        const size_t space = s.rfind(' ');
        size_t best = space;
        size_t at = space == std::string::npos ? 0 : space + 1;
        while (at < s.size())
        {
            const size_t next = NextBreak(s, at, s.size());
            if (next >= s.size()) break;
            best = next;
            at = next;
        }
        return best;
    }
}
}
}
