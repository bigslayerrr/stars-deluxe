// The name keyboard in Alola Edge and Hau'oli Honeycomb (Screens/KeyboardStyled.cpp), recorded as
// the host gets it. Both looks x both fonts x 6 languages x the game's five key tables:
//   - the input is what it was: keys, characters, moves, limits and tap points give the digest taken before this look
//   - a tap in any key, at every picture width, types the letter drawn there: tap -> key -> the game's own tap point
//   - all 49 keys where the spec has them, every text inside its key, slot, chip or note
//   - every slice it names is in UI/SliceTable.inc and in plugin/art/ui
//   - the motion: at rest when it says so, Reduced only fades; the layer's box is one UI::Layer takes
//
//   keyboard_styled_test [lang dir] [art dir] [--dump file [--aspect a]]    (--dump: as JSON, for tools/)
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
#include "Screens/KeyboardStyled.hpp"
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

#include "picture_widths.hpp"

// --- The input, as one number ---
static uint64_t s_hash = 1469598103934665603ull;
static void Eat(long long v) { for (int i = 0; i < 8; i++) { s_hash ^= (u8)(v >> (8 * i)); s_hash *= 1099511628211ull; } }
static void Eat(const std::string &s) { for (char c : s) { s_hash ^= (u8)c; s_hash *= 1099511628211ull; } Eat((long long)s.size()); }
static void Eat(const KeyboardGame &g) { Eat(KeyboardUtf8(g.text, g.length)); Eat(g.length); Eat(g.max); Eat(g.shift); }
static uint64_t InputDigest(void)
{
    s_hash = 1469598103934665603ull;
    for (int language = 0; language < 10; language++)
    {
        KeyboardSetLanguage((u8)language);
        const std::vector<KeyboardKey> &keys = KeyboardKeys();
        Eat((long long)keys.size());
        for (int i = 0; i < (int)keys.size(); i++)
        {
            Eat(keys[i].name); Eat((int)keys[i].kind); Eat(keys[i].lower); Eat(keys[i].upper); Eat(keys[i].row); Eat(KeyboardFind(keys[i].name));
            for (int shift = 0; shift < 2; shift++) Eat(KeyboardKeyText(i, shift != 0));
            const int moves[4][2] = { { 1, 0 }, { -1, 0 }, { 0, 1 }, { 0, -1 } };
            for (const int *m : moves) Eat(KeyboardMove(i, m[0], m[1]));
            const UI::Rect r = KeyboardGameRect(i), old = KeyboardKeyRect(i);
            for (int v : { r.x, r.y, r.w, r.h, old.x, old.y, old.w, old.h }) Eat(v);
            const ActionDef &def = KeyboardAction(i);
            Eat(def.name); Eat((long long)def.steps.size());
            for (const ActionStep &s : def.steps)
            {
                Eat((int)s.kind); Eat(s.frames);
                if (s.button == nullptr) continue;
                const LayoutButton *b = FindLayoutButton(s.button);
                Eat(s.button); Eat(b->tapX); Eat(b->tapY);
            }
            for (int length = 0; length <= 12; length++)
                for (int shift = 0; shift < 2; shift++)
                {
                    KeyboardGame g;
                    g.max = 12; g.length = length; g.shift = shift != 0;
                    for (int c = 0; c < length; c++) g.text[c] = (u16)('a' + c);
                    for (int chars = 0; chars < 3; chars++) for (int deletes = 0; deletes < 3; deletes++) Eat((int)KeyboardPressKey(i, g, chars, deletes));
                    const int pending[3] = { i, (i + 7) % (int)keys.size(), i };
                    Eat(KeyboardEcho(g, pending, 3));
                }
        }
    }
    KeyboardSetLanguage(2);
    return s_hash;
}

// --- Scenes ---
using Screens::KeyboardClock;
struct Scene { std::string name; KeyboardView v; };
static const char *LookName(bool honey) { return honey ? "honeycomb" : "edge"; }
static const u8 Tables[5] = { 2, 3, 4, 5, 6 };      // the game's text language: en, fr, it, de, es
static const char *const TableNames[5] = { "en", "fr", "it", "de", "es" };

static KeyboardView View(const std::vector<u16> &name, int max, bool shift, const char *cursor)
{
    KeyboardView v;
    v.game.max = max;
    v.game.length = (int)name.size();
    for (size_t i = 0; i < name.size(); i++) v.game.text[i] = name[i];
    v.game.shift = shift;
    v.cursor = KeyboardFind(cursor);
    CHECK(v.cursor >= 0);
    return v;
}
static std::vector<Scene> Scenes(void)
{
    const std::vector<u16> bobo = { 'B', 'o', 'b', 'o', GameMale }, wide(12, 'W'), long16 = { 'M', 'W', 0xC4, 0xD6, 0xDC, 0xDF, 'm', 'w', '@', '%', 'Q', 'g', GameFemale, 0x201C, 'j', 'W' };
    std::vector<Scene> out = {
        { "typing", View(bobo, 12, false, "g") },
        { "empty", View({}, 12, true, "excl") },
        { "one", View({ 'A' }, 12, false, "delete") },
        { "full", View(wide, 12, false, "ok") },
        { "sixteen", View(std::vector<u16>(long16.begin(), long16.begin() + 15), 16, true, "space") },
        { "sixteen-full", View(long16, 16, false, "shift") },
        { "eight", View({ 'B', 'o', 'x', ' ', '1' }, 8, true, "shift") },
        { "no-limit", View(bobo, 0, false, "quote_close") },
    };
    Scene note = { "note", View(wide, 12, false, "p") };
    note.v.message = Lang::Get("kb.full", "The name is full: B deletes, START goes to OK");
    out.push_back(note);
    Scene page = { "switching", View(bobo, 12, false, "e_acute") };
    page.v.game.qwerty = false;
    page.v.message = Lang::Get("kb.switching", "Switching the game's keyboard back to QWERTY...");
    out.push_back(page);
    return out;
}
static std::vector<Op> Draw(const KeyboardView &v, bool honey, const KeyboardClock &c = KeyboardClock())
{
    return Ops([&](UI::Canvas &cv) { DrawKeyboardStyled(cv, v, honey, c); });
}

// --- Where the spec has the keys ---
static const int SpecX[5][12] = {
    { 56, 191, 326, 461, 597, 732, 867, 1002, 1137, 1273, 1408, 1536 },
    { 123, 259, 394, 529, 664, 799, 935, 1070, 1205, 1340, 1469 },
    { 191, 326, 461, 597, 732, 867, 1002, 1137, 1273, 1408, 1543, 1678 },
    { 259, 394, 529, 664, 799, 935, 1070, 1205, 1340, 1475, 1611, 1746 },
    { 56, 1408 } };
static Box KeyAt(int index)
{
    const std::vector<KeyboardKey> &keys = KeyboardKeys();
    int n = 0;
    for (int i = 0; i < index; i++) n += keys[i].row == keys[index].row;
    const KeyKind k = keys[index].kind;
    const float w = k == KeyKind::Delete ? 338.f : k == KeyKind::Ok ? 406.f : k == KeyKind::Space ? 1338.f : k == KeyKind::Shift ? 466.f : 122.f;
    const float x = (float)SpecX[keys[index].row][n], y = 292.f + 118.f * (float)keys[index].row;
    return Box{ x, y, x + w, y + 100.f };
}

// The shape of a slice drawn in `pieces` parts from ops[at] on.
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
static std::string Plain(const Op &o) { return o.kind != Op::Slice ? std::string() : o.s.compare(0, 3, "hc_") == 0 ? o.s.substr(3) : o.s; }
static bool Same(const Box &a, const Box &b, float by) { return std::fabs(a.x0 - b.x0) < by && std::fabs(a.y0 - b.y0) < by && std::fabs(a.x1 - b.x1) < by && std::fabs(a.y1 - b.y1) < by; }

struct Seen { std::map<int, Box> keys; std::map<int, std::string> label; std::vector<Box> chips; Box note = {}; int gold = -1; };
static Seen Look(const std::vector<Op> &ops, const KeyboardView &v, bool honey, float fit = 1.f)
{
    Seen seen;
    const auto to = [fit](Box b) { return Box{ 960.f + (b.x0 - 960.f) * fit, 540.f + (b.y0 - 540.f) * fit, 960.f + (b.x1 - 960.f) * fit, 540.f + (b.y1 - 540.f) * fit }; };
    const int n = (int)KeyboardKeys().size();
    const auto find = [&](const Box &b) { for (int i = 0; i < n; i++) if (Same(b, to(KeyAt(i)), 1.2f)) return i; return -1; };
    int last = -1;
    for (size_t i = 0; i < ops.size(); i++)
    {
        const std::string p = Plain(ops[i]);
        if (p.empty()) continue;
        s_slicesUsed.insert(ops[i].s);
        CHECK(UI::Slices::Find(ops[i].s.c_str()) != nullptr);
        const bool gold = p == "c_pslot_gold_sel";
        if (gold || (p.compare(0, 2, "k_") == 0 && p.find("_72x60") == std::string::npos))
        {
            CHECK((ops[i].s[0] == 'h') == honey);
            const int k = find(Whole(ops, i, gold ? 3 : 1));
            CHECK(k >= 0 && seen.keys.count(k) == 0);
            if (k < 0) continue;
            seen.keys[k] = to(KeyAt(k));
            last = k;
            if (gold) { seen.gold = k; i += 2; continue; }
            const KeyKind kind = KeyboardKeys()[k].kind;
            CHECK(p == (kind == KeyKind::Delete ? "k_delete_338x100" : kind == KeyKind::Ok ? "k_ok_406x100" : kind == KeyKind::Space ? "k_space_1338x100"
                        : kind == KeyKind::Shift ? (v.game.shift ? "k_shift_on_466x100" : "k_shift_466x100") : "k_letter_122x100"));
        }
        else if (p.find("_72x60") != std::string::npos)
        {
            // OK's and Shift's sign, on the key just drawn.
            const KeyKind kind = last < 0 ? KeyKind::Char : KeyboardKeys()[last].kind;
            const std::string sign = kind == KeyKind::Ok ? "k_return_72x60" : kind != KeyKind::Shift ? "?" : v.game.shift ? "k_up_on_72x60" : "k_up_72x60";
            CHECK(p == sign + (last == v.cursor ? "_dark" : ""));
            CHECK(In(ops[i].b, seen.keys[last]));
            const Box b = Whole(ops, i, 1);
            CHECK(std::fabs((b.x0 + b.x1) / 2.f - (seen.keys[last].x0 + seen.keys[last].x1) / 2.f) < 1.5f);
        }
        else if (p == "chip_46") { seen.chips.push_back(Whole(ops, i, 3)); i += 2; }
        else if (p == "bl_note_34" || p == "bl_wait_34")
        {
            CHECK((p == "bl_wait_34") == !v.game.qwerty);
            for (const Op &o : ops) if (o.kind == Op::Fill && In(ops[i].b, o.b) && o.b.y1 - o.b.y0 < 70.f) seen.note = o.b;
        }
    }
    CHECK((int)seen.keys.size() == n && last == v.cursor && seen.gold == v.cursor);      // the gold one last
    return seen;
}

static void LayoutOf(const std::string &where, const KeyboardView &v, const std::vector<Op> &ops, bool honey)
{
    const auto bad = [&](const std::string &what) { if (s_problems++ < 40) std::printf("  %s: %s\n", where.c_str(), what.c_str()); };
    Seen seen = Look(ops, v, honey);
    const int slots = v.game.max, n = (int)KeyboardKeys().size();
    const float p = slots > 0 ? std::min(88.f, 1400.f / slots) : 0.f, first = 960.f - slots * p / 2.f;
    // The lines under the letters' places and the gold ones.
    int lines = 0, gold = 0, carets = 0;
    for (const Op &o : ops)
    {
        if (o.kind != Op::Fill) continue;
        const float w = o.b.x1 - o.b.x0, h = o.b.y1 - o.b.y0;
        const bool yellow = (o.colour & 0xFFFFFF) == 0x3FD2FF;
        if (std::fabs(o.b.y0 - 204.f) < 0.6f && std::fabs(h - 10.f) < 0.6f)
        {
            const int i = (int)std::floor((o.b.x0 - first) / p);
            CHECK(i >= 0 && i < slots && std::fabs((o.b.x0 + o.b.x1) / 2.f - (first + (i + 0.5f) * p)) < 0.6f && std::fabs(w - 0.84f * p) < 0.8f);
            CHECK(yellow == (i == v.game.length));
            lines++; gold += yellow;
        }
        if (yellow && std::fabs(h - 80.f) < 0.6f) carets++;
    }
    const bool full = slots > 0 && v.game.length >= slots;
    CHECK(lines == slots && gold == (slots > 0 && !full ? 1 : 0) && carets == (full ? 0 : 1));
    // The texts: the name, a label on each key with words or a letter, the chips or the note.
    std::vector<const Op *> texts;
    int name = 0;
    size_t chip = 0;
    bool noted = false;
    for (const Op &t : ops)
    {
        if (t.kind != Op::Text) continue;
        texts.push_back(&t);
        const std::string what = "\"" + t.s + "\"";
        if (t.size < s_smallest) { s_smallest = t.size; s_smallestText = t.s + " (" + where + ")"; }
        if (t.b.y1 < 210.f)
        {
            if (slots > 0)
            {
                const float mid = first + (name + 0.5f) * p;
                CHECK(t.s == KeyboardUtf8(&v.game.text[name], 1));
                if (std::fabs((t.b.x0 + t.b.x1) / 2.f - mid) > 1.f || t.b.x1 - t.b.x0 > p + 1.f) bad(what + " off its place");
            }
            else if (!In(t.b, Box{ 250.f, 60.f, 1640.f, 200.f })) bad(what + " outside its box");
            name++;
            continue;
        }
        if (t.b.y0 > 890.f)
        {
            if (v.message != nullptr)
            {
                if (!In(t.b, Box{ seen.note.x0 + 66.f, seen.note.y0, seen.note.x1 - 30.f, seen.note.y1 })) bad(what + " outside its note");
                noted = true;
                continue;
            }
            bool in = false;
            for (const Box &c : seen.chips) in = in || In(t.b, Box{ c.x0 + 10.f, c.y0, c.x1 - 14.f, c.y1 });
            if (!in) bad(what + " outside its hint");
            chip++;
            continue;
        }
        int on = -1;
        for (const auto &k : seen.keys) if (In(t.b, k.second)) on = k.first;
        if (on < 0) { bad(what + " on no key"); continue; }
        const Box &k = seen.keys[on];
        if (!In(t.b, Box{ k.x0 + 10.f, k.y0 + 10.f, k.x1 - 10.f, k.y1 - 10.f })) bad(what + " spills over its key");
        CHECK(((t.colour & 0xFFFFFF) == 0xFFFFFF) == (on != v.cursor) && (t.rim > 0.f) == (on != v.cursor));
        CHECK(seen.label.count(on) == 0);
        seen.label[on] = t.s;
    }
    CHECK(name == (slots > 0 ? v.game.length : v.game.length > 0 ? 1 : 0));
    CHECK(v.message != nullptr ? noted && seen.chips.empty() : seen.chips.size() == 5 && chip >= 6);
    for (size_t i = 0; i < texts.size(); i++)
        for (size_t j = i + 1; j < texts.size(); j++) if (Meet(texts[i]->b, texts[j]->b, 1.5f)) bad("\"" + texts[i]->s + "\" on \"" + texts[j]->s + "\"");
    for (int i = 0; i < n; i++)
    {
        const KeyKind kind = KeyboardKeys()[i].kind;
        if (kind == KeyKind::Char) CHECK(seen.label[i] == KeyboardKeyText(i, v.game.shift));
        else CHECK((seen.label.count(i) == 1) == (kind == KeyKind::Delete || kind == KeyKind::Space));
    }
    // The five hints: centred together, 14 apart, each with its own button where it is drawn.
    CHECK(s_hits.size() == (v.message != nullptr ? 0u : 5u));
    static const UI::Theme::Button Order[5] = { UI::Theme::Button::A, UI::Theme::Button::B, UI::Theme::Button::Y, UI::Theme::Button::X, UI::Theme::Button::Start };
    for (size_t i = 0; i < seen.chips.size() && i < s_hits.size(); i++)
    {
        const Box &c = seen.chips[i];
        const UI::Rect r = s_hits[i].r;
        CHECK(s_hits[i].button == Order[i]);
        CHECK(std::fabs(r.x * 4.5f + 60.f - c.x0) < 5.f && std::fabs(r.Right() * 4.5f + 60.f - c.x1) < 5.f && std::fabs(r.y * 4.5f - c.y0) < 5.f);
        if (i > 0) CHECK(std::fabs(c.x0 - seen.chips[i - 1].x1 - 14.f) < 1.2f);
    }
    if (seen.chips.size() == 5) CHECK(std::fabs(seen.chips[0].x0 + seen.chips[4].x1 - 1920.f) < 2.f && seen.chips[0].x0 > 40.f);
}

// --- Taps ---

// What the game types when its key at (x, y) of the bottom screen is touched.
static int GameKeyAt(int x, int y)
{
    for (const LayoutButton &b : LayoutButtons)
        if (std::string(b.name).compare(0, 9, "strinput.") == 0 && x >= b.x0 && x <= b.x1 && y >= b.y0 && y <= b.y1) return KeyboardFind(b.name + 9);
    return -1;
}
static void Taps(void)
{
    static const float Shapes[] = { 4.f / 3.f, 5.f / 3.f, 1.6f, 16.f / 9.f, 2.f, 19.5f / 9.f, 21.f / 9.f };
    int typed = 0;
    for (float shape : Shapes)
        for (int table = 0; table < 5; table++)
            for (int shift = 0; shift < 2; shift++)
                for (int honey = 0; honey < 2; honey++)
                {
                    UI::Design::SetPictureAspect(shape);
                    KeyboardSetLanguage(Tables[table]);
                    const float fit = UI::Design::Fit();
                    const KeyboardView v = View({ 'B' }, 12, shift != 0, "g");
                    const Seen seen = Look(Draw(v, honey != 0), v, honey != 0, fit);
                    const std::vector<UI::Theme::PromptHit> hits = s_hits;
                    std::map<int, std::string> label;
                    for (const Op &t : Draw(v, honey != 0))
                        if (t.kind == Op::Text) for (const auto &k : seen.keys) if (In(t.b, k.second)) label[k.first] = t.s;
                    const auto tap = [&](float x, float y) {
                        const float lx = (x - 60.f) / 4.5f, ly = y / 4.5f;
                        UI::Theme::Button b;
                        return UI::Theme::HitPrompt(hits, (UI::s32)lx, (UI::s32)ly, b) ? -2 : Screens::KeyboardStyledTap(lx, ly);
                    };
                    for (const auto &k : seen.keys)
                    {
                        const Box &b = k.second;
                        const float cx = (b.x0 + b.x1) / 2.f, cy = (b.y0 + b.y1) / 2.f;
                        CHECK(tap(cx, cy) == k.first);
                        for (float x : { b.x0 + 1.f, cx, b.x1 - 1.f }) for (float y : { b.y0 + 1.f, cy, b.y1 - 1.f }) CHECK(tap(x, y) == k.first);
                        // Half a gap away counts, wherever no other key is nearer.
                        CHECK(tap(b.x0 - 2.5f * fit, cy) == k.first && tap(b.x1 + 2.5f * fit, cy) == k.first && tap(cx, b.y1 + 8.f * fit) == k.first && tap(cx, b.y0 - 8.f * fit) == k.first);
                        // The key it presses in the game types what stands on ours.
                        const ActionDef &def = KeyboardAction(k.first);
                        const LayoutButton *at = FindLayoutButton(def.steps[0].button);
                        CHECK(def.steps[0].kind == StepKind::Tap && at != nullptr && GameKeyAt(at->tapX, at->tapY) == k.first);
                        if (KeyboardKeys()[k.first].kind != KeyKind::Char) continue;
                        KeyboardGame g = v.game;
                        CHECK(KeyboardPressKey(k.first, g, 0, 0) == KeyboardPress::Tap);
                        g = KeyboardEcho(g, &k.first, 1);
                        CHECK(g.length == 2 && KeyboardUtf8(&g.text[1], 1) == label[k.first]);
                        typed++;
                    }
                    const auto to = [fit](float x, float mid) { return mid + (x - mid) * fit; };
                    // Nothing beside the rows, over them or between them and the hints.
                    for (float x : { 20.f, 960.f, 1900.f }) for (float y : { 100.f, 278.f, 880.f }) CHECK(tap(to(x, 960.f), to(y, 540.f)) == -1);
                    CHECK(tap(to(100.f, 960.f), to(460.f, 540.f)) == -1 && tap(to(1890.f, 960.f), to(460.f, 540.f)) == -1);
                    // The layer these are drawn in is one the plugin gets.
                    static std::vector<u8> pixels(400 * 240 * 3, 0);
                    const UI::Surface surface{ pixels.data(), 3, 400 * 3, UI::PixelFormat::BGR8, 400, 240 };
                    UI::Layer layer;
                    CHECK(layer.Setup(surface, Screens::KeyboardStyledArea, 0, nullptr, 0));
                }
    KeyboardSetLanguage(2);
    UI::Design::SetPictureAspect(16.f / 9.f);
    std::printf("  taps: %d letters typed as drawn\n", typed);
}

static void Motion(void)
{
    u32 most = 0;
    for (const Scene &s : Scenes())
        for (int honey = 0; honey < 2; honey++)
        {
            const std::vector<Op> still = Draw(s.v, honey != 0);
            const std::vector<u8> rest = s_raw;
            const auto sweep = [&](const std::function<void(KeyboardClock &, float)> &set, bool travels) {
                bool changed = false;
                for (float t = 0.f; t < 0.5f; t += 1.f / 60.f)
                {
                    KeyboardClock c;
                    set(c, t);
                    const std::vector<Op> a = Draw(s.v, honey != 0, c);
                    most = std::max(most, s_lastUsed);
                    changed = changed || s_raw != rest;
                    if (!KeyboardStyledMoving(c)) CHECK(s_raw == rest);
                    // Reduced: whatever is there stands where it will stand.
                    c.reduced = true;
                    for (const Op &o : Draw(s.v, honey != 0, c))
                    {
                        bool same = false;
                        for (const Op &q : still) same = same || (q.kind == o.kind && std::fabs(q.b.x0 - o.b.x0) < 0.1f && std::fabs(q.b.y0 - o.b.y0) < 0.1f);
                        if (!travels || o.kind != Op::Slice) CHECK(same);
                    }
                }
                CHECK(changed);
            };
            sweep([](KeyboardClock &c, float t) { c.shown = t; }, false);
            const int from = s.v.cursor == 5 ? 6 : 5;
            sweep([&](KeyboardClock &c, float t) { c.moved = t; c.from = from; }, true);
            // The cursor: two gold keys while it goes, the new one on top; the letters don't wait for it.
            KeyboardClock c;
            c.from = from; c.moved = 0.02f;
            CHECK(KeyboardStyledMoving(c));
            int gold = 0;
            size_t letters = 0, before = 0;
            for (const Op &o : Draw(s.v, honey != 0, c)) { gold += Plain(o) == "c_pslot_gold_sel" && o.src[0] == 0; letters += o.kind == Op::Text; }
            for (const Op &o : still) before += o.kind == Op::Text;
            CHECK(gold == 2 && letters == before);
            // Opening: the keys start 30 px lower.
            c = KeyboardClock();
            c.shown = 0.03f;
            float low = 0.f;
            for (const Op &o : Draw(s.v, honey != 0, c)) if (Plain(o) == "k_space_1338x100") low = Whole({ o }, 0, 1).y0;
            if (s.v.cursor != KeyboardFind("space")) CHECK(low > 764.f + 8.f && low < 764.f + 30.f);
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
    CHECK(missing == 0 && s_slicesUsed.size() >= 30);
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

    // Taken from KeyboardGrid.cpp before this look: what any press, tap or move does.
    CHECK(InputDigest() == 0x64661e8977fe792full);

    int screens = 0;
    if (dump) std::fprintf(dump, "[");
    for (int font = 0; font < 2; font++)
    {
        UI::Design::SetGameFont(font == 1);
        for (const char *code : Codes)
        {
            UseLanguage(code);
            for (int table = 0; table < 5; table++)
            {
                KeyboardSetLanguage(Tables[table]);
                for (const Scene &s : Scenes())
                    for (int honey = 0; honey < 2; honey++)
                        for (int glyphs = 0; glyphs < (dump ? 1 : 4); glyphs++)
                        {
                            { Settings st = GetSettings(); st.glyphs = (GlyphFamily)glyphs; SetSettings(st); }
                            const std::string name = std::string(LookName(honey)) + "/" + (font ? "game font" : "nunito") + "/" + code + "/" + TableNames[table] + " keys/" + s.name;
                            const std::vector<Op> ops = Draw(s.v, honey != 0);
                            if (dump) { Dump(dump, name, ops); continue; }
                            LayoutOf(name, s.v, ops, honey != 0);
                            screens++;
                        }
                { Settings st = GetSettings(); st.glyphs = GlyphFamily::ThreeDS; SetSettings(st); }
            }
        }
        KeyboardSetLanguage(2);
        UseLanguage("de");
        if (dump) continue;
        Motion();
        for (const Scene &s : Scenes()) for (int honey = 0; honey < 2; honey++) Widths(std::string(LookName(honey)) + "/" + s.name, [&] { Draw(s.v, honey != 0); });
    }
    UI::Design::SetGameFont(false);
    if (dump) { std::fprintf(dump, "]\n"); std::fclose(dump); return 0; }
    UseLanguage("en");
    Taps();
    Files(art);
    std::printf("  layout: %d screens, %d problems; %d widths; smallest text S %.0f: %s\n", screens, s_problems, s_widths, s_smallest, s_smallestText.c_str());
    CHECK(s_problems == 0);
    // On a canvas that can't draw slices (the Current look's hosts) it does nothing.
    UI::Record::BlockForTest().hostFlags = UI::Record::HostDraws;
    CHECK(Draw(Scenes()[0].v, false).empty());
    UI::Design::SetGameFontSource(nullptr);
    UI::PublishGameAssets(nullptr);
    std::printf("keyboard_styled_test: %d checks, %d failed\n", checks, failures);
    return failures ? 1 : 0;
}
