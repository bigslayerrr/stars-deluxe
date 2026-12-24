// The first-time setup (Screens/SetupStyled.cpp, Screens/FirstSetup.cpp), recorded as the host gets it.
//   - every page x three looks x both fonts x 6 languages: every text in its place, none on another, the plates where the
//     spec has them, exactly one chosen; every slice is in UI/SliceTable.inc and in plugin/art/ui
//   - the battle display in the preview: nothing of it is drawn outside, at any Battle Size, look and picture shape, not
//     even in the middle of a page turn; Record's Nest on its own
//   - the pages: what is tried out, what is saved and when, Skip and Back on every page, with and without the shape page
//   - the motion: at rest when it says so, Reduced only fades, Off runs nothing; the crossfade between two looks
//   - eight widths, 4:3 to 32:9: a real UI::Layer takes its box; taps are what is drawn
//
//   setup_styled_test [lang dir] [art dir] [--dump file [--aspect a]]    (--dump: as JSON, for tools/)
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
#include <tuple>
#include <vector>

#include "Lang.hpp"
#include "Screens/BattleHud.hpp"
#include "Screens/FirstSetup.hpp"
#include "SettingsFile.hpp"
#include "Screens/SetupStart.hpp"
#include "Screens/SetupStyled.hpp"
#include "Screens/StripStyled.hpp"
#include "SettingsMenu.hpp"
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
    enum Kind { Text, Slice, Fill, Image, Line, Path, Asset, Stroke, Shade, Clip } kind = Text;
    Box b = {}, clip = { -9999.f, -9999.f, 9999.f, 9999.f };     // clip: what it is cut to
    u32 stops[3] = {};          // Shade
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
    Box clip = { -9999.f, -9999.f, 9999.f, 9999.f };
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
        else if (d[0] == Record::OpStrokeRect)
        {
            o.kind = Op::Stroke; o.radius = L(d + 2); o.colour = u32At(d + 12); o.size = L(d + 16);
            o.b = { X(d + 4), L(d + 6), X(d + 4) + L(d + 8), L(d + 6) + L(d + 10) };
        }
        else if (d[0] == Record::OpClip)
        {
            o.kind = Op::Clip; o.radius = d[2] * 4.5f;
            o.b = clip = { X(d + 4), L(d + 6), X(d + 4) + L(d + 8), L(d + 6) + L(d + 10) };
        }
        else if (d[0] == Record::OpStrips || d[0] == Record::OpTriangle) { CHECK(!"strips and triangles: draw them in Dump first"); continue; }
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
            o.kind = Op::Shade; o.radius = L(d + 2); o.colour = u32At(d + 16);
            for (int i = 0; i < 3; i++) o.stops[i] = u32At(d + 12 + 4 * i);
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
        o.clip = clip;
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
        if (o.kind == Op::Fill || o.kind == Op::Stroke || o.kind == Op::Shade || o.kind == Op::Clip) std::fprintf(f, ",\"r\":%.2f", o.radius);
        if (o.kind == Op::Stroke) std::fprintf(f, ",\"z\":%.3f", o.size);
        if (o.kind == Op::Shade) std::fprintf(f, ",\"g\":[%u,%u,%u]", o.stops[0], o.stops[1], o.stops[2]);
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
static const char *const LookNames[3] = { "edge", "honeycomb", "classic" };
static const char *const PageNames[6] = { "1-hello", "2-look", "3-font", "4-size", "5-shape", "6-done" };
static bool Sky(SetupPage p) { return p == SetupPage::Hello || p == SetupPage::Done; }
static SetupView ViewOf(SetupPage page, int look, int option = -1, bool shapes = true)
{
    SetupView v;
    v.page = v.before = page;
    v.shapes = shapes;
    v.at[(int)SetupPage::Look] = v.lookBefore = look;
    v.at[(int)SetupPage::Size] = 1;
    v.follows = "English";
    if (option >= 0) v.at[(int)page] = option;
    return v;
}
static std::vector<Op> Draw(const SetupView &v, const SetupClock &c = SetupClock())
{
    return Ops([&](UI::Canvas &canvas) { DrawSetup(canvas, v, c); });
}

static std::string Words(const char *key) { return Lang::Get(key, "?"); }

// --- Every page in its place ---
struct Spot { float x, y, w, h; };
static Spot OptionSpot(SetupPage page, int i)      // the spec's numbers, typed again
{
    static const Spot hello[7] = { { 630, 556, 660, 84 }, { 330, 676, 400, 84 }, { 760, 676, 400, 84 }, { 1190, 676, 400, 84 }, { 330, 786, 400, 84 }, { 760, 786, 400, 84 }, { 1190, 786, 400, 84 } };
    static const float two[2] = { 439, 585 }, three[3] = { 366, 512, 658 }, four[4] = { 311, 445, 579, 713 };
    if (page == SetupPage::Hello) return hello[i];
    return { 96, page == SetupPage::Look ? three[i] : page == SetupPage::Size ? four[i] : two[i], 520, 108 };
}
static const Spot BackSpot = { 96, 942, 270, 72 }, NextSpot = { 1504, 942, 320, 72 };
static bool Page(const std::string &name)       // slices the pages draw themselves; all others belong to the battle display
{
    std::string s = name.compare(0, 3, "hc_") == 0 ? name.substr(3) : name;
    for (const char *own : { "b_party", "b_row", "f_", "su_", "c_su_", "chip_46", "t_row_", "p_opt_", "bl_talk_box" })
        if (s.compare(0, std::strlen(own), own) == 0) return true;
    return false;
}
// The slices `name` (an H3 has three) whose shape is at `p`: 0 none, 1 one whole plate.
static int PlatesAt(const std::vector<Op> &ops, const std::string &name, const Spot &p)
{
    const UI::Slices::Info *s = UI::Slices::Find(name.c_str());
    CHECK(s != nullptr);
    if (s == nullptr) return 0;
    float x0 = 1e9f, x1 = -1e9f;
    int n = 0;
    for (const Op &o : ops)
        if (o.kind == Op::Slice && o.s == name && std::fabs(o.b.y0 - (p.y + s->oy)) < 0.6f && std::fabs(o.b.y1 - o.b.y0 - s->pngH) < 0.6f && o.b.x1 > p.x && o.b.x0 < p.x + p.w)
        {
            x0 = std::min(x0, o.b.x0); x1 = std::max(x1, o.b.x1); n++;
        }
    if (n == 0) return 0;
    CHECK(n == 3 && std::fabs(x0 - (p.x + s->ox)) < 0.6f && std::fabs(x1 - (p.x + p.w + s->pngW - s->shapeW + s->ox)) < 0.6f);
    return 1;
}
static int ShapesAt(const std::vector<Op> &ops, Op::Kind kind, const Spot &p, float by)
{
    int n = 0;
    for (const Op &o : ops)
        n += o.kind == kind && std::fabs(o.b.x0 - (p.x - by)) < 0.6f && std::fabs(o.b.y0 - (p.y - by)) < 0.6f && std::fabs(o.b.x1 - (p.x + p.w + by)) < 0.6f && std::fabs(o.b.y1 - (p.y + p.h + by)) < 0.6f;
    return n;
}
static Box WindowOf(SetupPage page, int option)
{
    if (page != SetupPage::Shape) return { 704, 252, 1824, 882 };
    return option == 0 ? Box{ 816, 315, 1712, 819 } : Box{ 704, 315, 1824, 819 };
}
static bool Inner(const Op &o) { return o.clip.x1 - o.clip.x0 < 1200.f; }   // drawn through the preview's window

static void Layout(const std::string &where, const SetupView &v, const std::vector<Op> &ops)
{
    const auto bad = [&](const std::string &what) { if (s_problems++ < 40) std::printf("  %s: %s\n", where.c_str(), what.c_str()); };
    const SetupPage page = v.page;
    const int look = v.at[(int)SetupPage::Look], at = v.at[(int)page];
    const std::string pre = look == SetupHoney ? "hc_" : "";
    const bool classic = look == SetupClassic, hello = page == SetupPage::Hello, done = page == SetupPage::Done;

    // The plates: each option at rest or chosen, never both.
    for (int i = 0; i < SetupOptions(page); i++)
    {
        const Spot p = OptionSpot(page, i);
        const bool on = i == at;
        if (classic)
        {
            CHECK(ShapesAt(ops, Op::Shade, p, 0.f) == (on ? 1 : 0));
            CHECK(ShapesAt(ops, Op::Fill, p, 5.f) == (on ? 1 : 0));
            CHECK(ShapesAt(ops, Op::Stroke, p, 3.f) == (on ? 0 : 1));
            continue;
        }
        const std::string rest = hello ? (look == SetupHoney ? "hc_t_row_640x84" : "t_row_624x84") : pre + "b_party";
        const std::string gold = hello ? (look == SetupHoney ? "hc_p_opt_640x84_gold_sel" : "p_opt_624x84_gold_sel") : pre + "b_party_gold_sel";
        CHECK(PlatesAt(ops, rest, p) == (on ? 0 : 1) && PlatesAt(ops, gold, p) == (on ? 1 : 0));
    }
    if (classic) CHECK(ShapesAt(ops, Op::Shade, NextSpot, 0.f) == 1 && ShapesAt(ops, Op::Stroke, BackSpot, 3.f) == (hello ? 0 : 1));
    else CHECK(PlatesAt(ops, pre + "b_row_gold", NextSpot) == 1 && PlatesAt(ops, pre + "b_row", BackSpot) == (hello ? 0 : 1));

    // The dots.
    int dots = 0, now = 0;
    for (const Op &o : ops)
        if (o.kind == Op::Fill && std::fabs((o.b.y0 + o.b.y1) / 2.f - 978.f) < 0.6f && o.b.x0 > 700.f && o.b.x1 < 1220.f)
        {
            dots += o.b.x1 - o.b.x0 < 30.f;
            if ((o.colour & 0xFFFFFF) == 0x3FD2FF) now = (int)std::lround(((o.b.x0 + o.b.x1) / 2.f - 960.f) / 46.f + (v.shapes ? 2.5f : 2.f)) + 1;
        }
    CHECK(dots == (v.shapes ? 6 : 5) && now == (int)page + 1 - (done && !v.shapes ? 1 : 0));

    // Slices, and which look they belong to.
    int skips = 0, flowers = 0, pictures = 0;
    for (const Op &o : ops)
    {
        CHECK(o.kind != Op::Image && o.kind != Op::Asset);
        if (o.kind != Op::Slice) continue;
        s_slicesUsed.insert(o.s);
        CHECK(UI::Slices::Find(o.s.c_str()) != nullptr);
        if (o.s != "chip_46" && Page(o.s) && o.s.find("su_phone") == std::string::npos) CHECK((o.s.compare(0, 3, "hc_") == 0) == (look == SetupHoney) && (o.s.compare(0, 2, "c_") == 0) == classic);
        skips += o.s == "chip_46";
        flowers += o.s.find("f_title") != std::string::npos || o.s.find("f_corner") != std::string::npos;
        pictures += o.s.find("su_view") != std::string::npos || o.s.find("su_phone") != std::string::npos;
    }
    CHECK(skips == (done ? 0 : 3) && pictures == (Sky(page) ? 0 : 1) && flowers == (classic || hello || page == SetupPage::Shape ? 0 : 1));

    // Texts: each in its room, none on another. Those of the battle display have their own tests.
    std::vector<const Op *> texts;
    float skipLeft = 1824.f;
    for (const Op &o : ops) if (o.kind == Op::Slice && o.s == "chip_46") skipLeft = std::min(skipLeft, o.b.x0);
    for (const Op &t : ops)
    {
        if (t.kind != Op::Text || Inner(t)) continue;
        texts.push_back(&t);
        if (t.size < s_smallest) { s_smallest = t.size; s_smallestText = t.s + " (" + where + ")"; }
        const float mid = t.base - 0.355f * t.size;
        const auto in = [&](const char *what, const Box &room) { if (!In(t.b, room, 1.2f)) bad(std::string(what) + " \"" + t.s + "\" outside its room"); };
        if (mid > 940.f)
            in("a button below", t.b.x1 < 400.f ? Box{ 96 + 20, 942, 366 - 20, 1014 } : Box{ 1504 + 24, 942, 1824 - 24, 1014 });
        else if (mid < 110.f && t.b.x0 > skipLeft - 1.f) in("Skip", Box{ skipLeft, 60, 1824, 106 });
        else if (Sky(page) && mid < 520.f) in("a line in the middle", Box{ 300, 330, 1620, 510 });
        else if (done) in("a row's text", t.b.x0 < 630.f ? Box{ 508, 540, 608, 770 } : Box{ 638, 540, 1410, 790 });
        else if (hello)
        {
            bool found = false;
            for (int i = 0; i < 7; i++) { const Spot p = OptionSpot(page, i); found = found || In(t.b, Box{ p.x + 30, p.y + 4, p.x + p.w - 30, p.y + p.h - 4 }, 1.f); }
            if (!found) bad("\"" + t.s + "\" is on no language");
        }
        else if (mid < 150.f) in("the question", Box{ 96, 60, std::min(1536.f, skipLeft - 10.f), 160 });
        else if (mid < 215.f) in("the line under it", Box{ 98, 160, 1598, 215 });
        else if (t.b.x0 < 630.f)
        {
            bool found = false;
            for (int i = 0; i < SetupOptions(page); i++) { const Spot p = OptionSpot(page, i); found = found || In(t.b, Box{ p.x + 48, p.y + 10, p.x + 48 + 430, p.y + 98 }, 1.f); }
            if (!found) bad("\"" + t.s + "\" is on no option");
        }
        else
        {
            CHECK(page == SetupPage::Font);
            in("the font's pieces", mid < 500.f ? Box{ 812, 318, 1280, 384 } : Box{ 820, 670, 1712, 790 });
        }
        if (t.size < 16.8f) bad("\"" + t.s + "\" too small");
    }
    for (size_t i = 0; i < texts.size(); i++)
        for (size_t j = i + 1; j < texts.size(); j++)
            if (Meet(texts[i]->b, texts[j]->b)) bad("\"" + texts[i]->s + "\" on \"" + texts[j]->s + "\"");
    const auto count = [&](const std::string &s) { return (int)std::count_if(texts.begin(), texts.end(), [&](const Op *t) { return t->s == s; }); };
    CHECK(count(Words(done ? "setup.play" : "prompt.next") == "?" ? (done ? "Play" : "Next") : Words(done ? "setup.play" : "prompt.next")) == 1);
    // On gold: dark and without an outline; the others white.
    if (!done)
    {
        int gold = 0;
        for (const Op *t : texts) gold += t->colour == 0xFF00243A && t->rim == 0.f;
        CHECK(gold == 2);
    }
    // Italic in Edge and Honeycomb, upright in Classic.
    if (!Sky(page)) for (const Op *t : texts) if (t->size >= 60.f) CHECK(t->italic == !classic);
    // Each font's name in its own font, whatever is chosen (the test's own game font stands for the game's).
    if (page == SetupPage::Font)
        for (const Op *t : texts)
        {
            if (std::fabs(t->base - 0.355f * t->size - 493.f) < 12.f && t->b.x0 < 630.f) CHECK(!t->game);
            if (std::fabs(t->base - 0.355f * t->size - 639.f) < 12.f && t->b.x0 < 630.f) CHECK(t->game);
        }
}

// --- The battle display in the preview ---
// Nothing of it leaves its window, wherever the page is on its way and whatever the picture's shape.
// `slide`: so far it may still be moved to either side.
static void Inside(const SetupView &v, const std::vector<Op> &ops, float slide = 0.f)
{
    const float k = UI::Design::Fit();
    const bool pic = v.page == SetupPage::Look || v.page == SetupPage::Size || v.page == SetupPage::Shape;
    if (!pic) { for (const Op &o : ops) CHECK(!Inner(o)); return; }
    const Box w = WindowOf(v.page, v.at[(int)v.page]);
    const Box room = { 960 + (w.x0 - slide - 960) * k, 540 + (w.y0 - 540) * k, 960 + (w.x1 + slide - 960) * k, 540 + (w.y1 - 540) * k };
    int seen = 0;
    for (const Op &o : ops)
    {
        if (o.kind == Op::Clip) continue;
        if (Inner(o)) { CHECK(In(o.clip, room, 0.8f)); seen++; }
        else if (o.kind == Op::Slice) CHECK(Page(o.s));
        else if (o.kind == Op::Text) CHECK(o.s != "Kokoro" && o.s != "Momo" && o.s != "FIGHT");
    }
    CHECK(seen > 15 || slide > 0.f);        // on its way in it starts from nothing
}

// Back in battle: the same drawing by itself, scaled by hand.
static void TheRealOne(void)
{
    using Hud::Look;
    const struct { SetupPage page; int option; float k; } cases[] = { { SetupPage::Look, -1, .58333f }, { SetupPage::Size, 0, .58333f }, { SetupPage::Size, 1, .46667f }, { SetupPage::Size, 2, .37917f },
                                                                      { SetupPage::Size, 3, .58333f }, { SetupPage::Shape, 0, .37333f }, { SetupPage::Shape, 1, .37333f } };
    for (int honey = 0; honey < 2; honey++)
        for (const auto &c : cases)
        {
            const SetupView v = ViewOf(c.page, honey, c.option);
            const Box w = WindowOf(c.page, v.at[(int)c.page]);
            const std::vector<Op> ops = Draw(v);
            const std::vector<Op> real = Ops([&](UI::Canvas &canvas) { Hud::DrawCommands(canvas, Hud::CommandTr(), honey ? Look::E : Look::D, 0, Hud::Clock()); });
            int found = 0, all = 0;
            for (const Op &r : real)
            {
                if (r.kind != Op::Slice && r.kind != Op::Text) continue;
                all++;
                const Box want = { w.x1 + (r.b.x0 - 1920) * c.k, w.y1 + (r.b.y0 - 1080) * c.k, w.x1 + (r.b.x1 - 1920) * c.k, w.y1 + (r.b.y1 - 1080) * c.k };
                for (const Op &o : ops)
                    if (o.kind == r.kind && o.s == r.s && Inner(o) && std::fabs(o.b.x0 - want.x0) < 1.2f && std::fabs(o.b.y0 - want.y0) < 1.2f && std::fabs(o.b.y1 - want.y1) < 1.2f
                        && (o.kind == Op::Text || std::fabs(o.b.x1 - want.x1) < 1.2f)) { found++; break; }
            }
            CHECK(all >= 8 && found == all);
            // Thin bars only for Minimal.
            const bool thin = c.page == SetupPage::Size && c.option == 3;
            int strips = 0, plates = 0;
            for (const Op &o : ops)
            {
                if (o.kind != Op::Slice || !Inner(o)) continue;
                strips += o.s.find("bl_strip") != std::string::npos;
                plates += o.s.find("hp_foe_") == 0 || o.s.find("hp_player_") == 0 || o.s.find("hc_plate_") == 0;
            }
            CHECK(thin ? strips > 0 && plates == 0 : strips == 0 && plates >= 2);
            // The plates keep their corners: the foe's name near the top right, yours at the bottom left.
            for (const Op &o : ops)
            {
                if (o.kind != Op::Text || !Inner(o)) continue;
                if (o.s == "Kokoro") CHECK(o.b.y0 < w.y0 + 90.f && o.b.x1 > (w.x0 + w.x1) / 2.f);
                if (o.s == "Momo") CHECK(o.b.y1 > w.y1 - 140.f && o.b.x0 < (w.x0 + w.x1) / 2.f);
            }
        }
}

// Record's Nest on its own.
static void Nesting(void)
{
    using namespace OneScreen::UI;
    const auto nest = [](float k, float alpha, int radius) {
        return Ops([&](Canvas &canvas) {
            const int slot = canvas.RecordSlot();
            Record::Wide(slot);
            const u32 mark = Record::Mark(slot);
            Record::Wide(slot);
            Record::Tag(slot, 5, 100);
            Record::FillRectF(slot, 10, 20, 100, 40, 8, Rgb(1, 2, 3, 200));
            Record::FillRectF(slot, 110, 20, 33, 40, 0, Rgb(1, 2, 3, 200));
            Record::Clip(slot, Rect{ 0, 0, 50, 300 });
            Record::Slice(slot, "su_view_1120x630", 10, 20, 100, 40, Rect{ 0, 0, 10, 10 }, 255);
            Record::Clip(slot, Rect{ 300, 0, 50, 30 });
            Record::Line(slot, 0, 0, 10, 10, 2, Rgb(9, 9, 9));
            Record::Nesting n;
            n.k = k; n.fromX = 0; n.fromY = 0; n.toX = 200; n.toY = 100; n.x = 210; n.y = 100; n.w = 50; n.h = 60; n.radius = radius; n.alpha = alpha;
            Record::Nest(slot, mark, n);
            Record::FillRectF(slot, 1, 1, 1, 1, 0, Rgb(1, 2, 3));
        });
    };
    const auto X = [](float x) { return x * 4.5f + 60.f; };
    const auto Y = [](float y) { return y * 4.5f; };
    const std::vector<Op> ops = nest(0.5f, 0.5f, 6);
    std::vector<Op> d;
    for (const Op &o : ops) if (o.kind != Op::Clip) d.push_back(o);
    CHECK(d.size() == 5);
    if (d.size() != 5) return;
    CHECK(std::fabs(d[0].b.x0 - X(205)) < 0.1f && std::fabs(d[0].b.y0 - Y(110)) < 0.1f && std::fabs(d[0].b.x1 - X(255)) < 0.1f && std::fabs(d[0].b.y1 - Y(130)) < 0.1f);
    CHECK(d[0].b.x1 == d[1].b.x0);                         // what touched still touches
    CHECK(std::fabs(d[0].radius - Y(4)) < 0.1f && d[0].colour >> 24 == 100);
    CHECK(d[2].alpha == 128);
    const Box window = { X(210), Y(100), X(260), Y(160) };
    CHECK(In(d[0].clip, window, 0.1f) && In(window, d[0].clip, 0.1f));
    CHECK(In(d[2].clip, window, 0.1f) && std::fabs(d[2].clip.x1 - X(225)) < 0.1f);   // a clip inside is cut to the window
    CHECK(d[3].clip.x1 <= d[3].clip.x0 || !Meet(d[3].clip, window));                 // and one beside it shows nothing
    CHECK(std::fabs(d[3].size - Y(1)) < 0.1f);
    int tags = 0, wides = 0;
    for (size_t at = 0; at + 4 <= s_raw.size(); at += s_raw[at + 1] * 4u) { tags += s_raw[at] == Record::OpTag; wides += s_raw[at] == Record::OpWide; }
    CHECK(tags == 0 && wides == 1);
    CHECK(nest(0.5f, 0.f, 0).size() == 1);      // nothing left of it but what came after
}

// --- The pages ---
struct Log { std::vector<std::pair<int, int>> shown, saved; };
static Log s_log;
static Settings s_use;                          // the settings in use, as the game would have them
static Settings s_file;                         // and as they are in the file
static Settings s_own;                          // and as they were before the setup
static void Apply(Settings &to, SetupPage page, int option)
{
    if (option == SetupOwn) { if (page == SetupPage::Hello) std::snprintf(to.language, sizeof(to.language), "%s", s_own.language); }
    else if (page == SetupPage::Hello) std::snprintf(to.language, sizeof(to.language), "%s", SettingsMenu::LanguageCode(option));
    else CHECK(SettingsMenu::Set(to, SetupRow(page), SetupRowValue(page, option)));
}
static void OnShow(SetupPage page, int option) { s_log.shown.push_back({ (int)page, option }); Apply(s_use, page, option); }
static void OnSave(SetupPage page, int option) { s_log.saved.push_back({ (int)page, option }); Apply(s_file, page, option); }
static bool Same(const Settings &a, const Settings &b)
{
    for (int p = 1; p < 5; p++) if (SettingsMenu::Get(a, SetupRow((SetupPage)p)) != SettingsMenu::Get(b, SetupRow((SetupPage)p))) return false;
    return std::strcmp(a.language, b.language) == 0;
}
static FirstSetup Opened(const Settings &from, bool shapes)
{
    s_log = Log();
    s_use = s_file = s_own = from;
    FirstSetup s;
    FirstSetup::Hooks hooks;
    hooks.show = OnShow; hooks.save = OnSave;
    s.Open(from, shapes, hooks);
    return s;
}
static void Pages(void)
{
    using K = SetupKey;
    const Settings fresh;
    // A new player: Follow the game, Alola Edge, Nunito, Small, 16:9.
    {
        FirstSetup s = Opened(fresh, true);
        const int *at = s.View().at;
        CHECK(s.Up() && s.View().page == SetupPage::Hello && at[0] == 0 && at[1] == SetupEdge && at[2] == 0 && at[3] == 1 && at[4] == 0);
        CHECK(s_log.shown.empty() && s_log.saved.empty());
    }
    // Everything else: on their own settings.
    {
        Settings own;
        Apply(own, SetupPage::Hello, 6); Apply(own, SetupPage::Look, SetupClassic); Apply(own, SetupPage::Font, 1); Apply(own, SetupPage::Size, 3); Apply(own, SetupPage::Shape, 1);
        CHECK(own.uiStyle == UiStyle::Current && own.gameFont && std::string(own.language) == "pt-BR" && own.aspect > 2.f);
        FirstSetup s = Opened(own, true);
        const int *at = s.View().at;
        CHECK(at[0] == 6 && at[1] == SetupClassic && at[2] == 1 && at[3] == 3 && at[4] == 1);
        // Straight through with A: nothing was changed, so nothing is written.
        for (int i = 0; i < 5; i++) s.Press(K::Next);
        CHECK(s.View().page == SetupPage::Done && s_log.shown.empty() && s_log.saved.empty() && Same(s_file, own) && Same(s_use, own));
        s.Press(K::Skip);
        CHECK(!s.Leaving());                    // no Skip on the last page
        s.Press(K::Next);
        CHECK(s.Leaving() && s.Up() && s_log.saved.empty());
        s.Press(K::Back); s.Press(K::Next); s.Tap(200.f, 100.f);
        CHECK(s.View().page == SetupPage::Done && s_log.saved.empty());         // on its way out nothing counts
        for (int i = 0; i < 20; i++) s.Tick(1 / 60.f, 0);
        CHECK(!s.Up());
    }
    // The ini names of what is saved.
    for (const auto &w : std::vector<std::tuple<SetupPage, int, std::string>>{ { SetupPage::Look, 0, "ui_style=d" }, { SetupPage::Look, 1, "ui_style=e" }, { SetupPage::Look, 2, "ui_style=current" },
             { SetupPage::Font, 0, "ui_font=nunito" }, { SetupPage::Font, 1, "ui_font=original" }, { SetupPage::Size, 0, "battle_size=medium" }, { SetupPage::Size, 1, "battle_size=small" },
             { SetupPage::Size, 2, "battle_size=extra_small" }, { SetupPage::Size, 3, "battle_size=minimal" }, { SetupPage::Shape, 0, "aspect=16:9" }, { SetupPage::Shape, 1, "aspect=21:9" } })
    {
        SettingsMenu::IniWrite out[2];
        const int n = SettingsMenu::IniWrites(SetupRow(std::get<0>(w)), SetupRowValue(std::get<0>(w), std::get<1>(w)), out);
        CHECK(n == 1 && std::string(out[0].key) + "=" + out[0].value == std::get<2>(w));
        Settings s;
        Apply(s, std::get<0>(w), std::get<1>(w));
        CHECK(SetupOption(std::get<0>(w), s) == std::get<1>(w));
    }
    // Page 1's grid: every key from every place.
    static const int grid[7][4] = { { 0, 2, 0, 0 }, { 0, 4, 1, 2 }, { 0, 5, 1, 3 }, { 0, 6, 2, 3 }, { 1, 4, 4, 5 }, { 2, 5, 4, 6 }, { 3, 6, 5, 6 } };
    for (int from = 0; from < 7; from++)
        for (int k = 0; k < 4; k++)
        {
            Settings own;
            Apply(own, SetupPage::Hello, from);
            FirstSetup s = Opened(own, true);
            s.Press((K)k);
            CHECK(s.View().at[0] == grid[from][k]);
            CHECK(s_log.shown.size() == (grid[from][k] != from ? 1u : 0u) && s_log.saved.empty());
        }
    // The other pages: up and down without going round, left and right nothing.
    for (int page = 1; page < 5; page++)
    {
        FirstSetup s = Opened(fresh, true);
        for (int i = 0; i < page; i++) s.Press(K::Next);
        const int n = SetupOptions((SetupPage)page);
        for (int i = 0; i < 6; i++) s.Press(K::Up);
        CHECK(s.View().at[page] == 0);
        s.Press(K::Left); s.Press(K::Right);
        CHECK(s.View().at[page] == 0);
        for (int i = 1; i < 8; i++) { s.Press(K::Down); CHECK(s.View().at[page] == std::min(i, n - 1) && SetupOption((SetupPage)page, s_use) == std::min(i, n - 1)); }
        CHECK(s_log.saved.empty());
    }
    // Skip on every page, with something else under the cursor: the pages before stay, the open one goes back.
    for (int shapes = 0; shapes < 2; shapes++)
        for (int page = 0; page < 5; page++)
        {
            if (page == 4 && !shapes) continue;
            FirstSetup s = Opened(fresh, shapes != 0);
            Settings want = fresh;
            for (int p = 0; p < page; p++)
            {
                s.Press(K::Down);
                Apply(want, (SetupPage)p, s.View().at[p]);
                s.Press(K::Next);
            }
            CHECK((int)s.View().page == page);
            s.Press(page == 0 || s.View().at[page] == 0 ? K::Down : K::Up);
            CHECK(!Same(s_use, want));
            s.Press(K::Skip);
            CHECK(s.Leaving() && Same(s_use, want) && Same(s_file, want) && (int)s_log.saved.size() == page);
            if (page == 0) CHECK(Same(s_use, fresh) && s_log.saved.empty());
        }
    // The shape's page only where there is one; both ways.
    for (int shapes = 0; shapes < 2; shapes++)
    {
        FirstSetup s = Opened(fresh, shapes != 0);
        std::string way;
        for (int i = 0; i < 8 && s.View().page != SetupPage::Done; i++) { way += std::to_string((int)s.View().page); s.Press(K::Next); }
        CHECK(way == (shapes ? "01234" : "0123") && s.View().page == SetupPage::Done);
        way.clear();
        for (int i = 0; i < 8; i++) { s.Press(K::Back); way += std::to_string((int)s.View().page); }
        CHECK(way == (shapes ? "43210000" : "32100000") && s.Up() && !s.Leaving());
    }
    // Any way through, keys and taps mixed, against the rules written down once more.
    unsigned seed = 7;
    const auto dice = [&](int n) { seed = seed * 1103515245u + 12345u; return (int)((seed >> 16) % (unsigned)n); };
    for (int round = 0; round < 600; round++)
    {
        Settings own;
        const bool shapes = dice(2) != 0;
        for (int p = 0; p < 5; p++) Apply(own, (SetupPage)p, dice(SetupOptions((SetupPage)p)));
        FirstSetup s = Opened(own, shapes);
        int page = 0, live[5], kept[5], saves = 0;
        for (int p = 0; p < 5; p++) live[p] = kept[p] = SetupOption((SetupPage)p, own);
        const auto turn = [&](int by) { page += by; if (page == 4 && !shapes) page += by; };
        for (int step = 0; step < 40 && !s.Leaving(); step++)
        {
            const int k = dice(12);
            for (int f = 0; f < 30; f++) s.Tick(1 / 60.f, 0);
            bool gone = false;
            if (k < 4)
            {
                s.Press((K)k);
                if (page == 0) live[0] = grid[live[0]][k];
                else if (page < 5 && k < 2) live[page] = std::max(0, std::min(SetupOptions((SetupPage)page) - 1, live[page] + (k == 0 ? -1 : 1)));
            }
            else if (k < 7 && page < 5)
            {
                const int i = dice(SetupOptions((SetupPage)page));
                const Spot p = OptionSpot((SetupPage)page, i);
                s.Tap((p.x + p.w / 2) / 4.5f - 13.333f, (p.y + p.h / 2) / 4.5f);
                live[page] = i;
            }
            else if (k < 10)
            {
                if (k == 9) s.Tap((1504 + 160) / 4.5f - 13.333f, 978 / 4.5f); else s.Press(K::Next);
                if (page == 5) gone = true;
                else { saves += kept[page] != live[page]; kept[page] = live[page]; turn(1); }
            }
            else if (k == 10)
            {
                if (dice(2)) s.Tap(231 / 4.5f - 13.333f, 978 / 4.5f); else s.Press(K::Back);
                if (page > 0) { if (page < 5) live[page] = kept[page]; turn(-1); }
            }
            else if (dice(4) == 0)
            {
                if (dice(2)) s.Tap(1780 / 4.5f - 13.333f, 83 / 4.5f); else s.Press(K::Skip);
                if (page < 5) { live[page] = kept[page]; gone = true; }
            }
            CHECK((int)s.View().page == page && s.Leaving() == gone && (int)s_log.saved.size() == saves);
            for (int p = 0; p < 5; p++) CHECK(s.View().at[p] == live[p] && SetupOption((SetupPage)p, s_use) == live[p] && SetupOption((SetupPage)p, s_file) == kept[p]);
        }
    }
    // A double tap on Next, Back or an option turns one page, also with reduced motion and without; the keys never wait.
    for (int motion = 0; motion < 3; motion++)
        for (int page = 0; page < 5; page++)
            for (bool back : { false, true })
            {
                if (back && page == 0) continue;
                FirstSetup s = Opened(fresh, true);
                for (int i = 0; i < page; i++) s.Press(K::Next);
                for (int f = 0; f < 60; f++) s.Tick(1 / 60.f, motion);
                const float x = (back ? 231.f : 1664.f) / 4.5f - 13.333f, y = 978 / 4.5f;
                const size_t saved = s_log.saved.size();
                const int next = page + (back ? -1 : 1);
                s.Tap(x, y);
                CHECK((int)s.View().page == next);
                for (int f = 0; f < 22; f++) { s.Tick(1 / 60.f, motion); s.Tap(x, y); }
                CHECK((int)s.View().page == next && s.Up() && !s.Leaving() && s_log.saved.size() == saved);
                for (int f = 0; f < 4; f++) s.Tick(1 / 60.f, motion);
                s.Tap(1664.f / 4.5f - 13.333f, y);
                CHECK(next == 5 ? s.Leaving() : (int)s.View().page == next + 1);
                FirstSetup keys = Opened(fresh, true);
                keys.Press(K::Next); keys.Press(K::Next);
                CHECK(keys.View().page == SetupPage::Font);
            }
    // Nothing before it is open.
    FirstSetup none;
    none.Press(K::Next); none.Tap(300.f, 215.f); none.Tick(1.f, 0);
    CHECK(!none.Up() && !none.TakeRedraw());
}

// --- A player who updates: an old settings file, whatever is pressed in the setup ---
// The file as main.cpp keeps it (OptionsScreenShape, SettingsMenuApply, SettingsMenuLanguage: one key each, through SetIniValue).
static std::string s_ini;
static void WriteIni(SetupPage page, int option)
{
    OnSave(page, option);
    if (page == SetupPage::Hello)
    {
        const std::string code = SettingsMenu::LanguageCode(option);
        s_ini = SetIniValue(s_ini, "display", "language", code.empty() ? "auto" : code);
        return;
    }
    SettingsMenu::IniWrite out[2];
    const int n = SettingsMenu::IniWrites(SetupRow(page), SetupRowValue(page, option), out);
    CHECK(n == 1);
    for (int i = 0; i < n; i++) s_ini = SetIniValue(s_ini, out[i].section, out[i].key, out[i].value);
}
static Settings Parsed(const std::string &text) { std::vector<std::string> w; const Settings s = ParseSettings(text, w); CHECK(w.empty()); return s; }
static void Update(void)
{
    using K = SetupKey;
    const std::string rest = "; mine\n[controls]\nglyphs = xbox\n\n[battle]\nlayout = rail\nbattle_size = medium ; big\n\n[display]\nfps60 = off\n";
    struct Old { const char *lines; int offered; };             // the pages that offer the file's value, as bits
    const Old olds[] = { { "", 31 }, { "aspect = off\n", 15 }, { "aspect = 1.6\n", 15 }, { "aspect = 2.2222\n", 15 }, { "aspect = 16:9\n", 31 }, { "aspect = 21:9\n", 31 },
                         { "language = pt-br\n", 31 }, { "language = PT-BR ; Brasil\n", 31 }, { "language = ja\n", 30 }, { "language = zh-Hant\naspect = 0\n", 14 },
                         { "language = auto\n", 31 }, { "ui_style = honeycomb\nui_font = Original\n", 31 } };
    unsigned seed = 11;
    const auto dice = [&](int n) { seed = seed * 1103515245u + 12345u; return (int)((seed >> 16) % (unsigned)n); };
    for (const Old &old : olds)
    {
        const std::string text = rest + old.lines;
        const Settings was = Parsed(text);
        for (int p = 0; p < 5; p++) CHECK(SetupOffers((SetupPage)p, was) == ((old.offered >> p & 1) != 0));
        const auto open = [&](bool shapes) {
            FirstSetup s = Opened(was, shapes);
            FirstSetup::Hooks hooks;
            hooks.show = OnShow; hooks.save = WriteIni;
            s.Open(was, shapes, hooks);
            s_ini = text;
            return s;
        };
        const auto asWas = [&] { return s_ini == text && std::strcmp(s_use.language, was.language) == 0 && Same(s_use, was); };
        // Next on every page; Next with a look at something else and back by Back; Skip and the app gone with something else under the cursor.
        for (int shapes = 0; shapes < 2; shapes++)
        {
            FirstSetup s = open(shapes != 0);
            for (int i = 0; i < 8; i++) { s.Press(K::Next); CHECK(asWas()); }
            for (int page = 0; page < 4 + shapes; page++)
                for (int how = 0; how < 3; how++)
                {
                    FirstSetup t = open(shapes != 0);
                    for (int i = 0; i < page; i++) t.Press(K::Next);
                    t.Press(t.View().at[page] == 0 ? K::Down : K::Up);
                    CHECK(s_ini == text);
                    if (how == 0) { t.Press(K::Back); if (page > 0) t.Press(K::Next); else t.Press(K::Skip); }
                    else if (how == 1) t.Press(K::Skip);
                    else { t.Drop(); CHECK(!t.Up()); }
                    CHECK(asWas());
                }
        }
        // A value the page doesn't offer: the option it stands on is taken when the player has moved away and back, not before.
        for (int page : { 0, 4 })
        {
            FirstSetup s = open(true);
            for (int i = 0; i < page; i++) s.Press(K::Next);
            const int at = s.View().at[page];
            s.Press(at == 0 ? K::Down : K::Up);
            for (int i = 0; i < 4 && s.View().at[page] != at; i++) s.Press(at == 0 ? K::Up : K::Down);
            if (s.View().at[page] != at) continue;
            s.Press(K::Next);
            CHECK(s_log.saved.size() == ((old.offered >> page & 1) ? 0u : 1u));
            CHECK(SetupOffers((SetupPage)page, Parsed(s_ini)) && SetupOption((SetupPage)page, Parsed(s_ini)) == at);
        }
        // Any way through, closed at any moment: the file differs only in the keys of pages left with something else.
        for (int round = 0; round < 200; round++)
        {
            const bool shapes = dice(2) != 0;
            FirstSetup s = open(shapes);
            const int steps = dice(30);
            for (int i = 0; i < steps && !s.Leaving(); i++) s.Press((K)(dice(9) < 8 ? dice(6) : 6));
            const Settings now = Parsed(s_ini);
            int changed = 0;
            for (const auto &w : s_log.saved) changed |= 1 << w.first;
            for (int p = 0; p < 5; p++)
                if ((changed >> p & 1) == 0)
                {
                    if (p == 0) CHECK(std::strcmp(now.language, was.language) == 0);
                    else if (p == 4) CHECK(now.aspect == was.aspect);
                    else CHECK(SetupOption((SetupPage)p, now) == SetupOption((SetupPage)p, was));
                }
            if (changed == 0) CHECK(s_ini == text);
            CHECK(now.glyphs == was.glyphs && now.battleLayout == was.battleLayout && now.fps60 == was.fps60 && now.setupShown == was.setupShown);
            CHECK(s_ini.compare(0, 7, "; mine\n") == 0);
            s.Drop();
            if (s_log.saved.empty()) CHECK(asWas());
        }
    }
}

// --- Motion ---
static void Motion(void)
{
    using K = SetupKey;
    size_t most = 0;
    for (int motion = 0; motion < 3; motion++)
        for (int look = 0; look < 3; look++)
        {
            Settings own;
            Apply(own, SetupPage::Look, look);
            FirstSetup s = Opened(own, true);
            const auto now = [&] { const std::vector<Op> ops = Draw(s.View(), s.Clock()); most = std::max(most, s_raw.size()); return ops; };
            const auto still = [&] { SetupClock c = s.Clock(); c.turned = c.moved = c.restyled = 100.f; SetupView v = s.View(); Draw(v, c); return s_raw; };
            CHECK(s.TakeRedraw());
            s.Tick(1 / 60.f, motion);
            now();
            CHECK(s_raw == still());                        // it stands there at once: only its pages move
            // At rest nothing is drawn again.
            for (int i = 0; i < 5; i++) { s.Tick(1 / 60.f, motion); if (i > 1) CHECK(!s.TakeRedraw()); else s.TakeRedraw(); }
            const auto settle = [&](int frames) {
                std::vector<u8> last;
                int moved = 0;
                for (int f = 0; f < 60; f++)
                {
                    s.Tick(1 / 60.f, motion);
                    if (!s.TakeRedraw()) { CHECK(last == still()); break; }
                    const std::vector<Op> ops = now();
                    SetupView drawn = s.View();
                    if (motion != 2 && s.Clock().turned < 0.1f) drawn.page = drawn.before;      // the old page on its way out
                    Inside(drawn, ops, 40.f);
                    if (s_raw != last) moved++;
                    last = s_raw;
                }
                CHECK(motion == 2 ? moved == 1 : std::abs(moved - frames) <= 2);
            };
            // A turn on: the picture's pages one by one. Reduced: nothing changes its place.
            for (int page = 0; page < 5; page++)
            {
                s.Press(K::Next);
                CHECK(SetupMoving(s.View(), s.Clock()) == (motion != 2));
                if (motion == 1)
                    for (float t : { 0.12f, 0.2f })
                    {
                        SetupClock c = s.Clock();
                        c.turned = 100.f;
                        const std::vector<Op> end = Draw(s.View(), c);
                        c.turned = t;
                        for (const Op &o : Draw(s.View(), c))
                        {
                            if (o.kind != Op::Text) continue;
                            bool same = false;
                            for (const Op &e : end) same = same || (e.kind == Op::Text && e.s == o.s && std::fabs(e.b.x0 - o.b.x0) < 0.01f && std::fabs(e.b.y0 - o.b.y0) < 0.01f);
                            CHECK(same || (page == 4 && o.b.y1 < 110.f && o.b.x0 > 1500.f));    // Skip fades away for the last page
                        }
                    }
                const int frames = 18;
                std::vector<u8> last;
                for (int f = 0; f < 40; f++)
                {
                    s.Tick(1 / 60.f, motion);
                    if (!s.TakeRedraw()) { CHECK(motion == 2 || std::abs(f - frames) <= 2); CHECK(last == still()); break; }
                    const std::vector<Op> ops = now();
                    // Next stays where it is, whole.
                    for (const Op &o : ops)
                        if (o.kind == Op::Text && o.b.x0 > 1504 && o.b.y0 > 942) CHECK(o.colour >> 24 == 255);
                    last = s_raw;
                }
            }
            for (int page = 5; page > 1; page--) { s.Press(K::Back); settle(18); }
            // Another look.
            CHECK(s.View().page == SetupPage::Look);
            s.Press(s.View().at[1] == 2 ? K::Up : K::Down);
            settle(15);
            // Turning round in the middle: it goes back the way it came.
            s.Press(s.View().at[1] == 2 ? K::Up : K::Down);
            for (int i = 0; i < 5; i++) s.Tick(1 / 60.f, motion);
            const float was = s.Clock().restyled;
            const int from = s.View().lookBefore;
            s.Press(from < s.View().at[1] ? K::Up : K::Down);
            CHECK(s.View().at[1] == from && (motion == 2 || std::fabs(s.Clock().restyled - (SetupLookTime - was)) < 0.001f));
            settle(motion == 2 ? 1 : 8);
            // Out: a quarter of a second, then it is gone.
            s.Press(K::Skip);
            int f = 0;
            float before = 256.f;
            for (; f < 60 && s.Up(); f++)
            {
                s.Tick(1 / 60.f, motion);
                if (!s.Up()) break;
                CHECK(s.TakeRedraw());
                float strongest = 0.f;
                for (const Op &o : now()) if (o.kind == Op::Text) strongest = std::max(strongest, (float)(o.colour >> 24));
                CHECK(strongest <= before);
                before = strongest;
            }
            CHECK(motion == 2 ? f == 0 : f >= 13 && f <= 16);
        }
    std::printf("  the longest list: %d of %d bytes\n", (int)most, (int)(UI::Record::SlotBytes - UI::Record::SlotHeader));
    CHECK(most < 28000);
}

// The crossfade: the picture is always whole. Where both looks have a plate it never gets see-through, and at both ends
// there is only one look.
static void Crossfade(void)
{
    for (int from = 0; from < 3; from++)
        for (int to = 0; to < 3; to++)
        {
            if (from == to) continue;
            SetupView v = ViewOf(SetupPage::Look, to);
            v.lookBefore = v.from = from;
            float before = -1.f;
            for (int f = 0; f <= 16; f++)
            {
                SetupClock c;
                c.restyled = c.moved = f / 60.f;
                const std::vector<Op> ops = Draw(v, c);
                Inside(v, ops);
                float seen[3] = {};
                for (const Op &o : ops)
                    if (o.kind == Op::Slice && o.s.find("su_view") != std::string::npos) seen[o.s[0] == 'h' ? 1 : o.s[0] == 'c' ? 2 : 0] = o.alpha / 255.f;
                CHECK(1.f - (1.f - seen[from]) * (1.f - seen[to]) > 0.94f);
                CHECK(seen[to] >= before);
                before = seen[to];
                if (f == 0) CHECK(seen[to] == 0.f && seen[from] == 1.f);
                if (f >= 15) CHECK(seen[to] == 1.f && seen[from] == 0.f);
            }
        }
}

// --- Picture shapes and taps ---
static void ShapesAndTaps(void)
{
    static std::vector<u8> pixels(400 * 240 * 3, 0);
    const UI::Surface fb{ pixels.data(), 3, 400 * 3, UI::PixelFormat::BGR8, 400, 240 };
    for (float shape : { 4.f / 3.f, 1.6f, 5.f / 3.f, 16.f / 9.f, 2.f, 19.5f / 9.f, 21.f / 9.f, 32.f / 9.f })
    {
        UI::Design::SetPictureAspect(shape);
        const float left = UI::Design::PictureLeft(), right = UI::Design::PictureRight(), k = UI::Design::Fit();
        const UI::Rect box = SetupBox();
        UI::Layer layer;
        CHECK(layer.Setup(fb, box, 0, nullptr, 0));
        CHECK(layer.Begin().Recording());
        layer.Hide();
        CHECK(box.w < 360 && box.y == 0 && box.h == 240);       // from 360 x 200 on the app darkens what lies behind
        for (int look = 0; look < 3; look++)
            for (int page = 0; page < 6; page++)
                for (int i = 0; i < std::max(1, SetupOptions((SetupPage)page)); i++)
                {
                    const SetupView v = ViewOf((SetupPage)page, page == 1 ? i : look, page == 1 ? -1 : i);
                    const std::vector<Op> ops = Draw(v);
                    Inside(v, ops);
                    // Everything but the background is on the picture; the background reaches both sides of it.
                    bool ground = false;
                    for (const Op &o : ops)
                    {
                        if (o.kind == Op::Shade && o.b.y1 - o.b.y0 > 1000.f) ground = o.b.x0 <= left && o.b.x1 >= right && o.b.y0 <= 0.f && o.b.y1 >= 1079.f;
                        if (Inner(o) || o.kind == Op::Clip) continue;
                        if (o.kind == Op::Text || (o.kind == Op::Slice && o.s.find("f_back") == std::string::npos && o.s != "c_su_waves_1920x320"))
                            CHECK(o.b.x0 >= left - 0.6f && o.b.x1 <= right + 0.6f && o.b.y0 >= 0.f && o.b.y1 <= 1080.f && In(o.b, o.clip, 1.f));
                    }
                    CHECK(ground == !Sky((SetupPage)page));
                }
        // Taps: every layer px is the thing drawn there, 8 px round it.
        for (int page = 0; page < 6; page++)
        {
            const SetupView v = ViewOf((SetupPage)page, 0);
            float skip = 1e9f;
            for (const Op &o : Draw(v)) if (o.kind == Op::Slice && o.s == "chip_46") skip = std::min(skip, o.b.x0);
            skip = 960.f + (skip - 960.f) / k + 1.f;        // the slice begins 1 px before its shape
            int hits = 0;
            for (int y = 0; y < 240; y++)
                for (int x = -20; x < 420; x++)
                {
                    const float px = 960.f + (x * 4.5f + 60.f - 960.f) / k, py = 540.f + (y * 4.5f - 540.f) / k;
                    SetupHit want;
                    bool edge = false;
                    const auto test = [&](const Spot &p, SetupHit h) {
                        const auto in = [&](float by) { return px >= p.x - by && px < p.x + p.w + by && py >= p.y - by && py < p.y + p.h + by; };
                        if (in(8.f)) want = h;
                        edge = edge || in(9.f) != in(7.f);
                    };
                    for (int i = 0; i < SetupOptions((SetupPage)page); i++) test(OptionSpot((SetupPage)page, i), { SetupHit::Option, i });
                    if (page > 0) test(BackSpot, { SetupHit::Back, -1 });
                    test(NextSpot, { SetupHit::Next, -1 });
                    if (page < 5) test(Spot{ skip, 60, 1824 - skip, 46 }, { SetupHit::Skip, -1 });
                    if (edge) continue;
                    const SetupHit got = SetupHitAt(v, (float)x, (float)y);
                    CHECK(got.kind == want.kind && got.option == want.option);
                    hits += got.kind != SetupHit::None;
                }
            CHECK(hits > 300);
        }
    }
    UI::Design::SetPictureAspect(16.f / 9.f);
}

// The buttons under the player's own glyphs.
static void Glyphs(void)
{
    const Settings keep = GetSettings();
    for (GlyphFamily family : { GlyphFamily::ThreeDS, GlyphFamily::Xbox, GlyphFamily::PlayStation, GlyphFamily::Nintendo })
    {
        Settings s = keep;
        s.glyphs = family;
        SetSettings(s);
        const std::vector<Op> look = Draw(ViewOf(SetupPage::Look, 0)), done = Draw(ViewOf(SetupPage::Done, 0));
        const auto has = [](const std::vector<Op> &ops, const std::string &t) { return std::any_of(ops.begin(), ops.end(), [&](const Op &o) { return o.kind == Op::Text && !Inner(o) && o.s == t; }); };
        CHECK(has(look, UI::Theme::ButtonName(UI::Theme::Button::Start, family)) && has(done, UI::Theme::ButtonName(UI::Theme::Button::Select, family)));
        if (family != GlyphFamily::PlayStation) CHECK(has(look, UI::Theme::ButtonName(UI::Theme::Button::A, family)) && has(done, UI::Theme::ButtonName(UI::Theme::Button::X, family)));
        else CHECK(!has(look, "Cross") && !has(look, "Circle"));     // drawn as signs
    }
    SetSettings(keep);
}

// --- When it comes up ---
static void Start(void)
{
    // Every state of the moment against the spec's two tables, written another way.
    int opened = 0;
    for (int bits = 0; bits < 32; bits++)
        for (int save = 0; save < 3; save++)
        {
            SetupMoment m;
            m.marked = bits & 1; m.host = bits & 2; m.title = bits & 4; m.newGame = bits & 8; m.up = bits & 16;
            m.save = (SetupMoment::Save)save;
            const bool can = (bits & 1) == 0 && (bits & 2) != 0 && (bits & 16) == 0;
            const bool place = save == SetupMoment::There ? (bits & 4) != 0 : save == SetupMoment::None ? (bits & 8) != 0 : false;
            CHECK(SetupOpens(m) == (can && place));
            opened += SetupOpens(m);
        }
    CHECK(opened == 4);

    // The pad: back only when all is up, once, and not for a finger that stays.
    LetGo go;
    CHECK(!go.On() && !go.Step(0, false));
    go.Start();
    CHECK(go.On() && !go.Step(8, false) && !go.Step(8, true) && !go.Step(0, true) && !go.Step(1, false) && go.On());
    CHECK(go.Step(0, false) && !go.On() && !go.Step(0, false));

    // The game's font: Nunito players never wait. The others until it is there, or 2 s; the clock may wrap.
    SetupFontWait wait;
    wait.Start(false, 100);
    CHECK(!wait.Waiting() && wait.Step(false, 100) && !wait.Late());
    for (u32 from : { 0u, 5000u, 0xFFFFFF00u })
    {
        wait.Start(true, from);
        CHECK(wait.Waiting() && !wait.Step(false, from) && !wait.Step(false, from + 1999) && wait.Step(true, from + 1999) && !wait.Late() && !wait.Waiting());
        wait.Start(true, from);
        CHECK(!wait.Step(false, from + 1999) && wait.Step(false, from + 2000) && wait.Late());
        CHECK(wait.Step(true, from + 3000) && wait.Late());     // opened without it: still to come with the next page
        wait.Turned();
        CHECK(!wait.Late());
    }
}

// A new player's moment, and the fade through the night's colour over the game.
static void NewGame(void)
{
    NewGameBox box;
    const auto frames = [&](int n, bool language, bool ended, bool up) { bool all = true, any = false; for (int i = 0; i < n; i++) { const bool b = box.Step(language, ended, up); all = all && b; any = any || b; } return all ? 1 : any ? -1 : 0; };
    // A message with no language screen before it: somebody's own game.
    CHECK(frames(30, false, false, true) == 0 && frames(30, false, true, true) == 0);
    // The title's moment before the language screen, the language screen with its own message, the sea, the box, the story.
    CHECK(frames(30, false, true, false) == 0 && frames(300, true, false, true) == 0 && frames(180, false, false, false) == 0);
    CHECK(frames(600, false, false, true) == 1);
    CHECK(frames(1, false, false, false) == 0 && frames(600, false, false, true) == 0);
    // "Select language" and back again; then the field without any box.
    CHECK(frames(10, true, false, false) == 0 && frames(5, false, false, false) == 0 && frames(10, true, false, false) == 0 && frames(1, false, false, true) == 1);
    CHECK(frames(10, true, false, false) == 0 && frames(5, false, true, false) == 0 && frames(5, false, false, true) == 0);

    const float dt = 1.f / 60.f;
    for (int from = 0; from < 3; from++)        // the title; over the game, leaving from the sky, from another page
        for (int off = 0; off < 2; off++)
        {
            const bool over = from > 0, still = off != 0, sky = from == 1;
            SetupVeil v;
            v.Open(over, still);
            CHECK(v.Before() == (over && !still) && v.Sky() == !v.Before() && v.Level() == 0.f);
            float was = 0.f;
            int coming = 0;
            for (int f = 0; f < 60; f++)
            {
                v.Step(dt);
                // The sky, which can only be there or not there, changes only behind the full colour.
                if (v.Before()) { coming++; CHECK(v.Level() >= was && !v.Sky()); }
                else if (coming > 0 && was > 0.f && f == coming) CHECK(v.Level() == 1.f);
                was = v.Level();
            }
            CHECK(coming == (over && !still ? 14 : 0) && v.Sky() && v.Level() == 0.f && !v.Moving());
            v.Leave(sky, still);
            bool had = v.Sky();
            int turn = -1, moving = 0;
            for (int f = 0; f < 60; f++)
            {
                v.Step(dt);
                if (had && !v.Sky()) { turn = f; CHECK(still || v.Level() == 1.f); }
                had = v.Sky();
                moving += v.Moving();
            }
            CHECK(v.Sky() == !over && !v.Moving() && v.Level() == 0.f);
            CHECK(turn == (over && sky && !still ? 7 : -1) && (moving > 0) == (over && sky && !still) && moving < 17);
        }

    // Which pages lie on the sky: the first and the last, and the others while they come from there.
    for (int p = 0; p < (int)SetupPage::Count; p++)
        CHECK(SetupOnSky(ViewOf((SetupPage)p, 0), SetupClock()) == (p == (int)SetupPage::Hello || p == (int)SetupPage::Done));
    SetupView turning = ViewOf(SetupPage::Look, 0);
    turning.before = SetupPage::Hello;
    SetupClock c;
    c.turned = 0.05f;
    CHECK(SetupOnSky(turning, c));
    c.still = true;
    CHECK(!SetupOnSky(turning, c));

    // The colour covers the whole picture, over everything, and at nothing the page is as it was.
    const std::vector<Op> plain = Draw(ViewOf(SetupPage::Look, 0));
    const std::vector<Op> veiled = Ops([](UI::Canvas &canvas) { DrawSetup(canvas, ViewOf(SetupPage::Look, 0), SetupClock(), 0.5f); });
    CHECK(veiled.size() == plain.size() + 1);
    CHECK(Ops([](UI::Canvas &canvas) { DrawSetup(canvas, ViewOf(SetupPage::Look, 0), SetupClock(), 1.f, false); }).size() == 1);
}

// "Original" before the game's font is there: the button without its word, in every look. Then the word fades in.
static void LateFont(void)
{
    const auto word = [](const std::vector<Op> &ops) {
        const Op *found = nullptr;
        for (const Op &o : ops)
            if (o.kind == Op::Text && o.b.x0 < 630.f && o.b.y0 > 585.f && o.b.y1 < 693.f) found = &o;
        return found;
    };
    for (int look = 0; look < 3; look++)
        for (int at = 0; at < 2; at++)
        {
            SetupView v = ViewOf(SetupPage::Font, look, at);
            const std::vector<Op> all = Draw(v);
            v.gameFont = false;
            const std::vector<Op> without = Draw(v);
            CHECK(word(all) != nullptr && word(all)->game && word(without) == nullptr);
            CHECK(without.size() == all.size() - 1);        // only the word is missing
            int before = 0;
            for (int f = 1; f <= 12; f++)
            {
                v.gameFont = true;
                SetupClock c;
                c.font = (float)f / 60.f;
                CHECK(SetupMoving(v, c) == (f < 12));
                const std::vector<Op> ops = Draw(v, c);
                CHECK(word(ops) != nullptr && word(ops)->game && (int)(word(ops)->colour >> 24) > before);
                before = word(ops) != nullptr ? (int)(word(ops)->colour >> 24) : 0;
            }
            CHECK(before == (int)(word(all)->colour >> 24));
            SetupClock still;
            still.still = true; still.font = 0.f;
            v.gameFont = true;
            CHECK(!SetupMoving(v, still) && word(Draw(v, still)) != nullptr && (int)(word(Draw(v, still))->colour >> 24) == before);
        }

    // The pages: it comes while page 3 is up. Choosing it works before.
    FirstSetup s = Opened(Settings(), false);
    s.GameFont(false);
    s.Tick(10.f, 0);
    s.Press(SetupKey::Next); s.Tick(10.f, 0);
    s.Press(SetupKey::Next); s.Tick(10.f, 0);
    CHECK(s.View().page == SetupPage::Font && !s.View().gameFont);
    (void)s.TakeRedraw();
    s.Press(SetupKey::Down);
    CHECK(s_use.gameFont && s.View().at[(int)SetupPage::Font] == 1);
    s.Tick(10.f, 0); (void)s.TakeRedraw(); s.Tick(1.f / 60.f, 0);
    s.GameFont(false);
    CHECK(!s.TakeRedraw());
    s.GameFont(true);
    CHECK(s.TakeRedraw() && s.View().gameFont && s.Clock().font == 0.f);
    s.Tick(0.1f, 0);
    CHECK(s.TakeRedraw() && std::fabs(s.Clock().font - 0.1f) < 0.001f);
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
    CHECK(missing == 0 && s_slicesUsed.size() >= 40);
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
    if (dump)
    {
        // Pictures: every page with every option, in English; the first page's own language each; a page turn, the looks' crossfade.
        std::fprintf(dump, "[");
        UseSet(Langs[0]);
        for (int look = 0; look < 3; look++)
            for (int page = 0; page < (int)SetupPage::Count; page++)
                for (int i = 0; i < std::max(1, SetupOptions((SetupPage)page)); i++)
                {
                    const SetupView v = ViewOf((SetupPage)page, look, page == (int)SetupPage::Look ? look : i);
                    if (page == (int)SetupPage::Look && i != look) continue;
                    if (page == (int)SetupPage::Hello)
                    {
                        const char *code = SettingsMenu::LanguageCode(i);
                        for (const LangSet &l : Langs) if (std::string(l.code) == (i == 0 ? "en" : code)) UseSet(l);
                    }
                    else UseSet(Langs[0]);
                    std::string name = std::string(LookNames[look]) + "/" + PageNames[page] + "-" + std::to_string(i);
                    if (!Sky((SetupPage)page)) name += "/opaque";
                    Dump(dump, name, Draw(v));
                }
        for (const LangSet &l : Langs)
        {
            UseSet(l);
            for (int page = 0; page < (int)SetupPage::Count; page++)
            {
                SetupView v = ViewOf((SetupPage)page, page % 3);
                const int own = SettingsMenu::LanguageIndex(l.code);
                if (own == 6) v.at[0] = own;        // the game isn't in Portuguese: these texts come only by choice
                else v.follows = SettingsMenu::LanguageName(own);
                Dump(dump, std::string("lang/") + l.code + "/" + PageNames[page] + (Sky((SetupPage)page) ? "" : "/opaque"), Draw(v));
            }
        }
        UseSet(Langs[0]);
        for (int look = 0; look < 3; look++)
            for (int f = 0; f <= 15; f++)
            {
                SetupView v = ViewOf(SetupPage::Look, (look + 1) % 3);
                v.lookBefore = v.from = look;
                SetupClock c;
                c.moved = c.restyled = f / 60.f;
                Dump(dump, std::string("cross/") + LookNames[look] + "-" + std::to_string(f) + "/opaque", Draw(v, c));
            }
        for (int f = 0; f <= 18; f++)
        {
            SetupView v = ViewOf(SetupPage::Look, 0);
            v.before = SetupPage::Hello;
            SetupClock c;
            c.turned = f / 60.f;
            Dump(dump, std::string("turn/") + std::to_string(f), Draw(v, c));
        }
        std::fprintf(dump, "]\n");
        std::fclose(dump);
        return failures ? 1 : 0;
    }
    int screens = 0;
    for (int font = 0; font < 2; font++)
    {
        UI::Design::SetGameFont(font == 1);
        for (const LangSet &l : Langs)
        {
            UseSet(l);
            // Every new word is there in every language but English, which takes the code's own.
            for (const char *key : { "setup.hello", "setup.intro", "setup.look", "setup.size.small", "setup.shape.fill", "setup.done", "setup.stars.sub" })
                CHECK((Lang::Get(key, "?") == std::string("?")) == (std::string(l.code) == "en"));
            for (int look = 0; look < 3; look++)
                for (int shapes = 0; shapes < 2; shapes++)
                    for (int page = 0; page < 6; page++)
                        for (int i = 0; i < std::max(1, SetupOptions((SetupPage)page)); i++)
                        {
                            if ((page == 1 && i != look) || (page == 4 && !shapes)) continue;
                            SetupView v = ViewOf((SetupPage)page, look, i, shapes != 0);
                            v.follows = "Portugu\u00eas (Brasil)";
                            const std::vector<Op> ops = Draw(v);
                            Layout(std::string(LookNames[look]) + "/" + (font ? "game font" : "nunito") + "/" + l.code + "/" + PageNames[page] + "-" + std::to_string(i), v, ops);
                            Inside(v, ops);
                            screens++;
                        }
        }
        UseSet(Langs[0]);
        TheRealOne();
        Crossfade();
    }
    UI::Design::SetGameFont(false);
    UseSet(Langs[1]);
    Nesting();
    Pages();
    Update();
    Motion();
    ShapesAndTaps();
    Glyphs();
    Start();
    NewGame();
    LateFont();
    Files(art);
    std::printf("  layout: %d screens, %d problems; smallest text S %.0f: %s\n", screens, s_problems, s_smallest, s_smallestText.c_str());
    CHECK(s_problems == 0);
    UI::Design::SetGameFontSource(nullptr);
    UI::PublishGameAssets(nullptr);
    std::printf("setup_styled_test: %d checks, %d failed\n", checks, failures);
    return failures ? 1 : 0;
}
