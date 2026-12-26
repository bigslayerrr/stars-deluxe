// Host tests for the D / E battle screens (Screens/BattleHud.hpp, UI/Slices.hpp): the slice
// table matches the shipped PNGs; with the host drawing slices (flag 32) every screen records only
// slices it has, and without it the kit look (no slice ops); every screen's layout holds the
// longest texts in en / es / pt-BR / de / it in both looks and both fonts; the command and move
// pages route keys and taps as the mockups lay them out; and with ui_style = current (the
// default) nothing changes. The device test's four overlaps on the plates and move plates.
// Build and run: make -C tests.

#include "Screens/BattleHud.hpp"
#include "Screens/BattleMenu.hpp"
#include "Screens/BattleWire.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <set>
#include <string>
#include <vector>

#include "Settings.hpp"
#include "UI/GameAssets.hpp"
#include "UI/Record.hpp"
#include "UI/Slices.hpp"
#include "UI/Theme.hpp"

using namespace OneScreen;
using namespace OneScreen::Screens;
namespace SD = OneScreen::UI::StyleD;

static int s_failures = 0;

#define CHECK(cond) \
    do { if (!(cond)) { std::printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); s_failures++; } } while (0)

static const UI::Rect Screen = { 0, 0, 400, 240 };
static bool Inside(const UI::Rect &r, const UI::Rect &area)
{
    return r.x >= area.x && r.y >= area.y && r.Right() <= area.Right() && r.Bottom() <= area.Bottom();
}
static bool Overlap(const UI::Rect &a, const UI::Rect &b)
{
    return a.x < b.Right() && b.x < a.Right() && a.y < b.Bottom() && b.y < a.Bottom();
}

// --- The slice table and the PNGs it was made from ---

static void TestTable(void)
{
    CHECK(UI::Slices::Count() > 2000);    // every slice of the looks (Includes/UI/SliceTable.inc)
    std::string last;
    for (int i = 0; i < UI::Slices::Count(); i++)
    {
        const UI::Slices::Info &s = UI::Slices::At(i);
        CHECK(last < s.name);   // sorted (Find is a binary search)
        last = s.name;
        CHECK(UI::Slices::Find(s.name) == &s);
        CHECK(s.pngW > 0 && s.pngH > 0 && s.shapeW > 0 && s.shapeH > 0);
        const std::string a = std::string("../art/ui/battle-d/") + s.name + ".png";
        const std::string b = std::string("../art/ui/common-d/") + s.name + ".png";
        const std::string e = std::string("../art/ui/battle-e/") + s.name + ".png";
        FILE *f = std::fopen(a.c_str(), "rb");
        if (f == nullptr) f = std::fopen(b.c_str(), "rb");
        if (f == nullptr) f = std::fopen(e.c_str(), "rb");
        for (const char *menu : { "menu-d", "menu-e" })
            if (f == nullptr) f = std::fopen((std::string("../art/ui/") + menu + "/" + s.name + ".png").c_str(), "rb");
        CHECK(f != nullptr);
        if (f == nullptr) { std::printf("  no PNG for %s\n", s.name); continue; }
        // The PNG's own size is the table's.
        unsigned char head[24] = {};
        const size_t n = std::fread(head, 1, sizeof(head), f);
        std::fclose(f);
        const u32 w = (u32)head[16] << 24 | (u32)head[17] << 16 | (u32)head[18] << 8 | head[19];
        const u32 h = (u32)head[20] << 24 | (u32)head[21] << 16 | (u32)head[22] << 8 | head[23];
        CHECK(n == sizeof(head) && w == (u32)s.pngW && h == (u32)s.pngH);
    }
    CHECK(UI::Slices::Find("opt_switch_470x112") != nullptr && UI::Slices::Find("no_such_slice") == nullptr);
}

// --- Recording: slice ops only for slices it has; none without the host's flag ---

struct Recorded
{
    std::vector<std::string> slices;
    std::vector<int> sliceW;    // each slice's width as recorded (eighths of a screen px)
    int ops = 0;
    float clipX = 0.f, clipW = 0.f;   // the last clip's sides
};

template <typename Draw>
static Recorded Record(Draw draw)
{
    using namespace OneScreen::UI;
    Recorded out;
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
    draw(canvas);
    const Record::Slot &s = block.slot[slot];
    for (u32 at = 0; at + 4 <= s.used;)
    {
        const u8 op = s.data[at];
        const u32 size = (u32)s.data[at + 1] * 4;
        if (size < 4 || at + size > s.used) break;
        out.ops++;
        if (op == Record::OpClip)
        {
            std::int16_t v[4];
            std::memcpy(v, s.data + at + 4, 8);
            out.clipX = v[0] / 8.f; out.clipW = v[2] / 8.f;
        }
        if (op == Record::OpSlice)
        {
            const u8 n = s.data[at + 3];
            CHECK(20u + n <= size);
            out.slices.push_back(std::string((const char *)s.data + at + 20, n));
            std::int16_t w;
            std::memcpy(&w, s.data + at + 8, 2);
            out.sliceW.push_back(w);
        }
        at += size;
    }
    Record::Hide(&owner);
    return out;
}

static Hud::Clock AtRest(void) { return Hud::Clock(); }

static void DrawAll(UI::Canvas &canvas, SD::Look look, int type)
{
    Hud::SwitchLabels sl;
    sl.plate[0] = "Switch Pok\xC3\xA9mon"; sl.plate[1] = "Keep Battling"; sl.choose = "Choose";
    Hud::DrawSwitchPlates(canvas, sl, look, 0, AtRest());
    std::vector<SD::Run> lines[2] = { { SD::Run{ "Hau is about to send in ", false }, SD::Run{ "Pikipek", true } },
                                      { SD::Run{ "Will you switch your Pok\xC3\xA9mon?", false } } };
    Hud::DrawSwitchFlag(canvas, Hud::LayoutFlag(lines, 2, look), look, AtRest());
    Hud::DrawFlag(canvas, Hud::LayoutFlag(lines, 1, look), look);
    Hud::DrawCommands(canvas, Hud::CommandTr(), look, 0, AtRest());
    Hud::MovePlate moves[4];
    for (int i = 0; i < 4; i++)
    {
        moves[i].name = "Tackle";
        moves[i].type = (u8)((type + i) % 18);
        moves[i].category = (u8)(i % 3);
        moves[i].effect = (u8)(i % 4);
        moves[i].pp = 10; moves[i].maxPp = 35;
    }
    Hud::DrawMoves(canvas, moves, 4, Hud::MoveTr(), look, 1, AtRest(), 5.f);
    Hud::TargetHex hex[4];
    for (int i = 0; i < 4; i++)
    {
        hex[i].name = "Rockruff"; hex[i].present = true; hex[i].selectable = i != 2; hex[i].foe = i < 2;
        hex[i].hp = (u16)(10 * i); hex[i].maxHp = 40;
    }
    Hud::DrawTargets(canvas, hex, look, 1, AtRest(), "Target", "Back");
    Hud::HpPlate p;
    p.name = "Crabominable"; p.level = 100; p.gender = 1; p.hp = 9; p.maxHp = 40; p.exp = 500;
    const Hud::Ball rail[6] = { Hud::Ball::Ok, Hud::Ball::Status, Hud::Ball::Fainted, Hud::Ball::Ok, Hud::Ball::Empty, Hud::Ball::Empty };
    Hud::DrawFoePlate(canvas, p, look, rail, 6);
    Hud::DrawPlayerPlate(canvas, p, look, rail, 6);
}

static void TestRecording(void)
{
    UI::Record::BlockForTest().hostFlags = UI::Record::HostDraws | UI::Record::HostSlices;
    CHECK(UI::Record::HostDrawsSlices());
    std::set<std::string> seen;
    for (int type = 0; type < 18; type += 4)
    {
        const Recorded r = Record([&](UI::Canvas &c) { DrawAll(c, SD::Look::D, type); });
        for (const std::string &name : r.slices)
        {
            if (UI::Slices::Find(name.c_str()) == nullptr) std::printf("  unknown slice %s\n", name.c_str());
            CHECK(UI::Slices::Find(name.c_str()) != nullptr);
            seen.insert(name);
        }
    }
    for (const char *want : { "opt_switch_470x112_sel", "opt_keep_470x112", "flag2_tile_60x124", "flag_tile_60x82",
                              "disc_white_96", "chip_44", "button_A_31", "cmd_fight_330x232_sel", "cmd_run_282x96",
                              "move_fire_416x76", "typepill_water_21", "cat_spec_28", "target_foe_380x128",
                              "target_ally_380x128", "hp_foe_470x64", "hp_player_520x104", "rail_foe_240x36", "ball_fnt_30" })
    {
        if (seen.count(want) == 0) std::printf("  slice %s never drawn\n", want);
        CHECK(seen.count(want) == 1);
    }
    // D without the host's flag: the kit look (no slice ops at all).
    const Recorded e = Record([&](UI::Canvas &c) { DrawAll(c, SD::Look::E, 0); });
    // E without the slices flag: its plates, flag and buttons are kit-drawn; it shares only the
    // common parts (chips, button faces, gauge fills, party balls, icon discs). With it, E draws
    // the Honeycomb pack (hc_*).
    bool shapes = false;
    for (const std::string &n : e.slices)
        for (const char *prefix : { "opt_", "cmd_", "move_", "flag", "target_", "hp_", "rail_", "typepill_", "cat_" })
            if (n.compare(0, std::strlen(prefix), prefix) == 0) { shapes = true; std::printf("  E drew %s\n", n.c_str()); }
    CHECK(!shapes && e.ops > 0);
    UI::Record::BlockForTest().hostFlags = UI::Record::HostDraws;
    CHECK(!UI::Record::HostDrawsSlices());
    const Recorded d = Record([&](UI::Canvas &c) { DrawAll(c, SD::Look::D, 0); });
    CHECK(d.slices.empty() && d.ops > 0);
    UI::Record::BlockForTest().hostFlags = 0;
}

// --- Layouts: longest texts, 5 languages, both looks, both fonts ---

struct LangTexts { const char *code, *cmd[4], *effect[4], *info, *back, *which; };
static const LangTexts Langs[] = {
    { "en", { "FIGHT", "BAG", "POK\xC3\x89MON", "RUN" }, { "No effect", "Effective", "Super effective", "Not very effective" },
      "Move info", "Back", "Use {move} on which Pok\xC3\xA9mon?" },
    { "es", { "LUCHAR", "MOCHILA", "POK\xC3\x89MON", "HUIR" }, { "No afecta", "Efectivo", "Muy eficaz", "Poco eficaz" },
      "Info. movim.", "Atr\xC3\xA1s", "\xC2\xBF" "Contra qui\xC3\xA9n usar {move}?" },
    { "pt-BR", { "LUTAR", "BOLSA", "POK\xC3\x89MON", "FUGIR" }, { "Sem efeito", "Efetivo", "Supereficaz", "Pouco eficaz" },
      "Info. golpe", "Voltar", "Usar {move} em qual Pok\xC3\xA9mon?" },
    { "de", { "KAMPF", "BEUTEL", "POK\xC3\x89MON", "FLUCHT" }, { "Keine Wirkung", "Effektiv", "Sehr effektiv", "Wenig effektiv" },
      "Attacken-Info", "Zur\xC3\xBC" "ck", "{move} auf welches Pok\xC3\xA9mon?" },
    { "it", { "LOTTA", "BORSA", "POK\xC3\x89MON", "FUGA" }, { "Nessun effetto", "Efficace", "Superefficace", "Poco efficace" },
      "Info mossa", "Indietro", "Usare {move} su quale Pok\xC3\xA9mon?" },
};

// The longest move names (16 characters, the game's limit) and Pokémon names (12).
static const char *const LongMoves[] = { "Parabolic Charge", "Draining Kiss", "WWWWWWWWWWWWWWWW", "Fl\xC3\xBCgelschlag" };
static const char *const LongNames[] = { "Crabominable", "Fletchinder", "WWWWWWWWWWWW" };

// A synthetic wide game font (every glyph 14 px), so "both fonts" covers a wider one than the system's.
static void Put16(std::vector<u8> &b, size_t at, u32 v) { if (b.size() < at + 2) b.resize(at + 2); b[at] = (u8)v; b[at + 1] = (u8)(v >> 8); }
static void Put32(std::vector<u8> &b, size_t at, u32 v) { Put16(b, at, v & 0xFFFF); Put16(b, at + 2, v >> 16); }
static void PutStr(std::vector<u8> &b, size_t at, const char *s) { for (size_t i = 0; s[i]; i++) { if (b.size() <= at + i) b.resize(at + i + 1); b[at + i] = (u8)s[i]; } }

// One scan CMAP: code points 0x20..0x7E and the Latin-1 letters, glyph = order in the list.
static std::vector<u16> FontCodes(void)
{
    std::vector<u16> codes;
    for (u16 c = 0x20; c <= 0x7E; c++) codes.push_back(c);
    for (u16 c = 0xC0; c <= 0xFF; c++) codes.push_back(c);
    codes.push_back(0xBF);   // Â¿
    codes.push_back(0xA1);   // Â¡
    return codes;
}

static std::vector<u8> MakeWideFont(void)
{
    const std::vector<u16> codes = FontCodes();
    const u8 cellW = 8, cellH = 10;
    const u16 cols = 16, rows = (u16)((codes.size() + 15) / 16);
    const u32 glyphs = (u32)cols * rows;
    std::vector<u8> b(0x80, 0);
    const u32 sheetW = ((cellW + 1) * cols + 7) / 8 * 8, sheetH = (1 + rows * (cellH + 1) + 7) / 8 * 8;
    const u32 sheetSize = sheetW * sheetH / 2;
    PutStr(b, 0, "FFNT"); Put16(b, 4, 0xFEFF); Put16(b, 6, 0x14); Put32(b, 8, 0x04000000); Put16(b, 0x10, 4);
    PutStr(b, 0x14, "FINF"); Put32(b, 0x18, 0x20);
    b[0x1C] = 1; b[0x1D] = cellH; b[0x1E] = cellW; b[0x1F] = (u8)(cellH - 1);
    Put16(b, 0x20, cellH + 2); Put16(b, 0x22, 0);
    b[0x24] = 0; b[0x25] = cellW; b[0x26] = (u8)(cellW + 1); b[0x27] = 1;
    PutStr(b, 0x34, "TGLP"); Put32(b, 0x38, 0x20); Put32(b, 0x28, 0x3C);
    b[0x3C] = cellW; b[0x3D] = cellH; b[0x3E] = 1; b[0x3F] = cellW;
    Put32(b, 0x40, sheetSize); Put16(b, 0x44, (u32)(cellH - 1)); Put16(b, 0x46, 0 /* A4? set below */);
    Put16(b, 0x48, cols); Put16(b, 0x4A, rows); Put16(b, 0x4C, sheetW); Put16(b, 0x4E, sheetH); Put32(b, 0x50, 0x80);
    Put16(b, 0x46, UI::SheetFormatA4);
    // Every glyph a solid block (its look doesn't matter here, only its advance).
    b.resize(0x80 + sheetSize, 0xFF);
    const size_t cwdh = b.size();
    PutStr(b, cwdh, "CWDH"); Put32(b, cwdh + 4, 0x10 + glyphs * 3); Put16(b, cwdh + 8, 0); Put16(b, cwdh + 10, glyphs - 1);
    Put32(b, cwdh + 12, 0);
    b.resize(cwdh + 16);
    for (u32 g = 0; g < glyphs; g++) { b.push_back(0); b.push_back(6); b.push_back(7); }
    b.resize((b.size() + 3) / 4 * 4);
    Put32(b, 0x2C, (u32)cwdh + 8);
    const size_t scan = b.size();
    PutStr(b, scan, "CMAP"); Put32(b, scan + 4, 0x18 + (u32)codes.size() * 4);
    Put16(b, scan + 8, 0); Put16(b, scan + 10, 0xFFFF); Put16(b, scan + 12, 2); Put32(b, scan + 16, 0);
    Put16(b, scan + 20, (u32)codes.size());
    for (size_t k = 0; k < codes.size(); k++) { Put16(b, scan + 22 + k * 4, codes[k]); Put16(b, scan + 24 + k * 4, (u32)k); }
    b.resize(scan + 0x18 + codes.size() * 4);
    Put32(b, 0x30, (u32)scan + 8);
    Put32(b, 0x0C, (u32)b.size());
    return b;
}

// --- Routing: off by default, only the switch question, answers with the game's buttons ---

static void CheckScreens(SD::Look look, const LangTexts &lang)
{
    // Command buttons: every label at a readable size (the host shrinks to fit; never below 60 %).
    static const float nominal[4] = { 66.f, 40.f, 36.f, 36.f };
    for (int i = 0; i < 4; i++)
    {
        const float s = Hud::CommandLabelSize(i, lang.cmd[i]);
        if (s < nominal[i] * 0.6f) std::printf("  %s command %d \"%s\": S %.1f\n", lang.code, i, lang.cmd[i], s);
        CHECK(s >= nominal[i] * 0.6f && s <= nominal[i]);
    }
    // Move names: 32 nominal, shrunk to the plate, never below 18 (past that the host squeezes).
    for (const char *m : LongMoves)
    {
        const float s = Hud::MoveNameSize(m);
        CHECK(s >= 18.f && s <= 32.f);
    }
    CHECK(Hud::MoveNameSize("Tackle") == 32.f);
    // Chips: the move page's two hints stay on screen, apart, inside the page's area.
    Hud::MoveLabels ml;
    ml.info = lang.info; ml.back = lang.back;
    float ix = 0.f, bx = 0.f;
    Hud::MoveHintsX(ml, ix, bx);
    const UI::Rect moves = Hud::MovesBox();
    if (!(ix + Hud::ChipW(lang.info) + 12.f <= bx + 0.5f && bx + Hud::ChipW(lang.back) <= 1890.5f && UI::Slices::SX(ix) >= moves.x))
        std::printf("  %s hints: L chip %.0f + %.0f, B chip %.0f + %.0f\n", lang.code, ix, Hud::ChipW(lang.info), bx, Hud::ChipW(lang.back));
    CHECK(ix + Hud::ChipW(lang.info) + 12.f <= bx + 0.5f && bx + Hud::ChipW(lang.back) <= 1890.5f);
    CHECK(UI::Slices::SX(ix) >= moves.x);
    // The flags: the target question with the longest move name, one line.
    std::string which = lang.which;
    which.replace(which.find("{move}"), 6, LongMoves[0]);
    std::vector<SD::Run> one[2] = { { SD::Run{ which, false } }, {} };
    const Hud::Flag f = Hud::LayoutFlag(one, 1, look);
    CHECK(f.fits && Inside(Hud::FlagBox(f, look), Screen));
    (void)lang.effect;
    (void)look;
}

static void TestLayouts(void)
{
    static UI::GameAssets assets;
    const std::vector<u8> file = MakeWideFont();
    std::string error;
    const bool loaded = assets.font.Load([&file](u32 at, void *dst, u32 n) {
        if ((size_t)at + n > file.size()) return false;
        std::memcpy(dst, &file[at], n);
        return true;
    }, (u32)file.size(), error);
    CHECK(loaded);
    // Every page's area on screen, and each clear of the player's HP plate (bottom left).
    for (const UI::Rect &r : { Hud::CommandBox(), Hud::MovesBox(), Hud::TargetBox(), Hud::SwitchPlatesBox(),
                               Hud::FoePlateBox(true), Hud::FoePlateBox(false), Hud::PlayerPlateBox() })
        CHECK(Inside(r, Screen) && r.w > 0 && r.h > 0);
    for (const UI::Rect &r : { Hud::CommandBox(), Hud::MovesBox(), Hud::SwitchPlatesBox() })
        CHECK(!Overlap(r, Hud::PlayerPlateBox()) && !Overlap(r, Hud::FoePlateBox(true)));
    for (int font = 0; font < 2; font++)
    {
        UI::PublishGameAssets(font == 1 && loaded ? &assets : nullptr);
        CHECK(UI::Theme::UsingGameFont() == (font == 1 && loaded));
        for (SD::Look look : { SD::Look::D, SD::Look::E })
            for (const LangTexts &lang : Langs)
                CheckScreens(look, lang);
        // HP plates and target hexes with the longest names draw in both looks without trouble.
        for (SD::Look look : { SD::Look::D, SD::Look::E })
            for (const char *name : LongNames)
            {
                std::vector<u8> pixels(400 * 240 * 3, 0);
                UI::Surface surface{ pixels.data(), 3, 400 * 3, UI::PixelFormat::BGR8, 400, 240 };
                UI::Canvas canvas(surface);
                Hud::HpPlate p;
                p.name = name; p.level = 100; p.hp = 999; p.maxHp = 999; p.exp = 1000;
                Hud::DrawFoePlate(canvas, p, look, nullptr, 0);
                Hud::DrawPlayerPlate(canvas, p, look, nullptr, 0);
                Hud::TargetHex hex[4];
                for (int i = 0; i < 4; i++) { hex[i].name = name; hex[i].present = hex[i].selectable = true; hex[i].foe = i < 2; }
                Hud::DrawTargets(canvas, hex, look, 0, AtRest(), "Bersaglio", "Indietro");
                bool ink = false;
                for (u8 v : pixels) ink = ink || v != 0;
                CHECK(ink);
            }
    }
    UI::PublishGameAssets(nullptr);
}

// --- Routing: D / E keys and taps; ui_style = current keeps the stock pages ---

static BattleSnapshot CommandSnap(UiStyle style)
{
    BattleSnapshot snap;
    snap.inBattle = true;
    snap.menu = GameMenu::Command;
    snap.activeName = "Torracat";
    snap.uiStyle = style;
    snap.nowMs = 1000;
    return snap;
}

static BattleSnapshot MovesSnap(UiStyle style)
{
    BattleSnapshot snap = CommandSnap(style);
    snap.menu = GameMenu::Moves;
    const u16 moves[4] = { 10, 424, 24, 122 };
    const u8 pp[4] = { 35, 15, 30, 30 }, maxPp[4] = { 35, 15, 30, 30 };
    const u8 type[4] = { 0, 9, 1, 7 }, effect[4] = { 1, 1, 2, 0 };
    snap.moveCount = BuildMoveRows(snap.moves, moves, pp, maxPp, type, effect, 4);
    const char *names[4] = { "Scratch", "Fire Fang", "Double Kick", "Lick" };
    for (u8 i = 0; i < snap.moveCount; i++) { snap.moves[i].name = names[i]; snap.moves[i].category = 1; }
    return snap;
}

static void Settle(BattleMenu &menu, BattleSnapshot &snap, u32 frames)
{
    for (u32 i = 0; i < frames; i++) { snap.nowMs += 16; menu.Update(snap, 0); }
}

static void TestRouting(void)
{
    CHECK(Settings{}.uiStyle == UiStyle::AlolaEdge);   // d: testers' default (19 Dec)
    UI::Record::BlockForTest().hostFlags = UI::Record::HostDraws | UI::Record::HostSlices;
    // Gate off (ui_style current): the stock pages, areas, radius and keys.
    {
        BattleMenu stock, styled;
        BattleSnapshot a = CommandSnap(UiStyle::Current), b = CommandSnap(UiStyle::AlolaEdge);
        Settle(stock, a, BattleMenu::CommandSettleFrames + 2);
        Settle(styled, b, BattleMenu::CommandSettleFrames + 2);
        CHECK(stock.ViewPage() == BattlePage::Command && styled.ViewPage() == BattlePage::Command);
        CHECK(!stock.StyledPage() && styled.StyledPage());
        const UI::Rect sa = stock.Area(), sb = styled.Area(), box = Hud::CommandBox();
        CHECK(!(sa.x == box.x && sa.y == box.y && sa.w == box.w && sa.h == box.h));
        CHECK(sb.x == box.x && sb.y == box.y && sb.w == box.w && sb.h == box.h && styled.Radius() == 0);
        CHECK(stock.TapStyled(300, 200, a) == 0);
        CHECK(stock.FlagArea(a).w == 0 && stock.FlagKey(a).empty());
        CHECK(stock.DrawKey(a).find("|style") == std::string::npos);
    }
    // D: POKeMON above FIGHT, BAG below, RUN at the lower left.
    {
        BattleMenu menu;
        BattleSnapshot snap = CommandSnap(UiStyle::AlolaEdge);
        Settle(menu, snap, BattleMenu::CommandSettleFrames + 2);
        CHECK(menu.Cursor() == (u8)BattleCommand::Fight);
        menu.Update(snap, BattleKeys::DUp);
        CHECK(menu.Cursor() == (u8)BattleCommand::Pokemon);
        menu.Update(snap, BattleKeys::DDown);
        menu.Update(snap, BattleKeys::DDown);
        CHECK(menu.Cursor() == (u8)BattleCommand::Bag);
        menu.Update(snap, BattleKeys::DLeft);
        CHECK(menu.Cursor() == (u8)BattleCommand::Run);
        menu.Update(snap, BattleKeys::DRight);
        CHECK(menu.Cursor() == (u8)BattleCommand::Fight);
        // The motion clock: a cursor move restarts the glide; the page is moving then.
        snap.nowMs += 16;
        menu.Update(snap, BattleKeys::DUp);
        snap.nowMs += 16;
        menu.Update(snap, 0);
        CHECK(menu.Moving(snap) && menu.DrawKey(snap).find("|t") != std::string::npos);
        Settle(menu, snap, 100);
        CHECK(!menu.Moving(snap));
        // Taps: FIGHT's centre (330 x 232 at 1540, 570 in 1080p) picks it and presses A.
        const s32 fx = (s32)((1540 + 165) / 4.5f - 40.f / 3.f), fy = (s32)((570 + 116) / 4.5f);
        CHECK(menu.TapStyled(fx, fy, snap) == BattleKeys::A && menu.Cursor() == (u8)BattleCommand::Fight);
        CHECK(menu.TapStyled(5, 5, snap) == 0);
        // Reduced motion is part of the drawn state.
        BattleSnapshot reduced = snap;
        reduced.reducedMotion = true;
        CHECK(menu.DrawKey(reduced) != menu.DrawKey(snap));
    }
    // The move page: one column (Up / Down walk it; Left / Right stay), taps on the plates.
    {
        BattleMenu menu;
        BattleSnapshot cmd = CommandSnap(UiStyle::AlolaEdge);
        Settle(menu, cmd, BattleMenu::CommandSettleFrames + 2);
        BattleSnapshot moves = MovesSnap(UiStyle::AlolaEdge);
        moves.nowMs = cmd.nowMs;
        Settle(menu, moves, 4);
        CHECK(menu.ViewPage() == BattlePage::Moves && menu.StyledPage());
        const UI::Rect box = Hud::MovesBox(), a = menu.Area();
        CHECK(a.x == box.x && a.y == box.y && a.w == box.w && a.h == box.h);
        const u8 start = menu.Cursor();
        menu.Update(moves, BattleKeys::DRight);
        CHECK(menu.Cursor() == start);
        menu.Update(moves, BattleKeys::DDown);
        CHECK(menu.Cursor() == (u8)((start + 1) % 4));
        const s32 px = (s32)((1504 + 208) / 4.5f - 40.f / 3.f), py = (s32)((834 + 38) / 4.5f);   // the third plate
        CHECK(menu.TapStyled(px, py, moves) == BattleKeys::A && menu.Cursor() == 2);
        // A Mega / Z button on the page: still the D / E page, with their own button (21 Dec).
        moves.power = BattlePower::Mega;
        Settle(menu, moves, 2);
        CHECK(menu.StyledPage());
    }
    // No host, or an app from before the slices (0.1.0-beta.39): never the D / E pages (they are display-resolution art).
    for (u32 flags : { 0u, (u32)UI::Record::HostDraws })
    {
        UI::Record::BlockForTest().hostFlags = flags;
        BattleMenu menu;
        BattleSnapshot snap = CommandSnap(UiStyle::AlolaEdge);
        Settle(menu, snap, BattleMenu::CommandSettleFrames + 2);
        CHECK(!menu.StyledPage() && menu.TapStyled(300, 150, snap) == 0);
    }
    UI::Record::BlockForTest().hostFlags = 0;
}

// --- Motion (BUILD-SPEC §2): the switch prompt's times ---

static void TestMotion(void)
{
    Hud::Clock c;
    c.shown = 0.1f;
    CHECK(Hud::SwitchPromptMoving(c));
    c.shown = 2.f;
    CHECK(!Hud::SwitchPromptMoving(c));
    c.press = 0.2f;
    CHECK(Hud::SwitchPromptMoving(c));
    c.press = 1.f;
    CHECK(!Hud::SwitchPromptMoving(c));
    CHECK(Hud::K(0.1f, 0.2f, 0.45f, Hud::OutCubic) == 0.f && Hud::K(0.7f, 0.2f, 0.45f, Hud::OutCubic) == 1.f);
    CHECK(Hud::Envelope(0.f) == 0.f && Hud::Envelope(0.1f) == 1.f && Hud::Envelope(0.3f) == 0.f);
    c = Hud::Clock();
    c.cursor = 0.f; c.from = 0;
    CHECK(Hud::SelWeight(c, 1, 1) < 0.1f && Hud::SelWeight(c, 0, 1) > 0.9f);
    c.cursor = 1.f;
    CHECK(Hud::SelWeight(c, 1, 1) == 1.f && Hud::SelWeight(c, 0, 1) == 0.f);
}

// --- The game's data fed to the screens (Screens/BattleWire.hpp), with stand-in data ---

static Wire::PlateData MakePlate(u32 record, const char *name, u16 hp, u16 maxHp, u16 icon = 0)
{
    Wire::PlateData p;
    p.valid = true;
    p.record = record;
    p.name = name;
    p.hp = hp;
    p.maxHp = maxHp;
    p.icon = icon;
    p.level = 50;
    return p;
}

static std::string Joined(const std::vector<SD::Run> &runs, bool names)
{
    std::string out;
    for (const SD::Run &r : runs)
        if (r.name == names) out += (out.empty() ? "" : "|") + r.text;
    return out;
}

static void TestTargetWiring(void)
{
    // A double battle's four plates, as BattleScreen reads them (records are the battle's addresses).
    Wire::PlateData plates[Wire::Plates] = { MakePlate(0x1000, "Hobbes", 120, 150, 11), MakePlate(0x2000, "Incineroar", 80, 160, 12),
                                             MakePlate(0x3000, "Araquanid", 40, 140, 13), MakePlate(0x4000, "Carbink", 10, 100, 14) };
    // Slot -> record is the game's own mapping (TargetRecord): slot 0 client 1 record 1, slot 1 client 1
    // record 0, slot 2 client 0 record 0, slot 3 client 0 record 1. Each hex reads the plate of its record.
    const BattleTargetRef r0 = TargetRecord(BattleKind::Trainer, 0), r2 = TargetRecord(BattleKind::Trainer, 2);
    CHECK(r0.client == 1 && r0.record == 1 && r2.client == 0 && r2.record == 0);
    const u32 slotRecord[4] = { 0x4000, 0x2000, 0x1000, 0x3000 };
    const int wantPlate[4] = { 3, 1, 0, 2 };
    for (int i = 0; i < 4; i++)
    {
        const Wire::TargetVitals v = Wire::TargetFromPlates(plates, slotRecord[i], 1, 1);
        CHECK(v.plate == wantPlate[i]);
        CHECK(v.hp == plates[wantPlate[i]].hp && v.maxHp == plates[wantPlate[i]].maxHp && v.icon == plates[wantPlate[i]].icon);
    }
    // No plate up for the record (stepped aside, or none for it): the record's own HP, no icon.
    plates[3].valid = false;
    Wire::TargetVitals v = Wire::TargetFromPlates(plates, 0x4000, 33, 90);
    CHECK(v.plate == -1 && v.hp == 33 && v.maxHp == 90 && v.icon == 0);
    // Unknown: no record, or a record whose HP doesn't check out: no gauge (the fallback).
    v = Wire::TargetFromPlates(plates, 0, 33, 90);
    CHECK(v.hp == 0 && v.maxHp == 0 && v.icon == 0 && v.plate == -1);
    v = Wire::TargetFromPlates(plates, 0x9999, 91, 90);
    CHECK(v.maxHp == 0);
    CHECK(Wire::PlateForRecord(plates, 0) == -1 && Wire::PlateForRecord(plates, 0x3000) == 2);
    // A plate whose shown HP is past its max (a new Pokemon before the drain state resets): clamped.
    plates[1].hp = 200;
    v = Wire::TargetFromPlates(plates, 0x2000, 1, 1);
    CHECK(v.hp == 160 && v.maxHp == 160);
    // The hexes: slot 0 the foe on the left unless the device check flips it.
    float x0, y0, x1, y1;
    Hud::TargetHexAt(0, x0, y0);
    Hud::TargetHexAt(1, x1, y1);
    CHECK(!Hud::TargetFoesMirrored && x0 < x1 && y0 == y1);
    // Hex -> draw: the gauge only when the record is known.
    UI::Record::BlockForTest().hostFlags = UI::Record::HostDraws | UI::Record::HostSlices;
    Hud::TargetHex hex[4];
    for (int i = 0; i < 4; i++) { hex[i].name = "Carbink"; hex[i].present = true; hex[i].selectable = true; hex[i].foe = i < 2; }
    const Recorded bare = Record([&](UI::Canvas &c) { Hud::DrawTargets(c, hex, SD::Look::D, 0, AtRest(), "Target", "Back"); });
    hex[0].hp = 10; hex[0].maxHp = 100;
    const Recorded fed = Record([&](UI::Canvas &c) { Hud::DrawTargets(c, hex, SD::Look::D, 0, AtRest(), "Target", "Back"); });
    int fills = 0;
    for (const std::string &n : fed.slices) fills += n.compare(0, 7, "hpfill_") == 0;
    for (const std::string &n : bare.slices) CHECK(n.compare(0, 7, "hpfill_") != 0);
    CHECK(fills >= 1 && fed.ops > bare.ops);
    UI::Record::BlockForTest().hostFlags = 0;
}

// Extreme content: HP 1 of a big maximum (Blissey's 714, 999) keeps a visible fill on every HP bar these
// screens draw with slices (D's gauges and target hexes, E's gauges and party gems): 2 px at 1080p, which
// the recorder keeps as 2 x 400 / 1920 x 8 = 3.3 eighths (each edge rounded: at least 3). It was 316 x
// 1 / 999 = 0.3 px (1 eighth), an empty bar beside "1/999" like a fainted one's. 0 HP: no fill at all.
static void TestHpSliver(void)
{
    UI::Record::BlockForTest().hostFlags = UI::Record::HostDraws | UI::Record::HostSlices;
    for (u16 hp : { (u16)1, (u16)0 })
        for (SD::Look look : { SD::Look::D, SD::Look::E })
        {
            Hud::HpPlate p;
            p.name = "Blissey"; p.level = 100; p.hp = hp; p.maxHp = 999;
            Hud::Ball rail[6];
            Hud::PartyGem gems[6];
            for (int i = 0; i < 6; i++) { rail[i] = hp ? Hud::Ball::Ok : Hud::Ball::Fainted; gems[i].present = true; gems[i].hp = hp; gems[i].maxHp = 999; }
            Hud::TargetHex hex[4];
            for (int i = 0; i < 4; i++)
            {
                hex[i].name = "Blissey"; hex[i].present = hex[i].selectable = true; hex[i].foe = i < 2;
                hex[i].hp = hp; hex[i].maxHp = 999;
            }
            const Recorded r = Record([&](UI::Canvas &c) {
                Hud::DrawFoePlate(c, p, look, nullptr, 0);
                Hud::DrawPlayerPlate(c, p, look, rail, 6, 1.f, nullptr, gems);
                Hud::DrawDoublesPlate(c, p, look, false, 0, rail, 6, 1.f, nullptr, gems);
                Hud::DrawTargets(c, hex, look, 0, AtRest(), "Target", "Back");
            });
            CHECK(r.slices.size() == r.sliceW.size());
            int fills = 0, gemFills = 0;
            for (size_t i = 0; i < r.slices.size() && i < r.sliceW.size(); i++)
            {
                if (r.slices[i].compare(0, 7, "hpfill_") != 0) continue;
                fills++;
                gemFills += r.slices[i].compare(0, 12, "hpfill_flat_") == 0;
                CHECK(r.sliceW[i] >= 3);
            }
            if (hp == 0) CHECK(fills == 0);
            // D: foe, player and doubles gauges and four hexes; E: the gauges and six gems twice (singles, doubles).
            else if (look == SD::Look::D) CHECK(fills >= 3 + 4);
            else CHECK(fills - gemFills >= 3 && gemFills == 12);
        }
    UI::Record::BlockForTest().hostFlags = 0;
}

static void TestTargetGate(void)
{
    // ui_style = current: the target page's drawn state ignores the hexes' HP and icon (they are
    // filled only for D / E); with D it redraws when they change.
    UI::Record::BlockForTest().hostFlags = UI::Record::HostDraws | UI::Record::HostSlices;
    for (UiStyle style : { UiStyle::Current, UiStyle::AlolaEdge })
    {
        BattleSnapshot snap = MovesSnap(style);
        BattleMenu menu;
        Settle(menu, snap, BattleMenu::MovesSettleFrames + 2);
        snap.menu = GameMenu::Target;
        snap.targets[0] = TargetSlot{ "Incineroar", true, true, false };
        snap.targets[1] = TargetSlot{ "Carbink", true, true, false };
        Settle(menu, snap, 3);
        CHECK(menu.ViewPage() == BattlePage::Target);
        Settle(menu, snap, 200);   // at rest
        const std::string before = menu.DrawKey(snap);
        snap.targets[1].hp = 5; snap.targets[1].maxHp = 50; snap.targets[1].icon = 7;
        const std::string after = menu.DrawKey(snap);
        CHECK(style == UiStyle::Current ? before == after : before != after);
        CHECK(style == UiStyle::Current ? !menu.StyledPage() : menu.StyledPage());
    }
    UI::Record::BlockForTest().hostFlags = 0;
}

static void TestPlateWiring(void)
{
    // Which drawing: ui_style = current keeps the stock (or minimal) plates.
    CHECK(Wire::PlateDrawFor(false, false, false) == Wire::PlateDraw::Stock);
    CHECK(Wire::PlateDrawFor(false, false, true) == Wire::PlateDraw::Stock);
    CHECK(Wire::PlateDrawFor(false, true, false) == Wire::PlateDraw::Minimal);
    CHECK(Wire::PlateDrawFor(true, true, true) == Wire::PlateDraw::Minimal);
    CHECK(Wire::PlateDrawFor(true, false, false) == Wire::PlateDraw::Single);
    CHECK(Wire::PlateDrawFor(true, false, true) == Wire::PlateDraw::Double);
    // Plate data -> the HUD plate: HP as shown (it follows the game's bar), the lag bar only while it drains.
    Wire::PlateData p = MakePlate(0x1000, "Crabominable", 60, 120);
    p.gender = 1; p.exp = 1500;
    Hud::HpPlate h = Wire::HudPlate(p);
    CHECK(h.name == "Crabominable" && h.level == 50 && h.gender == 1 && h.hp == 60 && h.maxHp == 120);
    CHECK(h.lag < 0.f && h.exp == 1000);
    p.lagHp = 90;
    h = Wire::HudPlate(p);
    CHECK(h.hp == 60 && h.lag > 0.74f && h.lag < 0.76f);
    p.lagHp = 50;   // below the shown HP: no lag bar
    CHECK(Wire::HudPlate(p).lag < 0.f);
    p.gender = 7; p.exp = -1; p.hp = 300;
    h = Wire::HudPlate(p);
    CHECK(h.gender == 2 && h.exp == -1 && h.hp == 120);
    // Rails with the plates: the player's on plate 0 and the foe's on plate 1 (singles); in doubles on
    // the upper player row and the lower foe row.
    CHECK(Wire::RailWithPlate(0, Wire::PlateDraw::Single) && Wire::RailWithPlate(1, Wire::PlateDraw::Single));
    CHECK(!Wire::RailWithPlate(0, Wire::PlateDraw::Stock) && !Wire::RailWithPlate(1, Wire::PlateDraw::Minimal));
    int foeRails = 0, myRails = 0;
    for (int i = 0; i < Wire::Plates; i++)
        if (Wire::RailWithPlate(i, Wire::PlateDraw::Double)) (Wire::PlateIsFoe(i) ? foeRails : myRails)++;
    CHECK(foeRails == 1 && myRails == 1);
    // Areas: on screen, the two rows of a side apart, nothing over the D pages (commands, moves,
    // target hexes) or the message flag at its widest.
    Hud::Flag widest;
    widest.lines = 2;
    widest.W = Hud::FlagBesidePlateW;
    for (SD::Look look : { SD::Look::D, SD::Look::E })
    {
        const UI::Rect flag = Hud::FlagBox(widest, look);
        for (Wire::PlateDraw draw : { Wire::PlateDraw::Single, Wire::PlateDraw::Double })
            for (int i = 0; i < Wire::Plates; i++)
                for (bool rail : { false, true })
                {
                    if (draw == Wire::PlateDraw::Single && (i == 2 || i == 3)) continue;
                    const UI::Rect a = Wire::StyledPlateArea(i, draw, rail);
                    CHECK(a.w > 0 && a.h > 0 && Inside(a, Screen));
                    CHECK(!Overlap(a, Hud::CommandBox()) && !Overlap(a, Hud::MovesBox()) && !Overlap(a, Hud::TargetBox()));
                    if (Wire::PlateIsFoe(i)) CHECK(!Overlap(a, flag) || a.x >= flag.Right() - 4);
                }
        CHECK(Inside(flag, Screen) && flag.Right() <= Wire::StyledPlateArea(1, Wire::PlateDraw::Single, true).x + 4);
    }
    const UI::Rect up = Wire::StyledPlateArea(1, Wire::PlateDraw::Double, false), low = Wire::StyledPlateArea(3, Wire::PlateDraw::Double, false);
    CHECK(Wire::DoublesPlateRow[1] == 0 && Wire::DoublesPlateRow[3] == 1 && up.y < low.y);
    // Drawing: D records the doubles slices and the rails, E none of D's shapes; all on screen.
    const Hud::Ball balls[6] = { Hud::Ball::Ok, Hud::Ball::Status, Hud::Ball::Fainted, Hud::Ball::Ok, Hud::Ball::Empty, Hud::Ball::Empty };
    UI::Record::BlockForTest().hostFlags = UI::Record::HostDraws | UI::Record::HostSlices;
    std::set<std::string> seen;
    for (SD::Look look : { SD::Look::D, SD::Look::E })
    {
        const Recorded r = Record([&](UI::Canvas &c) {
            for (int i = 0; i < Wire::Plates; i++)
            {
                Wire::PlateData d = MakePlate(0x100u + i, i == 2 ? "WWWWWWWWWWWW" : "Crabominable", (u16)(20 * i + 5), 100);
                d.gender = (u8)(i % 3);
                d.lagHp = 95;
                Hud::DrawDoublesPlate(c, Wire::HudPlate(d), look, Wire::PlateIsFoe(i), Wire::DoublesPlateRow[i], balls, 6);
            }
        });
        CHECK(r.ops > 0);
        for (const std::string &n : r.slices)
        {
            CHECK(UI::Slices::Find(n.c_str()) != nullptr);
            if (look == SD::Look::E)
                for (const char *prefix : { "hp_", "rail_", "flag" }) CHECK(n.compare(0, std::strlen(prefix), prefix) != 0);
            if (look == SD::Look::D) seen.insert(n);
        }
    }
    for (const char *want : { "hp_foe_450x60", "hp_foe_420x60", "hp_player_470x60", "hp_player_500x60", "rail_foe_240x36",
                              "rail_player_240x36", "ball_st_30", "hpfill_red", "gender_female_26" })
    {
        if (seen.count(want) == 0) std::printf("  slice %s never drawn\n", want);
        CHECK(seen.count(want) == 1);
    }
    UI::Record::BlockForTest().hostFlags = 0;
}

static void TestRailWiring(void)
{
    Wire::RailMon m;
    CHECK(Wire::BallFor(m) == Hud::Ball::Empty);
    m.present = true; m.hp = 10; m.maxHp = 20;
    CHECK(Wire::BallFor(m) == Hud::Ball::Ok);
    m.status = 4;
    CHECK(Wire::BallFor(m) == Hud::Ball::Status);
    m.hp = 0;
    CHECK(Wire::BallFor(m) == Hud::Ball::Fainted);
    m.maxHp = 0;
    CHECK(Wire::BallFor(m) == Hud::Ball::Empty);
    // A trainer's party of three, read in record order (the active one first); the rest empty.
    Wire::RailMon party[6];
    for (int i = 0; i < 3; i++) { party[i].present = true; party[i].maxHp = 50; party[i].hp = (u16)(i == 1 ? 0 : 30); party[i].teamIndex = (u8)(2 - i); }
    party[2].status = 1;
    Hud::Ball out[6];
    CHECK(Wire::RailBalls(party, 3, out) == 3);
    CHECK(out[0] == Hud::Ball::Ok && out[1] == Hud::Ball::Fainted && out[2] == Hud::Ball::Status);
    CHECK(out[3] == Hud::Ball::Empty && out[5] == Hud::Ball::Empty);
    // By team index (the device check's other answer): reordered only when every index is its own.
    CHECK(Wire::RailBalls(party, 3, out, true) == 3);
    CHECK(out[0] == Hud::Ball::Status && out[1] == Hud::Ball::Fainted && out[2] == Hud::Ball::Ok);
    party[1].teamIndex = 0xFF;
    Wire::RailBalls(party, 3, out, true);
    CHECK(out[0] == Hud::Ball::Ok && out[2] == Hud::Ball::Status);
    CHECK(!Wire::FoeRailByTeamIndex);
    // Unknown -> no rail: count 0, or a side the records don't hold as one trainer's party.
    CHECK(Wire::RailBalls(party, 0, out) == 0 && out[0] == Hud::Ball::Empty);
    CHECK(Wire::RailBalls(party, 9, out) == 6);
    CHECK(Wire::FoeRailKnown(BattleKind::Trainer, false));
    CHECK(!Wire::FoeRailKnown(BattleKind::Trainer, true) && !Wire::FoeRailKnown(BattleKind::Wild, false)
          && !Wire::FoeRailKnown(BattleKind::Royal, false) && !Wire::FoeRailKnown(BattleKind::Unknown, false));
}

// Extreme content: a party of five Eggs and one Pokemon. The rail showed six usable balls and E's gems six
// green bars; the game's row has one usable ball, the Eggs as empty slots with no HP. The strip's Eggs come
// with the record's species and HP (BattleScreen copies `egg` from PartyExtra, s_strip.egg).
static void TestEggRail(void)
{
    Wire::RailMon m;
    m.present = true; m.egg = true; m.hp = 20; m.maxHp = 20;
    CHECK(Wire::BallFor(m) == Hud::Ball::Empty);
    m.status = 1;
    CHECK(Wire::BallFor(m) == Hud::Ball::Empty);
    Wire::RailMon party[6];
    for (int i = 0; i < 6; i++) { party[i].present = true; party[i].egg = i != 0; party[i].hp = 20; party[i].maxHp = 20; }
    Hud::Ball out[6];
    CHECK(Wire::RailBalls(party, 6, out) == 6);
    int usable = 0;
    for (int i = 0; i < 6; i++) usable += out[i] == Hud::Ball::Ok || out[i] == Hud::Ball::Status;
    CHECK(usable == 1 && out[0] == Hud::Ball::Ok);
    for (int i = 1; i < 6; i++) CHECK(out[i] == Hud::Ball::Empty);
    // The Pokemon last in the party (an Egg leads it outside battle): still the one usable ball.
    for (int i = 0; i < 6; i++) party[i].egg = i != 5;
    Wire::RailBalls(party, 6, out);
    usable = 0;
    for (int i = 0; i < 6; i++) usable += out[i] != Hud::Ball::Empty;
    CHECK(usable == 1 && out[5] == Hud::Ball::Ok);

    // E's gems: the Egg's icon gem, no HP bar and no fainted veil; the Pokemon's bar alone.
    UI::Record::BlockForTest().hostFlags = UI::Record::HostDraws | UI::Record::HostSlices;
    for (int i = 0; i < 6; i++) { party[i].egg = i != 0; party[i].status = 0; }
    Hud::Ball rail[6];
    Wire::RailBalls(party, 6, rail);
    Hud::PartyGem gems[6];
    for (int i = 0; i < 6; i++) { gems[i].present = true; gems[i].egg = party[i].egg; gems[i].hp = 20; gems[i].maxHp = 20; }
    Hud::HpPlate p;
    p.name = "Pikachu"; p.level = 5; p.hp = 20; p.maxHp = 20;
    for (SD::Look look : { SD::Look::D, SD::Look::E })
    {
        const Recorded r = Record([&](UI::Canvas &c) { Hud::DrawPlayerPlate(c, p, look, rail, 6, 1.f, nullptr, gems); });
        int okBalls = 0, gemBars = 0, veils = 0, emptyBalls = 0;
        for (const std::string &n : r.slices)
        {
            okBalls += n == "ball_ok_30";
            emptyBalls += n == "ball_empty_30";
            gemBars += n.compare(0, 12, "hpfill_flat_") == 0;
            veils += n == "hc_gem_62_veil";
        }
        if (look == SD::Look::D) CHECK(okBalls == 1 && emptyBalls == 5);
        else CHECK(gemBars == 1 && veils == 0);
    }
    UI::Record::BlockForTest().hostFlags = 0;
}

// Extreme content: Classic's slim strips (battle_size = minimal, and the player's in a Battle Royal) with the
// widest marks: Lv.100, each status, Pokerus active (0x11), a shiny, "WWWWWWWWWWWW". The Royal's 124 px
// strip left the name -18 px. The name box is never below 0 and keeps StripNameMin while the level and
// star leave that much; the marks kept and the name stay left of the level; a name too wide to shrink
// readably is cut. The widths are measured as BattleScreen's DrawMinimalPlate measures them, in the
// bitmap fallback and the synthetic wide game font (both wider than the game's: there "Lv.100" and the star
// alone can leave a Royal's name less than StripNameMin); the game's own Small font (Lv.100 about 36 px) is
// the worked case after the loop.
static void TestStripNameBox(void)
{
    namespace T = UI::Theme;
    static UI::GameAssets assets;
    const std::vector<u8> file = MakeWideFont();
    std::string error;
    const bool loaded = assets.font.Load([&file](u32 at, void *dst, u32 n) {
        if ((size_t)at + n > file.size()) return false;
        std::memcpy(dst, &file[at], n);
        return true;
    }, (u32)file.size(), error);
    CHECK(loaded);
    const char *const statuses[] = { "", "PAR", "SLP", "FRZ", "BRN", "PSN" };
    for (int font = 0; font < 2; font++)
    {
        UI::PublishGameAssets(font == 1 && loaded ? &assets : nullptr);
        for (s32 width : { Wire::RoyalStripW, Wire::MinimalStripW })
            for (u8 level : { (u8)100, (u8)5 })
                for (const char *status : statuses)
                    for (u8 pokerus : { (u8)0, (u8)0x11, (u8)0x10 })
                        for (bool shiny : { false, true })
                            for (const char *name : LongNames)
                            {
                                const s32 row = width - 2 * Wire::StripPad;
                                const s32 lvW = T::MeasureText("Lv." + std::to_string(level), T::TextSize::Small) * 11 / 10 + 2;
                                const s32 statusW = status[0] != 0 ? T::StatusPillWidth(status) + 4 : 0;
                                const s32 pkrs = T::PokerusMarkWidth(pokerus);
                                const s32 pokerusW = pkrs ? pkrs + 4 : 0;
                                const s32 nameW = T::MeasureText(name, T::TextSize::Small) * 11 / 10;
                                const s32 dotsW = T::MeasureText("...", T::TextSize::Small) * 11 / 10;
                                const Wire::StripNameRow r = Wire::StripNameLayout(row, lvW, statusW, pokerusW, shiny, nameW, dotsW);
                                const s32 fixed = std::max<s32>(0, row - lvW - 6 - (shiny ? Wire::StripShinyW : 0));
                                CHECK(r.nameBox >= 0);
                                CHECK(r.nameBox >= std::min(std::min(Wire::StripNameMin, nameW), fixed));
                                // A mark goes only when the name lacks room: kept, the name has what it needs.
                                if ((statusW > 0 && !r.status) || (pokerusW > 0 && !r.pokerus))
                                    CHECK(r.nameBox - (r.status ? 0 : statusW) - (r.pokerus ? 0 : pokerusW)
                                          < std::min(Wire::StripNameMin, nameW));
                                CHECK(r.nameBox + (r.status ? statusW : 0) + (r.pokerus ? pokerusW : 0) <= fixed);
                                CHECK(!r.status || statusW > 0);
                                CHECK(!r.pokerus || pokerusW > 0);
                                CHECK(!r.pokerus || r.status || statusW == 0);   // Pokerus goes before the status
                                if (r.fit) CHECK(nameW > r.nameBox && r.nameBox * 10 >= nameW * 6);
                                else if (nameW > r.nameBox) CHECK(r.nameBox * 10 < nameW * 6);
                                // A cut name's box leaves the HD font's 10 % inside nameBox; a box narrower than
                                // "..." draws nothing; any other name gets the whole box.
                                CHECK(r.cut == (nameW > r.nameBox && !r.fit));
                                if (r.cut) CHECK(r.textW >= 0 && r.textW * 11 / 10 <= r.nameBox);
                                CHECK(r.cut || r.textW == r.nameBox);
                                if (r.cut) CHECK((r.textW == 0) == (r.nameBox < dotsW));
                            }
    }
    UI::PublishGameAssets(nullptr);
    // The Royal strip's worst case, as the review measured it (level 36, status 32, Pokerus 38, star 14):
    // the old box was 108 - 36 - 6 - 32 - 38 - 14 = -18. Now Pokerus and the status go, the name keeps 52.
    const Wire::StripNameRow worst = Wire::StripNameLayout(Wire::RoyalStripW - 2 * Wire::StripPad, 36, 32, 38, true, 120);
    CHECK(worst.nameBox == 52 && !worst.pokerus && !worst.status && !worst.fit);
    // Room for the status but not Pokerus as well: the status stays.
    const Wire::StripNameRow some = Wire::StripNameLayout(Wire::MinimalStripW - 2 * Wire::StripPad, 36, 32, 38, true, 120);
    CHECK(some.status && !some.pokerus && some.nameBox == 156 - 36 - 6 - 14 - 32);
    // Nothing to drop and no room at all: 0, never negative.
    CHECK(Wire::StripNameLayout(20, 36, 0, 0, true, 60).nameBox == 0);
    // A short name that fits: drawn as it is, every mark kept.
    const Wire::StripNameRow plain = Wire::StripNameLayout(Wire::MinimalStripW - 2 * Wire::StripPad, 36, 32, 38, false, 30);
    CHECK(plain.status && plain.pokerus && !plain.fit && plain.nameBox == 156 - 36 - 6 - 32 - 38);
    // A short name keeps the marks while it fits (review: a shiny Lv.50 "Mew" with PAR in the Royal Dome lost
    // its status pill): 108 - 30 - 6 - 14 - 32 = 26 holds "Mew" (20). A 40 px name needs 32: the pill goes.
    const Wire::StripNameRow mew = Wire::StripNameLayout(Wire::RoyalStripW - 2 * Wire::StripPad, 30, 32, 0, true, 20);
    CHECK(mew.status && mew.nameBox == 26 && !mew.fit);
    const Wire::StripNameRow longer = Wire::StripNameLayout(Wire::RoyalStripW - 2 * Wire::StripPad, 30, 32, 0, true, 40);
    CHECK(!longer.status && longer.nameBox == 58 && !longer.fit);
    // Minimal's Pokerus pill, the same way: kept while the name fits beside it.
    const Wire::StripNameRow pk = Wire::StripNameLayout(Wire::MinimalStripW - 2 * Wire::StripPad, 36, 32, 38, true, 24);
    CHECK(pk.status && pk.pokerus && pk.nameBox == 156 - 36 - 6 - 14 - 32 - 38);
    // A cut name (review: it spilt ~10 % of its box over the star or the status pill in HD): cut to 10/11
    // of a 52 px box, 47; in a box narrower than "..." (here 12, then 16) nothing is drawn.
    const Wire::StripNameRow cut = Wire::StripNameLayout(Wire::RoyalStripW - 2 * Wire::StripPad, 36, 32, 38, true, 120, 12);
    CHECK(cut.cut && !cut.fit && cut.nameBox == 52 && cut.textW == 47);
    CHECK(Wire::StripNameLayout(20, 0, 0, 0, false, 60, 12).textW == 12);
    const Wire::StripNameRow none = Wire::StripNameLayout(20, 0, 0, 0, false, 60, 16);
    CHECK(none.cut && none.nameBox == 14 && none.textW == 0);
    // Shrunk or whole, the name keeps its whole box.
    CHECK(Wire::StripNameLayout(100, 0, 0, 0, false, 120, 12).textW == 94 && Wire::StripNameLayout(100, 0, 0, 0, false, 120, 12).fit);
    CHECK(plain.textW == plain.nameBox && !plain.cut);
}

// The game's command prompt (BattleScreen's IsPrompt, PromptMons, s_prompt): the text with the command menu up
// asks when it ends in ? or ？ after the blanks the game pads with (Inked's: spaces, line breaks, U+00A0,
// U+3000); it must name one of the player's Pokemon in battle as a whole name; the two most recent are kept.
static void TestCommandPrompt(void)
{
    CHECK(Wire::TrimBlank("What will Mew do? \n") == "What will Mew do?");
    CHECK(Wire::TrimBlank("What will Mew do?\xC2\xA0\xC2\xA0") == "What will Mew do?");
    CHECK(Wire::TrimBlank("\xE3\x83\x9F\xE3\x83\xA5\xE3\x82\xA6\xE3\x81\xAF \xEF\xBC\x9F\xE3\x80\x80 \xC2\xA0")
          == "\xE3\x83\x9F\xE3\x83\xA5\xE3\x82\xA6\xE3\x81\xAF \xEF\xBC\x9F");
    CHECK(Wire::TrimBlank(" \xC2\xA0\xE3\x80\x80").empty() && Wire::TrimBlank("").empty());
    CHECK(Wire::TrimBlank("Mew\xC2\xA0" "do") == "Mew\xC2\xA0" "do");   // only at the end
    CHECK(Wire::Asks("What will Mew do?"));
    CHECK(Wire::Asks("Que doit faire Mew ?\xC2\xA0"));          // padded with a no-break space
    CHECK(Wire::Asks("\xE3\x83\x9F\xE3\x83\xA5\xE3\x82\xA6\xE3\x81\xAF \xE3\x81\xA9\xE3\x81\x86\xE3\x81\x99\xE3\x82\x8B\xEF\xBC\x9F\xE3\x80\x80"));   // ja, U+3000
    CHECK(!Wire::Asks("Mew used Psychic!") && !Wire::Asks("") && !Wire::Asks("\xC2\xA0"));
    CHECK(!Wire::Asks("\xBC\x9F"));   // a cut-off ？ is not one

    // Whole names only (review: "Mew" matched inside "Mewtwo", an Egg's German "Ei" inside "kein").
    CHECK(Wire::NamesWhole("What will Mew do?", "Mew"));
    CHECK(!Wire::NamesWhole("What will Mewtwo do?", "Mew") && Wire::NamesWhole("What will Mewtwo do?", "Mewtwo"));
    CHECK(!Wire::NamesWhole("Eis! Einige Eigelb", "Ei") && Wire::NamesWhole("Eigelb und Ei", "Ei"));
    CHECK(Wire::NamesWhole("Mew's turn!", "Mew") && Wire::NamesWhole("Mew", "Mew") && !Wire::NamesWhole("Mew", ""));
    CHECK(!Wire::NamesWhole("Flab\xC3\xA9" "b\xC3\xA9 ?", "Flab"));   // an accented letter is part of the word
    CHECK(!Wire::NamesWhole("SMew do?", "Mew") && !Wire::NamesWhole("Mew2 do?", "Mew"));
    // ja: Mew (ミュウ) is not in Mewtwo (ミュウツー), the katakana after it joins it; a particle does not.
    CHECK(Wire::NamesWhole("\xE3\x83\x9F\xE3\x83\xA5\xE3\x82\xA6\xE3\x81\xAF \xE3\x81\xA9\xE3\x81\x86\xE3\x81\x99\xE3\x82\x8B\xEF\xBC\x9F",
                            "\xE3\x83\x9F\xE3\x83\xA5\xE3\x82\xA6"));
    CHECK(!Wire::NamesWhole("\xE3\x83\x9F\xE3\x83\xA5\xE3\x82\xA6\xE3\x83\x84\xE3\x83\xBC\xE3\x81\xAF \xEF\xBC\x9F",
                             "\xE3\x83\x9F\xE3\x83\xA5\xE3\x82\xA6"));
    // zh / ko: the text runs on after the name, a plain find.
    CHECK(Wire::NamesWhole("\xE8\xB6\x85\xE6\xA2\xA6\xE8\xA6\x81\xE6\x80\x8E\xE4\xB9\x88\xE5\x81\x9A\xEF\xBC\x9F", "\xE8\xB6\x85\xE6\xA2\xA6"));
    const std::string koMewtwo = "\xEB\xAE\xA4\xEC\xB8\xA0\xEB\x8A\x94 \xEB\xAC\xB4\xEC\x97\x87\xEC\x9D\x84 \xED\x95\xA0\xEA\xB9\x8C?";
    CHECK(Wire::NamesWhole(koMewtwo, "\xEB\xAE\xA4"));   // 뮤 in 뮤츠: Hangul gives no word edge
    // Which Pokemon in battle: the longest name wins, Illusion's shown name counts, empty slots never match.
    Wire::PromptMon mons[2];
    mons[0].name = "Mew";
    mons[1].name = "Mewtwo";
    CHECK(Wire::PromptNamed("What will Mewtwo do?", mons, 2) == 1);
    CHECK(Wire::PromptNamed("What will Mew do?", mons, 2) == 0);
    mons[0].name = "\xEB\xAE\xA4";
    mons[1].name = "\xEB\xAE\xA4\xEC\xB8\xA0";
    CHECK(Wire::PromptNamed(koMewtwo, mons, 2) == 1);
    Wire::PromptMon illusion[2];
    illusion[1].name = "Zoroark";
    illusion[1].shownAs = "Incineroar";
    CHECK(Wire::PromptNamed("What will Incineroar do?", illusion, 2) == 1);
    CHECK(Wire::PromptNamed("What will Zoroark do?", illusion, 2) == 1);
    CHECK(Wire::PromptNamed("What will Pikachu do?", illusion, 2) == -1);
    CHECK(Wire::PromptNamed("What will  do?", illusion, 1) == -1);   // slot 0 empty (an Egg, or none)

    // The prompt or not (review: a fond Pokemon's prompt, ending in ! or ., was shown as a message all turn).
    // BattleScreen passes the first two in battle, the one choosing, and whether the text was not already
    // standing in the box before the command menu opened.
    Wire::PromptMon duo[2];
    duo[0].name = "Mew";
    duo[1].name = "Hobbes";
    CHECK(Wire::IsCommandPrompt("What will Mew do?", duo, 2, 0, false));         // asks: no need to be new
    CHECK(Wire::IsCommandPrompt("What will Hobbes do?", duo, 2, 0, true));       // asks: either one in battle
    CHECK(Wire::IsCommandPrompt("Mew is waiting for your instructions!", duo, 2, 0, true));
    CHECK(Wire::IsCommandPrompt("Hobbes is looking at you.\xC2\xA0", duo, 2, 1, true));
    // The turn's last message, still up as the menu opens, names Mew too: not the prompt.
    CHECK(!Wire::IsCommandPrompt("Mew's Attack rose!", duo, 2, 0, false));
    // Not new enough is not all: the other Pokemon named, or none, is no prompt either.
    CHECK(!Wire::IsCommandPrompt("Hobbes is waiting for your instructions!", duo, 2, 0, true));
    CHECK(!Wire::IsCommandPrompt("It started to rain!", duo, 2, 0, true));
    CHECK(!Wire::IsCommandPrompt("Is the foe's Mewtwo waiting?", duo, 2, 0, true));   // "Mew" is not in "Mewtwo"
    CHECK(!Wire::IsCommandPrompt("Mew is waiting for your instructions!", duo, 2, -1, true));
    CHECK(!Wire::IsCommandPrompt("Mew is waiting for your instructions!", duo, 1, 1, true));   // out of range
    // Illusion: the line names the Pokemon it shows as.
    CHECK(Wire::IsCommandPrompt("Incineroar is waiting for your instructions!", illusion, 2, 1, true));
    CHECK(!Wire::IsCommandPrompt("Incineroar is waiting for your instructions!", illusion, 2, 0, true));

    // The prompts kept: the two most recent distinct ones, whoever BattleScreen thought was choosing (review:
    // a stale chooser filed the second's prompt over the first's).
    Wire::PromptMemory memory;
    CHECK(!memory.Has("", "") && !memory.Has("What will Mew do?", ""));   // nothing kept yet, not even blank
    memory.Keep("What will Mew do?", "");
    memory.Keep("What will Mewtwo do?", "");
    CHECK(memory.Has("What will Mew do?", "") && memory.Has("What will Mewtwo do?", ""));
    memory.Keep("What will Mew do?", "");      // seen again (the next turn): kept once, now the newer
    memory.Keep("What will Pikachu do?", "");  // a switch-in: replaces the older, Mewtwo's
    CHECK(memory.Has("What will Mew do?", "") && memory.Has("What will Pikachu do?", "") && !memory.Has("What will Mewtwo do?", ""));
    CHECK(!memory.Has("What will Mew", "do?"));   // both lines must match
    memory.Keep("What will Mew", "do?");       // replaces the older, the one-line Mew's (Pikachu's is newer)
    CHECK(memory.Has("What will Mew", "do?") && memory.Has("What will Pikachu do?", "") && !memory.Has("What will Mew do?", ""));
    memory.Clear();   // out of battle
    CHECK(!memory.Has("What will Mew do?", "") && !memory.Has("What will Mew", "do?") && !memory.Has("", ""));
}

static void TestMessageWiring(void)
{
    Wire::PlateData plates[Wire::Plates] = { MakePlate(1, "Incineroar", 1, 1, 21), MakePlate(2, "Pikipek", 1, 1, 22),
                                             MakePlate(3, "Araquanid", 1, 1, 23), MakePlate(4, "Mew", 1, 1, 24) };
    plates[0].said = "Hobbes";   // the player's own, by nickname
    // "X used Y!": the one-line flag, the user's name in the name colour, its icon in the disc.
    Wire::MessageFlag m = Wire::MessageRuns("The opposing Pikipek used Peck!", "", plates);
    CHECK(m.lines == 1 && m.speaker == 1);
    CHECK(Joined(m.text[0], true) == "Pikipek" && Joined(m.text[0], false) == "The opposing | used Peck!");
    Hud::Flag f = Wire::LayoutMessageFlag(m, plates[1].icon, SD::Look::D, true);
    CHECK(f.lines == 1 && f.icon == 22 && f.W <= Hud::FlagBesidePlateW);
    m = Wire::MessageRuns("Hobbes used Fire Fang!", " ", plates);
    CHECK(m.lines == 1 && m.speaker == 0 && Joined(m.text[0], true) == "Hobbes");
    // Two lines as the game breaks them; two names; whole words only ("Mew" not in "Mewtwo").
    {
        // The plates are away (a move, a level-up): the flag still knows whose message it is.
        Wire::PlateData kept[Wire::Plates], now[Wire::Plates];
        now[0].valid = now[1].valid = true;
        now[0].name = "Popplio"; now[0].icon = 7; now[1].name = "Pikipek"; now[1].icon = 9;
        const Wire::Talker party[3] = { { "Popplio", 7 }, { "Marowak", 11 }, { "", 0 } };
        Wire::KeepTalkers(kept, now, party, 3, "Popplio used Surf!");
        now[0] = now[1] = Wire::PlateData();
        Wire::KeepTalkers(kept, now, party, 3, "Popplio grew to Lv. 11!");
        Wire::MessageFlag f = Wire::MessageRuns("Popplio grew to Lv. 11!", "", kept);
        CHECK(f.speaker == 0 && kept[0].icon == 7 && f.text[0].size() == 2 && f.text[0][0].text == "Popplio");
        Wire::KeepTalkers(kept, now, party, 3, "The wild Pikipek fainted!");
        CHECK(Wire::MessageRuns("The wild Pikipek fainted!", "", kept).speaker == 1 && kept[1].icon == 9);
        // One on the bench.
        Wire::KeepTalkers(kept, now, party, 3, "Marowak grew to Lv. 51!");
        f = Wire::MessageRuns("Marowak grew to Lv. 51!", "", kept);
        CHECK(f.speaker == 2 && kept[2].icon == 11);
        // Another foe: its plate counts again, and a picture that still loads doesn't take the old one's.
        now[1].valid = true; now[1].name = "Yungoos"; now[1].icon = 0;
        Wire::KeepTalkers(kept, now, party, 3, "Yungoos appeared!");
        CHECK(kept[1].name == "Yungoos" && kept[1].icon == 0);
        CHECK(Wire::MessageRuns("It's super effective!", "", kept).speaker < 0);
    }
    m = Wire::MessageRuns("Mewtwo and Mew", "faced Araquanid!", plates);
    CHECK(m.lines == 2 && m.speaker == 3 && Joined(m.text[0], true) == "Mew" && Joined(m.text[1], true) == "Araquanid");
    // No name: no speaker, no icon (an empty disc).
    m = Wire::MessageRuns("It's super effective!", "", plates);
    CHECK(m.lines == 1 && m.speaker == -1 && Joined(m.text[0], false) == "It's super effective!");
    f = Wire::LayoutMessageFlag(m, 99, SD::Look::D, true);
    CHECK(f.icon == 0);
    // The game's blank box: nothing to show. A hidden plate's name is not marked.
    m = Wire::MessageRuns("\xC2\xA0", "\xE3\x80\x80 ", plates);
    CHECK(m.lines == 0);
    plates[1].valid = false;
    m = Wire::MessageRuns("The opposing Pikipek used Peck!", "", plates);
    CHECK(m.speaker == -1);
    // A long line is capped beside the foe's plate (its text squeezed), in both looks.
    for (SD::Look look : { SD::Look::D, SD::Look::E })
    {
        m = Wire::MessageRuns("The opposing WWWWWWWWWWWW used WWWWWWWWWWWWWWWW and WWWWWWWWWWWWWWWW!", "", plates);
        f = Wire::LayoutMessageFlag(m, 0, look, true);
        CHECK(f.W == Hud::FlagBesidePlateW && !f.fits);
        const UI::Rect box = Hud::FlagBox(f, look);
        CHECK(Inside(box, Screen) && !Overlap(box, Hud::FoePlateBox(true)));
    }
    // Drawing and motion: in over 0.45 s, slid from the left; the next message keeps the flag still.
    UI::Record::BlockForTest().hostFlags = UI::Record::HostDraws | UI::Record::HostSlices;
    m = Wire::MessageRuns("The opposing Pikipek used Peck!", "", plates);
    f = Wire::LayoutMessageFlag(m, 0, SD::Look::D, true);
    Hud::Clock c;
    c.shown = 0.f;
    CHECK(Hud::MessageFlagMoving(c));
    const Recorded start = Record([&](UI::Canvas &cv) { Hud::DrawMessageFlag(cv, f, SD::Look::D, c); });
    CHECK(start.slices.empty());   // alpha 0 at t = 0: nothing drawn yet
    c.shown = 0.3f;
    const Recorded mid = Record([&](UI::Canvas &cv) { Hud::DrawMessageFlag(cv, f, SD::Look::D, c); });
    c.shown = 2.f;
    CHECK(!Hud::MessageFlagMoving(c));
    const Recorded rest = Record([&](UI::Canvas &cv) { Hud::DrawMessageFlag(cv, f, SD::Look::D, c); });
    const Recorded next = Record([&](UI::Canvas &cv) { Hud::DrawMessageFlag(cv, f, SD::Look::D, Hud::Clock{ 0.f }, false); });
    bool tile = false;
    for (const std::string &n : rest.slices) tile = tile || n == "flag_tile_60x82";
    CHECK(tile && mid.ops > 0 && rest.ops > 0 && next.ops > 0);
    c.reduced = true;
    c.shown = 0.3f;
    CHECK(Record([&](UI::Canvas &cv) { Hud::DrawMessageFlag(cv, f, SD::Look::D, c); }).ops > 0);
    UI::Record::BlockForTest().hostFlags = 0;
}

// --- The foe rail opt-in, the plates' entrance, the lag bar's follow-down, the flag's swap
// and "message out" (BUILD-SPEC §2 and the mockup's render()) ---

static bool Has(const Recorded &r, const char *slice)
{
    for (const std::string &n : r.slices)
        if (n == slice) return true;
    return false;
}

static bool Near(float a, float b, float eps = 0.01f) { return a > b - eps && a < b + eps; }

static void TestOpponentPartySetting(void)
{
    // The foe rail follows the one Opponent Party switch ([battle]
    // opponent_party): off by default (the owner-approved mockup), on to opt in. foe_rail is gone.
    CHECK(!Settings{}.opponentParty);
    std::vector<std::string> warnings;
    Settings s = ParseSettings("[battle]\nopponent_party = on\n", warnings);
    CHECK(warnings.empty() && s.opponentParty && s.uiStyle == UiStyle::AlolaEdge);
    s = ParseSettings("[battle]\nopponent_party = off\n", warnings);
    CHECK(warnings.empty() && !s.opponentParty);
    s = ParseSettings("[battle]\nopponent_party = sometimes\n", warnings);
    CHECK(warnings.size() == 1 && !s.opponentParty);
    warnings.clear();
    // foe_rail is no longer a key: an unknown-key warning, and the rail stays off.
    s = ParseSettings("[battle]\nfoe_rail = on\n", warnings);
    CHECK(warnings.size() == 1 && warnings[0].find("unknown key 'foe_rail'") != std::string::npos && !s.opponentParty);
    warnings.clear();
    s = ParseSettings(DefaultSettingsText(), warnings);
    CHECK(warnings.empty() && !s.opponentParty && s.uiStyle == UiStyle::AlolaEdge);
    CHECK(DefaultSettingsText().find("\nopponent_party = off\n") != std::string::npos);
    CHECK(DefaultSettingsText().find("foe_rail") == std::string::npos);
    CHECK(DescribeSettings(s).find("switch_prompt off, opponent_party off") != std::string::npos);
    CHECK(DescribeSettings(s).find("foe_rail") == std::string::npos);
    // opponent_party = on shows the rail: the setting as parsed feeds FoeRailBalls (as BattleScreen does).
    {
        Wire::RailMon two[6];
        for (int i = 0; i < 2; i++) { two[i].present = true; two[i].maxHp = 10; two[i].hp = 10; }
        Hud::Ball b[6];
        CHECK(Wire::FoeRailBalls(ParseSettings("[battle]\nopponent_party = on\n", warnings).opponentParty, two, 2, b) == 2);
        CHECK(Wire::FoeRailBalls(Settings{}.opponentParty, two, 2, b) == 0);
        warnings.clear();
    }
    // Off: no balls and a count of 0 (the plate's layer without the rail); on: the rail.
    Wire::RailMon party[6];
    for (int i = 0; i < 3; i++) { party[i].present = true; party[i].maxHp = 40; party[i].hp = (u16)(i == 2 ? 0 : 20); }
    Hud::Ball off[6], on[6], plain[6];
    for (Hud::Ball &b : off) b = Hud::Ball::Ok;
    CHECK(Wire::FoeRailBalls(false, party, 3, off) == 0);
    for (Hud::Ball b : off) CHECK(b == Hud::Ball::Empty);
    CHECK(Wire::FoeRailBalls(true, party, 3, on) == 3 && Wire::RailBalls(party, 3, plain, Wire::FoeRailByTeamIndex) == 3);
    for (int i = 0; i < 6; i++) CHECK(on[i] == plain[i]);
    CHECK(on[2] == Hud::Ball::Fainted);
    // The foe plate's layer is smaller without the rail; the rail draws only when on.
    const UI::Rect without = Wire::StyledPlateArea(1, Wire::PlateDraw::Single, false);
    const UI::Rect with = Wire::StyledPlateArea(1, Wire::PlateDraw::Single, true);
    CHECK(without.h < with.h);
    UI::Record::BlockForTest().hostFlags = UI::Record::HostDraws | UI::Record::HostSlices;
    const Hud::HpPlate plate = Wire::HudPlate(MakePlate(9, "Toucannon", 30, 60));
    for (bool optIn : { false, true })
    {
        Hud::Ball balls[6];
        const int n = Wire::FoeRailBalls(optIn, party, 3, balls);
        const Recorded single = Record([&](UI::Canvas &c) { Hud::DrawFoePlate(c, plate, SD::Look::D, balls, n); });
        const Recorded dbl = Record([&](UI::Canvas &c) { Hud::DrawDoublesPlate(c, plate, SD::Look::D, true, 1, balls, n); });
        CHECK(Has(single, "hp_foe_470x64") && Has(dbl, "hp_foe_420x60"));
        CHECK(Has(single, "rail_foe_240x36") == optIn && Has(dbl, "rail_foe_240x36") == optIn);
        CHECK(Has(single, "ball_fnt_30") == optIn);
    }
    UI::Record::BlockForTest().hostFlags = 0;
}

static void TestPlateEntry(void)
{
    Hud::Clock c;
    // At rest (and with no entrance clock: shown 100) the plates are where they are drawn.
    Hud::PlateMotion m = Hud::PlateMotionAt(c, true);
    CHECK(m.dx == 0.f && m.alpha == 1.f && m.railDx == 0.f && m.ball[0] == 1.f && m.ball[5] == 1.f);
    CHECK(!Hud::PlatesEntering(c));
    // Foe plate: in at 0.20 over 0.5 s outQuint from +560; opacity min(1, 3p).
    c.shown = 0.f;
    m = Hud::PlateMotionAt(c, true);
    CHECK(m.dx == 560.f && m.alpha == 0.f && Hud::PlatesEntering(c));
    c.shown = 0.20f;
    CHECK(Hud::PlateMotionAt(c, true).dx == 560.f);
    c.shown = 0.45f;   // p = outQuint(0.5) = 0.96875
    m = Hud::PlateMotionAt(c, true);
    CHECK(Near(m.dx, 560.f * (1.f - 0.96875f), 0.1f) && m.alpha == 1.f);
    c.shown = 0.25f;   // p = outQuint(0.1) = 0.40951: alpha min(1, 1.2285)
    CHECK(Near(Hud::PlateMotionAt(c, true).alpha, 1.f));
    c.shown = 0.21f;   // p = outQuint(0.02) = 0.0961
    CHECK(Near(Hud::PlateMotionAt(c, true).alpha, 3.f * 0.0961f, 0.01f));
    c.shown = 0.70f;
    CHECK(Hud::PlateMotionAt(c, true).dx == 0.f);
    // Player plate: in at 0.34 from -620.
    c.shown = 0.34f;
    m = Hud::PlateMotionAt(c, false);
    CHECK(m.dx == -620.f && m.alpha == 0.f);
    c.shown = 0.84f;
    CHECK(Hud::PlateMotionAt(c, false).dx == 0.f && Hud::PlateMotionAt(c, false).alpha == 1.f);
    // Rails: the player's at 0.55 from -300, the foe's at 0.35 from +300, both over 0.45 s.
    c.shown = 0.55f;
    CHECK(Hud::PlateMotionAt(c, false).railDx == -300.f);
    c.shown = 1.0f;
    CHECK(Hud::PlateMotionAt(c, false).railDx == 0.f);
    c.shown = 0.35f;
    CHECK(Hud::PlateMotionAt(c, true).railDx == 300.f);
    c.shown = 0.80f;
    CHECK(Hud::PlateMotionAt(c, true).railDx == 0.f);
    // Balls: the player's i at 0.67 + 0.045 i, the foe's at 0.47 + 0.045 (5 - i), 0.32 s outBack.
    c.shown = 0.67f;
    CHECK(Hud::PlateMotionAt(c, false).ball[0] == 0.f);
    c.shown = 0.67f + 0.16f;   // halfway: outBack(0.5) = 1.0625 (it overshoots)
    CHECK(Near(Hud::PlateMotionAt(c, false).ball[0], 1.0625f, 0.005f));
    c.shown = 0.67f + 0.225f;
    CHECK(Hud::PlateMotionAt(c, false).ball[5] == 0.f && Hud::PlateMotionAt(c, false).ball[4] > 0.f);
    c.shown = 0.67f + 0.32f;
    m = Hud::PlateMotionAt(c, false);
    CHECK(m.ball[0] == 1.f && m.ball[5] > 0.f && m.ball[5] != 1.f);
    c.shown = 0.67f + 0.225f + 0.32f;
    CHECK(Hud::PlateMotionAt(c, false).ball[5] == 1.f);
    c.shown = 0.47f;
    CHECK(Hud::PlateMotionAt(c, true).ball[5] == 0.f && Hud::PlateMotionAt(c, true).ball[0] == 0.f);
    c.shown = 0.47f + 0.32f;
    CHECK(Hud::PlateMotionAt(c, true).ball[5] == 1.f && Hud::PlateMotionAt(c, true).ball[0] < 1.f);
    c.shown = 1.21f;
    CHECK(Hud::PlatesEntering(c));
    c.shown = 1.23f;
    CHECK(!Hud::PlatesEntering(c));
    // Reduced motion: no travel or pop, fades (outCubic) at the same times.
    c.reduced = true;
    c.shown = 0.20f;
    m = Hud::PlateMotionAt(c, true);
    CHECK(m.dx == 0.f && m.railDx == 0.f && m.alpha == 0.f && m.ball[0] == 1.f);
    c.shown = 0.45f;
    m = Hud::PlateMotionAt(c, true);
    CHECK(m.dx == 0.f && Near(m.alpha, 0.875f));
    c.shown = 0.70f;
    CHECK(Hud::PlateMotionAt(c, true).alpha == 1.f && Hud::PlateMotionAt(c, false).alpha < 1.f);
    c.shown = 0.67f;
    m = Hud::PlateMotionAt(c, false);
    CHECK(m.ball[0] == 1.f && m.ballAlpha[0] == 0.f && m.railDx == 0.f);
    // Drawing: nothing of the plate at t = 0; drawn mid-slide and at rest, in D and E.
    UI::Record::BlockForTest().hostFlags = UI::Record::HostDraws | UI::Record::HostSlices;
    const Hud::HpPlate plate = Wire::HudPlate(MakePlate(5, "Rowlet", 20, 40));
    const Hud::Ball balls[6] = { Hud::Ball::Ok, Hud::Ball::Ok, Hud::Ball::Empty, Hud::Ball::Empty, Hud::Ball::Empty, Hud::Ball::Empty };
    for (bool reduced : { false, true })
    {
        Hud::Clock e;
        e.reduced = reduced;
        e.shown = 0.f;
        Hud::PlateMotion at0 = Hud::PlateMotionAt(e, true), p0 = Hud::PlateMotionAt(e, false);
        const Recorded foe0 = Record([&](UI::Canvas &cv) { Hud::DrawFoePlate(cv, plate, SD::Look::D, balls, 6, 1.f, &at0); });
        const Recorded mine0 = Record([&](UI::Canvas &cv) { Hud::DrawPlayerPlate(cv, plate, SD::Look::D, balls, 6, 1.f, &p0); });
        CHECK(!Has(foe0, "hp_foe_470x64") && !Has(mine0, "hp_player_520x104") && !Has(mine0, "ball_ok_30"));
        e.shown = 0.5f;
        Hud::PlateMotion mid = Hud::PlateMotionAt(e, true);
        CHECK(Has(Record([&](UI::Canvas &cv) { Hud::DrawFoePlate(cv, plate, SD::Look::D, balls, 6, 1.f, &mid); }), "hp_foe_470x64"));
        e.shown = 2.f;
        Hud::PlateMotion rest = Hud::PlateMotionAt(e, false);
        const Recorded r = Record([&](UI::Canvas &cv) { Hud::DrawPlayerPlate(cv, plate, SD::Look::D, balls, 6, 1.f, &rest); });
        CHECK(Has(r, "hp_player_520x104") && Has(r, "rail_player_240x36") && Has(r, "ball_ok_30"));
        // At rest the motion changes nothing (the same drawing, op for op).
        const Recorded plain = Record([&](UI::Canvas &cv) { Hud::DrawPlayerPlate(cv, plate, SD::Look::D, balls, 6); });
        CHECK(plain.ops == r.ops && plain.slices == r.slices);
        e.shown = 0.f;
        Hud::PlateMotion d0 = Hud::PlateMotionAt(e, true);
        CHECK(!Has(Record([&](UI::Canvas &cv) { Hud::DrawDoublesPlate(cv, plate, SD::Look::D, true, 0, balls, 6, 1.f, &d0); }),
                   "hp_foe_450x60"));
        CHECK(Record([&](UI::Canvas &cv) { Hud::DrawDoublesPlate(cv, plate, SD::Look::E, false, 0, balls, 6, 1.f, &rest); }).ops > 0);
    }
    UI::Record::BlockForTest().hostFlags = 0;
}

static void TestLagFollow(void)
{
    // Foe: holds 0.85 s after the drain starts, then follows over 0.45 s (inOutCubic); player 0.75 / 0.4.
    CHECK(Wire::LagFor(true).delay == 0.85f && Wire::LagFor(true).duration == 0.45f);
    CHECK(Wire::LagFor(false).delay == 0.75f && Wire::LagFor(false).duration == 0.4f);
    // The game's own bars (its layout's places): the foes' top left / right, the player's bottom left, in a
    // double the second beside it; a Battle Royal's foe at the bottom right.
    CHECK(Wire::GaugeIsFoe(35.f, 104.f) && Wire::GaugeIsFoe(170.f, 104.f) && Wire::GaugeIsFoe(-97.f, 104.f) && Wire::GaugeIsFoe(170.f, -92.f));
    CHECK(!Wire::GaugeIsFoe(-163.f, -98.f) && !Wire::GaugeIsFoe(-31.f, -98.f));
    // A drop waits for its own bar, however long the move runs; the menu ends it; no bar to watch: 4 s.
    CHECK(!Wire::HpDropShows(false, true, 1, false) && !Wire::HpDropShows(false, true, 900, false));
    CHECK(Wire::HpDropShows(true, true, 1, false) && Wire::HpDropShows(false, true, 1, true));
    CHECK(!Wire::HpDropShows(false, false, 240, false) && Wire::HpDropShows(false, false, 241, false));
    CHECK(Wire::LagHp(100, 40, 0.f, true) == 100 && Wire::LagHp(100, 40, 0.85f, true) == 100);
    CHECK(Wire::LagHp(100, 40, 0.85f + 0.225f, true) == 70);   // halfway: inOutCubic(0.5) = 0.5
    const u16 early = Wire::LagHp(100, 40, 0.85f + 0.1f, true), late = Wire::LagHp(100, 40, 0.85f + 0.35f, true);
    CHECK(early < 100 && early > 70 && late < 70 && late > 40);
    CHECK(Wire::LagHp(100, 40, 1.30f, true) == 0 && !Wire::LagFollowing(1.30f, true) && Wire::LagFollowing(1.29f, true));
    CHECK(Wire::LagHp(100, 40, 0.75f, false) == 100 && Wire::LagHp(100, 40, 0.95f, false) == 70);
    CHECK(Wire::LagHp(100, 40, 1.15f, false) == 0 && Wire::LagHp(100, 40, 0.85f + 0.225f, false) < 70);
    // Nothing to follow: no bar.
    CHECK(Wire::LagHp(40, 40, 0.1f, true) == 0 && Wire::LagHp(30, 40, 0.1f, true) == 0);
    // After the fill has drained, the bar still shows above it until it follows down.
    Wire::PlateData p = MakePlate(1, "Mudbray", 40, 100);
    p.lagHp = Wire::LagHp(100, 40, 1.0f, true);
    Hud::HpPlate h = Wire::HudPlate(p);
    CHECK(h.hp == 40 && h.lag > 0.4f && h.lag <= 1.f);
    p.lagHp = Wire::LagHp(100, 40, 1.4f, true);
    CHECK(Wire::HudPlate(p).lag < 0.f);
}

static void TestFlagSwapAndOut(void)
{
    // Width: eases between the two, dipping 60 sin(pi s).
    CHECK(Hud::SwapWidth(700.f, 900.f, 0.f) == 700.f && Near(Hud::SwapWidth(700.f, 900.f, 1.f), 900.f, 0.01f));
    CHECK(Near(Hud::SwapWidth(700.f, 900.f, 0.5f), 740.f, 0.01f));
    Wire::PlateData plates[Wire::Plates] = { MakePlate(1, "Incineroar", 1, 1, 21), MakePlate(2, "Pikipek", 1, 1, 22),
                                             MakePlate(3, "Araquanid", 1, 1, 23), MakePlate(4, "Mew", 1, 1, 24) };
    const Hud::Flag a = Wire::LayoutMessageFlag(Wire::MessageRuns("The opposing Pikipek used Peck!", "", plates), 22, SD::Look::D, true);
    const Hud::Flag b = Wire::LayoutMessageFlag(Wire::MessageRuns("It's super effective!", "", plates), 0, SD::Look::D, true);
    CHECK(a.W > b.W);
    UI::Record::BlockForTest().hostFlags = UI::Record::HostDraws | UI::Record::HostSlices;
    const auto tipAt = [](float W) {
        char tip[24];
        std::snprintf(tip, sizeof(tip), "flag_tip_p%02d", (int)std::lround(std::round(W)) % 60);
        return std::string(tip);
    };
    // 0.45 s inOutCubic: at 0.225 s, s = 0.5 (the dip's bottom); the flag's tip shows the width.
    Hud::Clock c;
    c.shown = 0.225f;
    const float wMid = Hud::SwapWidth(a.W, b.W, 0.5f);
    const Recorded mid = Record([&](UI::Canvas &cv) { Hud::DrawMessageSwap(cv, a, b, SD::Look::D, c); });
    CHECK(Has(mid, tipAt(wMid).c_str()));
    CHECK(!Has(mid, "disc_white_70"));   // squashed to |cos(pi / 2)| = 0: the disc is edge-on
    c.shown = 0.f;
    const Recorded start = Record([&](UI::Canvas &cv) { Hud::DrawMessageSwap(cv, a, b, SD::Look::D, c); });
    CHECK(Has(start, tipAt(a.W).c_str()) && Has(start, "disc_white_70"));
    c.shown = 0.5f;
    CHECK(Has(Record([&](UI::Canvas &cv) { Hud::DrawMessageSwap(cv, a, b, SD::Look::D, c); }), tipAt(b.W).c_str()));
    CHECK(!Hud::MessageFlagMoving(c));
    // Reduced: no width easing (the old shape until s 0.5, then the new), no squash.
    c.reduced = true;
    c.shown = 0.1f;
    const Recorded red = Record([&](UI::Canvas &cv) { Hud::DrawMessageSwap(cv, a, b, SD::Look::D, c); });
    CHECK(Has(red, tipAt(a.W).c_str()) && Has(red, "disc_white_70"));
    c.shown = 0.3f;
    CHECK(Has(Record([&](UI::Canvas &cv) { Hud::DrawMessageSwap(cv, a, b, SD::Look::D, c); }), tipAt(b.W).c_str()));
    // E and a one- to two-line swap draw too.
    const Hud::Flag two = Wire::LayoutMessageFlag(Wire::MessageRuns("Mewtwo and Mew", "faced Araquanid!", plates), 24, SD::Look::D, true);
    c = Hud::Clock();
    c.shown = 0.3f;
    CHECK(Has(Record([&](UI::Canvas &cv) { Hud::DrawMessageSwap(cv, a, two, SD::Look::D, c); }), "flag2_tile_60x124"));
    CHECK(Record([&](UI::Canvas &cv) { Hud::DrawMessageSwap(cv, a, b, SD::Look::E, c); }).ops > 0);
    // Message out: 0.3 s inCubic to -(W + 80); its opacity over the last two-thirds.
    c = Hud::Clock();
    c.shown = 0.f;
    CHECK(Hud::MessageOutMoving(c) && Has(Record([&](UI::Canvas &cv) { Hud::DrawMessageOut(cv, a, SD::Look::D, c); }), "flag_tile_60x82"));
    c.shown = 0.15f;   // mo = 0.125: still fully opaque, slid 12.5 % of the way
    CHECK(Has(Record([&](UI::Canvas &cv) { Hud::DrawMessageOut(cv, a, SD::Look::D, c); }), "flag_tile_60x82"));
    c.shown = 0.3f;
    CHECK(Record([&](UI::Canvas &cv) { Hud::DrawMessageOut(cv, a, SD::Look::D, c); }).slices.empty());
    c.shown = 0.35f;
    CHECK(!Hud::MessageOutMoving(c));
    c.reduced = true;   // a fade where it stands
    c.shown = 0.15f;
    CHECK(Has(Record([&](UI::Canvas &cv) { Hud::DrawMessageOut(cv, a, SD::Look::D, c); }), "flag_tile_60x82"));
    c.shown = 0.3f;
    CHECK(Record([&](UI::Canvas &cv) { Hud::DrawMessageOut(cv, a, SD::Look::D, c); }).slices.empty());
    UI::Record::BlockForTest().hostFlags = 0;
}

// --- A tester's device test of D (AYN Thor). Every recorded box the host is
// handed (it keeps a FontFit run inside its box) checked against its neighbours, at the 1080p and
// 720p display sizes, both fonts, long names, five languages: the gender sign clear of the name,
// the HP numbers clear of the EXP bar (and drawn after it), "PP" clear of its numbers, and the
// effectiveness line inside its pill, its plate and clear of the plate below. ---

struct Op35 { u8 op = 0; float x = 0, y = 0, w = 0, h = 0; u32 colour = 0; std::string s; };

template <typename Draw>
static std::vector<Op35> Ops35(Draw draw)
{
    using namespace OneScreen::UI;
    std::vector<Op35> out;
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
    draw(canvas);
    const Record::Slot &rs = block.slot[slot];
    const auto s16 = [](const u8 *p) { return (float)(int16_t)(p[0] | p[1] << 8) / 8.f; };
    // Alola Edge on a slice host is stretched onto the whole picture as recorded (BattleHud
    // EdgeBegin): undone here, so the boxes stay in D's own x / 4.8 (a uniform stretch keeps
    // every gap; the 1080p size below then stands for the 1800 px the layer used to fill).
    float sa = 1.f, sb = 0.f;
    Record::StretchOf(slot, sa, sb);
    for (u32 at = 0; at + 4 <= rs.used;)
    {
        const u8 *d = rs.data + at;
        const u32 size = (u32)d[1] * 4;
        if (size < 4 || at + size > rs.used) break;
        Op35 o;
        o.op = d[0];
        if (o.op == Record::OpText || o.op == Record::OpSlice || o.op == Record::OpFillRect)
        {
            o.x = s16(d + 4); o.y = s16(d + 6); o.w = s16(d + 8); o.h = s16(d + 10);
        }
        if (o.op == Record::OpFillRect) o.colour = (u32)d[12] | (u32)d[13] << 8 | (u32)d[14] << 16;
        if (o.op == Record::OpText || o.op == Record::OpSlice) o.s.assign((const char *)d + 20, d[3]);
        if (o.op == Record::OpText2)   // x, baseline, fit box (0: none), size
        {
            // x: the run's anchor (the host aligns it in its box: left 0x10, right 0x20, else centred).
            const float left = s16(d + 4), box = s16(d + 8);
            o.x = d[2] & 0x10 ? left : d[2] & 0x20 ? left + box : left + box / 2.f;
            o.y = s16(d + 6); o.w = box; o.h = s16(d + 10);
            o.s.assign((const char *)d + 24, d[3]);
            o.colour = (u32)d[2] | (u32)d[20] << 8;   // flags, weight / 10
        }
        if (sa != 1.f) { o.x = (o.x - sb) / sa; o.w /= sa; }
        out.push_back(o);
        at += size;
    }
    Record::Hide(&owner);
    return out;
}

// Edge on a slice host: its design-grid text (OpText2) as the box its letters fill (capitals and
// figures: 0.72 em over the baseline), so the checks below read it like the kit's OpText boxes.
static std::vector<Op35> EdgeText35(std::vector<Op35> ops)
{
    for (Op35 &o : ops)
    {
        if (o.op != OneScreen::UI::Record::OpText2) continue;
        const float size = o.h * 4.5f, box = o.w;
        const Hud::Cut cut = o.colour & 1 ? Hud::Cut::Italic : (o.colour >> 8) == 90 ? Hud::Cut::Medium : Hud::Cut::Bold;
        float w = Hud::TextW(o.s, size, cut) / 4.8f;
        if ((o.colour & 0x40) && w > box) w = box;
        if (o.colour & 0x20) o.x -= w;
        else if (!(o.colour & 0x10)) o.x -= w / 2.f;
        o.w = w;
        o.h = 0.72f * size / 4.5f;
        o.y -= o.h;
        o.op = OneScreen::UI::Record::OpText;
    }
    return ops;
}

static int Find35(const std::vector<Op35> &ops, u8 op, const std::string &s, int from = 0)
{
    for (int i = from; i < (int)ops.size(); i++)
        if (ops[i].op == op && ops[i].s == s) return i;
    return -1;
}

// A recorded box (plugin px, 1/8 precision) on a display of `sx` x `sy` device px per plugin px,
// its edges on whole device pixels (the host snaps runs to them); boxes that only touch are apart.
struct Dev35 { long x0, y0, x1, y1; };
static Dev35 Dev(const Op35 &o, float sx, float sy)
{
    return Dev35{ std::lround(o.x * sx), std::lround(o.y * sy), std::lround((o.x + o.w) * sx), std::lround((o.y + o.h) * sy) };
}
static Op35 Box35(float x, float y, float w, float h)   // a 1080p rect as an op box
{
    Op35 o;
    o.x = UI::Slices::SX(x); o.y = UI::Slices::SY(y); o.w = UI::Slices::SX(w); o.h = UI::Slices::SY(h);
    return o;
}
// The two display sizes the host draws at (1080p, 720p): device px per plugin px.
static const float Sizes35[2][2] = { { 1920.f / 400.f, 1080.f / 240.f }, { 1280.f / 400.f, 720.f / 240.f } };
static bool Apart35(const Op35 &a, const Op35 &b)
{
    for (const auto &k : Sizes35)
    {
        const Dev35 p = Dev(a, k[0], k[1]), q = Dev(b, k[0], k[1]);
        if (p.x0 < q.x1 && q.x0 < p.x1 && p.y0 < q.y1 && q.y0 < p.y1) return false;
    }
    return true;
}
static bool In35(const Op35 &a, const Op35 &area)
{
    for (const auto &k : Sizes35)
    {
        const Dev35 p = Dev(a, k[0], k[1]), q = Dev(area, k[0], k[1]);
        if (p.x0 < q.x0 || p.y0 < q.y0 || p.x1 > q.x1 || p.y1 > q.y1) return false;
    }
    return true;
}
static void Show35(const char *what, const Op35 &a, const Op35 &b)
{
    std::printf("  %s: \"%s\" x %.2f..%.2f y %.2f..%.2f vs \"%s\" x %.2f..%.2f y %.2f..%.2f\n", what, a.s.c_str(), a.x, a.x + a.w,
                a.y, a.y + a.h, b.s.c_str(), b.x, b.x + b.w, b.y, b.y + b.h);
}

// 1: the gender sign after the name, clear of it and of "Lv.", on every plate.
static void CheckGender35(const char *name, u8 gender, int &fails)
{
    Hud::HpPlate p;
    p.name = name; p.level = 100; p.gender = gender; p.hp = 40; p.maxHp = 40; p.exp = 500;
    for (int plate = 0; plate < 8; plate++)
    {
        const bool honey = plate >= 6;      // Honeycomb's foe and player plate
        const char *sign = honey ? (gender == 0 ? "hc_t_male_30" : "hc_t_female_30") : gender == 0 ? "gender_male_26" : "gender_female_26";
        const std::vector<Op35> ops = EdgeText35(Ops35([&](UI::Canvas &c) {
            if (plate == 6) Hud::DrawFoePlate(c, p, SD::Look::E, nullptr, 0);
            else if (plate == 7) Hud::DrawPlayerPlate(c, p, SD::Look::E, nullptr, 0);
            else if (plate == 0) Hud::DrawFoePlate(c, p, SD::Look::D, nullptr, 0);
            else if (plate == 1) Hud::DrawPlayerPlate(c, p, SD::Look::D, nullptr, 0);
            else Hud::DrawDoublesPlate(c, p, SD::Look::D, plate >= 4, plate & 1, nullptr, 0, 1.f, nullptr);
        }));
        const int n = Find35(ops, UI::Record::OpText, name), g = Find35(ops, UI::Record::OpSlice, sign);
        const int lv = Find35(ops, UI::Record::OpText, "Lv."), num = Find35(ops, UI::Record::OpText, "100");
        CHECK(n >= 0 && g >= 0 && lv >= 0 && num >= 0);
        if (n < 0 || g < 0 || lv < 0 || num < 0) { fails++; continue; }
        const bool ok = Apart35(ops[n], ops[g]) && ops[g].x >= ops[n].x + ops[n].w && Apart35(ops[g], ops[lv])
                        && ops[g].x + ops[g].w <= ops[lv].x && Apart35(ops[lv], ops[num]);
        if (!ok)
        {
            if (fails++ < 4)
            {
                std::printf("  plate %d:\n", plate);
                Show35("name vs sign", ops[n], ops[g]);
                Show35("sign vs Lv.", ops[g], ops[lv]);
                Show35("Lv. vs level", ops[lv], ops[num]);
            }
        }
        CHECK(ok);
    }
}

// 2: the player's HP numbers clear of the EXP bar, above it in z-order, inside the plate.
static void CheckHpNumbers35(u16 hp, u16 maxHp, int exp, int &fails)
{
    Hud::HpPlate p;
    p.name = "Kommo-o"; p.level = 100; p.gender = 0; p.hp = hp; p.maxHp = maxHp; p.exp = exp;
    for (bool slices : { true, false })
    {
        UI::Record::BlockForTest().hostFlags = (u32)UI::Record::HostDraws | (slices ? (u32)UI::Record::HostSlices : 0u);
        const std::vector<Op35> ops = EdgeText35(Ops35([&](UI::Canvas &c) { Hud::DrawPlayerPlate(c, p, SD::Look::D, nullptr, 0); }));
        const std::string cur = std::to_string(hp), max = "/" + std::to_string(maxHp);
        const int a = Find35(ops, UI::Record::OpText, cur), b = Find35(ops, UI::Record::OpText, max);
        // The EXP track (#0C1024, under the gauge) and the gauge's track (#0C1024, above).
        int bar = -1, gauge = -1;
        for (int i = 0; i < (int)ops.size(); i++)
            if (ops[i].op == UI::Record::OpFillRect && ops[i].colour == 0x24100Cu)
                (ops[i].y > UI::Slices::SY(1010.f) ? bar : gauge) = i;
        CHECK(a >= 0 && b >= 0 && bar >= 0 && gauge >= 0);
        if (a < 0 || b < 0 || bar < 0 || gauge < 0) { fails++; continue; }
        const Op35 plate = Box35(0.f, 942.f, 520.f, 104.f);
        const bool ok = Apart35(ops[a], ops[bar]) && Apart35(ops[b], ops[bar]) && a > bar && b > bar
                        && Apart35(ops[a], ops[gauge]) && Apart35(ops[b], ops[gauge]) && In35(ops[a], plate) && In35(ops[b], plate)
                        && Apart35(ops[a], ops[b]);
        if (!ok && fails++ < 4)
        {
            std::printf("  HP %s%s (exp %d, slices %d): numbers ops %d %d, EXP op %d\n", cur.c_str(), max.c_str(), exp, slices, a, b, bar);
            Show35("current vs EXP", ops[a], ops[bar]);
            Show35("max vs EXP", ops[b], ops[bar]);
            Show35("current vs gauge", ops[a], ops[gauge]);
        }
        CHECK(ok);
    }
    UI::Record::BlockForTest().hostFlags = UI::Record::HostDraws | UI::Record::HostSlices;
}

// The move page with every language's labels, long move names and assorted PP, at rest, cursor off.
static std::vector<Op35> MoveScene35(SD::Look look, const LangTexts &lang, int k, Hud::MovePlate moves[4], Hud::MoveLabels &ml)
{
    static const u8 pp[6][2] = { { 56, 56 }, { 5, 5 }, { 40, 40 }, { 10, 35 }, { 64, 64 }, { 8, 8 } };
    for (int e = 0; e < 4; e++) ml.effect[e] = lang.effect[e];
    ml.info = lang.info; ml.back = lang.back;
    for (int i = 0; i < 4; i++)
    {
        moves[i].name = LongMoves[i];
        moves[i].type = (u8)((k * 4 + i) % 18);
        moves[i].category = (u8)(i % 3);
        moves[i].effect = (u8)((k + i) % 4);
        moves[i].pp = pp[(k + i) % 6][0]; moves[i].maxPp = pp[(k + i) % 6][1];
    }
    return Ops35([&](UI::Canvas &c) { Hud::DrawMoves(c, moves, 4, ml, look, -1, AtRest(), 5.f); });
}

// 3: on every move plate, "PP" clear of its numbers (and left of them), both inside the plate, the
// numbers' right edge at 386.
static void CheckPP35(SD::Look look, const LangTexts &lang, int &fails)
{
    for (int k = 0; k < 6; k++)
    {
        Hud::MovePlate moves[4];
        Hud::MoveLabels ml;
        const std::vector<Op35> ops = EdgeText35(MoveScene35(look, lang, k, moves, ml));
        int from = 0;
        for (int i = 0; i < 4; i++)
        {
            const Op35 plate = Box35(1504.f, 662.f + 86.f * i, 416.f, 76.f);
            const std::string num = std::to_string(moves[i].pp) + "/" + std::to_string(moves[i].maxPp);
            const int label = Find35(ops, UI::Record::OpText, "PP", from), n = Find35(ops, UI::Record::OpText, num, from);
            CHECK(label >= 0 && n >= 0);
            if (label < 0 || n < 0) { fails++; break; }
            const bool ok = Apart35(ops[label], ops[n]) && ops[label].x + ops[label].w <= ops[n].x && In35(ops[label], plate)
                            && In35(ops[n], plate) && ops[n].x + ops[n].w <= UI::Slices::SX(1504.f + 386.f) + 0.5f;
            if (!ok && fails++ < 4) { std::printf("  %s plate %d:\n", lang.code, i); Show35("PP vs numbers", ops[label], ops[n]); }
            CHECK(ok);
            from = std::max(label, n) + 1;
        }
    }
}

// E (Honeycomb): each bar (hc_bar_<type>_486x84 at the spec's ring positions, on the design grid
// x / 4.5 - 13.33) carries its name, "PP" left of its numbers and the effectiveness label, every
// anchor inside the bar.
static void CheckMovesE(const LangTexts &lang, int &fails)
{
    static const float bx[4] = { 968.1f, 944.3f, 958.3f, 1018.8f }, by[4] = { 622.f, 718.f, 814.f, 910.f };
    const auto X = [](float v) { return v / 4.5f - 40.f / 3.f; };
    static const char *const slugs[18] = { "normal", "fighting", "flying", "poison", "ground", "rock", "bug", "ghost", "steel",
                                           "fire", "water", "grass", "electric", "psychic", "ice", "dragon", "dark", "fairy" };
    for (int k = 0; k < 6; k++)
    {
        Hud::MovePlate moves[4];
        Hud::MoveLabels ml;
        const std::vector<Op35> ops = MoveScene35(SD::Look::E, lang, k, moves, ml);
        int from = 0;
        for (int i = 0; i < 4; i++)
        {
            const float l = X(bx[i]), r = X(bx[i] + 486.f), t = by[i] / 4.5f, b = (by[i] + 84.f) / 4.5f;
            const auto in = [&](const Op35 &o) { return o.x >= l - 0.2f && o.x <= r + 0.2f && o.y >= t && o.y <= b; };
            const std::string num = std::to_string(moves[i].pp) + "/" + std::to_string(moves[i].maxPp);
            const int bar = Find35(ops, UI::Record::OpSlice, std::string("hc_bar_") + slugs[moves[i].type % 18] + "_486x84", from);
            const int label = Find35(ops, UI::Record::OpText2, "PP", from), n = Find35(ops, UI::Record::OpText2, num, from);
            const int eff = Find35(ops, UI::Record::OpText2, ml.effect[moves[i].effect], from);
            const int name = Find35(ops, UI::Record::OpText2, moves[i].name, from);
            const bool found = bar >= 0 && label >= 0 && n >= 0 && eff >= 0 && name >= 0;
            CHECK(found);
            if (!found) { if (fails++ < 4) std::printf("  E %s bar %d: bar %d PP %d num %d eff %d name %d\n", lang.code, i, bar, label, n, eff, name); break; }
            const bool ok = in(ops[label]) && in(ops[n]) && in(ops[eff]) && in(ops[name]) && ops[label].x < ops[n].x
                            && ops[name].x < ops[eff].x && ops[n].y < ops[eff].y;
            if (!ok && fails++ < 4) std::printf("  E %s bar %d: an anchor outside its bar (PP %.1f num %.1f eff %.1f name %.1f)\n", lang.code, i, ops[label].x, ops[n].x, ops[eff].x, ops[name].x);
            CHECK(ok);
            from = std::max({ bar, label, n, eff, name }) + 1;
        }
    }
}

// 4: the effectiveness text inside its pill, the pill inside the plate, both above the plate below
// (drawn after it; its selected slice reaches 14 px over its own top, and it leans 30 px left).
static void CheckEffect35(SD::Look look, const LangTexts &lang, int &fails)
{
    for (int k = 0; k < 6; k++)
    {
        Hud::MovePlate moves[4];
        Hud::MoveLabels ml;
        const std::vector<Op35> ops = EdgeText35(MoveScene35(look, lang, k, moves, ml));
        int from = 0;
        for (int i = 0; i < 4; i++)
        {
            const float plateY = 662.f + 86.f * i;
            const Op35 plate = Box35(1504.f, plateY, 416.f, 76.f), below = Box35(1504.f - 30.f, plateY + 86.f - 14.f, 446.f, 90.f);
            const int eff = Find35(ops, UI::Record::OpText, ml.effect[moves[i].effect], from);
            CHECK(eff >= 0);
            if (eff < 0) { fails++; break; }
            int pill = -1;
            for (int j = eff - 1; j >= from && pill < 0; j--)
                if (ops[j].op == UI::Record::OpFillRect && ops[j].colour == 0x2B1814u) pill = j;
            CHECK(pill >= 0);
            if (pill < 0) { fails++; break; }
            bool ok = In35(ops[eff], ops[pill]) && In35(ops[pill], plate);
            if (i < 3) ok = ok && Apart35(ops[eff], below) && Apart35(ops[pill], below);
            if (!ok && fails++ < 4) { std::printf("  %s plate %d:\n", lang.code, i); Show35("effect vs pill", ops[eff], ops[pill]); }
            CHECK(ok);
            from = eff + 1;
        }
    }
}

static void TestJob35Polish(void)
{
    static UI::GameAssets assets;
    const std::vector<u8> file = MakeWideFont();
    std::string error;
    const bool loaded = assets.font.Load([&file](u32 at, void *dst, u32 n) {
        if ((size_t)at + n > file.size()) return false;
        std::memcpy(dst, &file[at], n);
        return true;
    }, (u32)file.size(), error);
    CHECK(loaded);
    UI::Record::BlockForTest().hostFlags = UI::Record::HostDraws | UI::Record::HostSlices;
    static const char *const names[] = { "Crabominable", "Fletchinder", "Kommo-o", "Primarina", "Ambipom", "WWWWWWWWWWWW",
                                         "Pikachu", "Mew", "Nidoran\xE2\x99\x82", "Kapu-Riki", "Lucario" };
    int fails[4] = {};
    for (int font = 0; font < 2; font++)
    {
        UI::PublishGameAssets(font == 1 && loaded ? &assets : nullptr);
        for (const char *name : names)
            for (u8 g = 0; g < 2; g++)
                CheckGender35(name, g, fails[0]);
        for (int exp : { 0, 340, 1000 })
        {
            CheckHpNumbers35(999, 999, exp, fails[1]);
            CheckHpNumbers35(70, 70, exp, fails[1]);
            CheckHpNumbers35(8, 214, exp, fails[1]);
        }
        // D's plates; E (Honeycomb) draws its bars on the design grid (CheckMovesE).
        for (const LangTexts &lang : Langs)
        {
            CheckPP35(SD::Look::D, lang, fails[2]);
            CheckEffect35(SD::Look::D, lang, fails[3]);
            CheckMovesE(lang, fails[2]);
        }
    }
    UI::PublishGameAssets(nullptr);
    UI::Record::BlockForTest().hostFlags = 0;
    std::printf("battle_hud_test job 35: failing cases: gender sign %d, HP numbers / EXP %d, PP %d, effectiveness %d\n",
                fails[0], fails[1], fails[2], fails[3]);
}

// --- The marks beside the plates (battle-additions, Part 1) ---

static void TestMarks(void)
{
    UI::Record::BlockForTest().hostFlags = UI::Record::HostDraws | UI::Record::HostSlices;
    // Nothing to show: no tray.
    Hud::TrayPill q[Hud::TrayMax];
    Hud::HpPlate none;
    none.name = "Rowlet"; none.level = 5; none.hp = 9; none.maxHp = 20;
    CHECK(Hud::PlateTray(none, SD::Look::D, true, -1, false, q) == 0);
    CHECK(Hud::TrayLeft(none, SD::Look::D, true, -1, false) == 1920.f);

    for (SD::Look look : { SD::Look::D, SD::Look::E })
        for (int foe = 0; foe < 2; foe++)
            for (int row = -1; row < 2; row++)
                for (int rail = 0; rail < 2; rail++)
                    for (int changed = 0; changed <= 7; changed++)
                        for (int first = 0; first < 8; first++)
                        {
                            Hud::HpPlate p = none;
                            p.status = first & 1 ? 1 + changed % 5 : 0;
                            p.pokerus = (first & 2) != 0;
                            p.hiddenAbility = (first & 4) != 0;
                            for (int i = 0; i < changed; i++) p.stages[i] = i % 2 ? -6 : 6;
                            const int n = Hud::PlateTray(p, look, foe != 0, row, rail != 0, q);
                            const int ones = (p.status != 0) + p.pokerus + p.hiddenAbility;
                            // Doubles: two rows of three; more than six become five and "...".
                            CHECK(n == ones + (row >= 0 && changed > 6 ? 6 : changed));
                            const UI::Rect box = row < 0 ? (foe ? Hud::FoePlateBox(rail != 0, look) : Hud::PlayerPlateBox(look))
                                                         : Hud::DoublesPlateBox(foe != 0, row, rail != 0, look);
                            float lo = 1e9f, hi = -1e9f;
                            for (int i = 0; i < n; i++)
                            {
                                lo = std::min(lo, q[i].y); hi = std::max(hi, q[i].y + q[i].h);
                                CHECK(UI::Slices::Find(q[i].slice) != nullptr);
                                CHECK(q[i].x >= 0.f && q[i].x + q[i].w <= 1920.f && q[i].y >= 0.f && q[i].y + q[i].h <= 1080.f);
                                // Inside the layer it is drawn on, with 4 px to spare for its shadow.
                                const float l = q[i].x / 4.5f - 40.f / 3.f, t = q[i].y / 4.5f;
                                CHECK(l >= box.x + 1 && l + q[i].w / 4.5f <= box.Right() - 0.f);
                                CHECK(t >= box.y && t + q[i].h / 4.5f <= box.Bottom());
                                for (int k = 0; k < i; k++)     // no two pills touch
                                    CHECK(q[i].x >= q[k].x + q[k].w + 5.9f || q[k].x >= q[i].x + q[i].w + 5.9f
                                          || q[i].y >= q[k].y + q[k].h + 5.9f || q[k].y >= q[i].y + q[i].h + 5.9f);
                            }
                            // The status is the pill nearest the plate.
                            if (p.status != 0)
                                for (int i = 1; i < ones; i++) CHECK(foe ? q[0].x > q[i].x : q[0].x < q[i].x);
                            // The stats read left to right, whichever side.
                            for (int i = ones + 1; i < n; i++)
                                CHECK(q[i].y > q[i - 1].y || q[i].x > q[i - 1].x);
                            // Centred on the spec's line, but for Honeycomb's under the foe's party row.
                            if (n > 0 && row < 0 && !(foe && rail && look == SD::Look::E))
                            {
                                const float mid = look == SD::Look::D ? (foe ? 130.f : 994.f) : foe ? 92.f : 984.f;
                                CHECK(std::fabs((lo + hi) * 0.5f - mid) < 0.6f);
                            }
                        }

    // What is drawn: the pills, the star, the ball; the status's colour round the gauge; nothing without marks.
    Hud::HpPlate p = none;
    p.gender = 0; p.status = 4; p.shiny = p.hiddenAbility = p.pokerus = p.caught = true; p.stages[0] = 2; p.stages[1] = -1;
    for (SD::Look look : { SD::Look::D, SD::Look::E })
    {
        const Recorded with = Record([&](UI::Canvas &c) { Hud::DrawFoePlate(c, p, look, nullptr, 0); Hud::DrawPlayerPlate(c, p, look, nullptr, 0); });
        for (const char *want : { "mark_brn_40", "mark_ha_28", "mark_pkrs_28", "mark_up_26", "mark_down_26", "mark_shiny_28", "ball_ok_26" })
            CHECK(Has(with, want));
        const Recorded two = Record([&](UI::Canvas &c) { Hud::DrawDoublesPlate(c, p, look, false, 0, nullptr, 0); });
        CHECK(Has(two, "mark_brn_40") && Has(two, "mark_shiny_28"));
        const Recorded plain = Record([&](UI::Canvas &c) { Hud::DrawFoePlate(c, none, look, nullptr, 0); Hud::DrawPlayerPlate(c, none, look, nullptr, 0); });
        for (const char *no : { "mark_brn_40", "mark_ha_28", "mark_pkrs_28", "mark_up_26", "mark_down_26", "mark_shiny_28", "ball_ok_26" })
            CHECK(!Has(plain, no));
    }
    // From the game's data: a cured Pokerus shows nothing, the unknown status 7 neither.
    Wire::PlateData d;
    d.name = "Rowlet"; d.level = 5; d.hp = d.maxHp = 20; d.status = 5; d.pokerus = 0x10; d.stages[4] = -3;
    CHECK(Wire::HudPlate(d).status == 5 && !Wire::HudPlate(d).pokerus && Wire::HudPlate(d).stages[4] == -3);
    d.pokerus = 0x12; d.status = 7;
    CHECK(Wire::HudPlate(d).status == 0 && Wire::HudPlate(d).pokerus);
    CHECK(!Hud::SameMarks(p, none) && Hud::SameMarks(p, p));
    UI::Record::BlockForTest().hostFlags = 0;
}

// --- The power button, Z-Moves and 0 PP (battle-additions, Part 2) ---

static void TestPower(void)
{
    UI::Record::BlockForTest().hostFlags = UI::Record::HostDraws | UI::Record::HostSlices;
    Hud::MovePlate m[4];
    const char *names[4] = { "Menacing Moonraze Maelstrom", "Swords Dance", "Leaf Blade", "Tackle" };
    for (int i = 0; i < 4; i++) { m[i].name = names[i]; m[i].type = (u8)(i * 3); m[i].category = 1; m[i].effect = 1; m[i].pp = 5; m[i].maxPp = 10; }
    m[0].z = 1; m[1].z = 2; m[2].pp = 0;
    const char *slug[4] = { "", "mega", "z", "burst" };
    for (SD::Look look : { SD::Look::D, SD::Look::E })
    {
        const bool d = look == SD::Look::D;
        for (int kind = 0; kind < 4; kind++)
            for (int on = 0; on < 2; on++)
            {
                Hud::PowerButton b;
                if (kind == 0 && on) continue;
                b.kind = (u8)kind; b.on = on != 0; b.label = "Mega Evolve";
                const Recorded r = Record([&](UI::Canvas &c) { Hud::DrawMoves(c, m, 4, Hud::MoveTr(), look, 0, AtRest(), 5.f, b); });
                for (const std::string &name : r.slices)
                {
                    if (UI::Slices::Find(name.c_str()) == nullptr) std::printf("  unknown slice %s\n", name.c_str());
                    CHECK(UI::Slices::Find(name.c_str()) != nullptr);
                }
                const std::string icon = std::string(d ? "power_icon_" : "hc_power_icon_") + slug[kind] + (on ? "_on" : "_off") + (d ? "_50" : "_58");
                CHECK(Has(r, icon.c_str()) == (kind != 0));
                CHECK(Has(r, "button_R_40") == (kind != 0));
                CHECK(Has(r, d ? "power_on_290x92_sel" : "hc_power_on_214_sel") == (kind != 0 && on));
                CHECK(Has(r, d ? "power_off_290x92" : "hc_power_off_214") == (kind != 0 && !on));
                // The gold edge and the tint follow the power; the 0 PP plate is grey either way.
                CHECK(Has(r, d ? "move_zrim_416x76" : "hc_bar_zrim_486x84") == (kind != 0 && on));
                CHECK(Has(r, d ? "move_veil_416x76" : "hc_bar_veil_486x84") == (kind != 0 && on));
                CHECK(Has(r, d ? "move_steel_416x76_nopp" : "hc_bar_steel_486x84_nopp") || Has(r, d ? "move_bug_416x76_nopp" : "hc_bar_bug_486x84_nopp"));
            }
        // The button and its glow lie inside the page's layer.
        const UI::Rect box = Hud::MovesBox(look);
        const float l = (d ? 1150.f : 1562.f) / 4.5f - 40.f / 3.f, t = (d ? 769.f : 668.f) / 4.5f;
        CHECK(l >= box.x && t >= box.y);
    }
    UI::Record::BlockForTest().hostFlags = 0;
}

// A wide list's clip put back to the layer's box must not cut what lies past its sides; a plain
// list's still does. Dock moves everything, stretched or not.
static void TestWideClip(void)
{
    UI::Record::BlockForTest().hostFlags = UI::Record::HostDraws | UI::Record::HostSlices;
    const auto clipOf = [](bool wide, float dock, float &x, float &w)
    {
        const Recorded r = Record([&](UI::Canvas &c)
        {
            if (wide) UI::Record::Wide(c.RecordSlot());
            if (dock != 0.f) UI::Record::Dock(c.RecordSlot(), dock);
            c.SetClip(UI::Rect{ 0, 0, 400, 240 });
        });
        x = r.clipX; w = r.clipW;
    };
    float x, w;
    clipOf(false, 0.f, x, w); CHECK(x == 0.f && w == 400.f);
    clipOf(true, 0.f, x, w);  CHECK(x <= -100.f && x + w >= 500.f);
    clipOf(false, 27.f, x, w); CHECK(x <= -100.f && x + w >= 500.f);
    UI::Record::BlockForTest().hostFlags = 0;
}

int main(void)
{
    TestTable();
    TestWideClip();
    TestMarks();
    TestPower();
    TestRecording();
    TestLayouts();
    TestRouting();
    TestMotion();
    TestTargetWiring();
    TestTargetGate();
    TestHpSliver();
    TestPlateWiring();
    TestRailWiring();
    TestEggRail();
    TestStripNameBox();
    TestCommandPrompt();
    TestMessageWiring();
    TestOpponentPartySetting();
    TestPlateEntry();
    TestLagFollow();
    TestFlagSwapAndOut();
    TestJob35Polish();
    if (s_failures != 0)
    {
        std::printf("battle_hud_test: %d failure(s)\n", s_failures);
        return 1;
    }
    std::printf("battle_hud_test: ok (slices, recording, layouts x 2 looks x 2 fonts x 5 languages, routing, motion; 27c wiring: targets, gate, plates, rails, messages; 27d/27e: foe rail on opponent_party, plate entrance, lag follow-down, flag swap and out; 35: gender sign, HP numbers / EXP, PP, effectiveness at 1080p and 720p)\n");
    return 0;
}
