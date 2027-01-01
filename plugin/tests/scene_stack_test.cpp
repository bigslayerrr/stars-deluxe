// The readers that look for a page on the game's scene stack, with what they look for on every place of a
// stack of 5, 10 and 32 (the shipped lines, cut out of the sources); and the name keyboard while it opens.
#include <cstdint>
#include <cstdio>
#include <map>
#include <string>
#include <vector>
#include "../Includes/SceneStack.hpp"
#include "../Includes/KeyboardOpen.hpp"
typedef uint32_t u32; typedef uint16_t u16; typedef uint8_t u8;
static int s_checks = 0, s_failed = 0;
#define CHECK(c) do { s_checks++; if (!(c)) { s_failed++; std::printf("%s:%d: %s\n", __FILE__, __LINE__, #c); } } while (0)

static std::map<u32, u32> s_mem;
static const u32 HeapStart = 0x30000000, HeapEnd = 0x34000000, Global = 0x6A0000, Table = 0x33000000;
static const u32 Module = 0x73A000, OtherModule = 0x710000;
static std::string s_moduleName;
static u32 Get(u32 a) { auto i = s_mem.find(a & ~3u); return i == s_mem.end() ? 0 : i->second; }
static void Put(u32 a, u32 v) { s_mem[a & ~3u] = v; }
static void Put8(u32 a, u8 v) { const u32 s = (a & 3) * 8; Put(a, (Get(a) & ~(0xFFu << s)) | (u32)v << s); }
static void Put16(u32 a, u16 v) { const u32 s = (a & 2) * 8; Put(a, (Get(a) & ~(0xFFFFu << s)) | (u32)v << s); }
static u32 Word(u32 a) { return Get(a); }
static u32 Read32(u32 a) { return Get(a); }
static u16 Read16(u32 a) { return (u16)(Get(a) >> ((a & 2) * 8)); }
static u8 Read8(u32 a) { return (u8)(Get(a) >> ((a & 3) * 8)); }
static u8 Byte(u32 a) { return Read8(a); }
static bool Readable(u32 a, u32) { return a >= 0x1000; }
static u32 CroModuleOf(u32 a) { return a >= Module && a < Module + 0x40000 ? Module : a >= OtherModule && a < Module ? OtherModule : 0; }
static std::string CroModuleName(u32 m) { return m == Module ? s_moduleName : m == OtherModule ? "Battle" : ""; }
static const int MEMPERM_READ = 1;
struct Process
{
    static bool Read32(u32 a, u32 &v) { v = Get(a); return true; }
    static bool CheckAddress(u32, int) { return true; }
};
using namespace OneScreen;

namespace Keyb
{
    static const char *const StrInputModule = "StrInput";
    static const u32 VtFrame = 0xBFE4, VtText = 0xBFC0, FrameText = 0x1C, TextChars = 0x30, TextQwerty = 0x54, TextShift = 0x5C,
                     TextLength = 0x60, TextMax = 0x64, TextActive = 0x90, TextMaxChars = 16, ManagerSlots = SceneStackSlots,
                     ScanBytes = 0x100, DirectScan = 0x10000;
    struct GamePath { u32 slot = 0, off1 = 0, off2 = 0, module = 0, direct = 0; bool valid = false; };
    struct KeyboardGame { int length = 0, max = 0; bool shift = false, qwerty = false; u16 text[16] = {}; };
    static u32 s_heapStart = HeapStart, s_heapEnd = HeapEnd;
    static void UpdateHeap(void) {}
    static u32 FindModule(u32, const char *) { return Module; }
    static bool InHeap(u32 a, u32 n) { return (a & 3) == 0 && a >= s_heapStart && a < s_heapEnd && s_heapEnd - a >= n; }
#include "build/keyboard_scan.inc"
}
namespace Learn
{
    static const u32 VtWaza = 0x76D0, WazaParam = 0xB0, WazaPage = 0xB5, SceneView = 0x94, ManagerSlots = SceneStackSlots;
    static const u32 ParamPokeId = 1, ParamMon = 4, ParamMove = 8, ParamCopyIndex = 0xC, MoveCount = 729;
    static const u32 VtAsk = 0x100, AskCount = 0x10, ViewMessage = 0x20, MessageParam = 0x30, MessageForget = 5;
    namespace Screens { enum class LearnStage { None, Ask, List, Confirm }; }
    struct LearnRead { Screens::LearnStage stage = Screens::LearnStage::None; u8 pokeId = 0, copyIndex = 0; u16 newMove = 0; u32 monParam = 0; bool field = false; };
#include "build/learn_read.inc"
}
namespace Teach
{
    static const u32 VtWaza = 0x76D0, WazaParam = 0xB0, WazaPage = 0xB5, WazaPokeId = 1, WazaMove = 8, ManagerSlots = SceneStackSlots, MoveCount = 729;
    struct TeachScreenState { bool valid = false, confirm = false; u8 pokeId = 0; u16 newMove = 0; };
#include "build/teach_read.inc"
}
namespace Save
{
    static const char *s_problem = nullptr;
#include "build/save_report.inc"
}
namespace Top
{
    // Battle.cro and Bag.cro where the game had them when the stacks below were read.
    static const u32 Battle = 0x6DF000, Bag = 0x82A000, Busy = 0x10B43C, VtBusy = Busy, VtBagFrame = 0x16E24, BusyWordSet = 0x94,
                     ManagerSlots = SceneStackSlots;
    static u32 CroModuleOf(u32 a) { return a >= Bag && a < Bag + 0x20000 ? Bag : a >= Battle && a < Battle + 0x120000 ? Battle : 0; }
    static std::string CroModuleName(u32 m) { return m == Bag ? "Bag" : m == Battle ? "Battle" : ""; }
    struct State { u32 menuObject = 0, wordSet = 0; };
    static State Read(u32 manager)
    {
        State state;
        const u32 module = Battle;
#include "build/battle_top.inc"
        CHECK(top == state.menuObject);
        return state;
    }
}

// A stack of `depth` plain scenes; `object` on place `at`.
static void Stack(u32 depth, u32 at, u32 object, u32 bottomVt = 0x640000)
{
    Put(Global, Table);
    for (u32 i = 0; i < SceneStackSlots; i++)
    {
        const u32 plain = 0x31000000 + i * 0x1000;
        Put(Table + 4 * i, i >= depth ? 0 : i == at ? object : plain);
        Put(plain, i == 0 ? bottomVt : 0x640000);
    }
}

static void Keyboard(u32 depth, u32 at)
{
    s_mem.clear(); s_moduleName = "StrInput";
    const u32 entry = 0x32000000, holder = 0x32001000, frame = 0x32002000, text = 0x32003000;
    Stack(depth, at, entry);
    Put(entry + 0xB0, holder); Put(holder + 0xB4, frame); Put(frame, Module + Keyb::VtFrame); Put(frame + 0x1C, text);
    Put(text, Module + Keyb::VtText); Put(text + 0x60, 3); Put(text + 0x64, 12); Put(text + 0x54, 1);
    Put16(text + 0x30, 'A'); Put16(text + 0x32, 'b'); Put16(text + 0x34, 0xE9);
    Keyb::GamePath path; Keyb::KeyboardGame game;
    // Built, not up: followed, not taken for a keyboard.
    CHECK(!Keyb::Scan(Global, path, game));
    CHECK(path.valid && path.slot == at && Keyb::PathFrame(Global, path) == frame);
    CHECK(!Keyb::ReadGame(Global, path, game));
    Put(text + 0x90, 1);
    CHECK(Keyb::ReadGame(Global, path, game));
    CHECK(Keyb::Scan(Global, path, game) && path.slot == at && path.off1 == 0xB0 && path.off2 == 0xB4);
    CHECK(game.length == 3 && game.max == 12 && game.qwerty && game.text[0] == 'A' && game.text[1] == 'b' && game.text[2] == 0xE9 && game.text[3] == 0);
    // Gone: nothing left to follow.
    Put(frame, 0);
    CHECK(!Keyb::Scan(Global, path, game) && !path.valid && Keyb::PathFrame(Global, path) == 0);
}

// The battle's menus: the scene stacks as the game had them (vtables, oldest first) and the place of the menu that is open.
static void BattleMenus()
{
    const u32 Scene = 0x7EA278, View = 0x648E38, Under = 0x7EA314, Busy = 0x7EA43C, Command = 0x7EA598;
    const u32 BagView = 0x6488C8, BagChild = 0x840EF8, BagFrame = 0x840E24, Touch = 0x6487C0, Column = 0x840D98, ItemPage = 0x7EA63C;
    const struct { std::vector<u32> vts; u32 open; } menus[] = {
        { { Scene, View, Under, Busy }, 3 },
        { { Scene, View, Under, Busy, Command }, 4 },
        { { Scene, View, Under, Busy, Command, 0x7EA724 }, 5 },                                              // moves
        { { Scene, View, Under, Busy, Command, 0x648394 }, 5 },                                              // Pokemon
        { { Scene, View, Under, Busy, Command, BagView, BagChild, BagFrame, Touch, Column }, 7 },
        { { Scene, View, Under, Busy, Command, BagView, BagChild, BagFrame, Touch, Column, ItemPage }, 7 },
        // More under the menu than was ever seen: still the Bag, and still the top one without it.
        { { Scene, View, Under, Busy, View, View, View, View, View, View, Command, BagView, BagChild, BagFrame, Touch, Column }, 13 },
        { { Scene, View, Under, Busy, View, View, View, View, View, 0x648394 }, 9 },
    };
    for (const auto &m : menus)
    {
        s_mem.clear();
        for (u32 i = 0; i < m.vts.size(); i++) { Put(Table + 4 * i, 0x31000000 + i * 0x1000); Put(0x31000000 + i * 0x1000, m.vts[i]); }
        Put(0x31003000 + Top::BusyWordSet, 0x1234);
        const Top::State s = Top::Read(Table);
        CHECK(s.menuObject == 0x31000000 + m.open * 0x1000);
        CHECK(s.wordSet == 0x1234);
    }
    s_mem.clear();
    CHECK(Top::Read(Table).menuObject == 0);
}

int main()
{
    BattleMenus();
    for (u32 depth : { 5u, 10u, 32u })
        for (u32 at = 0; at < depth; at++)
        {
            Keyboard(depth, at);
            // The forget screen, in the field (alone at the bottom) and in a battle.
            for (int battle = 0; battle < 2; battle++)
            {
                if (at == 0 && battle) continue;
                s_mem.clear(); s_moduleName = "WazaOshie";
                const u32 waza = 0x32000000, param = 0x32001000;
                Stack(depth, at, waza, battle ? OtherModule + 0x40 : Module + 0x40);
                Put(waza, Module + 0x76D0); Put(waza + 0xB0, param); Put8(waza + 0xB5, 1); Put8(param + 1, 2); Put16(param + 8, 85);
                const Learn::LearnRead l = Learn::ReadLearn(Global);
                CHECK(l.newMove == 85 && l.pokeId == 2 && l.stage == Learn::Screens::LearnStage::Confirm && l.field == !battle);
                const Teach::TeachScreenState t = Teach::ReadTeachScreen(Global);
                CHECK(t.valid && t.newMove == 85 && t.confirm);
            }
            // The save question.
            s_mem.clear(); s_moduleName = "FieldMenu";
            const u32 report = 0x32000000;
            Stack(depth, at, report);
            Put(report, Module + 0x180B4); Put8(report + 0xE8, 1); Put8(report + 0xE9, 4);
            Put(Module + 0x1CB0, 0xE5D400E9); Put(Module + 0x1F28, 0xE3500001); Put(Module + 0x1F44, 0xE3550000);
            Put(Module + 0x222C, 0xE5803000); Put(Module + 0x180E8, Module + 0x1C5C);
            int choice = -1;
            CHECK(Save::Report(Global, choice) == 4 && choice == 1);
        }

    // Keys are held from "built" to "up", not again after OK, and never for ever.
    {
        KeyboardBuildHold h;
        CHECK(!h.Update(0, false));
        for (int i = 0; i < 20; i++) CHECK(h.Update(0x100, false));
        CHECK(!h.Update(0x100, true));
        for (int i = 0; i < 400; i++) CHECK(!h.Update(0x100, false));
        CHECK(h.Update(0x200, false));                      // the next one
        int n = 1;
        while (h.Update(0x200, false)) n++;
        CHECK(n == KeyboardBuildHold::MaxFrames);
        for (int i = 0; i < 1000; i++) CHECK(!h.Update(0x200, false));
        CHECK(!h.Update(0, false));                         // gone: keys go to the game
        CHECK(h.Update(0x200, false));                      // built anew at the same address
        CHECK(!h.Update(0, false));
    }
    // A left alone: counts after QuietMs. Other keys and a tap open at once. Mashing (also slowly) and holding type
    // nothing, up to the end; the clock may wrap.
    {
        KeyboardQuietStart q;
        CHECK(q.TakesA(0, true, false));                    // never opened
        for (uint32_t t0 : { 0u, 1000u, 0xFFFFFF00u })
        {
            uint32_t t = t0;
            q.Open(t);
            for (; t - t0 < KeyboardQuietStart::QuietMs; t += 33) CHECK(!q.TakesA(t, false, false));
            CHECK(q.TakesA(t, true, false) && q.TakesA(t + 33, true, false));
            q.Open(t); CHECK(!q.TakesA(t + 33, true, false)); CHECK(q.TakesA(t + 66, false, true)); CHECK(q.TakesA(t + 99, true, false));
            q.Open(t); CHECK(!q.TakesA(t + 33, true, false)); q.Done(); CHECK(q.TakesA(t + 66, true, false));
            for (uint32_t every : { 33u, 132u, 528u, 924u, 1188u })
            {
                q.Open(t0); t = t0;
                while (!q.TakesA(t, (t - t0) % every == 0, false)) t += 33;
                CHECK(t - t0 >= KeyboardQuietStart::MaxMs && t - t0 < KeyboardQuietStart::MaxMs + 33);
            }
        }
    }
    std::printf("scene_stack: %d checks, %d failed\n", s_checks, s_failed);
    return s_failed != 0;
}
