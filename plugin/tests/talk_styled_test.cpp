// The game's text box in Alola Edge and Hau'oli Honeycomb (Screens/TalkStyled.cpp), recorded as the
// host gets it. Both looks x both fonts x 6 languages:
//   - one line, two lines, the longest, with and without a name, asking, Rotom: every text inside the box, the name in its tag
//   - every slice it names is in UI/SliceTable.inc and in plugin/art/ui
//   - typing: letter by letter, no line moves or changes its size meanwhile, the arrow only at the end
//   - the typing's clock: the host's own rules (more of the same text, a line that moves up), every Text Speed
//   - the motion: at rest when it says so, Reduced only fades
//   - on six picture widths it stands in the middle and its layer holds it; clear of the choice list
//
//   talk_styled_test [lang dir] [art dir] [--dump file [--aspect a]]    (--dump: as JSON, for tools/)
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
#include "Screens/TalkStyled.hpp"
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

// The slices' shapes (their PNGs carry margins for the halo and the shadow).
static Box ShapeOf(const Op &o)
{
    const UI::Slices::Info *s = UI::Slices::Find(o.s.c_str());
    if (s == nullptr || o.src[2] != s->pngW) return o.b;
    const float kx = (o.b.x1 - o.b.x0) / s->pngW, ky = (o.b.y1 - o.b.y0) / s->pngH;
    const float x = o.b.x0 - s->ox * kx, y = o.b.y0 - s->oy * ky;
    return Box{ x, y, x + s->shapeW * kx, y + s->shapeH * ky };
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
using Screens::TalkView; using Screens::TalkClock; using Screens::TalkTyping;
struct Scene { std::string name; TalkView v; };
static const char *LookName(bool honey) { return honey ? "honeycomb" : "edge"; }
static const char *const Words[6][5] = {
    { "The wind smells of the sea today.", "You can see the whole island from up here.", "Come on, let's take the path along the beach!",
      "The lighthouse keeper says the ferry won't leave before noon,", "so we have plenty of time to look around the harbour market." },
    { "Heute riecht der Wind nach Meer.", "Von hier oben sieht man die ganze Insel.", "Komm, wir nehmen den Weg am Strand!",
      "Der Leuchtturmw\xC3\xA4rter sagt, die F\xC3\xA4hre f\xC3\xA4hrt nicht vor zw\xC3\xB6lf Uhr ab,", "also haben wir genug Zeit, uns den Hafenmarkt anzusehen." },
    { "Hoy el viento huele a mar.", "Desde aqu\xC3\xAD arriba se ve toda la isla.", "\xC2\xA1Vamos por el camino de la playa!",
      "El guardi\xC3\xA1n del faro dice que el ferri no saldr\xC3\xA1 antes del mediod\xC3\xAD" "a,", "as\xC3\xAD que tenemos tiempo de sobra para ver el mercado del puerto." },
    { "Oggi il vento profuma di mare.", "Da quass\xC3\xB9 si vede tutta l'isola.", "Dai, prendiamo il sentiero lungo la spiaggia!",
      "Il guardiano del faro dice che il traghetto non parte prima di mezzogiorno,", "quindi abbiamo tutto il tempo di visitare il mercato del porto." },
    { "Hoje o vento cheira a mar.", "Daqui de cima d\xC3\xA1 para ver a ilha toda.", "Vamos pelo caminho da praia!",
      "O faroleiro disse que a balsa n\xC3\xA3o vai sair antes do meio-dia,", "ent\xC3\xA3o temos bastante tempo para ver o mercado do porto." },
    { "Le vent sent la mer aujourd'hui.", "D'ici, on voit toute l'\xC3\xAEle.", "Allez, prenons le chemin de la plage\xC2\xA0!",
      "Le gardien du phare dit que le ferry ne partira pas avant midi,", "alors on a tout le temps de visiter le march\xC3\xA9 du port." } };
static std::vector<Scene> Scenes(int lang)
{
    using UI::Rgb;
    const auto view = [&](int a, int b, const char *name, UI::Color fill, UI::Color ink) {
        TalkView v;
        v.line1 = Words[lang][a];
        if (b >= 0) v.line2 = Words[lang][b];
        v.name = name; v.tag = fill; v.ink = ink;
        return v;
    };
    const UI::Color no = Rgb(0, 0, 0, 0);
    std::vector<Scene> out;
    out.push_back({ "one", view(0, -1, "", no, no) });
    out.push_back({ "two", view(1, 2, "", no, no) });
    out.push_back({ "long", view(3, 4, "", no, no) });
    out.push_back({ "name", view(1, 2, "Lillie", Rgb(0xD5, 0xF2, 0xF3), Rgb(0x02, 0x35, 0x38)) });
    out.push_back({ "name-one", view(0, -1, "Hau", Rgb(0xF7, 0xAC, 0x4D), Rgb(0x42, 0x27, 0x00)) });
    out.push_back({ "name-long", view(3, 4, "Professor Samson Oak", Rgb(0xF4, 0xB5, 0x81), Rgb(0x46, 0x24, 0x01)) });
    out.push_back({ "name-short", view(3, 4, "Y", Rgb(0xD8, 0xE3, 0xEE), Rgb(0x20, 0x2F, 0x3F)) });
    out.push_back({ "rotom", view(1, 2, "Rotom", Rgb(0xF4, 0x92, 0x86), Rgb(0x41, 0x12, 0x0E)) });
    out.back().v.rotom = true;
    out.push_back({ "asks", view(0, -1, "Hau", Rgb(0xF7, 0xAC, 0x4D), Rgb(0x42, 0x27, 0x00)) });
    out.back().v.choosing = true;
    out.push_back({ "widest", view(3, 4, "", no, no) });      // more than the game's own two lines ever hold
    out.back().v.line1 += " " + std::string(Words[lang][0]).substr(0, 20);
    return out;
}
static std::vector<Op> Draw(const Scene &s, bool honey, const TalkClock &c = TalkClock())
{
    return Ops([&](UI::Canvas &cv) { DrawTalk(cv, s.v, honey, c); });
}
static bool Has(const Op &o, const char *part) { return o.kind == Op::Slice && o.s.find(part) != std::string::npos; }
static int Count(const std::vector<Op> &ops, const char *part) { int n = 0; for (const Op &o : ops) n += Has(o, part); return n; }

static void LayoutOf(const std::string &where, const Scene &sc, const std::vector<Op> &ops)
{
    const auto bad = [&](const std::string &what) { if (s_problems++ < 40) std::printf("  %s: %s\n", where.c_str(), what.c_str()); };
    Box box = {}, tag = {}, flora = {}, arrow = {};
    for (const Op &o : ops)
    {
        if (o.kind == Op::Path) { tag = o.b; continue; }
        if (o.kind != Op::Slice) continue;
        s_slicesUsed.insert(o.s);
        CHECK(UI::Slices::Find(o.s.c_str()) != nullptr);
        if (Has(o, "talk_box")) box = ShapeOf(o);
        if (Has(o, "talk_flora")) flora = o.b;
        if (Has(o, "talk_next")) arrow = ShapeOf(o);
    }
    CHECK(std::fabs(box.x0 - 192.f) < 0.7f && std::fabs(box.y0 - 846.f) < 0.7f && std::fabs(box.x1 - 1728.f) < 0.7f && std::fabs(box.y1 - 1046.f) < 0.7f);
    CHECK((arrow.x1 > 0.f) == !sc.v.choosing && (tag.x1 > 0.f) == !sc.v.name.empty());
    std::vector<const Op *> lines;
    for (const Op &t : ops)
    {
        if (t.kind != Op::Text) continue;
        if (t.size < s_smallest) { s_smallest = t.size; s_smallestText = t.s + " (" + where + ")"; }
        if (t.s == sc.v.name)
        {
            if (!In(t.b, Box{ tag.x0 + 24.f, tag.y0 + 8.f, tag.x1 - 24.f, tag.y1 - 8.f })) bad("the name outside its tag");
            CHECK(std::fabs((t.b.x0 - tag.x0) - (tag.x1 - t.b.x1)) < 4.f && tag.x0 > box.x0 && tag.x1 < flora.x0 - 100.f);
            continue;
        }
        lines.push_back(&t);
        if (!In(t.b, Box{ box.x0 + 40.f, box.y0 + 24.f, box.x1 - 110.f, box.y1 - 24.f })) bad("\"" + t.s + "\" outside the box");
        if (arrow.x1 > 0.f && Meet(t.b, arrow)) bad("\"" + t.s + "\" on the arrow");
        if (Meet(t.b, flora)) bad("\"" + t.s + "\" on the flower");
        if (tag.x1 > 0.f && Meet(t.b, Box{ tag.x0, tag.y0, tag.x1, tag.y1 + 6.f })) bad("\"" + t.s + "\" on the tag");
    }
    CHECK(lines.size() == (sc.v.line2.empty() ? 1u : 2u));
    if (lines.size() == 2) CHECK(std::fabs(lines[0]->size - lines[1]->size) < 0.01f && lines[0]->b.y1 < lines[1]->b.y0 - 12.f);
}

static void Typed(void)
{
    for (int lang = 0; lang < 6; lang++)
        for (const Scene &s : Scenes(lang))
        {
            const std::vector<Op> whole = Draw(s, lang & 1);
            const int all = Screens::TalkLetters(s.v.line1) + Screens::TalkLetters(s.v.line2);
            std::string before;
            for (int n = 0; n <= all; n++)
            {
                TalkClock c;
                c.letters = n;
                const std::vector<Op> now = Draw(s, lang & 1, c);
                std::string shown;
                for (const Op &o : now)
                {
                    if (o.kind != Op::Text || o.s == s.v.name) continue;
                    shown += o.s;
                    bool same = false;
                    for (const Op &w : whole)
                        same = same || (w.kind == Op::Text && w.s.compare(0, o.s.size(), o.s) == 0 && std::fabs(w.x - o.x) < 0.01f && std::fabs(w.base - o.base) < 0.01f && std::fabs(w.size - o.size) < 0.01f);
                    CHECK(same);
                }
                CHECK(Screens::TalkLetters(shown) == n && shown.compare(0, before.size(), before) == 0);    // one whole letter more, never half of an accent
                before = shown;
                CHECK(Count(now, "talk_next") == (n == all && !s.v.choosing ? 1 : 0));
                CHECK(TalkMoving(s.v, c) == (n < all));
            }
            CHECK(before == s.v.line1 + s.v.line2);
        }
}

static void Clock(void)
{
    const std::string a = "One line of text.", b = "And one m\xC3\xB6re.", d = "The third.";
    const int na = 17, nb = 13;
    for (int speed = 0; speed < 5; speed++)
    {
        const int per = TalkTyping::PerSecond((u8)speed);
        CHECK(per == (speed == 0 ? 55 : speed == 1 ? 30 : speed == 2 ? 60 : speed == 3 ? 120 : 0));
        TalkTyping t;
        if (per == 0) { CHECK(t.Step(a, b, 5000, per) == na + nb); continue; }
        CHECK(t.Step(a, b, 5000, per) == 0);
        CHECK(t.Step(a, b, 5100, per) == 100 * per / 1000);
        CHECK(t.Step(a, b, 9000, per) == na + nb);
        // The game's three-line texts: the bottom line moves up and stays, only the new one is typed.
        const int up = t.Step(b, d, 10000, per);
        CHECK(up >= nb - 1 && up <= nb);
        CHECK(t.Step(b, d, 10000 + 1000, per) == nb + 10);
        // Another text from the start; the same one closed and drawn again isn't typed twice.
        CHECK(t.Step(a, "", 12000, per) == 0);
        CHECK(t.Step(a, "", 20000, per) == na && t.Step(a, "", 21000, per) == na);
        // More of the same text goes on where it is.
        TalkTyping g;
        g.Step("One", "", 1000, per);
        g.Step("One", "", 1100, per);
        CHECK(g.Step("One line", "", 1100, per) == std::min(8, 100 * per / 1000));
    }
    // The clock's wrap (osGetTime cut to 32 bits).
    TalkTyping w;
    w.Step(a, b, 0xFFFFFFF0u, 60);
    CHECK(w.Step(a, b, 84u, 60) == 6);
}

static void Motion(void)
{
    for (const Scene &s : Scenes(1))
        for (int honey = 0; honey < 2; honey++)
        {
            const std::vector<Op> b = Draw(s, honey);
            const std::vector<u8> rest = s_raw;
            bool moved = false;
            for (float t = 0.f; t < 0.5f; t += 1.f / 60.f)
            {
                TalkClock c;
                c.shown = t;
                Draw(s, honey, c);
                moved = moved || s_raw != rest;
                if (!TalkMoving(s.v, c)) CHECK(s_raw == rest);
                c.reduced = true;
                c.waiting = t;
                const std::vector<Op> a = Draw(s, honey, c);
                if (a.size() == b.size())
                    for (size_t k = 0; k < a.size(); k++) CHECK(a[k].s == b[k].s && std::fabs(a[k].b.x0 - b[k].b.x0) < 0.01f && std::fabs(a[k].b.y0 - b[k].b.y0) < 0.01f);
            }
            CHECK(moved);
            // The arrow bobs 5 px up and down, nothing else does.
            int low = 0, high = 0;
            for (float t = 0.f; t < 3.f; t += 1.f / 60.f)
            {
                TalkClock c;
                c.waiting = t;
                low = std::min(low, Screens::TalkBob(t)); high = std::max(high, Screens::TalkBob(t));
                const std::vector<Op> a = Draw(s, honey, c);
                CHECK(a.size() == b.size());
                for (size_t k = 0; k < a.size() && k < b.size(); k++)
                    CHECK(std::fabs(a[k].b.y0 - b[k].b.y0 - (Has(a[k], "talk_next") ? Screens::TalkBob(t) : 0)) < 0.7f);
            }
            CHECK(low == -5 && high == 5);
        }
}

static void Shapes(void)
{
    for (int honey = 0; honey < 2; honey++)
        for (const Scene &s : Scenes(1))
        {
            UI::Design::SetPictureAspect(16.f / 9.f);
            Draw(s, honey);
            const std::vector<u8> usual = s_raw;
            for (float shape : { 16.f / 9.f, 5.f / 3.f, 1.6f, 2.f, 19.5f / 9.f, 21.f / 9.f })
            {
                UI::Design::SetPictureAspect(shape);
                for (float shown : { 0.f, 0.05f, 100.f })
                {
                    TalkClock c;
                    c.shown = shown;
                    const std::vector<Op> ops = Draw(s, honey, c);
                    if (shown > 1.f) CHECK(s_raw == usual);         // in the middle of every picture, the same size
                    const UI::Rect box = Screens::TalkBox(s.v.rotom);
                    CHECK(box.Bottom() == 240 && box.x >= 0 && box.Right() <= 400);
                    for (const Op &o : ops)
                    {
                        CHECK(o.b.x0 >= box.x * 4.5f + 60.f && o.b.x1 <= box.Right() * 4.5f + 60.f && o.b.y0 >= box.y * 4.5f + 4.f);
                        CHECK(o.b.x0 >= UI::Design::PictureLeft() + 20.f && o.b.x1 <= UI::Design::PictureRight() - 20.f);
                        if (shown > 1.f && !Has(o, "talk_box")) CHECK(o.b.y1 <= 1060.f);
                    }
                }
            }
            // The taps' box is the box; Rotom (up to 57 px of 240 above it) is inside the layer.
            const UI::Rect plate = Screens::TalkPlate();
            CHECK(std::fabs(plate.x * 4.5f + 60.f - 192.f) < 4.5f && std::fabs(plate.Right() * 4.5f + 60.f - 1728.f) < 4.5f && std::fabs(plate.y * 4.5f - 846.f) < 4.5f && std::fabs(plate.Bottom() * 4.5f - 1046.f) < 4.5f);
            CHECK(Screens::TalkBox(true).y <= plate.y - 57 && Screens::TalkBox(true).x == 0);
        }
    UI::Design::SetPictureAspect(16.f / 9.f);
    // The choice list ends above the name and the flower.
    for (int honey = 0; honey < 2; honey++)
    {
        Screens::ChoiceView v;
        v.labels = { "Yes", "No" };
        v.below = true;
        float list = 0.f, talk = 2000.f;
        for (const Op &o : Ops([&](UI::Canvas &c) { DrawChoices(c, v, honey, Screens::ChoiceClock()); })) list = std::max(list, o.b.y1);
        for (const Op &o : Draw(Scenes(0)[3], honey)) talk = std::min(talk, o.b.y0);
        CHECK(list <= talk);
    }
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
    CHECK(missing == 0 && s_slicesUsed.size() == 8);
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
                        LayoutOf(name, s, ops);
                        screens++;
                    }
            }
        }
        UseSet(Langs[1]);
        if (dump) continue;
        Motion();
    }
    if (dump) { UI::Design::SetGameFont(false); std::fprintf(dump, "]\n"); std::fclose(dump); return 0; }
    UI::Design::SetGameFont(false);
    UseSet(Langs[0]);
    Typed();
    Clock();
    Shapes();
    Files(art);
    std::printf("  layout: %d screens, %d problems; smallest text S %.0f: %s\n", screens, s_problems, s_smallest, s_smallestText.c_str());
    CHECK(s_problems == 0);
    UI::Design::SetGameFontSource(nullptr);
    UI::PublishGameAssets(nullptr);
    std::printf("talk_styled_test: %d checks, %d failed\n", checks, failures);
    return failures ? 1 : 0;
}
