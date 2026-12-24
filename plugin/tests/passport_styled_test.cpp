// The Trainer Passport in Alola Edge and Hau'oli Honeycomb (Screens/PassportStyled.cpp), recorded as
// the host gets it. Both looks x both fonts x 6 languages:
//   - every state: read, not earned, turning, nothing read yet, all 15 pages, the longest values
//   - card, stamp, plate, dots and arrows where the spec has them; every text inside its place, none on another
//   - a tap on each drawn arrow turns the page, at every picture width; nothing else does
//   - PassportScreen itself: when a stamp counts as read, the motion's times, when it redraws, the Current look as before
//   - the game's gender tag: only the player's ending stays
//
//   passport_styled_test [lang dir] [art dir] [--dump file [--aspect a]]    (--dump: as JSON, for tools/)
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
#include "PartyData.hpp"
#include "Screens/PassportStyled.hpp"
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
    Box clip = { -1e9f, -1e9f, 1e9f, 1e9f };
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
            // Only what its clip lets through: the backdrop round the photo's window is one gradient in four parts.
            o.b = { std::max(clip.x0, X(d + 4)), std::max(clip.y0, L(d + 6)), std::min(clip.x1, X(d + 4) + L(d + 8)), std::min(clip.y1, L(d + 6) + L(d + 10)) };
        }
        else if (d[0] == Record::OpClip) { clip = { X(d + 4), L(d + 6), X(d + 4) + L(d + 8), L(d + 6) + L(d + 10) }; continue; }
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
using Screens::PassportClock;
using Screens::PassportView;
struct Scene { std::string name; PassportData d; int page; bool read, earned, photo = false, canTake = false; };
static const char *LookName(bool honey) { return honey ? "honeycomb" : "edge"; }

// Our own words, as long as the game's: 25 letters for a name, 88 for a text.
static PassportData Data(bool full)
{
    PassportData d;
    d.found = d.idValid = d.moneyValid = d.timeValid = true;
    d.name = full ? "WWWWWMMMMMWW" : "Bobo";
    d.id = full ? 999999 : 120042;
    d.money = full ? 9999999 : 48150;
    d.hours = full ? 999 : 23; d.minutes = full ? 59 : 7;
    d.labelName = "Name:"; d.labelId = full ? "Identifikationsnr.:" : "ID No.:"; d.labelMoney = full ? "Taschengeld\xEF\xBC\x9A" : "Money"; d.labelTime = full ? "Temps de jeu total :" : "Play Time";
    for (int i = 0; i < PassportPages; i++)
    {
        const std::string n = std::to_string(i + 1);
        d.stampName[i] = full ? "Gro\xC3\x9F" "meisterin aller Inseln\nund der Wettbewerbe " + n : "A First Step\nBadge " + n;
        d.stampText[i] = full ? "Du hast auf allen Inseln wirklich jede einzelne Pr\xC3\xBC" "fung\nbestanden und dabei viel gelernt!" : "You took the first step\nof a long trip!\n";
    }
    return d;
}
static std::vector<Scene> Scenes(void)
{
    std::vector<Scene> out = { { "earned", Data(false), 1, true, true }, { "missing", Data(false), 5, true, false }, { "first", Data(false), 0, true, true },
                               { "last", Data(false), 14, true, true }, { "turning", Data(false), 7, false, true }, { "long", Data(true), 9, true, true },
                               { "nothing yet", PassportData(), -1, false, false } };
    // Its text file couldn't be read: English labels, a stamp without words.
    Scene bare = { "no words", Data(false), 11, true, true };
    bare.d.labelName = bare.d.labelId = bare.d.labelMoney = bare.d.labelTime = "";
    for (int i = 0; i < PassportPages; i++) bare.d.stampName[i] = bare.d.stampText[i] = "";
    out.push_back(bare);
    // The game's photo in the window, and A to take a new one: also with German's long words for it.
    Scene photo = { "photo", Data(false), 1, true, true, true, true }, old = { "photo, long", Data(true), 9, true, true, true, true }, wait = { "photo loading", Data(false), 3, true, false, false, true };
    photo.d.labelPhoto = "Portrait Photo"; old.d.labelPhoto = "Spielfigur/Foto knipsen";
    out.push_back(photo); out.push_back(old); out.push_back(wait);
    return out;
}
static std::vector<Op> Draw(const Scene &s, bool honey, const PassportClock &c = PassportClock())
{
    PassportView v;
    v.data = &s.d; v.page = s.page; v.read = s.read; v.earned = s.earned; v.photo = s.photo; v.canTake = s.canTake;
    return Ops([&](UI::Canvas &cv) { DrawPassportStyled(cv, v, honey, c); });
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
static bool Same(const Box &a, const Box &b, float by = 1.2f) { return std::fabs(a.x0 - b.x0) < by && std::fabs(a.y0 - b.y0) < by && std::fabs(a.x1 - b.x1) < by && std::fabs(a.y1 - b.y1) < by; }
static Box At(float x, float y, float w, float h) { return Box{ x, y, x + w, y + h }; }
static int Count(const std::vector<Op> &ops, const std::string &name) { int n = 0; for (const Op &o : ops) n += o.kind == Op::Slice && o.s == name; return n; }
// The one slice of that name stands at `at`.
static bool Stands(const std::vector<Op> &ops, const std::string &name, const Box &at, size_t pieces = 1)
{
    for (size_t i = 0; i < ops.size(); i++) if (ops[i].kind == Op::Slice && ops[i].s == name) return Count(ops, name) == (int)pieces && Same(Whole(ops, i, pieces), at);
    return false;
}

static const char *const Blanks[PassportPages] = { "ball", "flower", "flower", "flower", "flower", "sun", "book", "book", "book", "book", "book", "star", "star", "lens", "star" };

// Nothing of ours lies on the photo, and around it everything is covered: the backdrop's opening stays under the card.
static bool Inside(const Op &o, float x, float y)
{
    if (o.kind == Op::Path)
    {
        bool in = false;
        const size_t n = o.xy.size() / 2;
        for (size_t i = 0, j = n - 1; i < n; j = i++)
            if ((o.xy[2 * i + 1] > y) != (o.xy[2 * j + 1] > y) && x < (o.xy[2 * j] - o.xy[2 * i]) * (y - o.xy[2 * i + 1]) / (o.xy[2 * j + 1] - o.xy[2 * i + 1]) + o.xy[2 * i]) in = !in;
        return in;
    }
    return x > o.b.x0 && x < o.b.x1 && y > o.b.y0 && y < o.b.y1;
}
static void Window(const std::vector<Op> &ops, bool honey)
{
    const float cx = honey ? 408.f : 360.f, r = honey ? 118.f : 131.f;
    for (int i = 0; i < 48; i++)
        for (float part : { 0.f, 0.5f, 0.97f })
        {
            const float a = i * 3.14159265f / 24.f, x = cx + part * r * std::cos(a), y = 330.f + part * r * std::sin(a);
            for (const Op &o : ops)
            {
                if (o.kind == Op::Slice && o.s.find("pass_photo_card") != std::string::npos) continue;      // its own opening is looked at in Card()
                if (o.kind == Op::Slice && o.s.find("f_back") != std::string::npos) continue;               // the leaves with the cut
                if (o.kind == Op::Text) continue;
                if (Inside(o, x, y)) { CHECK(!"something lies on the photo"); return; }
            }
        }
}

static void LayoutOf(const std::string &where, const Scene &s, const std::vector<Op> &ops, bool honey)
{
    const auto bad = [&](const std::string &what) { if (s_problems++ < 40) std::printf("  %s: %s\n", where.c_str(), what.c_str()); };
    const std::string own = honey ? "hc_" : "";
    const float card = honey ? 48.f : 0.f;
    const bool earned = s.read && s.earned;
    for (const Op &o : ops) if (o.kind == Op::Slice) { s_slicesUsed.insert(o.s); CHECK(UI::Slices::Find(o.s.c_str()) != nullptr); }
    // The card.
    if (s.photo)
    {
        CHECK(honey ? Stands(ops, "hc_pass_photo_card_720x771", At(48.f, 154.f, 720.f, 771.f)) : Stands(ops, "pass_photo_card_720x800", At(0.f, 154.f, 720.f, 800.f)));
        for (const char *gone : { "p_card_720x800", "hc_p_card_720x771", "f_nest", "hc_f_nest", "p_disc_300", "hc_p_gem_egg_330", "pass_card_124x92" }) CHECK(Count(ops, gone) == 0);
        Window(ops, honey);
    }
    else
    {
    CHECK(honey ? Stands(ops, "hc_p_card_720x771", At(48.f, 154.f, 720.f, 771.f)) : Stands(ops, "p_card_720x800", At(0.f, 154.f, 720.f, 800.f)));
    CHECK(Stands(ops, own + "f_nest", At(card + 120.f, 160.f, 480.f, 420.f)));
    CHECK(honey ? Stands(ops, "hc_p_gem_egg_330", At(276.f, 222.f, 264.f, 232.f)) : Stands(ops, "p_disc_300", At(240.f, 216.f, 240.f, 240.f)));
    CHECK(Stands(ops, "pass_card_124x92", At(card + 298.f, 290.f, 124.f, 92.f)));
    }
    // The panel, the stamp, the plate.
    CHECK(Stands(ops, own + "c_info", At(790.f, 54.f, 1108.f, 972.f)) && Stands(ops, own + "f_corner", At(1794.f, 8.f, 130.f, 120.f)));
    char stamp[16];
    std::snprintf(stamp, sizeof(stamp), "stamp_%02d", (s.page + 1) % 100);
    const std::string up = earned ? stamp : std::string("stamp_blank_") + Blanks[std::max(0, s.page)];
    CHECK(Stands(ops, up, At(1194.f, 112.f, 300.f, 300.f)));
    int stamps = 0;
    for (const Op &o : ops) stamps += o.kind == Op::Slice && o.s.compare(0, 6, "stamp_") == 0;
    CHECK(stamps == 1);
    CHECK(Stands(ops, own + (earned ? "bl_row_gold" : "bl_row_grey"), At(880.f, 460.f, 928.f, 72.f), 3) && Count(ops, own + (earned ? "bl_row_grey" : "bl_row_gold")) == 0);
    const bool text = earned && !s.d.stampText[s.page].empty();
    const Box textCard = honey ? At(968.f, 566.f, 752.f, 252.f) : At(944.f, 566.f, 800.f, 252.f);
    CHECK(text ? Stands(ops, own + "bl_card", textCard) : Count(ops, own + "bl_card") == 0);
    // The arrows with their buttons.
    CHECK(Count(ops, "pass_left_52x56") == (s.page > 0 ? 1 : 0) && Count(ops, "pass_right_52x56") == (s.page >= 0 && s.page < 14 ? 1 : 0));
    if (s.page > 0) CHECK(Stands(ops, "pass_left_52x56", At(884.f, 236.f, 52.f, 56.f)));
    if (s.page >= 0 && s.page < 14) CHECK(Stands(ops, "pass_right_52x56", At(1752.f, 236.f, 52.f, 56.f)));
    // The dots: 15, 40 apart, the gold one is the page.
    int dots = 0, gold = -1;
    for (const Op &o : ops)
    {
        if (o.kind != Op::Fill || std::fabs((o.b.y0 + o.b.y1) / 2.f - 870.f) > 0.8f) continue;
        const float w = o.b.x1 - o.b.x0, at = ((o.b.x0 + o.b.x1) / 2.f - 1344.f) / 40.f + 7.f;
        CHECK(std::fabs(at - std::round(at)) < 0.03f);
        if (std::fabs(w - 18.f) < 0.8f) dots++;
        if (std::fabs(w - 26.f) < 0.8f) { CHECK(gold < 0 && (o.colour & 0xFFFFFF) == 0x3FD2FF); gold = (int)std::round(at); }
    }
    CHECK(gold == s.page && dots == (s.page < 0 ? 15 : 14));
    // The texts, each in a place of its own.
    struct Place { const char *what; Box b; int texts; };
    Place places[] = { { "title", At(48.f, 48.f, 520.f, 72.f), 0 }, { "name", At(card + 50.f, 470.f, 620.f, 110.f), 0 }, { "id", At(card + 66.f, 594.f, 588.f, 76.f), 0 },
                       { "money", At(card + 66.f, 686.f, 588.f, 76.f), 0 }, { "time", At(card + 66.f, 778.f, 588.f, 76.f), 0 }, { "plate", At(944.f, 462.f, 800.f, 68.f), 0 },
                       { "words", Box{ textCard.x0 + 40.f, textCard.y0 + 16.f, textCard.x1 - 40.f, textCard.y1 - 16.f }, 0 }, { "hints", At(838.f, 950.f, 760.f, 46.f), 0 },
                       { "number", At(1660.f, 950.f, 186.f, 46.f), 0 }, { "take", At(card + 66.f, 866.f, 588.f, 46.f), 0 } };
    std::vector<const Op *> texts;
    for (const Op &t : ops)
    {
        if (t.kind != Op::Text) continue;
        texts.push_back(&t);
        if (t.size < s_smallest) { s_smallest = t.size; s_smallestText = t.s + " (" + where + ")"; }
        bool in = false;
        for (Place &p : places) if (In(t.b, p.b)) { p.texts++; in = true; break; }
        if (!in) bad("\"" + t.s + "\" outside its place");
        CHECK(t.s.find('\n') == std::string::npos);
    }
    for (size_t i = 0; i < texts.size(); i++)
        for (size_t j = i + 1; j < texts.size(); j++) if (Meet(texts[i]->b, texts[j]->b, 1.5f)) bad("\"" + texts[i]->s + "\" on \"" + texts[j]->s + "\"");
    CHECK(places[0].texts == 1 && places[1].texts == 1 && places[2].texts == 2 && places[3].texts == (s.d.moneyValid ? 3 : 2) && places[4].texts == 2);
    CHECK(places[5].texts == (earned && s.d.stampName[s.page].empty() ? 0 : 1) && places[8].texts == 1 && places[7].texts == 2);
    CHECK(text ? places[6].texts >= 1 && places[6].texts <= 3 : places[6].texts == 0);
    // The hints take taps where they are: B, then L and R on one chip.
    CHECK(places[9].texts == (s.canTake ? 1 : 0));
    if (s.canTake)
    {
        // Before them A's, in the middle of the card.
        if (s.photo) { CHECK(!s_hits.empty() && s_hits[0].button == UI::Theme::Button::A); if (!s_hits.empty()) s_hits.erase(s_hits.begin()); }
        CHECK(s_hits.size() == 4 && s_hits[0].button == UI::Theme::Button::A && std::fabs(s_hits[0].r.x * 4.5f + s_hits[0].r.w * 2.25f + 60.f - card - 360.f) < 6.f);
        if (!s_hits.empty()) s_hits.erase(s_hits.begin());
    }
    CHECK(s_hits.size() == 3 && s_hits[0].button == UI::Theme::Button::B && s_hits[1].button == UI::Theme::Button::L && s_hits[2].button == UI::Theme::Button::R);
}

static bool Shows(const std::vector<Op> &ops, const std::string &text) { for (const Op &o : ops) if (o.kind == Op::Text && o.s == text) return true; return false; }

static void Words(void)
{
    UseLanguage("de");
    const std::vector<Op> a = Draw(Scenes()[0], false), l = Draw(Scenes()[5], true), q = Draw(Scenes()[6], false), t = Draw(Scenes()[4], false);
    CHECK(Shows(a, "Trainerpass") && Shows(a, "ID NO.") && Shows(a, "120042") && Shows(a, "48.150") && Shows(a, "23:07") && Shows(a, "A First Step Badge 2") && Shows(a, "2 / 15"));
    CHECK(Shows(l, "IDENTIFIKATIONSNR.") && Shows(l, "TASCHENGELD") && Shows(l, "TEMPS DE JEU TOTAL") && Shows(l, "9.999.999") && Shows(l, "999:59"));
    // The money grouped as the player's language does (Lang::Thousands), never "," for all; no sign of ours.
    {
        const std::string nb = "\xC2\xA0";
        const struct { const char *code; std::string max; } money[] = { { "en", "9,999,999" }, { "de", "9.999.999" }, { "es", "9.999.999" },
                                                                         { "it", "9.999.999" }, { "pt-BR", "9.999.999" }, { "fr", "9" + nb + "999" + nb + "999" } };
        for (const auto &m : money)
            for (int honey = 0; honey < 2; honey++)
            {
                UseLanguage(m.code);
                const std::vector<Op> ops = Draw(Scenes()[5], honey != 0);
                CHECK(Shows(ops, m.max));
                if (std::string(m.code) != "en") CHECK(!Shows(ops, "9,999,999"));
            }
        UseLanguage("de");
    }
    int marks = 0;
    for (const Op &o : q) marks += o.kind == Op::Text && o.s == "?";
    CHECK(marks == 4 && Shows(q, "? / 15") && Shows(q, "\xE2\x80\xA6") && Shows(t, "\xE2\x80\xA6"));
    CHECK(Shows(Draw(Scenes()[1], false), "Noch nicht erhalten"));
    UseLanguage("fr");      // the French that is in
    CHECK(Shows(Draw(Scenes()[1], false), Lang::Get("passport.not_earned", "Not earned yet")));
    UseLanguage("en");
    CHECK(Shows(a, "Trainerpass") && Shows(Draw(Scenes()[7], false), "PLAY TIME"));
    // Every page: its own stamp, its own empty place.
    std::set<std::string> seen;
    for (int page = 0; page < PassportPages; page++)
        for (int honey = 0; honey < 2; honey++)
            for (int earned = 0; earned < 2; earned++)
            {
                const Scene s = { "page", Data(false), page, true, earned != 0 };
                LayoutOf("page " + std::to_string(page + 1), s, Draw(s, honey != 0), honey != 0);
                if (earned) seen.insert("stamp_" + std::to_string(page));
            }
    CHECK(seen.size() == (size_t)PassportPages);
}

// --- Taps ---
static void Taps(void)
{
    static const float Shapes[] = { 4.f / 3.f, 5.f / 3.f, 1.6f, 16.f / 9.f, 2.f, 19.5f / 9.f, 21.f / 9.f };
    for (float shape : Shapes)
        for (int page = -1; page < PassportPages; page++)
        {
            UI::Design::SetPictureAspect(shape);
            Scene s = { "tap", Data(false), page, true, true };
            if (page < 0) s.read = false;
            const bool honey = page % 2 == 0;
            const std::vector<Op> ops = Draw(s, honey);
            const auto tap = [&](float x, float y) { return Screens::PassportStyledTap((x - 60.f) / 4.5f, y / 4.5f, page, honey); };
            for (const Op &o : ops)
            {
                if (o.kind != Op::Slice) continue;
                const float cx = (o.b.x0 + o.b.x1) / 2.f, cy = (o.b.y0 + o.b.y1) / 2.f;
                const int want = o.s == "pass_left_52x56" ? -1 : o.s == "pass_right_52x56" ? 1 : 0;
                if (want != 0)
                    for (float x : { o.b.x0, cx, o.b.x1 }) for (float y : { o.b.y0, cy, o.b.y1 }) CHECK(tap(x, y) == want);
                if (o.s == "button_L_32" && cy < 700.f) CHECK(tap(cx, cy) == -1);
                if (o.s == "button_R_32" && cy < 700.f) CHECK(tap(cx, cy) == 1);
                if (o.s.compare(0, 6, "stamp_") == 0) CHECK(tap(cx, cy) == 0);
            }
            const float fit = UI::Design::Fit(), side = honey ? 0.f : UI::Design::Side();
            const auto at = [&](float x, float y) { return tap(side + 960.f + (x - 960.f) * fit, 540.f + (y - 540.f) * fit); };
            CHECK(at(910.f, 260.f) == (page > 0 ? -1 : 0) && at(1778.f, 260.f) == (page >= 0 && page < 14 ? 1 : 0));
            CHECK(tap(300.f - side, 260.f) == 0 && at(910.f, 500.f) == 0 && at(1778.f, 60.f) == 0 && at(1100.f, 200.f) == 0);
        }
    // The layer is one the plugin gets, at every width.
    static std::vector<u8> pixels(400 * 240 * 3, 0);
    const UI::Surface surface{ pixels.data(), 3, 400 * 3, UI::PixelFormat::BGR8, 400, 240 };
    UI::Layer layer;
    CHECK(layer.Setup(surface, Screens::PassportStyledArea, 0, nullptr, 0));
    UI::Design::SetPictureAspect(16.f / 9.f);
}

// --- Motion ---
static void Motion(void)
{
    u32 most = 0;
    for (const Scene &s : Scenes())
        for (int honey = 0; honey < 2; honey++)
        {
            const std::vector<Op> still = Draw(s, honey != 0);
            const std::vector<u8> rest = s_raw;
            for (int part = 0; part < 2; part++)
            {
                bool changed = false;
                for (float t = 0.f; t < 0.5f; t += 1.f / 60.f)
                {
                    PassportClock c;
                    (part ? c.stamped : c.shown) = t;
                    Draw(s, honey != 0, c);
                    most = std::max(most, s_lastUsed);
                    changed = changed || s_raw != rest;
                    if (!PassportStyledMoving(c)) CHECK(s_raw == rest);
                    // Reduced: nothing moves or grows, it only fades.
                    c.reduced = true;
                    for (const Op &o : Draw(s, honey != 0, c))
                    {
                        bool same = o.kind == Op::Slice && (o.s.compare(0, 11, "stamp_blank") == 0 || o.s.find("bl_row_grey") != std::string::npos);
                        for (const Op &q : still) same = same || (q.kind == o.kind && Same(q.b, o.b, 0.1f));
                        CHECK(same);
                    }
                }
                CHECK(changed || (part && !s.read));
            }
            // Pressed: larger first, over the empty place; the dots don't wait.
            PassportClock c;
            c.stamped = 0.02f;
            const std::vector<Op> a = Draw(s, honey != 0, c);
            if (s.read && s.earned)
                for (size_t i = 0; i < a.size(); i++)
                    if (a[i].kind == Op::Slice && a[i].s.compare(0, 6, "stamp_") == 0 && a[i].s.compare(0, 11, "stamp_blank") != 0)
                    {
                        const Box b = Whole(a, i, 1);
                        CHECK(b.x1 - b.x0 > 310.f && b.x1 - b.x0 < 346.f && std::fabs(b.x0 + b.x1 - 2.f * 1344.f) < 1.5f && std::fabs(b.y0 + b.y1 - 2.f * 262.f) < 1.5f);
                        CHECK(i > 0 && a[i - 1].s.compare(0, 11, "stamp_blank") == 0);
                    }
        }
    std::printf("  largest list: %u of %u bytes\n", (unsigned)most, (unsigned)(UI::Record::SlotBytes - UI::Record::SlotHeader));
}

// --- PassportScreen itself ---
static std::vector<Sample> Page(bool valid, bool earned)
{
    const Sample paper = { 241, 241, 224 }, water = { 40, 120, 200 }, ink = { 40, 40, 40 };
    std::vector<Sample> s(PassportSamplePoints().size(), valid ? paper : water);
    for (size_t i = 2; valid && earned && i < 40; i++) s[i] = ink;
    return s;
}
static std::vector<Op> OfScreen(const PassportScreen &screen) { return Ops([&](UI::Canvas &cv) { screen.Draw(cv); }); }
static void SetLook(UiStyle style, int motion)
{
    Settings st = GetSettings();
    st.uiStyle = style; st.menuMotion = (u8)motion; st.reducedMotion = motion != 0;
    SetSettings(st);
}
static void Flow(void)
{
    for (int motion = 0; motion < 3; motion++)
    {
        SetLook(UiStyle::AlolaEdge, motion);
        std::vector<std::string> log;
        PassportScreen screen;
        u32 now = 0xFFFFFF00u;      // the clock wraps on the way
        const auto frames = [&](int n, const std::vector<Sample> &s) { for (int i = 0; i < n; i++) { now += 16; screen.SetClock(now); screen.Sampled(s.data(), log); } };
        const auto moving = [&] { const u32 a = screen.DrawKey(); screen.SetClock(now + 7); const u32 b = screen.DrawKey(); screen.SetClock(now); return a != b; };
        screen.Begin(log);
        CHECK(screen.Area().w == 359 && screen.Area().h == 240 && screen.Area().x == 0);
        frames(5, Page(false, false));
        CHECK(!screen.Ready());
        // It comes up before the data is there: "...", then the stamp is pressed.
        screen.SetPage(0);
        frames(3, Page(true, true));
        CHECK(screen.Ready() && moving() == (motion < 2));
        frames(3, Page(true, true));
        CHECK(Count(OfScreen(screen), "stamp_blank_ball") == 1 && Count(OfScreen(screen), "stamp_01") == 0);
        frames(60, Page(true, true));
        const u32 before = screen.DrawKey();
        CHECK(!moving());
        screen.SetData(Data(false), log);
        frames(1, Page(true, true));
        CHECK(screen.DrawKey() != before && moving() == (motion < 2));
        frames(2, Page(true, true));
        CHECK(Count(OfScreen(screen), "stamp_01") == 1 && Count(OfScreen(screen), "stamp_blank_ball") == (motion < 2 ? 1 : 0));
        frames(60, Page(true, true));
        CHECK(!moving());
        const std::vector<u8> rest = (OfScreen(screen), s_raw);
        frames(30, Page(true, true));
        CHECK((OfScreen(screen), s_raw) == rest);       // the same page read again: nothing plays
        // A blip in the picture changes nothing either.
        const u32 still = screen.DrawKey();
        frames(2, Page(false, false));
        CHECK(screen.DrawKey() == still);
        frames(5, Page(true, true));
        CHECK(screen.DrawKey() == still);
        // Turning: the next page's empty place at once, never the last page's answer.
        const ActionDef *def = screen.Key(ScreenKey::Right, log);
        CHECK(def != nullptr && std::string(def->name) == "passport-next" && screen.Key(ScreenKey::Right, log) == nullptr);
        screen.SetPage(1);
        frames(20, Page(true, true));
        CHECK(Count(OfScreen(screen), "stamp_blank_flower") == 1 && Shows(OfScreen(screen), "\xE2\x80\xA6") && Shows(OfScreen(screen), "2 / 15"));
        screen.ActionDone(log);
        CHECK(Count(OfScreen(screen), "stamp_blank_flower") == 1 && Shows(OfScreen(screen), "\xE2\x80\xA6"));
        frames(2, Page(true, false));
        CHECK(Shows(OfScreen(screen), "\xE2\x80\xA6"));
        frames(1, Page(true, false));
        CHECK(moving() == (motion < 2) && !Shows(OfScreen(screen), "\xE2\x80\xA6"));
        frames(2, Page(true, false));
        CHECK(Shows(OfScreen(screen), "Not earned yet"));
        frames(60, Page(true, false));
        CHECK(!moving());
        // Its taps are the arrows'.
        CHECK(screen.Tap((UI::s32)((910.f - 60.f) / 4.5f), 58, log) == ScreenKey::L && screen.Tap((UI::s32)((1778.f - 60.f) / 4.5f), 58, log) == ScreenKey::R && screen.Tap(200, 200, log) == 0);
        // The look's own colours after a change of the look.
        const u32 edge = screen.DrawKey();
        SetLook(UiStyle::Honeycomb, motion);
        CHECK(screen.DrawKey() != edge && Count(OfScreen(screen), "hc_c_info") == 1);
        // Opened with everything there: it comes in as one, the stamp isn't pressed on its own.
        SetLook(UiStyle::AlolaEdge, motion);
        screen.Begin(log);
        screen.SetData(Data(false), log);
        screen.SetPage(0);
        frames(3, Page(true, true));
        CHECK(Count(OfScreen(screen), "stamp_blank_ball") == 0 && Count(OfScreen(screen), "stamp_01") == (motion < 2 ? 0 : 1));    // at its first moment all of it is still clear
        frames(4, Page(true, true));
        CHECK(Count(OfScreen(screen), "stamp_blank_ball") == 0 && Count(OfScreen(screen), "stamp_01") == 1);
        // The Current look: its own box, key and taps, and none of these pictures.
        SetLook(UiStyle::Current, motion);
        CHECK(screen.Area().x == 12 && screen.Area().y == 4 && screen.Area().w == 376 && screen.Area().h == 232);
        CHECK(screen.DrawKey() == (0u + 2u) * 8u + 1u + 4u + 0x80000000u);
        for (const Op &o : OfScreen(screen)) CHECK(o.kind != Op::Slice);
        CHECK(screen.Tap(380, 120, log) == ScreenKey::R && screen.Tap(20, 120, log) == 0);
    }
    SetLook(UiStyle::AlolaEdge, 0);
}

// --- The photo ---
static void Photo(void)
{
    // Where the game's photo goes: the spec's numbers, and under our window at every picture width.
    float x = 0.f, y = 0.f;
    Screens::PassportPhotoPlace(false, x, y);
    CHECK(std::fabs(x + 133.3f) < 0.1f && std::fabs(y - 46.7f) < 0.1f);
    Screens::PassportPhotoPlace(true, x, y);
    CHECK(std::fabs(x + 122.7f) < 0.1f && std::fabs(y - 46.7f) < 0.1f);
    for (float shape : { 4.f / 3.f, 1.6f, 5.f / 3.f, 16.f / 9.f, 2.f, 21.f / 9.f })
        for (int honey = 0; honey < 2; honey++)
        {
            UI::Design::SetPictureAspect(shape);
            Scene s = Scenes()[8];
            const std::vector<Op> ops = Draw(s, honey != 0);
            const std::string name = honey ? "hc_pass_photo_card_720x771" : "pass_photo_card_720x800";
            Screens::PassportPhotoPlace(honey != 0, x, y);
            const float px = 960.f + 4.5f * x, py = 540.f - 4.5f * y, fit = UI::Design::Fit();
            bool found = false;
            for (size_t i = 0; i < ops.size(); i++)
                if (ops[i].kind == Op::Slice && ops[i].s == name)
                {
                    const Box b = Whole(ops, i, 1);
                    found = std::fabs((b.x0 + b.x1) / 2.f - px) < 1.5f && std::fabs(b.y0 + 176.f * fit - py) < 1.5f;
                }
            CHECK(found);
            // A tap on it is A, and not beside it.
            const auto tap = [&](float dx, float dy) {
                UI::Theme::Button b = UI::Theme::Button::B;
                return UI::Theme::HitPrompt(s_hits, (UI::s32)((px + dx * fit - 60.f) / 4.5f), (UI::s32)((py + dy * fit) / 4.5f), b) && b == UI::Theme::Button::A;
            };
            CHECK(tap(0.f, 0.f) && tap(130.f, 0.f) && tap(0.f, -130.f) && !tap(185.f, 0.f) && !tap(0.f, 200.f));
        }
    UI::Design::SetPictureAspect(16.f / 9.f);

    // The plain card goes away over the photo's: no moment without a whole card.
    for (int honey = 0; honey < 2; honey++)
        for (int f = 0; f < 10; f++)
        {
            PassportClock c;
            c.photo = f / 60.f;
            const std::vector<Op> ops = Draw(Scenes()[8], honey != 0, c);
            int photo = -1, plain = -1;
            for (size_t i = 0; i < ops.size(); i++)
                if (ops[i].kind == Op::Slice)
                {
                    if (ops[i].s.find("pass_photo_card") != std::string::npos) { photo = (int)i; CHECK(ops[i].alpha == 255); }
                    if (ops[i].s == (honey ? "hc_p_card_720x771" : "p_card_720x800")) plain = (int)i;
                }
            CHECK(photo >= 0 && plain > photo && PassportStyledMoving(c));
        }

    // The screen: the window opens when the card has come in and the photo is there, closes at once without it.
    for (int motion = 0; motion < 3; motion++)
    {
        SetLook(UiStyle::Honeycomb, motion);
        std::vector<std::string> log;
        PassportScreen screen;
        u32 now = 5000;
        screen.Begin(log);
        const auto frame = [&](bool there, bool can) { now += 16; screen.SetPhoto(there, can); screen.SetClock(now); screen.Sampled(Page(true, true).data(), log); screen.SetClock(now); };
        const auto open = [&] { return Count(OfScreen(screen), "hc_pass_photo_card_720x771") == 1; };
        screen.SetPage(0);
        CHECK((screen.CaptureKeys() & ScreenKey::A) != 0);
        for (int i = 0; i < 3; i++) frame(true, true);
        CHECK((screen.CaptureKeys() & ScreenKey::A) != 0);         // not read yet: A stays with us
        screen.SetData(Data(false), log);
        frame(true, true);
        CHECK((screen.CaptureKeys() & ScreenKey::A) == 0 && (screen.CaptureKeys() & ScreenKey::L) != 0);
        CHECK(open() == (motion > 0));
        for (int i = 0; i < 16; i++) frame(true, true);
        CHECK(open() && Count(OfScreen(screen), "hc_p_card_720x771") == (motion > 0 ? 0 : 1));
        for (int i = 0; i < 16; i++) frame(true, true);
        CHECK(open() && Count(OfScreen(screen), "hc_p_card_720x771") == 0);
        // Loading: the ID card at once. No photo screen: A is ours again, and the photo takes no tap.
        frame(false, true);
        CHECK(!open());
        frame(true, false);
        CHECK(open() && (screen.CaptureKeys() & ScreenKey::A) != 0);
        const u32 key = screen.DrawKey();
        frame(false, false);
        CHECK(screen.DrawKey() != key);
        // Classic: neither window nor A.
        SetLook(UiStyle::Current, motion);
        frame(true, true);
        CHECK((screen.CaptureKeys() & ScreenKey::A) != 0);
        for (const Op &o : OfScreen(screen)) CHECK(o.kind != Op::Slice);
    }
    SetLook(UiStyle::AlolaEdge, 0);
}

// --- The game's gender tag ---
static std::string Line(const std::vector<u16> &plain, bool female)
{
    std::vector<u16> e(plain);
    e.push_back(0);
    u16 key = (u16)(0x2983 * (22 + 3)), out[64];
    for (u16 &c : e) { c ^= key; key = (u16)((key << 3) | (key >> 13)); }
    const u32 n = DecryptMsgLine(e.data(), (u32)e.size(), 22, out, 64, female);
    CHECK(out[n] == 0);
    char text[128];
    Utf16ToUtf8(out, 64, text, sizeof(text));
    return text;
}
static void Gender(void)
{
    std::vector<u16> line;
    const auto add = [&](const char *s) { for (; *s; s++) line.push_back((u8)*s); };
    add("Un allenat");
    for (u16 c : { 0x0010, 0x0003, 0x1100, 0x00FF, 0x0403 }) line.push_back((u16)c);
    add("orerice bravo");
    CHECK(Line(line, false) == "Un allenatore bravo" && Line(line, true) == "Un allenatrice bravo");
    line.resize(line.size() - 10);                          // the text ends inside the endings
    CHECK(Line(line, false) == "Un allenatore" && Line(line, true) == "Un allenat");
    line.clear();
    add("Bacc");
    for (u16 c : { 0x0010, 0x0003, 0x1101, 0x00FE, 0x0101 }) line.push_back((u16)c);
    add("ahe");
    for (bool female : { false, true }) CHECK(Line(line, female) == "Baccae");      // the plural tag as before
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
                    const std::vector<Op> ops = Draw(s, honey != 0);
                    screens++;
                    if (dump) Dump(dump, name, ops);
                    else LayoutOf(name, s, ops, honey != 0);
                }
        }
        UseLanguage("de");
        if (dump) continue;
        Motion();
        for (const Scene &s : Scenes()) for (int honey = 0; honey < 2; honey++) Widths(std::string(LookName(honey)) + "/" + s.name, [&] { Draw(s, honey != 0); });
    }
    UI::Design::SetGameFont(false);
    if (dump)
    {
        UseLanguage("en");
        for (int honey = 0; honey < 2; honey++) { PassportClock c; c.stamped = 0.05f; Dump(dump, std::string(LookName(honey)) + "/pressed", Draw(Scenes()[0], honey != 0, c)); }
        std::fprintf(dump, "]\n"); std::fclose(dump);
        return 0;
    }
    Words();
    Taps();
    Flow();
    Photo();
    Gender();
    Files(art);
    std::printf("  layout: %d screens, %d problems; %d widths; smallest text S %.0f: %s\n", screens, s_problems, s_widths, s_smallest, s_smallestText.c_str());
    CHECK(s_problems == 0);
    // On a canvas that can't draw slices (the Current look's hosts) it does nothing.
    UI::Record::BlockForTest().hostFlags = UI::Record::HostDraws;
    CHECK(Draw(Scenes()[0], false).empty());
    UI::Design::SetGameFontSource(nullptr);
    UI::PublishGameAssets(nullptr);
    std::printf("passport_styled_test: %d checks, %d failed\n", checks, failures);
    return failures ? 1 : 0;
}
