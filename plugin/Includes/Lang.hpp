#pragma once

#include <initializer_list>
#include <string>
#include <utility>

// Stars Deluxe: our own menu text in the player's language.
//
// Each piece of text sits in the code as TR("key", "English", "note"): the English is the
// fallback and the source of plugin/lang/en.json (tools/lang-extract.py collects every TR
// call, with its note, so the table never drifts from the code). The note is for translators
// (where it shows, how long it may be) and is dropped from the plugin itself.
//
// One language is in memory at a time: lang/<code>.json from the plugin's folder on the SD
// card (/luma/plugins/00040000001B5000/lang/), picked by the game's own language or by
// "language" in usum-onescreen.ini ([display]; auto, en, es, fr, de, it, pt-BR ...). A key a
// file doesn't have, or no file at all, shows the English.
//
// Placeholders are named, {count}, {name}: Lang::Fill puts the values in, so a translation can
// move them within the sentence.
#define TR(key, english, note) (::OneScreen::Lang::Get((key), (english)))

namespace OneScreen
{
namespace Lang
{
    // The text for `key` in the current language, or `english`. The pointer stays valid for
    // the plugin's lifetime (tables are never freed, only replaced).
    const char *Get(const char *key, const char *english);

    // Once per frame from the plugin thread: notices a change of the game's language or of
    // the ini override and loads that language's file (file reads stay out of drawing).
    void Update(void);

    // The ini override ("" or "auto": follow the game).
    void SetOverride(const std::string &code);

    // The language in use ("en" when no file is loaded) and a line for the log.
    std::string Code(void);
    // The game's own language ("de"), whatever the override says; "" while the game hasn't set it yet.
    std::string GameCode(void);
    std::string Status(void);

    // `text` with each {name} replaced by its value.
    std::string Fill(std::string text, std::initializer_list<std::pair<const char *, std::string>> values);

    // --- Numbers as the player's language groups them: money, Exp. Points ---
    // 9,999,999 (en and any other), 9.999.999 (de, es, it, pt-BR), 9 999 999 (fr). French sets a
    // narrow no-break space (U+202F, the game's own E07F), which the new looks' font (Nunito) has
    // not (Record::Text2 swaps it for U+00A0): U+00A0, a whole one, which Nunito has. Digits
    // only: each screen keeps its own money sign where it was.
    inline const char *GroupMark(const std::string &code)
    {
        if (code == "fr") return "\xC2\xA0";
        if (code == "de" || code == "es" || code == "it" || code == "pt-BR") return ".";
        return ",";
    }
    // `digits` (0-9 only) with `code`'s mark before every three from the right.
    inline std::string GroupDigits(std::string digits, const std::string &code)
    {
        const std::string mark = GroupMark(code);
        for (int at = (int)digits.size() - 3; at > 0; at -= 3) digits.insert((size_t)at, mark);
        return digits;
    }
    // `n` grouped for the language in use: Thousands(9999999) is "9.999.999" in German.
    inline std::string Thousands(unsigned long n) { return GroupDigits(std::to_string(n), Code()); }
    // An amount as the game wrote it ("$9,999,999", "9 999 999" with any space, "x12") in the same
    // form as Thousands: its digits, grouped for `code`; "" when it has none.
    inline std::string Regroup(const std::string &text, const std::string &code)
    {
        std::string digits;
        for (char c : text)
            if (c >= '0' && c <= '9') digits += c;
        return GroupDigits(digits, code);
    }
    inline std::string Regroup(const std::string &text) { return Regroup(text, Code()); }
}
}
