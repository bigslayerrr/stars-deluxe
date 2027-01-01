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
// All on by default. Off again: probe_gate = off, black_check = always, battle_gate = off under
// [perf] in usum-onescreen.ini, or the live command "perfgate off".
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

        // "perfgate" arguments: "on", "off", "probes on|off", "black on|off", "battle on|off", "status" (or empty)
        // update `bits`; "gap N" sets the battle probe's settled gap (SetBattleGap) and "log on|off" the
        // once-a-second line (SetLog), each with its answer in `reply`. False for anything else.
        bool ParseCommand(const std::string &args, uint32_t &bits, std::string *reply = nullptr);
        std::string Describe(uint32_t bits);  // "perfgate: probes gated, black check gated, battle gated"
        const char *const Usage = "perfgate: use on, off, probes on|off, black on|off, battle on|off, gap N (1-60), log on|off or status";

        // Which of Actions' bottom-screen probes run this frame.
        const uint32_t WantXMenu = 1u << 0;   // X menu shown / page 2 (field)
        const uint32_t WantParty = 1u << 1;   // the Party screen's plain list
        const uint32_t WantBattle = 1u << 2;  // Mega / Z / Ultra Burst buttons, Z move list
        const uint32_t WantAll = WantXMenu | WantParty | WantBattle;
        // The probe's gate is open but this frame skips its read (ThinEvery): its last result stands.
        // Neither bit: the gate is closed and the probe reads as not seen.
        const uint32_t ThinXMenu = WantXMenu << 8;
        const uint32_t ThinBattle = WantBattle << 8;
        // With WantBattle or ThinBattle: the battle probe is settled (BattleGap) - confirmed, and nothing that may
        // change the button (the list coming up, R, a touch, an action) in the last PowerSettleFrames.
        const uint32_t SettledBattle = WantBattle << 16;

        // The battle probe, settled, reads one frame in this many (default BattleSettledGap; "perfgate gap N").
        // The X menu probe keeps ThinEvery.
        const uint32_t BattleSettledGap = 15, BattleGapMin = 1, BattleGapMax = 60;
        uint32_t BattleGap(void);
        void SetBattleGap(uint32_t gap);      // clamped to BattleGapMin..BattleGapMax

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
            bool noMenuBefore = false;         // the field came up with no X menu to come back to (FieldEntry)
            uint32_t framesSinceXMenuRead = 0xFFFFFFFFu; // passes since the X menu probe last read the screen
            bool xmenuSettled = false;         // its last ThinSettle reads in a row agreed
            bool battleGate = false;           // BattleGate on, and the battle menus are being read
            uint32_t framesSinceMoves = 0;     // passes since the game's move list was last up
            uint32_t framesSinceActive = 0xFFFFFFFFu; // frames since the field last needed the probe
            uint32_t framesSincePowerRead = 0xFFFFFFFFu; // passes since the battle probe last read the screen
            bool powerSettled = false;         // its 3-read confirmation is through (no new sighting pending)
            uint32_t framesSinceMovesCame = 0; // passes since the move list came up (after a gap, or unreadable)
            uint32_t framesSincePowerInput = 0xFFFFFFFFu; // passes since R, a new touch or an action in battle
            uint32_t battleGap = BattleSettledGap; // BattleGap()
        };

        // After the field last needed the X menu probe (a menu state, an action, the menu seen),
        // it keeps running this many frames: the game's menu slides out after the state is back
        // to 0, and the flag must read false before the probe stops.
        const uint32_t FieldLinger = 30;

        // The field state alone starts the probe before the menu slides in. An X press, and the
        // first moments of the field (back from a screen the menu opened), start it as well: a
        // state read wrong or late must not keep the HD menu away, and XMenu.cpp's "the game
        // dropped the X press" retry would close a menu nobody looked for.
        // Not after a battle or a door: the X menu can't have been open (FieldEntry).
        const uint32_t XPressFrames = 120, FieldEntryFrames = 120;

        const int MenuState = 4;               // the field's menu is up (Scene.hpp FieldStateMenu); 1 to 3: it comes
        // Someone talks, or a story scene runs (docs/OFFSETS.md): the menu can't be open then either.
        const int TalkState = 17;
        // What the field came up from. The X menu can only still be open after a screen it opened itself. A battle (then
        // maybe a Pokédex entry or an evolution) closes it, and through a door or on to another map the field follows
        // itself: no other scene between, and the menu not open when it went. Those first 120 frames were read in vain:
        // some 3 slow seconds after every door on a Mali-G615, 17 ms a read.
        struct FieldEntry
        {
            bool field = false;                // the scene last pass
            bool battle = false, other = false; // since the field was last up
            bool closed = false;               // the field's state said its menu is closed (0 or TalkState), and nothing since that it opened
            bool noMenu = false;               // for the field that is up

            // Every pass. named: the scene could be read (between two maps there is none). True when the field came up.
            bool Step(ProbeScene scene, bool named, int state, bool xmenuSeen)
            {
                const bool now = scene == ProbeScene::Field, came = now && !field;
                if (came)
                {
                    noMenu = battle || (closed && !other);
                    battle = other = closed = false;
                }
                else if (!now && named)
                    (scene == ProbeScene::Battle ? battle : other) = true;
                if (now && (xmenuSeen || (state > 0 && state <= MenuState)))
                    closed = false;
                else if (now && (state == 0 || state == TalkState))
                    closed = true;
                field = now;
                return came;
            }
        };
        // Battle: only the move list has the Mega / Z / Ultra Burst button. The probe goes on this
        // long after the list went, so a single read that misses the list (another object on top
        // of the game's menus for a moment) does not take the button away.
        const uint32_t MovesLinger = 15;

        // Thinning: while the X menu or battle probe's gate is open and nothing changes (a conversation or story
        // scene in the field, the move list waiting for a choice), it reads one frame in ThinEvery and its result
        // stands in between. 3: a menu that closes meanwhile is noticed within 3 frames, and the battle results'
        // 2-frame age limit (Actions.cpp) still holds between reads without a special case.
        // Every frame again while something may change: after an X press, an action, a result that has not held
        // ThinSettle reads in a row (the battle button's 3-read confirmation, the X menu coming or going).
        // One frame in ThinEvery, whatever the settled gap, in the field's first frames (as above) and for
        // PowerSettleFrames after the move list came up or R / a touch / an action in battle (the button slides in
        // after the list, and the Z rows up to ZListNoticeFrames after a Z tap): the first sighting starts every frame.
        // The battle probe once settled (SettledBattle): one read in BattleGap frames, not ThinEvery. The game's
        // menu state, not the probe, tells it the list went (battle_gate); a settled read that disagrees with the
        // last result starts the 3-read confirmation over, and that is every frame again (BattleUrgent).
        const uint32_t ThinEvery = 3, ThinSettle = 3, PowerSettleFrames = 60;
        // In TalkState with no menu seen, one X menu read in this many: a long story scene has nothing to see there.
        const uint32_t TalkGap = 15;
        // The Z / Burst hold (Actions.cpp: a button seen clearly in the last 30 frames still counts) covers
        // as many settled reads as 30 frames do at 1 in 3.
        const uint32_t PowerHoldFrames = 30, PowerHoldReads = PowerHoldFrames / ThinEvery;
        uint32_t PowerHold(bool settled);     // frames: PowerHoldFrames, or PowerHoldReads settled reads

        // True while the field needs the X menu probe on its own (before the linger).
        bool FieldActive(const ProbeInputs &in);
        // The Want bits of the probes that read this frame, and the Thin bits of those that keep their last result.
        uint32_t ProbeWant(const ProbeInputs &in);

        // "perfgate log on" (off by default): once a second a line with the battle menu and that second's reads.
        // Counters only; the battle screen says the menu, the probes and the fade check count.
        enum class LogMenu : uint8_t { Other, Command, Moves };
        void SetLog(bool on);
        bool LogOn(void);
        void NoteMenu(LogMenu menu);
        void CountBattleRead(void);           // the battle probe read the bottom screen
        void CountBattleThinned(void);        // its gate open, the read skipped
        void CountXMenuRead(void);
        void CountFadeRead(void);             // the HUD's fade check read the top screen
        // True once a second (`nowMs`: osGetTime) with the line in `line`; the counters start again.
        bool TakeLogLine(uint64_t nowMs, std::string &line);

        // A read of the picture at most every so often, in the console's own time. While a scene loads behind a black
        // screen the game swaps its pictures about 290 times a second, not 30, and a check in every one of them copied
        // that many pictures back from the GPU: over 5 s of black after Pokémon Refresh on a Mali-G720, 7 ms a copy.
        // ReadGap lets every picture of a 30 or 60 fps scene through; BlackGap, for a screen known to be black, those of
        // a 30 fps scene. FadeGap, for the battle HUD's fade check while the picture isn't black: read in every picture of
        // the way into a battle (up to 50 a second), the copies took 430 to 650 ms of each second on a Mac (28 Dec).
        const uint32_t ReadGap = 12, BlackGap = 30, FadeGap = 90;   // milliseconds
        // The lower screen in its own window: is it black? It copied the whole picture back in every one of a page's 30 pictures a
        // second (260 to 500 ms of each second on a Mali-G720, 29 Dec). A lit one is looked at now and then, the first black look is
        // checked at the very next picture. `flying`: the map's fade has to be seen at once.
        inline uint32_t PanelGap(int blackReads, bool flying)
        {
            return flying || blackReads == 1 ? ReadGap : blackReads >= 2 ? BlackGap : FadeGap;
        }
        struct ReadPace
        {
            uint64_t last = 0;
            bool started = false;

            bool Due(uint64_t nowMs, uint32_t gap)
            {
                if (started && nowMs - last < gap)
                    return false;
                last = nowMs;
                return started = true;
            }
            void Reset(void) { started = false; }
        };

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
            // Milliseconds from the last read to the next (ReadPace::Due): a layer's first read, and the one that says
            // whether a black picture was a flash, in the next picture.
            uint32_t Gap(void) const { return StepAside() ? BlackGap : watching && black == 0 ? FadeGap : ReadGap; }
        };
    }
}
