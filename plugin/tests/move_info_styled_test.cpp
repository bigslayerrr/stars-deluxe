// The move's card (L in move select) in Alola Edge and Hau'oli Honeycomb (Screens/MoveInfoStyled.cpp),
// recorded as the host gets it. Both looks x both fonts x 6 languages:
//   - every text of the card inside its place and on no other text or mark
//   - every slice it names is in UI/SliceTable.inc and in plugin/art/ui
//   - the motion: at rest when it says so, gone when it is closed, Reduced only fades, Off never moves
//   - the whole page through BattleMenu: L, B, up / down, A, a tap; the hints; the layer; when the old card shows
//
//   move_info_styled_test [lang dir] [art dir] [--dump file [--aspect a]]    (--dump: as JSON, for tools/)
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
#include "Screens/BattleHud.hpp"
#include "Screens/OnlineBattle.hpp"
#include "Screens/MoveInfoStyled.hpp"
#include "Screens/BattleHud.hpp"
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

// --- Scenes ---
namespace BattleKeys = Screens::BattleKeys; using UI::s32; using Screens::BattleMenu; using Screens::BattlePage; using Screens::BattleSnapshot; using Screens::MoveInfoClock; using Screens::MoveRow;
struct Scene { std::string name; BattleSnapshot snap; u8 cursor; };
static const char *const LongText = "The user attacks the target with a song. If the target has already used a move this turn, it takes twice the damage, and it can't use its last move again until the end of the next turn.";

static BattleSnapshot Snap(const LangSet &l, bool other)
{
    BattleSnapshot s;
    s.inBattle = true;
    s.menu = Screens::GameMenu::Moves;
    s.moveCount = 4;
    static const u8 types[8] = { 9, 13, 1, 17, 6, 12, 7, 2 }, category[8] = { 2, 0, 1, 0xFF, 1, 2, 0, 1 }, power[8] = { 250, 0, 40, 0, 1, 90, 0, 120 }, accuracy[8] = { 100, 101, 85, 0, 30, 95, 0, 101 };
    for (int i = 0; i < 4; i++)
    {
        MoveRow &m = s.moves[i];
        const int k = i + (other ? 4 : 0);
        m.move = (u16)(k + 1); m.name = l.move[k];
        m.type = types[k]; m.category = category[k]; m.power = power[k]; m.accuracy = accuracy[k]; m.pp = (u8)(5 * i); m.maxPp = 20; m.effect = (u8)i;
        m.description = i == 3 ? "" : i == 1 ? LongText : "The target is scorched with an\nintense blast of fire.";
    }
    return s;
}
static std::vector<Scene> Scenes(const LangSet &l)
{
    std::vector<Scene> out;
    for (int i = 0; i < 8; i++) out.push_back({ "move-" + std::to_string(i), Snap(l, i > 3), (u8)(i % 4) });
    return out;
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
static bool Starts(const std::string &s, const char *p) { return s.compare(0, std::strlen(p), p) == 0; }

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

[[maybe_unused]] static const float PictureShapes[5] = { 5.f / 3.f, 1.6f, 2.f, 19.5f / 9.f, 21.f / 9.f };

// Two runs of one sentence: on one line, a space between them (their outlines meet over it).
static bool Joined(const Op &a, const Op &b)
{
    return std::fabs(a.base - b.base) < 0.1f && a.size == b.size && !a.s.empty() && !b.s.empty() && (a.s.back() == ' ' || b.s.front() == ' ' || b.s == "." || b.s == "!");
}
// A text stands inside its row, plate, pill or button, and on nothing else.
static void LayoutOf(const std::string &where, const std::vector<Op> &ops)
{
    const auto bad = [&](const std::string &what) {
        if (s_problems++ < (std::getenv("LAYOUT_ALL") ? 1 << 30 : 40)) std::printf("  %s: %s\n", where.c_str(), what.c_str());
    };
    std::vector<Box> holders, pills;
    std::vector<std::pair<std::string, Box>> solid;
    std::vector<const Op *> texts;
    std::map<std::string, Box> open;
    Box panel = {}, popup = {};
    std::set<int> popupTexts;
    size_t popupAt = ops.size();
    for (size_t i = 0; i < ops.size(); i++)
    {
        const Op &o = ops[i];
        if (o.kind == Op::Text) { texts.push_back(&o); if (popupAt < i) popupTexts.insert((int)texts.size() - 1); continue; }
        if (o.kind == Op::Fill)
        {
            const float h = o.b.y1 - o.b.y0, w = o.b.x1 - o.b.x0;
            if ((std::fabs(h - 48.f) < 0.6f || std::fabs(h - 44.f) < 0.6f) && w > 150.f) holders.push_back({ o.b.x0 + 14.f, o.b.y0, o.b.x1 - 14.f, o.b.y1 });
            else if ((std::fabs(h - 28.f) < 0.6f || std::fabs(h - 40.f) < 0.6f) && w > 30.f && w < 230.f) pills.push_back(o.b);
            else if (std::fabs(w - 8.f) < 0.6f && h > 40.f) solid.push_back({ "the scroll bar", o.b });
            else if (std::fabs(h - 22.f) < 0.6f && w > 100.f) solid.push_back({ "the gauge", o.b });
            continue;
        }
        if (o.kind != Op::Slice) continue;
        s_slicesUsed.insert(o.s);
        const UI::Slices::Info *s = UI::Slices::Find(o.s.c_str());
        CHECK(s != nullptr);
        if (s == nullptr) continue;
        const std::string n = Starts(o.s, "hc_") ? o.s.substr(3) : o.s;
        const Box b = ShapeOf(o);
        if (Starts(n, "bl_mdesc_")) panel = b;
        else if (n == "bl_confirm") { popup = b; popupAt = i; }
        else if (n == "chip_46")
        {
            if (o.src[0] == 0) open[o.s] = Box{ o.b.x0 - s->ox, o.b.y0 - s->oy, 0.f, o.b.y0 - s->oy + s->shapeH };
            if (o.src[0] + o.src[2] == s->pngW && o.src[0] != 0) { Box p = open[o.s]; p.x1 = o.b.x1 - (s->pngW - s->shapeW + s->ox); pills.push_back(p); }
        }
        else if ((Starts(n, "bl_move_") && n != "bl_move_veil") || Starts(n, "bl_skip") || Starts(n, "bl_cfbtn")) holders.push_back({ b.x0 + 18.f, b.y0, b.x1 - 18.f, b.y1 });
        else if (Starts(n, "bl_card")) holders.push_back({ b.x0 + 24.f, b.y0 + 14.f, b.x1 - 24.f, b.y1 - 14.f });
        else if (Starts(n, "bl_mon_") && n != "bl_mon_veil") holders.push_back({ b.x0 + 24.f, b.y0 + 4.f, b.x1 - 34.f, b.y1 - 4.f });
        else if (Starts(n, "cat_") || Starts(n, "bl_token_") || Starts(n, "bl_disc_") || Starts(n, "gender_") || n == "bl_star" || n == "bl_note_34" || n == "bl_wait_34" || Starts(n, "button_")) solid.push_back({ o.s, b });
        else if (Starts(n, "bl_pocket_")) solid.push_back({ "a pocket", b });
    }
    const Box inner = { panel.x0 + 22.f, panel.y0 + 16.f, panel.x1 - 26.f, panel.y1 - 12.f };
    CHECK(panel.x1 > 1860.f);
    const auto same = [](const Box &a, const Box &b) { return std::fabs(a.x0 - b.x0) < 6.f && std::fabs(a.y0 - b.y0) < 6.f; };
    const auto at = [](const Box &b) { return " at " + std::to_string((int)b.x0) + ".." + std::to_string((int)b.x1) + ", " + std::to_string((int)b.y0); };
    for (size_t i = 0; i < pills.size(); i++)
    {
        if (!In(pills[i], inner, 1.f)) bad("a pill outside the panel" + at(pills[i]));
        for (const Box &h : holders) if (Meet(pills[i], h) && !In(pills[i], h, 1.f)) bad("a pill over the edge of its plate" + at(pills[i]));
        for (size_t j = i + 1; j < pills.size(); j++) if (Meet(pills[i], pills[j]) && !same(pills[i], pills[j])) bad("two pills meet" + at(pills[j]));
        for (const auto &s : solid) if (Meet(s.second, pills[i]) && !In(s.second, pills[i])) bad(s.first + " meets a pill" + at(pills[i]));
    }
    for (size_t i = 0; i < solid.size(); i++)
        for (size_t j = i + 1; j < solid.size(); j++)
            if (solid[i].first != solid[j].first && Meet(solid[i].second, solid[j].second)) bad(solid[i].first + " on " + solid[j].first);
    for (size_t i = 0; i < texts.size(); i++)
    {
        const Op &t = *texts[i];
        const std::string what = "\"" + t.s + "\"";
        if (t.size < s_smallest) { s_smallest = t.size; s_smallestText = t.s + " (" + where + ")"; }
        if (!In(t.b, popupTexts.count((int)i) ? Box{ popup.x0 + 24.f, popup.y0 + 14.f, popup.x1 - 24.f, popup.y1 - 14.f } : inner)) bad(what + " outside its panel" + at(t.b));
        for (const Box &p : pills) if (Meet(t.b, p) && !In(t.b, Box{ p.x0 + 6.f, p.y0, p.x1 - 6.f, p.y1 })) bad(what + " spills over a pill" + at(t.b));
        for (const Box &h : holders) if (Meet(t.b, h) && !In(t.b, h)) bad(what + " spills over its row or plate" + at(t.b));
        for (const auto &s : solid) if (Meet(t.b, s.second)) bad(what + " on " + s.first + at(t.b));
        for (size_t j = i + 1; j < texts.size(); j++) if (Meet(t.b, texts[j]->b, 1.f) && !Joined(t, *texts[j])) bad(what + " on \"" + texts[j]->s + "\"" + at(t.b));
    }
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

static const char *LookName(bool honey) { return honey ? "honeycomb" : "edge"; }
static std::vector<Op> Draw(const Scene &s, bool honey, const MoveInfoClock &c = MoveInfoClock())
{
    return Ops([&](UI::Canvas &cv) { DrawMoveInfo(cv, s.snap, s.cursor, honey, c); });
}
static bool Has(const std::vector<Op> &ops, const std::string &text) { for (const Op &o : ops) if (o.kind == Op::Text && o.s == text) return true; return false; }
static std::string Plain(const Op &o) { return Starts(o.s, "hc_") ? o.s.substr(3) : o.s; }
static UiStyle StyleOf(bool honey) { return honey ? UiStyle::Honeycomb : UiStyle::AlolaEdge; }

static void Motion(void)
{
    for (const Scene &s : Scenes(Langs[1]))
        for (int honey = 0; honey < 2; honey++)
        {
            const auto raw = [&](const MoveInfoClock &c) { Draw(s, honey, c); return s_raw; };
            const std::vector<u8> rest = raw(MoveInfoClock());
            const auto sweep = [&](const std::function<void(MoveInfoClock &, float)> &set, bool leaves) {
                bool moved = false;
                for (float t = 0.f; t < 0.6f; t += 1.f / 60.f)
                {
                    MoveInfoClock c;
                    set(c, t);
                    const std::vector<u8> bytes = raw(c);
                    moved = moved || bytes != rest;
                    if (!MoveInfoMoving(c)) CHECK(leaves ? bytes.size() < 40 : bytes == rest);
                    // Reduced: it fades where it stands.
                    c.reduced = true;
                    const std::vector<Op> a = Draw(s, honey, c), b = Draw(s, honey);
                    if (!leaves && c.from < 0)
                        for (size_t k = 0; k < a.size(); k++) CHECK(a.size() == b.size() && a[k].s == b[k].s && std::fabs(a[k].b.x0 - b[k].b.x0) < 0.1f && std::fabs(a[k].b.y0 - b[k].b.y0) < 0.1f);
                }
                CHECK(moved);
            };
            sweep([](MoveInfoClock &c, float t) { c.shown = t; }, false);
            sweep([](MoveInfoClock &c, float t) { c.closed = t; }, true);
            sweep([&](MoveInfoClock &c, float t) { c.cursor = t; c.from = (s.cursor + 1) % 4; }, false);
        }
}

// The page as the game has it: L opens, up / down change the card, B or L close it, A sends nothing.
static void Page(FILE *dump)
{
    u32 most = 0;
    for (const LangSet &l : Langs)
    {
        UseSet(l);
        for (int honey = 0; honey < 2; honey++)
        {
            BattleMenu menu;
            BattleSnapshot s = Snap(l, false);
            s.uiStyle = StyleOf(honey);
            s.nowMs = 1000;
            const auto step = [&](u32 keys = 0) { s.nowMs += 16; return menu.Update(s, keys); };
            const auto wait = [&](int n) { for (int i = 0; i < n; i++) step(); };
            const auto draw = [&] { std::vector<Op> ops = Ops([&](UI::Canvas &c) { menu.Draw(c, s); }); most = std::max(most, s_lastUsed); return ops; };
            for (int i = 0; i < 200 && menu.ViewPage() != BattlePage::Moves; i++) step();
            wait(90);
            CHECK(menu.ViewPage() == BattlePage::Moves && menu.StyledPage() && !menu.InfoCard() && !menu.Moving(s));
            const std::string info = Screens::Hud::MoveTr().info, close = Screens::Hud::MoveTr().close, next = Screens::Hud::MoveTr().next;
            const UI::Rect plain = menu.Area();
            CHECK(Has(draw(), info) && !Has(draw(), next));
            step(BattleKeys::L);
            CHECK(menu.InfoCard() && menu.Moving(s) && menu.StyledPage());
            // From the first frame on it slides in: nothing of the card yet.
            for (const Op &o : draw()) CHECK(!(o.kind == Op::Slice && Starts(Plain(o), "bl_mdesc_")));
            const std::string key = menu.DrawKey(s);
            step();
            CHECK(menu.DrawKey(s) != key);
            for (int i = 0; i < 24; i++) { step(); draw(); }
            CHECK(!menu.Moving(s) && menu.PanelPage() == false);
            const std::vector<Op> open = draw();
            CHECK(Has(open, close) && Has(open, next) && !Has(open, info) && Has(open, s.moves[menu.Cursor()].name));
            if (dump) for (int i = 0; i < 4; i++)
            {
                Dump(dump, std::string(LookName(honey)) + "/" + l.code + "/page-" + std::to_string(menu.Cursor()), draw());
                step(BattleKeys::DDown);
                wait(30);
            }
            // The card and its hints: inside the layer, clear of each other and of the plates.
            const UI::Rect box = menu.Area();
            CHECK(box.w < 360 && box.y < plain.y && box.Right() >= plain.Right() && box.Bottom() == plain.Bottom());
            Box card = {};
            for (const Op &o : open) if (o.kind == Op::Slice && Starts(Plain(o), "bl_mdesc_")) card = ShapeOf(o);
            CHECK(card.x1 > card.x0 && card.x0 >= box.x * 4.5f + 60.f - 1.f && card.y0 >= box.y * 4.5f - 1.f);
            std::vector<Box> chips;
            for (const Op &o : open)
            {
                if (o.kind == Op::Slice && (Starts(Plain(o), "move_") || Starts(Plain(o), "bar_") || o.s == "chip_44")) CHECK(o.b.y0 >= card.y1 - 2.f);
                if (o.kind == Op::Text && (o.s == close || o.s == next)) chips.push_back(o.b);
                if (o.kind == Op::Text) CHECK(o.b.x1 <= 1900.f && o.b.x0 >= card.x0 - 230.f);
            }
            CHECK(chips.size() == 2 && !Meet(chips[0], chips[1]));
            // Up / down: the other move's card. A: nothing. A tap on a plate: its card.
            const u8 was = menu.Cursor();
            step(BattleKeys::DDown);
            CHECK(menu.Cursor() != was && menu.InfoCard() && menu.Moving(s));
            wait(20);
            CHECK(!menu.Moving(s));
            step(BattleKeys::A);
            CHECK(!menu.Pending() && menu.InfoCard());
            const u32 tap = honey ? menu.TapStyled((s32)(1200.f / 4.8f), (s32)(950.f / 4.5f), s) : menu.TapStyled((s32)(1700.f / 4.8f), (s32)(955.f / 4.5f), s);
            CHECK(tap == 0 && menu.Cursor() == 3);
            wait(20);
            // Out again: it moves, then the page is what it was.
            step(honey ? BattleKeys::L : BattleKeys::B);
            CHECK(menu.InfoCard() && !menu.DescriptionOpen() && menu.Moving(s));
            wait(24);
            CHECK(!menu.InfoCard() && !menu.Moving(s) && menu.ViewPage() == BattlePage::Moves);
            const UI::Rect after = menu.Area();
            CHECK(after.x == plain.x && after.y == plain.y && after.w == plain.w && after.h == plain.h);
            CHECK(Has(draw(), info) && !Has(draw(), next));
            // Menu Motion Off: there and gone at once.
            s.motionOff = true;
            step(BattleKeys::L);
            CHECK(menu.InfoCard() && Has(draw(), close) && !Has(draw(), info));
            step(BattleKeys::L);
            CHECK(!Has(draw(), close) && Has(draw(), info));
            step();
            CHECK(!menu.InfoCard());
            // Mega Evolution, Z-Power or Ultra Burst on offer: the same card, over the button, which still works.
            s.motionOff = false;
            step(BattleKeys::L);
            for (BattlePower power : { BattlePower::Mega, BattlePower::Z, BattlePower::Burst })
                for (int on = 0; on < 2; on++)
                {
                    s.power = power;
                    if (on) step(BattleKeys::R);
                    wait(30);
                    CHECK(menu.InfoCard() && menu.StyledPage() && !menu.Moving(s) && menu.PowerSelected() == (on ? power : BattlePower::None));
                    const std::vector<Op> ops = draw();
                    if (dump) Dump(dump, std::string(LookName(honey)) + "/" + l.code + "/power-" + std::to_string((int)power) + (on ? "-on" : ""), ops);
                    std::vector<Box> button, above;
                    Box over = {};
                    for (const Op &o : ops)
                    {
                        if (o.kind == Op::Slice && Starts(Plain(o), "bl_mdesc_")) over = ShapeOf(o);
                        if (o.kind == Op::Slice && Starts(Plain(o), "power_")) button.push_back(ShapeOf(o));
                        if ((o.kind == Op::Slice && o.s == "chip_44") || (o.kind == Op::Text && (o.s == close || o.s == next))) above.push_back(o.b);
                        CHECK(o.kind != Op::Text || o.s.empty() || o.b.x1 <= 1900.f);
                    }
                    CHECK(over.x1 > over.x0 && button.size() == 2 && above.size() >= 4 && Has(ops, close) && Has(ops, next));
                    for (const Box &q : button)
                    {
                        CHECK(!Meet(q, over));
                        CHECK(q.x0 >= menu.Area().x * 4.5f + 60.f - 1.f && q.y1 <= menu.Area().Bottom() * 4.5f + 1.f);
                        for (const Box &w : above) { CHECK(!Meet(q, w)); if (Meet(q, w)) std::printf("  %s %s: hint %.0f..%.0f on the button %.0f..%.0f\n", LookName(honey), l.code, w.x0, w.x1, q.x0, q.x1); }
                    }
                    if (on) step(BattleKeys::R);
                    CHECK(menu.PowerSelected() == BattlePower::None && menu.InfoCard());
                }
            s.power = BattlePower::None;
            s.uiStyle = UiStyle::Current;
            step(); step();
            CHECK(menu.DescriptionOpen() && !menu.InfoCard());
        }
    }
    std::printf("  largest list: %u of %u bytes\n", (unsigned)most, (unsigned)(UI::Record::SlotBytes - UI::Record::SlotHeader));
    CHECK(most < (UI::Record::SlotBytes - UI::Record::SlotHeader) / 2);
}

// Lift moves everything a list holds by the same amount, and nothing else about it.
static void Lifted(void)
{
    Screens::Hud::MovePlate moves[4];
    for (int i = 0; i < 4; i++) { moves[i].name = "Move"; moves[i].type = (u8)i; moves[i].pp = 5; moves[i].maxPp = 10; }
    const auto draw = [&](float dy) { return Ops([&](UI::Canvas &c) {
        UI::Record::Lift(c.RecordSlot(), dy);
        Screens::Hud::DrawMoves(c, moves, 4, Screens::Hud::MoveTr(), UI::StyleD::Look::D, 1, Screens::Hud::Clock(), -1.f, Screens::Hud::PowerButton());
        c.FillTriangle(10, 100, 5, 110, 15, 110, UI::Rgb(1, 2, 3));
        c.FillRect(UI::Rect{ 1, 100, 5, 5 }, UI::Rgb(1, 2, 3));
        c.FillRect(UI::Rect{ 1, 105, 5, 5 }, UI::Rgb(1, 2, 4)); }); };
    const std::vector<Op> a = draw(0.f), b = draw(-20.f);
    CHECK(a.size() == b.size() && a.size() > 20);
    for (size_t i = 0; i < a.size() && i < b.size(); i++)
    {
        CHECK(a[i].kind == b[i].kind && a[i].s == b[i].s && std::fabs(a[i].b.y0 - 90.f - b[i].b.y0) < 0.6f && std::fabs(a[i].b.y1 - 90.f - b[i].b.y1) < 0.6f);
        CHECK(std::fabs(a[i].b.x0 - b[i].b.x0) < 0.01f && std::fabs(a[i].b.x1 - b[i].b.x1) < 0.01f);
    }
}

// A Battle Royal: the whole move list higher (the layer is lifted as BattleScreen.cpp does it), clear of the game's bar
// and medal at the lower right; Honeycomb's B hint beside L. Any other battle: as it was.
static void Royal(FILE *dump)
{
    for (const LangSet &l : Langs)
    {
        UseSet(l);
        for (int honey = 0; honey < 2; honey++)
            for (int royal = 0; royal < 2; royal++)
            {
                BattleMenu menu;
                BattleSnapshot s = Snap(l, false);
                s.uiStyle = StyleOf(honey);
                s.nowMs = 1000;
                if (royal) s.kind = BattleKind::Royal;
                const auto wait = [&](int n) { for (int i = 0; i < n; i++) { s.nowMs += 16; menu.Update(s, 0); } };
                const auto draw = [&] { return Ops([&](UI::Canvas &c) { UI::Record::Lift(c.RecordSlot(), -menu.Lift()); menu.Draw(c, s); }); };
                for (int i = 0; i < 200 && menu.ViewPage() != BattlePage::Moves; i++) wait(1);
                wait(90);
                const float up = menu.Lift() * 4.5f;
                CHECK(std::fabs(up - (!royal ? 0.f : honey ? 92.f : 88.f)) < 0.01f);
                for (int card = 0; card < 2; card++)
                {
                    if (card) { s.nowMs += 16; menu.Update(s, BattleKeys::L); wait(40); }
                    const std::vector<Op> ops = draw();
                    const UI::Rect box = menu.Area();
                    CHECK(box.Bottom() == 240 && box.y > 0 && box.y + box.h / 2 >= 120);      // it still shrinks toward the lower right corner
                    if (dump) Dump(dump, std::string(LookName(honey)) + "/" + l.code + (royal ? "/royal" : "/other") + (card ? "-card" : ""), ops);
                    std::vector<Box> plates;
                    Box back = {}, info = {};
                    for (const Op &o : ops)
                    {
                        if (o.kind != Op::Text && o.kind != Op::Slice) continue;
                        const Box b = o.kind == Op::Slice ? ShapeOf(o) : o.b;
                        CHECK(b.y0 >= box.y * 4.5f - 1.f);
                        const bool plate = o.kind == Op::Slice && (Starts(Plain(o), "move_") || Starts(Plain(o), "bar_"));
                        if (plate) plates.push_back(b);
                        if (royal && (o.kind == Op::Text || plate || o.s == "chip_44")) CHECK(b.y1 < 938.f);        // the medal's top
                        if (o.kind == Op::Text && o.s == Screens::Hud::MoveTr().back) back = b;
                        if (o.kind == Op::Text && o.s == Screens::Hud::MoveTr().info) info = b;
                    }
                    CHECK(plates.size() >= 4);
                    if (card) continue;
                    CHECK(back.x1 > back.x0 && info.x1 > info.x0 && !Meet(back, info));
                    if (honey && royal) CHECK(std::fabs(back.y0 - info.y0) < 1.f && back.x0 > info.x1 + 60.f && back.x1 <= 1566.f - 12.f && info.x0 > 930.f);
                    for (const Box &q : plates) CHECK(!Meet(back, q) && !Meet(info, q));
                    // A tap where a plate is now: that move. (BattleScreen.cpp adds the lift back.)
                    const float x = honey ? 1200.f : 1700.f, y = (honey ? 664.f + 96.f * 2 : 700.f + 86.f * 2) - up;
                    CHECK(menu.TapStyled((s32)std::lround(x / 4.5f - 40.f / 3.f), (s32)std::lround(y / 4.5f + menu.Lift()), s) == BattleKeys::A && menu.Cursor() == 2);
                }
            }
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
    CHECK(missing == 0 && s_slicesUsed.size() > 20);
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
        for (GlyphFamily glyphs : { GlyphFamily::ThreeDS, GlyphFamily::PlayStation })
        {
            if (dump && glyphs != GlyphFamily::ThreeDS) continue;
            { Settings st = GetSettings(); st.glyphs = glyphs; SetSettings(st); }
            for (const LangSet &l : Langs)
            {
                UseSet(l);
                for (const Scene &s : Scenes(l))
                    for (int honey = 0; honey < 2; honey++)
                    {
                        const std::string name = std::string(LookName(honey)) + "/" + (font ? "game font" : "nunito") + "/" + l.code + "/" + s.name;
                        const std::vector<Op> ops = Draw(s, honey);
                        if (dump) { Dump(dump, name, ops); continue; }
                        CHECK(!ops.empty());
                        LayoutOf(name, ops);
                        screens++;
                    }
            }
        }
        { Settings st = GetSettings(); st.glyphs = GlyphFamily::ThreeDS; SetSettings(st); }
        if (dump) continue;
        UseSet(Langs[1]);
        Motion();
    }
    if (dump) { UI::Design::SetGameFont(false); Page(dump); Royal(dump); std::fprintf(dump, "]\n"); std::fclose(dump); return 0; }
    UI::Design::SetGameFont(false);
    UseSet(Langs[0]);
    Lifted();
    Royal(nullptr);
    Page(nullptr);
    Files(art);
    std::printf("  layout: %d screens, %d problems; smallest text S %.0f: %s\n", screens, s_problems, s_smallest, s_smallestText.c_str());
    CHECK(s_problems == 0);
    UI::Design::SetGameFontSource(nullptr);
    UI::PublishGameAssets(nullptr);
    std::printf("move_info_styled_test: %d checks, %d failed\n", checks, failures);
    return failures ? 1 : 0;
}
