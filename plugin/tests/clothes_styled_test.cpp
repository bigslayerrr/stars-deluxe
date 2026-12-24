// The clothing shops and fitting rooms in Alola Edge and Hau'oli Honeycomb (Screens/ClothesStyled.cpp),
// recorded as the host gets them. Both looks x both fonts x 6 languages:
//   - shop, fitting room, question, mirror, an empty category, the longest texts
//   - panels, plates, tabs, pills and hints where the spec has them; every text inside its place, none on another
//   - the player's model stays free (x 760 to 1100), at every picture width
//   - every piece's layer is one UI::Layer takes; the motion rests when it says so, Reduced only fades
//   - the mirror's help split into its pairs, as each language writes it
//
//   clothes_styled_test [lang dir] [art dir] [--dump file [--aspect a]]    (--dump: as JSON, for tools/)
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <functional>
#include <map>
#include <set>
#include <sstream>
#include <string>
#include <vector>

#include "Lang.hpp"
#include "Screens/ClothesStyled.hpp"
#include "UI/Layer.hpp"
#include "Settings.hpp"
#include "UI/Design.hpp"
#include "UI/GameAssets.hpp"
#include "UI/IconService.hpp"
#include "UI/PlateKit.hpp"
#include "UI/PokeIcons.hpp"
#include "UI/Record.hpp"
#include "UI/Slices.hpp"
#include "UI/Theme.hpp"

using namespace OneScreen;

static int failures = 0, checks = 0;
#define CHECK(c) do { checks++; if (!(c)) { std::printf("FAIL %d: %s\n", __LINE__, #c); ++failures; } } while (0)

// --- The icon service, faked: icons 1-6, a plain blob each (ours) ---
namespace { std::vector<UI::PokeIcon> s_icons(7); }
namespace OneScreen { namespace UI { namespace Icons {
    u16 Index(u16 species, u8, u8, bool, std::vector<std::string> &) { return species ? 1 : 0; }
    u16 Index(u16 species, u8, u8, bool) { return species ? 1 : 0; }
    bool Load(const u16 *, u32, std::vector<std::string> &) { return false; }
    bool LoadAndCheck(const u16 *w, bool *ready, u32 count, std::vector<std::string> &)
    {
        for (u32 i = 0; i < count; i++) ready[i] = w[i] != 0;
        return false;
    }
    void Lock(void) {}
    void Unlock(void) {}
    const PokeIcon *Find(u16 index) { return index != 0 && index < s_icons.size() ? &s_icons[index] : nullptr; }
    void Reserve(u32) {}
    Stats GetStats(void) { return Stats{ DefaultIcons, 0, 0, 0, 0, 0 }; }
} } }
static void MakeIcons(void)
{
    static const u8 hue[7][3] = { { 0, 0, 0 }, { 9, 22, 12 }, { 28, 11, 6 }, { 8, 16, 29 }, { 27, 25, 7 }, { 17, 10, 25 }, { 22, 17, 10 } };
    for (int k = 1; k <= 6; k++)
        for (int y = 0; y < 30; y++)
            for (int x = 0; x < 40; x++)
            {
                const float dx = (x - 19.5f) / 12.f, dy = (y - 16.f) / 11.f, r = dx * dx + dy * dy;
                const bool eye = (std::abs(x - 15) < 1 || std::abs(x - 24) < 1) && std::abs(y - 14) < 2;
                const int d = eye ? 6 : r > .8f ? 6 : y < 13 ? -3 : 0;
                const auto c = [&](int i) { const int v = eye ? 2 : hue[k][i] - d; return (u16)(v < 0 ? 0 : v > 31 ? 31 : v); };
                s_icons[k].px[y * 40 + x] = r > 1.f ? 0 : (u16)(c(0) << 11 | c(1) << 6 | c(2) << 1 | 1);
            }
}

// --- Lang from plugin/lang/<code>.json ---
namespace
{
    std::map<std::string, std::map<std::string, std::string>> s_tables;
    const std::map<std::string, std::string> *s_current = nullptr;
    std::string s_code = "en";

    struct Json
    {
        const std::string &s;
        size_t i = 0;
        bool ok = true;
        explicit Json(const std::string &text) : s(text) {}
        void Ws() { while (i < s.size() && (s[i] == ' ' || s[i] == '\n' || s[i] == '\r' || s[i] == '\t')) i++; }
        bool Eat(char c) { Ws(); if (i < s.size() && s[i] == c) { i++; return true; } return false; }
        static void Utf8(std::string &out, unsigned cp)
        {
            if (cp < 0x80) out += (char)cp;
            else if (cp < 0x800) { out += (char)(0xC0 | (cp >> 6)); out += (char)(0x80 | (cp & 0x3F)); }
            else { out += (char)(0xE0 | (cp >> 12)); out += (char)(0x80 | ((cp >> 6) & 0x3F)); out += (char)(0x80 | (cp & 0x3F)); }
        }
        std::string Str()
        {
            std::string out;
            if (!Eat('"')) { ok = false; return out; }
            while (i < s.size() && s[i] != '"')
            {
                if (s[i] != '\\') { out += s[i++]; continue; }
                i++;
                const char e = i < s.size() ? s[i++] : 0;
                if (e == 'n') out += '\n';
                else if (e == 'u')
                {
                    unsigned v = 0;
                    for (int k = 0; k < 4 && i < s.size(); k++, i++)
                    {
                        const char c = s[i];
                        v = v * 16 + (c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : c >= 'A' && c <= 'F' ? c - 'A' + 10 : 0);
                    }
                    Utf8(out, v);
                }
                else out += e;
            }
            i++;
            return out;
        }
    };

    bool LoadTable(const std::string &dir, const std::string &code)
    {
        std::ifstream f(dir + "/" + code + ".json", std::ios::binary);
        if (!f) return false;
        std::stringstream ss;
        ss << f.rdbuf();
        const std::string text = ss.str();
        Json j(text);
        std::map<std::string, std::string> table;
        if (!j.Eat('{')) return false;
        while (j.ok && !j.Eat('}'))
        {
            const std::string key = j.Str();
            if (!j.Eat(':') || !j.Eat('{')) return false;
            while (j.ok && !j.Eat('}'))
            {
                const std::string field = j.Str();
                if (!j.Eat(':')) return false;
                const std::string value = j.Str();
                if (field == "text") table[key] = value;
                j.Eat(',');
            }
            j.Eat(',');
        }
        if (!j.ok) return false;
        s_tables[code] = table;
        return true;
    }
    void UseLanguage(const std::string &code)
    {
        s_code = code;
        auto it = s_tables.find(code);
        s_current = code == "en" || it == s_tables.end() ? nullptr : &it->second;
    }
}
namespace OneScreen { namespace Lang {
    const char *Get(const char *key, const char *english)
    {
        if (s_current != nullptr)
        {
            auto it = s_current->find(key);
            if (it != s_current->end() && !it->second.empty()) return it->second.c_str();
        }
        return english;
    }
    void Update(void) {}
    void SetOverride(const std::string &) {}
    std::string Code(void) { return s_code; }
    std::string Status(void) { return "lang: " + s_code + " (host test)"; }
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
} }

// --- A synthetic game font: our own table of the advances our mockups measure with (menus/fit.js:
// the wider of the two fonts, letter by letter); the glyphs are solid blocks. ---
static void Put16(std::vector<u8> &b, size_t at, u32 v) { if (b.size() < at + 2) b.resize(at + 2); b[at] = (u8)v; b[at + 1] = (u8)(v >> 8); }
static void Put32(std::vector<u8> &b, size_t at, u32 v) { Put16(b, at, v & 0xFFFF); Put16(b, at + 2, v >> 16); }
static void PutStr(std::vector<u8> &b, size_t at, const char *s) { for (size_t i = 0; s[i]; i++) { if (b.size() <= at + i) b.resize(at + i + 1); b[at + i] = (u8)s[i]; } }
static const u8 Advances[] = { 4, 4, 8, 10, 9, 14, 11, 4, 6, 6, 8, 8, 4, 6, 4, 6, 9, 9, 9, 9, 9, 9, 9, 9, 9, 9, 4, 4, 8, 9, 8, 8, 13, 11, 10, 10, 11, 9, 8, 10, 11, 5, 6, 10, 8, 12, 11, 11, 10, 11, 10, 9, 9, 10, 11, 16, 10, 9, 9, 6, 6, 6, 9, 7, 6, 8, 9, 7, 9, 8, 6, 9, 9, 4, 4, 8, 5, 13, 9, 9, 9, 9, 6, 7, 6, 9, 8, 12, 8, 8, 7, 6, 5, 6, 8, 11, 11, 11, 11, 11, 11, 14, 10, 9, 9, 9, 9, 5, 5, 5, 5, 11, 11, 11, 11, 11, 11, 11, 15, 11, 10, 10, 10, 10, 9, 10, 10, 8, 8, 8, 8, 8, 8, 12, 7, 8, 8, 8, 8, 4, 4, 4, 4, 9, 9, 9, 9, 9, 9, 9, 15, 9, 9, 9, 9, 9, 8, 9, 8 };   // 0x20-0x7E, 0xC0-0xFF; ascent 15
static std::vector<u8> MakeFont(void)
{
    std::vector<u16> codes;
    for (u16 c = 0x20; c <= 0x7E; c++) codes.push_back(c);
    for (u16 c = 0xC0; c <= 0xFF; c++) codes.push_back(c);
    const u8 cellW = 16, cellH = 21;
    const u16 cols = 16, rows = (u16)((codes.size() + 15) / 16);
    const u32 glyphs = (u32)cols * rows, sheetW = ((cellW + 1) * cols + 7) / 8 * 8, sheetH = (1 + rows * (cellH + 1) + 7) / 8 * 8;
    const u32 sheetSize = sheetW * sheetH / 2;
    std::vector<u8> b(0x80, 0);
    PutStr(b, 0, "FFNT"); Put16(b, 4, 0xFEFF); Put16(b, 6, 0x14); Put32(b, 8, 0x04000000); Put16(b, 0x10, 4);
    PutStr(b, 0x14, "FINF"); Put32(b, 0x18, 0x20);
    b[0x1C] = 1; b[0x1D] = cellH; b[0x1E] = cellW; b[0x1F] = 15;
    Put16(b, 0x20, cellH + 2); Put16(b, 0x22, 0);
    b[0x24] = 0; b[0x25] = cellW; b[0x26] = (u8)(cellW + 1); b[0x27] = 1;
    PutStr(b, 0x34, "TGLP"); Put32(b, 0x38, 0x20); Put32(b, 0x28, 0x3C);
    b[0x3C] = cellW; b[0x3D] = cellH; b[0x3E] = 1; b[0x3F] = cellW;
    Put32(b, 0x40, sheetSize); Put16(b, 0x44, 15); Put16(b, 0x46, UI::SheetFormatA4);
    Put16(b, 0x48, cols); Put16(b, 0x4A, rows); Put16(b, 0x4C, sheetW); Put16(b, 0x4E, sheetH); Put32(b, 0x50, 0x80);
    b.resize(0x80 + sheetSize, 0xFF);
    const size_t cwdh = b.size();
    PutStr(b, cwdh, "CWDH"); Put32(b, cwdh + 4, 0x10 + glyphs * 3); Put16(b, cwdh + 8, 0); Put16(b, cwdh + 10, glyphs - 1); Put32(b, cwdh + 12, 0);
    b.resize(cwdh + 16);
    for (u32 g = 0; g < glyphs; g++) { const u8 a = g < sizeof(Advances) ? Advances[g] : 9; b.push_back(0); b.push_back((u8)(a - 1)); b.push_back(a); }
    b.resize((b.size() + 3) / 4 * 4);
    Put32(b, 0x2C, (u32)cwdh + 8);
    const size_t scan = b.size();
    PutStr(b, scan, "CMAP"); Put32(b, scan + 4, 0x18 + (u32)codes.size() * 4);
    Put16(b, scan + 8, 0); Put16(b, scan + 10, 0xFFFF); Put16(b, scan + 12, 2); Put32(b, scan + 16, 0); Put16(b, scan + 20, (u32)codes.size());
    for (size_t k = 0; k < codes.size(); k++) { Put16(b, scan + 22 + k * 4, codes[k]); Put16(b, scan + 24 + k * 4, (u32)k); }
    b.resize(scan + 0x18 + codes.size() * 4);
    Put32(b, 0x30, (u32)scan + 8);
    Put32(b, 0x0C, (u32)b.size());
    return b;
}
static UI::GameFont s_font;
static const UI::GameFont *FontSource(void) { return &s_font; }
static UI::GameAssets s_assets;
static const char *const Codes[6] = { "en", "de", "es", "it", "pt-BR", "fr" };

// --- What the host is handed, back in 1080p mockup px ---
struct Box { float x0, y0, x1, y1; };
struct Op
{
    enum Kind { Text, Slice, Fill, Image, Line, Path, Asset } kind = Text;
    Box b = {};
    float x = 0, base = 0, size = 0, fit = 0, spacing = 0, rim = 0, drop = 0;
    int weight = 0; bool italic = false, game = false; char align = 'l';
    u32 colour = 0, ink = 0, address = 0;
    int src[4] = {}; float radius = 0; int alpha = 255;
    std::vector<float> xy;      // Line, Path
    std::string s;
};
static u32 s_lastUsed = 0;
static std::vector<UI::Theme::PromptHit> s_hits;
static std::vector<u8> s_raw;
static std::vector<Op> Ops(const std::function<void(UI::Canvas &)> &draw)
{
    using namespace OneScreen::UI;
    std::vector<Op> out;
    Record::Block &block = Record::BlockForTest();
    Record::Init();
    static std::vector<u8> pixels(400 * 240 * 3, 0);
    const Surface surface{ pixels.data(), 3, 400 * 3, PixelFormat::BGR8, 400, 240 };
    static int owner = 0;
    const int slot = Record::Begin(&owner, Rect{ 0, 0, 400, 240 }, 0);
    CHECK(slot >= 0);
    if (slot < 0) return out;
    Canvas canvas(surface);
    canvas.SetRecord(slot);
    s_hits.clear();
    Theme::CapturePrompts(&s_hits);
    draw(canvas);
    Theme::CapturePrompts(nullptr);
    const Record::Slot &rs = block.slot[slot];
    CHECK((rs.flags & Record::SlotOverflow) == 0);
    s_lastUsed = rs.used;
    s_raw.assign(rs.data, rs.data + rs.used);
    const auto s16 = [](const u8 *p) { return (float)(int16_t)(p[0] | p[1] << 8); };
    const auto u32At = [](const u8 *p) { return (u32)p[0] | (u32)p[1] << 8 | (u32)p[2] << 16 | (u32)p[3] << 24; };
    const auto X = [&](const u8 *p) { return s16(p) / 8.f * 4.5f + 60.f; };
    const auto L = [&](const u8 *p) { return s16(p) / 8.f * 4.5f; };
    for (u32 at = 0; at + 4 <= rs.used;)
    {
        const u8 *d = rs.data + at;
        const u32 size = (u32)d[1] * 4;
        if (size < 4 || at + size > rs.used) break;
        at += size;
        Op o;
        if (d[0] == Record::OpFillRect)
        {
            o.kind = Op::Fill; o.radius = L(d + 2); o.colour = u32At(d + 12);
            o.b = { X(d + 4), L(d + 6), X(d + 4) + L(d + 8), L(d + 6) + L(d + 10) };
        }
        else if (d[0] == Record::OpLine)
        {
            o.kind = Op::Line; o.size = L(d + 2); o.colour = u32At(d + 12);
            o.xy = { X(d + 4), L(d + 6), X(d + 8), L(d + 10) };
        }
        else if (d[0] == Record::OpPath)
        {
            o.kind = Op::Path; o.colour = u32At(d + 4);
            const int n = d[2] | d[3] << 8;
            for (int i = 0; i < n; i++) { o.xy.push_back(X(d + 8 + 4 * i)); o.xy.push_back(L(d + 10 + 4 * i)); }
        }
        else if (d[0] == Record::OpGradient)
        {
            o.kind = Op::Fill; o.radius = L(d + 2); o.colour = u32At(d + 16);
            o.b = { X(d + 4), L(d + 6), X(d + 4) + L(d + 8), L(d + 6) + L(d + 10) };
        }
        else if (d[0] == Record::OpText)
        {
            // Edge's plates and hints: the host fits the line to its box.
            o.kind = Op::Text; o.s.assign((const char *)d + 20, d[3]); o.align = 'l'; o.weight = 900;
            const float w = L(d + 8), h = L(d + 10), mid = L(d + 6) + h / 2.f;
            Plate::Font f; f.size = 33.f; f.weight = 900;
            o.size = std::min(h * 0.82f, 33.f * w / std::max(1.f, Plate::TextWidth(o.s, f)));
            o.x = X(d + 4); o.base = mid + o.size * 0.36f; o.b = { o.x, mid - o.size * 0.36f, o.x + w, o.base };
            o.colour = u32At(d + 12); o.ink = u32At(d + 16); o.rim = 2.6f; o.drop = 0.f;
        }
        else if (d[0] == Record::OpSlice)
        {
            o.kind = Op::Slice; o.alpha = d[2]; o.s.assign((const char *)d + 20, d[3]);
            o.b = { X(d + 4), L(d + 6), X(d + 4) + L(d + 8), L(d + 6) + L(d + 10) };
            for (int i = 0; i < 4; i++) o.src[i] = (int)s16(d + 12 + 2 * i);
        }
        else if (d[0] == Record::OpAsset)
        {
            o.kind = Op::Asset; o.s.assign((const char *)d + 20, d[3]); o.alpha = d[15];
            o.b = { X(d + 4), L(d + 6), X(d + 4) + L(d + 8), L(d + 6) + L(d + 10) };
        }
        else if (d[0] == Record::OpImage)
        {
            o.kind = Op::Image; o.address = u32At(d + 20); o.colour = u32At(d + 32);
            o.b = { X(d + 4), L(d + 6), X(d + 4) + L(d + 8), L(d + 6) + L(d + 10) };
        }
        else if (d[0] == Record::OpText2)
        {
            o.kind = Op::Text; o.s.assign((const char *)d + 24, d[3]);
            o.italic = d[2] & 1; o.game = (d[2] & 0x0F) > 1; o.align = d[2] & 0x10 ? 'l' : d[2] & 0x20 ? 'r' : 'c';
            const float left = X(d + 4), box = L(d + 8);
            o.x = o.align == 'l' ? left : o.align == 'r' ? left + box : left + box / 2.f;
            o.fit = d[2] & 0x40 ? box : 0.f;
            o.base = L(d + 6); o.size = L(d + 10); o.colour = u32At(d + 12); o.ink = u32At(d + 16);
            o.weight = d[20] * 10; o.rim = d[21] / 10.f; o.drop = d[22] / 10.f; o.spacing = d[23] / 10.f;
            Plate::Font f; f.size = o.size; f.weight = (u16)o.weight; f.spacing = o.spacing;
            const float w = Plate::TextWidth(o.s, f), x = o.align == 'l' ? o.x : o.align == 'r' ? o.x - w : o.x - w / 2.f;
            o.b = { x, o.base - 0.705f * o.size, x + w, o.base };
        }
        else
            continue;
        if (!o.xy.empty())
        {
            o.b = { o.xy[0], o.xy[1], o.xy[0], o.xy[1] };
            for (size_t i = 0; i < o.xy.size(); i += 2)
                o.b = { std::min(o.b.x0, o.xy[i]), std::min(o.b.y0, o.xy[i + 1]), std::max(o.b.x1, o.xy[i]), std::max(o.b.y1, o.xy[i + 1]) };
        }
        out.push_back(o);
    }
    Record::Hide(&owner);
    return out;
}
static bool Meet(const Box &a, const Box &b, float slack = 0.6f)
{
    return a.x0 < b.x1 - slack && b.x0 < a.x1 - slack && a.y0 < b.y1 - slack && b.y0 < a.y1 - slack;
}
static bool In(const Box &a, const Box &b, float slack = 0.6f)
{
    return a.x0 >= b.x0 - slack && a.y0 >= b.y0 - slack && a.x1 <= b.x1 + slack && a.y1 <= b.y1 + slack;
}

static int s_problems = 0;
static std::set<std::string> s_slicesUsed;
static float s_smallest = 100.f;
static std::string s_smallestText;

// --- JSON for the picture tool ---
static std::string Quote(const std::string &s) { std::string o = "\""; for (char c : s) { if (c == '"' || c == '\\') o += '\\'; o += c; } return o + "\""; }
static void Dump(FILE *f, const std::string &name, const std::vector<Op> &ops)
{
    static bool first = true;
    std::fprintf(f, "%s{\"name\":%s,\"ops\":[", first ? "" : ",\n", Quote(name).c_str());
    first = false;
    for (size_t i = 0; i < ops.size(); i++)
    {
        const Op &o = ops[i];
        std::fprintf(f, "%s{\"k\":%d,\"b\":[%.3f,%.3f,%.3f,%.3f],\"c\":%u,\"a\":%d", i ? "," : "", (int)o.kind, o.b.x0, o.b.y0, o.b.x1, o.b.y1, o.colour, o.alpha);
        if (!o.xy.empty())
        {
            std::fprintf(f, ",\"z\":%.3f,\"xy\":[", o.size);
            for (size_t j = 0; j < o.xy.size(); j++) std::fprintf(f, "%s%.3f", j ? "," : "", o.xy[j]);
            std::fprintf(f, "]");
        }
        if (o.kind == Op::Fill) std::fprintf(f, ",\"r\":%.2f", o.radius);
        if (o.kind == Op::Slice) std::fprintf(f, ",\"s\":%s,\"src\":[%d,%d,%d,%d]", Quote(o.s).c_str(), o.src[0], o.src[1], o.src[2], o.src[3]);
        if (o.kind == Op::Asset) std::fprintf(f, ",\"s\":%s", Quote(o.s).c_str());
        if (o.kind == Op::Text)
            std::fprintf(f, ",\"s\":%s,\"x\":%.3f,\"y\":%.3f,\"z\":%.3f,\"w\":%d,\"i\":%d,\"al\":\"%c\",\"ls\":%.1f,\"rim\":%.1f,\"drop\":%.1f,\"ink\":%u", Quote(o.s).c_str(),
                         o.x, o.base, o.size, o.weight, o.italic, o.align, o.spacing, o.rim, o.drop, o.ink);
        if (o.kind == Op::Image)
        {
            // The host reads the pixels at the address; here: which of our icons, or the grey copy.
            const u16 *px = nullptr;
            for (const UI::PokeIcon &icon : s_icons) if ((u32)(uintptr_t)icon.px == o.address) px = icon.px;
            std::fprintf(f, ",\"px\":[");
            static std::vector<u16> grey(1200);
            if (px == nullptr)
            {
                UI::Plate::GreyForTest((u32)o.address, grey.data());
                px = grey.data();
            }
            for (int k = 0; k < 1200; k++) std::fprintf(f, "%s%u", k ? "," : "", px[k]);
            std::fprintf(f, "]");
        }
        std::fprintf(f, "}");
    }
    std::fprintf(f, "]}");
}


// --- Scenes ---
using Screens::ClothesClock;
using Screens::ClothesPart;
using Screens::ClothesView;
struct Scene { std::string name; ClothesView v; };
static const char *LookName(bool honey) { return honey ? "honeycomb" : "edge"; }
static const ClothesPart Parts[5] = { ClothesPart::List, ClothesPart::Card, ClothesPart::Ask, ClothesPart::Keys, ClothesPart::Mirror };

static KisekaeRow Row(const std::string &name, const std::string &colour, const std::string &price, bool bought = false, bool fresh = false, int check = -1)
{
    KisekaeRow r;
    r.name = name; r.colour = colour; r.price = price; r.bought = bought; r.fresh = fresh; r.check = check;
    return r;
}
// Our own words, as long as the game's rows allow (40 letters).
static std::vector<Scene> Scenes(void)
{
    ClothesView shop;
    shop.rows = { Row("Striped Tank Top", "White", "1,980"), Row("Casual Shirt", "Navy Blue", "2,480", false, true), Row("Sports Jacket", "Red", "12,800", false, true),
                  Row("Plain T-Shirt", "Lime Green", "", true), Row("Polo Shirt", "Black", "4,980") };
    shop.cursor = 2; shop.tab = 0; shop.tabs = 8;
    shop.message = "What would you like to look at?";
    shop.below = true;
    ClothesView big = shop;
    big.rows = { Row("Kurzarmhemd mit gro\xC3\x9F" "em Blumenmuster XL", "Dunkles Himmelblau", "1,250,000", false, true), Row("Wunderbar warme Winterjacke mit Kapuze M", "Mitternachtsblau", "999,999", true, true),
                 Row("Gestreiftes Tr\xC3\xA4gerhemd", "Limettengr\xC3\xBCn", "1,980"), Row("Sportjacke", "Rot", "12,800", true), Row("Strickpullover", "Schwarz", "4,980"),
                 Row("Regenjacke", "Gelb", "8,800"), Row("Hemd", "Wei\xC3\x9F", "2,000") };
    big.cursor = 1; big.tab = 7; big.above = false;
    ClothesView thanks = shop;
    thanks.message = "Vielen Dank f\xC3\xBCr deinen Einkauf! Komm uns bald wieder besuchen, wir haben immer neue Sachen f\xC3\xBCr dich!";
    ClothesView price = shop;
    price.question = "That will be 12,800 for this one. OK?";
    price.choices = { "Yes", "No" }; price.choice = 0;
    ClothesView wear = shop;
    wear.question = "Would you like to put on your latest purchases right away?";
    wear.choices = { "Yes, please", "No, thank you", "Look again" }; wear.choice = 1;
    ClothesView room;
    room.rows = { Row("Striped Tank Top", "White", "", false, false, 0), Row("Casual Shirt", "Navy Blue", "", false, false, 1), Row("Sports Jacket with a long name", "Dark sky blue", "", false, false, 0),
                  Row("Plain T-Shirt", "Lime", "", false, false, 0), Row("Polo Shirt", "", "", false, false, 0), Row("Shirt", "Red", "") };
    room.cursor = 5; room.tab = 3; room.tabs = 8; room.dressing = true; room.above = true;
    room.buttonY = "Check mirror"; room.buttonX = "Change clothes";
    ClothesView said = room;
    said.cursor = 1; said.message = "Take your time and choose what you like."; said.buttonY = ""; said.buttonX = "Kleidung jetzt wechseln";
    ClothesView outfit = room;
    outfit.question = "Is it all right to change into this outfit and leave the fitting room now?";
    outfit.choices = { "Yes", "No" }; outfit.choice = 1;
    ClothesView empty = room;
    empty.rows.clear(); empty.cursor = -1; empty.above = false; empty.tab = 2; empty.empty = "There are no socks you could choose here.";
    ClothesView five = empty;
    five.tabs = 5; five.tab = 1; five.buttonX = five.buttonY = "";
    ClothesView mirror;
    mirror.mirrorTitle = "Check mirror";
    mirror.help = { "Y Button:", "Zoom", "Circle Pad / +Control Pad:", "Turn around and look at your", "outfit from every side", "B Button:", "Back" };
    mirror.dressing = true;
    return { { "shop", shop }, { "long", big }, { "thanks", thanks }, { "price", price }, { "latest", wear }, { "room", room }, { "room says", said }, { "outfit", outfit },
             { "empty", empty }, { "five", five }, { "mirror", mirror } };
}
static std::vector<Op> Draw(ClothesPart part, const ClothesView &v, bool honey, const ClothesClock &c = ClothesClock(), bool leaving = false)
{
    return Ops([&](UI::Canvas &cv) { DrawClothes(cv, part, v, honey, c, leaving); });
}
static std::vector<Op> All(const ClothesView &v, bool honey, const ClothesClock &c = ClothesClock())
{
    std::vector<Op> out;
    for (ClothesPart p : Parts) { const std::vector<Op> a = Draw(p, v, honey, c); out.insert(out.end(), a.begin(), a.end()); }
    return out;
}

static Box At(float x, float y, float w, float h) { return Box{ x, y, x + w, y + h }; }
static bool Same(const Box &a, const Box &b, float by = 1.2f) { return std::fabs(a.x0 - b.x0) < by && std::fabs(a.y0 - b.y0) < by && std::fabs(a.x1 - b.x1) < by && std::fabs(a.y1 - b.y1) < by; }
static int Count(const std::vector<Op> &ops, const std::string &name) { int n = 0; for (const Op &o : ops) n += o.kind == Op::Slice && o.s == name; return n; }
// The shape of the slice drawn in `pieces` parts from ops[at] on.
static Box Whole(const std::vector<Op> &ops, size_t at, size_t pieces)
{
    Box b{ 1e9f, 1e9f, -1e9f, -1e9f };
    for (size_t i = at; i < at + pieces && i < ops.size(); i++)
    {
        const Op &o = ops[i];
        const UI::Slices::Info *s = UI::Slices::Find(o.s.c_str());
        if (s == nullptr) return b;
        const float k = (o.b.y1 - o.b.y0) / s->pngH;
        b.y0 = o.b.y0 - s->oy * k; b.y1 = b.y0 + s->shapeH * k;
        if (o.src[0] == 0) b.x0 = o.b.x0 - s->ox * k;
        if (o.src[0] + o.src[2] == s->pngW) b.x1 = o.b.x1 - (s->pngW - s->shapeW + s->ox) * k;
    }
    return b;
}
static bool Stands(const std::vector<Op> &ops, const std::string &name, const Box &at, size_t pieces = 1)
{
    for (size_t i = 0; i < ops.size(); i++) if (ops[i].kind == Op::Slice && ops[i].s == name && Same(Whole(ops, i, pieces), at)) return true;
    return false;
}
static bool Shows(const std::vector<Op> &ops, const std::string &text) { for (const Op &o : ops) if (o.kind == Op::Text && o.s == text) return true; return false; }

static void LayoutOf(const std::string &where, const ClothesView &v, bool honey)
{
    const auto bad = [&](const std::string &what) { if (s_problems++ < 40) std::printf("  %s: %s\n", where.c_str(), what.c_str()); };
    const std::string own = honey ? "hc_" : "";
    const bool ask = !v.choices.empty(), mirror = !v.help.empty(), longMessage = where.find("/thanks") != std::string::npos;
    CHECK(ClothesShows(v, ClothesPart::List) == !mirror && ClothesShows(v, ClothesPart::Mirror) == mirror && ClothesShows(v, ClothesPart::Ask) == ask);
    CHECK(ClothesShows(v, ClothesPart::Card) == (!ask && !mirror && (v.dressing ? !v.message.empty() : true)));
    // Every text of a piece stands inside one of its places.
    std::vector<std::pair<Box, std::string>> all;
    for (ClothesPart part : Parts)
    {
        const std::vector<Op> ops = Draw(part, v, honey);
        CHECK(ops.empty() == !ClothesShows(v, part));
        if (ops.empty()) continue;
        std::vector<Box> places;
        for (const Op &o : ops) if (o.kind == Op::Slice) { s_slicesUsed.insert(o.s); CHECK(UI::Slices::Find(o.s.c_str()) != nullptr); }
        // Chips and pills hold their own words.
        std::vector<Box> chips;
        for (size_t i = 0; i < ops.size(); i++)
        {
            if (ops[i].kind == Op::Slice && ops[i].s == "chip_46")
            {
                const size_t n = part == ClothesPart::Keys && chips.size() == (size_t)(!v.buttonY.empty()) + (size_t)(!v.buttonX.empty()) ? 5 : 3;     // L and R share one
                chips.push_back(Whole(ops, i, 3)); places.push_back(chips.back()); i += n - 1;
            }
            else if (ops[i].kind == Op::Fill && std::fabs(ops[i].b.y1 - ops[i].b.y0 - 28.f) < 0.7f && ops[i].b.x1 - ops[i].b.x0 > 30.f) places.push_back(ops[i].b);
        }
        if (part == ClothesPart::List)
        {
            const Box panel = v.dressing ? At(1190.f, 54.f, honey ? 700.f : 780.f, 730.f) : At(1190.f, 54.f, honey ? 700.f : 880.f, 972.f);
            CHECK(v.dressing ? Stands(ops, own + "bl_talk_list_9", panel, honey ? 3 : 2) : Stands(ops, own + "bl_panel", panel, honey ? 3 : 1));
            CHECK(Stands(ops, own + "f_title", At(honey ? 1822.f : 1106.f, honey ? 2.f : 0.f, 110.f, 110.f)));
            CHECK(Stands(ops, "cl_left_32x36", At(1232.f, 178.f, 32.f, 36.f)) && Stands(ops, "cl_right_32x36", At(1814.f, 178.f, 32.f, 36.f)));
            places.push_back(Box{ 1284.f, 172.f, 1794.f, 220.f });
            static const char *const Icons[8] = { "tops", "bottoms", "socks", "shoes", "bags", "hats", "eyewear", "accessories" };
            static const float Mids[8] = { 1260.f, 1340.f, 1419.f, 1499.f, 1579.f, 1659.f, 1738.f, 1818.f };
            for (int i = 0; i < 8; i++)
            {
                const std::string icon = std::string("cl_") + Icons[i];
                const bool big = v.tabs == 8 && i == v.tab;
                CHECK(Count(ops, icon + "_37") == (v.tabs == 8 && !big ? 1 : 0) && Count(ops, own + icon + "_46") == (big ? 1 : 0));
                if (v.tabs == 8) CHECK(big ? Stands(ops, own + icon + "_46", At(Mids[i] - 23.f, 99.f, 46.f, 46.f)) : Stands(ops, icon + "_37", At(Mids[i] - 18.f, 104.f, 37.f, 37.f)));
            }
            const int n = (int)v.rows.size(), first = n > 5 ? std::max(0, std::min(n - 5, v.cursor - 2)) : 0, count = std::min(n, 5);
            const float top = v.dressing ? 230.f : 234.f, pitch = v.dressing ? 84.f : 128.f, h = v.dressing ? 72.f : 108.f;
            const std::string plate = own + (v.dressing ? "b_row" : "b_party"), gold = plate + (ask ? "_gold" : "_gold_sel");
            CHECK(Screens::ClothesPlace(v) == (v.cursor < 0 ? -1 : v.cursor - first));
            CHECK(Count(ops, gold) == (v.cursor >= 0 ? 3 : 0) && Count(ops, plate) == 3 * (count - (v.cursor >= 0 ? 1 : 0)));
            for (int i = 0; i < count; i++)
            {
                const Box row = At(1224.f, top + pitch * i, 630.f, h);
                const bool on = first + i == v.cursor;
                CHECK(Stands(ops, on ? gold : plate, row, 3));
                CHECK(Shows(ops, v.rows[first + i].name));
                places.push_back(Box{ row.x0 + 45.f, row.y0 + 6.f, row.x0 + 588.f, row.y1 - 6.f });
                if (v.dressing && v.rows[first + i].check >= 0) CHECK(Stands(ops, v.rows[first + i].check ? "cl_tick_40" : "cl_box_40", At(1270.f, row.y0 + 16.f, 40.f, 40.f)));
                if (!v.dressing) CHECK(Stands(ops, own + "bl_talk_coin", At(1780.f, row.y0 + 61.f, 30.f, 30.f)) == !v.rows[first + i].bought);
                for (const Op &t : ops)
                    if (t.kind == Op::Text && In(t.b, row) && t.s == v.rows[first + i].name)
                    {
                        CHECK((t.rim > 0.f) == !on);
                        if (on) CHECK((t.colour & 0xFFFFFF) == (honey ? 0x301014u : 0x30150Bu));
                    }
            }
            CHECK(Stands(ops, own + "bl_talk_prev", At(1517.f, 34.f, 44.f, 40.f)) == (v.above || first > 0));
            CHECK(Stands(ops, own + "bl_talk_next", At(1517.f, v.dressing ? 764.f : 872.f, 44.f, 40.f)) == (v.below || first + count < n));
            if (n == 0) { CHECK(Stands(ops, own + "f_spray_small", At(1407.f, 330.f, 264.f, 180.f))); places.push_back(Box{ 1254.f, 460.f, 1824.f, 620.f }); }
            CHECK(chips.size() == 2);
            if (chips.size() == 2) CHECK(std::fabs(chips[0].x0 - 1234.f) < 1.2f && std::fabs(chips[0].y0 - (v.dressing ? 694.f : 950.f)) < 1.2f && std::fabs(chips[1].x0 - chips[0].x1 - 14.f) < 1.2f && chips[1].x1 < 1880.f);
        }
        else if (part == ClothesPart::Card && v.dressing)
        {
            CHECK(Stands(ops, own + "bl_talk_list_1", At(96.f, 54.f, 600.f, 122.f), honey ? 3 : 2));
            places.push_back(Box{ 135.f, 90.f, 657.f, 140.f });
        }
        else if (part == ClothesPart::Card)
        {
            CHECK(Stands(ops, own + "bl_confirm", At(96.f, 54.f, 580.f, 262.f)));
            places.push_back(Box{ 135.f, 70.f, 637.f, 306.f });
            const KisekaeRow &r = v.rows[v.cursor];
            CHECK(Shows(ops, r.name) == !longMessage && Stands(ops, own + "bl_talk_coin", At(598.f, 260.f, 36.f, 36.f)) == (!longMessage && !r.bought));
        }
        else if (part == ClothesPart::Keys)
        {
            const float top = !v.dressing ? 344.f : v.message.empty() ? 54.f : 204.f;
            CHECK(chips.size() == (size_t)(!v.buttonY.empty()) + (size_t)(!v.buttonX.empty()) + 1);
            CHECK(Shows(ops, TR("clothes.turn", "Turn", "")));
            for (size_t i = 0; i < chips.size(); i++) CHECK(std::fabs(chips[i].x0 - 96.f) < 1.2f && std::fabs(chips[i].y0 - top - 60.f * i) < 1.2f && chips[i].x1 < 700.f);
        }
        else if (part == ClothesPart::Ask)
        {
            const int n = (int)v.choices.size();
            CHECK(Stands(ops, own + (n > 2 ? "bl_talk_list_6" : "bl_talk_list_5"), At(96.f, 54.f, 600.f, n > 2 ? 502.f : 426.f), honey ? 3 : 2));
            places.push_back(Box{ 136.f, 84.f, 656.f, 284.f });
            for (int i = 0; i < n; i++)
            {
                const Box row = At(186.f, 292.f + 80.f * i, 420.f, 66.f);
                CHECK(Stands(ops, own + (i == v.choice ? "bl_talk_row_sel" : "bl_talk_row"), row, 3));
                places.push_back(Box{ 226.f, row.y0 + 6.f, 566.f, row.y1 - 6.f });
                CHECK(Shows(ops, v.choices[i]));
            }
            const bool piece = v.question.find_first_of("0123456789") != std::string::npos;
            CHECK(Shows(ops, v.rows[v.cursor].name) == piece);
            int lines = 0;
            for (const Op &t : ops) lines += t.kind == Op::Text && std::fabs(t.rim - 2.6f) < 0.05f;
            CHECK(lines >= 1 && lines <= (piece ? 2 : 3));
        }
        else
        {
            CHECK(Stands(ops, own + "bl_talk_list_7", At(96.f, 54.f, 660.f, 578.f), honey ? 3 : 2) && Stands(ops, own + "f_title", At(700.f, 6.f, 110.f, 110.f)));
            places.push_back(Box{ 135.f, 78.f, 696.f, 134.f });
            for (int i = 0; i < 3; i++) { places.push_back(Box{ 135.f, 156.f + 124.f * i, 717.f, 197.f + 124.f * i }); places.push_back(Box{ 159.f, 200.f + 124.f * i, 693.f, 264.f + 124.f * i }); }
            CHECK(Shows(ops, "Circle Pad / +Control Pad") && Shows(ops, "Turn around and look at your outfit from every side") && Shows(ops, "Check mirror"));
            CHECK(chips.size() == 1 && std::fabs(chips[0].x0 - 136.f) < 1.2f && std::fabs(chips[0].y0 - 566.f) < 1.2f);
        }
        for (const Op &t : ops)
        {
            if (t.kind != Op::Text) continue;
            if (t.size < s_smallest) { s_smallest = t.size; s_smallestText = t.s + " (" + where + ")"; }
            bool in = false;
            for (const Box &p : places) in = in || In(t.b, p, 1.f);
            if (!in) bad("\"" + t.s + "\" outside its place");
            for (const auto &o : all) if (Meet(o.first, t.b, 1.5f)) bad("\"" + t.s + "\" on \"" + o.second + "\"");
            all.emplace_back(t.b, t.s);
        }
        // The model: nothing of ours between 760 and 1100, but the leaves of a flower.
        for (const Op &o : ops) if (o.b.x0 < 1099.f && o.b.x1 > 760.f && !(o.kind == Op::Slice && o.s.find("f_title") != std::string::npos)) bad("a piece over the model");
        // Nor over the game's money box, and in the fitting room its line of worn clothes, at the bottom.
        for (const Op &o : ops) if (part != ClothesPart::List && o.b.y1 > 700.f) bad("a piece over the money box");
        for (const Op &o : ops) if (v.dressing && o.b.y1 > 810.f) bad("a piece over the worn clothes");
    }
}

// --- Words ---
static void Words(void)
{
    const auto of = [](const char *code, const char *scene) { UseLanguage(code); for (const Scene &s : Scenes()) if (s.name == scene) return All(s.v, false); return std::vector<Op>(); };
    CHECK(Shows(of("en", "shop"), "Tops") && Shows(of("en", "shop"), "Buy") && Shows(of("en", "shop"), "Owned") && Shows(of("en", "shop"), "NEW"));
    CHECK(Shows(of("de", "long"), "Accessoires") && Shows(of("de", "shop"), "Kaufen") && Shows(of("de", "shop"), "Im Besitz") && Shows(of("de", "room"), "Schuhe") && Shows(of("de", "room"), "W\xC3\xA4hlen"));
    CHECK(Shows(of("es", "price"), "OK") && !Shows(of("es", "price"), "Comprar") && Shows(of("it", "five"), "Tipo 2") && Shows(of("en", "five"), "Type 2"));
    { const std::vector<Op> fr = of("fr", "shop"); CHECK(Shows(fr, Lang::Get("clothes.buy", "Buy")) && Shows(fr, "Retour")); }     // the French that is in
    // With the game's file read, its own words count.
    s_assets.clothesTypes = { "Hauts", "Bas", "Chaussettes", "Chaussures", "Sacs", "Chapeaux", "Lunettes", "Accessoires" };
    CHECK(Shows(of("fr", "shop"), "Hauts") && Shows(of("fr", "room"), "Chaussures") && Shows(of("fr", "five"), "Type 2"));
    s_assets.clothesTypes.clear();
    UseLanguage("en");
}

static void Help(void)
{
    using Pairs = std::vector<std::pair<std::string, std::string>>;
    using Screens::MirrorKeys;
    CHECK((MirrorKeys({ "Y Button:", "Zoom", "Circle Pad:", "Turn", "B Button:", "Back" }) == Pairs{ { "Y Button", "Zoom" }, { "Circle Pad", "Turn" }, { "B Button", "Back" } }));
    CHECK((MirrorKeys({ "Bot\xC3\xB3n Y: Zoom", "Bot\xC3\xB3n deslizante: Girar para", "verte por todos lados", "Bot\xC3\xB3n B: Atr\xC3\xA1s" })
           == Pairs{ { "Bot\xC3\xB3n Y", "Zoom" }, { "Bot\xC3\xB3n deslizante", "Girar para verte por todos lados" }, { "Bot\xC3\xB3n B", "Atr\xC3\xA1s" } }));
    CHECK((MirrorKeys({ "Bouton Y : Zoom", "Bouton B\xC2\xA0: Retour " }) == Pairs{ { "Bouton Y", "Zoom" }, { "Bouton B", "Retour" } }));
    CHECK((MirrorKeys({ "Y\xEF\xBC\x9A" "Zoom" }) == Pairs{ { "Y", "Zoom" } }));
    CHECK((MirrorKeys({ "Hello", "there" }) == Pairs{ { "", "Hello there" } }));
    CHECK(MirrorKeys({}).empty() && (MirrorKeys({ "Y:", "", " " }) == Pairs{ { "Y", "" } }));
}

// --- Picture widths, and the layers ---
static UI::Surface Frame(void)
{
    static std::vector<u8> pixels(400 * 240 * 3, 0);
    return UI::Surface{ pixels.data(), 3, 400 * 3, UI::PixelFormat::BGR8, 400, 240 };
}
static void WidthsOf(void)
{
    static const float Shapes[] = { 4.f / 3.f, 1.6f, 5.f / 3.f, 16.f / 9.f, 2.f, 19.5f / 9.f, 21.f / 9.f, 32.f / 9.f };
    int seen = 0;
    for (float shape : Shapes)
        for (const Scene &s : Scenes())
            for (int honey = 0; honey < 2; honey++)
                for (ClothesPart part : Parts)
                {
                    UI::Design::SetPictureAspect(16.f / 9.f);
                    const std::vector<Op> was = Draw(part, s.v, honey != 0);
                    UI::Design::SetPictureAspect(shape);
                    const std::vector<Op> is = Draw(part, s.v, honey != 0);
                    if (was.empty()) continue;
                    const std::vector<u8> bytes = s_raw;
                    const float left = UI::Design::PictureLeft(), right = UI::Design::PictureRight(), k = UI::Design::Fit();
                    CHECK(was.size() == is.size());
                    for (size_t i = 0; i < is.size() && i < was.size(); i++)
                    {
                        // The same picture, hung on its side of the screen, smaller only on a narrow one.
                        const Box &a = was[i].b, &b = is[i].b;
                        const float x0 = part == ClothesPart::List ? right - (1920.f - a.x0) * k : left + a.x0 * k;
                        const bool there = std::fabs(b.x0 - x0) < 3.5f && std::fabs(b.y0 - a.y0 * k) < 2.5f;
                        if (!there) std::printf("  %s, %.2f: %s at %.1f %.1f, not %.1f %.1f\n", s.name.c_str(), shape, is[i].s.c_str(), b.x0, b.y0, x0, a.y0 * k);
                        CHECK(there);
                        CHECK(is[i].kind != Op::Text || (b.x0 >= left - 1.f && b.x1 <= right + 1.f));
                    }
                    // Its layer takes it, and all of it: as much as one of the whole screen.
                    const UI::Rect box = Screens::ClothesBox(part);
                    const auto through = [&](const UI::Rect &area) {
                        UI::Layer layer;
                        if (!layer.Setup(Frame(), area, 0, nullptr, 0)) return 0u;
                        UI::Canvas canvas = layer.Begin();
                        const int slot = canvas.RecordSlot();
                        if (slot >= 0) DrawClothes(canvas, part, s.v, honey != 0);
                        const u32 used = slot >= 0 ? (u32)UI::Record::BlockForTest().slot[slot].used : 0u;
                        layer.Hide();
                        return used;
                    };
                    const u32 mine = through(box);
                    CHECK(mine >= bytes.size() && mine == through(UI::Rect{ 0, 0, 400, 240 }));
                    // What it draws lies in the box, up to the layer's own sides.
                    if (part != ClothesPart::List)
                        for (const Op &o : is) CHECK(o.b.y1 <= (float)box.Bottom() * 4.5f + 1.f && (o.b.x1 - 60.f) / 4.5f <= (float)box.Right() + 1.f);
                    seen++;
                }
    UI::Design::SetPictureAspect(16.f / 9.f);
    std::printf("  %d pieces at 8 widths, each in a layer of its own\n", seen);
}

// --- Motion ---
static void Motion(void)
{
    u32 most = 0;
    for (const Scene &s : Scenes())
        for (int honey = 0; honey < 2; honey++)
            for (ClothesPart part : Parts)
            {
                const std::vector<Op> still = Draw(part, s.v, honey != 0);
                if (still.empty()) continue;
                const std::vector<u8> rest = s_raw;
                for (int what = 0; what < 4; what++)
                {
                    bool changed = false;
                    for (float t = 0.f; t < 0.5f; t += 1.f / 60.f)
                    {
                        ClothesClock c;
                        (what == 0 ? c.shown : what == 1 ? c.moved : what == 2 ? c.tab : c.swap) = t;
                        if (what == 1) c.from = Screens::ClothesPlace(s.v) == 0 ? 1 : 0;
                        Draw(part, s.v, honey != 0, c);
                        most = std::max(most, s_lastUsed);
                        changed = changed || s_raw != rest;
                        if (!ClothesMoving(c)) CHECK(s_raw == rest);
                        c.reduced = true;
                        for (const Op &o : Draw(part, s.v, honey != 0, c))
                        {
                            bool same = what == 1 && o.kind == Op::Slice;       // two plates while one fades into the other
                            for (const Op &q : still) same = same || (q.kind == o.kind && Same(q.b, o.b, 0.1f));
                            CHECK(same);
                        }
                    }
                    const bool list = part == ClothesPart::List, moves = what == 0 || (what == 1 ? list && !s.v.rows.empty() : what == 2 ? list && (!s.v.rows.empty() || !s.v.empty.empty()) : !list && part != ClothesPart::Mirror);
                    CHECK(changed == moves);
                }
                // Leaving: gone at the end, whole at its start.
                if (part == ClothesPart::List || part == ClothesPart::Mirror) continue;
                ClothesClock c;
                c.swap = 0.f;
                Draw(part, s.v, honey != 0, c, true);
                CHECK(s_raw == rest && ClothesSwapping(c));
                c.swap = 0.2f;
                bool seen = false;
                for (const Op &o : Draw(part, s.v, honey != 0, c, true)) seen = seen || o.kind == Op::Text || (o.kind == Op::Slice && o.alpha > 0);
                CHECK(!seen && !ClothesSwapping(c));
            }
    std::printf("  largest list: %u of %u bytes\n", (unsigned)most, (unsigned)(UI::Record::SlotBytes - UI::Record::SlotHeader));
}

static void Files(const std::string &art)
{
    int missing = 0;
    for (const std::string &s : s_slicesUsed)
    {
        bool found = false;
        for (const char *dir : { "battle-d", "battle-e", "common-d", "menu-d", "menu-e" })
            found = found || std::ifstream(art + "/" + dir + "/" + s + ".png").good();
        if (!found) { missing++; std::printf("  no PNG: %s\n", s.c_str()); }
    }
    CHECK(missing == 0 && s_slicesUsed.size() >= 50);
    std::printf("  %d slices drawn, every PNG there\n", (int)s_slicesUsed.size());
}

int main(int argc, char **argv)
{
    const std::string dir = argc > 1 && argv[1][0] != '-' ? argv[1] : "../lang", art = argc > 2 && argv[2][0] != '-' ? argv[2] : "../art/ui";
    FILE *dump = nullptr;
    float aspect = 16.f / 9.f;
    for (int i = 1; i + 1 < argc; i++)
    {
        if (std::string(argv[i]) == "--dump") dump = std::fopen(argv[i + 1], "wb");
        if (std::string(argv[i]) == "--aspect") aspect = (float)std::atof(argv[i + 1]);
    }
    for (const char *code : Codes) CHECK(LoadTable(dir, code));
    MakeIcons();
    const std::vector<u8> file = MakeFont();
    std::string error;
    CHECK(s_font.Load([&file](u32 at, void *dst, u32 n) {
        if ((size_t)at + n > file.size()) return false;
        std::memcpy(dst, &file[at], n);
        return true;
    }, (u32)file.size(), error));
    UI::PublishGameAssets(&s_assets);
    UI::Design::SetGameFontSource(FontSource);
    UI::Record::BlockForTest().hostFlags = UI::Record::HostDraws | UI::Record::HostSlices;
    UI::Design::SetPictureAspect(aspect);

    int screens = 0;
    if (dump) std::fprintf(dump, "[");
    for (int font = 0; font < 2; font++)
    {
        UI::Design::SetGameFont(font == 1);
        for (const char *code : Codes)
        {
            UseLanguage(code);
            for (const Scene &s : Scenes())
                for (int honey = 0; honey < 2; honey++)
                {
                    const std::string name = std::string(LookName(honey)) + "/" + (font ? "game font" : "nunito") + "/" + code + "/" + s.name;
                    screens++;
                    if (dump) Dump(dump, name, All(s.v, honey != 0));
                    else LayoutOf(name, s.v, honey != 0);
                }
        }
        UseLanguage("de");
        if (dump) continue;
        // Every category.
        for (int tab = 0; tab < 8; tab++)
            for (int honey = 0; honey < 2; honey++) { ClothesView v = Scenes()[0].v; v.tab = tab; LayoutOf("tab " + std::to_string(tab), v, honey != 0); }
        Motion();
        WidthsOf();
    }
    UI::Design::SetGameFont(false);
    if (dump) { std::fprintf(dump, "]\n"); std::fclose(dump); return 0; }
    Words();
    Help();
    Files(art);
    std::printf("  layout: %d screens, %d problems; smallest text S %.0f: %s\n", screens, s_problems, s_smallest, s_smallestText.c_str());
    CHECK(s_problems == 0);
    // On a canvas that can't draw slices (the Current look's hosts) it does nothing.
    UI::Record::BlockForTest().hostFlags = UI::Record::HostDraws;
    CHECK(All(Scenes()[0].v, false).empty());
    UI::Design::SetGameFontSource(nullptr);
    UI::PublishGameAssets(nullptr);
    std::printf("clothes_styled_test: %d checks, %d failed\n", checks, failures);
    return failures ? 1 : 0;
}
