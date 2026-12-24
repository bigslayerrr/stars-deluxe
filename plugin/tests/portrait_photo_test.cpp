// Taking the Trainer Passport's photo in Alola Edge and Hau'oli Honeycomb (Screens/PortraitPhotoStyled.cpp),
// recorded as the host gets it, and the Passport's photo among the game's panes (PhotoPanes.hpp). Both looks x both fonts x 6 languages:
//   - both steps, the question with either answer, the note: every piece where the spec has it, every text in its place
//   - nothing of ours on the photo's frame (up to x 1500), at every picture width; its layer takes all of it
//   - which step it is, by the game's lines in every language and never by English words
//   - a tap on each button, beside it and between two; the hints take none
//   - the photo's pane moves with all it holds, what lies on it goes away, and nothing piles up over the frames
//
//   portrait_photo_test [lang dir] [art dir] [--dump file [--aspect a]]    (--dump: as JSON, for tools/)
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
#include "PhotoPanes.hpp"
#include "Screens/PortraitPhotoStyled.hpp"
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
using namespace OneScreen::Screens;
struct Scene { std::string name; PhotoView v; };
static const char *LookName(bool honey) { return honey ? "honeycomb" : "edge"; }

// Our own words, as long as the game's longest.
static std::vector<std::string> GameWords(const std::string &code)
{
    if (code == "de") return { "Foto knipsen", "Ausl\xC3\xB6sen", "L/R: Figur drehen   Y: Zoom und noch viel mehr", "Schiebepad: Bild bewegen   Y/X: Zoom, alles", "M\xC3\xB6" "chtest du das geschossene\nFoto speichern?", "Ja", "Nein", "Das Foto wurde gespeichert!" };
    if (code == "es") return { "Hacer una foto", "Sacar la foto ya", "L/R: girar al personaje   Y: acercar la imagen", "Mover: mover la imagen   Y/X: acercar, alejar", "\xC2\xBFQuieres guardar la foto que\nacabas de hacer?", "S\xC3\xAD", "No", "\xC2\xA1Se ha guardado la foto en la ficha!" };
    if (code == "fr") return { "Prendre la photo", "Prendre la photo", "L/R\xC2\xA0: tourner le personnage   Y\xC2\xA0: zoomer un peu", "Pad\xC2\xA0: d\xC3\xA9placer la photo   Y/X\xC2\xA0: zoomer un peu", "Voulez-vous enregistrer la photo que\nvous venez de prendre\xC2\xA0?", "Oui", "Non", "La photo a bien \xC3\xA9t\xC3\xA9 enregistr\xC3\xA9" "e\xC2\xA0!" };
    return { "Pose", "Snap it", "L/R: turn round    Y: closer and further away", "Pad: move the picture    Y/X: closer and away", "Do you want to keep the\npicture you just took?", "Yes", "No", "The picture is kept!" };
}
static PhotoView At(const std::string &code, size_t button, const std::vector<std::string> &answers = {}, int cursor = -1)
{
    const std::vector<std::string> lines = GameWords(code);
    std::vector<std::string> shown = { lines[button] };
    if (button < 2) shown.push_back(lines[button + 2]);
    return PhotoViewOf(shown, lines, answers, cursor);
}
static std::vector<Scene> Scenes(const std::string &code)
{
    const std::vector<std::string> l = GameWords(code), yn = { l[5], l[6] };
    return { { "pose", At(code, 0) }, { "aim", At(code, 1) }, { "yes", At(code, 4, yn, 0) }, { "no", At(code, 4, yn, 1) }, { "saved", At(code, 7) } };
}
static std::vector<Op> Draw(const PhotoView &v, bool honey, const PhotoClock &c = PhotoClock(), const PhotoView &was = PhotoView())
{
    return Ops([&](UI::Canvas &cv) { DrawPhoto(cv, v, was, honey, c); });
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


static UI::Surface Frame(void)
{
    static std::vector<u8> pixels(400 * 240 * 3, 0);
    return UI::Surface{ pixels.data(), 3, 400 * 3, UI::PixelFormat::BGR8, 400, 240 };
}
static void LayoutOf(const std::string &where, const PhotoView &v, bool honey)
{
    const std::vector<Op> ops = Draw(v, honey);
    const auto bad = [&](const std::string &what) { if (s_problems++ < 40) std::printf("  %s: %s\n", where.c_str(), what.c_str()); };
    const std::string own = honey ? "hc_" : "";
    for (const Op &o : ops)
    {
        if (o.kind == Op::Slice) { s_slicesUsed.insert(o.s); CHECK(UI::Slices::Find(o.s.c_str()) != nullptr); }
        CHECK(o.b.x0 >= 1500.f && o.b.x1 <= 1921.f);
    }
    struct Place { const char *what; Box b; int texts, most; };
    std::vector<Place> places;
    const bool pose = v.step == PhotoStep::Pose, aim = v.step == PhotoStep::Aim;
    if (pose || aim)
    {
        CHECK(Stands(ops, own + "b_party_gold", At(1512.f, 806.f, 372.f, 108.f), 3));
        CHECK(Stands(ops, own + "f_title", At(1810.f, 728.f, 110.f, 110.f)));
        CHECK(Count(ops, "chip_46") == (aim ? 12 : 9));
        for (float y : { aim ? 612.f : 732.f, 672.f, aim ? 732.f : 672.f, 950.f }) places.push_back({ "chip", At(1562.f, y, 260.f, 46.f), 0, 1 });
        if (!aim) places.erase(places.begin() + 2);
        places.push_back({ "big", At(1610.f, 820.f, 231.f, 80.f), 0, 1 });
        // Move's key: four triangles on a white circle of 32.
        int three = 0;
        for (const Op &o : ops) three += o.kind == Op::Path && o.xy.size() == 6 && In(o.b, At(1520.f, 739.f, 32.f, 32.f));
        CHECK(three == (aim ? 4 : 0));
        // L and R, Y (and X), B, A: what is on the hints. Only A's and B's count for taps, by PhotoTapAt.
        CHECK(s_hits.size() == (aim ? 5u : 4u));
    }
    else if (v.step == PhotoStep::Ask)
    {
        const std::string panel = own + "bl_talk_list_5";
        CHECK(Stands(ops, panel, At(1512.f, 474.f, 372.f, 426.f), honey ? 3 : 2));
        CHECK(Stands(ops, own + "f_title", At(1810.f, 396.f, 110.f, 110.f)));
        CHECK(Stands(ops, own + "bl_talk_row_sel", At(1538.f, v.cursor == 0 ? 700.f : 780.f, 320.f, 66.f), 3));
        CHECK(Stands(ops, own + "bl_talk_row", At(1538.f, v.cursor == 0 ? 780.f : 700.f, 320.f, 66.f), 3));
        places = { { "question", At(1540.f, 512.f, 317.f, 146.f), 0, 3 }, { "yes", At(1578.f, 706.f, 241.f, 54.f), 0, 1 }, { "no", At(1578.f, 786.f, 241.f, 54.f), 0, 1 } };
        CHECK(s_hits.empty());
    }
    else
    {
        CHECK(Stands(ops, own + "bl_talk_list_1", At(1512.f, 776.f, 372.f, 122.f), honey ? 3 : 2) && Stands(ops, own + "f_title", At(1810.f, 698.f, 110.f, 110.f)));
        places = { { "note", At(1540.f, 788.f, 317.f, 98.f), 0, 2 } };
        CHECK(s_hits.empty());
    }
    std::vector<const Op *> texts;
    for (const Op &t : ops)
    {
        if (t.kind != Op::Text) continue;
        texts.push_back(&t);
        // The buttons' own letters aside.
        if (t.s.size() > 1 && t.size < s_smallest) { s_smallest = t.size; s_smallestText = t.s + " (" + where + ")"; }
        CHECK(t.s.find('\n') == std::string::npos);
        bool in = false;
        for (Place &p : places) if (In(t.b, p.b)) { p.texts++; in = true; break; }
        if (!in && t.s.size() > 1) bad("\"" + t.s + "\" outside its place");
    }
    for (const Place &p : places) if (p.texts < 1 || p.texts > p.most) bad(std::string(p.what) + ": " + std::to_string(p.texts) + " texts");
    for (size_t i = 0; i < texts.size(); i++)
        for (size_t j = i + 1; j < texts.size(); j++) if (Meet(texts[i]->b, texts[j]->b, 1.5f)) bad("\"" + texts[i]->s + "\" on \"" + texts[j]->s + "\"");
    // The words stay clear of the flower (20 px of its box are shadow and one leaf's tip at the far right).
    for (size_t i = 0; i < ops.size(); i++)
        if (ops[i].kind == Op::Slice && ops[i].s == own + "f_title")
            for (const Op *t : texts) if (Meet(Box{ ops[i].b.x0, ops[i].b.y0, ops[i].b.x1, ops[i].b.y1 - 20.f }, t->b, 0.f)) bad("\"" + t->s + "\" on the flower");
}

// --- Which step ---
static void Steps(void)
{
    for (const char *code : { "en", "de", "es", "fr" })
    {
        const std::vector<std::string> l = GameWords(code), yn = { l[5], l[6] };
        const auto step = [&](const std::vector<std::string> &shown, const std::vector<std::string> &answers = {}, int cursor = -1) { return PhotoViewOf(shown, l, answers, cursor).step; };
        CHECK(step({ l[0], l[2] }) == PhotoStep::Pose && step({ l[3], "Rotom", l[1] }) == PhotoStep::Aim);     // French: both buttons say the same
        CHECK(step({ l[2].substr(0, 38) }) == PhotoStep::Pose);
        CHECK(step({ l[4], l[1], l[3] }, yn, 0) == PhotoStep::Ask);
        CHECK(step({ l[7], l[4] }, yn, 0) == PhotoStep::Saved);
        // A question whose answers can't be read is none: the corner window has them.
        CHECK(step({ l[4], l[1] }) == PhotoStep::None && step({ l[4] }, yn, -1) == PhotoStep::None && step({ l[4] }, { l[5] }, 0) == PhotoStep::None);
        CHECK(step({ l[4] }, { "Buy", "Sell" }, 0) == PhotoStep::None);
        CHECK(step({}) == PhotoStep::None && step({ "Pose for me" }) == PhotoStep::None);
        CHECK(PhotoViewOf({ l[0] }, {}, {}, -1).step == PhotoStep::None);
        const PhotoView v = PhotoViewOf({ l[4] }, l, yn, 1);
        CHECK(v.cursor == 1 && v.yes == l[5] && v.no == l[6] && v.text.find('\n') == std::string::npos);
        // The game breaks its lines elsewhere, and writes a button as a picture.
        std::string broken = l[2];
        broken.replace(broken.find(' '), 1, "\n\xEE\x80\x80");
        CHECK(step({ broken }) == PhotoStep::Pose);
    }
    // A visit: the view holds through a gap, then goes; much later the corner window comes back, and leaves again.
    PhotoVisit visit;
    visit.Begin();
    const PhotoView pose = At("en", 0), none;
    for (int i = 0; i < 30; i++) visit.Frame(none);
    CHECK(!visit.EverRead() && !visit.NeedsWindow() && visit.View() == none);
    visit.Frame(pose);
    CHECK(visit.EverRead() && visit.View() == pose);
    for (int i = 0; i < PhotoVisit::Hold; i++) visit.Frame(none);
    CHECK(visit.View() == pose);
    visit.Frame(none);
    CHECK(visit.View() == none && !visit.NeedsWindow());
    for (int i = 0; i < 1000; i++) visit.Frame(none);
    CHECK(visit.NeedsWindow());
    visit.Frame(pose);
    CHECK(!visit.NeedsWindow() && visit.View() == pose);
    visit.Begin();
    CHECK(!visit.EverRead() && visit.View() == none);
}

// --- Widths and taps ---
static void Widths(void)
{
    const std::vector<Scene> scenes = Scenes("es");
    for (float shape : { 4.f / 3.f, 1.6f, 5.f / 3.f, 16.f / 9.f, 2.f, 21.f / 9.f, 32.f / 9.f })
    {
        UI::Design::SetPictureAspect(shape);
        CHECK(PhotoStripFits() == (shape > 1.5f));
        if (!PhotoStripFits()) continue;
        for (const Scene &s : scenes)
            for (int honey = 0; honey < 2; honey++)
            {
                const std::vector<Op> ops = Draw(s.v, honey != 0);
                const std::vector<u8> bytes = s_raw;
                for (const Op &o : ops) CHECK(o.b.x0 >= 1500.f && o.b.x1 <= UI::Design::PictureRight() + 1.f);
                const UI::Rect box = PhotoBox();
                const auto through = [&](const UI::Rect &area) {
                    UI::Layer layer;
                    if (!layer.Setup(Frame(), area, 0, nullptr, 0)) return 0u;
                    UI::Canvas canvas = layer.Begin();
                    const int slot = canvas.RecordSlot();
                    if (slot >= 0) DrawPhoto(canvas, s.v, PhotoView(), honey != 0);
                    const u32 used = slot >= 0 ? (u32)UI::Record::BlockForTest().slot[slot].used : 0u;
                    layer.Hide();
                    return used;
                };
                const u32 mine = through(box);
                CHECK(mine >= bytes.size() && mine == through(UI::Rect{ 0, 0, 400, 240 }));
                for (const Op &o : ops) CHECK(o.b.y0 >= (float)box.y * 4.5f - 1.f && o.b.y1 <= (float)box.Bottom() * 4.5f + 1.f && (o.b.x0 - 60.f) / 4.5f >= (float)box.x - 1.f);
                // Taps, where the pieces are drawn.
                const auto tap = [&](float x, float y) { return PhotoTapAt(s.v, (x - 60.f) / 4.5f, y / 4.5f); };
                const auto none = [&](float x, float y) { const PhotoTap t = tap(x, y); return !t.button && t.answer < 0; };
                CHECK(none(960.f, 540.f) && none(1450.f, 860.f) && none(20.f, 1000.f));
                const bool strip = s.v.step == PhotoStep::Pose || s.v.step == PhotoStep::Aim;
                for (size_t i = 0; i < ops.size(); i++)
                {
                    const Op &o = ops[i];
                    if (o.kind != Op::Text) continue;
                    const float x = (o.b.x0 + o.b.x1) / 2.f, y = (o.b.y0 + o.b.y1) / 2.f;
                    const PhotoTap t = tap(x, y);
                    if (strip && o.s == s.v.text) CHECK(t.button && t.key == UI::Theme::Button::A);
                    if (strip && o.s == "Atr\xC3\xA1s") CHECK(t.button && t.key == UI::Theme::Button::B);
                    if (strip && (o.s == "Zoom" || o.s == "Mover")) CHECK(none(x, y));
                    if (s.v.step == PhotoStep::Ask) CHECK(t.answer == (o.s == s.v.yes ? 0 : o.s == s.v.no ? 1 : -1) && !t.button);
                    if (s.v.step == PhotoStep::Saved) CHECK(none(x, y));
                }
            }
    }
    UI::Design::SetPictureAspect(16.f / 9.f);
    // The reach: 8 px, and between the answers the nearer one.
    const auto at = [](const PhotoView &v, float x, float y) { return PhotoTapAt(v, (x - 60.f) / 4.5f, y / 4.5f); };
    CHECK(at(scenes[0].v, 1505.f, 800.f).button && !at(scenes[0].v, 1502.f, 860.f).button && !at(scenes[0].v, 1700.f, 795.f).button);
    CHECK(at(scenes[2].v, 1698.f, 772.f).answer == 0 && at(scenes[2].v, 1698.f, 774.f).answer == 1 && at(scenes[2].v, 1698.f, 690.f).answer < 0);
}

// --- Motion ---
static void Motion(void)
{
    const std::vector<Scene> s = Scenes("en");
    u32 most = 0;
    for (int honey = 0; honey < 2; honey++)
        for (size_t a = 0; a <= s.size(); a++)
            for (size_t b = 0; b <= s.size(); b++)
            {
                const PhotoView was = a < s.size() ? s[a].v : PhotoView(), now = b < s.size() ? s[b].v : PhotoView();
                Draw(now, honey != 0);
                const std::vector<u8> rest = s_raw;
                const bool steps = a < 2 && b < 2 && a != b;
                bool changed = false;
                for (float t = 0.f; t < 0.4f; t += 1.f / 60.f)
                {
                    PhotoClock c;
                    (steps ? c.stepped : c.shown) = t;
                    const std::vector<Op> ops = Draw(now, honey != 0, c, was);
                    most = std::max(most, s_lastUsed);
                    changed = changed || s_raw != rest;
                    if (!PhotoMoving(c)) CHECK(s_raw == rest);
                    // From step to step the button is there all the time.
                    if (steps) for (const Op &o : ops) if (o.kind == Op::Slice && o.s.find("b_party_gold") != std::string::npos) CHECK(o.alpha == 255);
                }
                CHECK(changed || now == was || (a >= s.size() && b >= s.size()) || was.step == now.step);
            }
    std::printf("  largest list: %u of %u bytes\n", (unsigned)most, (unsigned)(UI::Record::SlotBytes - UI::Record::SlotHeader));
}

// --- The Passport's photo among the game's panes ---
struct Panes
{
    std::vector<u8> bytes = std::vector<u8>(0x100, 0);     // address 0: no pane
    u32 Word(uintptr_t at) const { u32 v; std::memcpy(&v, &bytes[at], 4); return v; }
    u8 Byte(uintptr_t at) const { return bytes[at]; }
    float &Number(uintptr_t at) { return *reinterpret_cast<float *>(&bytes[at]); }
    const char *Name(uintptr_t pane) const { return reinterpret_cast<const char *>(&bytes[pane + 0x80]); }
    void Set(uintptr_t at, u32 v) { std::memcpy(&bytes[at], &v, 4); }
    struct Local { u32 pane; float x, y; };
    std::vector<Local> local;
    // The last child of `parent`; its place is the parent's plus (x, y).
    u32 Add(u32 parent, const char *name, float x, float y, float w, float h, u8 anchor = 0)
    {
        const u32 at = (u32)bytes.size();
        bytes.resize(at + 0x100, 0);
        Set(at + 0xC, parent);
        Set(at + 0x14, at + 0x14); Set(at + 0x18, at + 0x14);
        Number(at + 0x3C) = w; Number(at + 0x40) = h;
        Number(at + 0x48) = Number(at + 0x5C) = 1.f;
        bytes[at + 0x44] = 1; bytes[at + 0x46] = 255; bytes[at + 0x47] = anchor;
        std::strcpy((char *)&bytes[at + 0x80], name);
        if (parent != 0)
        {
            const u32 last = Word(parent + 0x18);           // a node: the pane + 4
            Set(at + 4, parent + 0x14); Set(at + 8, last);
            Set(last, at + 4); Set(parent + 0x18, at + 4);
        }
        local.push_back({ at, x, y });
        return at;
    }
    // As the game works them out, every frame.
    void Place(void)
    {
        for (const Local &l : local)
        {
            const u32 up = Word(l.pane + 0xC);
            Number(l.pane + 0x54) = l.x + (up ? Number(up + 0x54) : 0.f);
            Number(l.pane + 0x64) = l.y + (up ? Number(up + 0x64) : 0.f);
        }
    }
    bool At(u32 pane, float x, float y) { return std::fabs(Number(pane + 0x54) - x) < 0.01f && std::fabs(Number(pane + 0x64) - y) < 0.01f; }
};
static void PhotoAmongPanes(void)
{
    Panes m;
    const u32 root = m.Add(0, "RootPane", 0.f, 0.f, 400.f, 240.f);
    const u32 under = m.Add(root, "TextUnder", -130.f, 45.f, 60.f, 20.f);
    const u32 group = m.Add(root, "Null_Player", -100.f, 0.f, 10.f, 10.f);
    const u32 photo = m.Add(group, "PlayerPhoto", -52.f, 72.f, 62.f, 62.f);
    const u32 inside = m.Add(photo, "PhotoPart", 3.f, -4.f, 20.f, 20.f);
    const u32 frame = m.Add(group, "Window_Player_Frame", -52.f, 72.f, 68.f, 68.f);
    const u32 text = m.Add(root, "TextLong", -190.f, 40.f, 60.f, 20.f, 1);          // begins at its left, reaches in
    const u32 clear = m.Add(root, "TextRight", -100.f, 40.f, 60.f, 20.f, 1);        // begins right of the window
    const u32 fade = m.Add(root, "Fade", 0.f, 0.f, 400.f, 240.f);
    const u32 timer = m.Add(root, "Timer_pos", 0.f, 0.f, 10.f, 10.f);
    const u32 wheel = m.Add(timer, "Pict_Timer", 0.f, 0.f, 10.f, 10.f);
    m.bytes[wheel + 0x44] = 0;                                          // the game's Timer_pos is always shown: only a place
    m.Place();
    PhotoPanes::Found f = PhotoPanes::Look(m, root, false, 0.f, 0.f);
    CHECK(f.photo && !f.waits && m.At(photo, -152.f, 72.f));            // only looked
    for (int i = 0; i < 50; i++)                                        // nothing piles up
    {
        m.Place();
        f = PhotoPanes::Look(m, root, true, -133.33f, 46.67f);
        CHECK(f.photo && m.At(photo, -133.33f, 46.67f) && m.At(inside, -130.33f, 42.67f));
        CHECK(m.At(under, -130.f, 45.f) && m.At(clear, -100.f, 40.f) && m.At(fade, 0.f, 0.f) && m.At(group, -100.f, 0.f));
        CHECK(m.Number(frame + 0x54) > 1000.f && m.Number(text + 0x54) > 1000.f);
    }
    // Loading, hidden with its group, no photo at all.
    m.bytes[wheel + 0x44] = 1; m.Place();
    f = PhotoPanes::Look(m, root, true, 0.f, 0.f);
    CHECK(f.photo && f.waits);
    m.bytes[group + 0x44] = 0; m.Place();
    f = PhotoPanes::Look(m, root, true, 0.f, 0.f);
    CHECK(!f.photo && m.At(photo, -152.f, 72.f));
    // Another layout of the page: its texts there go, the rest stays.
    Panes n;
    const u32 top = n.Add(0, "RootPane", 0.f, 0.f, 400.f, 240.f), a = n.Add(top, "Text_ID", -130.f, 45.f, 60.f, 20.f), b = n.Add(top, "Pict", -130.f, 45.f, 60.f, 20.f);
    n.Place();
    f = PhotoPanes::Look(n, top, true, -133.33f, 46.67f);
    CHECK(!f.photo && !f.waits && n.Number(a + 0x54) > 1000.f && n.At(b, -130.f, 45.f));
    // A broken tree is left alone.
    m.bytes[group + 0x44] = 1; m.Place();
    m.Set(text + 4, frame + 4);
    f = PhotoPanes::Look(m, root, true, 0.f, 0.f);
    CHECK(!f.photo && m.At(photo, -152.f, 72.f) && m.At(frame, -152.f, 72.f));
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
    CHECK(missing == 0 && s_slicesUsed.size() >= 15);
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
            for (const Scene &s : Scenes(code))
                for (int honey = 0; honey < 2; honey++)
                {
                    const std::string name = std::string(LookName(honey)) + "/" + (font ? "game font" : "nunito") + "/" + code + "/" + s.name;
                    screens++;
                    if (dump) Dump(dump, name, Draw(s.v, honey != 0));
                    else LayoutOf(name, s.v, honey != 0);
                }
        }
        UseLanguage("de");
        if (dump) continue;
        Motion();
    }
    UI::Design::SetGameFont(false);
    if (dump) { std::fprintf(dump, "]\n"); std::fclose(dump); return 0; }
    UseLanguage("es");
    Steps();
    Widths();
    PhotoAmongPanes();
    Files(art);
    std::printf("  layout: %d screens, %d problems; smallest text S %.0f: %s\n", screens, s_problems, s_smallest, s_smallestText.c_str());
    CHECK(s_problems == 0);
    // On a canvas that can't draw slices (the Current look's hosts) it does nothing.
    UI::Record::BlockForTest().hostFlags = UI::Record::HostDraws;
    CHECK(Draw(Scenes("en")[0].v, false).empty());
    UI::Design::SetGameFontSource(nullptr);
    UI::PublishGameAssets(nullptr);
    std::printf("portrait_photo_test: %d checks, %d failed\n", checks, failures);
    return failures ? 1 : 0;
}
