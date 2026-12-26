#pragma once

// Made-up stand-ins for the game's trade notice (Message_L10, "Attention! ..."), shaped as the game's own in its languages:
// each line after a control code (0x10, 1, a word), the first line, an empty one, then the rest, and as many code units in all.
// The longest (as long as the French one) is 204 units before its end, the English one 165, the Japanese one 97 in ten lines.
// Not the game's words: the shapes alone (lengths, codes, line breaks).
#include <cstdint>
#include <string>
#include <vector>

namespace NoticeSamples
{
    struct Sample { const char *name; std::vector<std::string> lines; int codes; size_t units; };

    inline const std::vector<Sample> &All(void)
    {
        static const std::vector<Sample> all = {
            { "longest", { "Lorem ipsum!", "Dolor sit am\xC3\xA9t, consectetur adipiscing \xC3\xA9lit,", "do \xC3\xA9iusmod tempor incididunt ut labore et",
                           "dolore magna aliqua. Ut \xC3\xA9nim ad minim v\xC3\xA9niam,", "quis nostrud exercitation ullamco laboris." }, 5, 204 },
            { "english", { "Lorem ipsum!", "Dolor sit am\xC3\xA9t, consectetur adipiscing \xC3\xA9lit, sed", "do \xC3\xA9iusmod tempor incididunt ut labore et dolore",
                           "magna aliqua. Ut \xC3\xA9nim ad minim v\xC3\xA9niam et." }, 4, 165 },
            // Ten short lines of full-width kana (three empty), seven of them after a code.
            { "japanese", { "\xE3\x81\x89\xE3\x81\x8C\xE3\x81\x8F\xE3\x81\x92\xE3\x81\x95\xEF\xBC\x81",
                            "",
                            "\xE3\x81\x9B\xE3\x81\x9E\xE3\x81\xA1\xE3\x81\xA4\xE3\x81\xA7\xE3\x81\xAA\xE3\x81\xAD\xE3\x81\xB0\xE3\x81\xB3\xE3\x80\x82",
                            "\xE3\x81\xB9\xE3\x81\xBC\xE3\x81\xBF\xE3\x82\x82\xE3\x80\x82",
                            "",
                            "\xE3\x82\x88\xE3\x82\x8B\xE3\x82\x8E\xE3\x82\x91\xE3\x81\x83\xE3\x81\x86\xE3\x81\x89\xE3\x81\x8C\xE3\x81\x8F\xE3\x81\x92\xE3\x81\x95\xE3\x81\x98\xE3\x81\x9B\xE3\x80\x82",
                            "\xE3\x81\xA1\xE3\x81\xA4\xE3\x81\xA7\xE3\x81\xAA\xE3\x81\xAD\xE3\x81\xB0\xE3\x81\xB3\xE3\x81\xB6\xE3\x81\xB9\xE3\x80\x82",
                            "",
                            "\xE3\x81\xBF\xE3\x82\x82\xE3\x82\x85\xE3\x82\x88\xE3\x82\x8B\xE3\x82\x8E\xE3\x82\x91\xE3\x81\x83\xE3\x81\x86\xE3\x81\x89\xE3\x81\x8C\xE3\x81\x8F\xE3\x81\x92\xE3\x80\x82",
                            "\xE3\x81\x98\xE3\x81\x9B\xE3\x81\x9E\xE3\x81\xA1\xE3\x81\xA4\xE3\x81\xA7\xE3\x81\xAA\xE3\x80\x82" }, 7, 97 },
        };
        return all;
    }

    // UTF-8 to UTF-16 (up to three bytes a character: all these use).
    inline std::vector<uint16_t> Wide(const std::string &s)
    {
        std::vector<uint16_t> out;
        for (size_t i = 0; i < s.size();)
        {
            const unsigned char c = (unsigned char)s[i];
            if (c < 0x80) { out.push_back(c); i += 1; }
            else if (c < 0xE0) { out.push_back((uint16_t)(((c & 0x1F) << 6) | (s[i + 1] & 0x3F))); i += 2; }
            else { out.push_back((uint16_t)(((c & 0x0F) << 12) | ((s[i + 1] & 0x3F) << 6) | (s[i + 2] & 0x3F))); i += 3; }
        }
        return out;
    }

    // As the game holds it: the code units, its end (0) last. The first `codes` non-empty lines start with a code; lines are
    // joined by line breaks; an empty line after the first when it isn't one already.
    inline std::vector<uint16_t> Units(const Sample &s)
    {
        std::vector<std::string> lines = s.lines;
        if (lines.size() > 1 && !lines[1].empty()) lines.insert(lines.begin() + 1, std::string());
        std::vector<uint16_t> out;
        int codes = s.codes;
        for (size_t i = 0; i < lines.size(); i++)
        {
            if (i > 0) out.push_back(0x0A);
            if (!lines[i].empty() && codes > 0) { out.push_back(0x10); out.push_back(1); out.push_back(0xBD02); codes--; }
            for (uint16_t c : Wide(lines[i])) out.push_back(c);
        }
        out.push_back(0);
        return out;
    }

    // What the card says: the lines as one paragraph (each line break a space, as OnlinePlaza.cpp's reader gives it).
    inline std::string Body(const Sample &s)
    {
        std::vector<std::string> lines = s.lines;
        if (lines.size() > 1 && !lines[1].empty()) lines.insert(lines.begin() + 1, std::string());
        std::string out;
        for (size_t i = 0; i < lines.size(); i++) out += (i > 0 ? " " : "") + lines[i];
        return out;
    }
}
