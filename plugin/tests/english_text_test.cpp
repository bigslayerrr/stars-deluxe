// Host test for the texts in the player's language: the Current look's Party,
// Summary, move learning, Bag, level card, PC, details, Marking, Pokedex, search, name keyboard, Ride
// Pager and shop, drawn as the HD hosts get them, with the shipped lang/ files.
//   1. nothing an English player reads is left in de / es / it / pt-BR (names in the views start with '~')
//   2. no text is cut short in any language, and none is squeezed below half its width
//   3. no text lies over another; button hints stay inside their screen, don't touch each other, and a tap on one presses its button
//   ./english_text_test DUMP    prints every English text with its place (to compare two trees)
// The files that need the console are cut from the sources (cut.py): what runs is what ships.
#include "Lang.hpp"
#include "Screens/BagList.hpp"
#include "Screens/BoxesGrid.hpp"
#include "Screens/KeyboardGrid.hpp"
#include "Screens/MoveLearnMenu.hpp"
#include "Screens/PartyMenu.hpp"
#include "Screens/PokedexList.hpp"
#include "Screens/RidePager.hpp"
#include "UI/GameAssets.hpp"
#include "UI/Layout.hpp"
#include "UI/Record.hpp"
#include "UI/Theme.hpp"
#include "Widescreen.hpp"

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <cstring>
#include <functional>
#include <map>
#include <memory>
#include <set>
#include <string>
#include <vector>

using namespace OneScreen;
using namespace OneScreen::Screens;
namespace T = OneScreen::UI::Theme;

static int s_checks = 0, s_fail = 0;
static std::string s_what;
#define CHECK(c) do { s_checks++; if (!(c)) { s_fail++; std::printf("FAIL %s:%d: %s [%s]\n", __FILE__, __LINE__, #c, s_what.c_str()); } } while (0)

namespace OneScreen
{
    namespace UI { static std::string AssetTypeName(u8) { return "~Type"; } }
    namespace Details {
        static bool OnlineTradeBoxActive(void) { return false; }
#include "build/en_details.inc"
    }
    namespace Search_ {
#include "build/en_search.inc"
    }
    namespace Entry_ {
#include "build/en_entry.inc"
    }
    namespace Marks_ {
#include "build/en_marks.inc"
    }
    namespace Shop_ {
#include "build/en_shop.inc"
    }
}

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
static UI::GameAssets s_assets;

struct Shown { std::string text; int x, y, w, h; bool fit; };
struct Scene { std::string name; UI::Rect area; std::function<void(UI::Canvas &)> draw; std::function<u32(int, int)> tap; };

static std::vector<Shown> Record(const Scene &scene, std::vector<T::PromptHit> *hits)
{
    namespace R = UI::Record;
    std::vector<Shown> out;
    static std::vector<u8> pixels(400 * 240 * 3, 0);
    const UI::Surface surface{ pixels.data(), 3, 400 * 3, UI::PixelFormat::BGR8, 400, 240 };
    static int owner = 0;
    const int slot = R::Begin(&owner, UI::Rect{ 0, 0, 400, 240 }, 0);
    CHECK(slot >= 0);
    if (slot < 0) return out;
    UI::Canvas canvas(surface);
    canvas.SetRecord(slot);
    if (hits) T::CapturePrompts(hits);
    scene.draw(canvas);
    T::CapturePrompts(nullptr);
    const R::Slot &s = R::BlockForTest().slot[slot];
    CHECK((s.flags & R::SlotOverflow) == 0);
    for (u32 at = 0; at + 4 <= s.used;)
    {
        const u8 *d = s.data + at;
        const u32 size = (u32)d[1] * 4;
        if (size < 4 || at + size > s.used) break;
        if (d[0] == R::OpText)
        {
            s16 r[4];
            std::memcpy(r, d + 4, 8);
            out.push_back({ std::string((const char *)d + 20, d[3]), r[0] / 8, r[1] / 8, r[2] / 8, r[3] / 8, (d[2] & R::FontFit) != 0 });
        }
        at += size;
    }
    R::Hide(&owner);
    return out;
}

static PartyMonView Mon(const char *name, const char *item, u16 hp, u32 status)
{
    PartyMonView m;
    m.valid = true;
    m.name = name; m.species = "~Species"; m.item = item; m.itemId = item[0] ? 1 : 0;
    m.level = 100; m.maxHp = 200; m.hp = hp; m.status = status; m.gender = 1;
    m.ability = "~Ability"; m.nature = "~Nature"; m.hiddenAbility = true;
    for (int i = 0; i < 4; i++) { m.moves[i] = (u16)(10 + i); m.pp[i] = 10; m.moveNames[i] = "~Move"; }
    return m;
}

static std::string Tr(const char *key, const char *english) { return Lang::Get(key, english); }

static std::vector<Scene> Scenes(void)
{
    std::vector<Scene> out;
    const auto add = [&](const std::string &name, const UI::Rect &area, std::function<void(UI::Canvas &)> draw,
                         std::function<u32(int, int)> tap = nullptr) { out.push_back({ name, area, draw, tap }); };

    // --- Party ---
    PartyView pv;
    pv.mons = { Mon("~One", "", 200, 1), Mon("~Two", "~Item", 0, 0), Mon("~Three", "", 50, 2), Mon("~Four", "~Item", 90, 3),
                Mon("~Five", "", 100, 4), Mon("~Six", "", 100, 5) };
    const auto party = [&](const std::string &name, const PartyView &v) { add("party " + name, PartyArea, [v](UI::Canvas &c) { DrawParty(c, v); }); };
    party("list", pv);
    { PartyView v = pv; v.cursor = 1; party("list, item", v); }
    { PartyView v; party("reading", v); }
    { PartyView v = pv; v.page = PartyPage::Swap; v.swapFrom = 0; v.cursor = 2; party("swap", v); }
    for (int b = 1; b <= 2; b++) { PartyView v = pv; v.battlePrompts = b; party("battle " + std::to_string(b), v); }
    for (int c = 0; c < 2; c++) { PartyView v = pv; v.page = PartyPage::Menu; v.cursor = c; party("menu " + std::to_string(c), v); }
    for (int p = 0; p < 4; p++)
        for (bool give : { false, true })
        {
            PartyView v = pv;
            v.page = PartyPage::Items; v.pocket = (PartyPocket)p; v.giving = give;
            party("items " + std::to_string(p) + (give ? " give" : " use"), v);
        }
    {
        PartyView v = pv;
        v.page = PartyPage::Ask;
        v.ask.title = "~Question";
        v.ask.choices = { PartyChoice{ "Yes" }, PartyChoice{ "No" } };
        party("ask yes no", v);
        v.ask.choices = { PartyChoice{ "~Move" }, PartyChoice{ "Cancel" } };
        party("ask which", v);
    }

    // --- Summary ---
    SummaryView sv;
    sv.mon = Mon("~Name", "", 200, 1); sv.pos = 1; sv.count = 6;
    const u8 ivs[6] = { 31, 30, 29, 16, 1, 0 };
    for (int i = 0; i < 6; i++) { sv.mon.ivs[i] = ivs[i]; sv.mon.evs[i] = 85; }
    const auto summary = [&](const std::string &name, const SummaryView &v) { add("summary " + name, PartyArea, [v](UI::Canvas &c) { DrawSummary(c, v); }); };
    summary("details", sv);
    { SummaryView v = sv; v.judge = true; summary("judge", v); v.mon.hyperTrained[5] = true; summary("hyper", v); }
    for (int cycles : { 60, 20, 8, 1 }) { SummaryView v = sv; v.mon.egg = true; v.mon.hatchCycles = (u8)cycles; summary("egg " + std::to_string(cycles), v); }
    { SummaryView v; v.count = 6; summary("not read", v); }

    // --- Learning a move ---
    {
        LearnSnapshot snap;
        snap.stage = LearnStage::Ask;
        snap.monName = "~Name";
        snap.level = 100;
        for (int i = 0; i < 4; i++) { snap.moves[i].move = (u16)(10 + i); snap.moves[i].name = "~Old"; snap.moves[i].power = 40; snap.moves[i].accuracy = 100; snap.moves[i].pp = snap.moves[i].maxPp = 10; }
        snap.moveCount = 4;
        snap.newMove = snap.moves[0]; snap.newMove.move = 99; snap.newMove.name = "~New";
        for (int skip = 0; skip < 2; skip++)
            for (int page = 0; page < 5; page++)
            {
                auto menu = std::make_shared<MoveLearnMenu>();
                for (u32 i = 0; i < MoveLearnMenu::ShowFrames; i++) menu->Update(snap, 0);
                if (skip) menu->Update(snap, LearnKeys::DUp);
                if (page >= 1) menu->Update(snap, LearnKeys::A);
                if (page >= 2) menu->Update(snap, LearnKeys::A);
                if (page == 3) menu->ActionDone(true);
                if (page == 4) menu->ActionDone(false);
                add("learn " + std::to_string(skip) + "." + std::to_string(page), menu->Area(), [menu, snap](UI::Canvas &c) { menu->Draw(c, snap); });
            }
    }

    // --- Bag ---
    BagView bv;
    bv.tab = 1; bv.tabs = BagTabCount;
    for (int i = 0; i < 9; i++) { bv.names.push_back("~Item"); bv.items.push_back(BagItem{ (u16)(17 + i), 9, false }); }
    bv.cursor = 3; bv.description = "~Words ~words";
    for (int i = 0; i < 6; i++) { BagMon m; m.name = "~Name"; m.level = 50; m.maxHp = 100; m.hp = i == 5 ? 0 : 50; m.status = (u32)i; bv.party.push_back(m); }
    const auto bag = [&](const std::string &name, const BagView &v) {
        const BagMode mode = v.mode; const int tabs = v.tabs, count = (int)v.commands.size();
        add("bag " + name, BagArea, [v](UI::Canvas &c) { DrawBag(c, v); }, v.card.on ? std::function<u32(int, int)>() : [=](int x, int y) -> u32 {
            const BagHit h = BagHitTest(x, y, mode, count, 6, tabs);
            return h.kind == BagHit::PromptA ? 1u + (u32)T::Button::A : h.kind == BagHit::PromptB ? 1u + (u32)T::Button::B
                 : h.kind == BagHit::TabLeft ? 1u + (u32)T::Button::L : h.kind == BagHit::TabRight ? 1u + (u32)T::Button::R : 0u; });
    };
    for (int tabs : { BagTabCount - 1, (int)BagTabCount }) { BagView v = bv; v.tabs = tabs; v.mode = BagMode::List; bag("list " + std::to_string(tabs), v); }
    {
        BagView v = bv;
        v.mode = BagMode::Menu; v.commands = { BagCommand::Use, BagCommand::Give, BagCommand::FreeSpace, BagCommand::Cancel };
        v.menuTitle = Lang::Fill(Tr("bag.ask.what_with", "What do you want to do with the {item}?"), { { "item", "~Item" } });
        bag("menu", v);
        v.commands = { BagCommand::On, BagCommand::Off, BagCommand::ReturnToPocket, BagCommand::Cancel }; bag("menu 2", v);
        v.commands = { BagCommand::Yes, BagCommand::No }; bag("yes no", v);
        v.commands.clear(); v.mode = BagMode::Pick; v.partyCursor = 2;
        v.pickQuestion = BagPickQuestion(17); bag("use on", v);
        v.pickQuestion = BagPickQuestion(328); bag("teach", v);
        for (BagMon &m : v.party) m.showLevel = true;
        bag("candy", v);
        v.party = bv.party; v.pickQuestion.clear();
        v.card.on = true; v.card.name = "~Name"; v.card.levelBefore = 99; v.card.levelAfter = 100;
        for (int i = 0; i < 6; i++) { v.card.before[i] = 100; v.card.after[i] = 102; }
        bag("level", v); v.card.presses = 2; bag("level, last", v);
    }

    // --- PC ---
    BoxesView xv;
    xv.boxName = "~Box"; xv.unlocked = 8;
    xv.slots[1] = "~Mon"; xv.party[0] = "~Mon";
    for (int i = 0; i < 32; i++) xv.boxNames[i] = "~Box";
    const auto boxes = [&](const std::string &name, const BoxesView &v) {
        add("pc " + name, BoxesArea, [v](UI::Canvas &c) { DrawBoxes(c, v); }, [v](int x, int y) -> u32 {
            const BoxesHit h = BoxesHitTest(v, x, y);
            if (h.kind == BoxesHit::PrevBox) return 1u + (u32)T::Button::L;
            if (h.kind == BoxesHit::NextBox) return 1u + (u32)T::Button::R;
            if (h.kind != BoxesHit::Key) return 0;
            const u32 k = (u32)h.index;
            return 1u + (u32)(k == BoxesKeyA ? T::Button::A : k == BoxesKeyB ? T::Button::B : k == BoxesKeyX ? T::Button::X : k == BoxesKeyY ? T::Button::Y
                              : k == BoxesKeyL ? T::Button::L : T::Button::R); });
    };
    for (u32 cursor : { 0u, 1u, (u32)BoxSlots, (u32)BoxCursorName, (u32)BoxCursorBoxList }) { BoxesView v = xv; v.cursor = cursor; boxes("cursor " + std::to_string(cursor), v); }
    for (int known = 0; known < 2; known++)
        for (u32 cursor : { 0u, (u32)BoxCursorBoxList })
        {
            BoxesView v = xv;
            v.mode = BoxMode::Carrying; v.held = known ? "~Mon" : ""; v.cursor = cursor;
            boxes("carrying " + std::to_string(known) + " " + std::to_string(cursor), v);
        }
    { BoxesView v = xv; v.picker = true; boxes("picker", v); }
    for (BoxMode m : { BoxMode::Modal, BoxMode::Unknown }) { BoxesView v = xv; v.mode = m; boxes("mode " + std::to_string((int)m), v); }
    // The footer's whole line (without the HD hosts' prompts it is one text).
    for (BoxMode m : { BoxMode::Idle, BoxMode::Carrying, BoxMode::Modal, BoxMode::Unknown })
        for (u32 cursor : { 1u, (u32)BoxCursorBoxList })
        {
            BoxesView v = xv;
            v.mode = m; v.cursor = cursor;
            add("pc footer " + std::to_string((int)m) + " " + std::to_string(cursor), BoxesArea, [v](UI::Canvas &c) {
                T::TextStyle s; s.size = T::TextSize::Small; const std::string t = BoxesFooter(v);
                T::DrawText(c, t, UI::Rect{ 0, 0, T::MeasureText(t, s.size) + 8, 16 }, s); });
        }
    add("pc badge", BoxesBadgeArea, [](UI::Canvas &c) { DrawBoxesBadge(c); });
    {
        BoxDetails d;
        d.name = "~Name"; d.level = "100"; d.dex = "722"; d.species = "~Species"; d.ot = "~Trainer"; d.hp = "120"; d.hpMax = "200";
        for (std::string &s : d.stats) s = "150";
        d.nature = "~Nature"; d.ability = "~Ability";
        for (std::string &s : d.moves) s = "~Move";
        add("details", Details::InfoArea, [d](UI::Canvas &c) { Details::DrawInfo(c, d); });
        add("details moves", Details::SideArea, [d](UI::Canvas &c) { Details::DrawSide(c, d); });
        for (std::string &s : d.judge) s = "~Best";
        add("details judge", Details::SideArea, [d](UI::Canvas &c) { Details::DrawSide(c, d); });
    }
    for (int cursor : { 0, 6, 7 }) { Marks_::Marks m; m.cursor = cursor; add("marking " + std::to_string(cursor), Marks_::Area, [m](UI::Canvas &c) { Marks_::Draw(c, m); }); }

    // --- Pokedex ---
    DexView dv;
    dv.evaluation = true;
    for (int i = 0; i < DexKinds; i++) { dv.open[i] = true; dv.counts[i].seen = dv.counts[i].caught = dv.counts[i].total = 403; }
    const auto dex = [&](const std::string &name, const DexView &v) {
        std::function<u32(int, int)> tap;
        if (v.screen == DexScreen::Top || v.screen == DexScreen::List)
            tap = [v](int x, int y) -> u32 { const DexTap t = PokedexHitTest(v, x, y); return t.kind == DexTap::PromptA ? 1u + (u32)T::Button::A : t.kind == DexTap::PromptB ? 1u + (u32)T::Button::B : 0u; };
        add("dex " + name, PokedexArea(v.screen), [v](UI::Canvas &c) { DrawPokedex(c, v); }, tap);
    };
    dv.screen = DexScreen::Top;
    for (int i = 0; i < DexTopRows; i++) { dv.topCursor = i; dex("top " + std::to_string(i), dv); }
    std::vector<DexRow> rows(12);
    for (int i = 0; i < 12; i++) { rows[i].number = (u16)(i + 1); rows[i].state = (DexState)(i % 3); if (i % 3) rows[i].name = "~Mon"; }
    for (int k = 0; k < DexKinds; k++)
    {
        dv.dex = (DexKind)k;
        dv.screen = DexScreen::List; dv.window = MakeDexWindow(rows, 3, DexListRows); dex("list " + std::to_string(k), dv);
        dv.screen = DexScreen::Grid; dv.window = MakeDexWindow(rows, 3, DexGridRows); dex("grid " + std::to_string(k), dv);
    }
    dv.screen = DexScreen::Entry;
    for (int i = 0; i < 3; i++) { dv.window = MakeDexWindow(rows, i, 1); dex("entry " + std::to_string(i), dv); }
    dv.infoHidden = true; dex("entry, hidden", dv);
    {
        Search_::Search s;
        s.on = true;
        for (int i = 0; i < 7; i++) { s.labels[i] = "~Row"; s.values[i] = "~Value"; s.usable[i] = true; }
        s.cursor = 1;
        add("search", Search_::Area, [s](UI::Canvas &c) { Search_::Draw(c, s); });
        Search_::Search p = s;
        p.picker = true; p.title = "~TITLE"; p.rowCount = 5; p.pickCursor = 2;
        for (int i = 0; i < 7; i++) { p.rows[i] = "~Row"; p.rowAlpha[i] = 255; p.rowType[i] = 0xFF; }
        add("search picker", Search_::Area, [p](UI::Canvas &c) { Search_::Draw(c, p); });
        s.ask = true; s.ask1 = "~Ask"; s.ask2 = "~more"; s.choices = { "~Yes", "~No" }; s.choice = 0;
        add("search question", Search_::Area, [s](UI::Canvas &c) { Search_::Draw(c, s); });
    }
    {
        Entry_::Entry e;
        e.category = "~Category"; e.height = "1.2 m"; e.weight = "12.5 kg"; e.description = "~Words ~words";
        add("entry text", Entry_::Area, [e](UI::Canvas &c) { Entry_::Draw(c, e); });
        e.category = "?????"; e.description.clear();
        add("entry, only seen", Entry_::Area, [e](UI::Canvas &c) { Entry_::Draw(c, e); });
    }

    // --- Name keyboard ---
    for (bool shift : { false, true })
    {
        KeyboardView v;
        v.game.max = 12; v.game.length = 1; v.game.text[0] = '~'; v.game.shift = shift;
        add(shift ? "keyboard, shift" : "keyboard", KeyboardArea, [v](UI::Canvas &c) { DrawKeyboard(c, v); });
        if (shift) continue;
        // The two notes, from the same table as Keyboard.cpp's.
        for (const char *key : { "kb.full", "kb.switching" })
        {
            v.message = Lang::Get(key, key[3] == 'f' ? "The name is full: B deletes, START goes to OK" : "Switching the game's keyboard back to QWERTY...");
            add(std::string("keyboard, ") + key, KeyboardArea, [v](UI::Canvas &c) { DrawKeyboard(c, v); });
        }
    }

    // --- Ride Pager ---
    for (unsigned cursor = 0; cursor < 7; cursor++)
        for (int kind = 0; kind < 3; kind++)      // can be called; greyed; being ridden
        {
            const bool grey = kind == 1;
            auto ride = std::make_shared<RidePagerScreen>();
            std::vector<std::string> log;
            RidePagerState st;
            st.object = 0x318427D8; st.count = 7; st.cursor = cursor;
            for (unsigned r = 0; r < 7; r++) st.ids[r] = (u8)r;
            if (kind == 2) st.current = (u8)cursor;
            std::vector<Sample> px;
            const auto off = [&](unsigned r) { return grey ? r == cursor : r == 7; };
            for (unsigned r = 0; r < 7; r++) { px.push_back(off(r) ? Sample{ 105, 165, 215 } : Sample{ 209, 253, 255 }); px.push_back(Sample{ 255, 150, 0 }); }
            for (unsigned r = 0; r < 7; r++)
                for (int i = 0; i < RidePagerTextPoints; i++) px.push_back(i == 3 ? (off(r) ? Sample{ 86, 88, 92 } : Sample{ 0, 0, 0 }) : Sample{ 205, 245, 250 });
            ride->Begin(log); ride->SetState(st);
            for (int i = 0; i < 3; i++) ride->Sampled(px.data(), log);
            CHECK(ride->Ready());
            if (grey) ride->Key(ScreenKey::A, log);     // refused: says so in the row
            add("ride " + std::to_string(cursor) + "." + std::to_string(kind), ride->Area(), [ride](UI::Canvas &c) { ride->Draw(c); });
        }

    // --- Shop ---
    {
        Shop_::Shop s;
        s.on = true; s.inBag = "12"; s.names = { "~Item" }; s.prices = { "300" }; s.cursor = 0;
        add("shop list", Shop_::ListArea, [s](UI::Canvas &c) { Shop_::DrawList(c, s); });
        Shop_::Sell v;
        v.on = true; v.question = "~Question"; v.amount = "001"; v.total = "150";
        add("sell counter", Shop_::SellArea, [v](UI::Canvas &c) { Shop_::DrawSell(c, v); });
        v.amount.clear(); v.line1 = "~Line";
        add("sell message", Shop_::SellArea, [v](UI::Canvas &c) { Shop_::DrawSell(c, v); });
        v.choices = { "~Yes", "~No" }; v.cursor = 0;
        add("sell question", Shop_::SellArea, [v](UI::Canvas &c) { Shop_::DrawSell(c, v); });
    }
    return out;
}

static void Use(const char *code) { Lang::SetOverride(code); Lang::Update(); }

// The English texts of en.json whose translation is the same word ("Box", "HP", "OK").
static std::set<std::string> SameWords(void)
{
    std::set<std::string> out;
    FILE *f = std::fopen("../lang/en.json", "rb");
    std::string json;
    for (int ch; f != nullptr && (ch = std::fgetc(f)) != EOF;) json += (char)ch;
    if (f != nullptr) std::fclose(f);
    for (size_t at = json.find("\n  \""); at != std::string::npos; at = json.find("\n  \"", at + 1))
    {
        const std::string key = json.substr(at + 4, json.find('"', at + 4) - at - 4);
        const size_t from = json.find("\"text\": \"", at) + 9;
        const std::string english = json.substr(from, json.find("\",\n", from) - from);
        if (english == Lang::Get(key.c_str(), "\x01"))
        {
            std::string low = T::Upper(english);
            const size_t curly = low.find("’");     // the Pokedex draws it straight
            if (curly != std::string::npos) low.replace(curly, 3, "'");
            const size_t brace = low.find('{');
            if (brace != std::string::npos) low = low.substr(0, brace);
            while (!low.empty() && low.back() == ' ') low.pop_back();
            out.insert(low);
        }
    }
    return out;
}

// The lines of this language that end in "..." themselves (busy lines; "Passable..." for the French Judge).
static std::vector<std::string> OwnDots(void)
{
    std::vector<std::string> out;
    FILE *f = std::fopen("../lang/en.json", "rb");
    std::string json;
    for (int ch; f != nullptr && (ch = std::fgetc(f)) != EOF;) json += (char)ch;
    if (f != nullptr) std::fclose(f);
    for (size_t at = json.find("\n  \""); at != std::string::npos; at = json.find("\n  \"", at + 1))
    {
        const std::string key = json.substr(at + 4, json.find('"', at + 4) - at - 4);
        const size_t from = json.find("\"text\": \"", at) + 9;
        const std::string english = json.substr(from, json.find("\",\n", from) - from);
        const std::string text = Lang::Get(key.c_str(), english.c_str());      // English: en.json's own
        if (text.size() > 3 && text.compare(text.size() - 3, 3, "...") == 0) out.push_back(text);
    }
    return out;
}

// The words of `text` (two letters or more) without the views' own names ("~Mon") and numbers.
static std::vector<std::string> Words(const std::string &text)
{
    std::vector<std::string> out;
    std::string word;
    bool own = false;
    for (size_t i = 0; i <= text.size(); i++)
    {
        const u8 c = i < text.size() ? (u8)text[i] : (u8)' ';
        if (std::isalpha(c) || c >= 0x80) { word += (char)c; continue; }
        const bool letters = std::count_if(word.begin(), word.end(), [](char l) { return std::isalpha((u8)l) != 0; }) >= 2;
        if (letters && !own) out.push_back(word);
        word.clear();
        own = c == '~';
    }
    return out;
}

int main(int argc, char **argv)
{
    UI::Record::Init();
    UI::Record::BlockForTest().hostFlags = UI::Record::HostDraws | UI::Record::HostTouchSpansPicture;
    const std::vector<u8> file = MakeFont();
    std::string error;
    CHECK(s_font.Load([&file](u32 at, void *dst, u32 n) {
        if ((size_t)at + n > file.size()) return false;
        std::memcpy(dst, &file[at], n);
        return true;
    }, (u32)file.size(), error));
    UI::PublishGameAssets(&s_assets);
    UI::SetGameFontOverride(&s_font);
    CHECK(T::UsingGameFont());
    std::map<std::string, std::vector<Shown>> english;
    const bool dump = argc > 1 && std::strcmp(argv[1], "DUMP") == 0;
    float worst = 1.f;
    std::string worstWhat;
    size_t scenes = 0;
    std::set<std::string> squeezed;
    for (const char *code : { "en", "de", "es", "it", "pt-BR", "fr" })
    {
        Use(code);
        s_what = code;
        CHECK(Lang::Code() == code);
        const bool en = !std::strcmp(code, "en"), fr = !std::strcmp(code, "fr");     // French is its translator's: only checked for room
        const std::set<std::string> same = SameWords();
        const std::vector<std::string> dotted = OwnDots();
        const auto own = [&dotted](const std::string &text) {
            for (const std::string &d : dotted)
                if (text.size() >= d.size() && text.compare(text.size() - d.size(), d.size(), d) == 0) return true;
            return false;
        };
        const std::vector<Scene> all = Scenes();
        scenes = all.size();
        for (const Scene &scene : all)
        {
            std::vector<T::PromptHit> hits;
            const std::vector<Shown> texts = Record(scene, &hits);
            if (dump) for (const Shown &t : texts) std::printf("%s|%d %d %d %d%s|%s\n", scene.name.c_str(), t.x, t.y, t.w, t.h, t.fit ? " fit" : "", t.text.c_str());
            if (en) english[scene.name] = texts;
            const std::vector<Shown> &was = english[scene.name];
            for (size_t i = 0; i < texts.size(); i++)
            {
                const Shown &t = texts[i];
                s_what = std::string(code) + ", " + scene.name + ": \"" + t.text + "\"";
                if (!en && !fr)
                {
                    // Words the views don't bring along: names start with '~'. A key's name, a unit, a
                    // word the table keeps ("Lv.", "Power" in pt-BR) may be the same.
                    bool copied = false;
                    for (const Shown &e : was) copied = copied || e.text == t.text;
                    std::string left;
                    for (const std::string &word : Words(t.text))
                        if (word != "START" && word != "kg" && word != "Lv" && word != "PP" && !same.count(T::Upper(word))) left += word + " ";
                    CHECK(!copied || left.empty() || same.count(T::Upper(t.text)));
                }
                // Cut short: "..." at the end that the text doesn't have (busy lines do, and the French Judge's "Passable...").
                const bool dots = t.text.size() > 3 && t.text.compare(t.text.size() - 3, 3, "...") == 0;
                CHECK(!dots || scene.name == "keyboard, kb.switching" || own(t.text));
                if (t.fit && t.w > 0)
                {
                    const float k = (float)std::min(T::MeasureText(t.text, T::TextSize::Small), T::MeasureText(t.text, T::TextSize::Body)) / (float)t.w;
                    if (k > worst) { worst = k; worstWhat = s_what; }
                    CHECK(k <= 2.f);
                }
            }
            // No text over another one, unless English has it too (a shadow, a badge on a key).
            const auto over = [](const Shown &a, const Shown &b) {
                return a.w > 0 && b.w > 0 && std::min(a.x + a.w, b.x + b.w) - std::max(a.x, b.x) > 2
                       && std::min(a.y + a.h, b.y + b.h) - std::max(a.y, b.y) > std::min(a.h, b.h) / 2; };
            // A menu is a panel over the list: what is the same as in the list lies under it.
            const std::vector<Shown> &list = english[scene.name.compare(0, 4, "bag ") == 0 ? "bag list " + std::to_string((int)BagTabCount) : "party list"];
            size_t under = 0;
            while (under < was.size() && under < list.size() && was[under].text == list[under].text && was[under].y == list[under].y) under++;
            if (scene.name == "party list" || scene.name.compare(0, 8, "bag list") == 0) under = 0;
            if (!en && texts.size() == was.size())
                for (size_t i = 0; i < texts.size(); i++)
                    for (size_t j = 0; j < i; j++)
                    {
                        s_what = std::string(code) + ", " + scene.name + ": \"" + texts[j].text + "\" over \"" + texts[i].text + "\"";
                        CHECK((j < under && i >= under) || !over(texts[i], texts[j]) || over(was[i], was[j]));
                    }
            // The prompts: inside, apart, and what a tap on them does.
            for (size_t i = 0; i < hits.size(); i++)
            {
                const UI::Rect &r = hits[i].r;
                s_what = std::string(code) + ", " + scene.name + ", prompt " + std::to_string((int)hits[i].button) + " at " + std::to_string(r.x) + " w " + std::to_string(r.w);
                CHECK(r.x >= scene.area.x && r.Right() <= scene.area.Right());
                for (size_t j = 0; j < i; j++) CHECK(r.x >= hits[j].r.Right() || hits[j].r.x >= r.Right() || r.y >= hits[j].r.Bottom() || hits[j].r.y >= r.Bottom());
                // (L and R take no taps outside the Bag's list: turning a pocket or a box is off there.)
                const bool shoulder = hits[i].button == T::Button::L || hits[i].button == T::Button::R;
                if (scene.tap && !shoulder) for (int x : { r.x + 1, r.x + r.w / 2, r.Right() - 2 }) CHECK(scene.tap(x, r.y + r.h / 2) == 1u + (u32)hits[i].button);
            }
        }
        if (dump) return 0;
    }
    std::printf("  %zu screens in 6 languages; the most squeezed text: %.2f, %s\n", scenes, worst, worstWhat.c_str());
    std::printf("english_text_test: %d checks, %d failed\n", s_checks, s_fail);
    return s_fail ? 1 : 0;
}
