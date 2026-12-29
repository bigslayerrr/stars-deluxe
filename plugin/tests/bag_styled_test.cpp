// The Bag in Alola Edge and Hau'oli Honeycomb (Screens/BagStyled.cpp), recorded as the
// host gets it. Both looks x both fonts x 6 languages x every state:
//   - no text on another text, a badge, a gauge, a flower or a button; every text inside its pill, row and
//     card, and 48 px inside the picture; what is under a menu's shade is checked too
//   - every slice it names is in UI/SliceTable.inc and in plugin/art/ui
//   - ui_style current, or a host without slices: DrawBag's bytes as without this change
//   - the motion: at rest when it says so, Reduced / Off never move, never two pockets at once
//   - taps: pockets, rows, entries, plates, answers and chips, where they are drawn
//   - what a result says, and which game words mean "able"
//   - the recorded size against the 32 KB slot, all through the motion
//
//   bag_styled_test [lang dir] [art dir] [--dump file]     (--dump: the scenes as JSON, for tools/)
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
#include "Screens/BagStyled.hpp"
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
// The longest words we know of in each language; {0}: a normal one.
struct BagWords { const char *code, *item[4], *able, *unable, *learned, *text, *question, *offer1, *offer2, *sold1, *sold2, *grew; };
static BagWords Words(const std::string &code)
{
    static const BagWords sets[6] = {
        { "en", { "Super Potion", "Lunar Wing (spare)", "Weakness Policy", "Prison Bottle, old" }, "Able!", "Unable!", "Learned!",
          "A spray for wounds. It gives a single Pok\u00e9mon back a good part of its HP, on the way or in the middle of a battle, and can be used again and again until the bottle is empty.",
          "How many Super Potions would you like to sell?", "I can pay 9,990,000 for these.", "Would that be all right with you?", "Turned over 999 Super Potions", "and got 9,990,000 in return!", "Crabominable grew to Lv. 100!" },
        { "de", { "Supertrank", "Schuppenschutzschild", "Schw\u00e4chenschutz", "Notfallknopfverl\u00e4ngerung" }, "M\u00f6glich", "Unm\u00f6glich", "Erlernt",
          "Ein Spray f\u00fcr Verletzungen. Es f\u00fcllt einen guten Teil der KP eines Pok\u00e9mon wieder auf, unterwegs oder mitten im Kampf, und reicht so lange, bis die Flasche leer ist.",
          "Wie viele Superschutztr\u00e4nke m\u00f6chtest du verkaufen?", "Daf\u00fcr gebe ich dir 9.990.000.", "Bist du damit einverstanden?", "Du hast 999 Supertr\u00e4nke", "f\u00fcr 9.990.000 verkauft!", "Kommandutan erreicht Level 100!" },
        { "es", { "Superpoci\u00f3n", "Seguro debilidad plus", "Piedra matutina clara", "Prisma azul celeste grande" }, "\u00a1Puede!", "\u00a1No puede!", "Ya lo sabe",
          "Un espray para las heridas. Devuelve a un Pok\u00e9mon buena parte de sus PS, de camino o en medio de un combate, y se puede usar una y otra vez hasta que se vac\u00ede el frasco.",
          "\u00bfCu\u00e1ntas Superpociones quieres vender?", "Puedo pagarte 9.990.000 por ellos.", "\u00bfTe parece bien este precio?", "\u00a1Has vendido 999 Superpociones", "por 9.990.000!", "\u00a1Crabominable subi\u00f3 al Nv. 100!" },
        { "it", { "Superpozione", "Corpetto d'assalto blu", "Polizza debolezza", "Occhialispessi rinforzati" }, "Compatibile", "Incompatibile", "La conosce",
          "Uno spray per le ferite. Restituisce a un Pok\u00e9mon buona parte dei suoi PS, in viaggio o nel mezzo di una lotta, e si pu\u00f2 usare di nuovo finch\u00e9 il flacone non \u00e8 vuoto.",
          "Quante Superpozioni vuoi vendere?", "Posso darti 9.990.000 per questi.", "Ti va bene questo prezzo?", "Hai venduto 999 Superpozioni", "per un totale di 9.990.000!", "Crabominable sale al Lv. 100!" },
        { "pt-BR", { "Super Potion", "Lunar Wing (spare)", "Weakness Policy", "Prison Bottle, old" }, "Able!", "Unable!", "Learned!",
          "A spray for wounds. It gives a single Pok\u00e9mon back a good part of its HP, on the way or in the middle of a battle, and can be used again and again until the bottle is empty.",
          "How many Super Potions would you like to sell?", "I can pay 9,990,000 for these.", "Would that be all right with you?", "Turned over 999 Super Potions", "and got 9,990,000 in return!", "Crabominable grew to Lv. 100!" },
        { "fr", { "Super Potion", "Vulne-Assurance neuve", "Veste de Combat bleue", "Lunettes Filtre renforc\u00e9es" }, "Possible", "Impossible", "Connue",
          "Un spray pour les blessures. Il rend \u00e0 un Pok\u00e9mon une bonne partie de ses PV, en route ou en plein combat, et peut servir encore et encore jusqu'\u00e0 ce que le flacon soit vide.",
          "Combien de Super Potions veux-tu vendre ?", "Je peux t'en donner 9 990 000.", "Est-ce que ce prix te convient ?", "Tu as vendu 999 Super Potions", "pour 9 990 000 en tout !", "Crabominable monte au N. 100 !" },
    };
    for (const BagWords &w : sets) if (code == w.code) return w;
    return sets[0];
}
static UI::Image s_itemIcon;
static void MakeItemIcon(void)
{
    s_itemIcon.w = s_itemIcon.h = 32;
    s_itemIcon.rgba.assign(32 * 32 * 4, 0);
    for (int y = 0; y < 32; y++)
        for (int x = 0; x < 32; x++)
        {
            const float dx = (x - 15.5f) / 8.f, dy = (y - 17.f) / 10.f, r = dx * dx + dy * dy;
            const bool cap = x >= 12 && x < 20 && y >= 5 && y < 9;
            if (r > 1.f && !cap) continue;
            u8 *p = &s_itemIcon.rgba[(y * 32 + x) * 4];
            const bool edge = r > .75f && !cap;
            p[0] = edge ? 40 : cap ? 230 : 250; p[1] = edge ? 50 : cap ? 230 : (u8)(150 + 4 * (y % 8)); p[2] = edge ? 90 : cap ? 240 : 60; p[3] = 255;
        }
}

static BagMon Mon(const LangSet &l, int i)
{
    BagMon m;
    m.name = l.name[i % 6];
    m.level = i == 0 ? 100 : 47 - i;
    m.maxHp = i == 0 ? 714 : 80 + 17 * i;
    m.hp = i == 5 ? 0 : i == 3 ? m.maxHp : std::max(1, m.maxHp * (5 - i) / 6);
    m.status = i == 1 ? 5 : i == 2 ? 1 : 0;
    m.held = i % 2 ? "" : l.item[i % 3];
    m.icon = (u16)(i % 6 + 1); m.iconReady = true;
    m.types[0] = (u8)((i * 4 + 11) % 18);
    m.gender = (u8)(i % 3);
    return m;
}
enum { TabMed = 1, TabItems = 2, TabTms = 3, TabBerries = 4, TabKey = 5, TabFree = 6, TabZ = 7 };
static BagView Bag(const LangSet &l, int tab, int n, int cursor = 0, int top = 0)
{
    const BagWords w = Words(l.code);
    BagView v;
    v.mode = BagMode::List;
    v.tab = tab; v.tabs = tab == TabZ ? 8 : 7;
    for (int i = 0; i < n; i++)
    {
        BagItem it;
        // 700: none of the items with something of their own on the card.
        it.id = tab == TabTms ? (u16)(328 + i % 8) : (u16)(700 + i); it.count = (u16)(i == 0 ? 999 : 12 + i); it.isNew = i % 3 == 1; it.icon = &s_itemIcon;
        v.items.push_back(it);
        v.names.push_back(tab == TabTms ? (i % 5 == 4 ? "TM100" : l.code == std::string("es") || l.code == std::string("it") ? "MT43" : "TM43") : w.item[i % 4]);
    }
    v.cursor = cursor; v.top = top;
    v.description = w.text;
    for (int i = 0; i < 6; i++) v.party.push_back(Mon(l, i));
    v.partyCursor = 0;
    return v;
}
static void Menu(BagView &v, BagAsk ask, const std::vector<u8> &commands, int at = 0)
{
    v.mode = BagMode::Menu; v.ask = ask; v.commands = commands; v.menuCursor = at;
}
static void Pick(BagView &v, BagAsk ask, int at = 0) { v.mode = BagMode::Pick; v.ask = ask; v.partyCursor = at; }
static BagLevelCard Card(const LangSet &l, bool lines)
{
    BagLevelCard c;
    c.on = true; c.name = l.name[0]; c.levelBefore = 99; c.levelAfter = 100;
    if (lines) c.line1 = Words(l.code).grew;
    for (int i = 0; i < 6; i++) { c.before[i] = (u16)(300 + 40 * i); c.after[i] = (u16)(c.before[i] + (i == 3 ? 0 : i == 5 ? 12 : i + 1)); }
    return c;
}
static std::vector<BagResult> Results(const LangSet &l)
{
    const BagWords w = Words(l.code);
    std::vector<BagResult> out;
    const auto add = [&](u8 command, const std::function<void(BagResult &)> &set) {
        BagResult r;
        r.command = command; r.item = w.item[3]; r.mon = l.name[0]; r.countBefore = 3; r.countAfter = 2; r.picked = true;
        r.speciesBefore = r.speciesAfter = 5; r.levelBefore = r.levelAfter = 20; r.maxHp = 90;
        set(r);
        out.push_back(r);
    };
    const u8 use = BagCommand::Use, give = BagCommand::Give;
    add(use, [](BagResult &r) { r.hpBefore = 1; r.hpAfter = 714; });
    add(use, [](BagResult &r) { r.ppBefore = 1; r.ppAfter = 20; });
    add(use, [&](BagResult &r) { r.levelAfter = 21; r.learned = { l.move[0] }; r.hpBefore = 3; r.hpAfter = 5; });
    add(use, [](BagResult &r) { r.speciesAfter = 6; r.speciesName = "WWWWWWWWWWWW"; });
    add(use, [](BagResult &r) { r.speciesAfter = 6; });
    add(use, [&](BagResult &r) { r.kind = BagItemKind::Tm; r.learned = { l.move[4] }; });
    add(use, [](BagResult &) {});
    add(use, [](BagResult &r) { r.picked = false; });
    add(give, [&](BagResult &r) { r.holdsItem = true; r.heldBefore = l.item[1]; });
    add(give, [](BagResult &r) { r.holdsItem = true; });
    add(BagCommand::FreeSpace, [](BagResult &r) { r.picked = false; });
    add(BagCommand::ReturnToPocket, [](BagResult &r) { r.picked = false; });
    add(BagCommand::On, [](BagResult &r) { r.picked = false; });
    add(BagCommand::Off, [](BagResult &r) { r.picked = false; });
    // From here on: it didn't work.
    add(use, [](BagResult &r) { r.kind = BagItemKind::Tm; r.countAfter = 3; });
    add(use, [](BagResult &r) { r.countAfter = 3; });
    add(use, [](BagResult &r) { r.picked = false; r.countAfter = 3; });
    add(give, [](BagResult &) {});
    add(give, [&](BagResult &r) { r.heldAfter = l.item[1]; });
    return out;
}
static const size_t ResultsThatWorked = 14;

struct Scene { std::string name; BagView view; };
static std::vector<Scene> Scenes(const LangSet &l)
{
    const BagWords w = Words(l.code);
    std::vector<Scene> out;
    const auto add = [&](const std::string &name, BagView v, const std::function<void(BagView &)> &set = [](BagView &) {}) { set(v); out.push_back({ name, v }); };
    for (int tab = 0; tab < 8; tab++) add("pocket " + std::to_string(tab), Bag(l, tab, 12, 1));
    for (int n : { 0, 1, 2, 4, 5, 8, 9 }) add("items " + std::to_string(n), Bag(l, TabItems, n, n ? n - 1 : 0, n > 8 ? 1 : 0));
    add("a long pocket, middle", Bag(l, TabMed, 300, 150, 147));
    add("a long pocket, end", Bag(l, TabTms, 100, 99, 92));
    add("eight pockets, items", Bag(l, TabItems, 12, 3), [](BagView &v) { v.tabs = 8; });
    add("the extra", Bag(l, TabItems, 0), [](BagView &v) { v.extra = true; });
    add("not read yet", Bag(l, TabItems, 0), [](BagView &v) { v.tab = -1; });
    add("no icons, no description", Bag(l, TabMed, 6, 2), [](BagView &v) { for (BagItem &i : v.items) i.icon = nullptr; v.description.clear(); for (BagMon &m : v.party) m.iconReady = false; });
    add("names not read", Bag(l, TabItems, 6, 2), [](BagView &v) { for (std::string &n : v.names) n.clear(); });
    add("a very long name", Bag(l, TabItems, 6, 0), [](BagView &v) { for (std::string &n : v.names) n = "WWWWWWWWWWWWWWWWWWWW"; v.description += " " + v.description; });
    add("a TM without its move", Bag(l, TabTms, 6, 1), [](BagView &v) { for (BagItem &i : v.items) i.id = 700; });
    for (int id : { 17, 155 }) add("medicine " + std::to_string(id), Bag(l, id == 17 ? TabMed : TabBerries, 9, 0), [id](BagView &v) { v.items[0].id = (u16)id; });
    add("medicine, nobody needs it", Bag(l, TabMed, 3, 0), [](BagView &v) { v.items[0].id = 17; for (BagMon &m : v.party) m.hp = m.maxHp; });
    add("medicine, wide names", Bag(l, TabMed, 3, 0), [](BagView &v) { v.items[0].id = 17; for (BagMon &m : v.party) { m.name = "WWWWWWWWWWWW"; m.maxHp = 714; m.hp = 101; m.status = 3; m.gender = 1; m.level = 100; } });
    add("the party's others", Bag(l, TabItems, 6, 0), [](BagView &v) {
        v.party[0].egg = true; v.party[1] = BagMon(); v.party[1].name = "?"; v.party[2].status = 2; v.party[3].status = 3; v.party[4].status = 4; v.party[5].hp = v.party[5].maxHp; v.party[5].status = 6; });
    add("one Pokemon", Bag(l, TabItems, 6, 0), [](BagView &v) { v.party.resize(1); });
    add("no party", Bag(l, TabMed, 6, 0), [](BagView &v) { v.party.clear(); v.items[0].id = 17; });
    add("busy", Bag(l, TabItems, 6, 0), [](BagView &v) { v.busy = true; });
    add("on the way to another pocket", Bag(l, TabItems, 6, 0), [](BagView &v) { v.busy = v.turning = true; v.wantTab = 3; });

    const std::vector<u8> all = { BagCommand::Use, BagCommand::Give, BagCommand::FreeSpace, BagCommand::Cancel };
    for (int c = 0; c < 4; c++) add("menu " + std::to_string(c), Bag(l, TabMed, 12, 7, 0), [&](BagView &v) { Menu(v, BagAsk::Do, all, c); });
    add("menu, key item", Bag(l, TabKey, 5, 0), [](BagView &v) { Menu(v, BagAsk::Do, { BagCommand::On, BagCommand::ReturnToPocket, BagCommand::Cancel }); });
    add("menu, key item on", Bag(l, TabKey, 5, 4), [](BagView &v) { Menu(v, BagAsk::Do, { BagCommand::Off, BagCommand::Cancel }, 1); });
    add("menu, five and an unknown one", Bag(l, TabItems, 5, 0), [](BagView &v) { Menu(v, BagAsk::Do, { 0x07, BagCommand::Use, BagCommand::Give, BagCommand::ReturnToPocket, BagCommand::Cancel }); });
    add("menu, TM", Bag(l, TabTms, 9, 8, 1), [&](BagView &v) { Menu(v, BagAsk::Do, all); });
    add("menu, not here", Bag(l, TabItems, 5, 0), [&](BagView &v) { Menu(v, BagAsk::Do, all); v.say = BagUnreadSay(BagCommand::ReturnToPocket); });
    add("yes or no", Bag(l, TabItems, 5, 3), [](BagView &v) { Menu(v, BagAsk::YesNo, { BagCommand::Yes, BagCommand::No }); });
    add("switch them", Bag(l, TabItems, 5, 3), [](BagView &v) { Menu(v, BagAsk::Switch, { BagCommand::Yes, BagCommand::No }, 1); });

    for (int c = 0; c < 6; c++) add("use on " + std::to_string(c + 1), Bag(l, TabMed, 5, 0), [c](BagView &v) { Pick(v, BagAsk::Use, c); v.items[0].id = 17; });
    add("use on an Egg", Bag(l, TabMed, 5, 0), [](BagView &v) { Pick(v, BagAsk::Use, 2); v.party[2].egg = true; v.party[3].name = "?"; v.party[3].maxHp = 0; });
    add("give", Bag(l, TabItems, 5, 1), [](BagView &v) { Pick(v, BagAsk::Give, 1); });
    add("give, wide names", Bag(l, TabItems, 5, 1), [](BagView &v) { Pick(v, BagAsk::Give, 1); for (BagMon &m : v.party) { m.name = "WWWWWWWWWWWW"; m.status = 3; m.gender = 1; m.level = 100; m.held = "x"; } });
    for (int c = 0; c < 3; c++) add("teach " + std::to_string(c + 1), Bag(l, TabTms, 12, 3), [&w, c](BagView &v) {
        Pick(v, BagAsk::Teach, c);
        for (size_t i = 0; i < 6; i++) v.party[i].able = i % 3 == 0 ? w.able : i % 3 == 1 ? w.unable : w.learned; });
    add("teach, a move with no name", Bag(l, TabTms, 12, 8, 2), [&w](BagView &v) { Pick(v, BagAsk::Teach, 1); v.items[8].id = 700; for (BagMon &m : v.party) m.able = w.unable; });
    for (int c = 0; c < 2; c++) add("Rare Candy " + std::to_string(c + 1), Bag(l, TabMed, 5, 0), [c](BagView &v) { Pick(v, BagAsk::Use, c); for (BagMon &m : v.party) m.showLevel = true; });
    add("it works", Bag(l, TabMed, 5, 0), [](BagView &v) { Pick(v, BagAsk::Use, 2); v.mode = BagMode::Busy; v.busy = v.working = true; });
    add("it works, no Pokemon", Bag(l, TabMed, 5, 0), [](BagView &v) { v.mode = BagMode::Message; v.busy = v.working = true; });

    const std::vector<BagResult> results = Results(l);
    for (size_t i = 0; i < results.size(); i++)
        for (bool pick : { false, true })
            add((pick ? "pick, result " : "result ") + std::to_string(i + 1), Bag(l, i == 5 ? TabTms : TabMed, 5, 0), [&](BagView &v) {
                if (pick) Pick(v, i == 5 ? BagAsk::Teach : BagAsk::Use, 1);
                v.say = BagResultSay(results[i], v.sayOk); });
    add("not here", Bag(l, TabMed, 5, 0), [](BagView &v) { v.say = BagUnreadSay(BagCommand::FreeSpace); });
    add("it failed", Bag(l, TabMed, 5, 0), [](BagView &v) { v.say = BagFailedSay(); });

    for (int p = 0; p < 3; p++) add("level up " + std::to_string(p + 1), Bag(l, TabMed, 5, 0), [&, p](BagView &v) { v.mode = BagMode::Busy; v.ask = BagAsk::Use; v.working = v.busy = true; v.card = Card(l, p < 2); v.card.presses = p; });
    add("level up, two lines", Bag(l, TabMed, 5, 0), [&](BagView &v) { v.mode = BagMode::Message; v.card = Card(l, true); v.card.line2 = w.offer1; v.party[0].iconReady = false; v.partyCursor = -1; });
    add("level up, a question", Bag(l, TabMed, 5, 0), [&](BagView &v) { v.mode = BagMode::Message; v.card = Card(l, true); v.card.choices = { TR("prompt.yes", "Yes", ""), TR("prompt.no", "No", "") }; v.card.cursor = 1; });
    add("level up, less", Bag(l, TabMed, 5, 0), [&](BagView &v) { v.mode = BagMode::Message; v.card = Card(l, false); v.card.name = "WWWWWWWWWWWW"; v.card.after[2] = 100; v.card.before[0] = 1; });
    const auto sell = [&](const std::string &name, const std::function<void(BagSellCard &)> &set) {
        add(name, Bag(l, TabItems, 9, 2), [&](BagView &v) { v.mode = BagMode::Menu; v.sell.on = true; set(v.sell); });
    };
    sell("sell 12", [&](BagSellCard &s) { s.question = w.question; s.amount = "12"; s.total = "1,800"; });
    sell("sell 1", [&](BagSellCard &s) { s.question = w.question; s.amount = "1"; s.total = "5"; });
    sell("sell 999", [&](BagSellCard &s) { s.question = w.question; s.amount = "999"; s.total = "9,990,000"; });
    for (int c = 0; c < 2; c++) sell("sell, the price " + std::to_string(c + 1), [&](BagSellCard &s) { s.line1 = w.offer1; s.line2 = w.offer2; s.choices = { TR("prompt.yes", "Yes", ""), TR("prompt.no", "No", "") }; s.cursor = c; });
    sell("sell, the receipt", [&](BagSellCard &s) { s.line1 = w.sold1; s.line2 = w.sold2; });
    sell("sell, between two messages", [](BagSellCard &) {});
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
    Box money = { 0.f, 0.f, 0.f, 0.f };
    for (const Op &o : ops)
    {
        if (o.kind == Op::Asset)
        {
            if (Starts(o.s, "tick_")) solid.push_back({ o.s, o.b });
        }
        else if (o.kind == Op::Slice)
        {
            s_slicesUsed.insert(o.s);
            const UI::Slices::Info *s = UI::Slices::Find(o.s.c_str());
            CHECK(s != nullptr);
            if (s == nullptr) continue;
            const std::string n = Starts(o.s, "hc_") ? o.s.substr(3) : o.s;
            const bool h3 = Starts(n, "typepill_") || n == "chip_46" || n == "x_pill_56" || Starts(n, "b_opt") || n == "b_new_26" || n == "b_able_34" || n == "b_unable_34";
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
            else if (n == "b_row" || n == "b_party") hold(28.f);
            else if (n == "b_card") hold(30.f);
            else if (n == "b_level" || n == "b_sell") hold(46.f);
            else if (n == "b_amount") hold(24.f);
            else if (Starts(n, "f_bloom_")) blooms.push_back(b);
            else if (Starts(n, "b_pocket_") || Starts(n, "b_token_") || Starts(n, "b_tm_") || Starts(n, "b_mon_") || n == "b_bag_36" || Starts(n, "p_itembadge")
                     || Starts(n, "cat_") || Starts(n, "gender_") || Starts(n, "button_"))
                solid.push_back({ o.s, b });
        }
        else if (o.kind == Op::Fill)
        {
            const float h = o.b.y1 - o.b.y0, w = o.b.x1 - o.b.x0;
            if (o.colour << 8 == 0x24100C00u) solid.push_back({ "a gauge", o.b });
            else if (std::fabs(h - 28.f) < 0.6f && w > 34.f && w < 200.f) pills.push_back(o.b);        // a status pill
            else if (w > 400.f && w < 1000.f && h > 40.f && h < 60.f) holders.push_back({ o.b.x0 + 16.f, o.b.y0, o.b.x1 - 16.f, o.b.y1 });    // an info row
            else if (std::fabs(w - 8.f) < 0.6f && h > 40.f) solid.push_back({ "the scroll bar", o.b });
        }
        else if (o.kind == Op::Text)
            texts.push_back(&o);
        else if (o.kind == Op::Path && o.b.x1 - o.b.x0 < 100.f)
            solid.push_back({ "a triangle", o.b });
        else if (o.kind == Op::Line && !(!solid.empty() && Starts(solid.back().first, "button_") && Meet(solid.back().second, o.b)))   // not a button's own mark
            money = money.x1 == 0.f ? o.b : Box{ std::min(money.x0, o.b.x0), std::min(money.y0, o.b.y0), std::max(money.x1, o.b.x1), std::max(money.y1, o.b.y1) };
    }
    if (money.x1 > 0.f) solid.push_back({ "the currency sign", money });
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
            const bool badge = Starts(solid[j].first, "p_itembadge"), bar = solid[i].first == "the scroll bar" && solid[j].first == solid[i].first;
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
static void Layout(const std::string &where, const std::vector<Op> &ops, PartyLook look, const BagView &)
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
            if ((u32)(uintptr_t)s_itemIcon.rgba.data() == o.address)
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

static std::vector<Op> Draw(const BagView &v, const BagClock &c = BagClock()) { return Ops([&](UI::Canvas &cv) { DrawBagStyled(cv, v, c); }); }

static void States(void)
{
    CHECK(BagLookFor(UiStyle::AlolaEdge, true) == PartyLook::Edge && BagLookFor(UiStyle::Honeycomb, true) == PartyLook::Honeycomb);
    CHECK(BagLookFor(UiStyle::Current, true) == PartyLook::Current && BagLookFor(UiStyle::Honeycomb, false) == PartyLook::Current);
    // The Current Bag is what it was: the new fields don't change its drawing.
    for (const Scene &s : Scenes(Langs[0]))
    {
        BagView a = s.view, b = s.view;
        // (v.turning is for every look: the old pocket's rows aren't drawn under the new one's name.)
        a.ask = BagAsk::Teach; a.working = a.sayOk = true; a.say = "x"; a.sell.on = !a.sell.on; a.drawn = 5;
        for (BagMon &m : a.party) { m.types[0] = 9; m.gender = 1; }
        Ops([&](UI::Canvas &c) { DrawBag(c, a); });
        const std::vector<u8> one = s_raw;
        Ops([&](UI::Canvas &c) { DrawBag(c, b); });
        CHECK(!one.empty() && one == s_raw);
        // And the styled one draws nothing in the Current look.
        CHECK(Draw(a).empty() && BagStyledHitTest(a, 200, 100).kind == BagHit::None);
    }
    // The Current look's team rows: an Egg's name starts where the others' do, right of its picture (it began over it).
    {
        BagView v = Scenes(Langs[0])[0].view;
        CHECK(v.party.size() == 6);
        if (v.party.size() == 6)
        {
            v.party[0].egg = true;
            float egg = -1.f, name = -1.f;
            Ops([&](UI::Canvas &c) { DrawBag(c, v); });
            // This look writes with the older text command (Ops reads the styled looks' one): x is at byte 4, the words at 20.
            for (size_t at = 0; at + 20 <= s_raw.size() && s_raw[at + 1] != 0; at += (size_t)s_raw[at + 1] * 4)
            {
                const u8 *d = s_raw.data() + at;
                if (d[0] != UI::Record::OpText || at + 20 + d[3] > s_raw.size()) continue;
                const std::string words((const char *)d + 20, d[3]);
                const float x = (float)(int16_t)(d[4] | d[5] << 8) / 8.f;
                if (words == "Egg") egg = x;
                else if (words == v.party[1].name && name < 0.f) name = x;
            }
            CHECK(egg > 0.f && name > 0.f && std::fabs(egg - name) < 0.5f);
        }
    }
    // The list keeps its own number of rows.
    CHECK(BagListTop(0, 7, 20) == 3 && BagListTop(0, 7, 20, BagStyledRows) == 0 && BagListTop(0, 8, 20, BagStyledRows) == 1);
}

static void Say(void)
{
    const std::vector<BagResult> results = Results(Langs[0]);
    for (size_t i = 0; i < results.size(); i++)
    {
        bool ok = false;
        const std::string say = BagResultSay(results[i], ok);
        CHECK(!say.empty() && ok == (i < ResultsThatWorked));
        // It says something exactly when the Current line does.
        CHECK(!BagResultText(results[i]).empty() && say.find('{') == std::string::npos);
        BagResult none = results[i];
        none.command = BagCommand::Cancel;
        CHECK(BagResultSay(none, ok).empty() == BagResultText(none).empty());
    }
    bool ok = false;
    CHECK(BagResultSay(results[2], ok) == "Crabominable grew to Lv. 21! Crabominable learned Parabolic Charge!");
    BagResult r = results[8];
    r.picked = false;
    CHECK(BagResultSay(r, ok).empty() == BagResultText(r).empty());
    for (const LangSet &l : Langs)
    {
        UseSet(l);
        const BagWords w = Words(l.code);
        CHECK(BagAbleYes(w.able) && !BagAbleYes(w.unable));
        if (std::string(l.code) != "fr") CHECK(!BagAbleYes(w.learned));     // French is its translator's
    }
    UseSet(Langs[0]);
    CHECK(BagHealsHp(17) && BagHealsHp(26) && BagHealsHp(155) && !BagHealsHp(28) && !BagHealsHp(50) && !BagHealsHp(0));
}

static void Taps(void)
{
    const std::vector<u8> all = { BagCommand::Use, BagCommand::Give, BagCommand::FreeSpace, BagCommand::Cancel };
    for (PartyLook look : { PartyLook::Edge, PartyLook::Honeycomb })
        for (const Scene &s : Scenes(Langs[1]))
        {
            BagView v = s.view;
            v.look = look;
            const std::vector<Op> ops = Draw(v);
            std::map<int, std::set<int>> seen;
            for (int y = 0; y < 240; y += 2)        // the smallest thing to tap is 10 px
                for (int x = 0; x < 400; x += 2)
                {
                    const BagHit h = BagStyledHitTest(v, x, y);
                    if (h.kind != BagHit::None) seen[(int)h.kind].insert(h.index);
                }
            const auto count = [&](BagHit::Kind k) { auto it = seen.find((int)k); return it == seen.end() ? 0 : (int)it->second.size(); };
            const bool card = v.card.on, sell = v.sell.on, menu = v.mode == BagMode::Menu && !card && !sell, pick = v.mode == BagMode::Pick, list = v.mode == BagMode::List;
            CHECK(count(BagHit::Row) == (list && !v.turning ? std::min(BagStyledRows, (int)v.items.size() - v.top) : 0));
            CHECK(count(BagHit::Pocket) == (list ? v.tabs : 0) && count(BagHit::TabLeft) == (list ? 1 : 0) && count(BagHit::TabRight) == (list ? 1 : 0));
            CHECK(count(BagHit::Menu) == (menu ? (int)v.commands.size() : 0) && count(BagHit::Plate) == (pick ? (int)v.party.size() : 0));
            CHECK(count(BagHit::Choice) == (card ? (int)v.card.choices.size() : sell ? (int)v.sell.choices.size() : 0));
            CHECK(count(BagHit::More) == (sell && !v.sell.amount.empty() ? 1 : 0) && count(BagHit::Less) == count(BagHit::More));
            // Every chip that is drawn at full strength answers where it stands, as its own button.
            int as = 0, bs = 0;
            for (const Op &o : ops)
                if (o.kind == Op::Slice && Starts(o.s, "button_") && o.alpha == 255)
                {
                    const UI::Rect r = UI::Design::HitRect(o.b.x0, o.b.y0, o.b.x1 - o.b.x0, o.b.y1 - o.b.y0);
                    const BagHit h = BagStyledHitTest(v, r.x + r.w / 2, r.y + r.h / 2);
                    as += h.kind == BagHit::PromptA; bs += h.kind == BagHit::PromptB;
                }
            CHECK(as == count(BagHit::PromptA) && bs == count(BagHit::PromptB));
            if (v.busy && v.wantTab < 0 && !card && !sell) CHECK(as == 0 && bs == 0);
            else CHECK(as == (list && (v.items.empty() || v.turning) ? 0 : card && !v.card.choices.empty() ? 0 : 1) && bs == (card || (sell && v.sell.amount.empty()) ? 0 : 1));
        }
}

static void Motion(void)
{
    u32 most = 0;
    std::string where;
    const std::vector<u8> all = { BagCommand::Use, BagCommand::Give, BagCommand::FreeSpace, BagCommand::Cancel };
    for (PartyLook look : { PartyLook::Edge, PartyLook::Honeycomb })
    {
        BagView v;
        const auto raw = [&](const BagClock &c) {
            Draw(v, c);
            if (s_lastUsed > most) { most = s_lastUsed; where = std::string(look == PartyLook::Edge ? "edge" : "honeycomb") + ", mode " + std::to_string((int)v.mode); }
            return s_raw;
        };
        const auto sweep = [&](const BagView &view, const std::function<void(BagClock &, float)> &set, float until) {
            v = view;
            v.look = look;
            const std::vector<u8> rest = raw(BagClock());
            bool moved = false;
            for (float t = 0.f; t < until; t += 1.f / 30.f)
            {
                BagClock c;
                set(c, t);
                const bool moving = BagStyledMoving(look, c);
                const std::vector<u8> now = raw(c);
                moved = moved || now != rest;
                if (!moving) CHECK(now == rest);                        // "done" means nothing left to draw
                c.still = true;
                CHECK(!BagStyledMoving(look, c) && raw(c) == rest);     // Reduced / Off: at rest from the start
            }
            CHECK(moved);
            CHECK(!BagStyledMoving(PartyLook::Current, BagClock()));
        };
        const LangSet &l = Langs[1];
        BagView list = Bag(l, TabMed, 12, 2), menu = list, pick = list, card = list, sell = list, say = list;
        for (BagMon &m : list.party) m.status = 1;
        Menu(menu, BagAsk::Do, all, 1);
        Pick(pick, BagAsk::Use, 1);
        card.mode = BagMode::Busy; card.card = Card(l, true);
        sell.sell.on = true; sell.sell.question = Words(l.code).question; sell.sell.amount = "12"; sell.sell.total = "1.800";
        say.say = "Nun ja."; say.sayOk = true;
        sweep(list, [](BagClock &c, float t) { c.shown = t; }, 1.1f);
        sweep(list, [](BagClock &c, float t) { c.cursor = { t, 1 }; }, 0.4f);
        sweep(menu, [](BagClock &c, float t) { c.menu = { t, 0 }; }, 0.4f);
        sweep(menu, [](BagClock &c, float t) { c.asked = t; }, 0.6f);
        sweep(pick, [](BagClock &c, float t) { c.pick = { t, 0 }; }, 0.4f);
        for (int dir : { 1, -1 }) sweep(list, [dir](BagClock &c, float t) { c.in = t; c.dir = dir; }, 0.4f);
        sweep(say, [](BagClock &c, float t) { c.say = t; }, 1.2f);
        sweep(say, [](BagClock &c, float t) { c.say = c.hp = t; for (int &h : c.hpFrom) h = 1; }, 1.2f);
        sweep(card, [](BagClock &c, float t) { c.card = t; }, 1.2f);
        sweep(sell, [](BagClock &c, float t) { c.card = t; }, 1.2f);

        // Another pocket whose rows aren't there yet (v.turning: the old pocket's, while the game builds the
        // new list; Bag.cpp shows the new rows from MyItem wherever it can): the old list and its card leave
        // at once and are gone after Fade (0.16 s), so they are never read under the new pocket's name
        // (frame by frame on the device: "Berries" over a list of TMs). Reduced / Off: not drawn at all. The
        // new ones come in from the side, never beside the old.
        v = list;
        v.look = look; v.turning = true; v.wantTab = 3; v.busy = true;
        BagClock c;
        const auto rowOps = [&] { std::vector<Op> out; for (const Op &o : Draw(v, c)) if (o.kind == Op::Slice && (o.s == "b_row" || o.s == "hc_b_row")) out.push_back(o); return out; };
        const auto rows = [&] { return (int)rowOps().size(); };
        const auto cards = [&] { int n = 0; for (const Op &o : Draw(v, c)) n += o.kind == Op::Slice && (o.s == "b_card" || o.s == "hc_b_card"); return n; };
        std::vector<Op> still;
        {
            BagView at = list;
            at.look = look;
            for (const Op &o : Draw(at)) if (o.kind == Op::Slice && (o.s == "b_row" || o.s == "hc_b_row")) still.push_back(o);
        }
        CHECK((int)still.size() == BagStyledRows);
        c.out = 0.f;
        CHECK(rows() == BagStyledRows && cards() == 1);
        int alpha = 255;
        for (float t = 0.02f; t < 0.16f; t += 0.02f)
        {
            c.out = t;
            for (const Op &o : rowOps()) { CHECK(o.alpha <= alpha); alpha = o.alpha; }
        }
        CHECK(alpha < 255);
        for (float t : { 0.17f, 0.2f, 0.4f, 1.f, 100.f })
        {
            c.out = t;
            CHECK(rows() == 0 && cards() == 0);
        }
        c.out = 0.f;
        c.still = true;
        CHECK(rows() == 0 && cards() == 0);
        c = BagClock();
        {
            const BagView keep = v;
            sweep(keep, [](BagClock &k, float t) { k.out = t; }, 0.4f);
            v = keep;
        }
        // Then the new pocket's rows (predicted from MyItem, or the game's once in): in from the side.
        v.turning = false; v.tab = 3; v.wantTab = -1; v.busy = false;
        c = BagClock();
        for (float t = 0.f; t < 0.3f; t += 0.02f)
        {
            c.in = t;
            CHECK(rows() <= BagStyledRows);
        }
        c.in = 0.05f;
        const std::vector<Op> coming = rowOps();
        CHECK(!coming.empty() && coming[0].b.x0 != still[0].b.x0);
        c.in = 100.f;
        CHECK(rows() == BagStyledRows);
        // The HP number runs with the bar, from the old value to the new one.
        v = list;
        v.look = look;
        v.party[3].hp = 100;
        int last = -1;
        for (float t = 0.f; t < 0.8f; t += 0.05f)
        {
            BagClock k;
            k.hp = t;
            for (int i = 0; i < 6; i++) k.hpFrom[i] = v.party[i].hp;
            k.hpFrom[3] = 20;
            for (const Op &o : Draw(v, k))
                if (o.kind == Op::Text && o.b.y0 > 246.f + 3 * 124.f && o.b.y0 < 246.f + 4 * 124.f && o.s.find('/') != std::string::npos)
                {
                    const int hp = std::atoi(o.s.c_str());
                    CHECK(hp >= last && hp >= 20 && hp <= 100);
                    last = hp;
                }
        }
        CHECK(last == 100);
    }
    std::printf("  largest list: %u of %u bytes (%s)\n", (unsigned)most, (unsigned)(UI::Record::SlotBytes - UI::Record::SlotHeader), where.c_str());
    CHECK(most < (UI::Record::SlotBytes - UI::Record::SlotHeader) / 2);
}

using RestClock = BagClock;
#include "rest_check.inc"

// The empty pocket's extra: only in an empty pocket, once, off the words; decided once per opening, about one in twenty.
static void PocketExtra(void)
{
    for (int look = 1; look <= 2; look++)
        for (int items : { 0, 1, 3 })
            for (bool extra : { false, true })
            {
                BagView v = Bag(Langs[1], TabItems, items);
                v.look = look == 1 ? PartyLook::Edge : PartyLook::Honeycomb;
                v.extra = extra;
                int shown = 0;
                for (const Op &o : Draw(v)) shown += o.kind == Op::Slice && o.s == "rest_c";
                CHECK(shown == (extra && items == 0 ? 1 : 0));
            }
    BagExtra c;
    CHECK(!c.Look(-1, true, 0) && !c.Look(2, false, 0));
    CHECK(c.Look(2, true, 0) && c.Look(2, true, 7) && c.Look(2, true, 1));      // stays while the pocket is open
    CHECK(!c.Look(3, true, 7) && !c.Look(3, true, 0));                           // and doesn't come later
    CHECK(!c.Look(3, false, 0) && c.Look(3, true, 20));                          // the next opening decides again
    int often = 0;
    for (u32 i = 0; i < 20000; i++) { BagExtra d; often += d.Look(1, true, i * 2654435761u >> 7); }
    CHECK(often > 850 && often < 1150);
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
    MakeItemIcon();
    // TM01..TM08 teach our eight moves.
    u16 tms[100] = {};
    for (int i = 0; i < 8; i++) tms[i] = (u16)(i + 1);
    UI::SetTmMoves(tms, 100);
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
    Say();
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
                        BagView v = s.view;
                        v.look = look;
                        const std::vector<Op> ops = Draw(v);
                        const std::string name = std::string(look == PartyLook::Edge ? "edge" : "honeycomb") + "/" + (font ? "game font" : "nunito") + "/" + l.code + "/" + s.name;
                        Layout(name, ops, look, v);
                        screens++;
                        if (dump && glyphs == GlyphFamily::ThreeDS && font == 0) Dump(dump, name, ops);
                    }
            }
        }
        { Settings st = GetSettings(); st.glyphs = GlyphFamily::ThreeDS; SetSettings(st); }
        UseSet(Langs[1]);
        Motion();
        PocketExtra();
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
                BagView v = s.view;
                v.look = look;
                Widths((look == PartyLook::Edge ? "edge/" : "honeycomb/") + std::string(l.code) + "/" + s.name, [&] { return Draw(v); });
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
    std::printf("bag_styled_test: %d checks, %d failed\n", checks, failures);
    return failures ? 1 : 0;
}
