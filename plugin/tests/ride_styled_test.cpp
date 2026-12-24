// The Ride Pager in Alola Edge and Hau'oli Honeycomb (Screens/RideStyled.cpp), driven through the real
// RidePagerScreen and recorded as the host gets it. Both looks x both fonts x 6 languages:
//   - every state of a row, 1 to 7 rows; every text inside its plate and off the "Riding" pill
//   - every slice it names is in UI/SliceTable.inc and in plugin/art/ui
//   - the motion: at rest when it says so, Reduced only fades, Off runs nothing; once per visit
//   - seven widths, 4:3 to 21:9: it hangs on the picture's right edge, a real UI::Layer takes its box
//   - taps: each row's place, the hints; ui_style current keeps its own box, key and drawing
//
//   ride_styled_test [lang dir] [art dir] [--dump file [--aspect a]]    (--dump: as JSON, for tools/)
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
#include "Screens/RidePager.hpp"
#include "Screens/RideStyled.hpp"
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

// --- The icon service, faked: icons 1-7, a plain blob each (ours) ---
namespace { std::vector<UI::PokeIcon> s_icons(8); }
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
    static const u8 hue[8][3] = { { 0, 0, 0 }, { 9, 22, 12 }, { 28, 11, 6 }, { 8, 16, 29 }, { 27, 25, 7 }, { 17, 10, 25 }, { 22, 17, 10 }, { 12, 26, 26 } };
    for (int k = 1; k <= 7; k++)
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
using Screens::RideClock; using Screens::RideView;
struct Scene { const char *name; unsigned count, cursor; int ridden; unsigned usable; bool refused; };
static const Scene Scenes[] = {
    { "all", 7, 6, -1, 0x7F, false },
    { "all-water", 7, 5, -1, 0x7F, false },
    { "charizard-only", 7, 6, -1, 0x40, false },
    { "none", 7, 0, -1, 0x00, false },
    { "grey-cursor", 7, 2, -1, 0x40, false },
    { "refused", 7, 2, -1, 0x40, true },
    { "riding", 7, 2, 2, 0x4F, false },
    { "riding-elsewhere", 7, 6, 2, 0x4F, false },
    { "riding-water", 7, 4, 4, 0x20, false },
    { "riding-water-elsewhere", 7, 0, 4, 0x20, false },
    { "riding-charizard", 7, 6, 6, 0x7F, false },
    { "one", 1, 0, -1, 0x01, false },
    { "three", 3, 1, -1, 0x03, false },
};
static const char *LookName(bool honey) { return honey ? "honeycomb" : "edge"; }
static void Style(UiStyle style) { Settings s = GetSettings(); s.uiStyle = style; SetSettings(s); }
static void Look(bool honey) { Style(honey ? UiStyle::Honeycomb : UiStyle::AlolaEdge); }
static void Motions(int motion) { Settings s = GetSettings(); s.menuMotion = (uint8_t)motion; s.reducedMotion = motion != 0; SetSettings(s); }

static RidePagerState StateOf(const Scene &s)
{
    RidePagerState st;
    st.object = 0x318427D8;
    st.count = s.count;
    st.cursor = s.cursor;
    if (s.ridden >= 0) st.current = (u8)s.ridden;
    for (unsigned r = 0; r < s.count; r++) st.ids[r] = (u8)r;
    return st;
}
static std::vector<Sample> Pixels(unsigned usable)
{
    std::vector<Sample> px;
    for (unsigned r = 0; r < 7; r++)
    {
        px.push_back(usable >> r & 1 ? Sample{ 209, 253, 255 } : Sample{ 105, 165, 215 });
        px.push_back(r % 2 == 0 ? Sample{ 255, 150, 0 } : Sample{ 210, 210, 210 });
    }
    for (unsigned r = 0; r < 7; r++)
        for (int i = 0; i < RidePagerTextPoints; i++)
            px.push_back(i != 3 ? Sample{ 205, 245, 250 } : usable >> r & 1 ? Sample{ 0, 0, 0 } : Sample{ 86, 88, 92 });
    return px;
}
static void Read(RidePagerScreen &screen, unsigned usable)
{
    std::vector<std::string> log;
    const std::vector<Sample> px = Pixels(usable);
    for (int i = 0; i < 3; i++) screen.Sampled(px.data(), log);
}
static const u16 IconSet[7] = { 1, 2, 3, 4, 5, 6, 7 };
static u32 s_ms = 1000000;
static void Open(RidePagerScreen &screen, const Scene &s)
{
    std::vector<std::string> log;
    screen.Begin(log);
    screen.SetClock(s_ms);
    screen.SetIcons(IconSet);
    screen.SetState(StateOf(s));
    Read(screen, s.usable);
    CHECK(screen.Ready());
    if (s.refused) CHECK(screen.Key(ScreenKey::A, log) == nullptr);
}
static std::vector<Op> At(RidePagerScreen &screen, u32 ms)
{
    screen.SetClock(ms);
    return Ops([&](UI::Canvas &c) { screen.Draw(c); });
}
static std::vector<Op> Draw(const Scene &s)
{
    RidePagerScreen screen;
    Open(screen, s);
    return At(screen, s_ms + 5000);
}
static bool Starts(const std::string &s, const std::string &with) { return s.compare(0, with.size(), with) == 0; }
static std::string Own(bool honey, const char *name) { return (honey ? "hc_" : "") + std::string(name); }
static Box Shape(const Op &o)
{
    const UI::Slices::Info *s = UI::Slices::Find(o.s.c_str());
    const float kx = (o.b.x1 - o.b.x0) / s->pngW, ky = (o.b.y1 - o.b.y0) / s->pngH;
    const float x = o.b.x0 - s->ox * kx, y = o.b.y0 - s->oy * ky;
    return Box{ x, y, x + s->shapeW * kx, y + s->shapeH * ky };
}
static float X(bool honey) { return honey ? 1080.f : 1088.f; }
static float W(bool honey) { return honey ? 752.f : 800.f; }
static Box Place(int row, bool honey) { return Box{ X(honey), 146.f + 112.f * row, X(honey) + W(honey), 250.f + 112.f * row }; }

static void Layout(const std::string &where, const Scene &s, const std::vector<Op> &ops, bool honey)
{
    const auto bad = [&](const std::string &what) { if (s_problems++ < 40) std::printf("  %s: %s\n", where.c_str(), what.c_str()); };
    static const char *const types[7] = { "normal", "normal", "ground", "fighting", "water", "water", "fire" };
    int plates = 0, chosen = 0, discs = 0, icons = 0, panels = 0;
    for (const Op &o : ops)
    {
        if (o.kind == Op::Image) icons++;
        if (o.kind != Op::Slice) continue;
        s_slicesUsed.insert(o.s);
        CHECK(UI::Slices::Find(o.s.c_str()) != nullptr);
        panels += o.s == Own(honey, "bl_panel");
        const Box b = Shape(o);
        const std::string mon = Own(honey, "bl_mon_"), disc = Own(honey, "bl_disc_");
        if (Starts(o.s, mon) || Starts(o.s, disc))
        {
            const bool plate = Starts(o.s, mon);
            const int row = (int)std::lround((b.y0 - (plate ? 146.f : 156.f)) / 112.f);
            if (row < 0 || row >= (int)s.count) { bad("a plate off its row"); continue; }
            const bool grey = !(s.usable >> row & 1) && row != s.ridden, sel = plate && row == (int)s.cursor;
            const std::string want = (plate ? mon : disc) + (grey ? "fainted" : types[row]) + (plate ? sel ? "_sel" : "" : "_84");
            if (o.s != want) bad(o.s + " for " + want);
            const Box at = Place(row, honey);
            if (plate && (std::fabs(b.x0 - at.x0) > 0.6f || std::fabs(b.y0 - at.y0) > 0.6f || std::fabs(b.x1 - at.x1) > 0.6f)) bad("the plate's place");
            if (!plate && !In(b, at, 1.f)) bad("the disc's place");
            (plate ? plates : discs)++;
            chosen += sel;
        }
    }
    CHECK(panels == 1 && plates == (int)s.count && discs == (int)s.count && icons == (int)s.count && chosen == 1);
    // Every row: a name and a line, in the plate's room; the pill's word in the pill, off both.
    std::vector<int> texts(s.count, 0);
    int hints = 0, yellow = 0, pills = 0, titles = 0;
    for (const Op &t : ops)
    {
        if (t.kind != Op::Text) continue;
        if (t.size < s_smallest) { s_smallest = t.size; s_smallestText = t.s + " (" + where + ")"; }
        const float mid = t.base - 0.3525f * t.size;
        if (mid > 940.f) { hints++; if (t.b.x1 > X(honey) + W(honey) || t.b.y0 < 950.f || t.b.y1 > 996.f) bad("a hint: " + t.s); continue; }
        if (mid < 140.f) { titles++; if (t.b.x0 < X(honey) - 1.f || t.b.x1 > X(honey) + 461.f || t.b.y0 < 60.f) bad("the title"); continue; }
        const int row = (int)std::floor((mid - 146.f) / 112.f);
        if (row < 0 || row >= (int)s.count) { bad("a text off the rows: " + t.s); continue; }
        const Box at = Place(row, honey);
        const float right = at.x1 - 48.f;
        if (t.colour == 0xFF30150B) { pills++; CHECK(row == s.ridden); if (!In(t.b, Box{ at.x0 + 128.f, at.y0 + 36.f, right - 8.f, at.y0 + 68.f })) bad("the pill's word"); continue; }
        texts[row]++;
        yellow += t.colour == 0xFF8AE5FF;
        const bool note = t.colour == 0xFF8AE5FF;
        if (!In(t.b, Box{ at.x0 + (note ? 164.f : 128.f), at.y0 + 6.f, right, at.y0 + 90.f }, 1.f)) bad("\"" + t.s + "\" outside its room");
        for (const Op &o : ops)
            if (row == s.ridden && o.kind == Op::Fill && o.colour == 0xFFFFF4EA && Meet(t.b, o.b)) bad("\"" + t.s + "\" on the pill");
        if (t.size < 13.9f) bad("\"" + t.s + "\" too small");
    }
    CHECK(hints == 2 && titles == 1 && pills == (s.ridden >= 0 ? 1 : 0) && yellow == (s.refused ? 1 : 0));
    for (int n : texts) CHECK(n == 2);
    // The A hint is faint where A does nothing, and still takes the tap.
    bool a = false, b = false;
    for (const UI::Theme::PromptHit &h : s_hits) { a = a || h.button == UI::Theme::Button::A; b = b || h.button == UI::Theme::Button::B; }
    CHECK(a && b && s_hits.size() == 2);
    int faint = 0;
    for (const Op &o : ops) faint += o.kind == Op::Slice && o.s == "chip_46" && o.alpha < 255;
    CHECK(faint == (s.usable >> s.cursor & 1 ? 0 : 3));
}

static void Motion(void)
{
    std::vector<std::string> log;
    for (int honey = 0; honey < 2; honey++)
        for (const Scene &s : Scenes)
        {
            Look(honey != 0);
            Motions(0);
            Draw(s);
            const std::vector<u8> rest = s_raw;
            const Scene plain = { s.name, s.count, s.cursor, s.ridden, s.usable, false };
            for (int motion = 0; motion < 3; motion++)
            {
                Motions(motion);
                RidePagerScreen screen;
                Open(screen, plain);
                At(screen, s_ms + 5000);
                const std::vector<u8> still = s_raw;
                const std::vector<Op> end = Ops([&](UI::Canvas &c) { screen.Draw(c); });
                u32 last = 0;
                bool ran = false;
                for (u32 t = 0; t < 700; t += 16)
                {
                    const std::vector<Op> now = At(screen, s_ms + t);
                    const u32 key = screen.DrawKey();
                    const bool moving = key >> 31;
                    ran = ran || moving;
                    if (!moving) CHECK(s_raw == still);
                    if (!moving && last && !(last >> 31)) CHECK(key == last);       // at rest nothing is drawn again
                    if (moving) CHECK(key != last);
                    last = key;
                    if (motion == 0) continue;
                    // Reduced and Off: everything stands where it ends up.
                    for (const Op &o : now)
                    {
                        if (o.kind != Op::Slice) continue;
                        bool same = false;
                        for (const Op &e : end) same = same || (e.kind == Op::Slice && e.s == o.s && std::fabs(e.b.x0 - o.b.x0) < 0.01f && std::fabs(e.b.y0 - o.b.y0) < 0.01f);
                        CHECK(same);
                    }
                }
                CHECK(ran == (motion != 2));
                if (motion == 0 && !s.refused) CHECK(still == rest);
                if (s.count < 2) continue;

                // The cursor moves on: the outline crosses over, the panel doesn't come in again, also when the list
                // reads as another one for some frames, or is read anew.
                RidePagerState st = StateOf(s), odd = st;
                st.cursor = s.cursor == 0 ? 1 : s.cursor - 1;
                odd.count = 0;
                const u32 t0 = s_ms + 10000;
                const u32 before = (screen.SetClock(t0), screen.DrawKey());
                CHECK(screen.Key(st.cursor > s.cursor ? ScreenKey::Down : ScreenKey::Up, log) != nullptr);
                for (int i = 0; i < 20; i++) screen.SetState(odd);
                screen.SetState(st);
                CHECK(screen.Ready());
                std::vector<Op> now = At(screen, t0 + 40);
                CHECK((screen.DrawKey() >> 31 != 0) == (motion != 2) && screen.DrawKey() != before);
                int sel = 0, panel = 0;
                for (const Op &o : now)
                {
                    sel += o.kind == Op::Slice && o.s.find("bl_mon_") != std::string::npos && o.s.find("_sel") != std::string::npos;
                    if (o.kind == Op::Slice && o.s == Own(honey != 0, "bl_panel")) { panel++; CHECK(o.alpha == 255 && std::fabs(Shape(o).x0 - 1040.f) < 0.6f); }
                }
                CHECK(panel == 1 && sel == (motion == 2 ? 1 : 2));
                for (const Op &o : now) CHECK(!(o.kind == Op::Text && o.s == std::string(Lang::Get("ride.wait", "Wait"))));    // only while a ride is called
                screen.ActionDone(log);
                screen.SetClock(t0 + 600);
                Read(screen, s.usable);
                CHECK(screen.Ready() && !(screen.DrawKey() >> 31));
                // The list goes and is read again in the same visit: there at once.
                RidePagerState dialog = st;
                dialog.dialog = true;
                const u32 up = screen.DrawKey();
                screen.SetState(dialog);
                CHECK(!screen.Ready() && screen.DrawKey() == up);       // on its way out it isn't drawn again
                screen.SetState(st);
                screen.SetClock(t0 + 900);
                Read(screen, s.usable);
                CHECK(screen.Ready() && !(screen.DrawKey() >> 31));
                // Another visit comes in again.
                s_ms += 20000;
                Open(screen, plain);
                screen.SetClock(s_ms + 16);
                CHECK((screen.DrawKey() >> 31 != 0) == (motion != 2));
            }
        }
    Motions(0);
}

// The app must not add its own slide: while the panel comes in, and always under Reduced and Off, the list says so.
static int PageByte(void)
{
    for (size_t at = 0; at + 4 <= s_raw.size(); at += s_raw[at + 1] * 4u)
        if (s_raw[at] == UI::Record::OpTag && s_raw[at + 6] == UI::Record::TagPage) return s_raw[at + 7];
    return -1;
}
static void Pages(void)
{
    for (int motion = 0; motion < 3; motion++)
    {
        Motions(motion);
        RidePagerScreen screen;
        Open(screen, Scenes[0]);
        At(screen, s_ms);
        CHECK(PageByte() == 3);
        At(screen, s_ms + 3000);
        CHECK(PageByte() == (motion == 0 ? -1 : 3));
    }
    Motions(0);
}

static void Shapes(void)
{
    static std::vector<u8> pixels(400 * 240 * 3, 0);
    const UI::Surface fb{ pixels.data(), 3, 400 * 3, UI::PixelFormat::BGR8, 400, 240 };
    std::vector<std::string> log;
    for (int honey = 0; honey < 2; honey++)
        for (float shape : { 4.f / 3.f, 1.6f, 5.f / 3.f, 16.f / 9.f, 2.f, 19.5f / 9.f, 21.f / 9.f })
        {
            Look(honey != 0);
            UI::Design::SetPictureAspect(shape);
            const float left = UI::Design::PictureLeft();
            RidePagerScreen screen;
            const Scene &s = Scenes[0];
            Open(screen, s);
            const std::vector<Op> ops = At(screen, s_ms + 5000);
            const UI::Rect box = screen.Area();
            UI::Layer layer;
            CHECK(layer.Setup(fb, box, 0, nullptr, 0));
            CHECK(layer.Begin().Recording());
            layer.Hide();
            CHECK(box.y == 0 && box.h == 240 && box.x >= 0 && box.Right() <= 400 && box.w >= 1);
            int rows = 0;
            for (const Op &o : ops)
            {
                if (o.kind == Op::Text || o.kind == Op::Slice) CHECK(o.b.x0 >= left + 200.f && o.b.x0 >= box.x * 4.5f + 60.f && o.b.y0 >= 0.f && o.b.y1 <= 1080.f);
                if (o.kind == Op::Text) CHECK(o.b.x1 <= UI::Design::PictureRight() - 32.f);
                if (o.kind == Op::Slice && o.s == Own(honey != 0, "bl_panel")) CHECK(std::fabs(Shape(o).x0 - (1040.f - left)) < 0.6f && (honey || Shape(o).x1 >= UI::Design::PictureRight() - 0.6f));
                if (o.kind != Op::Slice || !Starts(o.s, Own(honey != 0, "bl_mon_"))) continue;
                rows++;
                // Every point of the plate is that row, its neighbours' are theirs.
                const Box b = Shape(o);
                const int row = (int)std::lround((b.y0 - 146.f) / 112.f);
                const UI::Rect r = Screens::RideRowBox(row, honey != 0);
                CHECK(std::fabs(r.x * 4.5f + 60.f - b.x0) < 5.f && std::fabs(r.Right() * 4.5f + 60.f - b.x1) < 5.f && std::fabs(r.y * 4.5f - b.y0) < 5.f && std::fabs(r.Bottom() * 4.5f - b.y1) < 5.f);
                for (float fx : { 0.02f, 0.5f, 0.98f })
                    for (float fy : { 0.05f, 0.5f, 0.95f })
                    {
                        RidePagerScreen tapped;
                        Open(tapped, s);
                        const u32 key = tapped.Tap((s32)std::floor((b.x0 + fx * (b.x1 - b.x0) - 60.f) / 4.5f), (s32)std::floor((b.y0 + fy * (b.y1 - b.y0)) / 4.5f), log);
                        CHECK(key == (row == (int)s.cursor ? (u32)ScreenKey::A : 0u));
                        CHECK(tapped.PendingKey() == (row == (int)s.cursor ? 0u : (u32)ScreenKey::Up));
                    }
            }
            CHECK(rows == 7);
            // The hints' places are where the chips are.
            for (const UI::Theme::PromptHit &h : s_hits)
            {
                bool on = false;
                for (const Op &o : ops) on = on || (o.kind == Op::Slice && o.s == "chip_46" && o.src[0] == 0 && std::fabs(h.r.x * 4.5f + 60.f - o.b.x0) < 9.f && std::fabs(h.r.y * 4.5f - o.b.y0) < 9.f);
                CHECK(on && h.r.x >= 0);
            }
            RidePagerScreen beside;
            Open(beside, s);
            CHECK(beside.Tap(box.x + 2, 100, log) == 0 && beside.PendingKey() == 0);
        }
    UI::Design::SetPictureAspect(16.f / 9.f);
}

// ui_style current, or a host without our slices: its own dock, key and drawing, whatever the clock and icons say.
static void Current(void)
{
    for (int kind = 0; kind < 2; kind++)
    {
        Style(kind ? UiStyle::AlolaEdge : UiStyle::Current);
        if (kind) UI::Record::BlockForTest().hostFlags = UI::Record::HostDraws;
        CHECK(!RidePagerScreen::Styled());
        RidePagerScreen screen;
        Open(screen, Scenes[0]);
        const UI::Rect a = screen.Area();
        CHECK(a.x == 216 && a.y == 4 && a.w == 180 && a.h == 232);
        const u32 key = screen.DrawKey();
        for (const Op &o : At(screen, s_ms)) CHECK(o.kind != Op::Slice);
        const std::vector<u8> raw = s_raw;
        At(screen, s_ms + 100);
        CHECK(raw == s_raw && key == screen.DrawKey());
        std::vector<std::string> log;
        CHECK(screen.Tap(230, 4 + 22 + 26 * 6 + 3, log) == ScreenKey::A);
    }
    UI::Record::BlockForTest().hostFlags = UI::Record::HostDraws | UI::Record::HostSlices;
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
    CHECK(missing == 0 && s_slicesUsed.size() > 30);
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
        for (const LangSet &l : Langs)
        {
            UseSet(l);
            for (const Scene &s : Scenes)
                for (int honey = 0; honey < 2; honey++)
                {
                    Look(honey != 0);
                    const std::string name = std::string(LookName(honey)) + "/" + (font ? "game font" : "nunito") + "/" + l.code + "/" + s.name;
                    const std::vector<Op> ops = Draw(s);
                    if (dump) { Dump(dump, name, ops); continue; }
                    Layout(name, s, ops, honey != 0);
                    screens++;
                }
        }
        if (dump) continue;
        UseSet(Langs[1]);
        Motion();
    }
    UI::Design::SetGameFont(false);
    if (dump) { std::fprintf(dump, "]\n"); std::fclose(dump); return 0; }
    UseSet(Langs[0]);
    Pages();
    Shapes();
    Current();
    Files(art);
    std::printf("  layout: %d screens, %d problems; smallest text S %.0f: %s\n", screens, s_problems, s_smallest, s_smallestText.c_str());
    CHECK(s_problems == 0);
    UI::Design::SetGameFontSource(nullptr);
    UI::PublishGameAssets(nullptr);
    std::printf("ride_styled_test: %d checks, %d failed\n", checks, failures);
    return failures ? 1 : 0;
}
