#pragma once

#include <cstdint>
#include <string>

// Plain C++ only (no libctru / CTRPF), so tests/ can build this on the PC.
//
// Stars Deluxe performance switches. A CPU read of the game's framebuffer makes the
// emulator download that screen from the host GPU and wait for the GPU to finish it
// (docs/PERF.md "Why the old panel was slow", docs/UI.md finding 3: one pixel a frame costs about
// as much as the whole screen). On a phone that wait also stops the CPU and GPU working in
// parallel. These switches skip framebuffer reads that nothing uses in the current scene.
// Both are off by default ([perf] in usum-onescreen.ini, or the live command "perfgate").
namespace OneScreen
{
    namespace PerfGate
    {
        const uint32_t ProbeGate = 1u << 0;   // [perf] probe_gate = on: bottom-screen probes only where used
        const uint32_t BlackGate = 1u << 1;   // [perf] black_check = gated: the battle HUD's fade check only
                                              // while a battle layer is up
        const uint32_t BattleGate = 1u << 2;  // [perf] battle_gate = on: in battle, the Mega / Z probe only
                                              // round the move list, and the fade check now and then while
                                              // the game waits in a menu (each with its own gate above on)

        uint32_t Get(void);                   // the switches in use
        void Set(uint32_t bits);

        // "perfgate" arguments: "on", "off", "probes on|off", "black on|off", "battle on|off", "status" (or empty).
        // Updates `bits`; false for anything else.
        bool ParseCommand(const std::string &args, uint32_t &bits);
        std::string Describe(uint32_t bits);  // "perfgate: probes gated, black check gated, battle gated"

        // Which of Actions' bottom-screen probes run this frame.
        const uint32_t WantXMenu = 1u << 0;   // X menu shown / page 2 (field)
        const uint32_t WantParty = 1u << 1;   // the Party screen's plain list
        const uint32_t WantBattle = 1u << 2;  // Mega / Z / Ultra Burst buttons, Z move list
        const uint32_t WantAll = WantXMenu | WantParty | WantBattle;

        enum class ProbeScene : uint8_t { Other, Field, Party, Battle };

        struct ProbeInputs
        {
            bool gate = false;                 // ProbeGate on
            ProbeScene scene = ProbeScene::Other;
            int fieldState = -1;               // FieldState(): 0 walking or standing, -1 unknown
            bool busy = false;                 // an action or a quick save is running
            bool xmenuSeen = false;            // the last X menu probe saw the menu
            uint32_t framesSinceXPress = 0xFFFFFFFFu; // passes since the game last saw an X press
            uint32_t framesInField = 0xFFFFFFFFu;     // passes since the field scene came up
            bool battleGate = false;           // BattleGate on, and the battle menus are being read
            uint32_t framesSinceMoves = 0;     // passes since the game's move list was last up
            uint32_t framesSinceActive = 0xFFFFFFFFu; // frames since the field last needed the probe
        };

        // After the field last needed the X menu probe (a menu state, an action, the menu seen),
        // it keeps running this many frames: the game's menu slides out after the state is back
        // to 0, and the flag must read false before the probe stops.
        const uint32_t FieldLinger = 30;

        // The field state alone starts the probe before the menu slides in. An X press, and the
        // first moments of the field (back from a screen the menu opened), start it as well: a
        // state read wrong or late must not keep the HD menu away, and XMenu.cpp's "the game
        // dropped the X press" retry would close a menu nobody looked for.
        const uint32_t XPressFrames = 120, FieldEntryFrames = 120;

        // Battle: only the move list has the Mega / Z / Ultra Burst button. The probe goes on this
        // long after the list went, so a single read that misses the list (another object on top
        // of the game's menus for a moment) does not take the button away.
        const uint32_t MovesLinger = 15;

        // True while the field needs the X menu probe on its own (before the linger).
        bool FieldActive(const ProbeInputs &in);
        uint32_t ProbeWant(const ProbeInputs &in);

        // The battle HUD's fade check: whether this frame reads the top screen, and whether the
        // HUD steps aside. Two black frames in a row are a fade (one can be a flash). The first
        // read after a pause decides alone: a layer that comes up in the middle of a fade must
        // not show on the black for a frame or two.
        // calm: the game waits in its command menu or move list, where no fade is expected. Then
        // only every CalmEvery-th frame is read, not none: if that is ever wrong, the HUD still
        // steps aside a few frames later.
        const int CalmEvery = 6;
        struct BlackWatch
        {
            int skipped = 0;                   // calm frames since the last read
            int black = 0;                     // black reads in a row
            bool watching = false;             // read since a layer came up

            // gate: BlackGate on; wanted: a battle layer is up.
            bool Due(bool gate, bool wanted, bool calm = false);
            // After Due() said yes: what the read found.
            void Note(bool isBlack);
            bool StepAside(void) const { return black >= 2; }
        };
    }
}
