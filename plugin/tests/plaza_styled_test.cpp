// The Festival Plaza's panel, its "leave?" question and Poke Pelago's hints in Alola Edge and Hau'oli
// Honeycomb (Screens/PlazaStyled.cpp, PelagoStyled.cpp), recorded as the host gets them. Both looks x both fonts x 6 languages:
//   - every state, names up to the widest: every text in its place, none on another or off its plate
//   - every slice they name is in UI/SliceTable.inc and in plugin/art/ui
//   - eight picture shapes: the sides hang on the picture's edges, taps are where the plates and hints are
//   - the motion: at rest when it says so, Reduced only fades, Off has everything there at once
//   - PelagoScreen and FestivalPlazaScreen themselves: what is redrawn and when, the keys, the Current look
//
//   plaza_styled_test [lang dir] [art dir] [--dump file [--aspect a]]    (--dump: as JSON, for tools/)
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
#include "Screens/FestivalPlaza.hpp"
#include "Screens/PelagoStyled.hpp"
#include "Screens/PlazaStyled.hpp"
#include "festival_plaza_samples.hpp"
#include "pelago_samples.hpp"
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


using Screens::PlazaClock; using Screens::PelagoClock;
using Screens::PlazaQuitClock; using Screens::PlazaQuitView;
static const char *LookName(bool honey) { return honey ? "honeycomb" : "edge"; }
static std::string T(const char *key, const char *english) { return Lang::Get(key, english); }

// The slice named so without its shadow and outline, its parts put together (Pen::H3).
static Box Plate(const std::vector<Op> &ops, const std::string &name)
{
    Box b = { 1e9f, 1e9f, -1e9f, -1e9f };
    const UI::Slices::Info *s = UI::Slices::Find(name.c_str());
    if (s != nullptr)
        for (const Op &o : ops)
            if (o.kind == Op::Slice && o.s == name)
            {
                b.x0 = std::min(b.x0, o.b.x0 - s->ox); b.x1 = std::max(b.x1, o.b.x1 - (s->pngW - s->shapeW + s->ox));
                b.y0 = o.b.y0 - s->oy; b.y1 = b.y0 + s->shapeH;
            }
    return b;
}
[[maybe_unused]] static bool Has(const Box &b) { return b.x1 > b.x0; }    // not every copy has its checks
static bool Same(const Box &a, const Box &b, float by = 1.2f) { return std::fabs(a.x0 - b.x0) < by && std::fabs(a.y0 - b.y0) < by && std::fabs(a.x1 - b.x1) < by && std::fabs(a.y1 - b.y1) < by; }
static Box Spot(float x, float y, float w, float h) { return Box{ x, y, x + w, y + h }; }
static const Op *Find(const std::vector<Op> &ops, const std::string &text) { for (const Op &o : ops) if (o.kind == Op::Text && o.s == text) return &o; return nullptr; }
static bool Shows(const std::vector<Op> &ops, const std::string &text) { return Find(ops, text) != nullptr; }
static const UI::Theme::PromptHit *HitOf(UI::Theme::Button b) { for (const UI::Theme::PromptHit &h : s_hits) if (h.button == b) return &h; return nullptr; }
// A tap area in 1080p px; it is whole layer pixels, so up to one bigger on each side.
static bool Covers(const UI::Rect &r, const Box &b)
{
    const float x0 = r.x * 4.5f + 60.f, y0 = r.y * 4.5f, x1 = x0 + r.w * 4.5f, y1 = y0 + r.h * 4.5f;
    return x0 <= b.x0 + 1.f && y0 <= b.y0 + 1.f && x1 >= b.x1 - 1.f && y1 >= b.y1 - 1.f && x0 > b.x0 - 6.f && y0 > b.y0 - 6.f && x1 < b.x1 + 6.f && y1 < b.y1 + 6.f;
}
static std::vector<Op> Noted(const std::vector<Op> &ops)
{
    for (const Op &o : ops) if (o.kind == Op::Slice) { s_slicesUsed.insert(o.s); CHECK(UI::Slices::Find(o.s.c_str()) != nullptr); }
    return ops;
}
static std::string s_where;
static void Bad(const std::string &what) { if (s_problems++ < 40) std::printf("  %s: %s\n", s_where.c_str(), what.c_str()); }

// What holds for all of them: no text on another, on a flower or past the picture.
static void Common(const std::vector<Op> &ops)
{
    std::vector<const Op *> texts;
    for (const Op &o : ops) if (o.kind == Op::Text) texts.push_back(&o);
    const float left = UI::Design::PictureLeft(), right = UI::Design::PictureRight();
    for (size_t i = 0; i < texts.size(); i++)
    {
        const Op &t = *texts[i];
        if (t.size < s_smallest) { s_smallest = t.size; s_smallestText = t.s + " (" + s_where + ")"; }
        if (!In(t.b, Box{ left + 48.f, 48.f, right - 48.f, 1032.f })) Bad("\"" + t.s + "\" near the picture's edge");
        for (size_t j = i + 1; j < texts.size(); j++) if (Meet(t.b, texts[j]->b, 1.5f)) Bad("\"" + t.s + "\" on \"" + texts[j]->s + "\"");
        for (const Op &o : ops)
            if (o.kind == Op::Slice && o.s.find("f_") != std::string::npos && o.s.find("f_line") == std::string::npos && Meet(o.b, t.b, 6.f)) Bad(o.s + " on \"" + t.s + "\"");
    }
}

// --- The Plaza ---
struct Scene { std::string name; PlazaView view; };
static std::vector<Scene> Scenes(void)
{
    static const char *const names[8] = { "Kai", "Mika", "Ravi", "Ana", "Tomas", "Lio", "Noa", "Pia" };
    static const char *const ranks[8] = { "22", "9", "31", "5", "17", "12", "44", "3" };
    static const GuestState states[8] = { GuestState::InPlaza, GuestState::Battling, GuestState::Trading, GuestState::InPlaza, GuestState::Offline, GuestState::InPlaza, GuestState::Battling, GuestState::Offline };
    const auto view = [&](int n, bool full, const std::string &conn, bool wide = false) {
        PlazaView v;
        v.on = true; v.connection = conn;
        for (int i = 0; i < n; i++)
        {
            OnlineGuest g;
            g.name = wide ? std::string(12, 'W') : names[i];
            if (full) { g.rank = wide ? "999" : ranks[i]; g.state = states[i]; }
            v.guests.push_back(g);
        }
        return v;
    };
    const std::string net = "Online \xC2\xB7 Internet", local = "Online \xC2\xB7 Local wireless";
    std::vector<Scene> out = { { "start", view(0, false, "") }, { "none", view(0, false, net) }, { "one", view(1, false, local) }, { "three", view(3, false, net) }, { "five", view(5, false, net) },
                               { "eight", view(8, false, net) }, { "five-states", view(5, true, net) }, { "eight-states", view(8, true, net) }, { "five-wide", view(5, true, std::string(40, 'W'), true) },
                               { "eight-wide", view(8, true, net, true) }, { "eight-wide-names", view(8, false, net, true) } };
    PlazaView odd = view(4, false, net);
    odd.guests[0].name = ""; odd.guests[1].name = "\xE3\x83\x8F\xE3\x82\xA6"; odd.guests[2].name = "\xC3\x89lio"; odd.guests[3].name = std::string(30, 'W');
    out.push_back({ "odd-names", odd });
    PlazaView ranks4 = view(4, true, net);      // ranks alone
    for (OnlineGuest &g : ranks4.guests) g.state = GuestState::Unknown;
    out.push_back({ "ranks", ranks4 });
    return out;
}
static std::vector<Op> DrawP(const PlazaView &v, bool honey, const PlazaClock &c = PlazaClock()) { return Noted(Ops([&](UI::Canvas &cv) { Screens::DrawPlazaStyled(cv, v, honey, c); })); }

static void PlazaLayout(const Scene &s, const std::vector<Op> &ops, bool honey)
{
    const float left = UI::Design::PictureLeft(), px = 1220.f - left, x = px + (honey ? 40.f : 48.f), w = honey ? 564.f : 604.f;
    const std::string own = honey ? "hc_" : "";
    const Box panel = Plate(ops, own + "pz_dock");
    CHECK(Same(panel, Spot(px, 48.f, honey ? 652.f : 700.f, 984.f)));
    if (!honey) CHECK(std::fabs(panel.x1 - UI::Design::PictureRight()) < 1.f);
    Common(ops);
    // The left side stays clear of the panel.
    for (const Op &o : ops)
        if (o.kind == Op::Text && o.b.x0 < px && o.b.x1 > px - 60.f) Bad("\"" + o.s + "\" reaches the panel");
    static const char *const icons[2] = { "battle", "trade" };
    const std::string names[2] = { T("online.link_battle", "Link Battle"), T("online.link_trade", "Link Trade") };
    CHECK(s_hits.size() == 4);
    for (int i = 0; i < 2; i++)
    {
        const Box plate = Plate(ops, own + "pz_" + icons[i]);
        CHECK(Same(plate, Spot(x, 132.f + 172.f * i, w, 150.f)));
        const UI::Theme::PromptHit *h = HitOf(i ? UI::Theme::Button::Y : UI::Theme::Button::X);
        CHECK(h != nullptr && Covers(h->r, plate));
        int texts = 0;
        const Box cap = { x + w - 106.f, plate.y0 + 49.f, x + w - 54.f, plate.y0 + 101.f };
        for (const Op &o : ops)
            if (o.kind == Op::Text && Meet(o.b, plate) && !In(o.b, cap)) { texts++; if (!In(o.b, Box{ x + 135.f, plate.y0 + 10.f, cap.x0, plate.y1 - 14.f })) Bad("\"" + o.s + "\" leaves its plate"); }
        CHECK(texts >= 2 && texts <= 4);
    }
    // The guests: a row for each, all in the panel, one size of name.
    int rows = 0;
    float size = 0.f, end = 0.f;
    for (const Op &o : ops) if (o.kind == Op::Fill && std::fabs(o.b.x0 - x) < 1.f && std::fabs(o.b.x1 - x - w) < 1.f && o.b.y0 > 500.f) { rows++; end = std::max(end, o.b.y1); }
    CHECK(rows == (int)s.view.guests.size() && end < 1020.f);
    for (const OnlineGuest &g : s.view.guests)
    {
        if (g.name.empty()) continue;
        const Op *t = Find(ops, g.name);
        CHECK(t != nullptr && (size == 0.f || size == t->size));
        if (t == nullptr) continue;
        size = t->size;
        if (!In(t->b, Box{ x + 78.f, 540.f, x + w - 14.f, 1016.f })) Bad("\"" + g.name + "\" leaves its row");
        if (!g.rank.empty()) CHECK(Shows(ops, OnlineGuestRank(g)));
        if (g.state != GuestState::Unknown) CHECK(Shows(ops, OnlineGuestState(g.state)));
    }
    CHECK(Has(Plate(ops, own + "f_spray")) == s.view.guests.empty() && Has(Plate(ops, own + "f_spray_small")) == (!s.view.guests.empty() && s.view.guests.size() < 4));
    CHECK(Shows(ops, s.view.connection) == !s.view.connection.empty());
    if (honey) CHECK(Has(Plate(ops, "hc_t_ticket_36")));
    // The hints' taps.
    const UI::Theme::PromptHit *l = HitOf(UI::Theme::Button::L), *sel = HitOf(UI::Theme::Button::Select);
    const Op *party = Find(ops, T("online.party", "Party")), *leave = Find(ops, T("online.leave_plaza", "Leave the Plaza"));
    CHECK(l && sel && party && leave);
    if (l && sel && party && leave)
    {
        CHECK(Covers(l->r, Box{ left + 48.f, 986.f, party->b.x1 + 20.f, 1032.f }) && Covers(sel->r, Box{ party->b.x1 + 34.f, 986.f, leave->b.x1 + 20.f, 1032.f }));
    }
}

// Behind an invite of the game's: what the page shows, but for its keys (on the plates and at the foot) and their taps.
static void HeldLayout(const Scene &s, const std::vector<Op> &all, bool honey)
{
    PlazaView held = s.view;
    held.held = true;
    const std::vector<Op> ops = DrawP(held, honey);
    CHECK(s_hits.empty());
    const float x = 1220.f - UI::Design::PictureLeft() + (honey ? 40.f : 48.f), w = honey ? 564.f : 604.f;
    size_t i = 0, gone = 0;
    for (const Op &o : all)
    {
        const bool plate = o.b.x0 >= x - 20.f && o.b.y0 >= 120.f && o.b.y1 <= 470.f && o.s.find("dock") == std::string::npos;
        const bool key = plate && o.b.x0 > x + w - 110.f && o.b.x1 < x + w - 50.f, foot = o.b.x1 < x - 40.f && o.b.y0 > 970.f;
        if (key || foot) { gone++; continue; }
        CHECK(i < ops.size() && ops[i].kind == o.kind && ops[i].s == o.s && Same(ops[i].b, o.b, 0.1f));
        const auto alpha = [](const Op &q) { return q.kind == Op::Text ? (int)(q.colour >> 24) : q.alpha; };
        if (i < ops.size()) CHECK(plate ? alpha(ops[i]) < alpha(o) : alpha(ops[i]) == alpha(o));
        i++;
    }
    CHECK(i == ops.size() && gone >= 6);
}

// --- The question ---
static std::vector<PlazaQuitView> Quits(void)
{
    const std::string answers[2] = { T("online.plaza.leave", "Leave the Plaza"), T("online.plaza.stay", "Stay") };
    std::vector<PlazaQuitView> out;
    for (const char *text : { "Would you like to leave the Plaza?", "Our own words for a question that is long enough to go over two lines of the window.", "",
                              "Our own words for a question that is much longer than the one the game asks here, so long that it has to get smaller to fit into the two lines this window has for it." })
        for (int cursor = 0; cursor < 2; cursor++)
        {
            PlazaQuitView v;
            v.text = text; v.answers[0] = answers[0]; v.answers[1] = answers[1]; v.cursor = cursor;
            out.push_back(v);
        }
    return out;
}
static std::vector<UI::Rect> s_plates;
static std::vector<Op> DrawQ(const PlazaQuitView &v, bool honey, const PlazaQuitClock &c = PlazaQuitClock())
{
    s_plates.clear();
    return Noted(Ops([&](UI::Canvas &cv) { Screens::DrawPlazaQuit(cv, v, honey, c, &s_plates); }));
}
static void QuitLayout(const PlazaQuitView &v, const std::vector<Op> &ops, bool honey)
{
    const std::string own = honey ? "hc_" : "";
    const Box one = Plate(ops, own + "pz_ask_1"), two = Plate(ops, own + "pz_ask_2"), window = Has(one) ? one : two;
    CHECK(Has(one) != Has(two));
    CHECK(std::fabs(window.x0 + window.x1 - 1920.f) < 2.f && window.x0 > UI::Design::PictureLeft() + 40.f);
    Common(ops);
    const Box gold = Plate(ops, own + "b_opt_sel"), plain = Plate(ops, own + "b_opt");
    CHECK(Has(gold) && Has(plain) && (gold.y0 < plain.y0) == (v.cursor == 0));
    CHECK(s_plates.size() == 2 && s_hits.size() == 2);
    if (s_plates.size() == 2)
        for (int i = 0; i < 2; i++) { Box b = i == v.cursor ? gold : plain; b.y0 -= 1.f; b.y1 += 1.f; CHECK(Covers(s_plates[i], b)); }
    int stays = 0;
    float text = 0.f;
    for (const Op &o : ops)
    {
        if (o.kind != Op::Text) continue;
        if (o.s == v.answers[0] || (o.s == v.answers[1] && o.b.y1 < window.y1)) { stays++; const Box &p = o.s == v.answers[v.cursor] ? gold : plain; if (!In(o.b, Box{ p.x0 + 40.f, p.y0 + 10.f, p.x1 - 40.f, p.y1 - 10.f })) Bad("\"" + o.s + "\" leaves its plate"); }
        else if (o.b.y1 < window.y1) { text = std::max(text, o.b.y1); if (!In(o.b, Box{ window.x0 + 55.f, window.y0 + 40.f, window.x1 - 55.f, std::min(gold.y0, plain.y0) - 12.f })) Bad("\"" + o.s + "\" leaves its place"); }
        else CHECK(o.b.y0 > window.y1 + 15.f);
    }
    CHECK(stays == 2 && (text > 0.f) == !v.text.empty());
}

// --- Pelago ---
static std::vector<Op> DrawI(PelagoView v, bool honey, const PelagoClock &c = PelagoClock()) { return Noted(Ops([&](UI::Canvas &cv) { Screens::DrawPelago(cv, v, honey, c); })); }
static const char *const ViewNames[] = { "other", "isle", "ask", "menu" };
static void PelagoLayout(PelagoView v, const std::vector<Op> &ops, bool honey)
{
    Common(ops);
    const float left = UI::Design::PictureLeft();
    const UI::Rect box = Screens::PelagoBox(v);
    for (const Op &o : ops)
    {
        CHECK(o.b.y0 / 4.5f >= box.y && o.b.y1 / 4.5f <= box.Bottom());
        if (v == PelagoView::Ask) CHECK((o.b.x0 - 60.f) / 4.5f >= box.x && (o.b.x1 - 60.f) / 4.5f <= box.Right());
    }
    CHECK(box.x >= 0 && box.Right() <= 400 && box.y >= 0 && box.Bottom() <= 240);
    const std::string no = T("online.no", "No"), back = T("online.back", "Back");
    if (v == PelagoView::Ask) { CHECK(Shows(ops, no) && std::fabs(Plate(ops, "chip_46").x0 - std::max(222.f, left + 48.f)) < 1.f); return; }
    if (v == PelagoView::Menu) { CHECK(Shows(ops, back) && std::fabs(Plate(ops, "chip_46").x0 - left - 48.f) < 1.f); return; }
    const Box isle = Plate(ops, honey ? "hc_pz_isle" : "pz_isle"), l = Plate(ops, "pz_arrow_l"), r = Plate(ops, "pz_arrow_r"), chips = Plate(ops, "chip_46");
    CHECK(isle.x1 - isle.x0 > 439.f && std::fabs(isle.x0 + isle.x1 - 1920.f) < 2.f && std::fabs(isle.y0 - 966.f) < 1.f);
    CHECK(std::fabs(chips.x0 - left - 48.f) < 1.f && std::fabs(chips.x1 - UI::Design::PictureRight() + 48.f) < 1.f);
    const Op *word = Find(ops, T("pelago.isle", "Isle")), *leave = Find(ops, T("pelago.leave", "Leave")), *mohn = Find(ops, T("pelago.mohn", "Mohn"));
    CHECK(word && leave && mohn);
    if (word && leave && mohn) CHECK(word->b.x0 > l.x1 + 8.f && word->b.x1 < r.x0 - 8.f && leave->b.x1 + 20.f < isle.x0 - 30.f && mohn->b.x0 - 80.f > isle.x1 + 10.f);
}

// --- Through a real layer, in all picture shapes ---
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
    const UI::Rect all = { 0, 0, 400, 240 };
    for (float shape : { 4.f / 3.f, 1.6f, 5.f / 3.f, 16.f / 9.f, 2.f, 19.5f / 9.f, 21.f / 9.f, 32.f / 9.f })
        for (int honey = 0; honey < 2; honey++)
        {
            UI::Design::SetPictureAspect(shape);
            const std::string at = std::string(LookName(honey)) + "/" + std::to_string(shape) + "/";
            for (const Scene &s : Scenes())
            {
                s_where = at + s.name;
                PlazaLayout(s, DrawP(s.view, honey != 0), honey != 0);
                const auto draw = [&](UI::Canvas &c) { Screens::DrawPlazaStyled(c, s.view, honey != 0, PlazaClock()); };
                const u32 whole = Through(all, draw);
                CHECK(whole > 60);
                for (int half = 0; half < 2; half++) CHECK(Through(UI::Rect{ 0, 120 * half, 400, 120 }, draw) == whole);     // UI/SplitLayer.hpp's two
                HeldLayout(s, DrawP(s.view, honey != 0), honey != 0);
            }
            for (const PlazaQuitView &q : Quits()) { s_where = at + "quit"; QuitLayout(q, DrawQ(q, honey != 0), honey != 0); }
            for (PelagoView v : { PelagoView::Isle, PelagoView::Menu, PelagoView::Ask })
            {
                s_where = at + ViewNames[(int)v];
                PelagoLayout(v, DrawI(v, honey != 0), honey != 0);
                const auto draw = [&](UI::Canvas &c) { Screens::DrawPelago(c, v, honey != 0, PelagoClock()); };
                CHECK(Through(Screens::PelagoBox(v), draw) > 60 && Through(Screens::PelagoBox(v), draw) == Through(all, draw));
            }
        }
    UI::Design::SetPictureAspect(16.f / 9.f);
}

// --- Motion ---
// `draw(t, reduced, still)` draws and says whether it still moves.
static u32 s_most = 0;
static void MotionOf(const std::function<bool(float, bool, bool, std::vector<Op> &)> &draw)
{
    std::vector<Op> rest, ops;
    CHECK(!draw(99.f, false, false, rest));
    const std::vector<u8> raw = s_raw;
    bool changed = false;
    for (float t = 0.f; t < 1.2f; t += 1.f / 60.f)
    {
        const bool moves = draw(t, false, false, ops);
        s_most = std::max(s_most, s_lastUsed);
        changed = changed || s_raw != raw;
        if (!moves) CHECK(s_raw == raw);
        // Reduced: fades, nothing moves.
        draw(t, true, false, ops);
        for (const Op &o : ops)
        {
            bool same = false;
            for (const Op &q : rest) same = same || (q.kind == o.kind && q.s == o.s && Same(q.b, o.b, 0.1f));
            if (o.s.find("b_opt") == std::string::npos && o.s.find("bloom") == std::string::npos) CHECK(same);
        }
        // Off: all there from the first frame.
        CHECK(!draw(t, true, true, ops));
        CHECK(ops.size() == rest.size());
        for (size_t i = 0; i < ops.size() && i < rest.size(); i++) CHECK(ops[i].s == rest[i].s && ops[i].alpha == rest[i].alpha && Same(ops[i].b, rest[i].b, 0.1f));
    }
    CHECK(changed);
}
static void Motion(void)
{
    for (int honey = 0; honey < 2; honey++)
    {
        for (const Scene &s : Scenes())
            MotionOf([&](float t, bool reduced, bool still, std::vector<Op> &ops) {
                PlazaClock c;
                c.shown = t; c.reduced = reduced; c.still = still;
                ops = DrawP(s.view, honey != 0, c);
                CHECK(s_hits.size() == 4);      // taps from the start
                return Screens::PlazaMoving(s.view, c);
            });
        for (const PlazaQuitView &q : Quits())
            for (int part = 0; part < 2; part++)
                MotionOf([&](float t, bool reduced, bool still, std::vector<Op> &ops) {
                    PlazaQuitClock c;
                    c.window.reduced = reduced; c.window.still = still;
                    if (part == 0) c.window.shown = t; else { c.moved = t; c.from = 1 - q.cursor; }
                    ops = DrawQ(q, honey != 0, c);
                    CHECK(s_plates.size() == 2);
                    return Screens::PlazaQuitMoving(c);
                });
        for (PelagoView v : { PelagoView::Isle, PelagoView::Menu, PelagoView::Ask })
            MotionOf([&](float t, bool reduced, bool still, std::vector<Op> &ops) {
                PelagoClock c;
                c.shown = t; c.reduced = reduced; c.still = still;
                ops = DrawI(v, honey != 0, c);
                return Screens::PelagoMoving(v, c);
            });
        // L and R: their own arrow jumps outwards, 7 px, and comes back.
        for (int step : { -1, 1 })
        {
            const std::string mine = step < 0 ? "pz_arrow_l" : "pz_arrow_r", other = step < 0 ? "pz_arrow_r" : "pz_arrow_l";
            const std::vector<Op> rest = DrawI(PelagoView::Isle, honey != 0);
            float far = 0.f;
            for (float t = 0.f; t < 0.4f; t += 1.f / 60.f)
            {
                PelagoClock c;
                c.step = step; c.stepped = t;
                const std::vector<Op> now = DrawI(PelagoView::Isle, honey != 0, c);
                const float by = (Plate(now, mine).x0 - Plate(rest, mine).x0) * (float)step;
                far = std::max(far, by);
                CHECK(by > -0.7f && Same(Plate(now, other), Plate(rest, other), 0.1f));
                if (!Screens::PelagoMoving(PelagoView::Isle, c)) CHECK(std::fabs(by) < 0.1f);
                c.reduced = true;
                CHECK(Same(Plate(DrawI(PelagoView::Isle, honey != 0, c), mine), Plate(rest, mine), 0.1f) && !Screens::PelagoMoving(PelagoView::Isle, c));
            }
            CHECK(far > 5.5f && far < 7.8f);
        }
    }
}

// --- The screens themselves ---
static void SetLook(UiStyle style, int motion)
{
    Settings st = GetSettings();
    st.uiStyle = style; st.menuMotion = (u8)motion; st.reducedMotion = motion != 0;
    SetSettings(st);
}
static std::vector<Sample> Isle(void)
{
    std::vector<Sample> s(std::begin(PelagoCaptures::IsleBottom), std::end(PelagoCaptures::IsleBottom));
    s.insert(s.end(), { { 148, 206, 255 }, { 99, 186, 255 }, { 74, 182, 255 } });
    return s;
}
static void PelagoFlow(void)
{
    const std::vector<Sample> isle = Isle(), sliding(PelagoScreenSampleCount, Sample{ 10, 90, 160 });
    std::vector<Sample> menu = sliding;
    for (int i = 0; i < 3; i++) menu[PelagoBottomSampleCount + i] = isle[PelagoBottomSampleCount + i];
    CHECK(DecodePelagoScreen(isle.data()) == PelagoView::Isle && DecodePelagoScreen(menu.data()) == PelagoView::Menu && DecodePelagoScreen(sliding.data()) == PelagoView::Other);
    for (int motion = 0; motion < 3; motion++)
    {
        SetLook(UiStyle::AlolaEdge, motion);
        std::vector<std::string> log;
        PelagoScreen screen;
        u32 now = 0xFFFFF000u;      // the clock wraps on the way
        // As SubScreens.cpp: the clock only goes on while it is drawn.
        const auto frames = [&](int n, const std::vector<Sample> &p) { for (int i = 0; i < n; i++) { now += 16; screen.Sampled(p.data(), log); if (screen.Shows()) screen.SetClock(now); } };
        const auto moving = [&] { const u32 a = screen.DrawKey(); screen.SetClock(now + 7); const u32 b = screen.DrawKey(); screen.SetClock(now); return a != b; };
        const auto shows = [&](const char *text) { return Shows(Ops([&](UI::Canvas &cv) { screen.Draw(cv); }), text); };
        screen.Begin(log);
        CHECK(!screen.Shows());
        frames(3, isle);
        CHECK(screen.Ready() && screen.Shows() && screen.Area().w == 400 && moving() == (motion < 2));
        frames(60, isle);
        CHECK(!moving() && shows("Isle") && shows("Leave") && shows("Mohn"));
        const u32 rest = screen.DrawKey();
        frames(30, isle);
        CHECK(screen.DrawKey() == rest);
        // R: the plate stays while the isles slide, its arrow jumps, and no key is taken.
        CHECK(screen.Key(ScreenKey::R, log) != nullptr);
        CHECK(!screen.Ready() && screen.Shows() && screen.CaptureKeys() == 0 && screen.Key(ScreenKey::R, log) == nullptr && moving() == (motion == 0));
        frames(40, sliding);
        screen.ActionDone(log);
        frames(10, sliding);
        CHECK(!screen.Ready() && screen.Shows() && shows("Isle"));
        frames(4, isle);
        CHECK(screen.Ready() && !moving() && screen.DrawKey() == rest);     // it never went
        // R, and no isle comes: it goes after 1.5 s.
        screen.Key(ScreenKey::L, log);
        screen.ActionDone(log);
        frames(120, sliding);
        CHECK(!screen.Shows());
        frames(200, sliding);
        CHECK(!screen.Shows());
        frames(3, isle);
        CHECK(screen.Shows() && moving() == (motion < 2));      // comes in again
        frames(60, isle);
        // Another of his menus on the way: the plate goes at once, his hint comes.
        screen.Key(ScreenKey::R, log);
        frames(1, menu);
        CHECK(!screen.Shows());
        screen.ActionDone(log);
        frames(3, menu);
        CHECK(screen.Ready() && moving() == (motion < 2));
        frames(10, menu);
        CHECK(shows("Back") && !shows("Isle"));
        // START and B: nothing stays.
        frames(60, isle);
        CHECK(screen.Key(ScreenKey::Start, log) != nullptr && !screen.Shows());
        screen.ActionDone(log);
        frames(3, isle);
        CHECK(screen.Key(ScreenKey::B, log) == &PelagoLeaveAction() && !screen.Shows());
        // Left right after L: nothing is left over at the next visit.
        screen.ActionDone(log);
        frames(3, isle);
        screen.Key(ScreenKey::L, log);
        CHECK(screen.Shows());
        screen.Begin(log);
        CHECK(!screen.Shows());
        frames(60, isle);
        const u32 edge = screen.DrawKey();
        SetLook(UiStyle::Honeycomb, motion);
        CHECK(screen.DrawKey() != edge);
    }
    // The Current look, and a host without slices: as before.
    for (int old = 0; old < 2; old++)
    {
        SetLook(old ? UiStyle::AlolaEdge : UiStyle::Current, 0);
        UI::Record::BlockForTest().hostFlags = UI::Record::HostDraws | (old ? 0u : (u32)UI::Record::HostSlices);
        std::vector<std::string> log;
        PelagoScreen screen;
        screen.Begin(log);
        for (int i = 0; i < 3; i++) screen.Sampled(isle.data(), log);
        screen.SetClock(12345);
        CHECK(screen.Area().x == PelagoArea.x && screen.Area().w == PelagoArea.w && screen.DrawKey() == (u32)PelagoView::Isle);
        for (const Op &o : Ops([&](UI::Canvas &cv) { screen.Draw(cv); })) CHECK(o.kind != Op::Slice);
        screen.Key(ScreenKey::R, log);
        CHECK(!screen.Shows());
        screen.ActionDone(log);
        for (int i = 0; i < 3; i++) screen.Sampled(menu.data(), log);
        CHECK(screen.Area().y == PelagoHintArea.y && screen.DrawKey() == (u32)PelagoView::Menu);
        UI::Record::BlockForTest().hostFlags = UI::Record::HostDraws | UI::Record::HostSlices;
    }
    SetLook(UiStyle::AlolaEdge, 0);
}
static void PlazaFlow(void)
{
    // FestivalPlazaScreen draws nothing itself: it lays the panel out for its taps.
    std::vector<std::vector<UI::Theme::PromptHit>> hits;
    std::vector<u32> keys;
    for (UiStyle style : { UiStyle::Current, UiStyle::AlolaEdge, UiStyle::Honeycomb })
    {
        SetLook(style, 0);
        FestivalPlazaScreen screen;
        CHECK(screen.Area().w == 1 && screen.Area().h == 1);
        CHECK(Ops([&](UI::Canvas &cv) { screen.Draw(cv); }).empty());
        hits.push_back(s_hits);
        keys.push_back(screen.DrawKey());
        CHECK(HitOf(UI::Theme::Button::X) && HitOf(UI::Theme::Button::Y) && HitOf(UI::Theme::Button::L) && HitOf(UI::Theme::Button::Select));
        if (style == UiStyle::Current) { CHECK(keys.back() == OnlinePlazaKey()); continue; }
        DrawP(OnlinePlazaSnapshot(), style == UiStyle::Honeycomb);
        CHECK(s_hits.size() == hits.back().size());
        for (size_t i = 0; i < s_hits.size() && i < hits.back().size(); i++)
            CHECK(s_hits[i].button == hits.back()[i].button && s_hits[i].r.x == hits.back()[i].r.x && s_hits[i].r.y == hits.back()[i].r.y && s_hits[i].r.w == hits.back()[i].r.w);
    }
    CHECK(keys[0] != keys[1] && keys[1] != keys[2]);
    SetLook(UiStyle::Current, 0);
    CHECK(!Screens::PlazaIsStyled());
    SetLook(UiStyle::AlolaEdge, 0);
    CHECK(Screens::PlazaIsStyled() && !Screens::PlazaIsHoney());
}

static void Files(const std::string &art)
{
    int missing = 0, own = 0;
    for (const std::string &s : s_slicesUsed)
    {
        bool found = false;
        for (const char *dir : { "battle-d", "battle-e", "common-d", "menu-d", "menu-e" }) found = found || std::ifstream(art + "/" + dir + "/" + s + ".png").good();
        if (!found) { missing++; std::printf("  no PNG: %s\n", s.c_str()); }
        own += s.compare(0, 3, "pz_") == 0 || s.compare(0, 6, "hc_pz_") == 0;
    }
    CHECK(missing == 0 && own == 26);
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
            for (int honey = 0; honey < 2; honey++)
            {
                const std::string at = std::string(LookName(honey)) + "/" + (font ? "game font" : "nunito") + "/" + code + "/";
                for (const Scene &s : Scenes())
                {
                    s_where = at + s.name;
                    const std::vector<Op> ops = DrawP(s.view, honey != 0);
                    screens++;
                    if (dump) Dump(dump, s_where, ops); else PlazaLayout(s, ops, honey != 0);
                }
                int n = 0;
                for (const PlazaQuitView &q : Quits())
                {
                    s_where = at + "quit-" + std::to_string(n++);
                    const std::vector<Op> ops = DrawQ(q, honey != 0);
                    screens++;
                    if (dump) Dump(dump, s_where, ops); else QuitLayout(q, ops, honey != 0);
                }
                for (PelagoView v : { PelagoView::Isle, PelagoView::Menu, PelagoView::Ask })
                {
                    s_where = at + ViewNames[(int)v];
                    const std::vector<Op> ops = DrawI(v, honey != 0);
                    screens++;
                    if (dump) Dump(dump, s_where, ops); else PelagoLayout(v, ops, honey != 0);
                }
            }
            if (!dump) Shapes();
        }
        UseLanguage("de");
        if (!dump) Motion();
    }
    UI::Design::SetGameFont(false);
    UseLanguage("en");
    if (dump)
    {
        for (int honey = 0; honey < 2; honey++)
        {
            const std::string at = std::string(LookName(honey)) + "/motion/";
            int i = 0;
            for (float t : { 0.16f, 0.26f, 0.4f }) { PlazaClock c; c.shown = t; Dump(dump, at + "plaza-" + std::to_string(i++), DrawP(Scenes()[6].view, honey != 0, c)); }
            PlazaQuitClock q;
            q.window.shown = 0.05f;
            Dump(dump, at + "quit-0", DrawQ(Quits()[1], honey != 0, q));
            q.window.shown = 99.f; q.from = 1; q.moved = 0.04f;
            Dump(dump, at + "quit-1", DrawQ(Quits()[0], honey != 0, q));
            PelagoClock c;
            c.shown = 0.18f;
            Dump(dump, at + "isle-0", DrawI(PelagoView::Isle, honey != 0, c));
            c.shown = 99.f; c.step = 1; c.stepped = 0.09f;
            Dump(dump, at + "isle-1", DrawI(PelagoView::Isle, honey != 0, c));
        }
        std::fprintf(dump, "]\n"); std::fclose(dump);
        return 0;
    }
    PelagoFlow();
    PlazaFlow();
    // The French that is in.
    UseLanguage("fr");
    CHECK(Shows(DrawI(PelagoView::Isle, true), Lang::Get("pelago.isle", "Isle")));
    UseLanguage("en");
    Files(art);
    std::printf("  layout: %d screens, %d problems; smallest text S %.0f: %s\n", screens, s_problems, s_smallest, s_smallestText.c_str());
    std::printf("  largest list: %u of %u bytes\n", (unsigned)s_most, (unsigned)(UI::Record::SlotBytes - UI::Record::SlotHeader));
    CHECK(s_problems == 0);
    // On a canvas that can't draw slices (the Current look's hosts) they do nothing.
    UI::Record::BlockForTest().hostFlags = UI::Record::HostDraws;
    CHECK(DrawP(Scenes()[4].view, false).empty() && DrawQ(Quits()[0], false).empty() && DrawI(PelagoView::Isle, false).empty());
    UI::Design::SetGameFontSource(nullptr);
    UI::PublishGameAssets(nullptr);
    std::printf("plaza_styled_test: %d checks, %d failed\n", checks, failures);
    return failures ? 1 : 0;
}
