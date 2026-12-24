// The PC boxes in Alola Edge and Hau'oli Honeycomb (Screens/BoxesStyled.cpp), recorded as
// the host gets them. Both looks x both fonts x 6 languages x every state (boxes, carrying, busy, the game's
// menus, questions, messages and Marking, the Box List, the details page):
//   - no text on another text, a badge, a gauge, a flower or a button; every text inside its slot, row, tile
//     and card, and 48 px inside the picture; what is under a card's shade is checked too
//   - every slice it names is in UI/SliceTable.inc and in plugin/art/ui
//   - ui_style current, or a host without slices: DrawBoxes' bytes as without this change
//   - the motion: at rest when it says so, Reduced / Off never move, never two boxes at once
//   - taps: places, name, chips, entries, marks and tiles, where they are drawn; the list under a finger
//   - nothing of ours where the game's 3D model stands on the details page
//   - the recorded size against the 32 KB slot, all through the motion
//
//   boxes_styled_test [lang dir] [art dir] [--dump file]     (--dump: the scenes as JSON, for tools/)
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
#include "Screens/BoxesStyled.hpp"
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
static UI::PokeIconCache s_cache(BoxListIcons);
static void MakeCache(void)
{
    for (int k = 1; k <= 6; k++)
    {
        s_icons[k].index = (u32)k;
        CHECK(s_cache.Store(s_icons[k]));
    }
}
// What the game says and asks, as long as it gets.
struct PcWords { const char *code, *box, *menu, *entries[8], *yes, *no, *ask, *message, *judge[6], *nature; };
static PcWords Words(const std::string &code)
{
    static const PcWords sets[6] = {
        { "en", "Battle Tree Team", "What would you like to do with Crabominable?", { "Move", "Check summary", "Held item", "Marking", "Give an item", "Swap the held items", "Release", "Quit" }, "Yes", "No",
          "Crabominable will be released. Is that really all right with you?", "You need to keep at least one healthy Pok\u00e9mon in your party at all times!", { "Best", "Fantastic", "Very good", "Pretty good", "Decent", "Hyper trained!" }, "Adamant" },
        { "de", "Kampfbaum-Team 1", "Was m\u00f6chtest du mit Kommandutan machen?", { "Verlegen", "Bericht ansehen", "Getragenes Item", "Markierung", "Item geben", "Getragene Items tauschen", "Freilassen", "Zur\u00fcck" }, "Ja", "Nein",
          "Kommandutan wird freigelassen. Bist du damit wirklich einverstanden?", "Mindestens ein kampff\u00e4higes Pok\u00e9mon muss immer in deinem Team bleiben!", { "Sensationell", "Fantastisch", "Sehr gut", "Ganz gut", "In Ordnung", "Spezialtrainiert!" }, "M\u00e4\u00dfig" },
        { "es", "Equipo del \u00c1rbol", "\u00bfQu\u00e9 quieres hacer con Crabominable?", { "Mover", "Ver los datos", "Objeto equipado", "Poner marcas", "Dar un objeto", "Intercambiar los objetos", "Liberar", "Salir" }, "S\u00ed", "No",
          "Vas a liberar a Crabominable. \u00bfSeguro que quieres hacerlo?", "\u00a1Tienes que llevar siempre al menos un Pok\u00e9mon en condiciones de luchar!", { "Inmejorable", "Fant\u00e1stico", "Muy bueno", "Bastante bueno", "No est\u00e1 mal", "\u00a1Superentrenado!" }, "Agitada" },
        { "it", "Squadra Albero", "Che cosa vuoi fare con Crabominable?", { "Sposta", "Vedi le statistiche", "Strumento tenuto", "Contrassegna", "Dai uno strumento", "Scambia gli strumenti", "Libera", "Esci" }, "S\u00ec", "No",
          "Stai per liberare Crabominable. Vuoi farlo davvero?", "Devi sempre avere in squadra almeno un Pok\u00e9mon che possa lottare!", { "Il massimo", "Fantastico", "Molto buono", "Piuttosto buono", "Discreto", "Allenato al massimo!" }, "Scherzosa" },
        { "pt-BR", "Battle Tree Team", "What would you like to do with Crabominable?", { "Move", "Check summary", "Held item", "Marking", "Give an item", "Swap the held items", "Release", "Quit" }, "Yes", "No",
          "Crabominable will be released. Is that really all right with you?", "You need to keep at least one healthy Pok\u00e9mon in your party at all times!", { "Best", "Fantastic", "Very good", "Pretty good", "Decent", "Hyper trained!" }, "Adamant" },
        { "fr", "\u00c9quipe de l'Arbre", "Que voulez-vous faire avec Crabominable ?", { "D\u00e9placer", "Voir le r\u00e9sum\u00e9", "Objet tenu", "Marquage", "Donner un objet", "\u00c9changer les objets tenus", "Rel\u00e2cher", "Quitter" }, "Oui", "Non",
          "Crabominable va \u00eatre rel\u00e2ch\u00e9. Voulez-vous vraiment le faire ?", "Vous devez toujours garder au moins un Pok\u00e9mon en \u00e9tat de se battre !", { "Exceptionnel", "Fantastique", "Tr\u00e8s bon", "Plut\u00f4t bon", "Convenable", "Entra\u00een\u00e9 \u00e0 fond !" }, "Mal\u00e9fique" },
    };
    for (const PcWords &w : sets) if (code == w.code) return w;
    return sets[0];
}
static UI::Image s_itemIcon;        // a ball, for this test
static void MakeBall(void)
{
    s_itemIcon.w = s_itemIcon.h = 32;
    s_itemIcon.rgba.assign(32 * 32 * 4, 0);
    for (int y = 0; y < 32; y++)
        for (int x = 0; x < 32; x++)
        {
            const float dx = x - 15.5f, dy = y - 15.5f, r = dx * dx + dy * dy;
            if (r > 121.f) continue;
            u8 *p = &s_itemIcon.rgba[(y * 32 + x) * 4];
            const bool edge = r > 90.f || std::fabs(dy) < 1.f;
            p[0] = edge ? 30 : dy < 0 ? 240 : 250; p[1] = edge ? 34 : dy < 0 ? 170 : 250; p[2] = edge ? 60 : dy < 0 ? 50 : 250; p[3] = 255;
        }
}

static BoxMon Mon(const LangSet &l, int i)
{
    BoxMon m;
    m.known = true;
    m.name = l.name[i % 6];
    m.level = i == 0 ? 100 : 47 - i;
    m.gender = (u8)(i % 3);
    m.shiny = i % 2 == 0;
    m.types[0] = (u8)((i * 4 + 6) % 18); m.types[1] = i % 3 == 2 ? m.types[0] : (u8)((i * 7 + 12) % 18);
    m.ball = 4;
    m.icon = (u16)(i % 6 + 1);
    m.nature = Words(l.code).nature; m.ability = l.ability[i % 3]; m.item = i % 2 ? "" : l.item[i % 3]; m.trainer = i % 2 ? "Selene" : "WWWWWWWWWWWW";
    m.natureUp = 3; m.natureDown = 4; m.best = 0x15;
    return m;
}
static BoxesView Pc(const LangSet &l, u32 cursor)
{
    BoxesView v;
    v.mode = BoxMode::Idle;
    v.cursor = cursor;
    v.tray = 11; v.unlocked = 32; v.wall = 11;
    v.boxName = Words(l.code).box;
    for (u32 i = 0; i < BoxSlots; i++)
    {
        v.slotTypes[i] = BoxTypeNone;
        if (i % 7 == 5 || i == 28) continue;
        v.slots[i] = l.name[i % 6]; v.slotIcons[i] = (u16)(i % 6 + 1); v.slotTypes[i] = (u8)(i % 18); v.slotItem[i] = i % 4 == 1; v.slotShiny[i] = i % 5 == 0; v.slotBalls[i] = 4;
        if (i == 13) { v.slots[i] = "Egg"; v.slotTypes[i] = BoxTypeEgg; v.slotItem[i] = v.slotShiny[i] = false; }
    }
    for (u32 i = 0; i < BoxPartySlots; i++)
    {
        v.partyTypes[i] = i < 5 ? (u8)(17 - i) : BoxTypeNone;
        if (i < 5) { v.party[i] = l.name[i]; v.partyIcons[i] = (u16)(i + 1); v.partyShiny[i] = i == 2; v.partyBalls[i] = 4; }
    }
    if (cursor < BoxSlots ? !v.slots[cursor].empty() : cursor < BoxSlots + BoxPartySlots && !v.party[cursor - BoxSlots].empty()) v.at = Mon(l, (int)cursor);
    return v;
}
static void Hold(BoxesView &v, const LangSet &l, int from, int tray)
{
    v.mode = BoxMode::Carrying;
    v.heldIndex = from; v.heldTray = tray; v.held = l.name[from % 6]; v.heldIcon = (u16)(from % 6 + 1);
    v.moving = Mon(l, from);
}
static void Card(BoxesView &v, const LangSet &l, BoxCard::Kind kind, int n, int cursor, const char *text)
{
    const PcWords w = Words(l.code);
    v.mode = BoxMode::Modal;
    v.card.kind = kind;
    v.card.text = text;
    v.card.cursor = cursor;
    for (int i = 0; i < n; i++) v.card.entries.push_back(n == 2 ? (i ? w.no : w.yes) : w.entries[i % 8]);
}
static void List(BoxesView &v, const LangSet &l, int n, int cursor, bool counted = true)
{
    v.picker = true;
    v.unlocked = (u32)n;
    v.tray = (u32)std::min(11, n - 1);
    v.pickCursor = cursor;
    v.pickTop = BoxListTop(0, cursor, n);
    for (int i = 0; i < n; i++) v.walls[i] = (u8)(i % BoxWallpapers);
    for (int i = 0; i < n; i++)
    {
        v.boxNames[i] = i == 11 ? Words(l.code).box : i == 3 ? "WWWWWWWWWWWWWWWW" : "Box " + std::to_string(i + 1);
        v.counts[i] = !counted && i > 5 ? -1 : i % 4 == 0 ? 30 : (i * 7) % 30;
    }
    for (u32 i = 0; i < BoxSlots; i++) v.pickIcons[i] = i % 5 == 3 ? (u16)0 : (u16)(i % 6 + 1);
}

struct Scene { std::string name; BoxesView view; };
static std::vector<Scene> Scenes(const LangSet &l)
{
    const PcWords w = Words(l.code);
    std::vector<Scene> out;
    const auto add = [&](const std::string &name, BoxesView v, const std::function<void(BoxesView &)> &set = [](BoxesView &) {}) { set(v); out.push_back({ name, v }); };
    for (u32 c : { 0u, 1u, 2u, 8u, 5u, 24u, 29u }) add("slot " + std::to_string(c), Pc(l, c));
    for (u32 c = 30; c < 36; c++) add("party " + std::to_string(c - 29), Pc(l, c));
    add("the box's name", Pc(l, BoxCursorName));
    add("Box List button", Pc(l, BoxCursorBoxList));
    for (u32 n = 0; n < BoxWallpapers; n++) add("wallpaper " + std::to_string(n), Pc(l, 7), [n](BoxesView &v) { v.wall = (u8)n; });
    add("the extra wallpaper", Pc(l, 7), [](BoxesView &v) { v.boxName = "\x4d\x65\x6f\x77"; v.wall = BoxExtraWall; });
    add("a wallpaper it doesn't know", Pc(l, 7), [](BoxesView &v) { v.wall = BoxNoWallpaper; });
    add("an Egg", Pc(l, 13), [](BoxesView &v) { v.at = BoxMon(); v.at.known = v.at.egg = true; v.at.icon = 3; v.at.name = "Egg"; });
    add("an empty box", Pc(l, 0), [](BoxesView &v) { v.at = BoxMon(); for (u32 i = 0; i < BoxSlots; i++) { v.slots[i].clear(); v.slotTypes[i] = BoxTypeNone; v.slotIcons[i] = 0; v.slotItem[i] = v.slotShiny[i] = false; } });
    add("a full box", Pc(l, 3), [&l](BoxesView &v) { for (u32 i = 0; i < BoxSlots; i++) { v.slots[i] = l.name[i % 6]; v.slotIcons[i] = 1; v.slotTypes[i] = (u8)(i % 18); v.slotItem[i] = v.slotShiny[i] = true; } });
    add("one box, one Pokemon with you", Pc(l, 30), [](BoxesView &v) { v.unlocked = 1; v.tray = 0; v.boxName = "Box 1"; for (int i = 1; i < 6; i++) { v.party[i].clear(); v.partyIcons[i] = 0; v.partyShiny[i] = false; } });
    add("no icons", Pc(l, 7), [](BoxesView &v) { for (u16 &i : v.slotIcons) i = 0; for (u16 &i : v.partyIcons) i = 0; v.at.icon = 0; });
    add("no icons, wide names", Pc(l, 7), [](BoxesView &v) {
        v.boxName = "WWWWWWWWWWWWWWWW"; v.at.name = v.at.trainer = "WWWWWWWWWWWW"; v.at.item = "WWWWWWWWWWWWWWWWWWWW"; v.at.ability = "WWWWWWWWWWWWWWWW"; v.at.nature = "WWWWWWWWWWWW"; v.at.level = 100;
        for (u32 i = 0; i < BoxSlots; i++) { if (v.slotIcons[i]) v.slots[i] = "WWWWWWWWWWWW"; v.slotIcons[i] = 0; }
        for (u32 i = 0; i < BoxPartySlots; i++) { if (v.partyIcons[i]) v.party[i] = "WWWWWWWWWWWW"; v.partyIcons[i] = 0; } });
    add("a nature that changes nothing", Pc(l, 8), [](BoxesView &v) { v.at.natureUp = v.at.natureDown = -1; v.at.level = 0; v.at.types[0] = v.at.types[1] = 0xFF; v.at.ball = 0; });
    for (int up = 1; up < 6; up++) add("nature " + std::to_string(up), Pc(l, 8), [up](BoxesView &v) { v.at.natureUp = up; v.at.natureDown = up % 5 + 1; });

    for (u32 c : { 0u, 4u, 5u, 29u, 30u, 35u, (unsigned)BoxCursorName, (unsigned)BoxCursorBoxList }) add("carrying over " + std::to_string(c), Pc(l, c), [&](BoxesView &v) { Hold(v, l, 4, 11); });
    add("carrying in another box", Pc(l, 11), [&](BoxesView &v) { Hold(v, l, 4, 3); });
    add("carrying one from the party", Pc(l, 11), [&](BoxesView &v) { Hold(v, l, 31, 11); });
    add("carrying, no icon", Pc(l, 11), [&](BoxesView &v) { Hold(v, l, 0, 11); v.moving.icon = v.heldIcon = 0; v.moving.name = "WWWWWWWWWWWW"; });
    add("carrying an Egg", Pc(l, 11), [&](BoxesView &v) { Hold(v, l, 0, 11); v.moving = BoxMon(); v.moving.known = v.moving.egg = true; v.moving.icon = 2; });
    add("carrying, not known what", Pc(l, 11), [](BoxesView &v) { v.mode = BoxMode::Carrying; });

    for (BoxBusy b : { BoxBusy::Pick, BoxBusy::Drop, BoxBusy::Menu }) add("busy " + std::to_string((int)b), Pc(l, 4), [&](BoxesView &v) { v.busy = "x"; v.say = BoxBusySay(b, "WWWWWWWWWWWW"); if (b != BoxBusy::Menu) Hold(v, l, 4, 11); });
    add("turning", Pc(l, 4), [](BoxesView &v) { v.busy = "Turning the box..."; v.turning = 1; });
    add("on the way to a box", Pc(l, 4), [](BoxesView &v) { v.jumpTo = 30; });
    add("the game's screen is busy", Pc(l, 4), [](BoxesView &v) { v.mode = BoxMode::Unknown; v.waiting = true; });
    add("a menu is on its way", Pc(l, 4), [](BoxesView &v) { v.mode = BoxMode::Modal; });

    for (int c : { 0, 3, 5 }) add("menu, entry " + std::to_string(c + 1), Pc(l, 0), [&](BoxesView &v) { Card(v, l, BoxCard::Menu, 6, c, w.menu); });
    for (int n : { 1, 3, 4, 5 }) add("menu of " + std::to_string(n), Pc(l, 32), [&](BoxesView &v) { Card(v, l, BoxCard::Menu, n, 0, w.menu); });
    for (int c : { 0, 6, 7 }) add("menu of 8, entry " + std::to_string(c + 1), Pc(l, 4), [&](BoxesView &v) { Card(v, l, BoxCard::Menu, 8, c, w.menu); });
    add("the box's menu", Pc(l, BoxCursorName), [&](BoxesView &v) { Card(v, l, BoxCard::Menu, 4, 1, ""); });
    add("wallpapers", Pc(l, BoxCursorName), [&](BoxesView &v) { Card(v, l, BoxCard::Menu, 6, 5, w.message); v.card.above = v.card.below = true; });
    add("menu, not read where", Pc(l, 4), [&](BoxesView &v) { Card(v, l, BoxCard::Menu, 5, -1, w.menu); v.card.entries[0] = "WWWWWWWWWWWWWWWWWWWWWWWW"; });
    for (int c = 0; c < 2; c++) add("question, " + std::string(c ? "no" : "yes"), Pc(l, 0), [&](BoxesView &v) { Card(v, l, BoxCard::Ask, 2, c, w.ask); });
    add("question without its words", Pc(l, 0), [&](BoxesView &v) { Card(v, l, BoxCard::Ask, 2, 0, ""); });
    add("question while carrying", Pc(l, 0), [&](BoxesView &v) { Hold(v, l, 4, 11); Card(v, l, BoxCard::Ask, 2, 0, w.ask); });
    add("message", Pc(l, 30), [&](BoxesView &v) { Card(v, l, BoxCard::Message, 0, -1, w.message); });
    add("message, short", Pc(l, 13), [&](BoxesView &v) { v.at = BoxMon(); v.at.known = v.at.egg = true; Card(v, l, BoxCard::Message, 0, -1, w.yes); });
    add("message, long", Pc(l, 5), [&](BoxesView &v) { Card(v, l, BoxCard::Message, 0, -1, w.message); v.card.text += std::string(" ") + w.ask; });
    for (int c = -1; c < 8; c++) add("marking " + std::to_string(c + 1), Pc(l, 0), [&](BoxesView &v) { Card(v, l, BoxCard::Marking, 0, c, ""); for (int i = 0; i < 6; i++) v.card.marks[i] = (u8)((i + c + 3) % 3); });

    for (int c : { 0, 3, 11, 17, 19, 20, 31 }) add("Box List, 32 boxes, " + std::to_string(c + 1), Pc(l, 0), [&](BoxesView &v) { List(v, l, 32, c); });
    for (int n : { 1, 8, 12, 13, 20, 21 }) add("Box List, " + std::to_string(n) + " boxes", Pc(l, 0), [&](BoxesView &v) { List(v, l, n, n - 1); });
    add("Box List, counting", Pc(l, 0), [&](BoxesView &v) { List(v, l, 32, 9, false); });
    add("Box List, dragged away", Pc(l, 0), [&](BoxesView &v) { List(v, l, 32, 0); v.pickTop = 3; });
    add("Box List while carrying", Pc(l, 0), [&](BoxesView &v) { Hold(v, l, 4, 11); List(v, l, 32, 3); });
    return out;
}

struct PageScene { std::string name; BoxPage page; };
static std::vector<PageScene> Pages(const LangSet &l)
{
    const PcWords w = Words(l.code);
    BoxPage p;
    p.name = l.name[0]; p.level = "Lv. 100"; p.dex = "740"; p.species = l.name[0]; p.ot = "Selene"; p.hp = "255"; p.hpMax = "714"; p.nature = w.nature; p.ability = l.ability[1]; p.item = l.item[1];
    for (int i = 0; i < 5; i++) p.stats[i] = std::to_string(60 + 110 * i);
    for (int i = 0; i < 4; i++) p.moves[i] = l.move[i];
    p.gender = 0; p.natureUp = 3; p.natureDown = 4; p.best = 0x21;
    std::vector<PageScene> out;
    const auto add = [&](const std::string &name, const std::function<void(BoxPage &)> &set) { BoxPage q = p; set(q); out.push_back({ name, q }); };
    add("details", [](BoxPage &) {});
    add("details, the Judge", [&](BoxPage &q) { for (int i = 0; i < 6; i++) q.judge[i] = w.judge[i]; });
    add("details, one move, no item", [](BoxPage &q) { for (int i = 1; i < 4; i++) q.moves[i].clear(); q.item.clear(); q.gender = 2; q.natureUp = q.natureDown = -1; });
    add("details, all of it wide", [](BoxPage &q) {
        q.name = q.species = q.ot = "WWWWWWWWWWWW"; q.nature = "WWWWWWWWWWWW"; q.ability = "WWWWWWWWWWWWWWWW"; q.item = "WWWWWWWWWWWWWWWWWWWW"; q.gender = 1; for (std::string &m : q.moves) m = "WWWWWWWWWWWWWWWW"; });
    add("details, hardly read yet", [](BoxPage &q) { const PartyLook look = q.look; q = BoxPage(); q.look = look; q.species = "?"; });
    add("details, in a trade", [](BoxPage &q) { q.trade = true; });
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

// One layer of the picture: what stands under a shade (the menu's, a card's) is only checked with itself.
#include "picture_widths.hpp"

static void LayoutOf(const std::string &where, const std::vector<Op> &ops, bool honey)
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
            const bool h3 = Starts(n, "typepill_") || n == "chip_46" || n == "x_pill_56" || Starts(n, "c_opt") || Starts(n, "c_pill");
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
            else if (n == "c_slot" || n == "c_pslot") hold(6.f);
            else if (n == "c_name") hold(28.f);
            else if (n == "c_tile" || n == "c_tile_here") hold(16.f);
            else if (n == "c_menu" || n == "c_ask" || n == "c_info") hold(39.f);
            else if (n == "c_side") hold(34.f);
            else if (Starts(n, "f_bloom_")) blooms.push_back(b);
            else if (n == "c_item_16" || n == "c_shiny_26" || Starts(n, "c_mark_") ? n != "c_mark_sel" : n == "c_pc_36" || Starts(n, "gender_") || Starts(n, "button_"))
                solid.push_back({ o.s, b });
        }
        else if (o.kind == Op::Fill)
        {
            const float h = o.b.y1 - o.b.y0, w = o.b.x1 - o.b.x0;
            if (o.colour << 8 == 0x24100C00u) solid.push_back({ "a gauge", o.b });
            else if (w > 400.f && w < 1100.f && h > 40.f && h < 80.f) holders.push_back({ o.b.x0 + 16.f, o.b.y0, o.b.x1 - 16.f, o.b.y1 });    // an info row
            else if ((w > 600.f && w < 620.f && h > 400.f) || (std::fabs(h - 40.f) < 0.6f && w > 60.f)) holders.push_back({ o.b.x0 + 15.f, o.b.y0, o.b.x1 - 15.f, o.b.y1 });    // a backing
            else if (std::fabs(w - 8.f) < 0.6f && h > 40.f) solid.push_back({ "the scroll bar", o.b });
        }
        else if (o.kind == Op::Text)
            texts.push_back(&o);
        else if (o.kind == Op::Path && o.b.x1 - o.b.x0 < 100.f)
            solid.push_back({ "a triangle", o.b });
    }
    const auto same = [](const Box &a, const Box &b) { return std::fabs(a.x0 - b.x0) < 1.f && std::fabs(a.x1 - b.x1) < 1.f && std::fabs(a.y0 - b.y0) < 1.f; };
    for (const Box &p : pills)
    {
        if (!In(p, picture)) bad("a pill off the picture");
        for (const Box &h : holders) if (Meet(p, h) && !In(p, h, 1.f)) bad("a pill over the edge of its row or card at " + std::to_string((int)p.x0) + ", " + std::to_string((int)p.y0));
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
    }
    for (size_t i = 0; i < solid.size(); i++)
        for (size_t j = i + 1; j < solid.size(); j++)
        {
            // An arrow on its own dark rim.
            const bool badge = solid[i].first == "a triangle" && solid[j].first == solid[i].first && In(solid[j].second, solid[i].second), bar = solid[i].first == "the scroll bar" && solid[j].first == solid[i].first;
            if (!badge && !bar && Meet(solid[i].second, solid[j].second)) bad(solid[i].first + " on " + solid[j].first);
        }
    for (size_t i = 0; i < texts.size(); i++)
    {
        const Op &t = *texts[i];
        const std::string at = " at " + std::to_string((int)t.b.x0) + ".." + std::to_string((int)t.b.x1) + ", " + std::to_string((int)t.b.y0);
        if (t.size < s_smallest) { s_smallest = t.size; s_smallestText = t.s + " (" + where + ")"; }
        // The text's own line, 48 px inside the picture.
        if (!In(t.b, Box{ 48.f, 48.f, 1872.f, 1032.f })) bad("\"" + t.s + "\" outside the margins" + at);
        for (const Box &p : pills)
        {
            if (!Meet(t.b, p)) continue;
            const float in = p.x1 - p.x0 < 50.f ? 3.f : p.y1 - p.y0 > 60.f ? 24.f : 6.f;
            if (!In(t.b, Box{ p.x0 + in, p.y0, p.x1 - in, p.y1 })) bad("\"" + t.s + "\" spills over a pill" + at);
        }
        for (const Box &h : holders)
            if (Meet(t.b, h) && !In(t.b, h)) bad("\"" + t.s + "\" spills over its row or card" + at);
        for (const Box &b : blooms)
            if (Meet(t.b, b)) bad("\"" + t.s + "\" under a flower" + at);
        for (const auto &s : solid)
            if (Meet(t.b, s.second) && !(Starts(s.first, "button_") && In(t.b, s.second, 1.5f)) && t.s != "L" && t.s != "R")
                bad("\"" + t.s + "\" on " + s.first + at);
        for (size_t j = i + 1; j < texts.size(); j++)
            if (Meet(t.b, texts[j]->b, 1.f)) bad("\"" + t.s + "\" on \"" + texts[j]->s + "\"" + at);     // the sizes and places are eighths of a layer pixel
    }
    (void)honey;
}
static bool IsShade(const Op &o) { return o.kind == Op::Fill && o.b.x1 - o.b.x0 > 1900.f; }
static void Layout(const std::string &where, const std::vector<Op> &ops, PartyLook look)
{
    std::vector<Op> layer;
    for (const Op &o : ops)
    {
        if (!IsShade(o)) { layer.push_back(o); continue; }
        LayoutOf(where + " (under the shade)", layer, look == PartyLook::Honeycomb);
        layer.clear();
    }
    LayoutOf(where, layer, look == PartyLook::Honeycomb);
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
            for (u16 k = 1; k <= 6; k++) if (const UI::PokeIcon *icon = s_cache.Find(k)) if ((u32)(uintptr_t)icon->px == o.address) px = icon->px;
            if ((u32)(uintptr_t)s_assets.balls[4].rgba.data() == o.address)
            {
                // Its middle 24 x 24, on this tool's 40 x 30.
                for (int k = 0; k < 1200; k++)
                {
                    const u8 *p = &s_itemIcon.rgba[((k / 40 * 24 / 30 + 4) * 32 + k % 40 * 24 / 40 + 4) * 4];
                    grey[k] = (u16)(p[0] >> 3 << 11 | p[1] >> 3 << 6 | p[2] >> 3 << 1 | (p[3] ? 1 : 0));
                }
                px = grey.data();
            }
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

static std::vector<Op> Draw(const BoxesView &v, const BoxesClock &c = BoxesClock()) { return Ops([&](UI::Canvas &cv) { DrawBoxesStyled(cv, v, c, &s_cache); }); }
static std::vector<Op> Draw(const BoxPage &p, float shown = 100.f, bool still = false) { return Ops([&](UI::Canvas &cv) { DrawBoxPage(cv, p, shown, still); }); }

static const PartyLook Looks[2] = { PartyLook::Edge, PartyLook::Honeycomb };

// An Egg in the PC is called what the player's language calls it (BoxMonLabel, which fills the slots, the party, the
// held one and the busy line), never "Egg" for all: an egg's core as the game stores it, decoded the plugin's way.
static void EggLabel(void)
{
    u8 core[Pk7CoreSize] = {};
    for (u32 i = 0x08; i < Pk7CoreSize; i++) core[i] = (u8)(i * 5);
    const auto put = [&](u32 at, u32 v, int n) { for (int k = 0; k < n; k++) core[at + k] = (u8)(v >> (8 * k)); };
    put(0x00, 0x0BADF00D, 4);                   // encryption constant
    put(0x08, 25, 2);                           // species
    for (u32 i = 0; i < 13; i++) put(0x40 + i * 2, i < 4 ? (u32)(u8)"Eggy"[i] : 0, 2);
    put(0x74, 0x40000000, 4);                   // IVs word: the egg flag
    EncodePk7(core, nullptr);
    const Pk7 egg = DecodePk7(core, nullptr);
    CHECK(egg.isEgg && egg.species == 25);
    const struct { const char *code, *word; } words[] = { { "en", "Egg" }, { "de", "Ei" }, { "es", "Huevo" }, { "it", "Uovo" }, { "pt-BR", "Ovo" } };
    for (const auto &w : words)
    {
        UseLanguage(w.code);
        CHECK(BoxMonLabel(egg) == w.word);
        CHECK(BoxBusySay(BoxBusy::Pick, BoxMonLabel(egg)).find(w.word) != std::string::npos);
    }
    UseLanguage("fr");          // the French that is in
    CHECK(BoxMonLabel(egg) == Lang::Get("mon.egg", "Egg") && BoxMonLabel(egg) != "Egg");
    UseSet(Langs[0]);
}

static void States(void)
{
    CHECK(BoxesLookFor(UiStyle::AlolaEdge, true) == PartyLook::Edge && BoxesLookFor(UiStyle::Honeycomb, true) == PartyLook::Honeycomb);
    CHECK(BoxesLookFor(UiStyle::Current, true) == PartyLook::Current && BoxesLookFor(UiStyle::Honeycomb, false) == PartyLook::Current);
    // The Current boxes are what they were: the new fields don't change their drawing.
    for (const Scene &s : Scenes(Langs[0]))
    {
        BoxesView a = s.view, b = s.view;
        a.at = a.moving = Mon(Langs[1], 3); a.say = "x"; a.waiting = !a.waiting; a.turning = 1; a.details = true; a.pickTop = 2; a.drawn = 5; a.card.kind = BoxCard::Menu; a.card.text = "x";
        for (u8 &t : a.slotTypes) t = 3;
        for (bool &i : a.slotItem) i = !i;
        Ops([&](UI::Canvas &c) { DrawBoxes(c, a, &s_cache); });
        const std::vector<u8> one = s_raw;
        Ops([&](UI::Canvas &c) { DrawBoxes(c, b, &s_cache); });
        CHECK(!one.empty() && one == s_raw);
        // And the styled ones draw nothing in the Current look.
        CHECK(Draw(a).empty() && BoxesStyledHitTest(a, 200, 100).kind == BoxesHit::None);
    }
    CHECK(Draw(BoxPage()).empty());
    // The Box List keeps the cursor in view, and moves no further than it needs.
    CHECK(BoxListTop(0, 19, 32) == 0 && BoxListTop(0, 20, 32) == 1 && BoxListTop(0, 31, 32) == 3 && BoxListTop(3, 12, 32) == 3 && BoxListTop(3, 8, 32) == 2);
    CHECK(BoxListTop(3, 0, 8) == 0 && BoxListTop(0, 0, 1) == 0);
    // The one carried is not in its place any more, and not in the count.
    BoxesView v = Pc(Langs[0], 11);
    v.look = PartyLook::Edge;
    const auto count = [](const std::vector<Op> &ops) { for (const Op &o : ops) if (o.kind == Op::Text && o.align == 'r' && !o.s.empty() && o.s.find_first_not_of("0123456789") == std::string::npos && o.b.y0 < 200.f) return o.s; return std::string(); };
    CHECK(count(Draw(v)) == "25");
    Hold(v, Langs[0], 4, 11);
    CHECK(count(Draw(v)) == "24");
    v.heldTray = 2;
    CHECK(count(Draw(v)) == "25");
}

// Every place answers where it is drawn, and only while it can.
static void Taps(void)
{
    for (PartyLook look : Looks)
        for (const Scene &s : Scenes(Langs[1]))
        {
            BoxesView v = s.view;
            v.look = look;
            const std::vector<Op> ops = Draw(v);
            std::map<int, std::set<int>> seen;
            for (int y = 0; y < 240; y += 2)        // the smallest thing to tap is 10 px
                for (int x = 0; x < 400; x += 2)
                {
                    const BoxesHit h = BoxesStyledHitTest(v, x, y);
                    if (h.kind != BoxesHit::None) seen[(int)h.kind].insert(h.index);
                }
            const auto count = [&](BoxesHit::Kind k) { auto it = seen.find((int)k); return it == seen.end() ? 0 : (int)it->second.size(); };
            const bool card = v.card.kind != BoxCard::None && !v.picker, free = !v.picker && !card && v.busy.empty() && (v.mode == BoxMode::Idle || v.mode == BoxMode::Carrying);
            CHECK(count(BoxesHit::Cell) == (free ? 36 : 0) && count(BoxesHit::Name) == (free ? 1 : 0) && count(BoxesHit::BoxList) == (free ? 1 : 0));
            CHECK(count(BoxesHit::PrevBox) == (free ? 1 : 0) && count(BoxesHit::NextBox) == (free ? 1 : 0));
            const int inView = v.picker ? std::min(BoxListColumns * BoxListRows, (int)v.unlocked - v.pickTop * BoxListColumns) : 0;
            CHECK(count(BoxesHit::PickTile) == inView);
            CHECK(count(BoxesHit::Entry) == (!card ? 0 : v.card.kind == BoxCard::Marking ? 8 : std::min(6, (int)v.card.entries.size())));
            if (card && v.card.cursor >= 0) CHECK(seen[(int)BoxesHit::Entry].count(v.card.cursor) == 1);      // the game's cursor is always in view
            const bool eight = card && v.card.entries.size() > 6;
            CHECK(count(BoxesHit::Less) == (card && (v.card.above || (eight && v.card.cursor > 5)) ? 1 : 0));
            CHECK(count(BoxesHit::More) == (card && (v.card.below || (eight && v.card.cursor < 7)) ? 1 : 0));
            // Every chip answers where it stands, as its own button.
            int chips = 0;
            for (const Op &o : ops)
                if (o.kind == Op::Slice && Starts(o.s, "button_") && o.alpha == 255 && o.b.y0 > 600.f)
                {
                    const UI::Rect r = UI::Design::HitRect(o.b.x0, o.b.y0, o.b.x1 - o.b.x0, o.b.y1 - o.b.y0);
                    const BoxesHit h = BoxesStyledHitTest(v, r.x + r.w / 2, r.y + r.h / 2);
                    CHECK(h.kind == BoxesHit::Key || v.turning != 0);       // nothing to press while the box turns
                    chips++;
                }
            if (!v.picker) CHECK((v.turning != 0 ? 0 : chips) == count(BoxesHit::Key));
            else CHECK(chips == 2 && count(BoxesHit::Key) == 2);
        }
    // The hints name what the buttons do there: an empty place offers no Move, Options or Details.
    const auto keys = [](const BoxesView &view) {
        u32 k = 0;
        for (int y = 200; y < 240; y += 4) for (int x = 130; x < 400; x += 4) { const BoxesHit h = BoxesStyledHitTest(view, x, y); if (h.kind == BoxesHit::Key) k |= (u32)h.index; }
        return k;
    };
    for (PartyLook look : Looks)
    {
        const auto at = [&](u32 c) { BoxesView v = Pc(Langs[2], c); v.look = look; return v; };
        CHECK(keys(at(0)) == (BoxesKeyA | BoxesKeyX | BoxesKeyY | BoxesKeyB) && keys(at(30)) == keys(at(0)));
        CHECK(keys(at(5)) == BoxesKeyB && keys(at(35)) == BoxesKeyB);
        CHECK(keys(at(BoxCursorName)) == (BoxesKeyA | BoxesKeyB) && keys(at(BoxCursorBoxList)) == (BoxesKeyA | BoxesKeyB));
        BoxesView v = at(5);
        Hold(v, Langs[2], 4, 11);
        CHECK(keys(v) == (BoxesKeyA | BoxesKeyB));
        v.cursor = BoxCursorName;
        CHECK(keys(v) == BoxesKeyB);
        // The details page keeps its one chip.
        v = at(0);
        v.details = true;
        const std::vector<Op> page = [&] { BoxPage p = Pages(Langs[2])[0].page; p.look = look; return Draw(p); }();
        int found = 0;
        for (const Op &o : page)
            if (o.kind == Op::Slice && Starts(o.s, "button_"))
            {
                const UI::Rect r = UI::Design::HitRect(o.b.x0, o.b.y0, o.b.x1 - o.b.x0, o.b.y1 - o.b.y0);
                const BoxesHit h = BoxesStyledHitTest(v, r.x + r.w / 2, r.y + r.h / 2);
                found += h.kind == BoxesHit::Key && h.index == (int)BoxesKeyY;
            }
        CHECK(found == 1 && BoxesStyledHitTest(v, 200, 100).kind == BoxesHit::None);
    }
    // The Box List under a finger: rows follow it, a tap is one that stayed.
    BoxListDrag d;
    int rows = -1, top = 0;
    // The finger that opened it does nothing until it is lifted (the list jumped to its top).
    d.wait = true;
    for (int i = 0; i < 5; i++) CHECK(!d.Step(true, 250, 180 - 20 * i, 4, 32, rows) && rows == -1);
    CHECK(!d.Step(false, 0, 0, 4, 32, rows) && rows == -1 && !d.wait);
    CHECK(!d.Step(true, 250, 180, top, 32, rows) && rows == -1);
    for (int y = 180; y > 20; y -= 5) { CHECK(!d.Step(true, 250, y, top, 32, rows)); if (rows >= 0) { CHECK(rows == top + 1); top = rows; } }
    CHECK(top == 3 && !d.Step(false, 0, 0, top, 32, rows));
    CHECK(!d.Step(true, 250, 60, top, 32, rows) && !d.Step(true, 252, 63, top, 32, rows) && rows == -1);
    CHECK(d.Step(false, 0, 0, top, 32, rows) && d.x == 250 && d.y == 60 && !d.Step(false, 0, 0, top, 32, rows));
    CHECK(!d.Step(true, 250, 180, 0, 20, rows) && !d.Step(true, 250, 20, 0, 20, rows) && rows == -1);      // five rows: nothing to scroll
}

static void Motion(void)
{
    u32 most = 0;
    std::string where;
    for (PartyLook look : Looks)
    {
        BoxesView v;
        const auto raw = [&](const BoxesClock &c) {
            Draw(v, c);
            if (s_lastUsed > most) { most = s_lastUsed; where = std::string(look == PartyLook::Edge ? "edge" : "honeycomb") + (v.picker ? ", Box List" : v.card.kind ? ", a card" : ", the boxes"); }
            return s_raw;
        };
        const auto sweep = [&](const BoxesView &view, const std::function<void(BoxesClock &, float)> &set, float until) {
            v = view;
            v.look = look;
            const std::vector<u8> rest = raw(BoxesClock());
            bool moved = false;
            for (float t = 0.f; t < until; t += 1.f / 30.f)
            {
                BoxesClock c;
                set(c, t);
                const bool moving = BoxesStyledMoving(look, c);
                const std::vector<u8> now = raw(c);
                moved = moved || now != rest;
                if (!moving) CHECK(now == rest);                        // "done" means nothing left to draw
                c.still = true;
                CHECK(!BoxesStyledMoving(look, c) && raw(c) == rest);   // Reduced / Off: at rest from the start
            }
            CHECK(moved);
        };
        const LangSet &l = Langs[1];
        BoxesView box = Pc(l, 1), held = Pc(l, 11), menu = Pc(l, 0), mark = Pc(l, 0), list = Pc(l, 0), full = Pc(l, 3);
        Hold(held, l, 4, 11);
        Card(menu, l, BoxCard::Menu, 6, 2, Words(l.code).menu);
        Card(mark, l, BoxCard::Marking, 0, 6, "");
        List(list, l, 32, 9);
        for (u32 i = 0; i < BoxSlots; i++) { full.slots[i] = l.name[i % 6]; full.slotIcons[i] = 1; full.slotTypes[i] = 3; full.slotItem[i] = full.slotShiny[i] = true; }
        Hold(full, l, 31, 11);
        full.party[5] = "x"; full.partyIcons[5] = 1; full.partyTypes[5] = 1;
        for (bool &s : full.partyShiny) s = true;
        for (const BoxesView &b : { box, full, menu }) sweep(b, [](BoxesClock &c, float t) { c.shown = t; }, 1.1f);
        sweep(box, [](BoxesClock &c, float t) { c.cursor = { t, 0 }; }, 0.4f);
        sweep(box, [](BoxesClock &c, float t) { c.cursor = { t, 33 }; }, 0.4f);
        sweep(Pc(l, BoxCursorName), [](BoxesClock &c, float t) { c.cursor = { t, 2 }; }, 0.4f);
        sweep(Pc(l, BoxCursorBoxList), [](BoxesClock &c, float t) { c.cursor = { t, 35 }; }, 0.4f);
        sweep(box, [](BoxesClock &c, float t) { c.wall = { t, 3 }; }, 0.4f);
        sweep(box, [](BoxesClock &c, float t) { c.wall = { t, BoxNoWallpaper }; }, 0.4f);
        for (int dir : { 1, -1 }) sweep(box, [dir](BoxesClock &c, float t) { c.in = t; c.dir = dir; }, 0.4f);
        sweep(held, [](BoxesClock &c, float t) { c.lift = t; }, 0.6f);
        sweep(menu, [](BoxesClock &c, float t) { c.card = t; }, 0.8f);
        sweep(menu, [](BoxesClock &c, float t) { c.entry = { t, 1 }; }, 0.4f);
        sweep(mark, [](BoxesClock &c, float t) { c.entry = { t, 4 }; }, 0.4f);
        sweep(list, [](BoxesClock &c, float t) { c.list = { t, 8 }; }, 0.4f);
        CHECK(!BoxesStyledMoving(PartyLook::Current, BoxesClock()));

        // Another box: the old one is gone at the end of its way out, the party stays; a held key's
        // turn (no slide) keeps it until the next one is there.
        v = box;
        v.look = look; v.busy = "x"; v.turning = 1;
        const auto cells = [&](const BoxesClock &c, const char *name) { int n = 0; for (const Op &o : Draw(v, c)) n += o.kind == Op::Slice && (o.s == name || o.s == std::string("hc_") + name); return n; };
        BoxesClock c;
        c.out = 0.2f;
        CHECK(cells(c, "c_slot") == 0 && cells(c, "c_pslot") == 6);
        c.out = 0.05f;
        CHECK(cells(c, "c_slot") == 30);
        CHECK(cells(BoxesClock(), "c_slot") == 30);
        v.turning = 0; v.busy.clear();
        c = BoxesClock();
        c.in = 0.02f;
        CHECK(cells(c, "c_slot") == 30);

        // The details page: from the left, then still.
        BoxPage p = Pages(l)[1].page;
        p.look = look;
        Draw(p);
        const std::vector<u8> rest = s_raw;
        bool moved = false;
        for (float t = 0.f; t < 0.8f; t += 1.f / 30.f)
        {
            Draw(p, t);
            moved = moved || s_raw != rest;
            if (!BoxPageMoving(look, t, false)) CHECK(s_raw == rest);
            Draw(p, t, true);
            CHECK(s_raw == rest && !BoxPageMoving(look, t, true));
        }
        CHECK(moved);
    }
    std::printf("  largest list: %u of %u bytes (%s)\n", (unsigned)most, (unsigned)(UI::Record::SlotBytes - UI::Record::SlotHeader), where.c_str());
    CHECK(most < (UI::Record::SlotBytes - UI::Record::SlotHeader) / 2);
}

// The wallpaper: the box's own field, once, under every slot; the Box List's tiles in theirs.
static void Walls(void)
{
    for (const char *yes : { "\x4d\x65\x6f\x77", "\x6d\x65\x6f\x77", "\x4d\x45\x4f\x57", "\x6d\x45\x6f\x57", "\x20\x4d\x65\x6f\x77\x20", "\x4d\x69\x61\x75", "\x4d\x49\x41\x4f", "\xe3\x83\x8b\xe3\x83\xa3\xe3\x83\xbc" }) CHECK(BoxNameIsExtra(yes));
    for (const char *no : { "", " ", "Box 1", "\x4d\x65\x6f\x77\x74\x68", "\x4d\x65\x6f", "\x48\x6f\x6d\x65\x6f\x77", "\x4d\x65\x20\x6f\x77", "\x4d\x65\x6f\x77\x20\x32" }) CHECK(!BoxNameIsExtra(no));
    const auto wall = [](const Op &o, const char *part) { return o.kind == Op::Slice && o.s.find(part) != std::string::npos; };
    CHECK(BoxWallpaperOf(0) == 0 && BoxWallpaperOf(15) == 15 && BoxWallpaperOf(16) == BoxNoWallpaper && BoxWallpaperOf(0xFF) == BoxNoWallpaper);
    for (PartyLook look : Looks)
    {
        std::set<std::string> seen;
        for (u32 n = 0; n <= BoxWallpapers + 1u; n++)
        {
            BoxesView v = Pc(Langs[1], 30);       // the cursor with the party: all 30 slots plain
            v.look = look;
            v.wall = n <= BoxExtraWall ? (u8)n : BoxNoWallpaper;
            float rest = 0.f;
            for (float in : { 100.f, 0.05f })
            {
                BoxesClock c;
                c.in = in;
                const std::vector<Op> ops = Draw(v, c);
                int fields = 0, slots = 0;
                Box field = {}, first = {}, last = {};
                for (const Op &o : ops)
                {
                    if (wall(o, "c_wall_")) { fields++; field = ShapeOf(o); seen.insert(o.s); CHECK(slots == 0); }
                    else if (o.kind == Op::Slice && (o.s == "c_slot" || o.s == "hc_c_slot")) { if (slots++ == 0) first = ShapeOf(o); last = ShapeOf(o); }
                }
                CHECK(slots == 30 && fields == (n <= BoxExtraWall ? 1 : 0));
                if (fields == 0) continue;
                CHECK(field.x1 < 1660.f);               // clear of the party
                if (in > 1.f) CHECK(std::fabs(first.x0 - field.x0 - 12.f) < 1.f && std::fabs(first.y0 - field.y0 - 6.f) < 1.f && In(last, field));
                else CHECK(first.x0 > field.x0 + 13.f && field.x0 == rest);        // the slots slide, the field stays
                rest = field.x0;
            }
        }
        CHECK(seen.size() == BoxWallpapers + 1u);
        BoxesView v = Pc(Langs[1], 0);
        List(v, Langs[1], 32, 9);
        v.look = look;
        v.walls[4] = BoxNoWallpaper;
        int tiles = 0, tints = 0;
        for (const Op &o : Draw(v)) { tiles += wall(o, "c_tile"); tints += wall(o, "c_wtile_"); }
        CHECK(tiles >= 20 && tints >= tiles - 3 && tints <= tiles - 1);     // not the cursor's gold one, not the one without a number
    }
}

using RestClock = BoxesClock;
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
    CHECK(missing == 0 && s_slicesUsed.size() > 120);
    std::printf("  %d slices drawn, every PNG there\n", (int)s_slicesUsed.size());
}

int main(int argc, char **argv)
{
    const std::string dir = argc > 1 && argv[1][0] != '-' ? argv[1] : "../lang", art = argc > 2 && argv[2][0] != '-' ? argv[2] : "../art/ui";
    FILE *dump = nullptr;
    for (int i = 1; i + 1 < argc; i++) if (std::string(argv[i]) == "--dump") dump = std::fopen(argv[i + 1], "wb");
    for (const LangSet &l : Langs) CHECK(LoadTable(dir, l.code));
    MakeIcons();
    MakeCache();
    MakeBall();
    s_assets.balls.assign(17, UI::Image());
    s_assets.balls[4] = s_itemIcon;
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
    EggLabel();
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
                const std::vector<Scene> scenes = Scenes(l);
                const std::vector<PageScene> pages = Pages(l);
                for (size_t i = 0; i < scenes.size() + pages.size(); i++)
                    for (PartyLook look : Looks)
                    {
                        const bool page = i >= scenes.size();
                        const std::string name = std::string(look == PartyLook::Edge ? "edge" : "honeycomb") + "/" + (font ? "game font" : "nunito") + "/" + l.code + "/" + (page ? pages[i - scenes.size()].name : scenes[i].name);
                        std::vector<Op> ops;
                        if (page)
                        {
                            BoxPage p = pages[i - scenes.size()].page;
                            p.look = look;
                            ops = Draw(p);
                            // The game's 3D model stands at the top right: nothing of ours there.
                            for (const Op &o : ops) CHECK(!Meet(o.kind == Op::Slice ? ShapeOf(o) : o.b, Box{ 1180.f, 0.f, 1920.f, 538.f }) || Starts(o.s, "f_") || Starts(o.s, "hc_f_"));
                        }
                        else
                        {
                            BoxesView v = scenes[i].view;
                            v.look = look;
                            ops = Draw(v);
                        }
                        CHECK(!ops.empty());
                        Layout(name, ops, look);
                        screens++;
                        if (dump && glyphs == GlyphFamily::ThreeDS && font == 0) Dump(dump, name, ops);
                    }
            }
        }
        { Settings st = GetSettings(); st.glyphs = GlyphFamily::ThreeDS; SetSettings(st); }
        UseSet(Langs[1]);
        Motion();
        Walls();
        Taps();
    }
    if (dump) { std::fprintf(dump, "]\n"); std::fclose(dump); }
    UI::Design::SetGameFont(false);
    for (const LangSet &l : Langs)
    {
        UseSet(l);
        for (const Scene &s : Scenes(l))
            for (PartyLook look : { PartyLook::Edge, PartyLook::Honeycomb })
            {
                BoxesView v = s.view;
                v.look = look;
                Widths((look == PartyLook::Edge ? "edge/" : "honeycomb/") + std::string(l.code) + "/" + s.name, [&] { return Draw(v); });
            }
    }
    for (const PageScene &s : Pages(Langs[1]))
        for (PartyLook look : { PartyLook::Edge, PartyLook::Honeycomb })
        {
            BoxPage p = s.page;
            p.look = look;
            Widths((look == PartyLook::Edge ? "edge/" : "honeycomb/") + s.name, [&] { return Draw(p); });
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
    std::printf("boxes_styled_test: %d checks, %d failed\n", checks, failures);
    return failures ? 1 : 0;
}
