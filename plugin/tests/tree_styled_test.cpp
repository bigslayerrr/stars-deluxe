// The Battle Tree and Battle Royal in Alola Edge and Hau'oli Honeycomb (Screens/TreeStyled.cpp),
// recorded as the host gets them. Both looks x both fonts x 6 languages:
//   - the formats and their menu, the team and its question, who takes part, with the longest texts
//   - rows, cards, plates, hints and icons where the spec has them; every text inside its place, none on another
//   - the HP number ends before the type's drawing
//   - the picture's widths, the real UI::Layer, the motion at rest when it says so
//   - what the game's texts say: the facility, the places, the order of the picks
//
//   tree_styled_test [lang dir] [art dir] [--dump file [--aspect a]]    (--dump: as JSON, for tools/)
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
#include "Screens/PromptTaps.hpp"
#include "Screens/TreeStyled.hpp"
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
    // As BattleTree.cpp does around its drawing (Wired() checks that BattleTree.cpp still does).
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
using Screens::TreeClock;
using Screens::TreeKind;
static const char *const Party[6] = { "Leafling", "Emberkit", "Stonefist", "Skydrake", "Masklet", "Tidewyrm" };
static const char *const Wide = "WWWWWWWWWWWW";
static const u8 Types[6] = { 11, 9, 1, 15, 17, 10 };
struct Scene
{
    std::string name;
    int kind = 0;               // 0 formats, 1 the team, 2 who takes part
    Screens::TreeFormatsView f;
    TeamView t;
    TreeKind team = TreeKind::Tree;
    std::string title;
    Screens::TreePickView p;
};
static const char *LookName(bool honey) { return honey ? "honeycomb" : "edge"; }

static Scene Formats(const std::string &name, bool royal, const std::vector<std::string> &rows, int cursor, bool wide = false)
{
    Scene s;
    s.name = name;
    s.f.title = royal ? "Battle Royal" : "Battle Tree"; s.f.kind = royal ? TreeKind::Royal : TreeKind::Tree;
    RegulationView &v = s.f.v;
    v.type = s.f.title; v.rule = rows[cursor]; v.rows = (int)rows.size(); v.cursor = cursor;
    for (size_t i = 0; i < rows.size(); i++) { v.rowMain[i] = rows[i]; v.rowTop[i] = v.type; }
    static const char *const H[5] = { "Number of Pok\xC3\xA9mon:", "Levels:", "Special Pok\xC3\xA9mon:", "Same Pok\xC3\xA9mon:", "Same items:" }, *const C[5] = { "3", "Set to Lv. 50", "Not allowed", "Not allowed", "Not allowed" };
    static const char *const LH[5] = { "Teilnehmende Pok\xC3\xA9mon-Anzahl:", "Levelbegrenzung:", "Besondere Pok\xC3\xA9mon:", "Gleiche Pok\xC3\xA9mon-Arten:", "Gleiche getragene Items:" };
    for (int i = 0; i < 5; i++) { v.heads[i] = wide ? LH[i] : H[i]; v.contents[i] = wide ? "Wird auf Level 50 angehoben" : C[i]; }
    v.description = wide ? "W\xC3\xA4hle bis zu vier Pok\xC3\xA9mon. Besondere Pok\xC3\xA9mon und gleiche Items sind nicht erlaubt, und jedes Team darf nur einmal in jeder Runde antreten. Viel Gl\xC3\xBC" "ck!"
                         : "Choose three Pok\xC3\xA9mon and win as many battles in a row as you can.";
    return s;
}
static Scene Team(const std::string &name, int count, int need, int index)
{
    Scene s;
    s.name = name; s.kind = 1; s.title = "Battle Tree";
    TeamView &t = s.t;
    t.on = true; t.facility = "Battle Tree"; t.team = "Team 1"; t.message = "Please select a Battle Team."; t.count = count; t.need = need; t.index = index;
    t.ring = { { "", 0, true, AnyTeam }, { "Party", 6, false, PartyTeam }, { "Team 1", 6, false, 0 }, { "Team 2", 4, false, 1 }, { Wide, 2, false, 2 }, { "", 0, false, 5 } };
    for (int i = 0; i < count; i++)
    {
        TeamMon &m = t.mons[i];
        m.species = (u16)(i + 1); m.icon = (u16)(i + 1); m.iconReady = true; m.name = Party[i]; m.level = "50"; m.gender = (u8)(i == 4 ? 2 : i % 2); m.shiny = i == 2; m.type = Types[i];
    }
    return s;
}
static Scene Pick(const std::string &name, int count, int need, const std::vector<int> &order, int cursor)
{
    static const char *const Words[4] = { "First", "Second", "Third", "Fourth" };
    Scene s;
    s.name = name; s.kind = 2;
    Screens::TreePickView &p = s.p;
    p.title = "Battle Tree"; p.format = "Super Single Battle"; p.need = need; p.order = order;
    p.v.count = count; p.v.cursor = cursor; p.v.picked = std::to_string(order.size()) + "/" + std::to_string(need); p.v.confirmReady = (int)order.size() == need;
    for (int i = 0; i < count; i++)
    {
        PickTileView &m = p.v.tiles[i];
        m.shown = true; m.name = Party[i]; m.level = "50"; m.hp = std::to_string(140 + 7 * i) + "/" + std::to_string(140 + 7 * i);
        p.icon[i] = (u16)(i + 1); p.iconReady[i] = true; p.shiny[i] = i == 2; p.gender[i] = (u8)(i == 4 ? 2 : i % 2); p.type[i] = Types[i];
    }
    for (size_t k = 0; k < order.size(); k++) p.v.tiles[order[k]].label = Words[k];
    return s;
}
static std::vector<Scene> Scenes(void)
{
    const std::vector<std::string> six = { "Single Battle", "Double Battle", "Multi Battle", "Super Single Battle", "Super Double Battle", "Super Multi Battle" }, three(six.begin(), six.begin() + 3),
                                   ranks = { "Normal Rank", "Great Rank", "Ultra Rank", "Master Rank" };
    std::vector<Scene> out = { Formats("format", false, three, 0), Formats("format six", false, six, 4), Formats("format rank", true, ranks, 1) };
    { Scene s = Formats("format menu", false, six, 3); s.f.choices = { "Challenge", "Info", "Back" }; s.f.choice = 0; out.push_back(s); }
    { Scene s = Formats("format rank menu", true, ranks, 3); s.f.choices = { "Yes", "No" }; s.f.choice = 1; out.push_back(s); }
    {
        const std::string l = "Wettbewerbs-Gruppenkampf (Multi) 9";
        Scene s = Formats("format long", false, { l, l, l, l, l, l }, 5, true);
        for (int i = 0; i < 6; i++) s.f.v.rowTop[i] = i < 3 ? "Kampfbaum der Meister" : "";
        out.push_back(s);
        s.name = "format long menu"; s.f.choices = { "Herausforderung annehmen", "Informationen anzeigen", "Zur\xC3\xBC" "ck zur Auswahl", "Beenden" }; s.f.choice = 1;
        out.push_back(s);
    }
    out.push_back(Team("team", 6, 3, 2));
    out.push_back(Team("team two", 2, 4, 1));
    { Scene s = Team("team egg", 6, 3, 1); TeamMon &m = s.t.mons[1]; m.name = "Egg"; m.level = "1"; m.egg = true; m.gender = 2; m.type = 0xFF; out.push_back(s); }
    { Scene s = Team("team first", 0, 3, 0); s.t.qr = true; s.t.team.clear(); out.push_back(s); }
    { Scene s = Team("team last", 0, 3, 5); s.t.unset = true; s.t.team = "?????"; out.push_back(s); }
    { Scene s = Team("team empty", 0, 3, -1); s.t.ring.clear(); out.push_back(s); }
    { Scene s = Team("team ask", 6, 3, 2); s.t.ask1 = "You'll battle with your Team 1."; s.t.ask2 = "Is it OK?"; s.t.choices = { "Yes", "No" }; s.t.choice = 0; out.push_back(s); }
    { Scene s = Team("team link", 6, 6, 3); s.team = TreeKind::Link; s.title = "Link Battle"; out.push_back(s); }
    {
        Scene s = Team("team long", 6, 4, 3);
        s.title = "Kampf-Royale-Kuppel"; s.t.team = Wide;
        s.t.message = "Bitte w\xC3\xA4hle das Kampfteam aus, mit dem du antreten m\xC3\xB6" "chtest. Dr\xC3\xBC" "cke A.";
        for (TeamMon &m : s.t.mons) { m.name = Wide; m.level = "100"; m.gender = 0; m.shiny = true; }
        for (TeamSlot &r : s.t.ring) if (!r.name.empty()) r.name = Wide;
        s.t.ask1 = "Du trittst mit dem Team WWWWWWWWWWWW im Kampfbaum an und kannst nicht mehr wechseln."; s.t.ask2 = "Bist du damit einverstanden?"; s.t.choices = { "Ja, mit diesem Team", "Nein, doch nicht" }; s.t.choice = 1;
        out.push_back(s);
        s.name = "team long quiet"; s.t.ask1 = s.t.ask2 = ""; s.t.choices.clear(); out.push_back(s);
    }
    out.push_back(Pick("pick", 6, 3, {}, 0));
    out.push_back(Pick("pick one", 6, 3, { 3 }, 4));
    out.push_back(Pick("pick ready", 6, 3, { 3, 0, 2 }, 6));
    out.push_back(Pick("pick four", 4, 4, { 1, 0 }, 6));
    out.push_back(Pick("pick two", 3, 2, { 2, 1 }, 0));
    { Scene s = Pick("pick menu", 6, 3, { 3 }, 1); s.p.tile = 1; s.p.v.menuMessage = "Do what with Emberkit?"; s.p.v.menuItem = "Focus Sash"; s.p.v.menu = { "Enter", "Summary", "Back" }; s.p.v.menuCursor = 0; out.push_back(s); }
    { Scene s = Pick("pick menu right", 6, 3, { 3 }, 5); s.p.tile = 5; s.p.v.menuMessage = "Do what with Tidewyrm?"; s.p.v.menu = { "Enter", "Summary", "Back" }; s.p.v.menuCursor = 2; out.push_back(s); }
    { Scene s = Pick("pick ask", 6, 3, { 3, 0, 2 }, 6); s.p.ask1 = "These Pok\xC3\xA9mon will take part."; s.p.ask2 = "Is it OK?"; s.p.choices = { "Yes", "No" }; s.p.choice = 0; out.push_back(s); }
    {
        Scene s = Pick("pick long", 6, 4, { 0, 1, 2, 5 }, 0);
        s.p.title = "Kampf-Royale-Kuppel"; s.p.kind = TreeKind::Royal; s.p.format = "Wettbewerbs-Gruppenkampf (Multi) 9";
        for (int i = 0; i < 6; i++)
        {
            PickTileView &m = s.p.v.tiles[i];
            m.name = Wide; m.level = "100"; m.hp = "714/714"; s.p.shiny[i] = true; s.p.gender[i] = 0;
            if (!m.label.empty()) m.label = "Vierte Stelle";
        }
        out.push_back(s);
        s.name = "pick long menu"; s.p.tile = 0; s.p.v.menuMessage = "Was soll mit WWWWWWWWWWWW geschehen?"; s.p.v.menuItem = "Kampfwissen-Handbuch XL"; s.p.v.menu = { "Teilnehmen lassen", "Bericht anzeigen", "Zur\xC3\xBC" "ck" }; s.p.v.menuCursor = 1;
        out.push_back(s);
    }
    return out;
}
static std::vector<Op> All(const Scene &s, bool honey, const TreeClock &c = TreeClock(), const TeamView *before = nullptr)
{
    return Ops([&](UI::Canvas &cv) {
        if (s.kind == 0) Screens::DrawTreeFormats(cv, s.f, honey, c);
        else if (s.kind == 1) Screens::DrawTreeTeam(cv, s.t, s.team, s.title, honey, c, before);
        else Screens::DrawTreePick(cv, s.p, honey, c);
    });
}

static Box At(float x, float y, float w, float h) { return Box{ x, y, x + w, y + h }; }
static bool Same(const Box &a, const Box &b, float by = 1.6f) { return std::fabs(a.x0 - b.x0) < by && std::fabs(a.y0 - b.y0) < by && std::fabs(a.x1 - b.x1) < by && std::fabs(a.y1 - b.y1) < by; }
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
static int Count(const std::vector<Op> &ops, const std::string &name) { int n = 0; for (const Op &o : ops) n += o.kind == Op::Slice && o.s == name; return n; }
static bool Shows(const std::vector<Op> &ops, const std::string &text) { for (const Op &o : ops) if (o.kind == Op::Text && o.s == text) return true; return false; }
// The one-line text as large as the box allows; its end.
static const Op *TextIn(const std::vector<Op> &ops, const std::string &text, const Box &in) { for (const Op &o : ops) if (o.kind == Op::Text && o.s == text && In(o.b, in, 1.f)) return &o; return nullptr; }

// Every hint drawn last answers with its own button, once a tap; a new question takes none in its first moment.
static void Tapped(void)
{
    using UI::Theme::Button;
    PromptTaps taps;
    Button got = Button::Start;
    u32 ms = 5000;
    const auto step = [&](bool up, bool touching, float x, float y, u32 question) { ms += 16; return taps.Step(up, touching, x, y, s_hits, question, ms, got); };
    const auto wait = [&](u32 question, int frames) { for (int i = 0; i < frames; i++) CHECK(!step(true, false, 0.f, 0.f, question)); };
    u32 question = 1;
    for (const UI::Theme::PromptHit &hit : s_hits)
    {
        const float x = (float)hit.r.x + (float)hit.r.w / 2.f, y = (float)hit.r.y + (float)hit.r.h / 2.f;
        wait(question, 30);
        CHECK(step(true, true, x, y, question) && got == hit.button);
        CHECK(!step(true, true, x, y, question));       // held
        wait(question, 3);
        CHECK(!step(true, true, x, y, ++question));     // the double tap's second half, on the next question
        wait(question, 30);
        CHECK(step(true, true, x, y, question));
        CHECK(!step(false, false, x, y, question));     // gone, and back with the same question
        CHECK(!step(true, true, x, y, question));
    }
    wait(question, 30);
    CHECK(!step(true, true, 200.f, 2.f, question));     // beside every hint
}

static void LayoutOf(const std::string &where, const Scene &s, bool honey)
{
    const auto bad = [&](const std::string &what) { if (s_problems++ < 40) std::printf("  %s: %s\n", where.c_str(), what.c_str()); };
    std::vector<Op> ops = All(s, honey);
    for (const Op &o : ops) if (o.kind == Op::Slice) { s_slicesUsed.insert(o.s); CHECK(UI::Slices::Find(o.s.c_str()) != nullptr); }
    const std::string own = honey ? "hc_t_" : "t_";
    const float ix = honey ? 652.f : 660.f, iw = honey ? 1180.f : 1212.f;
    const TreeKind kind = s.kind == 0 ? s.f.kind : s.kind == 1 ? s.team : s.p.kind;
    // The title: its icon in Honeycomb, the red plate for a link battle in Alola Edge.
    if (honey) CHECK(Count(ops, kind == TreeKind::Royal ? "hc_t_royal_36" : kind == TreeKind::Link ? "hc_t_link_36" : "hc_t_tree_36") == 1);
    else
    {
        int red = 0;
        for (const Op &o : ops) red += o.kind == Op::Asset && o.s.find("header_red_520x72") != std::string::npos;
        CHECK(red == (kind == TreeKind::Link ? 1 : 0));
    }

    std::vector<Box> places = { honey ? At(100.f, 48.f, 480.f, 72.f) : At(70.f, 50.f, 480.f, 68.f) };
    const bool window = s.kind == 0 ? !s.f.choices.empty() : s.kind == 1 ? !s.t.ask1.empty() : !s.p.v.menuMessage.empty() || !s.p.ask1.empty();
    // With a window up only what lies over the shade is read.
    size_t shade = ops.size();
    for (size_t i = 0; i < ops.size(); i++) if (ops[i].kind == Op::Fill && ops[i].b.x1 - ops[i].b.x0 > 1900.f && ops[i].b.y1 - ops[i].b.y0 > 1000.f && (ops[i].colour >> 24) < 200u) shade = i;
    CHECK(window == (shade < ops.size() && shade > 40));
    std::vector<std::vector<Op>> layers;
    if (window)
    {
        layers.push_back(std::vector<Op>(ops.begin(), ops.begin() + (long)shade));
        layers.push_back(std::vector<Op>(ops.begin() + (long)shade + 1, ops.end()));
    }
    else layers.push_back(ops);
    std::vector<Box> drawings;      // no text may touch these
    for (const Op &o : ops) if (o.kind == Op::Slice && (o.s.compare(0, 8, "t_motif_") == 0 || o.s.compare(0, 7, "t_ball_") == 0)) drawings.push_back(o.b);
    for (const std::vector<Op> &l : layers)
        for (size_t i = 0; i < l.size(); i++)
            if (l[i].kind == Op::Slice && l[i].s == "chip_46") { places.push_back(Whole(l, i, 3)); i += 2; }

    if (s.kind == 0)
    {
        const RegulationView &v = s.f.v;
        const float cx = ix + 576.f, cw = honey ? 604.f : 636.f;
        CHECK(Stands(ops, own + "panel", At(612.f, 54.f, honey ? 1260.f : 1308.f, 972.f)) && Stands(ops, own + "card_rules", At(cx, 140.f, cw, 780.f)));
        CHECK(Stands(ops, own + (s.f.kind == TreeKind::Royal ? "emblem_royal" : "emblem_tree"), At(106.f, 316.f, 400.f, 400.f)));
        places.push_back(At(ix, 90.f, 540.f, 40.f));
        CHECK(Shows(ops, UI::Theme::Upper(s.f.kind == TreeKind::Royal ? TR("tree.choose_rank", "Choose a rank", "") : TR("tree.choose_format", "Choose a format", ""))));
        for (int i = 0; i < v.rows; i++)
        {
            const Box row = At(ix, 148.f + 114.f * i, 540.f, 96.f);
            CHECK(Stands(ops, own + (i == v.cursor ? "entry_gold_sel" : "entry"), row, 3));
            places.push_back(Box{ row.x0 + 54.f, row.y0 + 6.f, row.x1 - 34.f, row.y1 - 6.f });
            const int need = s.f.kind == TreeKind::Royal ? 0 : TeamNeed(v.rowMain[i]);
            int balls = 0;
            for (const Op &o : layers[0]) balls += o.kind == Op::Slice && o.s == "t_ball_28" && In(o.b, row);
            CHECK(balls == need && need < 6);
            for (const Op &t : ops)
                if (t.kind == Op::Text && In(t.b, row) && t.s == v.rowMain[i])
                {
                    CHECK((t.rim > 0.f) == (i != v.cursor));
                    if (i == v.cursor) CHECK((t.colour & 0xFFFFFF) == 0x00243Au || (t.colour & 0xFFFFFF) == 0x3A2400u);
                }
        }
        const float top = 140.f;
        places.push_back(Box{ cx + 36.f, top + 30.f, cx + cw - 36.f, top + 62.f });
        places.push_back(Box{ cx + 36.f, top + 58.f, cx + cw - 32.f, top + 128.f });
        for (int i = 0; i < 5; i++)
        {
            const Box row = At(cx + 36.f, top + 132.f + 60.f * i, cw - 72.f, 52.f);
            CHECK(Stands(ops, own + "row", row));
            places.push_back(Box{ row.x0 + 19.f, row.y0 - 2.f, row.x0 + 247.f, row.y1 + 2.f });
            places.push_back(Box{ row.x0 + 281.f, row.y0 - 2.f, row.x1 - 19.f, row.y1 + 2.f });
        }
        const int n = (int)s.f.choices.size();
        const float menu = 892.f - 72.f * n;
        places.push_back(Box{ cx + 36.f, top + 440.f, cx + cw - 36.f, n ? menu : 900.f });
        for (int i = 0; i < n; i++)
        {
            const Box row = At(cx + 36.f, menu + 72.f * i, cw - 72.f, 60.f);
            CHECK(Stands(ops, std::string(honey ? "hc_" : "") + (i == s.f.choice ? "bl_talk_row_sel" : "bl_talk_row"), row, 3));
            CHECK(row.y1 < 912.f);
            places.push_back(Box{ row.x0 + 40.f, row.y0 + 3.f, row.x1 - 40.f, row.y1 - 3.f });
        }
    }
    else if (s.kind == 1)
    {
        const TeamView &t = s.t;
        CHECK(Stands(ops, own + "card_team", At(370.f, 196.f, 1180.f, 704.f)));
        const int n = (int)t.ring.size();
        const bool left = t.index != 0, right = n == 0 || t.index < n - 1;
        CHECK(Count(ops, own + "arrow_l") == left && Count(ops, own + "arrow_r") == right);
        if (left) { CHECK(Stands(ops, own + "arrow_l", At((honey ? 227.f : 167.f) - 38.f, 510.f, 76.f, 76.f))); places.push_back(honey ? At(130.f, 260.f, 194.f, 220.f) : At(55.f, 260.f, 224.f, 220.f)); }
        if (right) { CHECK(Stands(ops, own + "arrow_r", At((honey ? 1693.f : 1753.f) - 38.f, 510.f, 76.f, 76.f))); places.push_back(honey ? At(1596.f, 260.f, 194.f, 220.f) : At(1641.f, 260.f, 224.f, 220.f)); }
        places.push_back(Box{ 720.f, 214.f, 1200.f, 286.f });
        // The line beside the title.
        for (const Op &o : ops) if (o.kind == Op::Fill && std::fabs(o.b.y1 - o.b.y0 - 42.f) < 1.f && o.b.x1 - o.b.x0 > 60.f && o.b.y0 < 80.f) { places.push_back(o.b); CHECK(o.b.x1 <= 1692.f && o.b.x0 >= 560.f - (honey ? 260.f : 0.f)); }
        if (!t.qr) places.push_back(Box{ 1700.f, 54.f, 1862.f, 114.f });
        if (!t.qr) { const std::string c = TeamCountText(t.unset ? 0 : t.count, t.need); CHECK(Shows(ops, c) && Count(ops, own + (!t.unset && t.count >= t.need ? "entry_gold" : "entry_red")) == (!t.ask1.empty() && t.count >= t.need ? 6 : 3)); }
        CHECK(Count(ops, own + "free") == (t.count > 0 ? 6 - t.count : 0));
        for (int i = 0; i < t.count; i++)
        {
            const Box plate = At(406.f + 566.f * (i % 2), 316.f + 174.f * (i / 2), 542.f, 156.f);
            CHECK(Stands(ops, own + "mon_" + (t.mons[i].egg ? "out" : UI::Plate::TypeSlug(t.mons[i].type)), plate, 3));
            places.push_back(Box{ plate.x0 + 170.f, plate.y0 + 8.f, plate.x1 - 40.f, plate.y1 - 8.f });
        }
        if (t.count == 0) places.push_back(t.qr ? At(550.f, 660.f, 820.f, 120.f) : At(550.f, 376.f, 820.f, 120.f));
        CHECK(Count(ops, "t_qr_240") == (t.qr ? 1 : 0));
        int dots = 0, gold = 0;
        for (const Op &o : ops) if (o.kind == Op::Fill && std::fabs(o.b.x1 - o.b.x0 - 18.f) < 0.7f && std::fabs(o.b.y0 - 924.f) < 1.f) { dots++; gold += (o.colour & 0xFFFFFF) == 0xFFD23Fu || (o.colour & 0xFFFFFF) == 0x3FD2FFu || (o.colour & 0xFF) > 0xC0u || ((o.colour >> 16) & 0xFF) > 0xC0u; }
        CHECK(dots == (n > 1 && t.index >= 0 ? n : 0) && gold == (dots ? 1 : 0));
        if (window) { places.push_back(Box{ 616.f, 360.f, 1304.f, 700.f }); for (int i = 0; i < 2; i++) CHECK(Shows(layers[1], t.choices[i])); }
    }
    else
    {
        const Screens::TreePickView &p = s.p;
        const float w = (iw - 28.f) / 2.f;
        CHECK(Stands(ops, own + "panel", At(612.f, 54.f, honey ? 1260.f : 1308.f, 972.f)));
        CHECK(Stands(ops, own + "card_seats_" + std::to_string(p.need), At(48.f, 158.f, 516.f, 196.f + 128.f * p.need)));
        CHECK(Count(ops, own + "seat") == p.need - (int)p.order.size());
        places.push_back(At(ix, 90.f, iw, 40.f));
        places.push_back(Box{ 82.f, 188.f, 530.f, 290.f });
        for (int i = 0; i < p.need; i++) places.push_back(At(90.f, 316.f + 128.f * i, 432.f, 112.f));
        const int seated = p.v.menuMessage.empty() ? -1 : p.tile;
        for (int i = 0; i < 6; i++)
        {
            if (!p.v.tiles[i].shown) continue;
            const Box plate = At(ix + (i / 3) * (w + 28.f), 146.f + 178.f * (i % 3), w, 160.f);
            const bool out = p.v.confirmReady && p.v.tiles[i].label.empty();
            CHECK(Stands(ops, own + "mon_" + (out ? "out" : UI::Plate::TypeSlug(p.type[i])), plate, 3));
            CHECK(Stands(ops, own + "mon_ring", plate, 3) == (i == (seated >= 0 ? seated : p.v.cursor)));
            // The name, the second line up to the type's drawing, the place's word on the edge.
            const Op *motif = nullptr;
            for (const Op &o : ops) if (o.kind == Op::Slice && o.s.compare(0, 8, "t_motif_") == 0 && In(o.b, plate, 2.f)) motif = &o;
            CHECK(motif != nullptr);
            if (motif == nullptr) continue;
            places.push_back(Box{ plate.x0 + 178.f, plate.y0 + 30.f, plate.x1 - 44.f, plate.y0 + 82.f });
            places.push_back(Box{ plate.x0 + 178.f, plate.y0 + 82.f, motif->b.x0 - 3.f, plate.y0 + 126.f });
            const Op *hp = TextIn(ops, p.v.tiles[i].hp, plate);
            CHECK(hp != nullptr && hp->b.x1 < motif->b.x0 && hp->size >= 14.f);
            const std::string &word = p.v.tiles[i].label;
            if (!word.empty())
            {
                bool pill = false;
                for (const Op &o : ops)
                    if (o.kind == Op::Fill && std::fabs(o.b.y0 - plate.y0 + 12.f) < 1.5f && std::fabs(o.b.x1 - plate.x1 + 44.f) < 1.5f) { pill = true; places.push_back(o.b); }
                CHECK(pill);
            }
        }
        CHECK(Count(ops, "t_ball_48") == (int)p.order.size() && Count(ops, "t_ball_off_48") == p.need - (int)p.order.size());
        places.push_back(Box{ ix + 60.f * p.need + 10.f, 766.f, ix + 60.f * p.need + 180.f, 830.f });
        const Box confirm = At(ix + iw - 400.f, 750.f, 400.f, 96.f);
        CHECK(Stands(ops, own + (p.v.confirmReady ? "entry_gold" : "entry_off"), confirm, 3));
        CHECK(Stands(ops, own + (p.v.confirmReady ? "entry_gold_sel" : "entry_off_sel"), confirm, 3) == (seated < 0 && p.v.cursor == 6));
        places.push_back(Box{ confirm.x0 + 50.f, confirm.y0 + 6.f, confirm.x1 - 50.f, confirm.y1 - 6.f });
        if (seated >= 0)
        {
            const float x = seated < 3 ? ix + iw - 592.f : ix - 8.f;
            places.push_back(Box{ x + 46.f, 200.f, x + 554.f, 640.f });
            // The window leaves the plate it is about free.
            for (const Op &o : layers[1]) if (o.kind == Op::Slice && o.s.find("talk_list") != std::string::npos) CHECK(seated < 3 ? o.b.x0 > ix + w - 12.f : o.b.x1 < ix + w + 24.f);
            CHECK(Shows(layers[1], p.v.tiles[seated].name));
        }
        else if (window) places.push_back(Box{ 586.f, 320.f, 1334.f, 680.f });
    }
    if (window)
    {
        const std::vector<std::string> &choices = s.kind == 0 ? s.f.choices : s.kind == 1 ? s.t.choices : s.p.v.menuMessage.empty() ? s.p.choices : s.p.v.menu;
        CHECK(Count(layers[1], std::string(honey ? "hc_" : "") + "bl_talk_row_sel") == 3 && Count(layers[1], std::string(honey ? "hc_" : "") + "bl_talk_row") == 3 * ((int)choices.size() - 1));
    }
    for (const std::vector<Op> &l : layers)
    {
        std::vector<const Op *> texts;
        for (const Op &t : l)
        {
            if (t.kind != Op::Text) continue;
            if (t.size < s_smallest) { s_smallest = t.size; s_smallestText = t.s + " (" + where + ")"; }
            bool in = false;
            for (const Box &p : places) in = in || In(t.b, p, 1.5f);
            if (!in) bad("\"" + t.s + "\" outside its place (" + std::to_string((int)t.b.x0) + " " + std::to_string((int)t.b.y0) + " to " + std::to_string((int)t.b.x1) + " " + std::to_string((int)t.b.y1) + ")");
            for (const Op *o : texts) if (Meet(o->b, t.b, 1.5f)) bad("\"" + t.s + "\" on \"" + o->s + "\"");
            if (&l == &layers[0])
                for (const Op &d : l)
                    if (d.kind == Op::Slice && (d.s.compare(0, 7, "t_ball_") == 0 || d.s == "t_qr_96" || d.s == "t_qr_240") && Meet(d.b, t.b, 1.5f)) bad("\"" + t.s + "\" on a drawing");
            texts.push_back(&t);
        }
    }
    // The gender marks are the outlined ones, one for each Pokemon that has one.
    if (s.kind != 0 && !window)
    {
        int sexed = 0;
        for (int i = 0; i < 6; i++) sexed += s.kind == 1 ? i < s.t.count && s.t.mons[i].gender < 2 : s.p.v.tiles[i].shown && s.p.gender[i] < 2;
        CHECK(Count(ops, honey ? "hc_t_male_30" : "gender_male_26") + Count(ops, honey ? "hc_t_female_30" : "gender_female_26") == sexed);
    }
    // Every hint is one the player can tap, where it is drawn.
    int chips = 0;
    for (const Op &o : ops) chips += o.kind == Op::Slice && o.s == "chip_46" && o.src[0] == 0;
    CHECK((int)s_hits.size() == chips);
    Tapped();
}

// This test collects the hints itself, so it can't see whether the game does (it didn't, once). Here is what the screen has
// to do, read from its own code: collect them while it draws, press what was tapped, and have the host pass the taps on.
static std::string Source(const char *path)
{
    std::ifstream in(path, std::ios::binary);
    std::stringstream all;
    all << in.rdbuf();
    return all.str();
}
static void Wired(void)
{
    const std::string tree = Source("../Sources/Screens/BattleTree.cpp"), host = Source("../Sources/main.cpp");
    const size_t from = tree.find("CapturePrompts(&s_hits)"), draw = tree.find("DrawStyled(canvas, clock)"), to = tree.find("CapturePrompts(nullptr)");
    CHECK(from != std::string::npos && draw != std::string::npos && to != std::string::npos && from < draw && draw < to);
    CHECK(tree.find("s_taps.Step(s_takesTaps, touching, x, y, hits,") != std::string::npos && tree.find("        Taps();\n") != std::string::npos);
    const size_t block = host.find("SetTouchBlock(OneScreen::GetPanelMode()");
    CHECK(block != std::string::npos && host.substr(block, host.find(");", block) - block).find("!OneScreen::BattleTreeTakesTaps()") != std::string::npos);
}

// --- What the game's texts say ---
static void Reading(void)
{
    using Screens::PickNeed;
    using Screens::TreeRoyal;
    CHECK(TreeRoyal("Battle Royal") && TreeRoyal("BATTLE ROYALE") && TreeRoyal("Lotta reale") && !TreeRoyal("Battle Tree") && !TreeRoyal("Kampfbaum") && !TreeRoyal(""));
    CHECK(PickNeed("1/3", 6) == 3 && PickNeed("0 / 4", 6) == 4 && PickNeed("\xEF\xBC\x91\xEF\xBC\x8F\xEF\xBC\x92", 6) == 2);
    CHECK(PickNeed("", 3) == 3 && PickNeed("2", 3) == 3 && PickNeed("1/0", 3) == 3 && PickNeed("1/12", 3) == 3 && PickNeed("1/2/3", 4) == 4);
    Screens::PickPlaces places;
    PickView v;
    const auto set = [&](const std::vector<std::string> &words) { for (int i = 0; i < 6; i++) { v.tiles[i].shown = true; v.tiles[i].name = Party[i]; v.tiles[i].label = words[i]; } places.Update(v); return places.Order(); };
    using Order = std::vector<int>;
    CHECK(set({ "", "", "", "", "", "" }).empty());
    CHECK((set({ "", "", "", "A", "", "" }) == Order{ 3 }));
    CHECK((set({ "B", "", "", "A", "", "" }) == Order{ 3, 0 }));
    CHECK((set({ "B", "", "C", "A", "", "" }) == Order{ 3, 0, 2 }));
    CHECK((set({ "A", "", "B", "", "", "" }) == Order{ 0, 2 }));        // the first one out: the rest move up
    CHECK((set({ "A", "C", "B", "", "", "" }) == Order{ 0, 2, 1 }));
    // It gives the free place to the next one instead.
    CHECK((set({ "", "C", "B", "", "", "" }) == Order{ 2, 1 }));
    CHECK((set({ "", "C", "B", "", "", "A" }) == Order{ 5, 2, 1 }));
    // One word is missed for a moment.
    CHECK((set({ "", "C", "", "", "", "A" }) == Order{ 5, 1 }));
    CHECK((set({ "", "C", "B", "", "", "A" }) == Order{ 5, 2, 1 }));
    {
        // A word is learnt once; one that comes while an earlier one is missed waits, last.
        Screens::PickPlaces fresh;
        const auto now = [&](const std::vector<std::string> &w) { PickView p = v; for (int i = 0; i < 6; i++) p.tiles[i].label = w[i]; fresh.Update(p); return fresh.Order(); };
        CHECK((now({ "", "A", "", "", "", "" }) == Order{ 1 }));
        CHECK((now({ "B", "", "", "", "", "" }) == Order{ 0 }));
        CHECK((now({ "B", "A", "", "", "", "" }) == Order{ 1, 0 }));
        CHECK((now({ "B", "", "", "A", "", "" }) == Order{ 3, 0 }));
        CHECK((now({ "B", "", "C", "A", "", "" }) == Order{ 3, 0, 2 }));
        CHECK((now({ "B", "D", "C", "A", "", "" }) == Order{ 3, 0, 2, 1 }));
        CHECK((now({ "B", "D", "C", "", "", "A" }) == Order{ 5, 0, 2, 1 }));
    }
    CHECK(set({ "", "", "", "", "", "" }).empty());
    CHECK((set({ "C", "", "A", "", "B", "" }) == Order{ 2, 4, 0 }));    // back from another screen, all at once
    for (PickTileView &t : v.tiles) t.name += "x";
    places.Update(v);
    CHECK((places.Order() == Order{ 2, 4, 0 }));
}

// --- Picture widths, and the layer ---
static void WidthsOf(void)
{
    static const float Shapes[] = { 4.f / 3.f, 1.6f, 5.f / 3.f, 16.f / 9.f, 2.f, 19.5f / 9.f, 21.f / 9.f, 32.f / 9.f };
    static std::vector<u8> pixels(400 * 240 * 3, 0);
    int seen = 0;
    for (float shape : Shapes)
        for (const Scene &s : Scenes())
            for (int honey = 0; honey < 2; honey++)
            {
                UI::Design::SetPictureAspect(shape);
                const std::vector<Op> ops = All(s, honey != 0);
                const size_t bytes = s_raw.size();
                const float left = UI::Design::PictureLeft(), right = UI::Design::PictureRight();
                for (const Op &o : ops) if (o.kind == Op::Text) CHECK(o.b.x0 >= left - 1.f && o.b.x1 <= right + 1.f && o.b.y0 >= 0.f && o.b.y1 <= 1080.f);
                // The backdrop fills the picture, and Edge's cards at the sides reach its edges.
                Box all{ 1e9f, 1e9f, -1e9f, -1e9f }, stubs = all;
                for (const Op &o : ops)
                {
                    if (o.kind != Op::Slice && o.kind != Op::Fill) continue;
                    all.x0 = std::min(all.x0, o.b.x0); all.x1 = std::max(all.x1, o.b.x1);
                    if (o.s.compare(0, 7, "t_stub_") == 0) { stubs.x0 = std::min(stubs.x0, o.b.x0); stubs.x1 = std::max(stubs.x1, o.b.x1); }
                }
                CHECK(all.x0 <= left + 1.f && all.x1 >= right - 1.f);
                if (s.name == "team" && !honey) CHECK(stubs.x0 <= left + 1.f && stubs.x1 >= right - 1.f);
                // Alola Edge's title plate shrinks with the page, too.
                if (!honey)
                    for (const Op &o : ops)
                        if (o.kind == Op::Asset && o.s.find("header_") != std::string::npos) CHECK(std::fabs(o.b.x1 - o.b.x0 - 527.f * UI::Design::Fit()) < 1.5f && std::fabs(o.b.y1 - o.b.y0 - 83.f * UI::Design::Fit()) < 1.5f);
                UI::Layer layer;
                CHECK(layer.Setup(UI::Surface{ pixels.data(), 3, 400 * 3, UI::PixelFormat::BGR8, 400, 240 }, UI::Rect{ 0, 0, 400, 240 }, 0, nullptr, 0));
                UI::Canvas canvas = layer.Begin();
                const int slot = canvas.RecordSlot();
                CHECK(slot >= 0);
                if (slot >= 0)
                {
                    if (s.kind == 0) Screens::DrawTreeFormats(canvas, s.f, honey != 0);
                    else if (s.kind == 1) Screens::DrawTreeTeam(canvas, s.t, s.team, s.title, honey != 0);
                    else Screens::DrawTreePick(canvas, s.p, honey != 0);
                    CHECK(UI::Record::BlockForTest().slot[slot].used >= bytes);
                }
                layer.Hide();
                seen++;
            }
    UI::Design::SetPictureAspect(16.f / 9.f);
    std::printf("  %d screens at 8 widths\n", seen);
}

// --- Motion ---
static void Motion(void)
{
    u32 most = 0;
    const TeamView old = Team("", 4, 3, 3).t;
    for (const Scene &s : Scenes())
        for (int honey = 0; honey < 2; honey++)
        {
            const std::vector<Op> still = All(s, honey != 0);
            const std::vector<u8> rest = s_raw;
            const bool window = s.kind == 0 ? !s.f.choices.empty() : s.kind == 1 ? !s.t.ask1.empty() : !s.p.v.menuMessage.empty() || !s.p.ask1.empty();
            for (int what = 0; what < 6; what++)
            {
                if ((what == 2 || what == 3) && !window) continue;
                if (what == 4 && s.kind != 1) continue;
                if ((what == 1 && s.kind == 1) || (what == 5 && (s.kind != 2 || s.p.order.empty()))) continue;
                bool changed = false, end = false;
                for (float t = 0.f; t < 0.9f; t += 1.f / 60.f)
                {
                    TreeClock c;
                    (what == 0 ? c.shown : what == 1 ? c.moved : what == 2 ? c.window : what == 3 ? c.chosen : what == 4 ? c.turned : c.pop) = t;
                    if (what == 1) c.from = (s.kind == 0 ? s.f.v.cursor : s.p.v.cursor) == 0 ? 1 : 0;
                    if (what == 3) c.choiceFrom = (s.kind == 0 ? s.f.choice : s.kind == 1 ? s.t.choice : s.p.v.menuMessage.empty() ? s.p.choice : s.p.v.menuCursor) == 0 ? 1 : 0;
                    if (what == 5) c.popTile = s.p.order.back();
                    for (int dir = -1; dir < 2; dir += 2)
                    {
                        c.dir = dir; c.reduced = false;
                        All(s, honey != 0, c, what == 4 ? &old : nullptr);
                        most = std::max(most, s_lastUsed);
                        changed = changed || s_raw != rest;
                        if (!TreeMoving(c)) { end = true; CHECK(s_raw == rest); }
                        if (what != 4) break;
                    }
                    c.reduced = true;
                    for (const Op &o : All(s, honey != 0, c, what == 4 ? &old : nullptr))
                    {
                        bool same = what == 1 || what == 3 || (what == 4 && t < 0.12f);        // two plates while one fades into the other; the old team
                        for (size_t q = 0; q < still.size() && !same; q++) same = still[q].kind == o.kind && Same(still[q].b, o.b, 0.1f);
                        CHECK(same);
                    }
                }
                CHECK(changed && end);
            }
        }
    CHECK(!TreeMoving(TreeClock()));
    std::printf("  largest: %u of %u bytes\n", (unsigned)most, (unsigned)(UI::Record::SlotBytes - UI::Record::SlotHeader));
}

static void Files(const std::string &art)
{
    int missing = 0;
    for (const std::string &s : s_slicesUsed)
    {
        bool found = false;
        for (const char *dir : { "battle-d", "battle-e", "common-d", "menu-d", "menu-e", "." })
            found = found || std::ifstream(art + "/" + dir + "/" + s + ".png").good();
        if (!found) { missing++; std::printf("  no PNG: %s\n", s.c_str()); }
    }
    CHECK(missing == 0 && s_slicesUsed.size() >= 90);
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
                    if (dump) Dump(dump, name, All(s, honey != 0));
                    else LayoutOf(name, s, honey != 0);
                }
        }
        UseLanguage("de");
        if (dump) continue;
        // Every type on a plate.
        for (int type = 0; type < 18; type++)
            for (int honey = 0; honey < 2; honey++) { Scene q = Pick("", 6, 3, { 3 }, 4); for (u8 &t : q.p.type) t = (u8)type; LayoutOf("type " + std::to_string(type), q, honey != 0); }
        Motion();
        WidthsOf();
    }
    UI::Design::SetGameFont(false);
    if (dump) { std::fprintf(dump, "]\n"); std::fclose(dump); return 0; }
    Reading();
    Wired();
    Files(art);
    std::printf("  layout: %d screens, %d problems; smallest text S %.0f: %s\n", screens, s_problems, s_smallest, s_smallestText.c_str());
    CHECK(s_problems == 0);
    // On a canvas that can't draw slices (the Current look's hosts) it does nothing.
    UI::Record::BlockForTest().hostFlags = UI::Record::HostDraws;
    CHECK(All(Scenes()[0], false).empty() && All(Scenes()[8], true).empty() && All(Scenes().back(), false).empty());
    UI::Design::SetGameFontSource(nullptr);
    UI::PublishGameAssets(nullptr);
    std::printf("tree_styled_test: %d checks, %d failed\n", checks, failures);
    return failures ? 1 : 0;
}
