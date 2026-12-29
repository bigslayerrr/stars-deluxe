// The title menu in Alola Edge and Hau'oli Honeycomb (Screens/TitleStyled.cpp), recorded as the host
// gets it. Both looks x both fonts x 6 languages:
//   - the cursor on each of the three, a save without a Pokedex, no save, a missing entry, long names; exactly one is
//     chosen; every text in its place, none on another
//   - every slice it names is in UI/SliceTable.inc and in plugin/art/ui
//   - the motion: at rest when it says so, Reduced only fades, Off runs nothing; the cursor crosses over in 0.12 s
//   - eight widths, 4:3 to 32:9: always the same place, a real UI::Layer takes its box, nothing near the picture's foot
//   - taps: the card and the plates (4 px round them), the hints
//
//   title_styled_test [lang dir] [art dir] [--dump file [--aspect a]]    (--dump: as JSON, for tools/)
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
#include "Screens/TitleStyled.hpp"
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
using Screens::TitleClock; using Screens::TitleView;
struct Scene { const char *name; int cursor; const char *player, *place, *dex, *time; bool gift, cup; };
static const Scene Scenes[] = {
    { "card", 0, "Lana", nullptr, "214", "38:05", true, true },
    { "gift", 1, "Lana", nullptr, "214", "38:05", true, true },
    { "cup", 2, "Lana", nullptr, "214", "38:05", true, true },
    { "no-dex", 0, "Lana", nullptr, "", "0:12", true, true },
    { "long", 0, "WWWWWWWWWWWW", "Wellenreiter-Verleih am Hafen von Hauholi", "807", "999:59", true, true },
    { "long-gift", 1, "Maximiliane\u00c4", "Laboratoire de recherche sur les Pok\u00e9mon", "807", "999:59", true, true },
    { "no-save", 0, "", "", "", "0:00", true, true },
    { "no-gift", 2, "Lana", nullptr, "214", "38:05", false, true },
    { "no-entries", 0, "Lana", nullptr, "214", "38:05", false, false },
    { "cursor-on-nothing", 1, "Lana", nullptr, "214", "38:05", false, true },
};
// The game's own words, in its language (it has no Portuguese).
struct Words { const char *lang, *proceed, *dex, *time, *gift, *cup, *place; };
static const Words AllWords[] = {
    { "en", "Continue", "Pok\u00e9dex", "Play Time", "Mystery Gift", "Live Competition", "Hau'oli City" },
    { "de", "Weiter", "Pok\u00e9dex", "Spielzeit", "Geheimgeschehen", "Live-Wettbewerb", "Hauholi City" },
    { "es", "Continuar", "Pok\u00e9dex", "Tiempo de juego", "Regalo misterioso", "Competici\u00f3n en directo", "Ciudad Hauoli" },
    { "it", "Continua", "Pok\u00e9dex", "Tempo di gioco", "Dono Segreto", "Competizione live", "Hau'oli" },
    { "pt-BR", "Continue", "Pok\u00e9dex", "Play Time", "Mystery Gift", "Live Competition", "Hau'oli City" },
    { "fr", "Continuer", "Pok\u00e9dex", "Temps de jeu", "Cadeau Myst\u00e8re", "Comp\u00e9tition en direct", "Ekaeka" },
};
static TitleView ViewOf(const Scene &s, const Words &w)
{
    TitleView v;
    v.proceed = w.proceed; v.player = s.player; v.place = s.place != nullptr ? s.place : w.place;
    v.dexLabel = w.dex; v.dex = s.dex; v.timeLabel = w.time; v.time = s.time;
    if (s.gift) v.entries[0] = w.gift;
    if (s.cup) v.entries[1] = w.cup;
    v.cursor = s.cursor;
    return v;
}
static const char *LookName(bool honey) { return honey ? "honeycomb" : "edge"; }
static std::vector<Op> Draw(const TitleView &v, bool honey, const TitleClock &c = TitleClock())
{
    return Ops([&](UI::Canvas &canvas) { Screens::DrawTitleMenu(canvas, v, honey, c); });
}
static Box Shape(const Op &o)
{
    const UI::Slices::Info *s = UI::Slices::Find(o.s.c_str());
    if (s == nullptr) return o.b;
    const float kx = (o.b.x1 - o.b.x0) / s->pngW, ky = (o.b.y1 - o.b.y0) / s->pngH;
    const float x = o.b.x0 - s->ox * kx, y = o.b.y0 - s->oy * ky;
    return Box{ x, y, x + s->shapeW * kx, y + s->shapeH * ky };
}
static bool Near(const Box &a, float x, float y, float w, float h) { return std::fabs(a.x0 - x) < 0.6f && std::fabs(a.y0 - y) < 0.6f && std::fabs(a.x1 - x - w) < 0.6f && std::fabs(a.y1 - y - h) < 0.6f; }

static void Layout(const std::string &where, const TitleView &v, const std::vector<Op> &ops, bool honey)
{
    const auto bad = [&](const std::string &what) { if (s_problems++ < 40) std::printf("  %s: %s\n", where.c_str(), what.c_str()); };
    const bool save = !v.player.empty();
    const float ex = honey ? 640.f : 648.f, ew = honey ? 640.f : 624.f;
    std::vector<Box> entries;
    int chosen = 0, cards = 0, gold = 0;
    for (const Op &o : ops)
    {
        CHECK(o.kind != Op::Image);
        if (o.kind != Op::Slice) continue;
        s_slicesUsed.insert(o.s);
        CHECK(UI::Slices::Find(o.s.c_str()) != nullptr);
        for (const char *own : { "t_card_", "t_row_", "t_view_", "f_corner", "p_opt_", "bl_talk_" })     // drawn once per look
            if (o.s.find(own) != std::string::npos) CHECK((o.s.compare(0, 3, "hc_") == 0) == honey);
        const bool sel = o.s.find("gold_sel") != std::string::npos || o.s.find("card_1180x300_sel") != std::string::npos;
        chosen += sel;
        if (o.s.find("t_card_") != std::string::npos) { cards++; if (!Near(Shape(o), 370.f, 372.f, 1180.f, 300.f)) bad("the card's place"); }
        if (o.s.find("t_row_") != std::string::npos || o.s.find("_gold_sel") != std::string::npos)
        {
            entries.push_back(Shape(o));
            gold += sel;
            const float y = (save ? 726.f : 560.f) + 102.f * ((float)entries.size() - 1.f);
            if (!Near(Shape(o), ex, y, ew, 84.f)) bad("an entry's place");
        }
    }
    CHECK(cards == (save ? 1 : 0) && (int)entries.size() == !v.entries[0].empty() + !v.entries[1].empty());
    // Gold only what the game's cursor stands on, or nothing.
    CHECK(chosen == (Screens::TitleChosen(v) >= 0) && gold == (Screens::TitleChosen(v) > 0));
    std::vector<Box> texts;
    int hints = 0;
    for (const Op &t : ops)
    {
        if (t.kind != Op::Text) continue;
        texts.push_back(t.b);
        if (t.size < s_smallest) { s_smallest = t.size; s_smallestText = t.s + " (" + where + ")"; }
        const auto in = [&](const char *what, const Box &room) { if (!In(t.b, room, 1.f)) bad(std::string(what) + " \"" + t.s + "\" outside its room"); };
        if (t.s == v.proceed) in("the tag", Box{ 676.f + 40.f, 340.f, 1440.f, 406.f });
        else if (save && t.s == v.player) in("the name", Box{ 696.f, 420.f, 1076.f, 536.f });
        else if (save && t.s == v.place) in("the place", Box{ 744.f, 536.f, 1094.f, 590.f });
        else if (save && t.s == v.time) in("the time", Box{ 1146.f, v.dex.empty() ? 490.f : 536.f, 1474.f, v.dex.empty() ? 566.f : 612.f });
        else if (save && t.s == v.dex) in("the count", Box{ 1146.f, 444.f, 1474.f, 520.f });
        else if (save && t.s == UI::Theme::Upper(v.dexLabel)) in("a label", Box{ 1146.f, 444.f, 1440.f, 520.f });
        else if (save && t.s == UI::Theme::Upper(v.timeLabel)) in("a label", Box{ 1146.f, v.dex.empty() ? 490.f : 536.f, 1440.f, v.dex.empty() ? 566.f : 612.f });
        else if (t.s == v.entries[0] || t.s == v.entries[1])
        {
            const int n = t.s == v.entries[0] || v.entries[0].empty() ? 0 : 1;
            const Box &e = entries[n];
            in("an entry", Box{ e.x0 + 104.f, e.y0 + 4.f, e.x1 - 40.f, e.y1 });
        }
        else { hints++; if (t.b.y0 < (save ? 942.f : 780.f) || t.b.y1 > (save ? 988.f : 826.f) || t.b.x0 < 700.f || t.b.x1 > 1220.f) bad("a hint \"" + t.s + "\""); }
        if (t.size < 12.9f) bad("\"" + t.s + "\" too small");
    }
    for (size_t i = 0; i < texts.size(); i++)
        for (size_t j = i + 1; j < texts.size(); j++)
            if (Meet(texts[i], texts[j])) bad("two texts on each other");
    CHECK(hints == 2 + (int)std::count_if(ops.begin(), ops.end(), [](const Op &o) { return o.kind == Op::Text && (o.s == "A" || o.s == "B"); }));
    CHECK(s_hits.size() == 2 && s_hits[0].button == UI::Theme::Button::A && s_hits[1].button == UI::Theme::Button::B);
    // The two hints stand in the middle together.
    if (s_hits.size() == 2) CHECK(std::abs(s_hits[0].r.x + s_hits[1].r.Right() - 400) <= 2);
}

static void Motion(void)
{
    for (int honey = 0; honey < 2; honey++)
        for (const Scene &s : Scenes)
        {
            const TitleView v = ViewOf(s, AllWords[1]);
            const std::vector<Op> end = Draw(v, honey != 0);
            const auto placed = [&](const std::vector<Op> &now) {
                for (const Op &o : now)
                {
                    if (o.kind != Op::Slice && o.kind != Op::Text) continue;
                    bool same = false;
                    for (const Op &e : end) same = same || (e.kind == o.kind && e.s == o.s && std::fabs(e.b.x0 - o.b.x0) < 0.01f && std::fabs(e.b.y0 - o.b.y0) < 0.01f);
                    if (!same) return false;
                }
                return true;
            };
            for (int motion = 0; motion < 3; motion++)
            {
                TitleClock c;
                c.reduced = motion != 0; c.still = motion == 2;
                Draw(v, honey != 0, c);
                const std::vector<u8> still = s_raw;
                float before = 1e9f;
                for (int f = 0; f < 60; f++)
                {
                    c.shown = f / 60.f;
                    const std::vector<Op> now = Draw(v, honey != 0, c);
                    if (!Screens::TitleMenuMoving(c)) CHECK(s_raw == still);
                    if (motion == 2) CHECK(!Screens::TitleMenuMoving(c) && s_raw == still);
                    if (motion != 0) CHECK(placed(now));
                    // It only ever rises, and never past its place.
                    float top = 1e9f;
                    for (const Op &o : now) if (o.kind == Op::Slice) top = std::min(top, o.b.y0);
                    CHECK(top <= before + 0.01f);
                    before = top;
                    if (f == 0 && motion == 0) CHECK(!placed(now) || now.empty());
                }
                // The cursor: from one place to the next.
                if (s.cursor == 0 || !s.gift || !s.cup) continue;
                c.shown = 100.f;
                c.from = s.cursor == 2 ? 1 : *s.player ? 0 : 2;
                int half = 0;
                for (int f = 0; f <= 12; f++)
                {
                    c.moved = f / 60.f;
                    const std::vector<Op> now = Draw(v, honey != 0, c);
                    CHECK(placed(now) || motion != 2);
                    int dark = 0, lit = 0;
                    for (const Op &o : now)
                    {
                        dark += o.kind == Op::Slice && o.s.find("_48_dark") != std::string::npos;
                        lit += o.kind == Op::Text && o.colour == 0xFF00243A;
                    }
                    CHECK(dark <= 1 && lit == (motion == 2 ? 1 : lit) && lit <= 1);     // dark words on one plate at most
                    half += lit;
                    if (!Screens::TitleMenuMoving(c)) CHECK(s_raw == still);
                }
                CHECK(half >= 10);
                c.moved = 0.f;
                CHECK(Screens::TitleMenuMoving(c) == (motion != 2));
            }
        }
}

static int PageByte(void)
{
    for (size_t at = 0; at + 4 <= s_raw.size(); at += s_raw[at + 1] * 4u)
        if (s_raw[at] == UI::Record::OpTag && s_raw[at + 6] == UI::Record::TagPage) return s_raw[at + 7];
    return -1;
}

static void Shapes(void)
{
    static std::vector<u8> pixels(400 * 240 * 3, 0);
    const UI::Surface fb{ pixels.data(), 3, 400 * 3, UI::PixelFormat::BGR8, 400, 240 };
    for (int honey = 0; honey < 2; honey++)
        for (const Scene &s : Scenes)
        {
            const TitleView v = ViewOf(s, AllWords[0]);
            UI::Design::SetPictureAspect(16.f / 9.f);
            Draw(v, honey != 0);
            const std::vector<u8> normal = s_raw;
            for (float shape : { 4.f / 3.f, 1.6f, 5.f / 3.f, 16.f / 9.f, 2.f, 19.5f / 9.f, 21.f / 9.f, 32.f / 9.f })
            {
                UI::Design::SetPictureAspect(shape);
                const UI::Rect box = Screens::TitleMenuBox();
                UI::Layer layer;
                CHECK(layer.Setup(fb, box, 0, nullptr, 0));
                CHECK(layer.Begin().Recording());
                layer.Hide();
                CHECK(box.w < 360);         // from 360 x 200 on the host darkens what lies behind
                for (float shown : { 0.f, 0.1f, 100.f })
                {
                    TitleClock c;
                    c.shown = shown;
                    for (const Op &o : Draw(v, honey != 0, c))
                        if (o.kind == Op::Slice || o.kind == Op::Text)
                            CHECK(o.b.x0 >= box.x * 4.5f + 60.f && o.b.x1 <= box.Right() * 4.5f + 60.f && o.b.y0 >= 305.f && o.b.y1 <= 1030.f
                                  && o.b.x0 >= UI::Design::PictureLeft() && o.b.x1 <= UI::Design::PictureRight());
                    if (shown > 1.f) CHECK(s_raw == normal);
                }
            }
            UI::Design::SetPictureAspect(16.f / 9.f);
            // Taps: every layer px is the thing drawn there.
            const std::vector<Op> ops = Draw(v, honey != 0);
            std::vector<Box> at(3, Box{ 0.f, 0.f, -100.f, -100.f });
            int n = v.entries[0].empty() ? 2 : 1;
            for (const Op &o : ops)
            {
                if (o.kind != Op::Slice) continue;
                if (o.s.find("t_card_") != std::string::npos) at[0] = Shape(o);
                if (o.s.find("t_row_") != std::string::npos || o.s.find("_gold_sel") != std::string::npos) at[n++] = Shape(o);
            }
            for (int y = 0; y < 240; y++)
                for (int x = 0; x < 400; x++)
                {
                    const float px = x * 4.5f + 60.f, py = y * 4.5f;
                    int want = -1;
                    bool edge = false;
                    for (int i = 0; i < 3; i++)
                    {
                        const auto in = [&](float by) { return px >= at[i].x0 - by && px < at[i].x1 + by && py >= at[i].y0 - by && py < at[i].y1 + by; };
                        if (in(4.f)) want = i;
                        edge = edge || in(4.7f) != in(3.3f);
                    }
                    if (!edge) CHECK(Screens::TitleHit(v, honey != 0, (float)x, (float)y) == want);
                }
            for (const UI::Theme::PromptHit &h : s_hits)
                CHECK(Screens::TitleHit(v, honey != 0, h.r.x + h.r.w / 2.f, h.r.y + h.r.h / 2.f) < 0);
            // Chosen: the cursor's place, or the first there is.
            CHECK(Screens::TitleChosen(v) == (s.name == std::string("cursor-on-nothing") || s.name == std::string("no-save") ? -1 : s.cursor));
        }
    CHECK(Screens::TitleChosen(TitleView()) == -1);
    // The app's own entrance stays away while ours runs, and under Reduced and Off.
    const TitleView v = ViewOf(Scenes[0], AllWords[0]);
    TitleClock c;
    Draw(v, false, c); CHECK(PageByte() == 0);
    c.shown = 0.f; Draw(v, false, c); CHECK(PageByte() == 3);
    c = TitleClock(); c.reduced = true; Draw(v, false, c); CHECK(PageByte() == 3);
    c.still = true; Draw(v, false, c); CHECK(PageByte() == 3);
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
    CHECK(missing == 0 && s_slicesUsed.size() >= 20);
    std::printf("  %d slices drawn, every PNG there\n", (int)s_slicesUsed.size());
}

// The layout's own digits are no menu (the game's question whether the save is deleted stands over them).
static void StandIns(void)
{
    CHECK(Screens::TitleStandIn("\xEF\xBC\x91\xEF\xBC\x92\xEF\xBC\x93\xEF\xBC\x90\xEF\xBC\x99"));
    CHECK(Screens::TitleStandIn("123456789012"));
    CHECK(!Screens::TitleStandIn(""));
    CHECK(!Screens::TitleStandIn("Continue"));
    CHECK(!Screens::TitleStandIn("1 Continue"));
    CHECK(!Screens::TitleStandIn("Reprendre"));
    CHECK(!Screens::TitleStandIn("\xE7\xBB\xA7\xE7\xBB\xAD\xE6\xB8\xB8\xE6\x88\x8F"));   // Chinese
    CHECK(!Screens::TitleStandIn("\xEF\xBC\x9A"));                                   // the full-width colon
    CHECK(!Screens::TitleStandIn("\xEF\xBC"));                                       // cut off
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
        for (const LangSet &l : Langs)
        {
            UseSet(l);
            const Words *w = &AllWords[0];
            for (const Words &x : AllWords) if (std::string(x.lang) == l.code) w = &x;
            for (const Scene &s : Scenes)
                for (int honey = 0; honey < 2; honey++)
                {
                    const std::string name = std::string(LookName(honey)) + "/" + (font ? "game font" : "nunito") + "/" + l.code + "/" + s.name;
                    const TitleView v = ViewOf(s, *w);
                    if (dump)
                    {
                        Dump(dump, name, Draw(v, honey != 0));
                        if (font == 0 && std::string(l.code) == "en" && std::string(s.name) == "card")
                            for (int f : { 2, 5, 9, 14 })
                            {
                                TitleClock c;
                                c.shown = f / 60.f;
                                Dump(dump, name + "-opening-" + std::to_string(f), Draw(v, honey != 0, c));
                            }
                        continue;
                    }
                    Layout(name, v, Draw(v, honey != 0), honey != 0);
                    screens++;
                }
        }
        if (dump) continue;
        UseSet(Langs[1]);
        Motion();
        Shapes();
    }
    UI::Design::SetGameFont(false);
    if (dump) { std::fprintf(dump, "]\n"); std::fclose(dump); return 0; }
    StandIns();
    Files(art);
    std::printf("  layout: %d screens, %d problems; smallest text S %.0f: %s\n", screens, s_problems, s_smallest, s_smallestText.c_str());
    CHECK(s_problems == 0);
    UI::Design::SetGameFontSource(nullptr);
    UI::PublishGameAssets(nullptr);
    std::printf("title_styled_test: %d checks, %d failed\n", checks, failures);
    return failures ? 1 : 0;
}
