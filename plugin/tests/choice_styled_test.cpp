// The field's choice list and the money window in Alola Edge and Hau'oli Honeycomb
// (Screens/ChoiceStyled.cpp), recorded as the host gets it. Both looks x both fonts x 6 languages:
//   - 1 to 14 rows, in the field's place and the shop's; every text inside its row, no row on another
//   - the panel's two halves meet, and Edge's stripes with them
//   - every slice it names is in UI/SliceTable.inc and in plugin/art/ui
//   - the motion: at rest when it says so, Reduced only fades
//   - it stands at the picture's real edge on six widths, its layer holds it, and the taps' rows are where the rows are
//
//   choice_styled_test [lang dir] [art dir] [--dump file [--aspect a]]    (--dump: as JSON, for tools/)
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
#include "Screens/ChoiceStyled.hpp"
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
using Screens::ChoiceView; using Screens::ChoiceClock;
struct Scene { std::string name; ChoiceView v; std::string money; };
static const char *LookName(bool honey) { return honey ? "honeycomb" : "edge"; }
static const char *const Words[6][8] = {
    { "Yes", "No", "Buy", "Sell", "No, thanks", "Withdraw Pok\xC3\xA9mon", "Read it from the beginning", "I'd like to have my Pok\xC3\xA9mon healed right now, please!" },
    { "Ja", "Nein", "Kaufen", "Verkaufen", "Nein, danke", "Pok\xC3\xA9mon mitnehmen", "Noch einmal von vorne lesen", "Ich m\xC3\xB6" "chte bitte, dass mein Pok\xC3\xA9mon-Team geheilt wird!" },
    { "S\xC3\xAD", "No", "Comprar", "Vender", "No, gracias", "Sacar Pok\xC3\xA9mon", "Leerlo desde el principio", "\xC2\xA1Quiero que cures a todos mis Pok\xC3\xA9mon ahora mismo!" },
    { "S\xC3\xAC", "No", "Compra", "Vendi", "No, grazie", "Ritira Pok\xC3\xA9mon", "Rileggere tutto dall'inizio", "Vorrei che i miei Pok\xC3\xA9mon venissero curati adesso!" },
    { "Sim", "N\xC3\xA3o", "Comprar", "Vender", "N\xC3\xA3o, obrigado", "Retirar Pok\xC3\xA9mon", "Ler tudo desde o come\xC3\xA7o", "Quero que todos os meus Pok\xC3\xA9mon sejam curados agora!" },
    { "Oui", "Non", "Acheter", "Vendre", "Non merci", "Retirer un Pok\xC3\xA9mon", "Tout relire depuis le d\xC3\xA9" "but", "J'aimerais que mes Pok\xC3\xA9mon soient soign\xC3\xA9s maintenant\xC2\xA0!" } };
static std::vector<Scene> Scenes(int lang)
{
    std::vector<Scene> out;
    const auto view = [&](std::initializer_list<int> words, int cursor, bool shop) {
        ChoiceView v;
        for (int w : words) v.labels.push_back(Words[lang][w]);
        v.cursor = cursor;
        v.shop = shop;
        return v;
    };
    out.push_back({ "yes-no", view({ 0, 1 }, 0, false), "" });
    out.push_back({ "shop", view({ 2, 3, 4 }, 0, true), "$12,850" });
    out.push_back({ "shop-rich", view({ 2, 3, 4 }, 2, true), "$9,999,999" });
    out.push_back({ "menu", view({ 5, 6, 2, 3, 4 }, 1, false), "" });
    out.push_back({ "long", view({ 7, 0, 1 }, 0, false), "" });
    out.push_back({ "long-shop", view({ 7, 0, 1 }, 1, true), "$0" });
    out.push_back({ "none", view({ 0, 1 }, -1, false), "" });
    for (int n : { 1, 7, 8, 9, 10, 14 })
        for (int shop = 0; shop < 2; shop++)
        {
            ChoiceView v;
            for (int i = 0; i < n; i++) v.labels.push_back(Words[lang][i % 7]);
            v.cursor = n / 2;
            v.shop = shop != 0;
            v.above = v.below = n >= 7;
            out.push_back({ "rows-" + std::to_string(n) + (shop ? "-shop" : ""), v, "" });
        }
    return out;
}
static std::vector<Op> Draw(const Scene &s, bool honey, const ChoiceClock &c = ChoiceClock())
{
    return Ops([&](UI::Canvas &cv) {
        DrawChoices(cv, s.v, honey, c);
        Screens::DrawMoneyWindow(cv, s.money, honey);
    });
}
static bool Has(const Op &o, const char *part) { return o.kind == Op::Slice && o.s.find(part) != std::string::npos; }

// A stretched or cut slice's pieces, put together again: the shape from its first piece to its last.
static Box Whole(const std::vector<Op> &ops, size_t from, size_t to)
{
    Box b{ 1e9f, 1e9f, -1e9f, -1e9f };
    for (size_t i = from; i < to; i++)
    {
        const Op &o = ops[i];
        const UI::Slices::Info *s = UI::Slices::Find(o.s.c_str());
        const float k = (o.b.y1 - o.b.y0) / s->pngH;
        b.y0 = o.b.y0 - s->oy * k; b.y1 = b.y0 + s->shapeH * k;
        if (o.src[0] == 0) b.x0 = o.b.x0 - s->ox * k;
        if (o.src[0] + o.src[2] == s->pngW) b.x1 = o.b.x1 - (s->pngW - s->shapeW + s->ox) * k;
    }
    return b;
}
struct Seen { Box panel = {}, money = {}; std::vector<Box> rows; int gold = 0; };
static Seen Look(const std::vector<Op> &ops)
{
    Seen seen;
    for (size_t i = 0; i < ops.size();)
    {
        size_t to = i + 1;
        if (ops[i].kind != Op::Slice || !(Has(ops[i], "talk_list") || Has(ops[i], "talk_row") || Has(ops[i], "talk_money"))) { i++; continue; }
        const int pieces = Has(ops[i], "talk_list") && ops[i].s[0] == 'b' ? 2 : 3;
        while (to < ops.size() && to < i + pieces && ops[to].kind == Op::Slice && ops[to].s == ops[i].s) to++;
        CHECK((int)(to - i) == pieces);
        const Box b = Whole(ops, i, to);
        CHECK(b.x1 > b.x0 + 100.f);
        if (Has(ops[i], "talk_list")) seen.panel = b;
        else if (Has(ops[i], "talk_money")) seen.money = b;
        else { seen.rows.push_back(b); seen.gold += Has(ops[i], "_sel"); }
        i = to;
    }
    return seen;
}

static void LayoutOf(const std::string &where, const Scene &sc, const std::vector<Op> &ops, bool honey)
{
    const auto bad = [&](const std::string &what) { if (s_problems++ < 40) std::printf("  %s: %s\n", where.c_str(), what.c_str()); };
    for (const Op &o : ops) if (o.kind == Op::Slice) { s_slicesUsed.insert(o.s); CHECK(UI::Slices::Find(o.s.c_str()) != nullptr); }
    const Seen seen = Look(ops);
    CHECK(seen.rows.size() == sc.v.labels.size());
    CHECK(seen.gold == (sc.v.cursor >= 0 ? 1 : 0));
    // Over the text box, under the picture's top, off the money.
    if (std::fabs(seen.panel.y1 - 765.f) > 1.f || seen.panel.y0 < 30.f) bad("the panel's height");
    if (!sc.money.empty() && Meet(seen.panel, seen.money)) bad("the list on the money");
    if (sc.v.shop && (std::fabs(seen.panel.x1 - 789.f) > 1.f || seen.panel.x0 < 96.f)) bad("not in the shop's place");
    if (!sc.v.shop && std::fabs(seen.panel.x1 - (honey ? 1882.f : 1928.f)) > 1.f) bad("not at its side");
    const float edge = sc.v.shop || honey ? seen.panel.x1 : 1920.f;
    for (size_t i = 0; i < seen.rows.size(); i++)
    {
        const Box &r = seen.rows[i];
        if (!In(r, Box{ seen.panel.x0 + 20.f, seen.panel.y0 + 20.f, edge - 20.f, seen.panel.y1 - 16.f }, 1.f)) bad("row " + std::to_string(i) + " outside its panel");
        if (i > 0 && r.y0 < seen.rows[i - 1].y1 + 3.f) bad("rows meet");
    }
    size_t row = 0;
    for (const Op &t : ops)
    {
        if (t.kind != Op::Text) continue;
        if (t.size < s_smallest) { s_smallest = t.size; s_smallestText = t.s + " (" + where + ")"; }
        // (The game writes its money sign as "$"; it goes out as the Pokemon Dollar: Record::Text2.)
        if (!sc.money.empty() && t.s == "\xE2\x82\xBD" + sc.money.substr(1)) { if (!In(t.b, Box{ seen.money.x0 + 80.f, seen.money.y0 + 8.f, std::min(1900.f, seen.money.x1 - 24.f), seen.money.y1 - 8.f })) bad("the money's text"); continue; }
        if (row >= seen.rows.size()) { bad("a text too many: " + t.s); continue; }
        const Box &r = seen.rows[row];
        const float k = (r.y1 - r.y0) / 66.f;
        if (!In(t.b, Box{ r.x0 + 44.f * k, r.y0 + 6.f * k, r.x1 - 36.f * k, r.y1 - 6.f * k }, 1.f)) bad("\"" + t.s + "\" outside its row");
        const bool gold = (int)row == sc.v.cursor;
        CHECK(((t.colour & 0xFFFFFF) == 0xFFFFFF) == !gold);
        row++;
    }
    CHECK(row == sc.v.labels.size());
}

// Edge's panel is the left part and the right end of one picture: its stripes (60 px apart) go on across the cut.
static void Stripes(void)
{
    for (const Scene &s : Scenes(0))
    {
        const std::vector<Op> ops = Draw(s, false);
        const Op *a = nullptr, *b = nullptr;
        for (const Op &o : ops) if (Has(o, "talk_list")) { if (a == nullptr) a = &o; else b = &o; }
        CHECK(a != nullptr && b != nullptr);
        if (a == nullptr || b == nullptr) continue;
        CHECK(std::fabs(a->b.x1 - b->b.x0) < 0.7f);                                 // no gap, no overlap
        const int skipped = b->src[0] - (a->src[0] + a->src[2]);
        CHECK(skipped >= 0 && skipped % 60 == 0);
        CHECK(std::fabs((a->b.x1 - a->b.x0) - a->src[2]) < 1.2f && std::fabs((b->b.x1 - b->b.x0) - b->src[2]) < 1.2f);   // not stretched
    }
}

static void Motion(void)
{
    for (Scene s : Scenes(1))
        for (int honey = 0; honey < 2; honey++)
        {
            const std::vector<Op> b = Draw(s, honey);
            const std::vector<u8> rest = s_raw;
            bool moved = false;
            for (float t = 0.f; t < 1.4f; t += 1.f / 60.f)
            {
                ChoiceClock c;
                c.shown = t;
                const std::vector<Op> a = Draw(s, honey, c);
                moved = moved || s_raw != rest;
                if (!ChoicesMoving(s.v, c)) CHECK(s_raw == rest);
                for (const Op &o : a) if (o.kind != Op::Text && s.money.empty()) CHECK(o.b.y0 >= 5.f && o.b.y1 <= 795.f);
                c.reduced = true;
                for (const Op &o : Draw(s, honey, c))
                    if (Has(o, "talk_list")) { bool same = false; for (const Op &q : b) same = same || (q.s == o.s && std::fabs(q.b.x0 - o.b.x0) < 0.01f); CHECK(same); }
            }
            CHECK(moved);
            if (s.v.labels.size() < 2 || s.v.cursor < 0) continue;
            // The cursor: gold fades out of the old row and into the new one, nothing changes its place.
            ChoiceClock c;
            c.from = s.v.cursor == 0 ? 1 : 0;
            c.moved = 0.03f;
            CHECK(ChoicesMoving(s.v, c));
            int gold = 0;
            for (const Op &o : Draw(s, honey, c)) gold += Has(o, "_row_sel") && o.src[0] == 0;
            CHECK(gold == 2);
            c.moved = 0.2f;
            CHECK(!ChoicesMoving(s.v, c));
            Draw(s, honey, c);
            CHECK(s_raw == rest);
        }
}

static void Shapes(void)
{
    using UI::Design::PictureRight; using UI::Design::PictureLeft;
    for (int honey = 0; honey < 2; honey++)
        for (const Scene &s : Scenes(1))
        {
            UI::Design::SetPictureAspect(16.f / 9.f);
            const Seen at = Look(Draw(s, honey));
            for (float shape : { 16.f / 9.f, 5.f / 3.f, 1.6f, 2.f, 19.5f / 9.f, 21.f / 9.f })
            {
                UI::Design::SetPictureAspect(shape);
                const std::vector<Op> ops = Draw(s, honey);
                const Seen seen = Look(ops);
                const float right = PictureRight() - 1920.f, left = PictureLeft();
                const UI::Rect box = Screens::ChoiceBox(s.v.shop), coins = Screens::MoneyWindowBox();
                CHECK(box.w < 360 && coins.w < 360);
                CHECK(std::fabs(seen.panel.x1 - at.panel.x1 - (s.v.shop ? 0.f : right)) < 1.f);
                CHECK(seen.panel.x0 > left + 20.f || seen.panel.x0 > 96.f);
                if (!s.money.empty())
                {
                    CHECK(std::fabs(seen.money.x1 - at.money.x1 - right) < 1.f && !Meet(seen.panel, seen.money));
                    CHECK(seen.money.x0 >= coins.x * 4.5f + 60.f && seen.money.y0 >= coins.y * 4.5f && seen.money.y1 <= coins.Bottom() * 4.5f);
                }
                for (const Op &o : ops)
                    if (o.kind == Op::Text) CHECK(o.b.x1 <= right + 1900.f && o.b.x0 >= left + 20.f);
                CHECK(seen.panel.x0 >= box.x * 4.5f + 60.f && seen.panel.y0 >= box.y * 4.5f + 5.f && seen.panel.y1 <= box.Bottom() * 4.5f - 5.f);
                CHECK(box.y >= 0 && box.Bottom() <= 240);
                // Taps.
                const Screens::ChoiceRows rows = Screens::ChoiceRowsFor(s.v, honey);
                for (size_t i = 0; i < seen.rows.size(); i++)
                {
                    const Box &r = seen.rows[i];
                    CHECK(std::fabs(rows.x * 4.5f + 60.f - r.x0) < 1.f && std::fabs(rows.w * 4.5f - (r.x1 - r.x0)) < 1.5f);
                    CHECK(std::fabs((rows.y + rows.pitch * i) * 4.5f - r.y0) < 1.f);
                }
            }
        }
    UI::Design::SetPictureAspect(16.f / 9.f);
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
    CHECK(missing == 0 && s_slicesUsed.size() > 15);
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
            for (int li = 0; li < 6; li++)
            {
                const LangSet &l = Langs[li];
                UseSet(l);
                for (const Scene &s : Scenes(li))
                    for (int honey = 0; honey < 2; honey++)
                    {
                        const std::string name = std::string(LookName(honey)) + "/" + (font ? "game font" : "nunito") + "/" + l.code + "/" + s.name;
                        const std::vector<Op> ops = Draw(s, honey);
                        if (dump) { Dump(dump, name, ops); continue; }
                        CHECK(!ops.empty());
                        LayoutOf(name, s, ops, honey != 0);
                        screens++;
                    }
            }
        }
        UseSet(Langs[1]);
        if (dump) continue;
        Motion();
        Stripes();
    }
    if (dump) { UI::Design::SetGameFont(false); std::fprintf(dump, "]\n"); std::fclose(dump); return 0; }
    UI::Design::SetGameFont(false);
    UseSet(Langs[0]);
    Shapes();
    Files(art);
    std::printf("  layout: %d screens, %d problems; smallest text S %.0f: %s\n", screens, s_problems, s_smallest, s_smallestText.c_str());
    CHECK(s_problems == 0);
    UI::Design::SetGameFontSource(nullptr);
    UI::PublishGameAssets(nullptr);
    std::printf("choice_styled_test: %d checks, %d failed\n", checks, failures);
    return failures ? 1 : 0;
}
