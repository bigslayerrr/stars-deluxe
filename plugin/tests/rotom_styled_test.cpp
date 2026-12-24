// Rotom's field prompts in Alola Edge and Hau'oli Honeycomb (Screens/RotomStyled.cpp, the long lines
// of Screens/TalkStyled.cpp), recorded as the host gets them. Both looks x both fonts x 6 languages:
//   - lines of 1 to 330 letters: every letter there, in at most four lines, inside the box, no text op over 200 bytes
//   - the arrow, the reel's chip and "Answering..." where they belong and never on a text
//   - "Rotom wants to talk", long and small, with each of the three Rotoms (Dialogue.cpp's own lines, cut.py)
//   - the plate hangs on the picture's real edge on seven widths, UI::Layer takes its box there, and a tap does what is drawn
//
//   rotom_styled_test [lang dir] [art dir] [--dump file [--aspect a]]    (--dump: as JSON, for tools/)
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
#include "Screens/Dialogue.hpp"
#include "Screens/RotomStyled.hpp"
#include "Screens/TalkStyled.hpp"
#include "Settings.hpp"
#include "UI/SpeakerColors.hpp"
#include "Settings.hpp"
#include "UI/Design.hpp"
#include "UI/GameAssets.hpp"
#include "UI/Layer.hpp"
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
    int imageW = 0, imageH = 0; bool smooth = false;            // Image: the whole picture's size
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
            o.imageW = d[24] | d[25] << 8; o.imageH = d[26] | d[27] << 8; o.smooth = d[3] & UI::Record::ImageBilinear;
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
// --- Rotom itself: the shipped lines ---
namespace OneScreen
{
#include "rotom_art.inc"
void OtherRotom(UI::Canvas &canvas) { DrawRotomDexArt(canvas, 0.f, 0.f, 1.f); }     // an old one, only the test command's
}

static void Dump(FILE *f, const std::string &name, const std::vector<Op> &ops)
{
    static bool first = true;
    std::fprintf(f, "%s{\"name\":%s,\"ops\":[", first ? "" : ",\n", Quote(name).c_str());
    first = false;
    for (size_t i = 0; i < ops.size(); i++)
    {
        const Op &o = ops[i];
        if (o.kind == Op::Image && o.imageW != 40)
        {
            // The pixel Rotom: a square for each pixel. (The game's art has no picture here.)
            const UI::ImageView &view = RotomPixelPicture();
            const float k = (o.b.x1 - o.b.x0) / o.imageW;
            for (int y = 0; o.imageW == view.width && y < view.height; y++)
                for (int x = 0; x < view.width; x++)
                {
                    const u8 *p = view.pixels + y * view.stride + 4 * x;
                    if (p[3] == 0) continue;
                    std::fprintf(f, "%s{\"k\":2,\"b\":[%.3f,%.3f,%.3f,%.3f],\"c\":%u,\"a\":255,\"r\":0}", i ? "," : "", o.b.x0 + k * x, o.b.y0 + k * y,
                                 o.b.x0 + k * (x + 1), o.b.y0 + k * (y + 1), (u32)p[0] | (u32)p[1] << 8 | (u32)p[2] << 16 | (u32)p[3] << 24);
                }
            continue;
        }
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
using Screens::TalkView; using Screens::TalkClock;
static const char *LookName(bool honey) { return honey ? "honeycomb" : "edge"; }
// Lines in our own words: short, two, three and four rows, and the longest a line of the game's has. French stays English.
struct Said { const char *one, *two, *three, *four, *longest, *yes, *no; };
static const Said Lines[6] = {
    { "Bzzt! Good morning!", "Bzzt! I have been counting clouds all day long.\nDo you want to know how many there are?",
      "Your Pokémon look a little tired to me, my friend. Before we walk into that tall grass, shall we take a rest and look into the Bag for something that helps them?",
      "Here is a tip from me to you: when the weather turns, some moves get stronger and others weaker. Look at the sky before a battle, and keep one Pokémon in the team that likes the rain, so nothing can surprise the two of us.",
      "Bzzt, listen, this one is a really long story! Yesterday I dreamt that we sailed around all four islands in a boat made of malasadas, and wherever we stopped, the trainers there wanted to battle with us for a bite of it. In the end the boat was gone, we were sitting on the beach, and I was still hungry. What do you think that means, my dear friend?",
      "Tell me more about it", "Not now, we've got a ways to go" },
    { "Bzzt! Guten Morgen!", "Bzzt! Ich habe den ganzen Tag Wolken gezählt.\nWillst du wissen, wie viele es sind?",
      "Deine Pokémon sehen ein wenig müde aus, findest du nicht? Wollen wir uns ausruhen und im Beutel nach etwas Hilfreichem suchen, ehe wir ins hohe Gras gehen?",
      "Hier kommt ein Kampftipp von mir für dich: Wenn das Wetter umschlägt, werden manche Attacken stärker und andere schwächer. Schau vor dem Kampf zum Himmel und nimm ein Pokémon mit, das den Regen mag, dann überrascht uns nichts.",
      "Bzzt, hör zu, das ist eine wirklich lange Geschichte! Gestern träumte ich, dass wir in einem Boot aus Malasadas um alle vier Inseln segelten. Überall, wo wir anlegten, wollten die Trainer gegen uns um einen Bissen davon kämpfen. Am Ende war das Boot aufgegessen, wir saßen müde am Strand, und ich hatte noch immer Hunger. Was hältst du davon?",
      "Erzähl mir mehr davon", "Nicht jetzt, wir haben noch viel vor" },
    { "¡Bzzt! ¡Buenos días!", "¡Bzzt! Llevo todo el día contando nubes.\n¿Quieres saber cuántas hay ahí arriba?",
      "Me parece que tus Pokémon están un poco cansados. Antes de entrar en la hierba alta, ¿descansamos y buscamos en la Mochila algo que les venga bien?",
      "Un consejo de combate para ti: cuando cambia el tiempo, unos movimientos se hacen más fuertes y otros más débiles. Mira al cielo antes de luchar y lleva en el equipo un Pokémon al que le guste la lluvia, así nada nos sorprenderá.",
      "¡Bzzt, escucha, que esta historia es larguísima! Ayer soñé que dábamos la vuelta a las cuatro islas en un barco hecho de malasadas, y allí donde parábamos, los Entrenadores querían luchar con nosotros por un bocado. Al final nos quedamos sin barco, sentados en la playa, y yo seguía teniendo hambre. ¿Qué crees tú que significa, mi buen amigo?",
      "Cuéntame más cosas", "Ahora no, aún nos queda camino" },
    { "Bzzt! Buongiorno!", "Bzzt! Ho contato le nuvole per tutto il giorno.\nVuoi sapere quante ce ne sono?",
      "I tuoi Pokémon mi sembrano un po' stanchi. Prima di entrare nell'erba alta, che ne dici di riposarci e di cercare nella Borsa qualcosa che li aiuti?",
      "Ecco un consiglio di lotta per te: quando cambia il tempo, alcune mosse diventano più forti e altre più deboli. Guarda il cielo prima di lottare e tieni in squadra un Pokémon a cui piace la pioggia, così niente potrà sorprenderci.",
      "Bzzt, ascolta, questa è una storia davvero lunga! Ieri ho sognato che facevamo il giro delle quattro isole su una barca fatta di malasada, e dovunque ci fermavamo gli Allenatori volevano lottare con noi per averne un morso. Alla fine la barca non c'era più, eravamo seduti sulla spiaggia e io avevo ancora fame. Secondo te che cosa vuol dire?",
      "Raccontami di più", "Non ora, la strada è ancora lunga" },
    { "Bzzt! Bom dia!", "Bzzt! Passei o dia inteiro contando nuvens.\nQuer saber quantas são?",
      "Seus Pokémon parecem um pouco cansados. Antes de entrarmos na grama alta, vamos descansar e procurar na Bolsa alguma coisa que ajude cada um deles?",
      "Uma dica de batalha para você: quando o tempo muda, alguns golpes ficam mais fortes e outros mais fracos. Olhe para o céu antes de lutar e leve na equipe um Pokémon que goste de chuva, assim nada vai nos pegar de surpresa por aí.",
      "Bzzt, escute, esta história é bem comprida! Ontem sonhei que dávamos a volta nas quatro ilhas em um barco feito de malasadas, e onde parávamos os Treinadores queriam batalhar com a gente por uma mordida. No fim o barco acabou, ficamos sentados na praia, e eu ainda estava com fome. O que você acha que isso quer dizer, meu grande amigo?",
      "Conte mais sobre isso", "Agora não, ainda falta muito" },
    { "Bzzt! Good morning!", "Bzzt! I have been counting clouds all day long.\nDo you want to know how many there are?",
      "Your Pokémon look a little tired to me, my friend. Before we walk into that tall grass, shall we take a rest and look into the Bag for something that helps them?",
      "Here is a tip from me to you: when the weather turns, some moves get stronger and others weaker. Look at the sky before a battle, and keep one Pokémon in the team that likes the rain, so nothing can surprise the two of us.",
      "Bzzt, listen, this one is a really long story! Yesterday I dreamt that we sailed around all four islands in a boat made of malasadas, and wherever we stopped, the trainers there wanted to battle with us for a bite of it. In the end the boat was gone, we were sitting on the beach, and I was still hungry. What do you think that means, my dear friend?",
      "Tell me more about it", "Not now, we've got a ways to go" } };

struct Scene { std::string name; RotomView v; std::string text; };
static std::vector<Scene> Scenes(int lang)
{
    const Said &w = Lines[lang];
    std::vector<Scene> out;
    const auto add = [&](const std::string &name, RotomMode mode, const std::string &text, RotoLotoStep step = RotoLotoStep::None, bool busy = false) {
        Scene s;
        s.name = name; s.text = text;
        s.v.mode = mode; s.v.loto = step; s.v.busy = busy;
        RotomSetText(s.v, text);
        if (mode == RotomMode::Choice)
        {
            std::snprintf(s.v.answer[0], sizeof(s.v.answer[0]), "%s", w.yes);
            std::snprintf(s.v.answer[1], sizeof(s.v.answer[1]), "%s", w.no);
        }
        out.push_back(s);
    };
    add("ask", RotomMode::Choice, w.two);
    out.back().v.cursor = 1;
    add("ask-3", RotomMode::Choice, w.three);
    add("ask-long", RotomMode::Choice, w.longest);
    add("ask-busy", RotomMode::Choice, w.two, RotoLotoStep::None, true);
    add("ask-long-busy", RotomMode::Choice, w.longest, RotoLotoStep::None, true);
    add("hello", RotomMode::Reply, w.one);
    add("tip", RotomMode::Reply, w.four);
    add("story", RotomMode::Reply, w.longest);
    add("loto", RotomMode::Loto, w.two, RotoLotoStep::Intro);
    add("power", RotomMode::Loto, w.three, RotoLotoStep::Power);
    add("reel", RotomMode::Loto, TR("rotom.reel_spinning", "The reel is spinning!", "Rotom's text box while the Roto Loto's reel spins. Max 40"), RotoLotoStep::Spinning);
    add("reel-busy", RotomMode::Loto, TR("rotom.reel_spinning", "The reel is spinning!", "Rotom's text box while the Roto Loto's reel spins. Max 40"), RotoLotoStep::Spinning, true);
    add("fading", RotomMode::Loto, w.two, RotoLotoStep::Fading);
    return out;
}
static TalkView Talk(const Scene &s)
{
    TalkView t = Screens::RotomTalk(s.v);
    for (const UI::Theme::SpeakerColor &c : UI::Theme::SpeakerColors) if (std::string(c.name) == "Rotom") { t.tag = c.fill; t.ink = c.text; }
    return t;
}
static std::vector<Op> DrawBox(const Scene &s, bool honey, const TalkClock &c = TalkClock())
{
    const TalkView t = Talk(s);
    return Ops([&](UI::Canvas &cv) { Screens::DrawTalk(cv, t, honey, c); Screens::DrawRotomChip(cv, s.v, t); });
}
static std::vector<Op> DrawAll(const Scene &s, bool honey)
{
    const TalkView t = Talk(s);
    return Ops([&](UI::Canvas &cv) {
        Screens::DrawTalk(cv, t, honey, TalkClock());
        Screens::DrawRotomChip(cv, s.v, t);
        const UI::Rect box = Screens::TalkPlate();
        DrawRotomBeside(cv, box.x, box.y, 0, false);
        if (s.v.mode != RotomMode::Choice) return;
        Screens::ChoiceView a;
        a.labels = { s.v.answer[0], s.v.answer[1] }; a.cursor = s.v.cursor;
        Screens::DrawChoices(cv, a, honey, Screens::ChoiceClock());
    });
}
static std::vector<Op> DrawPlate(bool small, bool honey, bool rotom = true)
{
    return Ops([&](UI::Canvas &cv) {
        Screens::DrawRotomPlate(cv, small, honey);
        const Screens::Spot at = Screens::RotomSpot(small, honey);
        if (rotom) DrawRotomSmall(cv, at.x, at.y, at.w, at.h);
    });
}
static bool Has(const Op &o, const char *part) { return o.kind == Op::Slice && o.s.find(part) != std::string::npos; }
static std::string Plain(const std::string &text)
{
    std::string out;
    for (char c : text) if (c != ' ' && c != '\n') out += c;
    return out;
}

static void BoxOf(const std::string &where, const Scene &s, const std::vector<Op> &ops, bool honey)
{
    const auto bad = [&](const std::string &what) { if (s_problems++ < 40) std::printf("  %s: %s\n", where.c_str(), what.c_str()); };
    for (const Op &o : ops) if (o.kind == Op::Slice) { s_slicesUsed.insert(o.s); CHECK(UI::Slices::Find(o.s.c_str()) != nullptr); }
    std::string all;
    int lines = 0, arrows = 0, names = 0, chipTexts = 0;
    Box chip = { 1e9f, 1e9f, -1e9f, -1e9f };
    for (const Op &o : ops)
    {
        if (Has(o, "talk_next")) arrows++;
        if (Has(o, "chip_46")) { chip.x0 = std::min(chip.x0, o.b.x0); chip.x1 = std::max(chip.x1, o.b.x1); chip.y0 = o.b.y0; chip.y1 = o.b.y1; }
    }
    for (const Op &o : ops)
    {
        if (o.kind != Op::Text) continue;
        if (o.weight == 1000) { names++; CHECK(o.s == OneScreen::Lang::Get("rotom.name", "Rotom") && o.b.y1 < 905.f && o.b.y0 > 795.f); continue; }
        if (o.weight == 900) { chipTexts++; if (!In(o.b, Box{ chip.x0 + 16.f, chip.y0, chip.x1 - 12.f, chip.y1 }, 1.f)) bad("the chip's text"); continue; }
        lines++;
        all += o.s;
        if (o.size < s_smallest) { s_smallest = o.size; s_smallestText = o.s + " (" + where + ")"; }
        CHECK(o.s.size() <= 200);
        // Inside the box, under the tag, off the arrow, the flower and the chip.
        if (!In(o.b, Box{ 250.f, 866.f, 1625.f, 1040.f })) bad("\"" + o.s + "\" outside the box");
        if (chip.x1 > 0.f && Meet(o.b, chip, 0.f)) bad("\"" + o.s + "\" on the chip");
        for (const Op &q : ops) if (q.kind == Op::Text && &q != &o && Meet(q.b, o.b, 0.f)) bad("\"" + o.s + "\" on \"" + q.s + "\"");
    }
    if (Plain(all) != Plain(s.text)) bad("not the whole text");
    CHECK(lines >= 1 && lines <= 4 && names == 1);
    const bool spins = s.v.loto == RotoLotoStep::Spinning && !s.v.busy;
    const bool goes = s.v.mode == RotomMode::Loto && !s.v.busy && (s.v.loto == RotoLotoStep::Intro || s.v.loto == RotoLotoStep::Power);
    CHECK(arrows == (goes ? 1 : 0));
    CHECK((RotomKeys(s.v, RotomKeyA, 0) == RotomKey::Next) == (goes || spins));         // the arrow or the chip: A goes on
    if (spins) CHECK(chipTexts == 1 && std::fabs(chip.x1 - 1692.f) < 12.f);
    else if (s.v.mode == RotomMode::Choice && s.v.busy) CHECK(chipTexts <= 1 && (lines > 2 || chipTexts == 1));
    else CHECK(chipTexts == 0);
    (void)honey;
}

// Nothing is lost at any length: the longest line the game can have (512 letters) with the widest words.
static void Lengths(bool gameFont)
{
    for (int lang = 0; lang < 6; lang++)
        for (float room : { 1352.f, 1130.f })
        {
            const std::string text = std::string(Lines[lang].longest) + " " + Lines[lang].four;
            for (size_t n = 1; n <= text.size(); n += n < 40 ? 1 : 7)
            {
                if (((u8)text[n < text.size() ? n : 0] & 0xC0) == 0x80) continue;
                const std::string part = text.substr(0, n);
                TalkView v;
                Screens::TalkFit(v, part, room);
                std::string all;
                for (const std::string &l : v.flow) { all += l; CHECK(l.size() <= 200); }
                CHECK(Plain(all) == Plain(part) && v.flow.size() <= 4);
                for (size_t i = 0; i < v.flow.size(); i++) CHECK(Screens::TalkLineWidth(v, (int)i) <= room);
                CHECK(n > 330 || room < 1352.f || v.flowSize >= (gameFont ? 28.f : 31.f));
            }
        }
    // Kept whole on its way to the screen, and never cut inside a letter.
    std::string wide;
    while (wide.size() < 1000) wide += "\xC3\xA9";
    for (const std::string &text : { std::string("Bzzt!\n\nTwo   breaks.\n"), wide, "a" + wide, std::string() })
    {
        RotomView v;
        RotomSetText(v, text);
        const std::string got = v.whole;
        CHECK(got.empty() || ((u8)got.back() & 0xC0) == 0x80 || (u8)got.back() < 0x80);
        CHECK(got.size() < sizeof(v.whole) && (text.size() > 700 || Plain(got) == Plain(text)));
        CHECK(got.find("  ") == std::string::npos && got.find('\n') == std::string::npos && Screens::TalkLetters(got) == (int)(text.size() > 700 ? got.size() / 2 + got.size() % 2 : got.size()));
    }
    RotomView a, b;
    RotomSetText(a, std::string(Lines[0].longest) + " One.");
    RotomSetText(b, std::string(Lines[0].longest) + " Two.");
    CHECK(a != b);
    // Time to read it.
    CHECK(Screens::RotomReplyMs("") == 2000 && Screens::RotomReplyMs(std::string(18, 'a')) == 3000 && Screens::RotomReplyMs(std::string(330, 'a')) == 20333);
}

static void PlateOf(const std::string &where, bool small, bool honey, int style)
{
    const auto bad = [&](const std::string &what) { if (s_problems++ < 40) std::printf("  %s: %s\n", where.c_str(), what.c_str()); };
    const std::vector<Op> bare = DrawPlate(small, honey, false), ops = DrawPlate(small, honey);
    CHECK(ops.size() > bare.size());
    float x0 = 1e9f, x1 = -1e9f;
    std::vector<const Op *> texts;
    Box arrow = {}, circle = {};
    for (const Op &o : bare)
    {
        if (o.kind == Op::Slice) { s_slicesUsed.insert(o.s); CHECK(Has(o, "talk_money")); x0 = std::min(x0, o.b.x0 + 3.f); x1 = std::max(x1, o.b.x1); }
        if (o.kind == Op::Text) texts.push_back(&o);
        if (o.kind == Op::Fill) circle = o.b;
        if (o.kind == Op::Path) { arrow = { 1e9f, 1e9f, -1e9f, -1e9f }; for (size_t i = 0; i < o.xy.size(); i += 2) { arrow.x0 = std::min(arrow.x0, o.xy[i]); arrow.x1 = std::max(arrow.x1, o.xy[i]); arrow.y0 = std::min(arrow.y0, o.xy[i + 1]); arrow.y1 = std::max(arrow.y1, o.xy[i + 1]); } }
    }
    const float right = UI::Design::PictureRight(), end = right - (honey ? 40.f : 30.f);
    CHECK(texts.size() == 2);
    if (texts.size() != 2) return;
    const UI::Rect plate = Screens::RotomPlateRect(small, honey);
    CHECK(std::fabs(plate.x * 4.5f + 60.f - x0) < 5.f || plate.x == 0 || plate.Right() == 400);
    CHECK(honey ? std::fabs(x1 - end) < 6.f : x1 > right);
    // In a row: Rotom, what it wants, the key's name, the arrow on its circle, all on the plate.
    if (std::fabs(texts[0]->b.x0 - x0 - 112.f) > 3.f) bad("the text's place");
    if (texts[1]->b.x0 - texts[0]->b.x1 < 16.f || circle.x0 - texts[1]->b.x1 < 6.f) bad("too close");
    if (circle.x1 > end - 8.f || circle.x1 > right) bad("the arrow leaves the plate");
    CHECK(circle.x1 - circle.x0 > 34.f && arrow.x0 >= circle.x0 && arrow.x1 <= circle.x1 && arrow.y0 >= circle.y0 && arrow.y1 <= circle.y1);
    if (x0 < UI::Design::PictureLeft() + 20.f) bad("wider than the picture");
    Box rotom = { 1e9f, 1e9f, -1e9f, -1e9f };
    for (size_t i = bare.size(); i < ops.size(); i++)
    {
        const Op &o = ops[i];
        if (o.kind == Op::Path || o.kind == Op::Line)
            for (size_t j = 0; j < o.xy.size(); j += 2) { rotom.x0 = std::min(rotom.x0, o.xy[j]); rotom.x1 = std::max(rotom.x1, o.xy[j]); rotom.y0 = std::min(rotom.y0, o.xy[j + 1]); rotom.y1 = std::max(rotom.y1, o.xy[j + 1]); }
        else { rotom.x0 = std::min(rotom.x0, o.b.x0); rotom.x1 = std::max(rotom.x1, o.b.x1); rotom.y0 = std::min(rotom.y0, o.b.y0); rotom.y1 = std::max(rotom.y1, o.b.y1); }
    }
    if (style == 2)
    {
        // Its own pixels, two screen pixels each, on whole ones.
        const Op &o = ops.back();
        CHECK(ops.size() == bare.size() + 1 && o.kind == Op::Image && !o.smooth && o.imageW == 54 && o.imageH == 54);
        CHECK(std::fabs(o.b.x1 - o.b.x0 - 108.f) < 0.01f && std::fabs(o.b.y1 - o.b.y0 - 108.f) < 0.01f);
        CHECK(std::fabs(o.b.x0 - std::round(o.b.x0)) < 0.001f && std::fabs(o.b.y0 - std::round(o.b.y0)) < 0.001f);
        rotom.x0 += 2.f; rotom.x1 -= 2.f; rotom.y0 += 2.f; rotom.y1 -= 2.f;
    }
    if (rotom.x1 > texts[0]->b.x0 - 1.f) bad("Rotom on the text");
    if (rotom.y0 < 0.f || rotom.y1 > 130.f || rotom.x0 < x0 - 12.f) bad("Rotom's place");
    CHECK(rotom.y1 - rotom.y0 > 60.f);
}

static void Taps(void)
{
    const UI::Rect plate = Screens::TalkPlate();
    for (const Scene &s : Scenes(1))
        for (int honey = 0; honey < 2; honey++)
        {
            Screens::ChoiceView a;
            a.labels = { s.v.answer[0], s.v.answer[1] };
            const Screens::ChoiceRows rows = s.v.mode == RotomMode::Choice ? Screens::ChoiceRowsFor(a, honey) : Screens::ChoiceRows();
            int answer = 5;
            const bool open = !s.v.busy && s.v.mode == RotomMode::Choice;
            for (int i = 0; i < 2 && s.v.mode == RotomMode::Choice; i++)
            {
                CHECK(Screens::RotomStyledTap(s.v, rows, plate, rows.x + 20.f, rows.y + rows.pitch * ((float)i + 0.4f), answer) == (open ? RotomKey::Answer : RotomKey::None));
                CHECK(answer == (open ? i : -1));
            }
            if (s.v.mode == RotomMode::Choice)
            {
                CHECK(Screens::RotomStyledTap(s.v, rows, plate, rows.x - 4.f, rows.y + 5.f, answer) == RotomKey::None);
                CHECK(Screens::RotomStyledTap(s.v, rows, plate, rows.x + 4.f, rows.y + 2.f * rows.pitch + 1.f, answer) == RotomKey::None);
                CHECK(Screens::RotomStyledTap(s.v, Screens::ChoiceRows(), plate, 300.f, 100.f, answer) == RotomKey::None);   // not drawn yet
            }
            const RotomKey next = RotomKeys(s.v, RotomKeyA, 0) == RotomKey::Next ? RotomKey::Next : RotomKey::None;
            CHECK(Screens::RotomStyledTap(s.v, rows, plate, 200.f, 210.f, answer) == next);
            CHECK(Screens::RotomStyledTap(s.v, rows, plate, 200.f, 100.f, answer) == RotomKey::None);
        }
}

static void Motion(void)
{
    for (const Scene &s : Scenes(1))
        for (int honey = 0; honey < 2; honey++)
        {
            const std::vector<Op> b = DrawBox(s, honey);
            const std::vector<u8> rest = s_raw;
            const TalkView t = Talk(s);
            int all = 0, last = -1;
            for (const std::string &l : t.flow) all += Screens::TalkLetters(l);
            for (int letters = 0; letters <= all; letters += 3)
            {
                TalkClock c;
                c.letters = letters;
                int seen = 0;
                for (const Op &o : DrawBox(s, honey, c)) if (o.kind == Op::Text && o.weight == 800) seen += Screens::TalkLetters(o.s);
                CHECK(seen >= letters - 4 && seen <= letters && seen >= last);        // spaces at the end of what is typed
                last = seen;
                CHECK(Screens::TalkMoving(t, c) == (letters < all));
            }
            for (float shown = 0.f; shown < 0.4f; shown += 1.f / 60.f)
            {
                TalkClock c;
                c.shown = shown;
                DrawBox(s, honey, c);
                if (!Screens::TalkMoving(t, c)) CHECK(s_raw == rest);
                c.reduced = true;
                for (const Op &o : DrawBox(s, honey, c))
                {
                    bool same = false;
                    for (const Op &q : b) same = same || (q.kind == o.kind && q.s == o.s && std::fabs(q.b.x0 - o.b.x0) < 0.01f && std::fabs(q.b.y0 - o.b.y0) < 0.01f);
                    CHECK(same);
                }
            }
        }
}

// UI::Layer takes the box on a 400 x 240 screen.
static bool Fits(const UI::Rect &box)
{
    static std::vector<u8> pixels(400 * 240 * 3, 0);
    const UI::Surface surface{ pixels.data(), 3, 400 * 3, UI::PixelFormat::BGR8, 400, 240 };
    UI::Layer layer;
    return layer.Setup(surface, box, 0, nullptr, 0);
}

static void UseRotom(int style)
{
    Settings s = GetSettings();
    s.rotomStyle = (u8)style;
    SetSettings(s);
}
static void Shapes(void)
{
    for (float shape : { 16.f / 9.f, 4.f / 3.f, 1.6f, 5.f / 3.f, 2.f, 19.5f / 9.f, 21.f / 9.f })
    {
        UI::Design::SetPictureAspect(shape);
        CHECK(Fits(Screens::RotomPlateBox()) && Fits(Screens::TalkBox(true)) && Fits(Screens::ChoiceBox(false)));
        CHECK(Screens::RotomPlateBox().w < 280);
        for (int honey = 0; honey < 2; honey++)
            for (int small = 0; small < 2; small++)
                for (int style = 0; style < 3; style++)
                {
                    UseRotom(style);
                    PlateOf("shape " + std::to_string(shape), small, honey, style);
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
    CHECK(missing == 0 && s_slicesUsed.size() >= 10);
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
    // A picture of the game art's shape: its pixels don't matter here.
    s_assets.rotomArt.w = 128; s_assets.rotomArt.h = 104;
    s_assets.rotomArt.rgba.assign(128 * 104 * 4, 0x80);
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
                for (int honey = 0; honey < 2; honey++)
                {
                    const std::string at = std::string(LookName(honey)) + "/" + (font ? "game font" : "nunito") + "/" + l.code + "/";
                    for (const Scene &s : Scenes(li))
                    {
                        UseRotom(1);
                        if (dump) { Dump(dump, at + s.name, DrawAll(s, honey)); continue; }
                        BoxOf(at + s.name, s, DrawBox(s, honey), honey != 0);
                        screens++;
                    }
                    for (int small = 0; small < 2; small++)
                        for (int style = 0; style < 3; style++)
                        {
                            UseRotom(style);
                            const std::string name = at + (small ? "plate-small-" : "plate-") + (style == 0 ? "game" : style == 1 ? "drawn" : "pixel");
                            if (dump) { Dump(dump, name, DrawPlate(small, honey)); continue; }
                            PlateOf(name, small, honey, style);
                            screens++;
                        }
                }
            }
        }
        UseSet(Langs[1]);
        if (dump) continue;
        Motion();
        Lengths(font == 1);
        Taps();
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
    std::printf("rotom_styled_test: %d checks, %d failed\n", checks, failures);
    return failures ? 1 : 0;
}
