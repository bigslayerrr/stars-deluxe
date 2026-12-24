// The Party's main list in Alola Edge and Hau'oli Honeycomb (Screens/PartyStyled.cpp),
// recorded as the host gets it. Both looks x both fonts x 6 languages x every state:
//   - no text on another text, on a badge, a gauge, a gender sign or a button; every text inside its
//     pill, row, card and the picture; nothing under its smallest size
//   - every slice it names is in UI/SliceTable.inc and in plugin/art/ui
//   - every state but the battle's list is drawn here; with ui_style current or a host without slices the
//     Current list records the same bytes as without this change
//   - the motion: at rest when it says so, Reduced / Off never move, the card never shows two sets
//   - taps: rows and chips, on the picture, apart
//   - the recorded size against the 32 KB slot, all through the motion
//
//   party_styled_test [lang dir] [art dir] [--dump file]     (--dump: the scenes as JSON, for tools/)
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
#include "Screens/MenuParts.hpp"
#include "Screens/PartyStyled.hpp"
#include "Settings.hpp"
#include "UI/Design.hpp"
#include "UI/GameAssets.hpp"
#include "UI/IconService.hpp"
#include "UI/LineBreak.hpp"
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
        m.valid = true; m.type = (u8)((i * 5 + 1) % 18); m.category = (u8)(i % 3); m.pp = (u8)(i % 2 ? 40 : 5);
        s_assets.moveNames[i] = l.move[i - 1];
    }
    s_assets.moves[1].type = 6;     // Bug: Italian's COLEOTTERO
    s_assets.moveNames[9] = "WWWWWWWWWWWWWWWW";     // 9: a name, no data
}

// --- Scenes ---
// Item descriptions as long as the games' (the longest take six lines on the item card), and one too long for it.
static std::string CardText(int which)
{
    const std::string long1 = "When held by a Pok\xC3\xA9mon, this Berry is eaten in battle once the holder's HP falls below half, and it restores a quarter "
                              "of the holder's maximum HP. Out of battle it can be used on a Pok\xC3\xA9mon to restore the same amount.";
    switch (which % 3)
    {
    case 0: return "Restores the HP of one Pok\xC3\xA9mon by 20 points.";
    case 1: return long1;
    default: return long1 + " " + long1;
    }
}
static PartyMonView Mon(const LangSet &l, int i)
{
    PartyMonView m;
    m.valid = true;
    m.name = m.species = l.name[i % 6];
    m.level = (u8)(i == 0 ? 100 : 47 - i);
    m.gender = (u8)(i % 3);
    m.maxHp = (u16)(i == 0 ? 714 : 80 + 17 * i); m.hp = (u16)(i == 0 ? 714 : m.maxHp * (6 - i) / 6);
    m.icon = (u16)(i + 1); m.iconReady = true;
    m.types[0] = (u8)((i * 4 + 11) % 18); m.types[1] = i % 2 ? (u8)((i * 7 + 2) % 18) : (u8)0xFF;
    m.itemId = (u16)(i % 2 ? 0 : 1 + i); m.item = i % 2 ? "" : l.item[(i / 2) % 3];
    m.ability = l.ability[i % 3];
    m.expToNext = m.level == 100 ? 0 : 471; m.expFrac = m.level == 100 ? 1.f : 0.2f * i;
    for (int k = 0; k < 4; k++) { m.moves[k] = (u16)(1 + (i * 4 + k) % 8); m.pp[k] = (u8)(k == 0 ? 0 : 3 + k); m.ppUps[k] = 3; }
    return m;
}
struct Scene { std::string name; PartyView view; };
static std::vector<Scene> Scenes(const LangSet &l)
{
    std::vector<Scene> out;
    const auto party = [&](int n) { PartyView v; for (int i = 0; i < n; i++) v.mons.push_back(Mon(l, i)); return v; };
    const auto add = [&](const std::string &name, const PartyView &v) { out.push_back({ name, v }); };
    for (int c = 0; c < 6; c++) { PartyView v = party(6); v.cursor = c; add("cursor " + std::to_string(c + 1), v); }
    for (int n = 1; n <= 5; n++) { PartyView v = party(n); v.cursor = n - 1; add(std::to_string(n) + " in the party", v); }
    for (int s = 0; s <= 6; s++)
    {
        PartyView v = party(6);
        for (PartyMonView &m : v.mons) { m.level = 100; m.maxHp = 714; m.hp = s == 0 ? 0 : 128; m.status = (u32)s; m.types[0] = 6; m.types[1] = 1; m.gender = 1; }
        add(s == 0 ? "all fainted" : "status " + std::to_string(s), v);
    }
    { PartyView v = party(6); for (auto &m : v.mons) { m.name = "WWWWWWWWWWWW"; m.level = 100; m.gender = 0; } add("wide nicknames", v); }
    { PartyView v = party(6); auto &m = v.mons[0]; m.moves[1] = m.moves[2] = m.moves[3] = 0; m.itemId = 0; m.item.clear(); m.ability.clear(); m.gender = 2; add("one move, no item", v); }
    { PartyView v = party(6); auto &m = v.mons[0]; m.moves[0] = 9; m.moves[1] = 15; m.types[0] = m.types[1] = 0xFF; m.iconReady = false; m.level = 1; m.expToNext = 68116; add("data not in yet", v); }
    { PartyView v = party(6); v.mons[0].level = 99; v.mons[0].expToNext = 68116; v.mons[0].expFrac = 0.01f; add("a long way to level 100", v); }
    { PartyView v = party(6); v.battlePrompts = 3; add("swap picker after a catch", v); }
    { PartyView v = party(6); v.battlePrompts = 4; add("picker", v); }
    { PartyView v = party(1); v.battlePrompts = 0; add("alone", v); }
    // --- The other states (BUILD-SPEC-party-states.md) ---
    const auto page = [&](const std::string &name, PartyPage p, int cursor, const std::function<void(PartyView &)> &set) {
        PartyView v = party(6); v.page = p; v.cursor = cursor; set(v); add(name, v);
    };
    for (int c = 0; c < 6; c++) page("menu on " + std::to_string(c + 1), PartyPage::Menu, c, [c](PartyView &v) { v.menuCursor = c % 5; });
    { PartyView v = party(1); v.page = PartyPage::Menu; v.mons[0].itemId = 0; v.menuCursor = 3; add("menu alone", v); }
    page("menu, wide name", PartyPage::Menu, 5, [](PartyView &v) { v.mons[5].name = "WWWWWWWWWWWW"; });
    page("move", PartyPage::Swap, 3, [](PartyView &v) { v.swapFrom = 1; });
    page("move, just started", PartyPage::Swap, 1, [](PartyView &v) { v.swapFrom = 1; });
    const auto items = [&](PartyView &v, int n) {
        for (int i = 0; i < n; i++) { PartyBagItem it; it.id = (u16)(i + 1); it.count = (u16)(i % 3 == 0 ? 999 : 1 + i % 9); it.name = i % 4 == 3 ? "Thunderinium Z--Held" : l.item[i % 3]; v.items.push_back(it); }
    };
    for (int n : { 0, 1, 6, 7, 60 })
        for (int at : { 0, n / 2, n - 1 })
        {
            if (at < 0 || (n < 3 && at != 0)) continue;
            page("items " + std::to_string(n) + " at " + std::to_string(at + 1), PartyPage::Items, n % 6, [&](PartyView &v) {
                v.giving = n != 7; v.pocket = (PartyPocket)(n % 4); items(v, n); v.itemCursor = at;
                if (n > 0) { v.itemFacts.id = v.items[at].id; v.itemFacts.text = CardText(n + at); } });
        }
    page("items, wide name", PartyPage::Items, 0, [&](PartyView &v) { v.mons[0].name = "WWWWWWWWWWWW"; items(v, 8); });
    // The item card on a TM (Use item): the move's name; 9 has a name but no data, so the item's.
    for (u16 move : { 3, 9 })
        page("items, a TM, move " + std::to_string(move), PartyPage::Items, 2, [&](PartyView &v) {
            v.giving = false; v.pocket = PartyPocket::TMs; items(v, 6); v.itemCursor = 1;
            v.itemFacts.id = v.items[1].id; v.itemFacts.move = move; v.itemFacts.text = CardText(1); });
    // TM rows (Use item): each row in sight names its move, as PartyScreen.cpp sets them; 9 has a name but no
    // data and 0 isn't known yet, so those two are the item's name; the last number is too long for its place.
    for (int at : { 0, 3, 7 })
        page("items, TM rows at " + std::to_string(at + 1), PartyPage::Items, 1, [&](PartyView &v) {
            v.giving = false; v.pocket = PartyPocket::TMs;
            static const u16 moves[8] = { 1, 2, 3, 9, 0, 4, 5, 6 };
            const int first = std::max(0, std::min(at - PartyStyledItemsBefore, 8 - PartyStyledItemRows));     // the rows in sight
            for (int i = 0; i < 8; i++)
            {
                PartyBagItem it; it.id = (u16)(328 + i); it.count = 1; it.move = i >= first && i < first + PartyStyledItemRows ? moves[i] : (u16)0;
                it.name = i == 7 ? std::string("WWWWWWWW08") : "TM0" + std::to_string(i + 1); v.items.push_back(it);
            }
            v.itemCursor = at; v.itemFacts.id = v.items[at].id; v.itemFacts.move = v.items[at].move; v.itemFacts.text = CardText(at); });
    const std::string who = l.name[0];
    const auto choice = [](const std::string &label, u16 move = 0, u8 pp = 0) { PartyChoice c; c.label = label; c.move = move; c.pp = pp; return c; };
    for (int at : { 0, 1 })
        page("switch the items? " + std::to_string(at), PartyPage::Ask, at, [&](PartyView &v) {
            v.ask.title = who + " is already holding " + l.item[2] + ".\nSwitch it for the " + l.item[1] + "?"; v.ask.choices = { choice("Yes"), choice("No") }; v.askCursor = at; });
    page("the game asks", PartyPage::Ask, 2, [&](PartyView &v) {
        v.ask.title = std::string("The game asks about the ") + l.item[1] + "\n(L+R shows the bottom screen)";
        for (int i = 1; i <= 4; i++) v.ask.choices.push_back(choice("Option " + std::to_string(i)));
        v.ask.choices.push_back(choice("Cancel")); v.askCursor = 4; });
    for (int at = 0; at < 5; at++)
        page("forget a move " + std::to_string(at + 1), PartyPage::Ask, 1, [&](PartyView &v) {
            v.ask.title = std::string(at == 4 ? "WWWWWWWWWWWW" : who.c_str()) + " wants to learn " + l.move[3] + ".\nForget which move?"; v.ask.moves = true;
            for (int i = 0; i < 4; i++) v.ask.choices.push_back(choice(l.move[v.mons[1].moves[i] - 1], v.mons[1].moves[i], v.mons[1].pp[i]));
            v.ask.choices.push_back(choice(std::string("Don't learn ") + l.move[3])); v.askCursor = at; });
    page("restore PP of", PartyPage::Ask, 0, [&](PartyView &v) {
        v.ask.title = "Restore PP of which move?"; v.ask.moves = true;
        for (int i = 0; i < 2; i++) v.ask.choices.push_back(choice(l.move[v.mons[0].moves[i] - 1], v.mons[0].moves[i], v.mons[0].pp[i]));
        v.ask.choices.push_back(choice("Cancel")); v.askCursor = 2; });
    { PartyView v = party(6); v.busy = std::string("Giving ") + l.item[1] + " to " + who + "..."; add("busy", v); }
    { PartyView v = party(6); v.note = who + " is now holding the " + l.item[1] + "."; add("note", v); }
    { PartyView v = party(6); v.note = std::string("WWWWWWWWWWWW is already holding ") + l.item[1] + " (L+R shows it)"; add("long note", v); }
    { PartyView v = party(6); v.note = "ok"; add("short note", v); }
    for (int h : { 3, 8, 30, 80 }) { PartyView v = party(6); v.cursor = 1; v.mons[1].egg = true; v.mons[1].hatchCycles = (u8)h; v.mons[1].hp = v.mons[1].maxHp = 0; v.mons[4].egg = true; add("egg " + std::to_string(h), v); }
    { PartyView v = party(6); v.cursor = 1; v.mons[1] = PartyMonView(); v.mons[2] = PartyMonView(); add("unreadable", v); }
    { PartyView v = party(6); v.cursor = 1; v.mons[1].egg = true; v.page = PartyPage::Menu; add("menu on an egg", v); }
    { PartyView v = party(6); v.cursor = 3; v.mons[1].egg = true; v.page = PartyPage::Swap; v.swapFrom = 1; add("moving an egg", v); }
    for (int s : { 0, 1, 5 })
        for (int pk : { 0x11, 0x10 })
        {
            PartyView v = party(6);
            for (PartyMonView &m : v.mons) { m.shiny = m.hiddenAbility = true; m.pokerus = (u8)pk; m.status = (u32)s; m.level = 100; m.types[0] = 6; m.types[1] = 12; if (pk == 0x10) m.gender = 2; }
            add("marks, status " + std::to_string(s) + (pk == 0x11 ? "" : ", cured"), v);
        }
    { PartyView v = party(6); for (auto &m : v.mons) { m.name = "WWWWWWWWWWWW"; m.level = 100; m.gender = 0; m.shiny = true; } add("wide nicknames, shiny", v); }
    return out;
}

// --- What the host is handed, back in 1080p mockup px ---
struct Box { float x0, y0, x1, y1; };
struct Op
{
    enum Kind { Text, Slice, Fill, Image } kind = Text;
    Box b = {};
    float x = 0, base = 0, size = 0, fit = 0, spacing = 0, rim = 0, drop = 0;
    int weight = 0; bool italic = false, game = false; char align = 'l';
    u32 colour = 0, ink = 0, address = 0;
    int src[4] = {}; float radius = 0; int alpha = 255;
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
        else if (d[0] == Record::OpSlice)
        {
            o.kind = Op::Slice; o.alpha = d[2]; o.s.assign((const char *)d + 20, d[3]);
            o.b = { X(d + 4), L(d + 6), X(d + 4) + L(d + 8), L(d + 6) + L(d + 10) };
            for (int i = 0; i < 4; i++) o.src[i] = (int)s16(d + 12 + 2 * i);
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

#include "picture_widths.hpp"

static void Layout(const std::string &where, const std::vector<Op> &ops, PartyLook look, int rows)
{
    const auto bad = [&](const std::string &what) {
        if (s_problems++ < (std::getenv("LAYOUT_ALL") ? 1 << 30 : 40)) std::printf("  %s: %s\n", where.c_str(), what.c_str());
    };
    const Box picture = { 0.f, 0.f, 1920.f, 1080.f };
    std::vector<Box> pills;             // hold their own text
    std::vector<std::pair<std::string, Box>> solid;
    std::vector<const Op *> texts;
    std::map<std::string, Box> open;    // a three-slice's parts, joined
    for (size_t i = 0; i < ops.size(); i++)
    {
        const Op &o = ops[i];
        if (o.kind == Op::Slice)
        {
            s_slicesUsed.insert(o.s);
            const bool h3 = Starts(o.s, "typepill_") || o.s == "chip_46" || o.s == "hc_x_pill_56" || Starts(o.s, "hc_p_lv_") || o.s == "mark_ha_24";
            if (h3)
            {
                const UI::Slices::Info *s = UI::Slices::Find(o.s.c_str());
                CHECK(s != nullptr);
                if (s == nullptr) continue;
                if (o.src[0] == 0) open[o.s] = Box{ o.b.x0 - s->ox, o.b.y0 - s->oy, 0.f, o.b.y0 - s->oy + s->shapeH };
                if (o.src[0] + o.src[2] == s->pngW && o.src[0] != 0)
                {
                    Box b = open[o.s];
                    b.x1 = o.b.x1 - (s->pngW - s->shapeW + s->ox);
                    pills.push_back(b);
                }
            }
            else if (o.s.find("p_opt_") != std::string::npos)
                pills.push_back(ShapeOf(o));
            else if (Starts(o.s, "cat_") || Starts(o.s, "gender_") || Starts(o.s, "hc_gender_") || Starts(o.s, "hc_t_male") || Starts(o.s, "hc_t_female") || Starts(o.s, "ball_") || Starts(o.s, "button_") || Starts(o.s, "mark_s")
                     || o.s == "p_disc_86" || o.s == "p_disc_300" || Starts(o.s, "p_portrait") || Starts(o.s, "hc_p_gem_") || o.s == "p_ball_icon_38" || o.s == "hc_p_ball_36")
            {
                if (o.s == "hc_p_gem_118_halo") continue;
                solid.push_back({ o.s, ShapeOf(o) });
            }
        }
        else if (o.kind == Op::Fill && o.b.x1 - o.b.x0 < 1900.f)
        {
            const float h = o.b.y1 - o.b.y0;
            if (o.colour << 8 == 0x24100C00u) solid.push_back({ "a gauge", o.b });
            else if (std::fabs(h - 28.f) < 0.6f && o.colour << 8 != 0x442E2A00u) pills.push_back(o.b);     // a status pill
        }
        else if (o.kind == Op::Text)
            texts.push_back(&o);
    }
    const bool honey = look == PartyLook::Honeycomb;
    std::vector<Box> panels;
    if (honey) panels.push_back({ 48.f + 24.f, 144.f, 768.f - 24.f, 915.f });
    else { panels.push_back({ 0.f, 140.f, 720.f - 24.f, 940.f }); panels.push_back({ 1284.f, 48.f, 1896.f, 1032.f }); }
    if (honey)
        for (int i = 0; i < rows; i++)
        {
            const float x = i % 2 ? 1328.f : 1372.f;
            for (float dx : { 0.f, -16.f }) panels.push_back({ x + dx, 144.f + 135.f * i, x + dx + 500.f - 14.f, 240.f + 135.f * i });
        }
    for (const Box &p : pills) if (!In(p, picture)) bad("a pill off the picture");
    for (const Op &o : ops)     // the A menu
        if (o.kind == Op::Slice && o.s.find("p_menu_420x") != std::string::npos)
        {
            const Box m = ShapeOf(o);
            if (!In(m, Box{ 768.f, 48.f, 1272.f, 1032.f }) ) bad("the menu leaves its place");
            panels.push_back({ m.x0 + 24.f, m.y0 + 12.f, m.x1 - 24.f, m.y1 - 8.f });
        }
    for (size_t i = 0; i < pills.size(); i++)
        for (size_t j = i + 1; j < pills.size(); j++)
            if (Meet(pills[i], pills[j])) bad("two pills meet at " + std::to_string((int)pills[j].x0) + ", " + std::to_string((int)pills[j].y0));
    for (const auto &s : solid)
        for (const Box &p : pills)
            if (Meet(s.second, p) && !In(s.second, p)) bad(s.first + " meets a pill at " + std::to_string((int)p.x0) + ", " + std::to_string((int)p.y0));
    for (size_t i = 0; i < texts.size(); i++)
    {
        const Op &t = *texts[i];
        if (t.size < s_smallest) { s_smallest = t.size; s_smallestText = t.s + " (" + where + ")"; }
        const Box *home = nullptr;
        for (const Box &p : pills)
        {
            if (!Meet(t.b, p)) continue;
            const float in = p.x1 - p.x0 < 40.f ? 3.f : 6.f;
            if (In(t.b, Box{ p.x0 + in, p.y0, p.x1 - in, p.y1 })) home = &p;
            else bad("\"" + t.s + "\" spills over a pill");
        }
        bool inside = home != nullptr || (t.s == "?" && std::any_of(solid.begin(), solid.end(), [&](const auto &s) { return In(t.b, s.second); }));  // on its disc or gem
        for (const Box &p : panels) inside = inside || In(t.b, p);
        if (!inside) bad("\"" + t.s + "\" outside every panel: " + std::to_string((int)t.b.x0) + ".." + std::to_string((int)t.b.x1) + ", " + std::to_string((int)t.b.y0));
        for (const auto &s : solid)
            if (t.s != "?" && Meet(t.b, s.second) && !(Starts(s.first, "button_") && In(t.b, s.second, 1.5f)))
                bad("\"" + t.s + "\" on " + s.first);
        for (size_t j = i + 1; j < texts.size(); j++)
            if (Meet(t.b, texts[j]->b)) bad("\"" + t.s + "\" on \"" + texts[j]->s + "\"");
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
        if (o.kind == Op::Fill) std::fprintf(f, ",\"r\":%.2f", o.radius);
        if (o.kind == Op::Slice) std::fprintf(f, ",\"s\":%s,\"src\":[%d,%d,%d,%d]", Quote(o.s).c_str(), o.src[0], o.src[1], o.src[2], o.src[3]);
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

static void States(void)
{
    const LangSet &l = Langs[0];
    PartyView good;
    for (int i = 0; i < 3; i++) good.mons.push_back(Mon(l, i));
    const char *why = nullptr;
    CHECK(PartyLookFor(good, UiStyle::AlolaEdge, true, &why) == PartyLook::Edge && why[0] == 0);
    CHECK(PartyLookFor(good, UiStyle::Honeycomb, true) == PartyLook::Honeycomb);
    CHECK(PartyLookFor(PartyView(), UiStyle::Honeycomb, true) == PartyLook::Honeycomb);     // the loading gap
    CHECK(PartyLookFor(good, UiStyle::Current, true) == PartyLook::Current);
    CHECK(PartyLookFor(good, UiStyle::AlolaEdge, false) == PartyLook::Current);
    // Every page, message and mark has its drawing now; the battle's list is still the battle's.
    const auto styled = [&](const std::function<void(PartyView &)> &change) {
        PartyView v = good;
        change(v);
        CHECK(PartyLookFor(v, UiStyle::AlolaEdge, true) == PartyLook::Edge && PartyLookFor(v, UiStyle::Honeycomb, true) == PartyLook::Honeycomb);
        CHECK(PartyLookFor(v, UiStyle::Current, true) == PartyLook::Current && PartyLookFor(v, UiStyle::Honeycomb, false) == PartyLook::Current);
    };
    for (PartyPage page : { PartyPage::Menu, PartyPage::Swap, PartyPage::Items, PartyPage::Ask }) styled([page](PartyView &v) { v.page = page; });
    styled([](PartyView &v) { v.busy = "Swapping..."; });
    styled([](PartyView &v) { v.note = "Moved Dartrix"; });
    styled([](PartyView &v) { v.mons[1].valid = false; });
    styled([](PartyView &v) { v.mons[1].egg = true; });
    styled([](PartyView &v) { v.mons[2].shiny = v.mons[2].hiddenAbility = true; v.mons[0].pokerus = 0x11; });
    for (int prompts : { 1, 2 })
    {
        PartyView v = good;
        v.battlePrompts = prompts;
        CHECK(PartyLookFor(v, UiStyle::Honeycomb, true, &why) == PartyLook::Current && why[0] != 0);
    }
    // The Current list is what it was: the new fields change neither its drawing nor its key.
    PartySetDock(true);
    for (int prompts : { 0, 1, 2, 3, 4 })
    {
        PartyView a = good, b = good;
        a.battlePrompts = b.battlePrompts = prompts;
        for (PartyMonView &m : b.mons) { m.types[0] = 5; m.types[1] = 6; m.expToNext = 9; m.expFrac = .5f; }
        Ops([&](UI::Canvas &c) { DrawParty(c, a); });
        const std::vector<u8> one = s_raw;
        Ops([&](UI::Canvas &c) { DrawParty(c, b); });
        CHECK(!one.empty() && one == s_raw && PartyViewKey(a) == PartyViewKey(b));
    }
    // The styled key follows what the styled list shows.
    PartyView a = good, b = good;
    a.look = b.look = PartyLook::Edge;
    CHECK(PartyViewKey(a) == PartyViewKey(b) && PartyViewKey(a) != PartyViewKey(good));
    b.mons[0].expToNext++; CHECK(PartyViewKey(a) != PartyViewKey(b)); b = a;
    b.mons[0].types[0] = 3; CHECK(PartyViewKey(a) != PartyViewKey(b)); b = a;
    b.look = PartyLook::Honeycomb; CHECK(PartyViewKey(a) != PartyViewKey(b));
    // A host without slices gets nothing from the styled drawing (it never asks for it).
    UI::Record::BlockForTest().hostFlags = UI::Record::HostDraws;
    const std::vector<Op> none = Ops([&](UI::Canvas &c) { DrawPartyStyled(c, a, PartyClock()); });
    CHECK(none.empty());
    UI::Record::BlockForTest().hostFlags = UI::Record::HostDraws | UI::Record::HostSlices;
}

static void Taps(void)
{
    PartyView v;
    for (int i = 0; i < 6; i++) v.mons.push_back(Mon(Langs[0], i));
    for (PartyLook look : { PartyLook::Edge, PartyLook::Honeycomb })
    {
        v.look = look;
        Ops([&](UI::Canvas &c) { DrawPartyStyled(c, v, PartyClock()); });
        CHECK(s_hits.size() == 3);
        std::vector<UI::Rect> all;
        for (int i = 0; i < 6; i++) all.push_back(PartyStyledRowRect(look, i));
        for (const auto &h : s_hits) all.push_back(h.r);
        for (size_t i = 0; i < all.size(); i++)
        {
            CHECK(all[i].x >= UI::Design::Sx(UI::Design::PictureLeft()) && all[i].y >= 0 && all[i].Right() <= UI::Design::Sx(UI::Design::PictureRight()) && all[i].Bottom() <= 240 && all[i].w > 15 && all[i].h >= 10);
            for (size_t j = i + 1; j < all.size(); j++)
                CHECK(!(all[i].x < all[j].Right() && all[j].x < all[i].Right() && all[i].y < all[j].Bottom() && all[j].y < all[i].Bottom()));
        }
        // The A menu's entries: on the menu, apart, each hit in its middle; the chips under them. No
        // entry on any other page.
        for (int row = 0; row < 6; row++)
        {
            PartyView m = v;
            m.page = PartyPage::Menu; m.cursor = row;
            m.mons[row].egg = row == 2;
            const int n = (int)PartyMenuEntries(m.mons[row].itemId != 0, 6, m.mons[row].egg).size();
            for (int i = 0; i < n; i++)
            {
                const UI::Rect r = PartyStyledOptionRect(m, i);
                CHECK(r.y >= 0 && r.Bottom() <= 240 && r.h >= 13 && PartyStyledOptionAt(m, r.x + r.w / 2, r.y + r.h / 2) == i);
                if (i > 0) CHECK(PartyStyledOptionRect(m, i - 1).Bottom() <= r.y);
            }
            CHECK(PartyStyledOptionAt(m, 300 + (int)(UI::Design::Side() / 4.5f), 120) == -1 && PartyStyledOptionAt(m, 50, 120) == -1);
            // Nothing under the last one: an Egg's menu has three.
            CHECK(PartyStyledOptionAt(m, PartyStyledOptionRect(m, n).x + 20, PartyStyledOptionRect(m, n).y + 6) == -1);
            m.page = PartyPage::List;
            const UI::Rect r = PartyStyledOptionRect(m, 0);
            CHECK(PartyStyledOptionAt(m, r.x + 5, r.y + 5) == -1);
            m.page = PartyPage::Menu; m.cursor = 6;
            CHECK(PartyStyledOptionAt(m, r.x + 5, r.y + 5) == -1);
        }
        // Which buttons each page offers.
        const auto buttons = [&](const std::function<void(PartyView &)> &set) {
            PartyView p = v; set(p);
            Ops([&](UI::Canvas &c) { DrawPartyStyled(c, p, PartyClock()); });
            std::string out;
            for (const auto &h : s_hits) out += "ABXYLR"[(int)h.button];
            return out;
        };
        PartyChoice yes, no; yes.label = "Yes"; no.label = "No";
        CHECK(buttons([](PartyView &p) { p.page = PartyPage::Menu; }) == "AB");
        CHECK(buttons([](PartyView &p) { p.page = PartyPage::Swap; p.swapFrom = 2; }) == "AB");
        CHECK(buttons([](PartyView &p) { p.page = PartyPage::Items; }) == "LRALRB" || buttons([](PartyView &p) { p.page = PartyPage::Items; }) == "ALRBLR");
        CHECK(buttons([&](PartyView &p) { p.page = PartyPage::Ask; p.ask.choices = { yes, no }; }) == "AB");
        CHECK(buttons([&](PartyView &p) { p.page = PartyPage::Ask; p.ask.moves = true; p.ask.choices = { yes, no }; }) == "A");
        CHECK(buttons([](PartyView &p) { p.busy = "Swapping..."; }).empty());
        CHECK(buttons([](PartyView &p) { p.note = "Moved Dartrix"; }).empty());
        // Not while the chips are still coming in.
        PartyClock c; c.shown = 0.3f;
        Ops([&](UI::Canvas &cv) { DrawPartyStyled(cv, v, c); });
        CHECK(s_hits.empty());
    }
}

static void Motion(void)
{
    PartyView v;
    for (int i = 0; i < 6; i++) v.mons.push_back(Mon(Langs[1], i));
    v.cursor = 1;
    u32 most = 0;
    for (PartyLook look : { PartyLook::Edge, PartyLook::Honeycomb })
    {
        v.look = look;
        const auto raw = [&](const PartyClock &c) { Ops([&](UI::Canvas &cv) { DrawPartyStyled(cv, v, c); }); most = std::max(most, s_lastUsed); return s_raw; };
        const std::vector<u8> rest = raw(PartyClock());
        const auto sweep = [&](const std::function<void(PartyClock &, float)> &set, float until, bool endsAtRest) {
            for (float t = 0.f; t < until; t += 1.f / 30.f)
            {
                PartyClock c; set(c, t);
                const bool moving = PartyStyledMoving(look, c);
                const std::vector<u8> now = raw(c);
                if (!moving && endsAtRest) CHECK(now == rest);        // "done" means nothing left to draw
                c.still = true;
                CHECK(!PartyStyledMoving(look, c) && raw(c) == rest); // Reduced / Off: at rest from the start
            }
        };
        sweep([](PartyClock &c, float t) { c.shown = t; }, 1.4f, true);
        sweep([](PartyClock &c, float t) { c.cursor = t; c.from = 4; }, 0.4f, true);
        sweep([](PartyClock &c, float t) { c.close = t; }, 0.6f, false);
        {
            // The A menu in, and out over the list: at rest it is the plain page.
            PartyView list = v;
            v.page = PartyPage::Menu;
            const std::vector<u8> menuRest = raw(PartyClock());
            for (float t = 0.f; t < 0.4f; t += 1.f / 30.f)
            {
                PartyClock c; c.menu = t;
                const std::vector<u8> now = raw(c);
                CHECK(PartyStyledMoving(look, c) == (t < 0.25f) && (t < 0.25f || now == menuRest));
                c.still = true;
                CHECK(raw(c) == menuRest);
            }
            v = list;
            for (float t = 0.f; t < 0.3f; t += 1.f / 30.f)
            {
                PartyClock c; c.menuClose = t; c.menuRow = 1; c.menuPick = 2;
                const std::vector<u8> now = raw(c);
                CHECK(PartyStyledMoving(look, c) == (t < 0.15f) && (now == rest) == (t >= 0.15f));
                c.still = true;
                CHECK(raw(c) == rest);
            }
        }
        // B's close gives up only while the game still shows its Party, never in the gap after it (Festival Plaza's is long).
        CHECK(PartyCloseGivesUp(1300, false) && !PartyCloseGivesUp(1300, true) && !PartyCloseGivesUp(800, false));
        // Closed: everything but the background has gone.
        PartyClock c; c.close = 0.5f;
        int left = 0;
        for (const Op &o : InFront(Ops([&](UI::Canvas &cv) { DrawPartyStyled(cv, v, c); })))
            left += o.b.x1 > 0.f && o.b.x0 < 1920.f && o.b.x1 - o.b.x0 < 1900.f;
        CHECK(left == 0);
        // The card's names during the cursor's move: the old one, then the new one, never both.
        bool sawOld = false, sawNew = false;
        for (float t = 0.f; t < 0.24f; t += 0.01f)
        {
            PartyClock k; k.cursor = t; k.from = 4;
            bool a = false, b = false;
            for (const Op &o : Ops([&](UI::Canvas &cv) { DrawPartyStyled(cv, v, k); }))
                if (o.kind == Op::Text && o.x < 760.f) { a = a || o.s == v.mons[4].name; b = b || o.s == v.mons[1].name; }
            CHECK(!(a && b));
            CHECK(!(a && sawNew));
            sawOld = sawOld || a; sawNew = sawNew || b;
        }
        CHECK(sawOld && sawNew);
    }
    // One 32 KB slot, less its header; half of it is the Party's own aim (Record.hpp: 6-10 KB).
    std::printf("  largest list: %u of %u bytes\n", (unsigned)most, (unsigned)(UI::Record::SlotBytes - UI::Record::SlotHeader));
    CHECK(most < (UI::Record::SlotBytes - UI::Record::SlotHeader) / 2);
}

// The item card (Give / Use item; mockups 13-item-card): on the list when its pocket
// has items, in both looks, the A menu's panel in the gap; not on an empty pocket, a question or another page; the
// cursor changes what it shows at once, never anything of another item's; what isn't in yet is left out; in and out
// with the A menu's timing; no taps.
static UI::Image s_itemIcon;
static void ItemCard(void)
{
    s_itemIcon.w = s_itemIcon.h = 32;
    s_itemIcon.rgba.assign(32 * 32 * 4, 0);
    for (int i = 0; i < 32 * 32; i++)
    {
        u8 *dot = &s_itemIcon.rgba[i * 4];
        dot[0] = 240; dot[1] = 200; dot[2] = 40; dot[3] = i % 32 > 4 && i % 32 < 27 && i / 32 > 4 && i / 32 < 27 ? 255 : 0;
    }
    static const char *const berries[8] = { "Leppa Berry", "Chesto Berry", "Persim Berry", "Sitrus Berry", "Aguav Berry", "Pecha Berry", "Oran Berry", "Rawst Berry" };
    const auto text = [](u16 id) { return "Item " + std::to_string(id) + ": " + CardText(1); };
    PartyView base;
    for (int i = 0; i < 6; i++) base.mons.push_back(Mon(Langs[0], i));
    base.page = PartyPage::Items; base.cursor = 1; base.giving = true; base.pocket = PartyPocket::Berries;
    for (int i = 0; i < 8; i++) { PartyBagItem it; it.id = (u16)(150 + i); it.count = (u16)(1 + i); it.name = berries[i]; base.items.push_back(it); }
    // What PartyScreen.cpp sets for the cursor's item: its id, and the icon and text once the Bag has them.
    const auto facts = [&](PartyView &v, bool icon, bool words) {
        v.itemFacts = PartyItemFacts();
        v.itemFacts.id = v.items[v.itemCursor].id;
        if (icon) v.itemFacts.icon = &s_itemIcon;
        if (words) v.itemFacts.text = text(v.itemFacts.id);
    };
    struct Seen
    {
        int panels = 0, flowers = 0, tokens = 0, images = 0, alpha = 0;
        Box panel = {}, flower = {}, token = {}, image = {};
        std::string tokenName, name;
        std::vector<Op> lines;              // the description, top to bottom
        std::vector<Op> ops;
        std::vector<UI::Theme::RowHit> rows;
    };
    for (PartyLook look : { PartyLook::Edge, PartyLook::Honeycomb })
    {
        const bool honey = look == PartyLook::Honeycomb;
        const float px = honey ? 806.f : 780.f, py = honey ? 358.f : 354.f;
        const Box area = { px, py, px + 420.f, py + 482.f };
        const auto see = [&](const PartyView &v, const PartyClock &c) {
            Seen s;
            s.ops = Ops([&](UI::Canvas &cv) { UI::Theme::CaptureRows(&s.rows); DrawPartyStyled(cv, v, c); UI::Theme::CaptureRows(nullptr); });
            for (const Op &o : s.ops)
            {
                if (o.kind == Op::Slice && o.s == (honey ? "hc_p_menu_420x482" : "p_menu_420x482") && std::fabs(ShapeOf(o).x0 - px) < 1.f)
                    { s.panels++; s.panel = ShapeOf(o); s.alpha = o.alpha; }
                else if (o.kind == Op::Slice && o.s == "hc_p_flora_menu_76") { s.flowers++; s.flower = ShapeOf(o); }
                else if (o.kind == Op::Slice && (Starts(o.s, "b_token_") || Starts(o.s, "b_tm_"))) { s.tokens++; s.token = ShapeOf(o); s.tokenName = o.s; }
                else if (o.kind == Op::Image && In(o.b, area, 1.f)) { s.images++; s.image = o.b; }
                else if (o.kind == Op::Text && In(o.b, area, 1.f))
                {
                    if (o.b.y1 < py + 215.f) s.name = o.s;
                    else s.lines.push_back(o);
                }
            }
            return s;
        };
        PartyView v = base;
        v.look = look;
        v.itemCursor = 3;
        facts(v, true, true);
        // At rest: the panel in the middle of the gap, level with the rows; the flower at its top left (Honeycomb
        // only); the pocket's disc with the icon on its middle; the name over the description.
        Seen s = see(v, PartyClock());
        CHECK(s.panels == 1 && std::fabs(s.panel.y0 - py) < 1.f && std::fabs(s.panel.x1 - s.panel.x0 - 420.f) < 1.f && std::fabs(s.panel.y1 - s.panel.y0 - 482.f) < 1.f);
        CHECK(s.flowers == (honey ? 1 : 0));
        if (honey) CHECK(std::fabs(s.flower.x0 - (px - 28.f)) < 1.f && std::fabs(s.flower.y0 - (py - 28.f)) < 1.f);
        CHECK(s.tokens == 1 && s.tokenName == "b_token_berry_120");
        CHECK(std::fabs((s.token.x0 + s.token.x1) / 2.f - (px + 210.f)) < 1.f && std::fabs((s.token.y0 + s.token.y1) / 2.f - (py + 90.f)) < 1.f);
        CHECK(s.images == 1 && std::fabs((s.image.x0 + s.image.x1) / 2.f - (px + 210.f)) < 5.f && std::fabs((s.image.y0 + s.image.y1) / 2.f - (py + 90.f)) < 5.f
              && std::fabs(s.image.x1 - s.image.x0 - 96.f) < 5.f);
        CHECK(s.name == berries[3]);
        CHECK(!s.lines.empty() && s.lines.size() <= 8 && Starts(s.lines[0].s, "Item 153"));
        for (const Op &o : s.lines)
            CHECK(std::fabs(o.b.x0 - (px + 32.f)) < 1.f && o.b.x1 <= px + 388.f + 1.f && o.b.y1 <= py + 454.f + 1.f && o.size >= 20.f - 0.1f && o.rim == 0.f);
        // No count on it: that stays on the row.
        for (const Op &o : s.ops) if (o.kind == Op::Text && In(o.b, area, 1.f)) CHECK(o.s.find("\xC3\x97") == std::string::npos);
        // It takes no taps: the list's six rows, none on the card.
        CHECK(s.rows.size() == 6);
        const UI::Rect card = UI::Design::PageRect(px, py, 420.f, 482.f);
        for (const auto &r : s.rows) CHECK(!(r.r.x < card.Right() && card.x < r.r.Right() && r.r.y < card.Bottom() && card.y < r.r.Bottom()));
        for (const auto &h : s_hits) CHECK(!(h.r.x < card.Right() && card.x < h.r.Right() && h.r.y < card.Bottom() && card.y < h.r.Bottom()));
        // Not on an empty pocket, a question, the A menu or the list.
        { PartyView e = v; e.items.clear(); e.itemCursor = 0; e.itemFacts = PartyItemFacts(); const Seen n = see(e, PartyClock()); CHECK(n.panels == 0 && n.tokens == 0 && n.images == 0); }
        {
            PartyView q = v; q.page = PartyPage::Ask; q.ask.title = "Switch it for the Sitrus Berry?";
            PartyChoice yes, no; yes.label = "Yes"; no.label = "No"; q.ask.choices = { yes, no };
            const Seen n = see(q, PartyClock());
            CHECK(n.panels == 0 && n.tokens == 0 && n.images == 0);
        }
        for (PartyPage p : { PartyPage::Menu, PartyPage::List, PartyPage::Swap }) { PartyView o = v; o.page = p; const Seen n = see(o, PartyClock()); CHECK(n.tokens == 0 && n.images == 0); }
        // The cursor: what it shows changes at once, the panel, flower and disc stay as they are.
        for (int at = 0; at < 8; at++)
        {
            PartyView m = v; m.itemCursor = at; facts(m, true, true);
            const Seen n = see(m, PartyClock());
            CHECK(n.name == berries[at] && !n.lines.empty() && Starts(n.lines[0].s, ("Item " + std::to_string(150 + at)).c_str()));
            CHECK(n.panels == 1 && n.panel.x0 == s.panel.x0 && n.panel.y0 == s.panel.y0 && n.token.x0 == s.token.x0 && n.token.y0 == s.token.y0 && n.tokenName == s.tokenName);
            CHECK(!PartyStyledMoving(look, PartyClock()));
            // Halfway in, the same: only how strongly it shows.
            PartyClock c; c.card = 0.1f;
            const Seen half = see(m, c);
            CHECK(half.panels == 1 && half.alpha > 0 && half.alpha < 255 && half.name == berries[at] && half.panel.x0 == s.panel.x0 && half.panel.y0 == s.panel.y0);
        }
        // What isn't in yet is left out and the rest drawn; another item's never shows.
        {
            PartyView m = v; facts(m, false, false);
            Seen n = see(m, PartyClock());
            CHECK(n.panels == 1 && n.tokens == 1 && n.images == 0 && n.lines.empty() && n.name == berries[3]);
            facts(m, false, true); n = see(m, PartyClock());
            CHECK(n.images == 0 && !n.lines.empty() && n.name == berries[3]);
            facts(m, true, false); n = see(m, PartyClock());
            CHECK(n.images == 1 && n.lines.empty() && n.name == berries[3]);
            // The cursor moved on before the Bag's caches did: the facts are still the last item's.
            m = v; m.itemCursor = 4;
            n = see(m, PartyClock());
            CHECK(n.panels == 1 && n.images == 0 && n.lines.empty() && n.name == berries[4]);
            for (const Op &o : n.ops) CHECK(o.kind != Op::Text || o.s.find("Item 153") == std::string::npos);
            CHECK(!PartyItemCardOf(m).facts.icon && PartyItemCardOf(m).facts.text.empty() && PartyItemCardOf(m).item.id == 154);
        }
        // A TM (Use item): its type's disc, no icon, the move's name; 9 has no data: the pocket's disc and the item's name.
        {
            PartyView m = v; m.giving = false; m.pocket = PartyPocket::TMs; facts(m, true, true); m.itemFacts.move = 3;
            Seen n = see(m, PartyClock());
            CHECK(n.tokenName == std::string("b_tm_") + UI::Plate::TypeSlug(s_assets.moves[3].type) + "_120" && n.images == 0);
            CHECK(n.name == s_assets.moveNames[3] && !n.lines.empty());
            m.itemFacts.move = 9; n = see(m, PartyClock());
            CHECK(n.tokenName == "b_token_tms_120" && n.images == 1 && n.name == berries[3]);
        }
        // In and out with the A menu's timing; at rest the plain pages; Reduced / Off never move.
        {
            const auto raw = [&](const PartyView &p, const PartyClock &c) { Ops([&](UI::Canvas &cv) { DrawPartyStyled(cv, p, c); }); return s_raw; };
            const std::vector<u8> rest = raw(v, PartyClock());
            for (float t = 0.f; t < 0.4f; t += 1.f / 30.f)
            {
                PartyClock c; c.card = t;
                CHECK(PartyStyledMoving(look, c) == (t < 0.25f) && (t < 0.25f || raw(v, c) == rest));
                c.still = true;
                CHECK(!PartyStyledMoving(look, c) && raw(v, c) == rest);
            }
            PartyView after = v; after.page = PartyPage::List; after.items.clear(); after.itemFacts = PartyItemFacts();
            const std::vector<u8> listRest = raw(after, PartyClock());
            for (float t = 0.f; t < 0.3f; t += 1.f / 30.f)
            {
                PartyClock c; c.cardClose = t; c.cardWas = PartyItemCardOf(v);
                const Seen n = see(after, c);
                CHECK(PartyStyledMoving(look, c) == (t < 0.15f) && (raw(after, c) == listRest) == (t >= 0.15f));
                if (t < 0.15f) CHECK(n.panels == 1 && n.name == berries[3] && n.images == 1 && !n.lines.empty());    // as it was
                c.still = true;
                CHECK(raw(after, c) == listRest);
            }
            PartyClock none; none.cardClose = 0.05f;
            CHECK(raw(after, none) == listRest);        // nothing was shown: nothing leaves
        }
        // The key follows what the card shows.
        {
            PartyView a = v, b = v;
            CHECK(PartyViewKey(a) == PartyViewKey(b));
            b.itemFacts.icon = nullptr; CHECK(PartyViewKey(a) != PartyViewKey(b)); b = a;
            b.itemFacts.text.clear(); CHECK(PartyViewKey(a) != PartyViewKey(b)); b = a;
            b.itemFacts.id = 0; CHECK(PartyViewKey(a) != PartyViewKey(b)); b = a;
            b.itemFacts.move = 3; CHECK(PartyViewKey(a) != PartyViewKey(b));
        }
    }
}

// --- TM rows (Use item; BUILD-SPEC party-states "TM rows"): "TM04 Calm Mind", no count ---
static u32 Rgb24(u8 r, u8 g, u8 b) { return (u32)b << 24 | (u32)g << 16 | (u32)r << 8; }      // as Op::colour << 8
static void TmRows(void)
{
    namespace P = UI::Plate;
    UseSet(Langs[0]);
    // A move with data whose name is too long for its row at S 30 but not at S 18 (no game's is: 341 px at most).
    const P::Font at30 = { 30.f, 1000, true, 2.6f, 3.f, 0.f };
    static const char *const words[6] = { "Clanging", "Scales", "Thousand", "Arrows", "Parabolic", "Charge" };
    std::string longName;
    for (int i = 0; P::TextWidth(longName, at30) <= 560.f; i++) longName += (longName.empty() ? "" : " ") + std::string(words[i % 6]);
    s_assets.moves[11].valid = true; s_assets.moves[11].type = 4; s_assets.moveNames[11] = longName;
    // What PartyScreen.cpp sets on Use item's TM pocket: each row in sight's move, and the cursor's facts.
    // 9 has a name but no data and 0 isn't known yet: the item's own name.
    static const u16 moves[6] = { 1, 2, 11, 9, 0, 3 };
    PartyView v;
    for (int i = 0; i < 6; i++) v.mons.push_back(Mon(Langs[0], i));
    v.page = PartyPage::Items; v.cursor = 1; v.giving = false; v.pocket = PartyPocket::TMs; v.itemCursor = 1;
    for (int i = 0; i < 6; i++)
    {
        PartyBagItem it; it.id = (u16)(328 + i); it.count = (u16)(1 + i); it.name = "TM0" + std::to_string(i + 1); it.move = moves[i];
        v.items.push_back(it);
    }
    v.itemFacts.id = v.items[1].id; v.itemFacts.move = v.items[1].move;
    const u32 white = Rgb24(0xFF, 0xFF, 0xFF), dark = Rgb24(0x3A, 0x24, 0x00), ink = Rgb24(0x0B, 0x15, 0x30);
    struct RowSeen { Box shape = {}; bool sel = false; std::vector<Op> texts; };
    for (PartyLook look : { PartyLook::Edge, PartyLook::Honeycomb })
    {
        const bool honey = look == PartyLook::Honeycomb;
        const std::string plate = honey ? "hc_p_opt_612x76" : "p_opt_596x76";
        const float rw = honey ? 612.f : 596.f, in = honey ? 0.42f * 76.f + 8.f : 0.3f * 76.f + 14.f, room = rw - 0.9f * 76.f;    // 527 / 543
        const u32 soft = honey ? Rgb24(0xC8, 0xFF, 0xF2) : Rgb24(0xBF, 0xE6, 0xFF);
        // The list's rows top to bottom, each with the texts on it.
        const auto rows = [&](const PartyView &p) {
            std::vector<RowSeen> out;
            const std::vector<Op> ops = Ops([&](UI::Canvas &cv) { DrawPartyStyled(cv, p, PartyClock()); });
            for (const Op &o : ops)
                if (o.kind == Op::Slice && (o.s == plate || o.s == plate + "_gold_sel")) { RowSeen r; r.shape = ShapeOf(o); r.sel = o.s != plate; out.push_back(r); }
            std::sort(out.begin(), out.end(), [](const RowSeen &a, const RowSeen &b) { return a.shape.y0 < b.shape.y0; });
            for (const Op &o : ops)
                if (o.kind == Op::Text)
                    for (RowSeen &r : out)
                        if (o.base > r.shape.y0 && o.base < r.shape.y1 && o.x >= r.shape.x0 && o.x <= r.shape.x1) r.texts.push_back(o);
            return out;
        };
        PartyView t = v;
        t.look = look;
        const std::vector<RowSeen> tm = rows(t);
        // Another pocket keeps its counts (and PartyScreen.cpp sets no moves there).
        PartyView c = t;
        c.pocket = PartyPocket::Items; c.itemFacts.move = 0;
        for (PartyBagItem &it : c.items) it.move = 0;
        const std::vector<RowSeen> counted = rows(c);
        CHECK(tm.size() == 6 && counted.size() == 6);
        if (tm.size() != 6 || counted.size() != 6) continue;
        for (int i = 0; i < 6; i++)
        {
            const std::vector<Op> &x = counted[i].texts;
            CHECK(x.size() == 2 && std::any_of(x.begin(), x.end(), [&](const Op &o) { return o.s == "\xC3\x97" + std::to_string(c.items[i].count); }));
        }
        for (int i = 0; i < 6; i++)
        {
            const RowSeen &r = tm[i];
            CHECK(r.sel == (i == 1));
            if (!r.sel) CHECK(std::fabs(r.shape.x1 - r.shape.x0 - rw) < 1.5f && std::fabs(r.shape.y1 - r.shape.y0 - 76.f) < 1.5f);
            for (const Op &o : r.texts) CHECK(o.s.find("\xC3\x97") == std::string::npos);      // no count
            if (moves[i] == 9 || moves[i] == 0)
            {
                // Not known: the item's own name as a plain row, still without a count.
                CHECK(r.texts.size() == 1 && r.texts[0].s == t.items[i].name && std::fabs(r.texts[0].size - 30.f) < 0.6f);
                continue;
            }
            const Op *number = nullptr, *move = nullptr, *plain = nullptr;
            for (const Op &o : r.texts) { if (o.s == t.items[i].name) number = &o; if (o.s == s_assets.moveNames[moves[i]]) move = &o; }
            for (const Op &o : counted[i].texts) if (o.s == c.items[i].name) plain = &o;
            CHECK(r.texts.size() == 2 && number != nullptr && move != nullptr && plain != nullptr);
            if (number == nullptr || move == nullptr || plain == nullptr) continue;
            // The number at the row's normal text left (where another pocket's name stands); the name 12 px after
            // it; one baseline, the row's middle + 0.329 x the name's size; italic, wght 1000; within W - 0.9 H.
            if (!r.sel) CHECK(std::fabs(number->x - (r.shape.x0 + in)) < 1.5f);
            CHECK(std::fabs(number->x - plain->x) < 0.6f);
            CHECK(std::fabs(move->x - number->b.x1 - 12.f) < 2.f);
            CHECK(std::fabs(number->base - move->base) < 0.6f);
            if (!r.sel) CHECK(std::fabs(move->base - (r.shape.y0 + 38.f + 0.329f * move->size)) < 1.5f);
            CHECK(number->italic && move->italic && number->weight == 1000 && move->weight == 1000 && number->align == 'l' && move->align == 'l');
            CHECK(move->b.x1 - number->x <= room + 2.f);
            if (moves[i] == 11)     // too long: both shrink together, the number at 0.8 of the name, the name not under S 18
                CHECK(move->size < 30.f - 0.6f && move->size >= 18.f - 0.6f && std::fabs(number->size - 0.8f * move->size) < 0.7f);
            else
                CHECK(std::fabs(number->size - 24.f) < 0.6f && std::fabs(move->size - 30.f) < 0.6f);
            // Selected: both #3A2400 without an outline; else the look's light number and a white name, outlined.
            if (r.sel) CHECK(number->colour << 8 == dark && move->colour << 8 == dark && number->rim == 0.f && move->rim == 0.f);
            else CHECK(number->colour << 8 == soft && move->colour << 8 == white && number->rim > 0.f && move->rim > 0.f && number->ink << 8 == ink && move->ink << 8 == ink);
        }
        // A number too long for its place (Korean, Chinese): its digits only, as in the Bag.
        {
            PartyView w = t;
            w.items[0].name = "WWWWWWWW01";
            const std::vector<RowSeen> n = rows(w);
            CHECK(n.size() == 6 && n[0].texts.size() == 2);
            if (n.size() == 6) CHECK(std::any_of(n[0].texts.begin(), n[0].texts.end(), [](const Op &o) { return o.s == "01"; }));
        }
        // The key follows the rows' moves.
        { PartyView a = t, b = t; b.items[0].move = 4; CHECK(PartyViewKey(a) != PartyViewKey(b)); }
    }
    UseSet(Langs[0]);
}

static void Pieces(void)
{
    namespace P = UI::Plate;
    const P::Font f = { 28.f, 1000, false, 3.f, 4.f, 0.f };
    P::Wrapped w = P::FitWrap(f, "Blaze", 196.f, 22.f, 20.f);
    CHECK(w.line[1].empty() && w.font.size == 28.f);
    w = P::FitWrap(f, "Queenly Majesty Majesty", 196.f, 22.f, 20.f);
    CHECK(!w.line[1].empty() && w.font.size == 20.f && P::TextWidth(w.line[0], w.font) <= 196.f && P::TextWidth(w.line[1], w.font) <= 196.f);
    w = P::FitWrap(f, "Donaudampfschifffahrt", 196.f, 22.f, 20.f);
    CHECK(w.line[1].empty() && w.font.size >= 10.f && P::TextWidth(w.line[0], w.font) <= 196.f);
    CHECK(P::Fit(f, "WWWWWWWWWWWW", 100.f, 18.f).size == 18.f);
    CHECK(std::string(P::TypeSlug(17)) == "fairy" && std::string(P::TypeSlug(0xFF)) == "normal");
}

// Chinese, Japanese and Korean (UI/Design.cpp, UI/PlateKit.cpp, UI/LineBreak.hpp): a full-width character
// the font lacks is one em wide, and a line breaks between two of them (never before 。 or after 「),
// so the game's text stays in its box. Text without them: the same lines and widths as before.
namespace OldWrap
{
    namespace P = UI::Plate;
    // PlateKit's WrapLines and FitWrap before CJK breaks, word for word.
    static std::vector<std::string> WrapLines(const P::Font &f, const std::string &text, float room)
    {
        std::vector<std::string> out(1);
        for (size_t at = 0; at < text.size();)
        {
            if (text[at] == '\n') { out.push_back(""); at++; continue; }
            if (text[at] == ' ') { at++; continue; }
            const size_t end = std::min(text.find_first_of(" \n", at), text.size());
            const std::string word = text.substr(at, end - at);
            if (out.back().empty()) out.back() = word;
            else if (P::TextWidth(out.back() + " " + word, f) <= room) out.back() += " " + word;
            else out.push_back(word);
            at = end;
        }
        return out;
    }
    static P::Wrapped FitWrap(const P::Font &f, const std::string &text, float room, float one, float two)
    {
        P::Wrapped out;
        out.line[0] = text;
        out.font = P::Fit(f, text, room, one);
        if (P::TextWidth(text, out.font) <= room) return out;
        P::Font small = f;
        small.size = two;
        size_t best = std::string::npos;
        float bestW = 0.f;
        for (size_t at = text.find(' '); at != std::string::npos; at = text.find(' ', at + 1))
        {
            const float w = std::max(P::TextWidth(text.substr(0, at), small), P::TextWidth(text.substr(at + 1), small));
            if (best == std::string::npos || w < bestW) { best = at; bestW = w; }
        }
        if (best == std::string::npos)
        {
            out.font = P::Fit(f, text, room, 10.f);
            return out;
        }
        out.line[0] = text.substr(0, best);
        out.line[1] = text.substr(best + 1);
        out.font = P::Fit(P::Fit(small, out.line[0], room, 10.f), out.line[1], room, 10.f);
        return out;
    }
}

static void Cjk(void)
{
    namespace P = UI::Plate;
    namespace LB = UI::LineBreak;
    CHECK(!UI::Design::GameFontActive());   // Nunito: the widths the apps' fallback font draws
    const P::Font f = { 28.f, 800, false, 0.f, 0.f, 0.f };
    // The game's own lines (the Chinese one is in tests/battle_switch_prompt_test.cpp too).
    const std::string zh = "哈乌打算派出火斑喵。要替换宝可梦吗？", ja = "通信中です。しばらくお待ちください。",
                      ko = "통신 중입니다. 잠시만 기다려 주세요.", quoted = "「" + ja + "」";
    const auto starts = [](const std::string &s, const char *with) { return s.compare(0, std::strlen(with), with) == 0; };
    const auto ends = [](const std::string &s, const char *with) {
        const size_t n = std::strlen(with);
        return s.size() >= n && s.compare(s.size() - n, n, with) == 0;
    };
    const auto whole = [](const std::string &s) {   // no line starts inside a UTF-8 character
        return s.empty() || ((unsigned char)s[0] & 0xC0) != 0x80;
    };

    // Widths: a full-width character is one em (it was 0.6), full-width punctuation too.
    CHECK(std::fabs(P::TextWidth("漢", f) - 28.f) < 0.01f);
    CHECK(std::fabs(P::TextWidth("。", f) - 28.f) < 0.01f && std::fabs(P::TextWidth("？", f) - 28.f) < 0.01f);
    CHECK(std::fabs(P::TextWidth(zh, f) - 18.f * 28.f) < 0.05f);
    CHECK(std::fabs(P::TextWidth(ja, f) - 18.f * 28.f) < 0.05f);
    CHECK(std::fabs(P::TextWidth("한", f) - 28.f) < 0.01f);
    // A combining voicing mark adds nothing: か + U+3099 is as wide as か.
    CHECK(std::fabs(P::TextWidth("\xE3\x81\x8B\xE3\x82\x99", f) - 28.f) < 0.01f);
    // Anything else Nunito lacks: still the average 0.6 em; Nunito's own: its own advance.
    CHECK(std::fabs(P::TextWidth("\xD0\x96", f) - 0.6f * 28.f) < 0.01f);   // U+0416, Cyrillic
    CHECK(std::fabs(P::TextWidth("Pokémon Ultra Sun", f) - 9266.f * 28.f / 1000.f) < 0.01f);
    CHECK(std::fabs(P::TextWidth("Queenly Majesty", P::Font{ 28.f, 1000, false, 0.f, 0.f, 0.f }) - 8223.f * 28.f / 1000.f) < 0.01f);

    // The break rules themselves.
    CHECK(LB::IsWide(0x4E00) && LB::IsWide(0x3042) && LB::IsWide(0xAC00) && LB::IsWide(0xFF01) && !LB::IsWide('A') && !LB::IsWide(0xE9));
    CHECK(LB::NextBreak(zh, 0, zh.size()) == 3);                        // after 哈
    CHECK(!LB::CanBreak(0x55B5, 0x3002) && LB::CanBreak(0x3002, 0x8981)); // never before 。, after it yes
    CHECK(!LB::CanBreak(0x300C, 0x901A) && LB::CanBreak(0x901A, 0x4FE1)); // never after 「
    CHECK(!LB::CanBreak('a', 'b') && !LB::CanBreak(0x4E00, ' '));
    CHECK(LB::LastBreak("Lorem ipsum dolor") == std::string("Lorem ipsum dolor").rfind(' '));
    CHECK(LB::LastBreak("Loremipsum") == std::string::npos);
    CHECK(LB::LastBreak(zh) == zh.size() - 6);                          // before 吗？, not before ？
    for (size_t i = 0; i < zh.size(); i++) if (LB::BreakAt(zh, i)) CHECK(i % 3 == 0);   // never inside a character

    // Chinese without a space wraps inside the room: 7 characters (196 px) a line at 200.
    {
        const std::vector<std::string> lines = P::WrapLines(f, zh, 200.f);
        CHECK(lines == (std::vector<std::string>{ "哈乌打算派出火", "斑喵。要替换宝", "可梦吗？" }));
        std::string joined;
        for (const std::string &l : lines) { CHECK(P::TextWidth(l, f) <= 200.f && whole(l)); joined += l; }
        CHECK(joined == zh);   // nothing added, nothing lost
    }
    // Japanese too; 。 stays at the end of its line.
    {
        const std::vector<std::string> lines = P::WrapLines(f, ja, 200.f);
        CHECK(lines == (std::vector<std::string>{ "通信中です。し", "ばらくお待ちく", "ださい。" }));
        std::string joined;
        for (const std::string &l : lines) { CHECK(P::TextWidth(l, f) <= 200.f && !starts(l, "。")); joined += l; }
        CHECK(joined == ja);
    }
    // At one character a line: never a line starting with 。 or 」, never one ending in 「.
    {
        const std::vector<std::string> lines = P::WrapLines(f, quoted, 42.f);
        CHECK(lines.size() > 10 && lines.front() == "「通" && lines.back() == "い。」");
        for (const std::string &l : lines) CHECK(!starts(l, "。") && !starts(l, "」") && !ends(l, "「") && whole(l));
    }
    // Korean breaks only at its spaces, never inside a word.
    {
        const std::vector<std::string> lines = P::WrapLines(f, ko, 120.f);
        CHECK(lines.size() > 1);
        std::string joined;
        for (const std::string &l : lines)
        {
            CHECK(P::TextWidth(l, f) <= 120.f && whole(l) && !starts(l, ".") && !starts(l, " "));
            joined += (joined.empty() ? "" : " ") + l;
        }
        CHECK(joined == ko);
    }
    // No break at a no-break space, a plain quote or a voicing mark next to Chinese or Japanese.
    {
        CHECK(!UI::LineBreak::CanBreak(0x4E2D, 0x00A0) && !UI::LineBreak::CanBreak(0x00A0, 0x6587));
        CHECK(!UI::LineBreak::CanBreak('"', 0x4E2D) && !UI::LineBreak::CanBreak(0x304B, 0x3099));
        CHECK(!UI::LineBreak::CanBreak(0xD1B5, 0xC2E0) && UI::LineBreak::CanBreak(0x4E2D, 0x6587));
    }
    // FitWrap: two lines, the most even place that isn't before 。 (it was one line, shrunk).
    {
        const P::Wrapped w = P::FitWrap(f, zh, 300.f, 28.f, 24.f);
        CHECK(w.line[0] == "哈乌打算派出火斑" && w.line[1] == "喵。要替换宝可梦吗？" && w.font.size == 24.f);
        CHECK(P::TextWidth(w.line[0], w.font) <= 300.f && P::TextWidth(w.line[1], w.font) <= 300.f);
    }
    // MenuParts::Wrap with too many lines: the last one cut between characters, then "…".
    {
        const MenuParts::Flow flow = MenuParts::Wrap(f, zh + zh, 200.f, 2, 1.3f, 28.f, 0.f, true);
        CHECK(flow.lines.size() == 2 && flow.font.size == 28.f);
        for (const std::string &l : flow.lines) CHECK(P::TextWidth(l, flow.font) <= 200.f * 0.985f && whole(l));
        if (flow.lines.size() == 2) CHECK(ends(flow.lines[1], "\xE2\x80\xA6") && flow.lines[1].size() > 3);
    }

    // Latin, accents and all: the very lines and splits of before.
    const char *latin[] = { "Decidueye used Spirit Shackle! The wild Pikipek can no longer escape!",
                            "Pokémon  Ultra Sun\nÉvolution… «Très bien» (ok) [x] {y}", " leading and trailing ", "Donaudampfschifffahrt",
                            "Queenly Majesty Majesty", "Lv. 100 — ♂ ♀ “quoted” ‘single’", "" };
    for (const char *t : latin)
        for (float room : { 60.f, 120.f, 196.f, 300.f, 900.f })
        {
            CHECK(P::WrapLines(f, t, room) == OldWrap::WrapLines(f, t, room));
            for (float two : { 18.f, 24.f })
            {
                const P::Wrapped now = P::FitWrap(f, t, room, 26.f, two), old = OldWrap::FitWrap(f, t, room, 26.f, two);
                CHECK(now.line[0] == old.line[0] && now.line[1] == old.line[1] && now.font.size == old.font.size);
            }
            CHECK(LB::LastBreak(t) == std::string(t).rfind(' '));
        }
}

using RestClock = PartyClock;
static std::vector<Op> Draw(const PartyView &v, const PartyClock &c) { return Ops([&](UI::Canvas &cv) { DrawPartyStyled(cv, v, c); }); }
#include "rest_check.inc"

static void Files(const std::string &art)
{
    int missing = 0;
    for (const std::string &s : s_slicesUsed)
    {
        CHECK(UI::Slices::Find(s.c_str()) != nullptr);
        bool found = false;
        for (const char *dir : { "battle-d", "battle-e", "common-d", "menu-d", "menu-e" })
            found = found || std::ifstream(art + "/" + dir + "/" + s + ".png").good();
        if (!found) { missing++; std::printf("  no PNG: %s\n", s.c_str()); }
    }
    CHECK(missing == 0 && s_slicesUsed.size() > 80);
    std::printf("  %d slices drawn, every PNG there\n", (int)s_slicesUsed.size());
}

// The party card's points to the next level, grouped as the Summary's Exp. row and the player's language do
// (Lang::Thousands): "68.116" in German, never "68116".
static void ExpLeft(void)
{
    for (const LangSet &l : Langs)
    {
        UseSet(l);
        for (const Scene &s : Scenes(l))
        {
            if (s.name != "a long way to level 100") continue;
            for (PartyLook look : { PartyLook::Edge, PartyLook::Honeycomb })
            {
                PartyView v = s.view;
                v.look = PartyLookFor(v, look == PartyLook::Edge ? UiStyle::AlolaEdge : UiStyle::Honeycomb, true);
                const std::vector<Op> ops = Ops([&](UI::Canvas &c) { DrawPartyStyled(c, v, PartyClock()); });
                const std::string want = Lang::Fill(Lang::Get("party.exp_to_level", "{exp} to Lv.{level}"), { { "exp", Lang::GroupDigits("68116", l.code) }, { "level", "100" } });
                bool grouped = false, bare = false;
                for (const Op &o : ops)
                    if (o.kind == Op::Text) { grouped = grouped || o.s == want; bare = bare || o.s.find("68116") != std::string::npos; }
                CHECK(grouped && !bare);
            }
        }
    }
    UseSet(Langs[0]);
}

int main(int argc, char **argv)
{
    const std::string dir = argc > 1 && argv[1][0] != '-' ? argv[1] : "../lang", art = argc > 2 && argv[2][0] != '-' ? argv[2] : "../art/ui";
    FILE *dump = nullptr;
    for (int i = 1; i + 1 < argc; i++) if (std::string(argv[i]) == "--dump") dump = std::fopen(argv[i + 1], "wb");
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
    UseSet(Langs[0]);
    States();
    Taps();
    ItemCard();
    TmRows();
    Pieces();
    Cjk();
    ExpLeft();
    if (dump) std::fprintf(dump, "[");
    int screens = 0;
    for (int font = 0; font < 2; font++)
    {
        UI::Design::SetGameFont(font == 1);
        CHECK(UI::Design::GameFontActive() == (font == 1));
        for (GlyphFamily glyphs : { GlyphFamily::ThreeDS, GlyphFamily::PlayStation })
        {
            { Settings st = GetSettings(); st.glyphs = glyphs; SetSettings(st); }
            for (const LangSet &l : Langs)
            {
                UseSet(l);
                for (const Scene &s : Scenes(l))
                    for (PartyLook look : { PartyLook::Edge, PartyLook::Honeycomb })
                    {
                        PartyView v = s.view;
                        v.look = PartyLookFor(v, look == PartyLook::Edge ? UiStyle::AlolaEdge : UiStyle::Honeycomb, true);
                        CHECK(v.look == look);
                        const std::vector<Op> ops = Ops([&](UI::Canvas &c) { DrawPartyStyled(c, v, PartyClock()); });
                        const std::string name = std::string(look == PartyLook::Edge ? "edge" : "honeycomb") + "/" + (font ? "game font" : "nunito") + "/" + l.code + "/" + s.name;
                        Layout(name, ops, look, (int)v.mons.size());
                        screens++;
                        if (dump && glyphs == GlyphFamily::ThreeDS && font == 0) Dump(dump, name, ops);
                    }
            }
        }
        { Settings st = GetSettings(); st.glyphs = GlyphFamily::ThreeDS; SetSettings(st); }
        UseSet(Langs[1]);
        Motion();
    }
    if (dump)
    {
        UI::Design::SetGameFont(false);
        UseSet(Langs[0]);
        for (PartyLook look : { PartyLook::Edge, PartyLook::Honeycomb })
        {
            PartyView v = Scenes(Langs[0])[1].view;
            v.look = look;
            const auto frame = [&](const char *what, float t, const PartyClock &c) {
                char n[64]; std::snprintf(n, sizeof n, "%s/motion/%s/%.2f", look == PartyLook::Edge ? "edge" : "honeycomb", what, t);
                Dump(dump, n, Ops([&](UI::Canvas &cv) { DrawPartyStyled(cv, v, c); }));
            };
            for (float t : { 0.2f, 0.45f, 0.6f, 0.85f }) { PartyClock c; c.shown = t; frame("in", t, c); }
            for (float t : { 0.02f, 0.06f, 0.14f }) { PartyClock c; c.cursor = t; c.from = 0; frame("cursor", t, c); }
            for (float t : { 0.15f, 0.25f }) { PartyClock c; c.close = t; frame("close", t, c); }
        }
        std::fprintf(dump, "]\n");
        std::fclose(dump);
    }
    UI::Design::SetGameFont(false);
    for (const LangSet &l : Langs)
    {
        UseSet(l);
        for (const Scene &s : Scenes(l))
            for (PartyLook look : { PartyLook::Edge, PartyLook::Honeycomb })
            {
                PartyView v = s.view;
                v.look = look;
                Widths((look == PartyLook::Edge ? "edge/" : "honeycomb/") + std::string(l.code) + "/" + s.name, [&] { return Ops([&](UI::Canvas &c) { DrawPartyStyled(c, v, PartyClock()); }); });
            }
    }
    UseSet(Langs[1]);
    for (float aspect : PictureShapes) { UI::Design::SetPictureAspect(aspect); Taps(); }
    UI::Design::SetPictureAspect(16.f / 9.f);
    UseSet(Langs[1]);
    RestChecks();
    std::printf("  picture widths: %d screens\n", s_widths);
    Files(art);
    std::printf("  layout: %d screens, %d problems; smallest text S %.0f: %s\n", screens, s_problems, s_smallest, s_smallestText.c_str());
    CHECK(s_problems == 0);
    UI::Design::SetGameFont(false);
    UI::Design::SetGameFontSource(nullptr);
    UI::PublishGameAssets(nullptr);
    std::printf("party_styled_test: %d checks, %d failed\n", checks, failures);
    return failures ? 1 : 0;
}
