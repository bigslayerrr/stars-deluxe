// Battle Video in Alola Edge and Hau'oli Honeycomb (Screens/VideoStyled.cpp), recorded as the host gets
// it. Both looks x both fonts x 6 languages:
//   - every state, the game's explanation from one to eight lines: every text in its place, none on another or off its plate
//   - every slice it names is in UI/SliceTable.inc and in plugin/art/ui
//   - the motion: at rest when it says so, Reduced only fades, Off has everything there at once
//   - taps on all of the gold bar and nowhere else, eight picture widths, through a real UI::Layer
//   - VideoScreen itself: "Opening" stays until the game shows something else, what is redrawn and when, the Current look
//
//   video_styled_test [lang dir] [art dir] [--dump file [--aspect a]]    (--dump: as JSON, for tools/)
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
#include "Screens/VideoStyled.hpp"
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

// --- Scenes ---
#include "picture_widths.hpp"

using Screens::VideoView; using Screens::VideoClock;
typedef std::vector<std::string> Lines;
struct Scene { std::string name; VideoState state; std::string title; Lines lines; bool opening; };
static const char *LookName(bool honey) { return honey ? "honeycomb" : "edge"; }

static std::vector<Scene> Scenes(void)
{
    // Our own words, as long as the game's lines can be.
    const Lines four = { "Watch your saved battles again, as often as you like.", "Battles against friends, rivals and the Battle Tree", "can all be kept here.", "Pick one to see it from the start." },
                six = { "Sieh dir deine gespeicherten K\xC3\xA4mpfe an, so oft du es m\xC3\xB6""chtest.", "K\xC3\xA4mpfe gegen Freunde, Rivalen und Gegner aus aller Welt,", "aus dem Kampfbaum und aus dem Festival-Plaza",
                        "werden hier f\xC3\xBCr dich aufbewahrt und bleiben erhalten.", "W\xC3\xA4hle einen davon aus, um ihn von Anfang an zu sehen,", "und halte ihn an, wann immer du es m\xC3\xB6""chtest." },
                eight = { "One", "", "three", "four", "five", "six", "seven", std::string(70, 'W') };
    const std::string title = "Vs. Recorder", wide(40, 'W');
    return { { "intro", VideoState::Intro, title, four, false }, { "opening", VideoState::Intro, title, four, true }, { "empty", VideoState::Empty, title, four, false },
             { "intro-long", VideoState::Intro, "Kampfrekorder", six, false }, { "opening-long", VideoState::Intro, wide, six, true }, { "empty-long", VideoState::Empty, "Kampfrekorder", six, false },
             { "intro-one-line", VideoState::Intro, "", { "One line." }, false }, { "intro-eight", VideoState::Intro, title, eight, false }, { "empty-eight", VideoState::Empty, title, eight, false },
             { "small-intro", VideoState::Intro, "", {}, false }, { "small-opening", VideoState::Intro, "", {}, true }, { "small-empty", VideoState::Empty, "", {}, false }, { "small-other", VideoState::Other, title, four, false } };
}
static VideoView ViewOf(const Scene &s)
{
    VideoView v;
    v.state = s.state; v.title = &s.title; v.lines = &s.lines; v.opening = s.opening;
    return v;
}
static std::vector<Op> DrawV(const VideoView &v, bool honey, const VideoClock &c = VideoClock())
{
    const std::vector<Op> ops = Ops([&](UI::Canvas &cv) { Screens::DrawVideo(cv, v, honey, c); });
    for (const Op &o : ops) if (o.kind == Op::Slice) { s_slicesUsed.insert(o.s); CHECK(UI::Slices::Find(o.s.c_str()) != nullptr); }
    return ops;
}
static std::vector<Op> Draw(const Scene &s, bool honey, const VideoClock &c = VideoClock()) { return DrawV(ViewOf(s), honey, c); }

// The slice named so without its shadow and outline, its parts put together (Pen::H3).
static Box Plate(const std::vector<Op> &ops, const std::string &name)
{
    Box b = { 1e9f, 1e9f, -1e9f, -1e9f };
    const float k = UI::Design::Fit();
    const UI::Slices::Info *s = UI::Slices::Find(name.c_str());
    if (s != nullptr)
        for (const Op &o : ops)
            if (o.kind == Op::Slice && o.s == name)
            {
                b.x0 = std::min(b.x0, o.b.x0 - s->ox * k); b.x1 = std::max(b.x1, o.b.x1 - (s->pngW - s->shapeW + s->ox) * k);
                b.y0 = o.b.y0 - s->oy * k; b.y1 = b.y0 + s->shapeH * k;
            }
    return b;
}
static bool Has(const Box &b) { return b.x1 > b.x0; }
static bool Same(const Box &a, const Box &b, float by = 1.2f) { return std::fabs(a.x0 - b.x0) < by && std::fabs(a.y0 - b.y0) < by && std::fabs(a.x1 - b.x1) < by && std::fabs(a.y1 - b.y1) < by; }
static Box At(float x, float y, float w, float h)
{
    const float k = UI::Design::Fit(), l = 960.f + (x - 960.f) * k, t = 540.f + (y - 540.f) * k;
    return Box{ l, t, l + w * k, t + h * k };
}
static bool Shows(const std::vector<Op> &ops, const std::string &text) { for (const Op &o : ops) if (o.kind == Op::Text && o.s == text) return true; return false; }

static void LayoutOf(const std::string &where, const Scene &s, const std::vector<Op> &ops, bool honey)
{
    const auto bad = [&](const std::string &what) { if (s_problems++ < 40) std::printf("  %s: %s\n", where.c_str(), what.c_str()); };
    const std::string own = honey ? "hc_" : "";
    const bool page = Screens::VideoIsPage(ViewOf(s)), intro = s.state == VideoState::Intro;
    const auto T = [](const char *key, const char *english) { return std::string(Lang::Get(key, english)); };
    const std::string open = T("video.open", "Open the Vs. Recorder"), opening = T("video.opening", "Opening..."), empty = T("video.empty", "There is no Battle Video."),
                      window = T("video.window", "Use the small window (L+R) for this page.");
    // One recorder, one bar, gold only when A works.
    int recorders = 0;
    for (const char *mode : { "on", "busy", "off" })
        if (Has(Plate(ops, own + "v_rec_" + mode)))
        {
            recorders++;
            CHECK(Same(Plate(ops, own + "v_rec_" + mode), At(78.f, 236.f, 600.f, 560.f)));
            CHECK(std::string(mode) == (!intro ? "off" : s.opening ? "busy" : "on"));
        }
    CHECK(recorders == (page ? 1 : 0));
    const std::string bar = own + (page ? "v_bar_104" : "v_bar_84");
    const Box gold = Plate(ops, bar + "_sel"), plain = Plate(ops, bar);
    CHECK(Has(gold) == (intro && !s.opening) && Has(plain) == (intro && s.opening));
    const Box plate = Has(gold) ? gold : plain, slim = Plate(ops, own + "v_slim"), panel = Plate(ops, own + "d_panel_top");
    if (page && intro && !Same(plate, honey ? At(808.f, 806.f, 1016.f, 104.f) : At(816.f, 806.f, 1044.f, 104.f))) bad("the bar isn't at its place");
    CHECK(Has(slim) == (!page && s.state != VideoState::Empty) && Has(panel) == page);
    if (Has(slim)) CHECK(Same(slim, At(300.f, 892.f, 1320.f, 132.f)));
    if (Has(slim) && Has(plate) && !In(plate, slim)) bad("the bar leaves the slim one");
    if (page) CHECK(Same(panel, honey ? At(760.f, 54.f, 1112.f, 972.f) : Box{ At(760.f, 54.f, 0.f, 0.f).x0, At(0.f, 54.f, 0.f, 0.f).y0, UI::Design::PictureRight(), At(0.f, 54.f, 0.f, 972.f).y1 }, 2.f));
    if (honey && page) CHECK(Has(Plate(ops, "hc_t_video_36")));
    // Back: takes taps where it is, but not while the recorder opens.
    CHECK(s_hits.size() == (s.opening ? 0u : 1u) && (s_hits.empty() || s_hits[0].button == UI::Theme::Button::B));
    // The texts.
    const Box inner = honey ? At(808.f, 0.f, 1016.f, 1080.f) : At(816.f, 0.f, 1044.f, 1080.f);
    std::vector<const Op *> texts;
    int words = 0;
    float lineSize = 0.f;
    for (const Op &t : ops)
    {
        if (t.kind != Op::Text) continue;
        texts.push_back(&t);
        if (t.size < s_smallest && s.name.find("eight") == std::string::npos) { s_smallest = t.size; s_smallestText = t.s + " (" + where + ")"; }
        if (t.s == open || t.s == opening)
        {
            words++;
            if (!In(t.b, Box{ plate.x0 + 100.f, plate.y0 + 10.f, plate.x1 - 45.f, plate.y1 - 10.f })) bad("\"" + t.s + "\" isn't on its bar");
        }
        else if (t.s == empty) { words++; if (!In(t.b, inner) || t.b.y1 > At(0.f, 940.f, 0.f, 0.f).y0) bad("\"" + t.s + "\" leaves the panel"); }
        else if (t.s == window) { words++; if (!In(t.b, Box{ slim.x0 + 170.f * UI::Design::Fit(), slim.y0 + 10.f, slim.x1 - 45.f * UI::Design::Fit(), slim.y1 - 10.f })) bad("\"" + t.s + "\" isn't on its bar"); }
        else if (page && std::find(s.lines.begin(), s.lines.end(), t.s) != s.lines.end())
        {
            CHECK(lineSize == 0.f || lineSize == t.size);
            lineSize = t.size;
            if (!In(t.b, Box{ inner.x0 + 30.f * UI::Design::Fit(), At(0.f, 236.f, 0.f, 0.f).y0, inner.x1 - 30.f * UI::Design::Fit(), At(0.f, 640.f, 0.f, 0.f).y0 })) bad("\"" + t.s + "\" leaves its box");
        }
        else if (page && t.s == s.title && !In(t.b, Box{ inner.x0, At(0.f, 104.f, 0.f, 0.f).y0, inner.x1, At(0.f, 186.f, 0.f, 0.f).y0 })) bad("the title leaves its place");
        else if (!In(t.b, Box{ UI::Design::PictureLeft() + 40.f, 40.f, UI::Design::PictureRight() - 40.f, 1040.f })) bad("\"" + t.s + "\" near the picture's edge");
    }
    CHECK(words == (!page && s.state == VideoState::Empty ? 0 : 1));
    if (page) for (const std::string &l : s.lines) CHECK(l.empty() || Shows(ops, l));
    for (size_t i = 0; i < texts.size(); i++)
        for (size_t j = i + 1; j < texts.size(); j++) if (Meet(texts[i]->b, texts[j]->b, 1.5f)) bad("\"" + texts[i]->s + "\" on \"" + texts[j]->s + "\"");
    // No flower on a text. (Two of them are only drawn lines and shade.)
    for (const Op &o : ops)
    {
        if (o.kind != Op::Slice || o.s.find("f_") == std::string::npos || o.s.find("f_line") != std::string::npos || o.s.find("f_back") != std::string::npos) continue;
        for (const Op *t : texts) if (Meet(o.b, t->b, 6.f)) bad(o.s + " on \"" + t->s + "\"");
    }
}

// --- Taps and picture widths ---
static u32 Through(const UI::Rect &box, const std::function<void(UI::Canvas &)> &draw)
{
    using namespace OneScreen::UI;
    static std::vector<u8> pixels(400 * 240 * 3);
    const Surface frame{ pixels.data(), 3, 400 * 3, PixelFormat::BGR8, 400, 240 };
    static Layer layer;
    if (!layer.Setup(frame, box, 0, nullptr, 0)) return 0;
    const int slot = Record::Begin(&layer, box, 0);
    Canvas c = layer.Begin();
    draw(c);
    layer.Present(frame);
    const u32 used = slot >= 0 ? (u32)Record::BlockForTest().slot[slot].used : 0;
    layer.Hide();
    return used;
}
static void Shapes(void)
{
    for (float shape : { 4.f / 3.f, 1.6f, 5.f / 3.f, 16.f / 9.f, 2.f, 19.5f / 9.f, 21.f / 9.f, 32.f / 9.f })
        for (int honey = 0; honey < 2; honey++)
            for (const Scene &s : Scenes())
            {
                UI::Design::SetPictureAspect(shape);
                const std::vector<Op> ops = Draw(s, honey != 0);
                LayoutOf(std::string(LookName(honey)) + "/" + s.name + "/" + std::to_string(shape), s, ops, honey != 0);
                const VideoView v = ViewOf(s);
                const UI::Rect box = Screens::VideoBox(v);
                const auto draw = [&](UI::Canvas &c) { Screens::DrawVideo(c, v, honey != 0, VideoClock()); };
                CHECK(Through(box, draw) > 60 && Through(box, draw) == Through(UI::Rect{ 0, 0, 400, 240 }, draw));
                // The slim bar's box holds all of it.
                if (!Screens::VideoIsPage(v))
                    for (const Op &o : ops) CHECK((o.b.x0 - 60.f) / 4.5f >= box.x && (o.b.x1 - 60.f) / 4.5f <= box.Right() && o.b.y0 / 4.5f >= box.y && o.b.y1 / 4.5f <= box.Bottom());
                const std::string bar = std::string(honey ? "hc_" : "") + (Screens::VideoIsPage(v) ? "v_bar_104" : "v_bar_84");
                Box b = Plate(ops, bar + "_sel");
                if (!Has(b)) b = Plate(ops, bar);
                const auto tap = [&](float x, float y) { return Screens::VideoOnBar((x - 60.f) / 4.5f, y / 4.5f, v, honey != 0); };
                if (Has(b))
                {
                    for (float x : { b.x0, (b.x0 + b.x1) / 2.f, b.x1 }) for (float y : { b.y0, b.y1 }) CHECK(tap(x, y));
                    CHECK(!tap(b.x0 - 24.f, b.y0 + 20.f) && !tap(b.x1 + 24.f, b.y0 + 20.f) && !tap(b.x0 + 200.f, b.y0 - 24.f) && !tap(b.x0 + 200.f, b.y1 + 24.f));
                    // Never where the hint is.
                    for (const UI::Theme::PromptHit &h : s_hits) CHECK(!Screens::VideoOnBar(h.r.x + h.r.w / 2.f, h.r.y + h.r.h / 2.f, v, honey != 0));
                }
                else CHECK(!tap(960.f, 958.f) && !tap(1300.f, 850.f));
            }
    UI::Design::SetPictureAspect(16.f / 9.f);
}

// --- Motion ---
static void Motion(void)
{
    u32 most = 0;
    for (const Scene &s : Scenes())
        for (int honey = 0; honey < 2; honey++)
            for (int part = 0; part < 3; part++)
            {
                VideoView v = ViewOf(s);
                if (part == 1 && !v.opening) continue;
                if (part == 2 && (s.state != VideoState::Empty || !Screens::VideoIsPage(v))) continue;
                for (int was = 0; was < (part == 2 ? 2 : 1); was++)
                {
                    v.wasOpening = was != 0;
                    VideoClock quiet;
                    quiet.reduced = true;
                    const std::vector<Op> calm = DrawV(v, honey != 0, quiet);     // (its dots don't hop)
                    const std::vector<u8> calmRaw = s_raw;
                    const std::vector<Op> rest = DrawV(v, honey != 0);
                    const std::vector<u8> raw = s_raw;
                    CHECK(Screens::VideoMoving(v, VideoClock()) == v.opening);
                    bool changed = false;
                    for (float t = 0.f; t < 1.f; t += 1.f / 60.f)
                    {
                        VideoClock c;
                        (part == 0 ? c.shown : part == 1 ? c.opened : c.changed) = t;
                        DrawV(v, honey != 0, c);
                        most = std::max(most, s_lastUsed);
                        changed = changed || s_raw != raw;
                        if (!Screens::VideoMoving(v, c)) CHECK(s_raw == raw);
                        // Nothing shows a hole while one takes the other's place: the recorder below is whole.
                        c.reduced = true;
                        const std::vector<Op> a = DrawV(v, honey != 0, c);
                        if (part != 0) { bool whole = false; for (const Op &o : a) whole = whole || (o.s.find("v_rec_") != std::string::npos && o.alpha == 255); CHECK(whole || !Screens::VideoIsPage(v)); }
                        // Reduced: nothing moves. What is on its way out (the bar, its words) stands where it stood.
                        for (const Op &o : a)
                        {
                            bool same = false;
                            for (const Op &q : calm) same = same || (q.kind == o.kind && q.s == o.s && Same(q.b, o.b, 0.1f));
                            if (part == 0) CHECK(same);
                        }
                        if (!Screens::VideoMoving(v, c)) CHECK(s_raw == calmRaw);
                        // Off: all there from the first frame.
                        c.reduced = c.still = true;
                        CHECK(!Screens::VideoMoving(v, c));
                        // (Its first bytes name the page or not.)
                        const std::vector<Op> off = DrawV(v, honey != 0, c);
                        CHECK(off.size() == rest.size());
                        for (size_t i = 0; i < off.size() && i < rest.size(); i++) CHECK(off[i].s == rest[i].s && off[i].alpha == rest[i].alpha && (v.opening || Same(off[i].b, rest[i].b, 0.1f)));
                    }
                    CHECK(changed);
                }
            }
    // The dots: they hop in Full; in Reduced only their colour goes round.
    const Scene s = Scenes()[1];
    const auto dots = [](const std::vector<Op> &ops) { std::vector<Op> out; for (const Op &o : ops) if (o.kind == Op::Fill && std::fabs(o.b.x1 - o.b.x0 - 12.f) < 0.7f) out.push_back(o); return out; };
    VideoClock a, b;
    b.wait = 0.4f;
    std::vector<Op> x = dots(DrawV(ViewOf(s), false, a)), y = dots(DrawV(ViewOf(s), false, b));
    CHECK(x.size() == 3 && y.size() == 3 && x[0].b.y0 != y[0].b.y0 && x[0].colour != y[0].colour);
    a.reduced = b.reduced = true;
    x = dots(DrawV(ViewOf(s), false, a)); y = dots(DrawV(ViewOf(s), false, b));
    CHECK(x.size() == 3 && y.size() == 3 && x[0].b.y0 == y[0].b.y0 && x[0].colour != y[0].colour);
    std::printf("  largest list: %u of %u bytes\n", (unsigned)most, (unsigned)(UI::Record::SlotBytes - UI::Record::SlotHeader));
}

// --- VideoScreen itself ---
static std::vector<Sample> Picture(VideoState state)
{
    const Sample water = { 40, 120, 200 }, dark = { 41, 43, 34 }, light = { 215, 255, 255 };
    std::vector<Sample> s(VideoSamplePoints().size(), state == VideoState::Other ? light : water);
    if (state == VideoState::Intro) { s[0] = s[1] = dark; s[2] = s[3] = light; }
    CHECK(DecodeVideo(s.data()) == state);
    return s;
}
static std::vector<Op> OfScreen(const VideoScreen &screen) { return Ops([&](UI::Canvas &cv) { screen.Draw(cv); }); }
static void SetLook(UiStyle style, int motion)
{
    Settings st = GetSettings();
    st.uiStyle = style; st.menuMotion = (u8)motion; st.reducedMotion = motion != 0;
    SetSettings(st);
}
static void Flow(void)
{
    const Lines words = Scenes()[0].lines;
    const auto count = [](const std::vector<Op> &ops, const std::string &name) { int n = 0; for (const Op &o : ops) n += o.kind == Op::Slice && o.s == name; return n; };
    for (int motion = 0; motion < 3; motion++)
    {
        SetLook(UiStyle::AlolaEdge, motion);
        std::vector<std::string> log;
        VideoScreen screen;
        u32 now = 0xFFFFFE00u;      // the clock wraps on the way
        const auto frames = [&](int n, VideoState s) { const std::vector<Sample> p = Picture(s); for (int i = 0; i < n; i++) { now += 16; screen.SetClock(now); screen.Sampled(p.data(), log); } };
        const auto moving = [&] { const u32 a = screen.DrawKey(); screen.SetClock(now + 7); const u32 b = screen.DrawKey(); screen.SetClock(now); return a != b; };
        screen.SetClock(now);
        screen.Begin(log);
        screen.SetInfo("Vs. Recorder", words);
        CHECK(!screen.Ready());
        frames(3, VideoState::Intro);
        CHECK(screen.Ready() && moving() == (motion < 2) && screen.Area().w == 400 && screen.Area().h == 240);
        frames(60, VideoState::Intro);
        CHECK(!moving() && count(OfScreen(screen), "v_rec_on") == 1);
        const u32 rest = screen.DrawKey();
        screen.SetInfo("Vs. Recorder", words);      // read again: nothing plays
        frames(30, VideoState::Intro);
        CHECK(screen.DrawKey() == rest);
        // A tap on the bar is A; one on the panel isn't.
        CHECK(screen.TakesTaps() && screen.Tap((UI::s32)((1300.f - 60.f) / 4.5f), 190, log) == ScreenKey::A && screen.Tap((UI::s32)((1300.f - 60.f) / 4.5f), 100, log) == 0);
        CHECK(screen.Key(ScreenKey::A, log) != nullptr);
        CHECK(moving() == (motion < 2));
        frames(20, VideoState::Intro);
        CHECK(Shows(OfScreen(screen), "Opening...") && count(OfScreen(screen), "v_rec_busy") == 1);
        CHECK(moving() == (motion == 0));
        // The press is done, the game still slides: no gold bar in between.
        screen.ActionDone(log);
        frames(10, VideoState::Intro);
        // Neither A nor a tap goes to the game meanwhile, and A stays ours.
        const auto deaf = [&] { return !screen.TakesTaps() && screen.Key(ScreenKey::A, log) == nullptr && (screen.CaptureKeys() & ScreenKey::A) != 0; };
        CHECK(deaf());
        // The game writes the next page's title while it opens: our headline stays until the page goes.
        screen.SetInfo("Link Battle", Lines{ "Something else" });
        frames(2, VideoState::Intro);
        CHECK(Shows(OfScreen(screen), "Vs. Recorder") && !Shows(OfScreen(screen), "Link Battle") && !Shows(OfScreen(screen), "Something else"));
        frames(40, VideoState::Other);
        CHECK(deaf());
        CHECK(Shows(OfScreen(screen), "Opening...") && !Shows(OfScreen(screen), "Open the Vs. Recorder"));
        const u32 before = screen.DrawKey();
        frames(3, VideoState::Empty);
        CHECK(screen.State() == VideoState::Empty && screen.DrawKey() != before && moving() == (motion < 2));
        CHECK(count(OfScreen(screen), "v_rec_busy") == (motion < 2 ? 1 : 0));
        frames(20, VideoState::Empty);
        CHECK(!moving() && Shows(OfScreen(screen), "There is no Battle Video.") && count(OfScreen(screen), "v_rec_off") == 1 && count(OfScreen(screen), "v_rec_busy") == 0);
        CHECK(!screen.TakesTaps());
        // A page we don't know: the slim bar comes in, the keys are the game's.
        frames(150, VideoState::Other);
        CHECK(screen.State() == VideoState::Other && screen.CaptureKeys() == 0 && screen.Area().h < 60 && moving() == (motion < 2));
        frames(60, VideoState::Other);
        CHECK(!moving() && Shows(OfScreen(screen), "Use the small window (L+R) for this page."));

        // A press the game didn't take: the option again, half a second later.
        screen.Begin(log);
        frames(3, VideoState::Intro);
        const UI::Rect slim = screen.Area();
        CHECK(slim.h < 60 && count(OfScreen(screen), "v_slim") == (motion < 2 ? 0 : 1));
        frames(60, VideoState::Intro);
        screen.Key(ScreenKey::A, log);
        frames(40, VideoState::Intro);
        screen.ActionDone(log);
        frames(5, VideoState::Intro);
        CHECK(Shows(OfScreen(screen), "Opening..."));
        frames(30, VideoState::Intro);
        CHECK(!Shows(OfScreen(screen), "Opening...") && Shows(OfScreen(screen), "Open the Vs. Recorder") && !moving());
        CHECK(screen.TakesTaps() && screen.Key(ScreenKey::A, log) != nullptr);      // and it can be pressed again
        screen.ActionDone(log);
        frames(40, VideoState::Intro);
        // The game's text comes late: the page takes the slim bar's place.
        screen.SetInfo("Vs. Recorder", words);
        CHECK(screen.Area().h == 240 && moving() == (motion < 2));
        // Another look: drawn again.
        const u32 edge = screen.DrawKey();
        SetLook(UiStyle::Honeycomb, motion);
        CHECK(screen.DrawKey() != edge);
        frames(60, VideoState::Intro);
        CHECK(count(OfScreen(screen), "hc_v_rec_on") == 1);
    }
    // The Current look, and a host without slices: today's boxes, taps and keys; the clock does nothing.
    for (int old = 0; old < 2; old++)
    {
        SetLook(old ? UiStyle::AlolaEdge : UiStyle::Current, 0);
        UI::Record::BlockForTest().hostFlags = UI::Record::HostDraws | (old ? 0u : (u32)UI::Record::HostSlices);
        std::vector<std::string> log;
        VideoScreen screen;
        screen.Begin(log);
        const std::vector<Sample> p = Picture(VideoState::Intro);
        for (int i = 0; i < 3; i++) screen.Sampled(p.data(), log);
        const auto is = [&](UI::Rect r) { const UI::Rect a = screen.Area(); return a.x == r.x && a.y == r.y && a.w == r.w && a.h == r.h; };
        CHECK(is(UI::Rect{ 50, 204, 300, 32 }) && screen.DrawKey() == (u32)VideoState::Intro * 2);
        screen.SetClock(12345);
        CHECK(screen.DrawKey() == (u32)VideoState::Intro * 2);
        CHECK(screen.Tap(200, 210, log) == ScreenKey::A && screen.Tap(60, 210, log) == 0 && screen.Tap(200, 100, log) == 0);
        screen.SetInfo("Vs. Recorder", words);
        CHECK(is(UI::Rect{ 2, 4, 396, 232 }));
        for (const Op &o : OfScreen(screen)) CHECK(o.kind != Op::Slice);
        screen.Key(ScreenKey::A, log);
        CHECK(Shows(OfScreen(screen), "Opening..."));
        screen.ActionDone(log);
        CHECK(!Shows(OfScreen(screen), "Opening..."));
        UI::Record::BlockForTest().hostFlags = UI::Record::HostDraws | UI::Record::HostSlices;
    }
    SetLook(UiStyle::AlolaEdge, 0);
}

static void Files(const std::string &art)
{
    int missing = 0;
    for (const std::string &s : s_slicesUsed)
    {
        bool found = false;
        for (const char *dir : { "battle-d", "battle-e", "common-d", "menu-d", "menu-e" }) found = found || std::ifstream(art + "/" + dir + "/" + s + ".png").good();
        if (!found) { missing++; std::printf("  no PNG: %s\n", s.c_str()); }
    }
    int own = 0;
    for (const std::string &s : s_slicesUsed) own += s.compare(0, 2, "v_") == 0 || s.compare(0, 5, "hc_v_") == 0;
    CHECK(missing == 0 && own == 16);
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
                    const std::vector<Op> ops = Draw(s, honey != 0);
                    screens++;
                    if (dump) Dump(dump, name, ops);
                    else LayoutOf(name, s, ops, honey != 0);
                }
        }
        UseLanguage("de");
        if (dump) continue;
        Motion();
        for (const Scene &s : Scenes()) for (int honey = 0; honey < 2; honey++) if (Screens::VideoIsPage(ViewOf(s))) Widths(std::string(LookName(honey)) + "/" + s.name, [&] { Draw(s, honey != 0); });
    }
    UI::Design::SetGameFont(false);
    UseLanguage("en");
    if (dump)
    {
        for (int honey = 0; honey < 2; honey++)
            for (int i = 0; i < 6; i++)
            {
                VideoClock c;
                VideoView v;
                const std::vector<Scene> all = Scenes();
                v = ViewOf(all[i < 2 ? 0 : i < 4 ? 1 : 2]);
                if (i < 2) c.shown = i ? 0.3f : 0.16f;
                else if (i < 4) { c.opened = c.wait = i == 2 ? 0.05f : 0.6f; }
                else { c.changed = i == 4 ? 0.04f : 0.12f; v.wasOpening = true; }
                Dump(dump, std::string(LookName(honey)) + "/motion/" + std::to_string(i), DrawV(v, honey != 0, c));
            }
        std::fprintf(dump, "]\n"); std::fclose(dump);
        return 0;
    }
    Shapes();
    Flow();
    // The title is the X menu's own word, on one line.
    const char *const titles[6] = { "Battle Video", "Kampfvideo", ("V\xC3\xAD" "deos de Combate"), "Video Lotta", "Battle Video", "Vid\xC3\xA9o de Combat" };
    for (int i = 0; i < 6; i++) { UseLanguage(Codes[i]); CHECK(Shows(Draw(Scenes()[0], true), titles[i])); }
    CHECK(Shows(Draw(Scenes()[2], true), Lang::Get("video.empty", "There is no Battle Video.")));     // the language that is on (French)
    Files(art);
    std::printf("  layout: %d screens, %d problems; %d widths; smallest text S %.0f: %s\n", screens, s_problems, s_widths, s_smallest, s_smallestText.c_str());
    CHECK(s_problems == 0);
    // On a canvas that can't draw slices (the Current look's hosts) it does nothing.
    UI::Record::BlockForTest().hostFlags = UI::Record::HostDraws;
    CHECK(Draw(Scenes()[0], false).empty());
    UI::Design::SetGameFontSource(nullptr);
    UI::PublishGameAssets(nullptr);
    std::printf("video_styled_test: %d checks, %d failed\n", checks, failures);
    return failures ? 1 : 0;
}
