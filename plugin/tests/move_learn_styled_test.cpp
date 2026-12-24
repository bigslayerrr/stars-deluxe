// Move learning in Alola Edge and Hau'oli Honeycomb (Screens/MoveLearnStyled.cpp), in battle and
// outside it, recorded as the host gets it. Both looks x both fonts x 6 languages x every state:
//   - every text inside its row, plate, pill or button and on no other text or mark
//   - every slice it names is in UI/SliceTable.inc and in plugin/art/ui
//   - the motion: at rest when it says so, Reduced only fades, Off never moves
//   - taps: rows, "Don't learn" and the check's answer, where they are drawn; nothing else
//   - 5:3 to 21:9 at each battle_size: the panel on the picture's right edge, the backdrop over the whole width
//   - the page itself (MoveLearnMenu.cpp): keys, taps, clock and result with these looks on
//   - the recorded size against the 32 KB slot, all through the motion
//
//   move_learn_styled_test [lang dir] [art dir] [--dump file [--aspect a] [--size s]]    (--dump: as JSON, for tools/)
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
#include "Screens/MoveLearnStyled.hpp"
#include "Screens/BattlePanelStyled.hpp"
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
using Screens::LearnClock; using Screens::LearnMove; using Screens::LearnPage; using Screens::LearnSnapshot; using Screens::LearnView;
struct Scene { std::string name; LearnSnapshot snap; LearnView view; };
static const char *const LongText = "The user attacks the target with a song. If the target has already used a move this turn, it takes twice the damage, and it can't use its last move again until the end of the next turn.";

static LearnSnapshot Snap(const LangSet &l, bool field)
{
    LearnSnapshot s;
    s.field = field;
    s.monName = l.name[0];
    s.level = 100;
    s.moveCount = 4;
    s.monType = 9; s.icon = 1; s.iconReady = true;
    static const u8 types[5] = { 9, 13, 1, 17, 6 }, category[5] = { 2, 0, 1, 0, 1 }, power[5] = { 250, 0, 40, 85, 0 }, accuracy[5] = { 100, 101, 85, 0, 30 }, pp[5] = { 5, 0, 3, 64, 24 }, most[5] = { 5, 10, 35, 64, 24 };
    for (int i = 0; i < 5; i++)
    {
        LearnMove &m = i < 4 ? s.moves[i] : s.newMove;
        m.move = (u16)(i + 1); m.name = l.move[i];
        m.type = types[i]; m.category = category[i]; m.power = power[i]; m.accuracy = accuracy[i]; m.pp = pp[i]; m.maxPp = most[i];
        s.cursorDescriptions[i] = i % 2 ? LongText : "The target is scorched with an\nintense blast of fire.";
    }
    s.newDescription = LongText;
    return s;
}
static std::vector<Scene> Scenes(const LangSet &l)
{
    std::vector<Scene> out;
    for (int field = 0; field < 2; field++)
    {
        const auto add = [&](const char *name, LearnPage page, int cursor, const std::function<void(LearnSnapshot &, LearnView &)> &edit = {}) {
            Scene s;
            s.name = std::string(field ? "field-" : "battle-") + name;
            s.snap = Snap(l, field);
            s.view.page = page;
            s.view.cursor = (u8)cursor;
            if (edit) edit(s.snap, s.view);
            s.view.mon = s.snap.monName; s.view.newMove = s.snap.newMove.name;
            if (page == LearnPage::Done && cursor < 4) s.view.oldMove = s.snap.moves[cursor].name;
            out.push_back(s);
        };
        add("choose-0", LearnPage::Choose, 0);
        add("choose-1", LearnPage::Choose, 1);
        add("choose-3", LearnPage::Choose, 3, [&](LearnSnapshot &s, LearnView &) { s.moves[3].name = l.move[5]; s.newMove.name = l.move[6]; s.monName = l.name[2]; });
        add("choose-skip", LearnPage::Choose, 4);
        add("choose-note", LearnPage::Choose, 2, [](LearnSnapshot &, LearnView &v) { v.note = Lang::Get("learn.not_taken", "The game didn't take it, try again"); });
        add("choose-unknown", LearnPage::Choose, 2, [](LearnSnapshot &s, LearnView &) { s.moves[2].type = s.moves[2].category = 0xFF; s.moves[2].name.clear(); s.cursorDescriptions[2].clear(); s.monName.clear(); s.iconReady = false; s.level = 0; });
        add("check-0", LearnPage::Confirm, 0);
        add("check-3", LearnPage::Confirm, 3);
        add("check-skip", LearnPage::Confirm, 4);
        add("telling", LearnPage::Working, 1);
        add("telling-skip", LearnPage::Working, 4);
        add("done", LearnPage::Done, 1);
        add("done-skip", LearnPage::Done, 4);
    }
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
            // Edge's message flag: the host fits the line to its box (here by its spacing, for the pictures).
            o.kind = Op::Text; o.s.assign((const char *)d + 20, d[3]);
            o.b = { X(d + 4), L(d + 6), X(d + 4) + L(d + 8), L(d + 6) + L(d + 10) };
            o.size = 33.f; o.weight = 900; o.align = 'l'; o.x = o.b.x0;
            { const float mid = (o.b.y0 + o.b.y1 - 9.f) / 2.f; o.b = { o.x, mid - 12.f, o.b.x1 - 8.f, mid + 12.f }; o.base = mid + 12.f; }
            o.colour = u32At(d + 12); o.ink = u32At(d + 16); o.rim = 2.6f; o.drop = 0.f;
            { Plate::Font f; f.size = o.size; f.weight = 900; o.spacing = (o.b.x1 - o.b.x0 - Plate::TextWidth(o.s, f)) / (float)std::max<size_t>(1, o.s.size()); }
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
// `done`: the message flag alone.
static void LayoutOf(const std::string &where, const std::vector<Op> &ops, bool done)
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
            if (std::fabs(h - 42.f) < 0.6f && w > 150.f) holders.push_back({ o.b.x0 + 14.f, o.b.y0, o.b.x1 - 14.f, o.b.y1 });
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
        if (n == "bl_panel") panel = b;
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
    const Box inner = { panel.x0 + 38.f, panel.y0 + 22.f, panel.x1 - 30.f, 1010.f };
    if (done)
    {
        // Every word inside the picture, none on another.
        for (size_t i = 0; i < texts.size(); i++)
        {
            if (!In(texts[i]->b, Box{ 30.f, 10.f, 1890.f, 1070.f })) bad("\"" + texts[i]->s + "\" outside the picture");
            for (size_t j = i + 1; j < texts.size(); j++) if (Meet(texts[i]->b, texts[j]->b, 1.f) && !Joined(*texts[i], *texts[j])) bad("\"" + texts[i]->s + "\" on \"" + texts[j]->s + "\"");
        }
        CHECK(!texts.empty());
        return;
    }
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
        // Outside battle: the Pokemon's name and level, left of the panel.
        if (t.b.x1 < panel.x0 - 40.f && !popupTexts.count((int)i) && t.b.x0 > 120.f && t.b.y0 > 700.f && t.b.y1 < 900.f) continue;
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
static std::vector<Op> Draw(const Scene &s, bool honey, const LearnClock &c = LearnClock(), float scale = 1.f)
{
    LearnView v = s.view;
    v.snap = &s.snap; v.honey = honey; v.scale = s.snap.field ? 1.f : scale;
    return Ops([&](UI::Canvas &cv) { DrawMoveLearn(cv, v, c); });
}
static int Slices(const std::vector<Op> &ops, const std::string &name) { int n = 0; for (const Op &o : ops) n += o.kind == Op::Slice && (o.s == name || o.s == "hc_" + name); return n; }
static bool Has(const std::vector<Op> &ops, const std::string &text) { for (const Op &o : ops) if (o.kind == Op::Text && o.s == text) return true; return false; }
static bool Selected(const std::string &n) { return Starts(n, "bl_move_") && n.size() > 4 && n.compare(n.size() - 4, 4, "_sel") == 0; }
static std::string Plain(const Op &o) { return Starts(o.s, "hc_") ? o.s.substr(3) : o.s; }

static void States(void)
{
    for (int honey = 0; honey < 2; honey++)
    {
        std::map<std::string, std::vector<Op>> at;
        for (const Scene &s : Scenes(Langs[0])) at[s.name] = Draw(s, honey);
        const auto selected = [&](const std::string &name) { int n = 0; for (const Op &o : at[name]) n += o.kind == Op::Slice && Selected(Plain(o)); return n; };
        for (const std::string where : { "battle-", "field-" })
        {
            CHECK(selected(where + "choose-0") == 1 && Slices(at[where + "choose-0"], "bl_skip_sel") == 0 && Slices(at[where + "choose-0"], "bl_move_veil") == 0);
            CHECK(selected(where + "choose-skip") == 0 && Slices(at[where + "choose-skip"], "bl_skip_sel") == 1 && Has(at[where + "choose-skip"], "Keep all four moves"));
            CHECK(Has(at[where + "choose-0"], "Forget which move?") && Has(at[where + "choose-0"], "Don't learn") && Slices(at[where + "choose-0"], "button_A_32") == 1);
            CHECK(Slices(at[where + "choose-note"], "bl_note_34") == 1 && Slices(at[where + "choose-0"], "bl_note_34") == 0);
            CHECK(Slices(at[where + "check-0"], "bl_confirm") == 1 && Slices(at[where + "check-0"], "bl_cfbtn_sel") == 1 && Slices(at[where + "check-0"], "bl_move_veil") == 4 && Has(at[where + "check-0"], "Forget it") && Has(at[where + "check-0"], "Back"));
            CHECK(Slices(at[where + "check-skip"], "bl_move_veil") == 5 && Has(at[where + "check-skip"], "Don't learn it"));
            CHECK(Slices(at[where + "telling"], "bl_wait_34") == 1 && Slices(at[where + "telling"], "bl_cfbtn_sel") == 0 && Slices(at[where + "telling"], "button_A_32") == 0);
            CHECK(Slices(at[where + "done"], "bl_panel") == 0 && Slices(at[where + "done-skip"], "bl_panel") == 0);
            CHECK(Has(at[where + "done"], Langs[0].move[1]) && Has(at[where + "done"], Langs[0].move[4]) && !Has(at[where + "done-skip"], Langs[0].move[1]) && Has(at[where + "done-skip"], Langs[0].move[4]));
        }
    }
}

// Every row and the answer respond where they are drawn, at every battle size and picture width; nothing else does.
static void Taps(float scale)
{
    for (const Scene &s : Scenes(Langs[1]))
        for (int honey = 0; honey < 2; honey++)
        {
            LearnView v = s.view;
            v.snap = &s.snap; v.honey = honey; v.scale = s.snap.field ? 1.f : scale;
            std::set<int> want, found;
            const bool ask = v.page == LearnPage::Confirm, choose = v.page == LearnPage::Choose;
            for (const Op &o : Draw(s, honey, LearnClock(), scale))
            {
                if (o.kind != Op::Slice) continue;
                const std::string n = Plain(o);
                const Box b = ShapeOf(o);
                const UI::Rect r = UI::Design::SpotRect(b.x0, b.y0, b.x1 - b.x0, b.y1 - b.y0);
                const int hit = MoveLearnHitTest(v, r.x + r.w / 2, r.y + r.h / 2);
                if (choose && (n == "bl_skip" || (Starts(n, "bl_move_") && !Selected(n))))
                {
                    if (hit < 0) { CHECK(b.y0 < 230.f); continue; }        // the new move's own row: nothing to choose
                    CHECK((hit == Screens::LearnSkipRow) == (n == "bl_skip"));
                    want.insert(hit);
                }
                else if (ask && n == "bl_cfbtn_sel") { CHECK(hit == 0); want.insert(0); }
            }
            const UI::Rect box = Screens::MoveLearnBox(v.page, s.snap.field, honey, v.scale);
            for (int y = 0; y < 240; y += 3)
                for (int x = -60; x < 480; x += 3)
                {
                    const int hit = MoveLearnHitTest(v, x, y);
                    if (hit < 0) continue;
                    found.insert(hit);
                    if (x < 400) CHECK(x >= box.x && x < box.Right() && y >= box.y && y < box.Bottom());
                }
            CHECK(want == found && (int)want.size() == (choose ? 5 : ask ? 1 : 0));
        }
}

static void Motion(void)
{
    u32 most = 0;
    std::string where;
    for (const Scene &s : Scenes(Langs[1]))
        for (int honey = 0; honey < 2; honey++)
        {
            const auto raw = [&](const LearnClock &c) { Draw(s, honey, c); if (s_lastUsed > most) { most = s_lastUsed; where = std::string(LookName(honey)) + ", " + s.name; } return s_raw; };
            const std::vector<u8> rest = raw(LearnClock());
            const auto sweep = [&](const std::function<void(LearnClock &, float)> &set, bool moves) {
                bool moved = false;
                for (float t = 0.f; t < 1.2f; t += 1.f / 30.f)
                {
                    LearnClock c;
                    set(c, t);
                    const std::vector<u8> bytes = raw(c);
                    moved = moved || bytes != rest;
                    if (!MoveLearnMoving(c)) CHECK(bytes == rest);
                    c.still = true;
                    CHECK(!MoveLearnMoving(c) && raw(c) == rest);
                }
                CHECK(moved == moves);
            };
            const bool done = s.view.page == LearnPage::Done, ask = s.view.page == LearnPage::Confirm || s.view.page == LearnPage::Working;
            sweep([](LearnClock &c, float t) { c.shown = t; }, !done);
            sweep([&](LearnClock &c, float t) { c.cursor = t; c.from = s.view.cursor == 0 ? 1 : s.view.cursor - 1; }, !done);
            sweep([](LearnClock &c, float t) { c.ask = t; }, ask);
            sweep([](LearnClock &c, float t) { c.done = t; }, done);
            // Reduced: the panel and the check fade where they stand.
            if (done) continue;
            LearnClock c;
            c.reduced = true;
            c.shown = c.ask = 0.1f;
            const std::vector<Op> a = Draw(s, honey, c), b = Draw(s, honey);
            size_t k = 0;
            for (const Op &o : a)
            {
                while (k < b.size() && !(b[k].kind == o.kind && b[k].s == o.s && std::fabs(b[k].b.x0 - o.b.x0) < 0.1f && std::fabs(b[k].b.y0 - o.b.y0) < 0.1f)) k++;
                CHECK(k < b.size());
            }
        }
    std::printf("  largest list: %u of %u bytes (%s)\n", (unsigned)most, (unsigned)(UI::Record::SlotBytes - UI::Record::SlotHeader), where.c_str());
    CHECK(most < (UI::Record::SlotBytes - UI::Record::SlotHeader) / 2);
}

// The battle's plates beside it, scaled and shifted as BattleScreen does it. `row`: -1 singles, 0 / 1 a doubles row.
static std::vector<Op> Plates(bool honey, float scale, bool foe, int row)
{
    namespace H = Screens::Hud;
    const auto look = honey ? UI::StyleD::Look::E : UI::StyleD::Look::D;
    const float size = foe ? Screens::BattlePanelPlateSize() : 1.f, k = scale * size;
    H::HpPlate plate;
    plate.name = foe ? "Crabominable" : "Fletchinder"; plate.level = 100; plate.hp = 200; plate.maxHp = 312; plate.gender = 1; plate.icon = 1;
    plate.types[0] = 10; plate.types[1] = 4;
    if (!foe) plate.exp = 400;
    H::Ball rail[6];
    H::PartyGem gems[6];
    for (int i = 0; i < 6; i++) { rail[i] = i < 4 ? H::Ball::Ok : H::Ball::Fainted; gems[i].present = true; gems[i].icon = (u16)(i + 1); gems[i].hp = (u16)(100 - 20 * i); gems[i].maxHp = 100; }
    H::PlateMotion m;
    if (foe) m.dx = m.railDx = -Screens::BattlePanelShift(honey, scale, size);
    const UI::Rect own = row >= 0 ? H::DoublesPlateBox(foe, row, row == 1, look) : foe ? H::FoePlateBox(true, look) : H::PlayerPlateBox(look);
    CHECK(foe ? own.Right() == 400 : own.x == 0);
    const float px = foe ? 1920.f : 0.f, py = (foe ? own.y : own.Bottom()) * 4.5f;
    std::vector<Op> ops = Ops([&](UI::Canvas &c) {
        if (row >= 0) H::DrawDoublesPlate(c, plate, look, foe, row, rail, row == (foe ? 1 : 0) ? 6 : 0, 1.f, &m, gems);
        else if (foe) H::DrawFoePlate(c, plate, look, rail, 6, 1.f, &m);
        else H::DrawPlayerPlate(c, plate, look, rail, 6, 1.f, &m, gems);
    });
    for (Op &o : ops)
    {
        const auto x = [&](float v) { return px + (v - px) * k; };
        const auto y = [&](float v) { return py + (v - py) * k; };
        o.b = { x(o.b.x0), y(o.b.y0), x(o.b.x1), y(o.b.y1) };
        o.x = x(o.x); o.base = y(o.base);
        for (float *v : { &o.size, &o.spacing, &o.rim, &o.drop, &o.radius }) *v *= k;
        for (size_t i = 0; i + 1 < o.xy.size(); i += 2) { o.xy[i] = x(o.xy[i]); o.xy[i + 1] = y(o.xy[i + 1]); }
    }
    return ops;
}


// The panel hangs on the picture's own right edge at every width and size; outside battle the backdrop covers all of it
// and the Pokemon stays clear of the panel.
static void Widths(void)
{
    static const float Shapes[] = { 5.f / 3.f, 1.6f, 16.f / 9.f, 2.f, 19.5f / 9.f, 21.f / 9.f };
    for (float shape : Shapes)
        for (float size : { 1.f, 0.8f, 0.65f })
            for (int honey = 0; honey < 2; honey++)
                for (const Scene &s : Scenes(Langs[1]))
                {
                    UI::Design::SetPictureAspect(shape);
                    const float left = UI::Design::PictureLeft(), right = UI::Design::PictureRight(), scale = s.snap.field ? 1.f : size;
                    float edge = right, x0 = 1e9f, x1 = -1e9f;
                    const std::vector<Op> ops = Draw(s, honey, LearnClock(), scale);
                    for (const Op &o : ops) if (o.kind == Op::Slice && Plain(o) == "bl_panel") edge = ShapeOf(o).x0;
                    if (s.view.page != LearnPage::Done) CHECK(std::fabs(edge - (right - 880.f * scale)) < 1.f);
                    for (const Op &o : ops)
                    {
                        x0 = std::min(x0, o.b.x0); x1 = std::max(x1, o.b.x1);
                        if (o.kind != Op::Text) continue;
                        // In battle the result is where the battle's message flag is; outside it hangs on the picture's own edge.
                        CHECK(o.b.x0 >= left + (s.view.page == LearnPage::Done && !s.snap.field ? 0.f : 20.f) && o.b.x1 <= right - 20.f);
                        // The name, the level: whole, left of the panel.
                        if (s.snap.field && o.b.x0 < edge && o.b.y0 > 700.f && s.view.page == LearnPage::Choose) CHECK(o.b.x1 < edge - 20.f);
                    }
                    if (s.snap.field && s.view.page == LearnPage::Done)
                        for (const Op &o : ops)
                            if (o.kind == Op::Text && o.b.y0 < 200.f && o.s == s.view.mon) CHECK(o.b.x0 > left + 90.f && o.b.x0 < left + 200.f);
                    if (s.snap.field) CHECK(x0 <= left + 0.5f && x1 >= right - 0.5f);
                    // In battle the layer stays under 360 px: a wider one and the host dims the battle.
                    else if (s.view.page != LearnPage::Done) CHECK(Screens::MoveLearnBox(s.view.page, false, honey, scale).w < 360);
                }
    UI::Design::SetPictureAspect(16.f / 9.f);
}

// MoveLearnMenu.cpp with these looks on.
static void Page(void)
{
    using namespace Screens;
    for (int honey = 0; honey < 2; honey++)
        for (int field = 0; field < 2; field++)
        {
            MoveLearnMenu menu;
            LearnSnapshot s = Snap(Langs[0], field);
            s.uiStyle = honey ? UiStyle::Honeycomb : UiStyle::AlolaEdge;
            s.nowMs = 1000;
            s.stage = LearnStage::Ask;
            const auto step = [&](u32 keys = 0) { s.nowMs += 16; return menu.Update(s, keys); };
            for (int i = 0; i < 40 && menu.Page() == LearnPage::Hidden; i++) step();
            CHECK(menu.Page() == LearnPage::Choose && menu.Styled() && menu.PanelUp() && menu.Moving(s));
            for (int i = 0; i < 40; i++) step();
            CHECK(!menu.Moving(s));
            step(LearnKeys::Down);
            CHECK(menu.Cursor() == 1 && menu.Moving(s));
            step(LearnKeys::B);         // B goes to "Don't learn"
            CHECK(menu.Cursor() == LearnSkipRow && menu.Page() == LearnPage::Choose);
            for (int i = 0; i < 20; i++) step();
            CHECK(!menu.Moving(s));
            // A tap on the third move opens its check; one on the answer sends it.
            const auto tap = [&](float x, float y) { const UI::Rect r = UI::Design::SpotRect(x, y, 2.f, 2.f); return menu.Tap(r.x, r.y, s); };
            CHECK(tap(600.f, 500.f) == 0);
            const u32 a = tap(1300.f, 262.f + 2.f * 77.f + 33.f);
            CHECK(a == LearnKeys::A && menu.Cursor() == 2);
            step(a);
            CHECK(menu.Page() == LearnPage::Confirm && menu.Moving(s));
            CHECK(tap(1300.f, 295.f) == 0);
            step(LearnKeys::B);
            CHECK(menu.Page() == LearnPage::Choose && menu.Cursor() == 2);
            for (int i = 0; i < 20; i++) step();
            CHECK(!menu.Moving(s));     // back from the check: the panel doesn't slide in again
            step(LearnKeys::A);
            step(LearnKeys::A);
            CHECK(menu.Page() == LearnPage::Working && menu.PanelUp());
            // The game goes on: the result, with the names it had when it was sent.
            const std::string old = s.moves[2].name, fresh = s.newMove.name;
            s.moves[2] = s.newMove;
            s.stage = LearnStage::None;
            menu.ActionDone(true);
            CHECK(menu.Page() == LearnPage::Done);
            CHECK(!menu.PanelUp() && menu.Moving(s));
            const UI::Rect box = menu.Area();
            CHECK(field ? box.w == 400 && box.h == 240 : box.w < 360 && box.h < 80);
            for (int i = 0; i < 80; i++) step();
            CHECK(!menu.Moving(s));
            const std::vector<Op> ops = Ops([&](UI::Canvas &c) { menu.Draw(c, s); });
            CHECK(menu.Page() == LearnPage::Done && Has(ops, old) && Has(ops, fresh));
            // Menu Motion Off: no clock, no motion. The Current look: none of this.
            s.nowMs = 0;
            CHECK(!menu.Moving(s));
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
    CHECK(missing == 0 && s_slicesUsed.size() > 50);
    std::printf("  %d slices drawn, every PNG there\n", (int)s_slicesUsed.size());
}

int main(int argc, char **argv)
{
    const std::string dir = argc > 1 && argv[1][0] != '-' ? argv[1] : "../lang", art = argc > 2 && argv[2][0] != '-' ? argv[2] : "../art/ui";
    FILE *dump = nullptr;
    float aspect = 16.f / 9.f, scale = 1.f;
    for (int i = 1; i + 1 < argc; i++)
    {
        if (std::string(argv[i]) == "--dump") dump = std::fopen(argv[i + 1], "wb");
        if (std::string(argv[i]) == "--aspect") aspect = (float)std::atof(argv[i + 1]);
        if (std::string(argv[i]) == "--size") scale = (float)std::atof(argv[i + 1]);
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
                        const std::vector<Op> ops = Draw(s, honey, LearnClock(), scale);
                        if (dump)
                        {
                            std::vector<Op> all;
                            // The foe's plates are away while messages run.
                            if (!s.snap.field) for (int foe = 0; foe < (s.view.page == LearnPage::Done ? 1 : 2); foe++) for (const Op &o : Plates(honey, scale, foe, -1)) all.push_back(o);
                            all.insert(all.end(), ops.begin(), ops.end());
                            Dump(dump, name, all);
                            continue;
                        }
                        CHECK(!ops.empty());
                        LayoutOf(name, ops, s.view.page == LearnPage::Done);
                        screens++;
                    }
            }
        }
        { Settings st = GetSettings(); st.glyphs = GlyphFamily::ThreeDS; SetSettings(st); }
        if (dump) continue;
        UseSet(Langs[1]);
        Motion();
    }
    if (dump) { UI::Design::SetGameFont(false); std::fprintf(dump, "]\n"); std::fclose(dump); return 0; }
    UI::Design::SetGameFont(false);
    UseSet(Langs[0]);
    States();
    Page();
    UseSet(Langs[1]);
    for (float shape : PictureShapes) { UI::Design::SetPictureAspect(shape); Taps(1.f); }
    UI::Design::SetPictureAspect(16.f / 9.f);
    for (float size : { 1.f, 0.8f, 0.65f }) Taps(size);
    Widths();
    Files(art);
    std::printf("  layout: %d screens, %d problems; smallest text S %.0f: %s\n", screens, s_problems, s_smallest, s_smallestText.c_str());
    CHECK(s_problems == 0);
    UI::Design::SetGameFontSource(nullptr);
    UI::PublishGameAssets(nullptr);
    std::printf("move_learn_styled_test: %d checks, %d failed\n", checks, failures);
    return failures ? 1 : 0;
}
