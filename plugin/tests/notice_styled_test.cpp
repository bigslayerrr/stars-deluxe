// The small notice and the place tag in Alola Edge and Hau'oli Honeycomb (Screens/NoticeStyled.cpp), recorded
// as the host gets them. Every text the plugin shows there, both looks x both fonts x 6 languages:
//   - every text on its plate, clear of the badge or the pin and of the plate's ends; the notice and the tag apart
//   - every slice it names is in UI/SliceTable.inc and in plugin/art/ui
//   - the motion: at rest when it says so, Reduced only fades, gone at the end
//   - eight picture widths: at the real edges, on the picture, through a real UI::Layer
//
//   notice_styled_test [lang dir] [art dir] [--dump file [--aspect a]]    (--dump: as JSON, for tools/)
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
#include "Screens/OnlineBattle.hpp"
#include "Screens/NoticeStyled.hpp"
#include "Screens/XMenuGrid.hpp"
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

// --- Texts as long as the games have them ---
struct LangSet
{
    const char *code;
    const char *types[18];
    const char *name[6], *ability[3], *item[3], *move[8];
};
static const LangSet Langs[6] = {
    { "en", { "Normal", "Fighting", "Flying", "Poison", "Ground", "Rock", "Bug", "Ghost", "Steel", "Fire", "Water", "Grass", "Electric", "Psychic", "Ice", "Dragon", "Dark", "Fairy" },
      { "Crabominable", "Fletchinder", "Kommo-o", "Charjabug", "Mudsdale", "Barbaracle" }, { "Innards Out", "Queenly Majesty", "Electromorphosis" }, { "Miracle Seed", "Assault Vest", "Protective Pads" },
      { "Parabolic Charge", "Baby-Doll Eyes", "Clanging Scales", "High Jump Kick", "Dynamic Punch", "Thousand Arrows", "Moongeist Beam", "Sing" } },
    { "de", { "Normal", "Kampf", "Flug", "Gift", "Boden", "Gestein", "Käfer", "Geist", "Stahl", "Feuer", "Wasser", "Pflanze", "Elektro", "Psycho", "Eis", "Drache", "Unlicht", "Fee" },
      { "Kommandutan", "Dartignis", "Grandiras", "Akkup", "Pampross", "Thanathora" }, { "Majestät", "Königliche Majestät", "Magnetregler" }, { "Wundersaat", "Offensivweste", "Schutzpolster" },
      { "Parabolladung", "Kulleraugen", "Schuppenrasseln", "Turmkick", "Wuchtschlag", "Tausend Pfeile", "Schattenstrahl", "Gesang" } },
    { "es", { "Normal", "Lucha", "Volador", "Veneno", "Tierra", "Roca", "Bicho", "Fantasma", "Acero", "Fuego", "Agua", "Planta", "Eléctrico", "Psíquico", "Hielo", "Dragón", "Siniestro", "Hada" },
      { "Crabominable", "Fletchinder", "Kommo-o", "Charjabug", "Mudsdale", "Barbaracle" }, { "Rega Vitales", "Regia Presencia", "Humo Blanco" }, { "Semilla Milagro", "Chaleco Asalto", "Protector" },
      { "Carga Parabólica", "Ojitos Tiernos", "Fragor Escamas", "Pat. Salto Alta", "Puño Dinámico", "Mil Flechas", "Rayo Umbrío", "Canto" } },
    { "it", { "Normale", "Lotta", "Volante", "Veleno", "Terra", "Roccia", "Coleottero", "Spettro", "Acciaio", "Fuoco", "Acqua", "Erba", "Elettro", "Psico", "Ghiaccio", "Drago", "Buio", "Folletto" },
      { "Crabominable", "Fletchinder", "Kommo-o", "Charjabug", "Mudsdale", "Barbaracle" }, { "Espellinterna", "Regalità", "Fumochiaro" }, { "Miracolseme", "Corpetto assalto", "Smagliatura" },
      { "Caricaparabola", "Occhioni Teneri", "Clamorsquame", "Calcinvolo", "Dinamipugno", "Mille Frecce", "Raggio d’Ombra", "Canto" } },
    { "pt-BR", { "Normal", "Fighting", "Flying", "Poison", "Ground", "Rock", "Bug", "Ghost", "Steel", "Fire", "Water", "Grass", "Electric", "Psychic", "Ice", "Dragon", "Dark", "Fairy" },
      { "Crabominable", "Fletchinder", "Kommo-o", "Charjabug", "Mudsdale", "Barbaracle" }, { "Innards Out", "Queenly Majesty", "White Smoke" }, { "Miracle Seed", "Assault Vest", "Protective Pads" },
      { "Parabolic Charge", "Baby-Doll Eyes", "Clanging Scales", "High Jump Kick", "Dynamic Punch", "Thousand Arrows", "Moongeist Beam", "Sing" } },
    { "fr", { "Normal", "Combat", "Vol", "Poison", "Sol", "Roche", "Insecte", "Spectre", "Acier", "Feu", "Eau", "Plante", "Électrik", "Psy", "Glace", "Dragon", "Ténèbres", "Fée" },
      { "Crabominable", "Braisillon", "Ékaïser", "Chrysapile", "Bourrinos", "Golgopathe" }, { "Expuls’Organes", "Présence Royale", "Écran Fumée" }, { "Grain Miracle", "Veste de Combat", "Pare-Effet" },
      { "Parabocharge", "Regard Touchant", "Vibrécaille", "Pied Voltige", "Dynamopoing", "Myria-Flèches", "Rayon Spectral", "Berceuse" } },
};
static UI::GameAssets s_assets;
static void UseSet(const LangSet &l)
{
    UseLanguage(l.code);
    s_assets.typeNames.assign(l.types, l.types + 18);
    s_assets.moves.assign(16, UI::MoveInfo());
    s_assets.moveNames.assign(16, "");
    for (int i = 1; i <= 8; i++)
    {
        UI::MoveInfo &m = s_assets.moves[i];
        m.valid = true; m.type = (u8)((i * 5 + 1) % 18); m.category = (u8)(i % 3); m.pp = (u8)(i % 2 ? 40 : 5); m.power = (u8)(i == 8 ? 0 : 25 * i); m.accuracy = (u8)(i == 7 ? 101 : 100 - 5 * i);
        s_assets.moveNames[i] = l.move[i - 1];
    }
    s_assets.moves[1].type = 6;     // Bug: Italian's COLEOTTERO
    s_assets.moveNames[9] = "WWWWWWWWWWWWWWWW";     // 9: a name, no data
}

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
using Screens::NoticeView; using Screens::NoticeClock; using Screens::PlaceView; using Screens::PlaceClock;
struct Scene { std::string name; NoticeView notice; bool besideMenu; PlaceView place; };
static const char *LookName(bool honey) { return honey ? "honeycomb" : "edge"; }

static std::vector<Scene> Scenes(void)
{
    const NoticeKind busy = NoticeKind::Busy, done = NoticeKind::Done, problem = NoticeKind::Problem;
    const auto T = [](const char *key, const char *english) { return std::string(Lang::Get(key, english)); };
    const std::string saved = Lang::Fill(T("notice.saved", "Saved \xC2\xB7 {time}"), { { "time", "12:58 PM" } });
    const std::string notNow = T("quicksave.not_now", "Can't save here"), busyNow = T("quicksave.busy", "Can't save right now: try again in a moment"),
                      unconfirmed = T("quicksave.failed", "Save not confirmed: wait before trying again");
    const PlaceView none, one = { "Iki Town", "" }, two = { "Hau\xCA\xBBoli City", "Marina" }, longest = { "Vast Poni Canyon Entrance Way", "Altar of the Sunne and the Moone" }, under = { "Route 1", "Hau\xCA\xBBoli Outskirts" },
                    wide = { "WWWWWWWWWWWWWWWWWWWWWWWW", "WWWWWWWWWWWWWWWWWWWWWWWWWWWW" };
    std::vector<Scene> out = {
        { "saving", { T("notice.saving", "Saving..."), busy }, false, one },
        { "saved", { saved, done }, false, two },
        { "saved-beside-menu", { saved, done }, true, none },
        { "save-refused", { notNow, problem }, false, longest },
        { "save-refused-long", { busyNow, problem }, false, under },
        { "save-refused-beside-menu", { busyNow, problem }, true, none },
        { "save-failed", { unconfirmed, problem }, false, none },
        { "photo-refused", { T("notice.photo_not_now", "Photo mode can't start right now"), problem }, false, none },
        { "photo-changed", { T("notice.photo_not_now", "Photo mode can't start right now"), problem }, false, none },
        { "photo-memory", { T("notice.photo_memory", "Photo mode: not enough memory for the frozen frame"), problem }, false, none },
        { "old-3ds", { T("notice.old3ds", "Turn on New 3DS mode (Settings > System) for touch"), problem }, false, none },
        { "menu-link", { T("notice.menu_link", "The Stars Deluxe menu opens after you leave Festival Plaza"), problem }, false, none },
        { "settings-read", { T("settings.quick.file.done", "Settings read again"), done }, false, none },
        { "settings-unread", { T("settings.quick.file.failed", "Couldn't read the settings"), problem }, false, none },
        { "settings-unsaved", { T("notice.settings_unsaved", "Couldn't save your settings. Is the storage full?"), problem }, false, none },
        { "rotom", { T("notice.rotom_not_ready", "Rotom has nothing to say right now"), done }, false, none },
        { "rotom-loto", { T("notice.rotom_loto_soon", "Roto Loto is on its way"), done }, false, none },
        { "widest", { std::string(40, 'W') + " " + std::string(40, 'W'), problem }, false, wide } };
    return out;
}
static std::vector<Op> DrawN(const Scene &s, bool honey, const NoticeClock &c = NoticeClock(), const NoticeView *before = nullptr)
{
    return Ops([&](UI::Canvas &cv) { Screens::DrawNotice(cv, s.notice, before, s.besideMenu, honey, c); });
}
static std::vector<Op> DrawP(const Scene &s, bool honey, const PlaceClock &c = PlaceClock()) { return Ops([&](UI::Canvas &cv) { Screens::DrawPlace(cv, s.place, honey, c); }); }

static int s_problems = 0, s_wraps = 0;
static std::set<std::string> s_slicesUsed;
static float s_smallest = 100.f;
static std::string s_smallestText;

// The plate named so, put together from its three parts (Pen::H3).
static Box Plate(const std::vector<Op> &ops, const char *part)
{
    Box b = { 1e9f, 1e9f, -1e9f, -1e9f };
    for (const Op &o : ops)
        if (o.kind == Op::Slice && o.s.find(part) != std::string::npos)
        {
            const UI::Slices::Info *s = UI::Slices::Find(o.s.c_str());
            if (s == nullptr) continue;
            b.x0 = std::min(b.x0, o.b.x0 - s->ox); b.x1 = std::max(b.x1, o.b.x1 - (s->pngW - s->shapeW + s->ox));
            b.y0 = o.b.y0 - s->oy; b.y1 = b.y0 + s->shapeH;
        }
    return b;
}
static void Slices(const std::vector<Op> &ops)
{
    for (const Op &o : ops) if (o.kind == Op::Slice) { s_slicesUsed.insert(o.s); CHECK(UI::Slices::Find(o.s.c_str()) != nullptr); }
}
static bool Has(const Box &b) { return b.x1 > b.x0; }

static void LayoutOf(const std::string &where, const Scene &s, bool honey)
{
    const auto bad = [&](const std::string &what) { if (s_problems++ < 40) std::printf("  %s: %s\n", where.c_str(), what.c_str()); };
    const float left = UI::Design::PictureLeft(), right = UI::Design::PictureRight();
    const auto small = [&](const Op &o) { if (o.size < s_smallest) { s_smallest = o.size; s_smallestText = o.s + " (" + where + ")"; } };
    const std::vector<Op> n = DrawN(s, honey), p = DrawP(s, honey);
    Slices(n); Slices(p);
    const Box plate = Plate(n, "n_plate_"), badge = Plate(n, "n_badge_");
    if (!Has(plate) || !Has(badge)) { bad("no plate"); return; }
    const float end = s.besideMenu ? (honey ? 1048.f : 1052.f + UI::Design::Side()) : right - 48.f;
    if (std::fabs(plate.x1 - end) > 1.f || std::fabs(plate.y0 - 48.f) > 0.6f) bad("the notice isn't at its place");
    if (std::min(plate.x0, badge.x0) < left + 40.f) bad("the notice leaves the picture");
    std::vector<const Op *> lines;
    std::string whole;
    for (const Op &o : n) if (o.kind == Op::Text) { lines.push_back(&o); small(o); whole += (whole.empty() ? "" : " ") + o.s; }
    if (whole != s.notice.text) bad("not the whole text: " + whole);
    if (lines.size() == 2) s_wraps++;
    for (const Op *t : lines)
    {
        if (!In(t->b, Box{ badge.x1 + 6.f, plate.y0 + 8.f, plate.x1 - 26.f, plate.y1 - 8.f }, 1.f)) bad("\"" + t->s + "\" isn't on its plate");
        if (t->size < 28.f - 0.6f && s.name != "widest" && left < 100.f) bad("\"" + t->s + "\" got smaller");
    }
    if (lines.size() == 2 && Meet(lines[0]->b, lines[1]->b, 1.f)) bad("its lines meet");
    if (s.place.line1.empty()) { CHECK(p.empty()); return; }
    const Box top = Plate(p, honey ? "n_plate_64" : "n_plate_navy_72"), low = Plate(p, "n_place_low"), pin = Plate(p, "n_pin"), bloom = Plate(p, "f_bloom_48");
    if (!Has(top) || !Has(pin) || !Has(bloom)) { bad("no tag"); return; }
    if (std::fabs(top.x0 - left - 48.f) > 1.f || top.x1 - left > 762.f) bad("the tag isn't at its place");
    if (Has(low) != !s.place.line2.empty()) bad("second plate");
    if (Has(low) && (low.x0 < top.x0 + 30.f || low.x1 > top.x1 - 30.f)) bad("the second plate is wider");
    for (const Op &o : p)
    {
        if (o.kind != Op::Text) continue;
        small(o);
        const bool first = o.s == s.place.line1;
        const Box in = first ? Box{ pin.x1 + 6.f, top.y0 + 8.f, top.x1 - 26.f, top.y1 - 8.f } : Box{ low.x0 + 26.f, top.y1 + 2.f, low.x1 - 26.f, low.y1 - 6.f };
        if (!In(o.b, in, 1.f)) bad("\"" + o.s + "\" isn't on its plate");
        if (Meet(o.b, bloom)) bad("the flower on \"" + o.s + "\"");
    }
    if (Meet(Box{ std::min(plate.x0, badge.x0), plate.y0, plate.x1, plate.y1 }, Box{ top.x0, top.y0, bloom.x1, low.y1 > 0 ? low.y1 : top.y1 }) && s.name != "widest" && left <= 0.f) bad("the notice and the tag meet");
}

static bool SamePlaces(const std::vector<Op> &a, const std::vector<Op> &b)
{
    if (a.size() != b.size()) return false;
    for (size_t k = 0; k < a.size(); k++) if (a[k].s != b[k].s || std::fabs(a[k].b.x0 - b[k].b.x0) > 0.7f || std::fabs(a[k].b.y0 - b[k].b.y0) > 0.7f) return false;
    return true;
}
static void Motion(void)
{
    const std::vector<Scene> all = Scenes();
    for (const Scene &s : all)
        for (int honey = 0; honey < 2; honey++)
        {
            const std::vector<Op> rest = DrawN(s, honey);
            const std::vector<u8> raw = s_raw;
            const bool busy = s.notice.kind == NoticeKind::Busy;
            CHECK(Screens::NoticeMoving(s.notice, NoticeClock()) == busy);
            bool moved = false;
            for (float t = 0.f; t < 0.7f; t += 1.f / 60.f)
                for (int reduced = 0; reduced < 2; reduced++)
                {
                    // Coming in.
                    NoticeClock c;
                    c.shown = t; c.reduced = reduced;
                    std::vector<Op> a = DrawN(s, honey, c);
                    moved = moved || s_raw != raw;
                    if (!Screens::NoticeMoving(s.notice, c)) CHECK(s_raw == raw);
                    if (reduced && !a.empty()) CHECK(SamePlaces(a, rest));
                    // In another one's place: never both gone, at rest it alone.
                    c = NoticeClock(); c.reduced = reduced; c.changed = t;
                    a = DrawN(s, honey, c, &all[0].notice);
                    CHECK(!a.empty());
                    if (!Screens::NoticeMoving(s.notice, c) || (busy && t >= 0.32f)) CHECK(s_raw == raw);
                    // Going.
                    c = NoticeClock(); c.reduced = reduced; c.leaving = t;
                    a = DrawN(s, honey, c);
                    CHECK(Screens::NoticeGone(c) == !Screens::NoticeMoving(s.notice, c));
                    if (Screens::NoticeGone(c)) CHECK(a.empty());
                    if (reduced && !a.empty()) CHECK(SamePlaces(a, rest));
                }
            CHECK(moved);
            if (busy)
            {
                NoticeClock c; c.turn = 0.3f;
                const std::vector<Op> a = DrawN(s, honey, c);
                CHECK(s_raw != raw && a.size() == rest.size());
                c.reduced = true; DrawN(s, honey, c); CHECK(s_raw == raw);
            }
            if (s.place.line1.empty()) continue;
            const std::vector<Op> tag = DrawP(s, honey);
            const std::vector<u8> tagRaw = s_raw;
            CHECK(!Screens::PlaceMoving(PlaceClock()));
            for (float t = 0.f; t < 0.8f; t += 1.f / 60.f)
                for (int reduced = 0; reduced < 2; reduced++)
                {
                    PlaceClock c; c.reduced = reduced; c.shown = t;
                    std::vector<Op> a = DrawP(s, honey, c);
                    if (!Screens::PlaceMoving(c)) CHECK(s_raw == tagRaw);
                    if (reduced && a.size() == tag.size()) CHECK(SamePlaces(a, tag));
                    c = PlaceClock(); c.reduced = reduced; c.leaving = t;
                    a = DrawP(s, honey, c);
                    if (Screens::PlaceGone(c)) CHECK(a.empty());
                    if (reduced && !a.empty()) CHECK(SamePlaces(a, tag));
                }
        }
}

// Every picture, and through a real layer with the box the game gives it.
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
                LayoutOf(std::string(LookName(honey)) + "/" + s.name + "/" + std::to_string(shape), s, honey);
                const UI::Rect whole{ 0, 0, 400, 240 }, n = Screens::NoticeBox(), p = Screens::PlaceBox();
                const auto notice = [&](UI::Canvas &c) { Screens::DrawNotice(c, s.notice, nullptr, s.besideMenu, honey, NoticeClock()); };
                const auto place = [&](UI::Canvas &c) { Screens::DrawPlace(c, s.place, honey, PlaceClock()); };
                CHECK(Through(n, notice) > 60 && Through(n, notice) == Through(whole, notice));
                CHECK(Through(p, place) == Through(whole, place) && (s.place.line1.empty() || Through(p, place) > 60));
                // The host cuts at the box's top and bottom.
                for (const Op &o : DrawN(s, honey)) CHECK(o.b.y0 >= n.y * 4.5f - 1.f && o.b.y1 <= n.Bottom() * 4.5f + 1.f);
                for (const Op &o : DrawP(s, honey)) CHECK(o.b.y0 >= p.y * 4.5f - 1.f && o.b.y1 <= p.Bottom() * 4.5f + 1.f);
            }
    UI::Design::SetPictureAspect(16.f / 9.f);
}

static void Files(const std::string &art)
{
    int missing = 0;
    for (const std::string &s : s_slicesUsed)
    {
        bool found = false;
        for (const char *dir : { "common-d", "menu-d", "menu-e" }) found = found || std::ifstream(art + "/" + dir + "/" + s + ".png").good();
        if (!found) { missing++; std::printf("  no PNG: %s\n", s.c_str()); }
    }
    CHECK(missing == 0 && s_slicesUsed.size() >= 21);
    std::printf("  %d slices drawn, every PNG there\n", (int)s_slicesUsed.size());
}

// Classic (Screens/Notice.cpp): the box as NoticeOnScreen places it and its text as it draws it, the longest quick-save
// line of each language. The box stays inside its layer, at the layer's right end and beside the X menu's dock (saving
// from the menu) at every menu size, so a line too long for it is cut at its end: the dot and the first words show.
// With the game's font (Assets.cpp sets it as soon as it finds it) the line is whole away from the menu; before that
// the plain fallback font (12 px a letter) is too wide for it, and it is cut like the rest.
static std::string ClassicShown(const UI::Rect &box, const std::string &text)
{
    std::string shown;
    for (const Op &o : Ops([&](UI::Canvas &c) {
             UI::Theme::TextStyle style;
             style.size = UI::Theme::TextSize::Small;
             style.color = UI::Theme::WindowText;
             UI::Theme::DrawText(c, text, UI::Rect{ box.x + 26, box.y + 5, box.w - 34, 16 }, style);
         }))
        if (o.kind == Op::Text) shown += o.s;
    return shown;
}
// The start of `text`, whole or cut at its end with "...".
static bool StartShows(const std::string &shown, const std::string &text)
{
    if (shown == text) return true;
    const size_t cut = shown.size() >= 3 ? shown.size() - 3 : 0;
    return cut > 0 && shown.compare(cut, 3, "...") == 0 && text.compare(0, cut, shown, 0, cut) == 0;
}
static void Classic(void)
{
    const Settings keep = GetSettings();
    Settings classic = keep;
    classic.uiStyle = UiStyle::Current;
    XMenuSetDock(true);
    for (int gameFont = 0; gameFont < 2; gameFont++)
    {
        UI::SetGameFontOverride(gameFont ? &s_font : nullptr);
        CHECK(UI::Theme::UsingGameFont() == (gameFont == 1));
        for (const LangSet &l : Langs)
        {
            UseSet(l);
            std::string longest;
            UI::s32 widest = 0;
            for (const auto &k : { std::make_pair("quicksave.not_now", "Can't save here"),
                                   std::make_pair("quicksave.busy", "Can't save right now: try again in a moment"),
                                   std::make_pair("quicksave.failed", "Save not confirmed: wait before trying again") })
            {
                const std::string t = Lang::Get(k.first, k.second);
                const UI::s32 w = UI::Theme::MeasureText(t, UI::Theme::TextSize::Small);
                if (w > widest) { widest = w; longest = t; }
            }
            const char *font = gameFont ? "game font" : "fallback";
            const UI::Rect free = ClassicNoticeBox(widest, ClassicNoticeArea.Right());
            const std::string freeShown = ClassicShown(free, longest);
            if (free.x < ClassicNoticeArea.x || free.Right() != ClassicNoticeArea.Right() || !StartShows(freeShown, longest)
                || (gameFont && freeShown != longest))
                std::printf("  classic %s %s: box %d..%d, \"%s\" %d px shows \"%s\"\n", font, l.code, (int)free.x, (int)free.Right(),
                            longest.c_str(), (int)widest, freeShown.c_str());
            CHECK(free.Right() == ClassicNoticeArea.Right() && free.x >= ClassicNoticeArea.x && StartShows(freeShown, longest));
            if (gameFont) CHECK(widest <= free.w - 34 && freeShown == longest);
            for (MenuSize size : { MenuSize::Medium, MenuSize::Small, MenuSize::Minimal })
            {
                classic.menuSize = size;
                SetSettings(classic);
                const UI::s32 right = XMenuActiveArea().x - 6;
                const UI::Rect box = ClassicNoticeBox(widest, right);
                const std::string shown = ClassicShown(box, longest);
                if (box.x < ClassicNoticeArea.x || box.Right() != right || box.w - 34 < 100 || !StartShows(shown, longest))
                    std::printf("  classic %s %s %s: box %d..%d beside the menu, \"%s\" %d px shows \"%s\"\n", font, l.code,
                                MenuSizeName(size), (int)box.x, (int)box.Right(), longest.c_str(), (int)widest, shown.c_str());
                CHECK(box.x >= ClassicNoticeArea.x && box.Right() == right && box.w - 34 >= 100 && StartShows(shown, longest));
            }
        }
    }
    UI::SetGameFontOverride(nullptr);
    XMenuSetDock(false);
    SetSettings(keep);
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
    for (const LangSet &l : Langs) CHECK(LoadTable(dir, l.code));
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
        {
            for (const LangSet &l : Langs)
            {
                UseSet(l);
                for (const Scene &s : Scenes())
                    for (int honey = 0; honey < 2; honey++)
                    {
                        const std::string name = std::string(LookName(honey)) + "/" + (font ? "game font" : "nunito") + "/" + l.code + "/" + s.name;
                        if (dump)
                        {
                            std::vector<Op> ops = DrawN(s, honey), tag = DrawP(s, honey);
                            ops.insert(ops.end(), tag.begin(), tag.end());
                            Dump(dump, name, ops);
                            continue;
                        }
                        LayoutOf(name, s, honey);
                        screens++;
                    }
            }
        }
        if (dump) continue;
        UseSet(Langs[1]);
        Motion();
    }
    if (dump)
    {
        // Frames of the motion: saving to saved, and the tag.
        UI::Design::SetGameFont(false);
        UseSet(Langs[0]);
        const std::vector<Scene> all = Scenes();
        for (int honey = 0; honey < 2; honey++)
            for (int i = 0; i < 8; i++)
            {
                NoticeClock c; PlaceClock p;
                const float t = (float[]){ 0.05f, 0.12f, 0.25f, 0.45f, 0.05f, 0.1f, 0.16f, 0.26f }[i];
                c.turn = 0.2f * (float)i;
                if (i < 4) { c.shown = t; p.shown = (float[]){ 0.08f, 0.25f, 0.35f, 0.45f }[i]; } else { c.changed = t; p.leaving = (t - 0.05f) * 1.1f; }
                std::vector<Op> ops = DrawN(all[i < 4 ? 0 : 1], honey, c, &all[0].notice), tag = DrawP(all[1], honey, p);
                ops.insert(ops.end(), tag.begin(), tag.end());
                Dump(dump, std::string(LookName(honey)) + "/motion/" + std::to_string(i), ops);
            }
    }
    if (dump) { UI::Design::SetGameFont(false); std::fprintf(dump, "]\n"); std::fclose(dump); return 0; }
    UI::Design::SetGameFont(false);
    UseSet(Langs[0]);
    Shapes();
    Files(art);
    Classic();
    std::printf("  layout: %d screens, %d problems; smallest text S %.0f: %s\n", screens, s_problems, s_smallest, s_smallestText.c_str());
    CHECK(s_problems == 0 && s_wraps > 10);
    UI::Design::SetGameFontSource(nullptr);
    UI::PublishGameAssets(nullptr);
    std::printf("notice_styled_test: %d checks, %d failed\n", checks, failures);
    return failures ? 1 : 0;
}
