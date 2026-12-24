// The online trade box draws the game's box icons, not dots of each Pokémon's
// first type. The icon service is faked here (any non-zero index is an icon once "decoded"); the
// draw code is OnlineTrade.cpp's own, recorded as the host gets it.
//   - a full box with every icon in: one icon per Pokémon, inside its cell, 4 : 3, centred,
//     at least 60 design px tall; no type dot; empty cells empty; the shiny mark on the shiny;
//   - while icons come in: a dot for each one not decoded yet, an icon for each one that is;
//   - the record stays small (each icon is one 36-byte command that points at the cache);
//   - PokeIconCache::SetCapacity grows and shrinks (dropping the least recently wanted first);
//   - the old code (SD_ONLINE_BOX_ICONS=0, `--old`): no icons in the box, only dots.
//
//   online_box_icons_test [--old]

#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

#include "PartyData.hpp"
namespace OneScreen { bool FestivalPlazaDetected(u32, const std::string &) { return false; } }
#include "online_battle_host.hpp"
#include "../Sources/Screens/OnlineBattle.cpp"

#include "Box.hpp"
#include "Party.hpp"
#include "PartyData.hpp"
#include "Screens/OnlineTrade.hpp"
#include "UI/Assets.hpp"
#include "UI/Design.hpp"
#include "UI/IconService.hpp"
#include "UI/PokeIcons.hpp"
#include "UI/Record.hpp"
#include "UI/Theme.hpp"
#include "Widescreen.hpp"

using namespace OneScreen;

// --- The icon service, faked: index i is an icon whose pixels say i ---
namespace
{
    std::vector<UI::PokeIcon> s_fake(64);
    u32 s_capacity = UI::Icons::DefaultIcons;
}
namespace OneScreen { namespace UI { namespace Icons {
    u16 Index(u16 species, u8, u8, bool egg, std::vector<std::string> &) { return egg ? 63 : species ? (u16)(1 + species % 60) : 0; }
    u16 Index(u16 species, u8 form, u8 gender, bool egg) { std::vector<std::string> l; return Index(species, form, gender, egg, l); }
    bool Load(const u16 *, u32, std::vector<std::string> &) { return false; }
    bool LoadAndCheck(const u16 *wanted, bool *ready, u32 count, std::vector<std::string> &)
    {
        for (u32 i = 0; i < count; i++) ready[i] = wanted[i] != 0;
        return false;
    }
    void Lock(void) {}
    void Unlock(void) {}
    const PokeIcon *Find(u16 index) { return index != 0 && index < s_fake.size() ? &s_fake[index] : nullptr; }
    void Reserve(u32 count) { s_capacity = count < DefaultIcons ? DefaultIcons : count > MaxIcons ? MaxIcons : count; }
    Stats GetStats(void) { return Stats{ s_capacity, 0, 0, 0, 0, 0 }; }
} } }

// --- What the rest of the plugin would provide (OnlineTrade.cpp's game reads; never reached) ---
namespace OneScreen
{
    PartyState ReadParty(u32) { return PartyState(); }
    BattleState ReadBattle(u32) { return BattleState(); }   // the link series reads it (CountLeft)
    bool RegulationSelectRead(RegulationView &) { return false; }
    bool PickScreenRead(PickView &) { return false; }
    bool ButtonChoices(std::vector<std::string> &, int &) { return false; }
    bool TeamSelectQuestion(std::string &, std::string &) { return false; }
    std::string SpeciesName(u16) { return std::string(); }
    bool PaneWatchText(unsigned, unsigned, std::string &, float *) { return false; }
    void SetPaneWatch(unsigned, const PaneKey *, unsigned) {}
    bool FieldChoices(std::vector<std::string> &, int &) { return false; }
    std::string ItemName(u16) { return std::string(); }
    std::string MsgLine(u32, u32, u32, u32) { return std::string(); }
    BoxStorage ReadBoxStorage(void) { return BoxStorage(); }
    BoxView ReadBoxView(u32) { return BoxView(); }
    std::string BoxName(const BoxStorage &, u32) { return std::string(); }
    Pk7 ReadBoxMon(const BoxStorage &, u32, u32) { return Pk7(); }
    Pk7 ReadParam(u32) { return Pk7(); }
    bool BoxDetailsShown(void) { return false; }
    UI::Surface SurfaceFromScreen(const CTRPluginFramework::Screen &) { return UI::Surface(); }
    namespace UI
    {
        void RequestAssets(void) {}
        MoveInfo AssetMove(u16) { return MoveInfo(); }
        std::string AssetMoveName(u16, const std::string &fallback) { return fallback; }
        std::string AssetAbilityName(u16, const std::string &fallback) { return fallback; }
        std::string AssetTypeName(u8, const std::string &fallback) { return fallback; }
    }
}

namespace
{
    int s_checks = 0, s_failures = 0;
#define CHECK(c) do { s_checks++; if (!(c)) { s_failures++; std::printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #c); } } while (0)

    struct Item { int op; float l, t, r, b; u32 colour; std::string text; };
    std::vector<Item> s_items;
    int s_bytes = 0;
    int s_owner;

    float Fx(const u8 *p) { int16_t v; std::memcpy(&v, p, 2); return v / 8.f; }
    float DesignX(float sx) { return (sx + UI::Design::Left) * UI::Design::Scale; }
    float DesignY(float sy) { return sy * UI::Design::Scale; }

    template <typename F>
    void Record(F draw)
    {
        UI::Record::Init();
        const int slot = UI::Record::Begin(&s_owner, UI::Rect{ 0, 0, 400, 120 }, 0);
        std::vector<u8> pixels(400 * 240 * 4, 0);
        UI::Canvas canvas(UI::Surface{ pixels.data(), 4, 400 * 4, UI::PixelFormat::RGBA8, 400, 240 });
        canvas.SetRecord(slot);
        UI::Design::Begin(canvas);
        draw(canvas);
        const UI::Record::Slot &s = UI::Record::BlockForTest().slot[slot];
        s_bytes = s.used;
        s_items.clear();
        for (int i = 0; i < s.used && s.data[i + 1] != 0; i += s.data[i + 1] * 4)
        {
            const u8 *p = s.data + i;
            Item it{ p[0], 0, 0, 0, 0, 0, std::string() };
            if (it.op == UI::Record::OpAsset || it.op == UI::Record::OpFillRect || it.op == UI::Record::OpImage)
            {
                it.l = DesignX(Fx(p + 4)); it.t = DesignY(Fx(p + 6));
                it.r = it.l + Fx(p + 8) * UI::Design::Scale; it.b = it.t + Fx(p + 10) * UI::Design::Scale;
                if (it.op != UI::Record::OpImage) std::memcpy(&it.colour, p + 12, 4);
                if (it.op == UI::Record::OpAsset) it.text.assign((const char *)p + 20, p[3]);
                s_items.push_back(it);
            }
        }
    }

    // The trade box's cells, as DrawOnlineTradeBox lays them out (RGX 784, RGW 1088, top 188, 462 tall, gap 12).
    struct Cell { float l, t, r, b; };
    Cell CellOf(u32 s)
    {
        const float G = 12.f, cw = (1088.f - G * 5) / 6, ch = (462.f - G * 4) / 5;
        const float x = 784.f + (s % 6) * (cw + G), y = 188.f + (s / 6) * (ch + G);
        return Cell{ x, y, x + cw, y + ch };
    }
    bool Inside(const Item &o, const Cell &c) { return o.l >= c.l - 0.5f && o.r <= c.r + 0.5f && o.t >= c.t - 0.5f && o.b <= c.b + 0.5f; }
    bool Centred(const Item &o, const Cell &c) { return std::fabs((o.l + o.r) / 2.f - (c.l + c.r) / 2.f) < 3.f; }
    // A type dot: a round fill (radius = half its size) about 54 px across, centred in the cell.
    bool IsDot(const Item &o, const Cell &c)
    {
        return o.op == UI::Record::OpFillRect && std::fabs((o.r - o.l) - 54.f) < 3.f && Centred(o, c) && Inside(o, c);
    }

    TradeBoxView FullBox(bool ready)
    {
        TradeBoxView v;
        v.boxName = "Box 1"; v.cursor = 0; v.partner = "Kai";
        for (u32 s = 0; s < BoxSlots; s++)
        {
            const bool here = s % 5 != 4;       // 24 Pokémon, 6 gaps
            v.slotType[s] = here ? (u8)(s % 18) : 0xFF;
            v.slotIcon[s] = here ? UI::Icons::Index((u16)(10 + s), 0, 0, s == 7) : 0;
            v.slotReady[s] = here && ready;
            v.slotMark[s] = s == 3 ? BoxMarkShiny : s == 7 ? BoxMarkEgg : 0;
        }
        v.haveCard = false;
        return v;
    }
}

int main(int argc, char **argv)
{
    const bool old = argc > 1 && !std::strcmp(argv[1], "--old");
    for (size_t i = 0; i < s_fake.size(); i++)
    {
        s_fake[i].index = (u32)i;
        for (u16 &p : s_fake[i].px) p = 0xFFFF;
    }

    // A full box, every icon in.
    const TradeBoxView full = FullBox(true);
    const auto t0 = std::chrono::steady_clock::now();
    Record([&](UI::Canvas &c) { DrawOnlineTradeBox(c, full); });
    const double drawUs = std::chrono::duration<double, std::micro>(std::chrono::steady_clock::now() - t0).count();
    int images = 0, dots = 0, shinyMarks = 0;
    for (u32 s = 0; s < BoxSlots; s++)
    {
        const Cell c = CellOf(s);
        int img = 0, dot = 0, mark = 0;
        for (const Item &o : s_items)
        {
            if (o.op == UI::Record::OpImage && Inside(o, c))
            {
                img++;
                if (!old)
                {
                    const float w = o.r - o.l, h = o.b - o.t;
                    CHECK(std::fabs(w / h - 4.f / 3.f) < 0.05f);
                    CHECK(Centred(o, c));
                    CHECK(h >= 60.f);
                }
            }
            if (IsDot(o, c)) dot++;
            if (o.op == UI::Record::OpFillRect && std::fabs((o.r - o.l) - 16.f) < 1.f && std::fabs((o.b - o.t) - 16.f) < 1.f && o.l >= c.r - 36.f && o.r <= c.r && o.t >= c.t && o.b <= c.t + 36.f)
                mark++;
        }
        images += img; dots += dot; shinyMarks += mark;
        if (old) continue;
        if (full.slotType[s] == 0xFF) { CHECK(img == 0); CHECK(dot == 0); }
        else { CHECK(img == 1); CHECK(dot == 0); }
        CHECK(mark == (s == 3 ? 1 : 0));
    }
    const int occupied = 24;
    if (old)
    {
        CHECK(images == 0);             // the bug: no icon in the box
        CHECK(dots == occupied);
    }
    else
    {
        CHECK(images == occupied);
        CHECK(dots == 0);
        CHECK(shinyMarks == 1);
        CHECK(s_bytes < 16 * 1024);     // under half the slot: 24 icons are 24 x 36 bytes
    }
    std::printf("online_box_icons_test%s: full box: %d icons, %d dots, record %d bytes, host draw %.0f us\n",
                old ? " --old" : "", images, dots, s_bytes, drawUs);
    const int fullBytes = s_bytes;

    // Icons coming in: the first half decoded.
    if (!old)
    {
        TradeBoxView half = FullBox(true);
        for (u32 s = 15; s < BoxSlots; s++) half.slotReady[s] = false;
        Record([&](UI::Canvas &c) { DrawOnlineTradeBox(c, half); });
        int img = 0, dot = 0, expectImg = 0, expectDot = 0;
        for (u32 s = 0; s < BoxSlots; s++)
        {
            const Cell c = CellOf(s);
            if (half.slotType[s] != 0xFF) (half.slotReady[s] ? expectImg : expectDot)++;
            for (const Item &o : s_items)
            {
                if (o.op == UI::Record::OpImage && Inside(o, c)) img++;
                if (IsDot(o, c)) dot++;
            }
        }
        CHECK(img == expectImg);
        CHECK(dot == expectDot);
        // Nothing decoded: the dots, as before.
        Record([&](UI::Canvas &c) { DrawOnlineTradeBox(c, FullBox(false)); });
        int none = 0;
        for (const Item &o : s_items) none += o.op == UI::Record::OpImage && o.t >= 188.f && o.b <= 650.f && o.l >= 784.f;
        CHECK(none == 0);
        CHECK(s_bytes <= fullBytes + 64);
    }

    // The cache's room.
    {
        UI::PokeIconCache cache(10);
        UI::PokeIcon icon;
        u32 wanted[40];
        for (u32 i = 0; i < 40; i++) wanted[i] = 100 + i;
        cache.SetCapacity(40);
        CHECK(cache.Capacity() == 40);
        for (u32 i = 0; i < 40; i++)
        {
            CHECK(cache.Next(wanted, 40) == 100 + i);
            icon.index = 100 + i;
            CHECK(cache.Store(icon));
        }
        CHECK(cache.Size() == 40);
        CHECK(cache.Next(wanted, 40) == UI::PokeIconNone);    // all 40 in, none evicted
        // Shrink: the 10 most recently wanted stay.
        u32 recent[10];
        for (u32 i = 0; i < 10; i++) recent[i] = 130 + i;
        cache.Next(recent, 10);
        cache.SetCapacity(10);
        CHECK(cache.Size() == 10);
        for (u32 i = 0; i < 40; i++) CHECK((cache.Find(100 + i) != nullptr) == (i >= 30));
        CHECK(cache.Bytes() == 10 * sizeof(UI::PokeIcon));
        // At capacity it reuses the least recently wanted slot, never one wanted now.
        u32 one[1] = { 500 };
        CHECK(cache.Next(one, 1) == 500);
        icon.index = 500;
        CHECK(cache.Store(icon));
        CHECK(cache.Size() == 10);
        CHECK(cache.Find(500) != nullptr);
        cache.SetCapacity(0);
        CHECK(cache.Capacity() == 1 && cache.Size() == 1);
    }
    // The service's room: the trade box asks for 40, gives it back.
    UI::Icons::Reserve(UI::Icons::MaxIcons);
    CHECK(UI::Icons::GetStats().capacity == 40);
    UI::Icons::Reserve(0);
    CHECK(UI::Icons::GetStats().capacity == UI::Icons::DefaultIcons);
    CHECK(BoxSlots + BoxPartySlots + 1 <= UI::Icons::MaxIcons);   // box + party + card all fit: nothing on screen is evicted

    std::printf("online_box_icons_test%s: %d checks, %d failed\n", old ? " --old" : "", s_checks, s_failures);
    return s_failures ? 1 : 0;
}
