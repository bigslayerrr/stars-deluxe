// The Pokedex in Alola Edge and Hau'oli Honeycomb (Screens/DexStyled.cpp), recorded as the
// host gets it. Both looks x both fonts x 6 languages x every state (which Pokedex, the list, an island's
// Pokedex, an entry with its cards, the search's form, choices and question):
//   - no text on another text, a mark, a button or a flower; every text inside its row, plate and card, and
//     48 px inside the picture; nothing of ours where the game's 3D model or map stands
//   - every slice it names is in UI/SliceTable.inc and in plugin/art/ui
//   - ui_style current, or a host without slices: DrawPokedex' bytes as without this change
//   - the motion: at rest when it says so, Reduced / Off never move
//   - taps: rows and chips, where they are drawn; the walk through the island grid
//   - every picture width (picture_widths.hpp); the recorded size against the 32 KB slot, all through the motion
//
//   dex_styled_test [lang dir] [art dir] [--dump file [--aspect a]]     (--dump: the scenes as JSON, for tools/)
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
#include "Screens/DexStyled.hpp"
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
// The game's own words here are ours, as long as the games have them.
struct DexWords { const char *code, *category, *height, *weight, *text, *longCategory, *longText, *form[6][2], *pick[5], *title, *ask[2], *yes, *no; };
static const DexWords Words[5] = {
    { "en", "Blade Quill Pokémon", "2′04″", "35.3 lbs.", "A bit of a dandy, it spends its free time preening its wings. Any dirt on its plumage keeps it from battling well.", "Tropical Fish Pokémon",
      "It lives in warm seas and hides in the coral when something larger comes near. At night the lights on its fins blink in turn, and whole groups of them seem to talk to each other until morning.",
      { { "Sort", "Heaviest to lightest" }, { "Name", "—" }, { "Type 1", "" }, { "Type 2", "—" }, { "Color", "Brown" }, { "Shape", "Set" } },
      { "By number", "A to Z", "Heaviest to lightest", "Lightest to heaviest", "Tallest to shortest" }, "Sort", { "Do you want to exit without", "changing your settings?" }, "Yes", "No" },
    { "de", "Flügelklingen-Pokémon", "0,7 m", "16,0 kg", "Es ist ein wenig eitel und putzt in seiner freien Zeit die Flügel. Schmutz am Gefieder bringt es im Kampf aus der Ruhe.", "Tropenfisch-Pokémon",
      "Es lebt in warmen Meeren und versteckt sich zwischen Korallen, sobald etwas Größeres näher kommt. Nachts blinken die Lichter an seinen Flossen abwechselnd, und ganze Gruppen scheinen sich bis zum Morgen zu unterhalten.",
      { { "Reihenfolge", "Vom schwersten zum leichtesten" }, { "Name", "—" }, { "Typ 1", "" }, { "Typ 2", "—" }, { "Farbe", "Braun" }, { "Körperform", "Gewählt" } },
      { "Nach Nummer", "Von A bis Z", "Vom schwersten zum leichtesten", "Vom leichtesten zum schwersten", "Vom größten zum kleinsten" }, "Reihenfolge", { "Möchtest du die Suche verlassen,", "ohne die Einstellungen zu ändern?" }, "Ja", "Nein" },
    { "es", "Pokémon Pluma Filo", "0,7 m", "16,0 kg", "Es muy presumido y dedica su tiempo libre a limpiarse las alas. Si se le ensucian las plumas, no lucha bien.", "Pokémon Pez Tropical",
      "Vive en mares cálidos y se esconde entre los corales cuando se acerca algo más grande. De noche, las luces de sus aletas parpadean por turnos y grupos enteros parecen conversar hasta la mañana siguiente.",
      { { "Orden", "Del más pesado al más ligero" }, { "Nombre", "—" }, { "Tipo 1", "" }, { "Tipo 2", "—" }, { "Color", "Marrón" }, { "Forma", "Elegida" } },
      { "Por número", "De la A a la Z", "Del más pesado al más ligero", "Del más ligero al más pesado", "Del más alto al más bajo" }, "Orden", { "¿Quieres salir sin", "cambiar los ajustes?" }, "Sí", "No" },
    { "it", "Pokémon Alipenna", "0,7 m", "16,0 kg", "Un po’ vanitoso, nel tempo libero si liscia le ali. Se le piume si sporcano, non riesce più a lottare bene.", "Pokémon Pesce Tropicale",
      "Vive nei mari caldi e si nasconde tra i coralli quando si avvicina qualcosa di più grande. Di notte le luci sulle sue pinne lampeggiano a turno e interi gruppi sembrano parlarsi fino al mattino.",
      { { "Ordine", "Dal più pesante al più leggero" }, { "Nome", "—" }, { "Tipo 1", "" }, { "Tipo 2", "—" }, { "Colore", "Marrone" }, { "Forma", "Scelta" } },
      { "Per numero", "Dalla A alla Z", "Dal più pesante al più leggero", "Dal più leggero al più pesante", "Dal più alto al più basso" }, "Ordine", { "Vuoi uscire senza", "cambiare le impostazioni?" }, "Sì", "No" },
    { "fr", "Pokémon Plumefeuille", "0,7 m", "16,0 kg", "Un peu coquet, il passe son temps libre à lisser ses ailes. La moindre tache sur ses plumes l’empêche de bien combattre.", "Pokémon Poisson Tropical",
      "Il vit dans les mers chaudes et se cache dans le corail quand une créature plus grande s’approche. La nuit, les lumières de ses nageoires clignotent et des groupes entiers semblent se parler jusqu’au matin.",
      { { "Tri", "Du plus lourd au plus léger" }, { "Nom", "—" }, { "Type 1", "" }, { "Type 2", "—" }, { "Couleur", "Marron" }, { "Silhouette", "Définie" } },
      { "Par numéro", "De A à Z", "Du plus lourd au plus léger", "Du plus léger au plus lourd", "Du plus grand au plus petit" }, "Tri", { "Voulez-vous quitter sans", "modifier vos réglages ?" }, "Oui", "Non" },
};
static const DexWords &WordsOf(const LangSet &l) { for (const DexWords &w : Words) if (w.code == std::string(l.code)) return w; return Words[0]; }    // the game has no Portuguese

static std::vector<DexRow> Rows(const LangSet &l, int n)
{
    static const int states[] = { 2, 2, 0, 2, 2, 1, 1, 2, 0, 2, 1, 0, 2, 1, 2, 2 };
    std::vector<DexRow> rows;
    for (int i = 0; i < n; i++)
    {
        DexRow r;
        r.number = (u16)(i + 1);
        r.species = (u16)(722 + i % 86);
        r.state = (DexState)states[i % 16];
        if (r.state != DexState::Unseen) r.name = l.name[(i * 5 + 1) % 6];
        if (r.state == DexState::Caught) { r.types[0] = (u8)((i * 5 + 1) % 18); if (i % 3 != 2) r.types[1] = (u8)((i * 7 + 6) % 18); }
        rows.push_back(r);
    }
    return rows;
}
static DexView TopView(int cursor, bool start = false)
{
    DexView v;
    v.screen = DexScreen::Top;
    v.topCursor = cursor;
    v.evaluation = !start;
    v.counts[0] = start ? DexCounts{ 3, 1, 403 } : DexCounts{ 292, 161, 403 };
    v.counts[1] = { 124, 107, 150 }; v.counts[2] = { 31, 14, 160 }; v.counts[3] = { 160, 160, 160 }; v.counts[4] = { 0, 0, 130 };
    v.open[0] = true;
    v.open[1] = v.open[2] = !start;
    return v;
}
static DexView ListView(const LangSet &l, int count, int cursor)
{
    DexView v = TopView(0);
    v.screen = DexScreen::List;
    v.window = MakeDexWindow(Rows(l, count), cursor, DexStyledRows);
    return v;
}
static DexView GridView(const LangSet &l, DexKind dex, int cursor)
{
    DexView v = TopView(0);
    v.screen = DexScreen::Grid;
    v.dex = dex;
    v.window = MakeDexWindow(Rows(l, 150), cursor, DexGridRows);
    return v;
}
static DexView EntryView(const LangSet &l, DexKind dex, int cursor, bool hidden = false)
{
    DexView v = TopView(0);
    v.screen = DexScreen::Entry;
    v.dex = dex;
    v.window = MakeDexWindow(Rows(l, 150), cursor, 1);
    v.infoHidden = hidden;
    return v;
}
// A picture is up to two layers: the Pokedex and, over it, an entry's cards; or the search alone.
struct Scene { std::string name; DexView view; DexCards cards; DexForm form; };
static std::vector<Scene> Scenes(const LangSet &l)
{
    const DexWords &w = WordsOf(l);
    std::vector<Scene> out;
    const auto view = [&](const char *name, const DexView &v) { out.push_back({ name, v, DexCards(), DexForm() }); };
    const auto cards = [&](const char *name, const DexView &v, std::string c, std::string h, std::string g, std::string t) {
        DexCards d;
        d.category = c; d.height = h; d.weight = g; d.text = t; d.hidden = v.infoHidden;
        out.push_back({ name, v, d, DexForm() });
    };
    view("top", TopView(0));
    view("top-island", TopView(1));
    view("top-eval", TopView(DexTopEvaluation));
    view("top-start", TopView(0, true));
    { DexView v = TopView(3); for (bool &o : v.open) o = true; view("top-all", v); v.topCursor = 4; view("top-none", v); }
    view("list", ListView(l, 126, 1));
    view("list-seen", ListView(l, 126, 5));
    view("list-unseen", ListView(l, 126, 2));
    view("list-scrolled", ListView(l, 403, 200));
    view("list-end", ListView(l, 403, 402));
    view("list-results", ListView(l, 3, 1));
    view("list-one", ListView(l, 1, 0));
    view("island", GridView(l, DexKind::Melemele, 1));
    view("island-unseen", GridView(l, DexKind::Ulaula, 2));
    { DexView v = GridView(l, DexKind::Poni, 149); v.counts[4] = { 130, 130, 130 }; view("island-end", v); }
    cards("entry", EntryView(l, DexKind::Alola, 1), w.category, w.height, w.weight, w.text);
    cards("entry-long", EntryView(l, DexKind::Melemele, 9), w.longCategory, w.height, "999.9 lbs.", w.longText);
    cards("entry-longest", EntryView(l, DexKind::Ulaula, 3), "WWWWWWWWWWWW Pokémon", "WWWWWWWW", "WWWWWWWW", std::string(w.longText) + " " + w.longText + " " + w.text);
    cards("entry-short", EntryView(l, DexKind::Poni, 4), w.category, w.height, w.weight, "...");
    cards("entry-seen", EntryView(l, DexKind::Alola, 5), "?????", "?????", "?????", "");
    cards("entry-none", EntryView(l, DexKind::Alola, 1), w.category, w.height, w.weight, "");
    cards("entry-hidden", EntryView(l, DexKind::Alola, 1, true), w.category, w.height, w.weight, w.text);
    const auto form = [&](const char *name, const DexForm &f) { out.push_back({ name, DexView(), DexCards(), f }); };
    DexForm f;
    for (int i = 0; i < 6; i++) f.rows.push_back({ w.form[i][0], w.form[i][1], (u8)(i == 2 ? 6 : 0xFF) });
    for (int c : { 0, 2, 5, -1 }) { f.cursor = c; form(("search-" + std::to_string(c)).c_str(), f); }
    f = DexForm();
    f.mode = DexForm::Choice; f.title = w.title; f.cursor = 2;
    for (const char *p : w.pick) f.rows.push_back({ "", p, 0xFF });
    form("search-pick", f);
    f.title = w.form[2][0]; f.rows.clear();
    f.rows.push_back({ "", "—", 0xFF });
    for (int i = 0; i < 6; i++) f.rows.push_back({ "", l.types[(i * 5 + 1) % 18], (u8)((i * 5 + 1) % 18) });
    form("search-type", f);
    f = DexForm();
    f.mode = DexForm::Ask; f.ask[0] = w.ask[0]; f.ask[1] = w.ask[1]; f.cursor = 1;
    f.rows = { { "", w.yes, 0xFF }, { "", w.no, 0xFF } };
    form("search-ask", f);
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

#include "picture_widths.hpp"

static void LayoutOf(const std::string &where, const std::vector<Op> &ops)
{
    const auto bad = [&](const std::string &what) {
        if (s_problems++ < (std::getenv("LAYOUT_ALL") ? 1 << 30 : 40)) std::printf("  %s: %s\n", where.c_str(), what.c_str());
    };
    const Box picture = { 0.f, 0.f, 1920.f, 1080.f };
    std::vector<Box> pills;             // hold their own text
    std::vector<Box> holders;           // rows, plates, cards: a text on one stays inside it
    std::vector<Box> blooms;
    std::vector<std::pair<std::string, Box>> solid;
    std::vector<const Op *> texts;
    std::map<std::string, Box> open;    // a three-slice's parts, joined
    for (const Op &o : ops)
    {
        if (o.kind == Op::Slice)
        {
            s_slicesUsed.insert(o.s);
            const UI::Slices::Info *s = UI::Slices::Find(o.s.c_str());
            CHECK(s != nullptr);
            if (s == nullptr) continue;
            const std::string n = Starts(o.s, "hc_") ? o.s.substr(3) : o.s;
            const bool h3 = Starts(n, "typepill_") || n == "chip_46" || n == "x_pill_56";
            const Box b = h3 ? Box() : ShapeOf(o);
            const auto hold = [&](float side) { holders.push_back({ b.x0 + side, b.y0, b.x1 - side, b.y1 }); };
            if (h3)
            {
                if (o.src[0] == 0) open[o.s] = Box{ o.b.x0 - s->ox, o.b.y0 - s->oy, 0.f, o.b.y0 - s->oy + s->shapeH };
                if (o.src[0] + o.src[2] == s->pngW && o.src[0] != 0)
                {
                    Box p = open[o.s];
                    p.x1 = o.b.x1 - (s->pngW - s->shapeW + s->ox);
                    pills.push_back(p);
                }
            }
            else if (n == "d_dex" || n == "d_dex_grey") hold(40.f);
            else if (n == "d_eval" || n == "d_field") hold(36.f);
            else if (n == "d_row" || n == "d_row_unseen" || n == "d_grow" || n == "d_grow_unseen") hold(24.f);
            else if (n == "d_card_size" || Starts(n, "d_card_text")) hold(28.f);
            else if (n == "d_card_name" || n == "d_card_name_low") holders.push_back({ b.x0 + 24.f, b.y0 + 12.f, b.x1 - 24.f, b.y1 - 8.f });
            else if (Starts(n, "f_bloom_") || n == "f_spray" || n == "f_spray_small" || n == "f_corner") blooms.push_back(o.b);      // their PNGs are cut to the flower
            else if (n == "f_cluster") blooms.push_back({ o.b.x0 + 40.f, o.b.y0 + 20.f, o.b.x1, o.b.y1 });     // less the tips of its leaves
            else if (n == "d_dex_36" || n == "ball_ok_30" || n == "d_seen_30" || Starts(n, "button_")) solid.push_back({ o.s, b });
        }
        else if (o.kind == Op::Fill)
        {
            const float h = o.b.y1 - o.b.y0, w = o.b.x1 - o.b.x0;
            if (std::fabs(h - 58.f) < 0.6f && w > 400.f) holders.push_back({ o.b.x0 + 16.f, o.b.y0, o.b.x1 - 16.f, o.b.y1 });   // an info row
            else if (std::fabs(h - 40.f) < 0.6f && w > 60.f && w < 200.f) pills.push_back(o.b);                                 // a count
            else if (std::fabs(w - 640.f) < 0.6f && std::fabs(h - 212.f) < 0.6f) holders.push_back({ o.b.x0 + 16.f, o.b.y0 + 8.f, o.b.x1 - 16.f, o.b.y1 - 8.f });
            else if (std::fabs(w - 8.f) < 0.6f && h > 40.f) solid.push_back({ "the scroll bar", o.b });
        }
        else if (o.kind == Op::Text)
            texts.push_back(&o);
    }
    const auto same = [](const Box &a, const Box &b) { return std::fabs(a.x0 - b.x0) < 1.f && std::fabs(a.x1 - b.x1) < 1.f && std::fabs(a.y0 - b.y0) < 1.f; };
    for (const Box &p : pills)
    {
        if (!In(p, picture)) bad("a pill off the picture");
        for (const Box &h : holders) if (Meet(p, h) && !In(p, h, 1.f)) bad("a pill over the edge of its row or card at " + std::to_string((int)p.x0) + ", " + std::to_string((int)p.y0));
        for (const Box &b : blooms) if (Meet(p, b)) bad("a pill under a flower at " + std::to_string((int)p.x0) + ", " + std::to_string((int)p.y0));
    }
    for (size_t i = 0; i < pills.size(); i++)
        for (size_t j = i + 1; j < pills.size(); j++)
            if (Meet(pills[i], pills[j]) && !same(pills[i], pills[j]))
                bad("two pills meet at " + std::to_string((int)pills[j].x0) + ", " + std::to_string((int)pills[j].y0));
    for (const auto &s : solid)
    {
        if (!In(s.second, picture)) bad(s.first + " off the picture");
        for (const Box &p : pills)
            if (Meet(s.second, p) && !In(s.second, p)) bad(s.first + " meets a pill at " + std::to_string((int)p.x0) + ", " + std::to_string((int)p.y0));
        for (const Box &b : blooms) if (Meet(s.second, b)) bad(s.first + " under a flower");
    }
    for (size_t i = 0; i < solid.size(); i++)
        for (size_t j = i + 1; j < solid.size(); j++)
        {
            const bool bar = solid[i].first == "the scroll bar" && solid[j].first == solid[i].first;
            if (!bar && Meet(solid[i].second, solid[j].second)) bad(solid[i].first + " on " + solid[j].first);
        }
    for (size_t i = 0; i < texts.size(); i++)
    {
        const Op &t = *texts[i];
        const std::string at = " at " + std::to_string((int)t.b.x0) + ".." + std::to_string((int)t.b.x1) + ", " + std::to_string((int)t.b.y0);
        if (t.size < s_smallest) { s_smallest = t.size; s_smallestText = t.s + " (" + where + ")"; }
        // The text's own line, 48 px inside the picture.
        if (!In(t.b, Box{ 48.f, 48.f, 1872.f, 1036.f })) bad("\"" + t.s + "\" outside the margins" + at);
        for (const Box &p : pills)
        {
            if (!Meet(t.b, p)) continue;
            if (!In(t.b, Box{ p.x0 + 6.f, p.y0, p.x1 - 6.f, p.y1 })) bad("\"" + t.s + "\" spills over a pill" + at);
        }
        for (const Box &h : holders)
            if (Meet(t.b, h) && !In(t.b, h)) bad("\"" + t.s + "\" spills over its row or card" + at);
        for (const Box &b : blooms)
            if (Meet(t.b, b)) bad("\"" + t.s + "\" under a flower" + at);
        for (const auto &s : solid)
            if (Meet(t.b, s.second)) bad("\"" + t.s + "\" on " + s.first + at);
        for (size_t j = i + 1; j < texts.size(); j++)
            if (Meet(t.b, texts[j]->b, 1.f)) bad("\"" + t.s + "\" on \"" + texts[j]->s + "\"" + at);     // the sizes and places are eighths of a layer pixel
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

static const PartyLook Looks[2] = { PartyLook::Edge, PartyLook::Honeycomb };
static Scene As(Scene s, PartyLook look) { s.view.look = s.cards.look = s.form.look = look; return s; }
static std::vector<Op> Draw(const DexView &v, const DexClock &c = DexClock()) { return Ops([&](UI::Canvas &cv) { DrawDexStyled(cv, v, c); }); }
static std::vector<Op> Draw(const DexCards &v, const DexClock &c = DexClock()) { return Ops([&](UI::Canvas &cv) { DrawDexCards(cv, v, c); }); }
static std::vector<Op> Draw(const DexForm &v, const DexClock &c = DexClock()) { return Ops([&](UI::Canvas &cv) { DrawDexForm(cv, v, c); }); }
static bool HasCards(const Scene &s) { return !s.cards.category.empty(); }
static std::vector<Op> Draw(const Scene &s, const DexClock &c = DexClock())
{
    if (!s.form.rows.empty()) return Draw(s.form, c);
    std::vector<Op> ops = Draw(s.view, c);
    if (HasCards(s)) for (const Op &o : Draw(s.cards, c)) ops.push_back(o);
    return ops;
}

static void States(void)
{
    CHECK(DexLookFor(UiStyle::AlolaEdge, true) == PartyLook::Edge && DexLookFor(UiStyle::Honeycomb, true) == PartyLook::Honeycomb);
    CHECK(DexLookFor(UiStyle::Current, true) == PartyLook::Current && DexLookFor(UiStyle::Honeycomb, false) == PartyLook::Current);
    // The Current Pokedex is what it was: the new fields don't change its drawing.
    for (const Scene &s : Scenes(Langs[0]))
    {
        if (s.view.screen == DexScreen::None) continue;
        DexView a = s.view;
        a.drawn = 5;
        for (DexRow &r : a.window.rows) { r.types[0] = 3; r.types[1] = 4; r.form = 1; }
        Ops([&](UI::Canvas &c) { DrawPokedex(c, a); });
        const std::vector<u8> one = s_raw;
        Ops([&](UI::Canvas &c) { DrawPokedex(c, s.view); });
        CHECK(!one.empty() && one == s_raw);
        // And the styled one draws nothing in the Current look.
        CHECK(Draw(a).empty() && DexStyledHitTest(a, 300, 100).kind == DexTap::None);
    }
    CHECK(Draw(DexCards()).empty() && Draw(DexForm()).empty() && DexFormHitTest(DexForm(), 300, 100).kind == DexTap::None);

    // The island grid: one press at a time from anywhere to anywhere, never over the end of its last row.
    for (int count : { 130, 150, 160, 7 })
        for (int from = 0; from < count; from++)
            for (int to = 0; to < count; to++)
            {
                int at = from, steps = 0;
                while (u32 key = DexGridStep(at, to))
                {
                    at += key == DexKeyRight ? 1 : key == DexKeyLeft ? -1 : key == DexKeyDown ? DexGridColumns : key == DexKeyUp ? -DexGridColumns : 1000;
                    if (at < 0 || at >= count || ++steps > 24) break;
                }
                CHECK(at == to);
            }
    CHECK(DexGridStep(-1, 3) == 0 && DexGridStep(3, -1) == 0);

    // The form whose types a row shows: the game's own choice, else the first one seen, an Alolan form before the usual one.
    const DexFormEntry table[] = { { 19, 2 }, { 26, 2 }, { 741, 4 }, { 6, 3 } };
    std::vector<u8> flags(DexZukanBytes, 0);
    const auto see = [&](u16 species, u16 form, int region) { const int bit = DexFormBit(species, form, table, 4); flags[DexZukanSeen[region] + (bit >> 3)] |= (u8)(1 << (bit & 7)); };
    CHECK(DexFormOf(flags.data(), 19, table, 4) == 0 && DexFormOf(flags.data(), 0, table, 4) == 0 && DexFormOf(flags.data(), 9999, table, 4) == 0);
    see(19, 0, 0);
    CHECK(DexFormOf(flags.data(), 19, table, 4) == 0);
    see(19, 1, 1);
    CHECK(DexFormOf(flags.data(), 19, table, 4) == 1);
    see(741, 2, 3);
    CHECK(DexFormOf(flags.data(), 741, table, 4) == 2);
    see(6, 0, 0); see(6, 1, 0);
    CHECK(DexFormOf(flags.data(), 6, table, 4) == 0);
    const auto show = [&](u16 species, u16 form, int region) { const int bit = DexFormBit(species, form, table, 4); flags[DexZukanShown[region] + (bit >> 3)] |= (u8)(1 << (bit & 7)); };
    show(19, 0, 0); show(6, 2, 3); show(26, 1, 1);
    CHECK(DexFormOf(flags.data(), 19, table, 4) == 0);   // both seen, the usual one chosen
    CHECK(DexFormOf(flags.data(), 6, table, 4) == 2 && DexFormOf(flags.data(), 26, table, 4) == 1);

    // What a state shows, and what it keeps to itself.
    const auto has = [](const std::vector<Op> &ops, const std::string &text) { for (const Op &o : ops) if (o.kind == Op::Text && o.s == text) return true; return false; };
    const auto slices = [](const std::vector<Op> &ops, const std::string &name) { int n = 0; for (const Op &o : ops) n += o.kind == Op::Slice && (o.s == name || o.s == "hc_" + name); return n; };
    for (PartyLook look : Looks)
    {
        std::map<std::string, std::vector<Op>> at;
        for (const Scene &s : Scenes(Langs[0])) at[s.name] = Draw(As(s, look));
        CHECK(has(at["top"], "161") && has(at["top"], "of 403 caught") && has(at["top"], "111") && slices(at["top"], "d_dex_grey") == 2 && slices(at["top"], "d_eval") == 1);
        CHECK(has(at["top-island"], "107") && has(at["top-eval"], "161") && slices(at["top-start"], "d_eval") == 0 && slices(at["top-start"], "d_dex_grey") == 4);
        CHECK(slices(at["list"], "button_A_32") == 1 && slices(at["list-unseen"], "button_A_32") == 0);        // nothing to open
        CHECK(has(at["list"], "National 723") && !has(at["list-unseen"], "National 724") && has(at["list-unseen"], "No. 003"));
        CHECK(slices(at["list-results"], "f_spray") == 1 && slices(at["list"], "f_spray") == 0);
        CHECK(slices(at["list-seen"], "d_card_name_low") == 1 && has(at["list-seen"], "Seen"));
        CHECK(has(at["entry-seen"], "Not caught yet.") && !has(at["entry"], "Not caught yet.") && slices(at["entry-none"], "d_card_text") + slices(at["entry-none"], "d_card_text_4") == 0);
        CHECK(slices(at["entry-hidden"], "chip_46") == 3 && has(at["entry-hidden"], "Show info") && !has(at["entry-hidden"], "2′04″"));
    }
}

// Every place answers where it is drawn, and nothing else does.
static void Taps(void)
{
    for (PartyLook look : Looks)
        for (const Scene &scene : Scenes(Langs[1]))
        {
            const Scene s = As(scene, look);
            const bool form = !s.form.rows.empty();
            const auto hit = [&](int x, int y) { return form ? DexFormHitTest(s.form, x, y) : DexStyledHitTest(s.view, x, y); };
            const std::vector<Op> ops = form ? Draw(s.form) : Draw(s.view);
            std::set<int> rows;
            u32 keys = 0;
            const int from = (int)UI::Design::SpotRect(960.f - 540.f * 21.f / 9.f, 0.f, 9.f, 9.f).x;
            for (int y = 0; y < 240; y += 2)
                for (int x = std::min(0, from); x < 500; x += 2)
                {
                    const DexTap t = hit(x, y);
                    if (t.kind == DexTap::Row) rows.insert(t.index);
                    else if (t.kind == DexTap::Key) keys |= (u32)t.index;
                }
            size_t want = 0;
            if (form) want = s.form.rows.size();
            else if (s.view.screen == DexScreen::Top) { for (bool o : s.view.open) want += o; want += s.view.evaluation; }
            else if (s.view.screen != DexScreen::Entry) want = s.view.window.rows.size();
            CHECK(rows.size() == want);
            const DexRow *row = s.view.window.rows.empty() ? nullptr : &s.view.window.rows[s.view.window.cursor - s.view.window.first];
            const u32 open = row != nullptr && row->state != DexState::Unseen ? DexKeyA : 0;
            const u32 expect = form ? (s.form.mode == DexForm::Form ? DexKeyA | DexKeyX | DexKeyY | DexKeyB : s.form.mode == DexForm::Choice ? DexKeyA | DexKeyB : DexKeyA)
                             : s.view.screen == DexScreen::Top ? DexKeyA | DexKeyB
                             : s.view.screen == DexScreen::List ? open | DexKeyB | DexKeyY
                             : s.view.screen == DexScreen::Grid ? open | DexKeyB
                             : s.view.infoHidden ? DexKeyR : DexKeyA | DexKeyY | DexKeyR | DexKeyUp | DexKeyDown | DexKeyB;
            CHECK(keys == expect);
            // Every row answers in the middle of its own shape, every chip on its button.
            std::set<int> drawn;
            for (const Op &o : ops)
            {
                if (o.kind != Op::Slice) continue;
                const std::string n = Starts(o.s, "hc_") ? o.s.substr(3) : o.s;
                const bool line = n == "d_dex" || n == "d_eval" || n == "d_field" || n == "d_row" || n == "d_row_unseen" || n == "d_grow" || n == "d_grow_unseen";
                if (!line && !Starts(n, "button_")) continue;
                const UI::Rect r = UI::Design::SpotRect(o.b.x0, o.b.y0, o.b.x1 - o.b.x0, o.b.y1 - o.b.y0);
                const DexTap t = hit(r.x + r.w / 2, r.y + r.h / 2);
                CHECK(t.kind == (line ? DexTap::Row : DexTap::Key));
                if (line) drawn.insert(t.index);
            }
            CHECK(drawn == rows);
        }
}

static void Motion(void)
{
    u32 most = 0;
    std::string where;
    for (PartyLook look : Looks)
    {
        const auto sweep = [&](const char *what, const std::function<bool(const DexClock &)> &moving, const std::function<void(const DexClock &)> &draw,
                               const std::function<void(DexClock &, float)> &set, float until, bool gone = false) {
            const auto raw = [&](const DexClock &c) {
                draw(c);
                if (s_lastUsed > most) { most = s_lastUsed; where = std::string(look == PartyLook::Edge ? "edge, " : "honeycomb, ") + what; }
                return s_raw;
            };
            const std::vector<u8> rest = raw(DexClock());
            bool moved = false;
            for (float t = 0.f; t < until; t += 1.f / 30.f)
            {
                DexClock c;
                set(c, t);
                const bool now = moving(c);
                const std::vector<u8> bytes = raw(c);
                moved = moved || bytes != rest;
                if (!now) CHECK(bytes == rest);             // "done" means nothing left to draw
                c.still = true;
                CHECK(!moving(c) && raw(c) == rest);        // Reduced / Off: at rest from the start
            }
            CHECK(moved);
            (void)gone;
        };
        for (const Scene &scene : Scenes(Langs[1]))
        {
            const Scene s = As(scene, look);
            const char *name = s.name.c_str();
            const auto shown = [](DexClock &c, float t) { c.shown = t; };
            if (!s.form.rows.empty())
            {
                const auto m = [&](const DexClock &c) { return DexFormMoving(s.form, c); };
                const auto d = [&](const DexClock &c) { Draw(s.form, c); };
                sweep(name, m, d, shown, 0.9f);
                if (s.form.cursor > 0) sweep(name, m, d, [](DexClock &c, float t) { c.cursor = t; c.from = 0; }, 0.4f);
                continue;
            }
            const auto m = [&](const DexClock &c) { return DexStyledMoving(s.view, c); };
            const auto d = [&](const DexClock &c) { Draw(s.view, c); };
            const auto info = [](DexClock &c, float t) { c.info = t; };
            sweep(name, m, d, shown, 1.3f);
            if (s.view.screen == DexScreen::Entry) sweep(name, m, d, info, 0.4f);
            else
            {
                const int cur = s.view.screen == DexScreen::Top ? s.view.topCursor : s.view.window.cursor, first = s.view.screen == DexScreen::Top ? 0 : s.view.window.first;
                if (cur > first) sweep(name, m, d, [cur](DexClock &c, float t) { c.cursor = t; c.from = cur - 1; }, 0.4f);
            }
            if (!HasCards(s)) continue;
            const auto cm = [&](const DexClock &c) { return DexCardsMoving(s.cards, c); };
            const auto cd = [&](const DexClock &c) { Draw(s.cards, c); };
            if (!s.cards.hidden) sweep(name, cm, cd, shown, 0.8f);
            sweep(name, cm, cd, info, 0.4f);
        }
        CHECK(!DexStyledMoving(DexView(), DexClock()) && !DexCardsMoving(DexCards(), DexClock()) && !DexFormMoving(DexForm(), DexClock()));

        // The number and the ring run up once; a moved cursor shows the new value at once.
        const auto number = [&](const DexClock &c) {
            DexView v = TopView(0);
            v.look = look;
            for (const Op &o : Draw(v, c)) if (o.kind == Op::Text && o.size > 80.f) return std::atoi(o.s.c_str());
            return -1;
        };
        DexClock c;
        c.shown = 0.15f;
        CHECK(number(c) == 0);
        int last = 0;
        for (c.shown = 0.2f; c.shown < 1.2f; c.shown += 0.05f) { const int n = number(c); CHECK(n >= last && n <= 161); last = n; }
        CHECK(last == 161);
        c.shown = 0.3f; c.cursor = 0.f; c.from = 1;
        CHECK(number(c) == 161);
        // The cursor is never on two rows in full, and the text on it is dark from half-way on.
        // R: both sides are gone at the end, and come back.
        Scene e = As(Scene(), look);
        e.view = EntryView(Langs[1], DexKind::Alola, 1, true);
        e.view.look = look;
        e.cards.category = "x"; e.cards.text = "x"; e.cards.hidden = true;
        c = DexClock();
        c.info = 0.05f;
        CHECK(Draw(e.cards, c).size() > 3);
        c.info = 0.25f;
        CHECK(Draw(e.cards, c).empty() && !DexCardsMoving(e.cards, c));
    }
    std::printf("  largest list: %u of %u bytes (%s)\n", (unsigned)most, (unsigned)(UI::Record::SlotBytes - UI::Record::SlotHeader), where.c_str());
    CHECK(most < (UI::Record::SlotBytes - UI::Record::SlotHeader) / 2);
}

using RestClock = DexClock;
#include "rest_check.inc"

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
    CHECK(missing == 0 && s_slicesUsed.size() > 100);
    std::printf("  %d slices drawn, every PNG there\n", (int)s_slicesUsed.size());
}

int main(int argc, char **argv)
{
    const std::string dir = argc > 1 && argv[1][0] != '-' ? argv[1] : "../lang", art = argc > 2 && argv[2][0] != '-' ? argv[2] : "../art/ui";
    FILE *dump = nullptr;
    float aspect = 16.f / 9.f;          // --dump's pictures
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
    UseSet(Langs[0]);
    if (dump)
    {
        UI::Design::SetPictureAspect(aspect);
        std::fprintf(dump, "[");
        for (int font = 0; font < 2; font++)
        {
            UI::Design::SetGameFont(font == 1);
            for (const LangSet &l : Langs)
            {
                UseSet(l);
                for (const Scene &s : Scenes(l))
                    for (PartyLook look : Looks) Dump(dump, std::string(look == PartyLook::Edge ? "edge" : "honeycomb") + "/" + (font ? "game font" : "nunito") + "/" + l.code + "/" + s.name, Draw(As(s, look)));
            }
        }
        std::fprintf(dump, "]\n");
        std::fclose(dump);
        return 0;
    }
    States();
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
                    for (PartyLook look : Looks)
                    {
                        const std::string name = std::string(look == PartyLook::Edge ? "edge" : "honeycomb") + "/" + (font ? "game font" : "nunito") + "/" + l.code + "/" + s.name;
                        const std::vector<Op> ops = Draw(As(s, look));
                        CHECK(!ops.empty());
                        LayoutOf(name, ops);
                        // The game's own model, map and habitat stay uncovered.
                        const DexScreen on = s.view.screen;
                        const Box free = on == DexScreen::List ? Box{ 0.f, 150.f, 936.f, 800.f } : on == DexScreen::Grid ? Box{ 0.f, 0.f, 1120.f, 1080.f }
                                       : on == DexScreen::Entry ? Box{ 660.f, 0.f, 1240.f, 980.f } : on == DexScreen::Top ? Box{} : Box{ 0.f, 0.f, 1000.f, 1080.f };
                        for (const Op &o : ops) CHECK(!Meet(o.kind == Op::Slice ? ShapeOf(o) : o.b, free));
                        screens++;
                    }
            }
        }
        { Settings st = GetSettings(); st.glyphs = GlyphFamily::ThreeDS; SetSettings(st); }
        UseSet(Langs[1]);
        Motion();
        Taps();
    }
    UI::Design::SetGameFont(false);
    for (const LangSet &l : Langs)
    {
        UseSet(l);
        for (const Scene &scene : Scenes(l))
            for (PartyLook look : Looks)
            {
                const Scene s = As(scene, look);
                const std::string name = (look == PartyLook::Edge ? "edge/" : "honeycomb/") + std::string(l.code) + "/" + s.name;
                if (!s.form.rows.empty()) { Widths(name, [&] { Draw(s.form); }); continue; }
                Widths(name, [&] { Draw(s.view); });
                if (HasCards(s) && !s.cards.hidden) Widths(name + ", its cards", [&] { Draw(s.cards); });
            }
    }
    UseSet(Langs[1]);
    for (float shape : PictureShapes) { UI::Design::SetPictureAspect(shape); Taps(); }
    UI::Design::SetPictureAspect(16.f / 9.f);
    UseSet(Langs[1]);
    RestChecks();
    std::printf("  picture widths: %d screens\n", s_widths);
    Files(art);
    std::printf("  layout: %d screens, %d problems; smallest text S %.0f: %s\n", screens, s_problems, s_smallest, s_smallestText.c_str());
    CHECK(s_problems == 0);
    UI::Design::SetGameFontSource(nullptr);
    UI::PublishGameAssets(nullptr);
    std::printf("dex_styled_test: %d checks, %d failed\n", checks, failures);
    return failures ? 1 : 0;
}
