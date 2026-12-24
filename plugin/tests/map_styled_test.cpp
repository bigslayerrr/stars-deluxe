// The walking map in Alola Edge and Hau'oli Honeycomb (Screens/MapStyled.cpp), recorded as the host
// gets it. Both looks x both fonts x 6 languages:
//   - a town with and without a second line, a building, a cave, Aether Paradise, no name, long names, every map key;
//     every text in its place, none on another, nothing of ours over the window but the panel with its opening
//   - every slice it names is in UI/SliceTable.inc and in plugin/art/ui
//   - the arrow: all 360 facings, 24 pictures; a step or a small turn draws nothing new
//   - eight widths, 4:3 to 32:9: always the same place, a real UI::Layer takes its box
//   - the window on the bottom screen that takes taps is the opening on the picture
//
//   map_styled_test [lang dir] [art dir] [--dump file [--aspect a]]    (--dump: as JSON, for tools/)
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
#include "Screens/MapStyled.hpp"
#include "Settings.hpp"
#include "UI/Design.hpp"
#include "UI/GameAssets.hpp"
#include "UI/IconService.hpp"
#include "UI/Layer.hpp"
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
struct Scene { const char *name; int place; int sub; int island; bool indoor; int yaw; const char *key; };
static const Scene Scenes[] = {     // place, sub: Words; -1 none, -2 far too long
    { "town", 0, -1, 0, false, 180, "ZR" },
    { "town-two-lines", 0, 0, 0, false, 45, "ZR" },
    { "building", 1, -1, 1, true, 0, "ZR" },
    { "building-two-lines", 0, 1, 2, true, 270, "ZR" },
    { "aether", 2, -1, 4, true, 120, "ZR" },
    { "cave", 3, -1, 3, false, 300, "Select" },
    { "no-name", -1, -1, -1, false, 90, "ZR" },
    { "no-island-indoors", 1, -1, -1, true, 200, "ZR" },
    { "long", -2, -2, 0, true, 10, "Start+Select" },
    { "key-b", 0, -1, 0, false, 180, "B" },
    { "no-key", 0, -1, 0, false, 180, "none" },
};
struct Words { const char *lang, *place[4], *sub[2]; };
static const Words AllWords[] = {
    { "en", { "Hau'oli City", "Trainers' School", "Aether Paradise", "Vast Poni Canyon" }, { "Shopping District", "Marina" } },
    { "de", { "Hauholi City", "Trainerschule", "\u00C6ther-Paradies", "Canyon von Poni" }, { "Einkaufsviertel", "Hafen" } },
    { "es", { "Ciudad Hauoli", "Escuela de Entrenadores", "Para\u00edso \u00C6ther", "Ca\u00f1\u00f3n de Poni" }, { "Zona comercial", "Zona portuaria" } },
    { "it", { "Hau'oli", "Scuola Allenatori", "Fondazione \u00C6ther", "Canyon di Poni" }, { "Zona commerciale", "Porto" } },
    { "pt-BR", { "Hau'oli City", "Trainers' School", "Aether Paradise", "Vast Poni Canyon" }, { "Shopping District", "Marina" } },
    { "fr", { "Ekaeka", "\u00c9cole de Dresseurs", "Paradis \u00C6ther", "Canyon de Poni" }, { "Quartier commer\u00e7ant", "Port de plaisance" } },
};
static const char *const LongName = "WWWWWWWW Laboratorio de investigaci\u00f3n de Kukui";
static MapView ViewOf(const Scene &s, const Words &w)
{
    MapView v;
    v.known = v.picture = true;
    v.zone = 118; v.x = 1200; v.z = -340; v.yaw = s.yaw;
    v.indoor = s.indoor;
    v.hasIsland = s.island >= 0; v.island = s.island >= 0 ? (u32)s.island : 0;
    const auto put = [](char *dst, const char *text) { std::snprintf(dst, 64, "%s", text); };
    put(v.place, s.place == -2 ? LongName : s.place < 0 ? "" : w.place[s.place]);
    put(v.sub, s.sub == -2 ? LongName : s.sub < 0 ? "" : w.sub[s.sub]);
    std::snprintf(v.key, sizeof(v.key), "%s", s.key);
    return v;
}
static const char *LookName(bool honey) { return honey ? "honeycomb" : "edge"; }
static std::vector<Op> Draw(const MapView &v, bool honey) { return Ops([&](UI::Canvas &canvas) { Screens::DrawMapStyled(canvas, v, honey); }); }
static Box Shape(const Op &o)
{
    const UI::Slices::Info *s = UI::Slices::Find(o.s.c_str());
    if (s == nullptr) return o.b;
    const float kx = (o.b.x1 - o.b.x0) / s->pngW, ky = (o.b.y1 - o.b.y0) / s->pngH;
    const float x = o.b.x0 - s->ox * kx, y = o.b.y0 - s->oy * ky;
    return Box{ x, y, x + s->shapeW * kx, y + s->shapeH * ky };
}
static bool Near(const Box &a, float x, float y, float w, float h) { return std::fabs(a.x0 - x) < 0.6f && std::fabs(a.y0 - y) < 0.6f && std::fabs(a.x1 - x - w) < 0.6f && std::fabs(a.y1 - y - h) < 0.6f; }

static int PageByte(void)
{
    for (size_t at = 0; at + 4 <= s_raw.size(); at += s_raw[at + 1] * 4u)
        if (s_raw[at] == UI::Record::OpTag && s_raw[at + 6] == UI::Record::TagPage) return s_raw[at + 7];
    return -1;
}


static const Box Opening = { Screens::MapOpening[0], Screens::MapOpening[1], Screens::MapOpening[0] + Screens::MapOpening[2], Screens::MapOpening[1] + Screens::MapOpening[3] };

static void Layout(const std::string &where, const Scene &s, const MapView &v, const std::vector<Op> &ops, bool honey)
{
    const auto bad = [&](const std::string &what) { if (s_problems++ < 40) std::printf("  %s: %s\n", where.c_str(), what.c_str()); };
    static const char *const islands[4] = { "map.island.melemele", "map.island.akala", "map.island.ulaula", "map.island.poni" };
    static const char *const english[4] = { "Melemele Island", "Akala Island", "Ula'ula Island", "Poni Island" };
    const std::string island = s.island >= 0 && s.island < 4 ? Lang::Get(islands[s.island], english[s.island]) : "";
    const std::string place = v.place[0] ? std::string(v.place) : "Zone 118", indoors = Lang::Get("map.indoors", "Indoors"), close = Lang::Get("prompt.close", "Close");
    const bool two = v.sub[0] != 0, plain = s.key == std::string("B") || s.key == std::string("none");
    const float rowY = two ? 262.f : 250.f;
    int panels = 0, needles = 0, pins = 0;
    Box row = {}, chip = {};
    std::vector<Box> texts;
    for (const Op &o : ops)
    {
        const bool panel = o.s.find("m_panel_") != std::string::npos;
        // One picture lies there, and it is see-through (plugin/art/ui).
        if (!panel && Meet(o.b, Opening)) bad("something over the window: " + o.s);
        CHECK(o.kind != Op::Image && o.kind != Op::Line && o.kind != Op::Path);
        if (o.kind == Op::Fill && Near(o.b, 412.f, rowY, o.b.x1 - o.b.x0, 60.f)) row = o.b;
        if (o.kind != Op::Slice) continue;
        s_slicesUsed.insert(o.s);
        CHECK(UI::Slices::Find(o.s.c_str()) != nullptr);
        for (const char *own : { "m_panel", "m_ticks", "f_title", "x_flora" })
            if (o.s.find(own) != std::string::npos) CHECK((o.s.compare(0, 3, "hc_") == 0) == honey);
        if (panel) { panels++; if (!Near(Shape(o), 346.f, 18.f, 1228.f, 1000.f)) bad("the panel's place"); }
        if (o.s.find("m_ticks") != std::string::npos && !Near(Shape(o), 1280.f, 102.f, 224.f, 224.f)) bad("the marks' place");
        if (o.s.find("m_needle_") != std::string::npos)
        {
            needles++;
            if (!Near(Shape(o), 1322.f, 144.f, 140.f, 140.f)) bad("the arrow's place");
            CHECK(std::atoi(o.s.c_str() + 9) == Screens::MapNeedle(s.yaw));
        }
        if (o.s == "m_pin_36x42") { pins++; if (!Near(Shape(o), 432.f, rowY + 9.f, 36.f, 42.f)) bad("the pin's place"); }
        if (o.s == "p_disc_300" && !Near(Shape(o), 1272.f, 94.f, 240.f, 240.f)) bad("the disc's place");
        if (o.s == "hc_p_gem_egg_330" && !Near(Shape(o), 1260.f, 98.f, 264.f, 232.f)) bad("the egg's place");
        if (o.s.find("chip_46") == 0) chip = Box{ chip.x1 > 0.f ? std::min(chip.x0, o.b.x0) : o.b.x0, Screens::MapHintY, std::max(chip.x1, o.b.x1), Screens::MapHintY + 46.f };
    }
    CHECK(panels == 1 && needles == 1 && pins == (island.empty() ? 0 : 1) && (row.x1 > 0.f) == !island.empty());
    // The chip's shape without the slice's rim (its shadow reaches past the shape on each side).
    const UI::Slices::Info *rim = UI::Slices::Find("chip_46");
    CHECK(rim != nullptr);
    const float shape0 = rim ? chip.x0 - (float)rim->ox : chip.x0, shape1 = rim ? chip.x1 - (float)(rim->pngW - rim->shapeW + rim->ox) : chip.x1;
    int placed = 0, second = 0, named = 0, pills = 0, hints = 0, norths = 0, keys = 0;
    for (const Op &t : ops)
    {
        if (t.kind != Op::Text) continue;
        texts.push_back(t.b);
        if (t.size < s_smallest) { s_smallest = t.size; s_smallestText = t.s + " (" + where + ")"; }
        const auto in = [&](const char *what, const Box &room) { if (!In(t.b, room, 1.f)) bad(std::string(what) + " \"" + t.s + "\" outside its room"); };
        if (t.s == place && t.b.y0 < 200.f && (!two || t.base < 180.f)) { placed++; in("the place", Box{ 412.f, two ? 110.f : 140.f, 1152.f, two ? 182.f : 212.f }); CHECK(t.size >= 34.f || s.place == -2); }
        else if (two && t.s == v.sub) { second++; in("the second line", Box{ 412.f, 188.f, 1152.f, 236.f }); }
        else if (!island.empty() && t.s == island) { named++; in("the island", Box{ 486.f, row.y0, row.x1 - 28.f, row.y1 }); }
        else if (t.s == indoors) { pills++; in("the pill", Box{ island.empty() ? 412.f : row.x1 + 20.f, rowY + 16.f, 1200.f, rowY + 44.f }); }
        else if (t.s == "N") { norths++; CHECK(std::fabs((t.b.x0 + t.b.x1) / 2.f - 1392.f) < 1.f); }
        else if (t.s == close) { hints++; in("the hint", Box{ shape0 + 48.f, Screens::MapHintY, shape1 - 14.f, Screens::MapHintY + 46.f }); }
        else if (!plain && t.s == s.key) { keys++; in("the key", Box{ shape0 + 46.f, Screens::MapHintY + 8.f, shape1 - 40.f, Screens::MapHintY + 38.f }); }
        else bad("an unknown text \"" + t.s + "\"");
        if (t.size < 10.f) bad("\"" + t.s + "\" too small");
    }
    CHECK(placed == 1 && second == two && named == !island.empty() && pills == s.indoor && hints == 1 && norths == 1 && keys == !plain);
    // The hint is also the tap that closes the map (MapCloseTap): centred on the picture, as wide as MapHintWidth says, clear of the
    // window under it and of the island row and the compass above.
    CHECK(std::fabs((shape0 + shape1) / 2.f - Screens::MapHintMid) <= 1.f && std::fabs(shape1 - shape0 - Screens::MapHintWidth(s.key)) <= 1.f);
    CHECK(chip.y1 + 14.f < Screens::MapOpening[1] && chip.y0 - 14.f >= rowY + 60.f - 1.f);
    CHECK((int)s_hits.size() == plain);
    for (size_t i = 0; i < texts.size(); i++)
        for (size_t j = i + 1; j < texts.size(); j++)
            if (Meet(texts[i], texts[j])) bad("two texts on each other");
}

static void Needles(void)
{
    CHECK(Screens::MapNeedle(180) == 0 && Screens::MapNeedle(90) == 6 && Screens::MapNeedle(0) == 12 && Screens::MapNeedle(270) == 18);
    for (int yaw = -720; yaw <= 720; yaw++)
    {
        const int n = Screens::MapNeedle(yaw), off = ((180 - yaw - n * 15) % 360 + 540) % 360 - 180;
        CHECK(n >= 0 && n < 24 && std::abs(off) <= 8);
        CHECK(Screens::MapNeedle(yaw + 360) == n);
    }
    // What is drawn alike is the same list, and what isn't is told apart.
    for (int honey = 0; honey < 2; honey++)
    {
        const MapView v = ViewOf(Scenes[1], AllWords[0]);
        Draw(v, honey != 0);
        const std::vector<u8> raw = s_raw;
        MapView w = v; w.x += 40; w.z -= 7; w.yaw += 3;
        CHECK(Screens::MapDrawnSame(v, w)); Draw(w, honey != 0); CHECK(s_raw == raw);
        for (int i = 0; i < 8; i++)
        {
            w = v;
            if (i == 0) w.yaw += 15;
            if (i == 1) w.indoor = !w.indoor;
            if (i == 2) w.hasIsland = false;
            if (i == 3) w.island = 2;
            if (i == 4) w.place[0] = 'B';
            if (i == 5) w.sub[0] = 0;
            if (i == 6) w.key[1] = 'L';
            if (i == 7) w.known = false;
            CHECK(!Screens::MapDrawnSame(v, w)); Draw(w, honey != 0); CHECK(s_raw != raw);
        }
        // Before the first reading: the panel alone, without a place or an arrow.
        for (const Op &o : Draw(MapView(), honey != 0)) CHECK(o.s.find("needle") == std::string::npos && (o.kind != Op::Text || (o.b.y0 >= Screens::MapHintY - 1.f && o.b.y1 <= Screens::MapHintY + 47.f) || o.s == "N"));
        CHECK(PageByte() == 3);     // at once in every Menu Motion, as the app's picture under it
    }
}

static void Shapes(void)
{
    static std::vector<u8> pixels(400 * 240 * 3, 0);
    const UI::Surface fb{ pixels.data(), 3, 400 * 3, UI::PixelFormat::BGR8, 400, 240 };
    for (int honey = 0; honey < 2; honey++)
        for (const Scene &s : Scenes)
        {
            const MapView v = ViewOf(s, AllWords[0]);
            UI::Design::SetPictureAspect(16.f / 9.f);
            Draw(v, honey != 0);
            const std::vector<u8> normal = s_raw;
            for (float shape : { 4.f / 3.f, 1.6f, 5.f / 3.f, 16.f / 9.f, 2.f, 19.5f / 9.f, 21.f / 9.f, 32.f / 9.f })
            {
                UI::Design::SetPictureAspect(shape);
                const UI::Rect box = Screens::MapStyledBox();
                UI::Layer layer;
                CHECK(layer.Setup(fb, box, 0, nullptr, 0));
                CHECK(layer.Begin().Recording());
                layer.Hide();
                CHECK(box.w < 360 && std::abs(box.x + box.Right() - 400) <= 8);
                for (const Op &o : Draw(v, honey != 0))
                    CHECK(o.b.x0 >= box.x * 4.5f + 60.f && o.b.x1 <= box.Right() * 4.5f + 60.f && o.b.x0 >= UI::Design::PictureLeft() - 1.f && o.b.x1 <= UI::Design::PictureRight() + 1.f);
                CHECK(s_raw == normal);
            }
        }
    UI::Design::SetPictureAspect(16.f / 9.f);
    // The app draws the bottom screen at (384, 40), 1152 x 864. The part that takes taps is the opening, to a pixel.
    const TouchArea t = Screens::MapTouch;
    CHECK(std::fabs(384.f + t.x * 3.6f - Opening.x0) <= 3.6f && std::fabs(384.f + (t.x + t.w) * 3.6f - Opening.x1) <= 3.6f);
    CHECK(std::fabs(40.f + t.y * 3.6f - Opening.y0) <= 3.6f && std::fabs(40.f + (t.y + t.h) * 3.6f - Opening.y1) <= 3.6f);
}

// The flying map's frame: round the app's rectangle at every width, 44 px from the picture's right edge; nothing on it.
static void Flying(void)
{
    static std::vector<u8> pixels(400 * 240 * 3, 0);
    const UI::Surface fb{ pixels.data(), 3, 400 * 3, UI::PixelFormat::BGR8, 400, 240 };
    for (int honey = 0; honey < 2; honey++)
        for (float shape : { 4.f / 3.f, 1.6f, 5.f / 3.f, 16.f / 9.f, 2.f, 19.5f / 9.f, 21.f / 9.f, 32.f / 9.f })
        {
            UI::Design::SetPictureAspect(shape);
            const UI::Rect box = Screens::FlyingMapStyledBox();
            UI::Layer layer;
            CHECK(layer.Setup(fb, box, 0, nullptr, 0));
            layer.Hide();
            const float x = UI::Design::PictureRight() - 44.f - 1008.f;
            const std::vector<Op> ops = Ops([&](UI::Canvas &canvas) { Screens::DrawFlyingMapStyled(canvas, honey != 0); });
            int frames = 0, flowers = 0;
            for (const Op &o : ops)
            {
                if (o.kind != Op::Slice) { CHECK(o.kind != Op::Text && o.kind != Op::Fill); continue; }
                s_slicesUsed.insert(o.s);
                CHECK((o.s.compare(0, 3, "hc_") == 0) == (honey != 0));
                CHECK(o.b.x1 <= UI::Design::PictureRight() + 1.f && o.b.x0 >= box.x * 4.5f + 60.f);
                if (o.s.find("m_fly_") != std::string::npos) { frames++; CHECK(Near(Shape(o), x, 44.f, 1008.f, 756.f)); }
                if (o.s.find("f_title") != std::string::npos) flowers++;
            }
            CHECK(frames == 1 && flowers == 1 && PageByte() == 3);
        }
    UI::Design::SetPictureAspect(16.f / 9.f);
}

static void Files(const std::string &art)
{
    int missing = 0;
    for (int yaw = 0; yaw < 360; yaw += 15)
        for (const Op &o : Draw([&] { MapView v = ViewOf(Scenes[0], AllWords[0]); v.yaw = yaw; return v; }(), false))
            if (o.kind == Op::Slice) { s_slicesUsed.insert(o.s); CHECK(UI::Slices::Find(o.s.c_str()) != nullptr); }
    for (const std::string &s : s_slicesUsed)
    {
        bool found = false;
        for (const char *dir : { "battle-d", "battle-e", "common-d", "menu-d", "menu-e" })
            found = found || std::ifstream(art + "/" + dir + "/" + s + ".png").good();
        if (!found) { missing++; std::printf("  no PNG: %s\n", s.c_str()); }
    }
    CHECK(missing == 0 && s_slicesUsed.size() >= 37);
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
    for (const Words &w : AllWords) CHECK(LoadTable(dir, w.lang));
    MakeIcons();
    const std::vector<u8> file = MakeFont();
    std::string error;
    CHECK(s_font.Load([&file](u32 at, void *dst, u32 n) {
        if ((size_t)at + n > file.size()) return false;
        std::memcpy(dst, &file[at], n);
        return true;
    }, (u32)file.size(), error));
    UI::Design::SetGameFontSource(FontSource);
    UI::Record::BlockForTest().hostFlags = UI::Record::HostDraws | UI::Record::HostSlices;
    UI::Design::SetPictureAspect(aspect);
    int screens = 0;
    if (dump) std::fprintf(dump, "[");
    for (int font = 0; font < 2; font++)
    {
        UI::Design::SetGameFont(font == 1);
        for (const Words &w : AllWords)
        {
            UseLanguage(w.lang);
            // Translated in every language but English.
            CHECK((std::string(Lang::Get("map.indoors", "Indoors")) == "Indoors") == (w.lang == std::string("en")));
            for (const Scene &s : Scenes)
                for (int honey = 0; honey < 2; honey++)
                {
                    const std::string name = std::string(LookName(honey)) + "/" + (font ? "game font" : "nunito") + "/" + w.lang + "/" + s.name;
                    const MapView v = ViewOf(s, w);
                    if (dump) { Dump(dump, name, Draw(v, honey != 0)); continue; }
                    Layout(name, s, v, Draw(v, honey != 0), honey != 0);
                    screens++;
                }
        }
        if (dump) continue;
        Needles();
        Shapes();
        Flying();
    }
    UI::Design::SetGameFont(false);
    if (dump) { std::fprintf(dump, "]\n"); std::fclose(dump); return 0; }
    Files(art);
    std::printf("  layout: %d screens, %d problems; smallest text S %.0f: %s\n", screens, s_problems, s_smallest, s_smallestText.c_str());
    CHECK(s_problems == 0);
    UI::Design::SetGameFontSource(nullptr);
    std::printf("map_styled_test: %d checks, %d failed\n", checks, failures);
    return failures ? 1 : 0;
}
