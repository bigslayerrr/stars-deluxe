// Host test (a fix on the host side), M1: what Current's HP plates tell, the D / E plates tell too.
// The marks as the fix carries them: status (the game's number, 1 PAR .. 5 PSN),
// shiny, hiddenAbility, pokerus (Hud: infected or not), caught, and the stat changes as numbers
// (the battle's Plate::stage, Wire / Hud `stages`). The doubles' chooser outline (Plate::active) stays
// Current's: the D / E plates don't carry it.
#include "Screens/BattleHud.hpp"
#include "Screens/BattleMenu.hpp"
#include "Screens/BattleWire.hpp"
#include "Screens/PartyMenu.hpp"
#include "UI/Record.hpp"

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <string>
#include <type_traits>
#include <vector>

using namespace OneScreen;
using namespace OneScreen::Screens;
namespace SD = OneScreen::UI::StyleD;

static int s_checks = 0, s_fail = 0;
static std::string s_what;
#define CHECK(c) do { s_checks++; if (!(c)) { s_fail++; std::printf("FAIL %s:%d: %s [%s]\n", __FILE__, __LINE__, #c, s_what.c_str()); } } while (0)

using s8 = std::int8_t;
using s16 = short;
#include "build/battle_plate.inc"

// The shipped lines that fill the D / E plate from the battle's.
static Wire::PlateData Carry(const Plate &plate)
{
    const Plate shown[1] = { plate };
    struct { bool iconReady = false; u16 icon = 0; } s_plates[1];
    u16 s_lagHp[1] = { 0 };
    Wire::PlateData wire[1];
    const int i = 0;
#include "build/battle_wire.inc"
    return wire[0];
}

static std::vector<UI::u8> Draw(const Hud::HpPlate &p, SD::Look look, bool foe)
{
    using namespace OneScreen::UI;
    Record::Init();
    static std::vector<u8> pixels(400 * 240 * 3, 0);
    static int owner = 0;
    const int slot = Record::Begin(&owner, Rect{ 0, 0, 400, 240 }, 0);
    Canvas c(Surface{ pixels.data(), 3, 400 * 3, PixelFormat::BGR8, 400, 240 });
    c.SetRecord(slot);
    const Hud::Ball rail[6] = {};
    if (foe) Hud::DrawFoePlate(c, p, look, rail, 0, 1.f);
    else Hud::DrawPlayerPlate(c, p, look, rail, 0, 1.f);
    const Record::Slot &s = Record::BlockForTest().slot[slot];
    const std::vector<u8> out(s.data, s.data + s.used);
    Record::Hide(&owner);
    return out;
}

// One mark: is it in both structs, does it get through, is it drawn on the plates it belongs to?
// SET marks the battle's plate; WIRE / HUD: the value arrived as each struct keeps it.
#define MARK(NAME, SET, WIRE, HUD, FOE, MINE)                                                                                         \
    template <typename T, typename = void> struct Has_##NAME : std::false_type {};                                                    \
    template <typename T> struct Has_##NAME<T, decltype((void)std::declval<T &>().NAME, void())> : std::true_type {};                 \
    template <typename W, typename H> static void Test_##NAME(void)                                                                   \
    {                                                                                                                                 \
        s_what = #NAME;                                                                                                               \
        CHECK(Has_##NAME<W>::value);                                                                                                  \
        CHECK(Has_##NAME<H>::value);                                                                                                  \
        if constexpr (Has_##NAME<W>::value && Has_##NAME<H>::value)                                                                   \
        {                                                                                                                             \
            Plate plain;                                                                                                              \
            plain.name = "Torracat"; plain.level = 20; plain.hp = 40; plain.maxHp = 60; plain.valid = true;                           \
            Plate marked = plain;                                                                                                     \
            SET;                                                                                                                      \
            const W wire = Carry(marked);                                                                                             \
            CHECK(WIRE);                                                                                                              \
            const H hud = Wire::HudPlate(wire);                                                                                       \
            CHECK(HUD);                                                                                                               \
            for (SD::Look look : { SD::Look::D, SD::Look::E })                                                                        \
                for (int foe = 0; foe < 2; foe++)                                                                                     \
                {                                                                                                                     \
                    s_what = std::string(#NAME) + (look == SD::Look::D ? " D" : " E") + (foe ? " foe" : " mine");                    \
                    if (foe ? FOE : MINE) CHECK(Draw(hud, look, foe) != Draw(Wire::HudPlate(Carry(plain)), look, foe));               \
                }                                                                                                                     \
        }                                                                                                                             \
    }
MARK(status, marked.status = 5, wire.status == 5u, hud.status == 5, true, true)
MARK(shiny, marked.shiny = true, wire.shiny, hud.shiny, true, true)
MARK(hiddenAbility, marked.hiddenAbility = true, wire.hiddenAbility, hud.hiddenAbility, true, true)
MARK(pokerus, marked.pokerus = 0x14, wire.pokerus == 0x14, hud.pokerus, false, true)
MARK(caught, marked.caught = true, wire.caught, hud.caught, true, false)
MARK(stages, (marked.stage[0] = 2, marked.stage[4] = -1, marked.stages = "Atk +2 Spe -1"),
     std::equal(wire.stages, wire.stages + 7, marked.stage), std::equal(hud.stages, hud.stages + 7, marked.stage), true, true)

int main(void)
{
    UI::Record::BlockForTest().hostFlags = UI::Record::HostDraws | UI::Record::HostSlices;
#define RUN(NAME) Test_##NAME<Wire::PlateData, Hud::HpPlate>()
    RUN(status); RUN(shiny); RUN(hiddenAbility); RUN(pokerus); RUN(caught); RUN(stages);
    (void)&ApplyPlateMarksTest;     // in the cut lines, for the "marks" test command
    std::printf("plate_marks_test: %d checks, %d failed\n", s_checks, s_fail);
    return s_fail != 0 ? 1 : 0;
}
