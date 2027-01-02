// The Party's Summary in Alola Edge and Hau'oli Honeycomb (Screens/SummaryStyled.cpp),
// recorded as the host gets it. Both looks x both fonts x 6 languages x every page and state:
//   - no text on another text, on a badge, a gauge or a button; every text inside its pill, row, card
//   - every slice it names is in UI/SliceTable.inc and in plugin/art/ui
//   - ui_style current, or a host without slices: DrawSummary's bytes and key as without this change
//   - the motion: at rest when it says so, Reduced / Off never move, never two pages or moves at once
//   - taps: tabs, moves and chips, on the picture, apart
//   - what the Info page decodes: nature, characteristic, the ID No.
//   - the recorded size against the 32 KB slot, all through the motion
//
//   summary_styled_test [lang dir] [art dir] [--dump file]     (--dump: the scenes as JSON, for tools/)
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
#include "PartyData.hpp"
#include "Screens/SummaryStyled.hpp"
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
// Our own sentences, as long as the longest the games have in each language.
struct TextSet { const char *code, *move, *ability, *nature, *characteristic, *place, *ball; };
static const TextSet &Texts(const char *code)
{
    static const TextSet sets[6] = {
        { "en", "The user strikes with all its weight and may leave the target unable to act for a turn. If it misses, the user is hurt instead, and badly so.",
          "When it is hit by a move that makes contact, it may leave the attacker poisoned, and its own Speed rises.", "Adamant", "Somewhat of a clown", "Seaward Cave: Inner Room", "Premier Ball" },
        { "de", "Der Anwender greift mit seinem ganzen Gewicht an und hindert das Ziel vielleicht eine Runde lang am Handeln. Geht der Angriff daneben, schadet er sich selbst.",
          "Wird es von einer Attacke mit direktem Kontakt getroffen, vergiftet es den Angreifer eventuell und die eigene Initiative steigt.", "Hitzig", "Nimmt Dinge sehr genau", "Ohana-Farm: hintere Wiese", "Premierball" },
        { "es", "El usuario golpea con todo su peso y puede dejar al objetivo sin poder actuar durante un turno. Si falla, es el usuario quien resulta herido, y de gravedad.",
          "Cuando recibe un movimiento de contacto puede envenenar al atacante, y además aumenta su propia Velocidad.", "Miedosa", "Le gusta mucho relajarse", "Cueva Sotavento: interior", "Honor Ball" },
        { "it", "Chi la usa colpisce con tutto il proprio peso e può impedire al bersaglio di agire per un turno. Se fallisce, è chi la usa a subire danni molto gravi.",
          "Quando subisce una mossa che implica contatto può avvelenare chi attacca, e inoltre aumenta la propria Velocità.", "Allegra", "Un po' pagliaccio, a volte", "Grotta Sottovento: interno", "Premier Ball" },
        { "pt-BR", "The user strikes with all its weight and may leave the target unable to act for a turn. If it misses, the user is hurt instead, and badly so.",
          "When it is hit by a move that makes contact, it may leave the attacker poisoned, and its own Speed rises.", "Adamant", "Somewhat of a clown", "Seaward Cave: Inner Room", "Premier Ball" },
        { "fr", "Le lanceur frappe de tout son poids et peut emp\u00eacher la cible d'agir pendant un tour. En cas d'\u00e9chec, c'est lui qui est gravement bless\u00e9.",
          "Quand il subit une attaque directe, il peut empoisonner l'attaquant, et sa propre Vitesse augmente aussi.", "Bizarre", "Aime dormir tr\u00e8s longtemps", "Grotte Sous-les-Flots : salle", "Honor Ball" },
    };
    for (const TextSet &t : sets) if (std::strcmp(t.code, code) == 0) return t;
    return sets[0];
}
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
    s_assets.moveDescriptions.assign(16, "");
    for (int i = 1; i <= 8; i++) s_assets.moveDescriptions[i] = i % 2 ? Texts(l.code).move : "Sings.";
    s_assets.moves[1].type = 6;     // Bug: Italian's COLEOTTERO
    s_assets.moveNames[9] = "WWWWWWWWWWWWWWWW";     // 9: a name, no data
}

// --- Scenes ---
static SummaryView Sum(const LangSet &l, int page, int i = 0)
{
    const TextSet &t = Texts(l.code);
    SummaryView v;
    PartyMonView &m = v.mon;
    v.pos = i % 6; v.count = 6; v.page = (u8)page; v.moveCursor = 1;
    m.valid = true;
    m.name = m.species = l.name[i % 6];
    m.level = (u8)(i == 0 ? 100 : 47 - i); m.gender = (u8)(i % 3);
    m.maxHp = (u16)(i == 0 ? 714 : 80 + 17 * i); m.hp = (u16)(m.maxHp * (6 - i) / 6);
    m.icon = (u16)(i % 6 + 1); m.iconReady = true;
    m.types[0] = (u8)((i * 4 + 11) % 18); m.types[1] = i % 2 ? (u8)((i * 7 + 2) % 18) : (u8)0xFF;
    m.itemId = 1; m.item = l.item[i % 3]; m.ability = l.ability[i % 3]; m.nature = t.nature;
    m.expToNext = m.level == 100 ? 0 : 471; m.expFrac = m.level == 100 ? 1.f : 0.2f * i;
    static const u8 ivs[6] = { 31, 30, 0, 1, 16, 26 }, evs[6] = { 252, 252, 6, 0, 0, 0 }, base[6] = { 78, 255, 75, 74, 5, 150 };
    static const u16 stats[6] = { 714, 526, 104, 86, 99, 317 };
    for (int k = 0; k < 6; k++)
    {
        m.ivs[k] = ivs[(k + i) % 6]; m.evs[k] = evs[(k + i) % 6];
        v.base[k] = base[(k + i) % 6]; v.stats[k] = stats[k]; v.markings[k] = (u8)((k + i) % 3); v.balls[k] = (u8)(k < 4 ? 0 : k - 3);
    }
    for (int k = 0; k < 4; k++) { m.moves[k] = (u16)(1 + (i * 4 + k) % 8); m.pp[k] = (u8)(k == 0 ? 0 : 3 + k); m.ppUps[k] = 3; m.moveNames[k] = l.move[(i * 4 + k) % 8]; }
    v.dexNo = 2; v.alolaNo = true; v.trainer = "Elio"; v.trainerId = "482117";
    v.natureUp = 3; v.natureDown = 5; v.characteristic = t.characteristic;
    v.place = t.place; v.metLevel = 5; v.exp = 5670; v.abilityText = t.ability; v.ball = t.ball;
    return v;
}
struct Scene { std::string name; SummaryView view; };
static std::vector<Scene> Scenes(const LangSet &l)
{
    std::vector<Scene> out;
    static const char *const pages[3] = { "info", "stats", "moves" };
    for (int p = 0; p < 3; p++)
    {
        const auto add = [&](const std::string &name, const std::function<void(SummaryView &)> &set, int i = 0) {
            SummaryView v = Sum(l, p, i);
            set(v);
            out.push_back({ std::string(pages[p]) + " " + name, v });
        };
        for (int i = 0; i < 6; i++) add("mon " + std::to_string(i + 1), [](SummaryView &) {}, i);
        for (int c = 0; c < 4; c++) add("cursor " + std::to_string(c + 1), [c](SummaryView &v) { v.moveCursor = (u8)c; });
        add("marks", [](SummaryView &v) { PartyMonView &m = v.mon; m.shiny = m.hiddenAbility = true; m.pokerus = 0x11; m.status = 1; m.types[0] = 6; m.types[1] = 12; for (bool &h : m.hyperTrained) h = true; });
        add("marks, cured, no gender", [](SummaryView &v) { PartyMonView &m = v.mon; m.shiny = m.hiddenAbility = true; m.pokerus = 0x10; m.status = 5; m.gender = 2; v.abilityText = "Short."; });
        add("fainted", [](SummaryView &v) { v.mon.hp = 0; });
        add("two moves", [](SummaryView &v) { v.mon.moves[2] = v.mon.moves[3] = 0; });
        add("one move, no item", [](SummaryView &v) { v.mon.moves[1] = v.mon.moves[2] = v.mon.moves[3] = 0; v.mon.itemId = 0; v.mon.item.clear(); });
        add("wide nickname", [](SummaryView &v) { v.mon.name = "WWWWWWWWWWWW"; v.mon.gender = 1; v.trainer = "WWWWWWWWWWWW"; v.trainerId = "000001"; });
        add("wide nickname, shiny", [](SummaryView &v) { v.mon.name = "WWWWWWWWWWWW"; v.mon.gender = 1; v.mon.shiny = true; });
        add("not known yet", [](SummaryView &v) {
            v.characteristic.clear(); v.place.clear(); v.abilityText.clear(); v.ball.clear(); v.dexNo = 0; v.natureUp = v.natureDown = -1;
            for (u8 &b : v.base) b = 0;
            v.mon.ability.clear(); v.mon.nature.clear(); v.mon.types[0] = v.mon.types[1] = 0xFF; v.mon.iconReady = false;
            v.mon.moves[0] = 9; v.mon.moves[1] = 15; v.mon.moveNames[0].clear(); v.mon.moveNames[1].clear(); });
        add("from another game, five digits", [](SummaryView &v) { v.place.clear(); v.alolaNo = false; v.dexNo = 721; v.trainerId = "48211"; });
        add("hatched, level 1", [](SummaryView &v) { v.hatched = true; v.metLevel = 0; v.mon.level = 1; v.mon.expToNext = 68116; v.exp = 1250000; v.mon.evs[0] = v.mon.evs[1] = 0; });
        add("from elsewhere (Battle Tree)", [](SummaryView &v) { v.count = 1; v.pos = 0; });
        add("alone", [](SummaryView &v) { v.count = 1; v.pos = 0; v.mon.itemId = 0; });
        add("two in the party", [](SummaryView &v) { v.count = 2; v.pos = 1; });
        for (int h : { 3, 8, 30, 80 }) add("egg " + std::to_string(h), [h](SummaryView &v) { v.mon.egg = true; v.mon.hatchCycles = (u8)h; });
        add("unreadable", [](SummaryView &v) { v.mon = PartyMonView(); });
        for (int i = 0; i < 6; i++) add("3D model " + std::to_string(i + 1), [](SummaryView &v) { v.model = true; }, i);
        add("3D model, egg", [](SummaryView &v) { v.model = true; v.mon.egg = true; });
        add("3D model, unreadable", [](SummaryView &v) { v.model = true; v.mon = PartyMonView(); });
        add("a very long description", [](SummaryView &v) { v.abilityText += " " + v.abilityText; });
    }
    return out;
}

// --- What the host is handed, back in 1080p mockup px ---
struct Box { float x0, y0, x1, y1; };
struct Op
{
    enum Kind { Text, Slice, Fill, Image, Line, Path } kind = Text;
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
    Box clip = { -1e6f, -1e6f, 1e6f, 1e6f };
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
        else if (d[0] == Record::OpClip)
        {
            clip = { X(d + 4), L(d + 6), X(d + 4) + L(d + 8), L(d + 6) + L(d + 10) };
            continue;
        }
        else if (d[0] == Record::OpGradient)      // the background: what its clip leaves of it
        {
            o.kind = Op::Fill; o.colour = u32At(d + 16);
            o.b = { std::max(clip.x0, X(d + 4)), std::max(clip.y0, L(d + 6)), std::min(clip.x1, X(d + 4) + L(d + 8)), std::min(clip.y1, L(d + 6) + L(d + 10)) };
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

#include "picture_widths.hpp"

static void Layout(const std::string &where, const std::vector<Op> &ops, PartyLook look, const SummaryView &view)
{
    const auto bad = [&](const std::string &what) {
        if (s_problems++ < (std::getenv("LAYOUT_ALL") ? 1 << 30 : 40)) std::printf("  %s: %s\n", where.c_str(), what.c_str());
    };
    const bool honey = look == PartyLook::Honeycomb, blank = !view.mon.valid || view.mon.egg;
    const Box picture = { 0.f, 0.f, 1920.f, 1080.f };
    std::vector<Box> pills;             // hold their own text
    std::vector<std::pair<std::string, Box>> solid;
    std::vector<const Op *> texts;
    std::vector<Box> panels;            // where text without a pill may stand
    std::vector<Box> tiles;             // Honeycomb's hexagons: narrower towards the top and the bottom
    std::map<std::string, Box> open;    // a three-slice's parts, joined
    if (honey) panels.push_back({ 48.f + 24.f, 144.f, 668.f - 24.f, 960.f });
    else { panels.push_back({ 48.f, 48.f, 740.f, 838.f }); panels.push_back({ 824.f, 160.f, 1872.f, 530.f }); }
    for (const Op &o : ops)
    {
        if (o.kind == Op::Slice)
        {
            s_slicesUsed.insert(o.s);
            const UI::Slices::Info *s = UI::Slices::Find(o.s.c_str());
            CHECK(s != nullptr);
            if (s == nullptr) continue;
            const bool h3 = Starts(o.s, "typepill_") || o.s == "chip_46" || o.s == "hc_x_pill_56" || o.s == "hc_s_pill_off_56" || o.s == "hc_s_lv_40" || o.s == "mark_ha_28";
            const Box b = h3 ? Box() : ShapeOf(o);
            const auto inner = [&](float side) { panels.push_back({ b.x0 + side, b.y0, b.x1 - side, b.y1 }); };
            if (h3)
            {
                if (o.src[0] == 0) open[o.s] = Box{ o.b.x0 - s->ox, o.b.y0 - s->oy, 0.f, o.b.y0 - s->oy + s->shapeH };
                if (o.src[0] + o.src[2] == s->pngW && o.src[0] != 0)
                {
                    Box p = open[o.s];
                    p.x1 = o.b.x1 - (s->pngW - s->shapeW + s->ox);
                    // The balls' pill holds the balls.
                    if (!(honey && o.s == "hc_x_pill_56" && p.x0 < 60.f)) pills.push_back(p);
                }
            }
            else if (Starts(o.s, "s_tab_")) pills.push_back(b);
            else if (Starts(o.s, "s_move_") || Starts(o.s, "hc_s_move_")) inner(honey ? 44.f : 40.f);
            else if (Starts(o.s, "hc_s_row_")) inner(46.f);
            else if (Starts(o.s, "hc_s_detail_")) inner(30.f);
            else if (Starts(o.s, "hc_s_stat_")) tiles.push_back(b);
            else if (Starts(o.s, "cat_") || Starts(o.s, "gender_") || Starts(o.s, "hc_gender_") || Starts(o.s, "hc_t_male") || Starts(o.s, "hc_t_female") || Starts(o.s, "ball_") || Starts(o.s, "button_") || Starts(o.s, "mark_s")
                     || Starts(o.s, "s_portrait") || Starts(o.s, "hc_s_gem_") || o.s == "s_disc_egg_400" || o.s == "s_bag_26")
                solid.push_back({ o.s, b });
        }
        else if (o.kind == Op::Fill && o.b.x1 - o.b.x0 < 1900.f)
        {
            const float h = o.b.y1 - o.b.y0, w = o.b.x1 - o.b.x0;
            if (o.colour << 8 == 0x24100C00u) solid.push_back({ "a gauge", o.b });
            else if (std::fabs(h - 32.f) < 0.6f && w > 40.f) pills.push_back(o.b);     // a status pill
            else if (!honey && w > 600.f && h > 50.f) panels.push_back({ o.b.x0 + 14.f, o.b.y0, o.b.x1 - 14.f, o.b.y1 });   // an Edge row
        }
        else if (o.kind == Op::Text)
            texts.push_back(&o);
        else if (o.kind == Op::Path)
            solid.push_back({ "a shape", o.b });        // a triangle, a mark, the stat hexagon
    }
    for (const Box &p : pills) if (!In(p, picture)) bad("a pill off the picture");
    for (size_t i = 0; i < pills.size(); i++)
        for (size_t j = i + 1; j < pills.size(); j++)
            if (Meet(pills[i], pills[j]) && !(std::fabs(pills[i].x0 - pills[j].x0) < 1.f && std::fabs(pills[i].x1 - pills[j].x1) < 1.f))
                bad("two pills meet at " + std::to_string((int)pills[j].x0) + ", " + std::to_string((int)pills[j].y0));
    for (const auto &s : solid)
        for (const Box &p : pills)
            if (Meet(s.second, p) && !In(s.second, p)) bad(s.first + " meets a pill at " + std::to_string((int)p.x0) + ", " + std::to_string((int)p.y0));
    for (size_t i = 0; i < solid.size(); i++)
        for (size_t j = i + 1; j < solid.size(); j++)
            if (Meet(solid[i].second, solid[j].second) && !(solid[i].first == "a shape" && solid[j].first == "a shape" && In(solid[j].second, solid[i].second))) bad(solid[i].first + " on " + solid[j].first);
    for (size_t i = 0; i < texts.size(); i++)
    {
        const Op &t = *texts[i];
        if (t.size < s_smallest) { s_smallest = t.size; s_smallestText = t.s + " (" + where + ")"; }
        bool inside = blank && t.s == "?";
        for (const Box &p : pills)
        {
            if (!Meet(t.b, p)) continue;
            const float in = p.x1 - p.x0 < 50.f ? 3.f : 6.f;
            if (In(t.b, Box{ p.x0 + in, p.y0, p.x1 - in, p.y1 })) inside = true;
            else bad("\"" + t.s + "\" spills over a pill");
        }
        for (const Box &p : panels) inside = inside || In(t.b, p);
        for (const Box &p : tiles)
        {
            const float mid = (p.y0 + p.y1) / 2.f, half = mid - p.y0, far = std::max(std::fabs(t.b.y0 - mid), std::fabs(t.b.y1 - mid));
            const float in = 0.25f * (p.x1 - p.x0) * far / half + 6.f;
            inside = inside || (far <= half && In(t.b, Box{ p.x0 + in, p.y0, p.x1 - in, p.y1 }));
        }
        if (!inside) bad("\"" + t.s + "\" outside every panel: " + std::to_string((int)t.b.x0) + ".." + std::to_string((int)t.b.x1) + ", " + std::to_string((int)t.b.y0));
        for (const auto &s : solid)
        {
            // The base stat stands on its bar's end.
            const bool base = !honey && s.first == "a gauge" && std::fabs(t.b.x1 - 1444.f) < 2.f && std::fabs(t.size - 17.f) < 0.5f;
            if (t.s != "?" && Meet(t.b, s.second) && !base && !(Starts(s.first, "button_") && In(t.b, s.second, 1.5f)))
                bad("\"" + t.s + "\" on " + s.first);
        }
        for (size_t j = i + 1; j < texts.size(); j++)
            if (Meet(t.b, texts[j]->b, 1.f)) bad(       // the sizes and places are eighths of a layer pixel
                "\"" + t.s + "\" on \"" + texts[j]->s + "\"");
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

static std::vector<Op> Draw(const SummaryView &v, const SummaryClock &c = SummaryClock()) { return Ops([&](UI::Canvas &cv) { DrawSummaryStyled(cv, v, c); }); }

// The Exp. Points row (Info page) groups its number as the player's language does (Lang::Thousands), as the passport,
// the X menu and the shop do: "1.250.000" in German, "1 250 000" with a no-break space in French.
static bool HasText(const std::vector<Op> &ops, const std::string &text) { for (const Op &o : ops) if (o.kind == Op::Text && o.s == text) return true; return false; }
static void ExpRow(void)
{
    for (const LangSet &l : Langs)
    {
        UseSet(l);
        for (const Scene &s : Scenes(l))
        {
            if (s.name != "info hatched, level 1") continue;
            for (PartyLook look : { PartyLook::Edge, PartyLook::Honeycomb })
            {
                SummaryView v = s.view;
                v.look = look;
                const std::vector<Op> ops = Draw(v);
                CHECK(HasText(ops, Lang::GroupDigits("1250000", l.code)));
                if (std::strcmp(l.code, "en") != 0) CHECK(!HasText(ops, "1,250,000"));
                // The points to the next level beside it, grouped the same way ("68.116 bis Lv. 2", not "68116").
                const std::string next = Lang::Fill(Lang::Get("party.exp_to_level", "{exp} to Lv.{level}"), { { "exp", Lang::GroupDigits("68116", l.code) }, { "level", "2" } });
                bool grouped = false, bare = false;
                for (const Op &o : ops)
                    if (o.kind == Op::Text) { grouped = grouped || o.s.find(Lang::GroupDigits("68116", l.code)) != std::string::npos; bare = bare || o.s.find("68116") != std::string::npos; }
                CHECK(grouped && !bare);
                CHECK(HasText(ops, next));
            }
        }
    }
    UseSet(Langs[0]);
}

static void States(void)
{
    CHECK(SummaryLookFor(UiStyle::AlolaEdge, true) == PartyLook::Edge && SummaryLookFor(UiStyle::Honeycomb, true) == PartyLook::Honeycomb);
    CHECK(SummaryLookFor(UiStyle::Current, true) == PartyLook::Current && SummaryLookFor(UiStyle::Honeycomb, false) == PartyLook::Current);
    // The Current Summary is what it was: the new fields change neither its drawing nor its key.
    for (int i = 0; i < 4; i++)
    {
        SummaryView a = Sum(Langs[0], 0, i), b;
        a.judge = i == 1;
        if (i == 2) a.mon.egg = true;
        if (i == 3) a.mon = PartyMonView();
        b.mon = a.mon; b.pos = a.pos; b.count = a.count; b.judge = a.judge;
        a.page = 2; a.moveCursor = 3;
        Ops([&](UI::Canvas &c) { DrawSummary(c, a); });
        const std::vector<u8> one = s_raw;
        Ops([&](UI::Canvas &c) { DrawSummary(c, b); });
        CHECK(!one.empty() && one == s_raw && SummaryViewKey(a) == SummaryViewKey(b));
    }
    // The styled key follows what the styled Summary shows.
    SummaryView a = Sum(Langs[0], 1);
    a.look = PartyLook::Edge;
    const std::function<void(SummaryView &)> changes[] = {
        [](SummaryView &v) { v.look = PartyLook::Honeycomb; }, [](SummaryView &v) { v.page = 2; }, [](SummaryView &v) { v.moveCursor = 0; },
        [](SummaryView &v) { v.balls[2] = 2; }, [](SummaryView &v) { v.dexNo = 9; }, [](SummaryView &v) { v.alolaNo = false; }, [](SummaryView &v) { v.trainer = "Selene"; },
        [](SummaryView &v) { v.trainerId = "1"; }, [](SummaryView &v) { v.natureUp = 1; }, [](SummaryView &v) { v.natureDown = 1; }, [](SummaryView &v) { v.characteristic = "x"; },
        [](SummaryView &v) { v.place = "x"; }, [](SummaryView &v) { v.metLevel = 9; }, [](SummaryView &v) { v.hatched = true; }, [](SummaryView &v) { v.exp++; },
        [](SummaryView &v) { v.stats[5]++; }, [](SummaryView &v) { v.base[5]++; }, [](SummaryView &v) { v.abilityText = "x"; }, [](SummaryView &v) { v.ball = "x"; },
        [](SummaryView &v) { v.markings[5] = (u8)(v.markings[5] ? 0 : 1); }, [](SummaryView &v) { v.mon.types[0] = 3; }, [](SummaryView &v) { v.mon.expFrac = .5f; },
        [](SummaryView &v) { v.mon.pokerus = 0x11; }, [](SummaryView &v) { v.mon.expToNext++; }, [](SummaryView &v) { v.count = 5; },
        [](SummaryView &v) { v.model = true; },
    };
    for (const auto &change : changes)
    {
        SummaryView b = a;
        CHECK(SummaryViewKey(a) == SummaryViewKey(b));
        change(b);
        CHECK(SummaryViewKey(a) != SummaryViewKey(b));
    }
    // A host without slices gets nothing from the styled drawing (it never asks for it).
    UI::Record::BlockForTest().hostFlags = UI::Record::HostDraws;
    CHECK(Draw(a).empty());
    UI::Record::BlockForTest().hostFlags = UI::Record::HostDraws | UI::Record::HostSlices;
    // Before the Summary knows which Pokemon it shows: the background and the way out.
    a.pos = -1; a.count = 1; a.mon = PartyMonView();
    Draw(a);
    CHECK(s_hits.size() == 2);
}

static void Data(void)
{
    // Names as the game stores them: its private codes for the male and female signs go out as signs fonts have.
    for (PartyLook look : { PartyLook::Edge, PartyLook::Honeycomb })
    {
        SummaryView v = Sum(Langs[0], 0);
        v.look = look;
        v.mon.name = "A\xEE\x82\x8E""B\xEE\x82\x8F""C\xEE\x82\x8D";
        bool sign = false, raw = false;
        for (const Op &o : Draw(v))
        {
            sign = sign || o.s == "A\xE2\x99\x82""B\xE2\x99\x80""C\xE2\x80\xA6";
            raw = raw || o.s.find("\xEE\x82") != std::string::npos;
        }
        CHECK(sign && !raw);
        // French "1er", "2e", an Italian heart and note: as letters and signs, as wide as they are drawn.
        {
            UI::Plate::Font f;
            CHECK(UI::Plate::TextWidth("1\xEE\x82\x8A", f) == UI::Plate::TextWidth("1er", f) && UI::Plate::TextWidth("2\xEE\x82\xA6", f) == UI::Plate::TextWidth("2e", f));
        }
        v.mon.name = "1\xEE\x82\x8A 2\xEE\x82\xA6 \xEE\x82\x92\xEE\x82\x9A";
        sign = raw = false;
        for (const Op &o : Draw(v))
        {
            sign = sign || o.s == "1er 2e \xE2\x99\xA5\xE2\x99\xAA";
            raw = raw || o.s.find("\xEE\x82") != std::string::npos;
        }
        CHECK(sign && !raw);
    }
    // Natures: Hardy none; Lonely +Atk -Def; Adamant +Atk -SpA; Timid +Spe -Atk; Bashful none; Quirky none; Careful +SpD -SpA.
    int up = -1, down = -1;
    CHECK(!NatureStats(0, up, down) && !NatureStats(18, up, down) && !NatureStats(24, up, down) && !NatureStats(25, up, down));
    CHECK(NatureStats(1, up, down) && up == 1 && down == 2);
    CHECK(NatureStats(3, up, down) && up == 1 && down == 3);
    CHECK(NatureStats(10, up, down) && up == 5 && down == 1);
    CHECK(NatureStats(23, up, down) && up == 4 && down == 3);
    int changing = 0;
    for (int n = 0; n < 25; n++) changing += NatureStats((u8)n, up, down);
    CHECK(changing == 20);
    // Characteristic: the highest IV; when two are the same, from the encryption constant on (HP Atk Def Spe SpA SpD).
    Pk7 p;
    p.ivs[3] = 28;
    CHECK(CharacteristicOf(p) == 3 * 5 + 28 % 5);
    p.ivs[5] = 28;
    p.encryptionConstant = 0; CHECK(CharacteristicOf(p) == 5 * 5 + 3);      // Speed comes before Sp. Atk
    p.encryptionConstant = 4; CHECK(CharacteristicOf(p) == 3 * 5 + 3);
    p.encryptionConstant = 5; CHECK(CharacteristicOf(p) == 5 * 5 + 3);
    int digits = 0;
    p.trainerId = 0x12345678; p.version = 32;
    CHECK(TrainerIdShown(p, digits) == 0x12345678u % 1000000u && digits == 6);
    p.version = 26;
    CHECK(TrainerIdShown(p, digits) == 0x5678u && digits == 5);
    // The ability descriptions' file proves itself.
    CHECK(UI::DescribesNames({ "Blaze", "Static" }, { "Powers up Fire-type moves.", "May paralyze on contact." }));
    CHECK(!UI::DescribesNames({ "Blaze", "Static" }, { "Powers up Fire-type moves." }) && !UI::DescribesNames({ "Blaze", "Static" }, { "Torrent", "Swarm" }) && !UI::DescribesNames({}, {}));
}

static void Taps(void)
{
    for (PartyLook look : { PartyLook::Edge, PartyLook::Honeycomb })
        for (int page = 0; page < 3; page++)
        {
            SummaryView v = Sum(Langs[2], page);
            v.look = look;
            v.mon.moves[3] = 0;
            Draw(v);
            std::string buttons;
            for (const auto &h : s_hits) buttons += "ABXYLR"[(int)h.button];
            CHECK(buttons == (page == 2 ? "LRBYA" : "LRBY"));
            // Every point answers one thing at most; each tab and move there is answers.
            int tabs = 0, moves = 0;
            for (int y = 0; y < 240; y++)
                for (int x = 0; x < 400; x++)
                {
                    const int t = SummaryTabAt(v, x, y), m = SummaryMoveUnder(v, x, y);
                    int chips = 0;
                    for (const auto &h : s_hits) chips += x >= h.r.x && x < h.r.Right() && y >= h.r.y && y < h.r.Bottom();
                    if (t >= 0) tabs |= 1 << t;
                    if (m >= 0) moves |= 1 << m;
                    if ((t >= 0) + (m >= 0) + chips > 1) { CHECK(false); y = 240; break; }
                }
            CHECK(tabs == 7 && moves == (page == 2 ? 7 : 0));
            // An Egg and "?" have no tabs, no moves, no A; from elsewhere there is no other Pokemon.
            for (bool readable : { true, false })
            {
                SummaryView e = v;
                if (readable) e.mon.egg = true; else e.mon = PartyMonView();
                Draw(e);
                buttons.clear();
                for (const auto &h : s_hits) buttons += "ABXYLR"[(int)h.button];
                CHECK(buttons == "BY" && SummaryTabAt(e, 200, 25) == -1 && SummaryMoveUnder(e, 250, 60) == -1);
            }
            const auto other = [&](const SummaryView &s) { bool any = false; for (const Op &o : Draw(s)) any = any || o.s == "button_updown_32"; return any; };
            CHECK(other(v));
            // The left / right hint: on the Moves page, and only there.
            bool pick = false;
            for (const Op &o : Draw(v)) pick = pick || o.s == "s_leftright_32";
            CHECK(pick == (page == 2));
            v.count = 1;
            CHECK(!other(v));
            v.look = PartyLook::Current;
            CHECK(SummaryTabAt(v, 200, 25) == -1 && SummaryMoveUnder(v, 250, 60) == -1);
        }
    // The move cursor: over the moves there are, around the end; an old place falls back.
    SummaryView v = Sum(Langs[0], 2);
    CHECK(SummaryMoveStep(v, 3, 1) == 0 && SummaryMoveStep(v, 0, -1) == 3 && SummaryMoveStep(v, 1, 1) == 2);
    v.mon.moves[2] = v.mon.moves[3] = 0;
    CHECK(SummaryMoveAt(v, 3) == 1 && SummaryMoveStep(v, 1, 1) == 0 && SummaryMoveStep(v, 0, -1) == 1);
    v.mon.moves[1] = 0;
    CHECK(SummaryMoveStep(v, 0, 1) == 0);
    v.mon.moves[0] = 0;
    CHECK(SummaryMoveAt(v, 2) == -1 && SummaryMoveStep(v, 0, 1) == -1);
}

static void Motion(void)
{
    u32 most = 0;
    std::string where;
    for (PartyLook look : { PartyLook::Edge, PartyLook::Honeycomb })
        for (int page = 0; page < 6; page++)     // 3 to 5: with the window onto the 3D model
        {
            SummaryView v = Sum(Langs[1], page % 3, 1);
            v.look = look;
            v.model = page >= 3;
            v.mon.shiny = v.mon.hiddenAbility = true; v.mon.pokerus = 0x11; v.mon.status = 1;
            const auto raw = [&](const SummaryClock &c) {
                Draw(v, c);
                if (s_lastUsed > most) { most = s_lastUsed; where = std::string(look == PartyLook::Edge ? "edge" : "honeycomb") + ", page " + std::to_string(page); }
                return s_raw;
            };
            const std::vector<u8> rest = raw(SummaryClock());
            const auto sweep = [&](const std::function<void(SummaryClock &, float)> &set, float until, bool endsAtRest) {
                for (float t = 0.f; t < until; t += 1.f / 30.f)
                {
                    SummaryClock c;
                    set(c, t);
                    const bool moving = SummaryStyledMoving(look, c, v.model);
                    const std::vector<u8> now = raw(c);
                    if (!moving && endsAtRest) CHECK(now == rest);              // "done" means nothing left to draw
                    c.still = true;
                    CHECK(!SummaryStyledMoving(look, c, v.model) && raw(c) == rest);     // Reduced / Off: at rest from the start
                }
            };
            sweep([](SummaryClock &c, float t) { c.shown = t; }, 1.3f, true);
            sweep([page](SummaryClock &c, float t) { c.page = t; c.fromPage = (page + 1) % 3; }, 1.1f, true);
            sweep([](SummaryClock &c, float t) { c.move = t; c.fromMove = 3; }, 0.4f, true);
            sweep([](SummaryClock &c, float t) { c.mon = t; }, 0.9f, true);
            sweep([](SummaryClock &c, float t) { c.close = t; }, 0.7f, false);
            // Closed: everything but the background has gone.
            SummaryClock c;
            c.close = 0.5f;
            int left = 0;
            for (const Op &o : InFront(Draw(v, c))) left += o.b.x1 > 0.f && o.b.x0 < 1920.f && o.b.y1 > 0.f && o.b.x1 - o.b.x0 < 1900.f;
            CHECK(left == 0);
            // The detail box during the cursor's move: the old move's words, then the new one's, never both.
            if (page != 2) continue;
            v.mon.moves[3] = 8; v.moveCursor = 0;
            bool sawOld = false, sawNew = false;
            for (float t = 0.f; t < 0.2f; t += 0.01f)
            {
                SummaryClock k;
                k.move = t; k.fromMove = 3;
                bool a = false, b = false;
                for (const Op &o : Draw(v, k))
                    if (o.kind == Op::Text && o.b.y0 > 664.f) { a = a || o.s == "Sings."; b = b || (o.weight == 800 && o.s != "Sings."); }
                CHECK(!(a && b) && !(a && sawNew));
                sawOld = sawOld || a; sawNew = sawNew || b;
            }
            CHECK(sawOld && sawNew);
        }
    std::printf("  largest list: %u of %u bytes (%s)\n", (unsigned)most, (unsigned)(UI::Record::SlotBytes - UI::Record::SlotHeader), where.c_str());
    CHECK(most < (UI::Record::SlotBytes - UI::Record::SlotHeader) / 2);
}

// The window onto the 3D model: nothing of ours lies in the opening once it is at rest, the background has no other
// gap, and everywhere else the picture is the one with the icon.
static void Window(void)
{
    float x, y, w, h;
    CHECK(!SummaryModelArea(PartyLook::Current, x, y, w, h));
    for (PartyLook look : { PartyLook::Edge, PartyLook::Honeycomb })
        for (int page = 0; page < 3; page++)
        {
            const bool honey = look == PartyLook::Honeycomb;
            SummaryView v = Sum(Langs[0], page);
            v.look = look;
            v.model = true;
            CHECK(SummaryModelArea(look, x, y, w, h));
            const float cx = x + w / 2.f, cy = y + h / 2.f;
            // How many ops lie over (px, py); the slices with an opening by their shape.
            const auto over = [&](const std::vector<Op> &ops, float px, float py) {
                int n = 0;
                for (const Op &o : ops)
                {
                    if (px < o.b.x0 || px >= o.b.x1 || py < o.b.y0 || py >= o.b.y1) continue;
                    // The leaves round the opening are empty in the middle (their PNG), the bloom on its
                    // rim lies over the model on purpose (menu-flowers BUILD-SPEC.md).
                    if (o.kind == Op::Slice && (o.s.find("s_flora_nest") != std::string::npos || o.s.find("f_back") != std::string::npos)) continue;
                    if (o.kind == Op::Path)
                    {
                        bool in = false;
                        for (size_t i = 0, k = o.xy.size() / 2 - 1; i < o.xy.size() / 2; k = i++)
                            if ((o.xy[2 * i + 1] > py) != (o.xy[2 * k + 1] > py)
                                && px < (o.xy[2 * k] - o.xy[2 * i]) * (py - o.xy[2 * i + 1]) / (o.xy[2 * k + 1] - o.xy[2 * i + 1]) + o.xy[2 * i]) in = !in;
                        if (!in) continue;
                    }
                    if (o.kind == Op::Slice && o.s.find("s_window_") != std::string::npos)
                    {
                        const float dx = std::fabs(px - cx), dy = std::fabs(py - cy);
                        const bool open = !honey ? dx * dx + dy * dy < w * w / 4.f : dy < h / 2.f && dx < w / 2.f - dy * (w / 4.f) / (h / 2.f);
                        if (open) continue;
                    }
                    n++;
                }
                return n;
            };
            const std::vector<Op> ops = Draw(v);
            int covered = 0, bare = 0, inside = 0;
            for (float py = 1.5f; py < 1080.f; py += 3.f)
                for (float px = 1.5f; px < 1920.f; px += 3.f)
                {
                    const float dx = std::fabs(px - cx), dy = std::fabs(py - cy);
                    const float edge = honey ? std::min(h / 2.f - dy, (w / 2.f - dy * (w / 4.f) / (h / 2.f) - dx) * 0.8f) : w / 2.f - std::sqrt(dx * dx + dy * dy);
                    if (std::fabs(edge) < 2.f) continue;
                    const int n = over(ops, px, py);
                    if (edge > 0.f) { inside++; covered += n != 0; }
                    else bare += n == 0;
                }
            CHECK(covered == 0 && bare == 0 && inside > 2000);
            // While it opens, the icon goes; before that, and while closing, all is as without a model.
            const auto count = [&](const SummaryClock &c, const char *what) { int n = 0; for (const Op &o : Draw(v, c)) n += o.s.find(what) != std::string::npos; return n; };
            const char *ring = honey ? "hc_s_window_card" : "s_window_";
            SummaryClock c;
            CHECK(count(c, ring) == 1 && count(c, honey ? "hc_s_gem_" : "s_portrait_") == 0);
            const auto same = [&](const SummaryClock &k) {
                SummaryView icon = v;
                icon.model = false;
                Draw(icon, k); const std::vector<u8> a = s_raw;
                Draw(v, k); return a == s_raw;
            };
            c.shown = 0.7f; CHECK(same(c));
            c = SummaryClock(); c.mon = 0.4f; CHECK(same(c));
            c = SummaryClock(); c.close = 0.1f; CHECK(same(c));
            c = SummaryClock(); c.shown = 0.9f; CHECK(count(c, ring) == 1 && count(c, honey ? "hc_s_gem_" : "s_portrait_") == 1);
            v.mon.egg = true; CHECK(same(SummaryClock()));
            v.mon = PartyMonView(); CHECK(same(SummaryClock()));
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
    CHECK(missing == 0 && s_slicesUsed.size() > 80);
    std::printf("  %d slices drawn, every PNG there\n", (int)s_slicesUsed.size());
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
    ExpRow();
    Data();
    Taps();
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
                        SummaryView v = s.view;
                        v.look = look;
                        const std::vector<Op> ops = Draw(v);
                        const std::string name = std::string(look == PartyLook::Edge ? "edge" : "honeycomb") + "/" + (font ? "game font" : "nunito") + "/" + l.code + "/" + s.name;
                        Layout(name, InFront(ops), look, v);
                        screens++;
                        if (dump && glyphs == GlyphFamily::ThreeDS && font == 0) Dump(dump, name, ops);
                    }
            }
        }
        { Settings st = GetSettings(); st.glyphs = GlyphFamily::ThreeDS; SetSettings(st); }
        UseSet(Langs[1]);
        Motion();
    Window();
    }
    if (dump)
    {
        UI::Design::SetGameFont(false);
        UseSet(Langs[0]);
        for (PartyLook look : { PartyLook::Edge, PartyLook::Honeycomb })
        {
            SummaryView v = Sum(Langs[0], 2, 1);
            v.look = look;
            const auto frame = [&](const char *what, float t, const SummaryClock &c) {
                char n[64]; std::snprintf(n, sizeof n, "%s/motion/%s/%.2f", look == PartyLook::Edge ? "edge" : "honeycomb", what, t);
                Dump(dump, n, Draw(v, c));
            };
            for (float t : { 0.2f, 0.35f, 0.5f, 0.7f }) { SummaryClock c; c.shown = t; frame("in", t, c); }
            for (float t : { 0.04f, 0.1f, 0.2f, 0.3f }) { SummaryClock c; c.page = t; c.fromPage = 1; frame("page", t, c); }
            for (float t : { 0.02f, 0.06f }) { SummaryClock c; c.move = t; c.fromMove = 3; frame("move", t, c); }
            for (float t : { 0.15f, 0.25f }) { SummaryClock c; c.close = t; frame("close", t, c); }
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
                SummaryView v = s.view;
                v.look = look;
                Widths((look == PartyLook::Edge ? "edge/" : "honeycomb/") + std::string(l.code) + "/" + s.name, [&] { return Draw(v); });
            }
    }
    UseSet(Langs[1]);
    for (float aspect : PictureShapes) { UI::Design::SetPictureAspect(aspect); Taps(); }
    UI::Design::SetPictureAspect(16.f / 9.f);
    std::printf("  picture widths: %d screens\n", s_widths);
    Files(art);
    std::printf("  layout: %d screens, %d problems; smallest text S %.0f: %s\n", screens, s_problems, s_smallest, s_smallestText.c_str());
    CHECK(s_problems == 0);
    UI::Design::SetGameFont(false);
    UI::Design::SetGameFontSource(nullptr);
    UI::PublishGameAssets(nullptr);
    std::printf("summary_styled_test: %d checks, %d failed\n", checks, failures);
    return failures ? 1 : 0;
}
