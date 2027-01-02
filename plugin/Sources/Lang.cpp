#include "Lang.hpp"

#include <CTRPluginFramework.hpp>

#include <atomic>
#include <cstring>
#include <cstddef>
#include <unordered_map>
#include <vector>

namespace OneScreen
{
namespace Lang
{
    using namespace CTRPluginFramework;

    // The game's text language (0-9): which message GARC it reads, a/0/3/<lang>
    // (as Screens/Map.cpp and UI/Assets.cpp). 2 = English.
    static const u32 LanguageByte = 0x671A10;
    static const char *const GameCodes[10] = { "ja", "ja", "en", "fr", "it", "de", "es", "ko", "zh-Hans", "zh-Hant" };
    static const char *const Folder = "/luma/plugins/00040000001B5000/lang/";

    struct Table
    {
        std::string code;
        std::unordered_map<std::string, std::string> text;
    };
    static std::atomic<const Table *> s_table(nullptr);   // never freed: Get's pointers stay valid
    static std::string s_override;                        // plugin thread
    static std::atomic<bool> s_overrideChanged(true);
    static std::string s_wanted;                          // the code last looked for (plugin thread)
    static std::string s_status = "lang: English (built in)";

    const char *Get(const char *key, const char *english)
    {
        const Table *table = s_table.load(std::memory_order_acquire);
        if (table == nullptr)
            return english;
        const auto it = table->text.find(key);
        return it != table->text.end() && !it->second.empty() ? it->second.c_str() : english;
    }

    void SetOverride(const std::string &code)
    {
        s_override = code == "auto" ? std::string() : code;
        s_overrideChanged.store(true, std::memory_order_release);
    }

    std::string Code(void)
    {
        const Table *table = s_table.load(std::memory_order_acquire);
        return table != nullptr ? table->code : std::string("en");
    }

    std::string Status(void) { return s_status; }

    std::string GameCode(void)
    {
        u8 lang = 0xFF;
        if (!Process::Read8(LanguageByte, lang) || lang > 9)
            return std::string();
        return GameCodes[lang];
    }

    // --- A small JSON reader: { "key": { "text": "...", "note": "..." }, ... } -----------------
    // (also "key": "text"). Enough for the table's own shape; anything else ends the read.

    struct Reader
    {
        const char *p, *end;
        void Space(void) { while (p < end && (*p == ' ' || *p == '\n' || *p == '\r' || *p == '\t')) p++; }
        bool Take(char c) { Space(); if (p < end && *p == c) { p++; return true; } return false; }
        static void Utf8(std::string &out, u32 c)
        {
            if (c < 0x80) out += (char)c;
            else if (c < 0x800) { out += (char)(0xC0 | (c >> 6)); out += (char)(0x80 | (c & 0x3F)); }
            else if (c < 0x10000) { out += (char)(0xE0 | (c >> 12)); out += (char)(0x80 | ((c >> 6) & 0x3F)); out += (char)(0x80 | (c & 0x3F)); }
            else { out += (char)(0xF0 | (c >> 18)); out += (char)(0x80 | ((c >> 12) & 0x3F)); out += (char)(0x80 | ((c >> 6) & 0x3F)); out += (char)(0x80 | (c & 0x3F)); }
        }
        bool Hex4(u32 &c)
        {
            if (end - p < 4) return false;
            c = 0;
            for (int i = 0; i < 4; ++i)
            {
                const char h = *p++;
                if (h >= '0' && h <= '9') c = c * 16 + (h - '0');
                else if (h >= 'a' && h <= 'f') c = c * 16 + (h - 'a' + 10);
                else if (h >= 'A' && h <= 'F') c = c * 16 + (h - 'A' + 10);
                else return false;
            }
            return true;
        }
        bool String(std::string &out)
        {
            out.clear();
            if (!Take('"')) return false;
            while (p < end && *p != '"')
            {
                if ((u8)*p < 0x20) return false;
                if (*p != '\\') { out += *p++; continue; }
                if (++p >= end) return false;
                switch (*p++)
                {
                case 'n': out += '\n'; break;
                case 't': out += '\t'; break;
                case 'r': case 'b': case 'f': break; // existing menu treatment of formatting controls
                case '"': out += '"'; break;
                case '\\': out += '\\'; break;
                case '/': out += '/'; break;
                case 'u':
                {
                    u32 c;
                    if (!Hex4(c) || c == 0) return false; // table's Get returns C strings
                    if (c >= 0xD800 && c <= 0xDBFF)
                    {
                        if (end - p < 2 || *p++ != '\\' || *p++ != 'u') return false;
                        u32 low;
                        if (!Hex4(low) || low < 0xDC00 || low > 0xDFFF) return false;
                        c = 0x10000 + ((c - 0xD800) << 10) + (low - 0xDC00);
                    }
                    else if (c >= 0xDC00 && c <= 0xDFFF) return false;
                    Utf8(out, c);
                    break;
                }
                default: return false;
                }
            }
            return Take('"');
        }
        // Skips any value (for keys we don't use, like "note"). Nesting is capped so a damaged
        // or hostile file can't recurse through the stack.
        bool Skip(int depth = 0)
        {
            Space();
            if (p >= end || depth > 32) return false;
            if (*p == '"') { std::string s; return String(s); }
            if (*p == '{' || *p == '[')
            {
                const char open = *p, close = open == '{' ? '}' : ']';
                p++;
                Space();
                if (Take(close)) return true;
                do
                {
                    if (open == '{') { std::string k; if (!String(k) || !Take(':')) return false; }
                    if (!Skip(depth + 1)) return false;
                } while (Take(','));
                return Take(close);
            }
            // A primitive is one of JSON's three literal words or an ordinary number.
            for (const char *literal : { "true", "false", "null" })
                if (end - p >= (std::ptrdiff_t)std::strlen(literal) && std::memcmp(p, literal, std::strlen(literal)) == 0)
                { p += std::strlen(literal); return true; }
            if (*p == '-') ++p;
            if (p == end) return false;
            const auto digit = [](char c) { return c >= '0' && c <= '9'; };
            if (*p == '0') ++p;
            else if (*p >= '1' && *p <= '9') { do { ++p; } while (p < end && digit(*p)); }
            else return false;
            if (p < end && *p == '.')
            {
                ++p; if (p == end || !digit(*p)) return false;
                do { ++p; } while (p < end && digit(*p));
            }
            if (p < end && (*p == 'e' || *p == 'E'))
            {
                ++p;
                if (p < end && (*p == '+' || *p == '-')) ++p;
                if (p == end || !digit(*p)) return false;
                do { ++p; } while (p < end && digit(*p));
            }
            return true;
        }
    };

    static bool ValidUtf8(const std::string &text)
    {
        for (size_t i = 0; i < text.size();)
        {
            const u8 lead = (u8)text[i++];
            if (lead < 0x80) continue;
            unsigned count;
            u32 cp;
            if (lead >= 0xC2 && lead <= 0xDF) { count = 1; cp = lead & 31u; }
            else if (lead >= 0xE0 && lead <= 0xEF) { count = 2; cp = lead & 15u; }
            else if (lead >= 0xF0 && lead <= 0xF4) { count = 3; cp = lead & 7u; }
            else return false;
            if (count > text.size() - i) return false;
            for (unsigned n = 0; n < count; ++n)
            {
                const u8 next = (u8)text[i++];
                if ((next & 0xC0) != 0x80) return false;
                cp = (cp << 6) | (next & 63u);
            }
            if ((count == 2 && cp < 0x800) || (count == 3 && cp < 0x10000) ||
                cp > 0x10FFFF || (cp >= 0xD800 && cp <= 0xDFFF)) return false;
        }
        return true;
    }

    static bool Parse(const std::string &json, Table &out, std::string &error)
    {
        if (!ValidUtf8(json)) { error = "invalid UTF-8"; return false; }
        Reader r{ json.data(), json.data() + json.size() };
        if (json.size() >= 3 && (u8)json[0] == 0xEF && (u8)json[1] == 0xBB && (u8)json[2] == 0xBF) r.p += 3;   // BOM
        if (!r.Take('{')) { error = "not a JSON object"; return false; }
        if (r.Take('}')) { r.Space(); return r.p == r.end; }
        do
        {
            std::string key, text;
            if (!r.String(key) || !r.Take(':')) { error = "bad key near entry " + std::to_string(out.text.size() + 1); return false; }
            r.Space();
            if (r.p < r.end && *r.p == '"')
            {
                if (!r.String(text)) { error = "bad text for " + key; return false; }
            }
            else if (r.Take('{'))
            {
                if (!r.Take('}'))
                {
                    do
                    {
                        std::string field;
                        if (!r.String(field) || !r.Take(':')) { error = "bad field in " + key; return false; }
                        if (field == "text") { if (!r.String(text)) { error = "bad text for " + key; return false; } }
                        else if (!r.Skip()) { error = "bad value in " + key; return false; }
                    } while (r.Take(','));
                    if (!r.Take('}')) { error = "unclosed entry " + key; return false; }
                }
            }
            else if (!r.Skip()) { error = "bad value for " + key; return false; }
            if (!text.empty())
                out.text[key] = text;
        } while (r.Take(','));
        if (!r.Take('}')) { error = "unclosed table"; return false; }
        r.Space();
        if (r.p != r.end) { error = "extra text after table"; return false; }
        return true;
    }

    static void Load(const std::string &code)
    {
        if (code.empty() || code == "en")
        {
            s_table.store(nullptr, std::memory_order_release);   // the built-in English (the old table is kept, see below)
            s_status = "lang: English (built in)";
            return;
        }
        // Named language files are ordinary single leaf names, never arbitrary paths.
        if (code.size() > 31 || code.find_first_not_of("ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz-") != std::string::npos)
        {
            s_table.store(nullptr, std::memory_order_release);
            s_status = "lang: invalid language name, English";
            return;
        }
        const std::string path = std::string(Folder) + code + ".json";
        File file;
        if (File::Open(file, path, File::READ) != File::SUCCESS)
        {
            s_table.store(nullptr, std::memory_order_release);
            s_status = "lang: no " + path + ", English";
            return;
        }
        std::string json;
        // The shipped tables are under 160 KiB. A selected file is not a reason
        // to reserve arbitrary guest memory. Refuse oversized/unreadable files unchanged.
        constexpr u64 MaxLanguageBytes = 2 * 1024 * 1024;
        const u64 bytes = file.GetSize();
        if (bytes > MaxLanguageBytes)
        {
            file.Close();
            s_table.store(nullptr, std::memory_order_release);
            s_status = "lang: file too large, English";
            return;
        }
        json.resize((size_t)bytes);
        const bool complete = json.empty() || file.Read(&json[0], json.size()) == File::SUCCESS;
        file.Close();
        if (!complete)
        {
            s_table.store(nullptr, std::memory_order_release);
            s_status = "lang: file unreadable, English";
            return;
        }
        Table *table = new (std::nothrow) Table();
        if (table == nullptr)
        {
            s_status = "lang: no memory for " + code + ", English";
            return;
        }
        table->code = code;
        std::string error;
        if (!Parse(json, *table, error))
        {
            delete table;
            s_table.store(nullptr, std::memory_order_release);
            s_status = "lang: " + path + " unreadable (" + error + "), English";
            return;
        }
        // The table stays for good (Get's pointers stay valid), but once per language: switching back
        // to one takes the table it already has, unless its file changed since.
        static std::vector<const Table *> kept;
        for (const Table *old : kept)
            if (old->code == table->code && old->text == table->text)
            {
                delete table;
                s_table.store(old, std::memory_order_release);
                s_status = "lang: " + code + ", " + std::to_string(old->text.size()) + " texts from " + path;
                return;
            }
        kept.push_back(table);
        s_table.store(table, std::memory_order_release);
        s_status = "lang: " + code + ", " + std::to_string(table->text.size()) + " texts from " + path;
    }

    void Update(void)
    {
        static u32 frames = 0;
        // The game's byte settles once the save is loaded; a look twice a second is plenty.
        if (!s_overrideChanged.load(std::memory_order_acquire) && (++frames % 30) != 0)
            return;
        s_overrideChanged.store(false, std::memory_order_release);
        std::string want = s_override;
        if (want.empty())
        {
            u8 lang = 0xFF;
            if (!Process::Read8(LanguageByte, lang) || lang > 9)
                return;   // not known yet: keep what we have
            want = GameCodes[lang];
        }
        if (want == s_wanted)
            return;
        s_wanted = want;
        Load(want);
    }

    std::string Fill(std::string text, std::initializer_list<std::pair<const char *, std::string>> values)
    {
        for (const auto &v : values)
        {
            const std::string token = std::string("{") + v.first + "}";
            for (size_t at = text.find(token); at != std::string::npos; at = text.find(token, at + v.second.size()))
                text.replace(at, token.size(), v.second);
        }
        return text;
    }
}
}
