#include "PerfGate.hpp"

#include <atomic>
#include <cstdio>

namespace OneScreen
{
    namespace PerfGate
    {
        // Read by the OSD callbacks (the game's present), written by the plugin thread.
        static std::atomic<uint32_t> s_bits{0};

        uint32_t Get(void) { return s_bits.load(std::memory_order_relaxed); }
        void Set(uint32_t bits) { s_bits.store(bits & (ProbeGate | BlackGate | BattleGate), std::memory_order_relaxed); }

        static std::atomic<uint32_t> s_battleGap{BattleSettledGap};
        uint32_t BattleGap(void) { return s_battleGap.load(std::memory_order_relaxed); }
        void SetBattleGap(uint32_t gap)
        {
            s_battleGap.store(gap < BattleGapMin ? BattleGapMin : gap > BattleGapMax ? BattleGapMax : gap,
                              std::memory_order_relaxed);
        }

        uint32_t PowerHold(bool settled)
        {
            const uint32_t reads = PowerHoldReads * BattleGap();
            return settled && reads > PowerHoldFrames ? reads : PowerHoldFrames;
        }

        static std::string Squash(const std::string &text)
        {
            std::string out;
            bool space = false;
            for (char c : text)
            {
                if (c == ' ' || c == '\t')
                {
                    space = !out.empty();
                    continue;
                }
                if (space)
                    out += ' ';
                space = false;
                out += (c >= 'A' && c <= 'Z') ? (char)(c - 'A' + 'a') : c;
            }
            return out;
        }

        static std::string GapReply(void)
        {
            char text[80];
            std::snprintf(text, sizeof(text), "perfgate: battle probe gap %u (settled: 1 read in %u frames)",
                          (unsigned)BattleGap(), (unsigned)BattleGap());
            return text;
        }

        bool ParseCommand(const std::string &args, uint32_t &bits, std::string *reply)
        {
            const std::string a = Squash(args);
            if (a.empty() || a == "status")
            {
                if (reply)
                    *reply = Describe(bits) + "; battle probe gap " + std::to_string(BattleGap()) + ", log " + (LogOn() ? "on" : "off");
                return true;
            }
            if (a == "log on" || a == "log off")
            {
                SetLog(a == "log on");
                if (reply) *reply = std::string("perfgate: log ") + (LogOn() ? "on" : "off");
                return true;
            }
            if (a == "gap" || a.compare(0, 4, "gap ") == 0)
            {
                if (a.size() > 4)
                {
                    const std::string n = a.substr(4);
                    if (n.empty() || n.size() > 6 || n.find_first_not_of("0123456789") != std::string::npos)
                        return false;
                    uint32_t gap = 0;
                    for (char c : n) gap = gap * 10 + (uint32_t)(c - '0');
                    SetBattleGap(gap);
                }
                if (reply) *reply = GapReply();
                return true;
            }
            if (a == "on") { bits = ProbeGate | BlackGate | BattleGate; return true; }
            if (a == "off") { bits = 0; return true; }
            if (a == "probes on") { bits |= ProbeGate; return true; }
            if (a == "probes off") { bits &= ~ProbeGate; return true; }
            if (a == "black on") { bits |= BlackGate; return true; }
            if (a == "black off") { bits &= ~BlackGate; return true; }
            if (a == "battle on") { bits |= BattleGate; return true; }
            if (a == "battle off") { bits &= ~BattleGate; return true; }
            return false;
        }

        std::string Describe(uint32_t bits)
        {
            return std::string("perfgate: probes ") + ((bits & ProbeGate) ? "gated" : "always")
                   + ", black check " + ((bits & BlackGate) ? "gated" : "always")
                   + ", battle " + ((bits & BattleGate) ? "gated" : "always");
        }

        bool FieldActive(const ProbeInputs &in)
        {
            return in.scene == ProbeScene::Field
                   && (in.fieldState != 0 || in.busy || in.xmenuSeen || in.framesSinceXPress < XPressFrames
                       || (in.framesInField < FieldEntryFrames && !in.noMenuBefore));
        }

        // Something may change on the bottom screen soon: the open probe reads every frame.
        static bool FieldUrgent(const ProbeInputs &in)
        {
            return in.busy || !in.xmenuSettled || in.framesSinceXPress < XPressFrames;
        }

        // !powerSettled: a sighting to confirm, also a settled read that disagreed with the last result.
        static bool BattleUrgent(const ProbeInputs &in)
        {
            // Without battle_gate the move list is not known to have come up: every frame, as before.
            return !in.battleGate || in.busy || !in.powerSettled;
        }

        // The button may come or change soon: not every frame, but not the settled gap either.
        static bool BattleWatchful(const ProbeInputs &in)
        {
            return in.framesSinceMovesCame < PowerSettleFrames || in.framesSincePowerInput < PowerSettleFrames;
        }

        uint32_t ProbeWant(const ProbeInputs &in)
        {
            if (!in.gate)
                return WantAll;
            switch (in.scene)
            {
            case ProbeScene::Battle:
                if (in.battleGate && !in.busy && in.framesSinceMoves >= MovesLinger)
                    return 0;
                if (BattleUrgent(in))
                    return WantBattle;
                if (BattleWatchful(in))
                    return in.framesSincePowerRead < ThinEvery ? ThinBattle : WantBattle;
                return SettledBattle
                       | (in.framesSincePowerRead < (in.battleGap < BattleGapMin ? BattleGapMin : in.battleGap) ? ThinBattle
                                                                                                         : WantBattle);
            case ProbeScene::Party:
                return WantParty;
            case ProbeScene::Field:
                if (!FieldActive(in) && in.framesSinceActive >= FieldLinger)
                    return 0;
                return !FieldUrgent(in) && in.framesSinceXMenuRead < (in.fieldState == TalkState && !in.xmenuSeen ? TalkGap : ThinEvery)
                           ? ThinXMenu : WantXMenu;
            default:
                // An action that waits on a probe in another scene (none today) still gets all of them.
                return in.busy ? WantAll : 0;
            }
        }

        static std::atomic<bool> s_logOn{false};
        static std::atomic<uint8_t> s_logMenu{0};
        static std::atomic<uint32_t> s_logBattle{0}, s_logThinned{0}, s_logXMenu{0}, s_logFade{0};
        static uint64_t s_logSince = 0;       // plugin thread only (TakeLogLine)

        void SetLog(bool on)
        {
            s_logBattle = s_logThinned = s_logXMenu = s_logFade = 0;
            s_logSince = 0;
            s_logOn.store(on, std::memory_order_relaxed);
        }
        bool LogOn(void) { return s_logOn.load(std::memory_order_relaxed); }
        void NoteMenu(LogMenu menu) { s_logMenu.store((uint8_t)menu, std::memory_order_relaxed); }
        void CountBattleRead(void) { s_logBattle.fetch_add(1, std::memory_order_relaxed); }
        void CountBattleThinned(void) { s_logThinned.fetch_add(1, std::memory_order_relaxed); }
        void CountXMenuRead(void) { s_logXMenu.fetch_add(1, std::memory_order_relaxed); }
        void CountFadeRead(void) { s_logFade.fetch_add(1, std::memory_order_relaxed); }

        bool TakeLogLine(uint64_t nowMs, std::string &line)
        {
            if (!LogOn())
                return false;
            if (s_logSince == 0)              // the first pass after "log on": the second starts here
            {
                s_logBattle = s_logThinned = s_logXMenu = s_logFade = 0;
                s_logSince = nowMs ? nowMs : 1;
                return false;
            }
            if (nowMs - s_logSince < 1000)
                return false;
            const uint8_t menu = s_logMenu.load(std::memory_order_relaxed);
            char text[160];
            std::snprintf(text, sizeof(text),
                          "perfgate: %s, %lu ms: battle probe %u reads, %u thinned; x menu %u reads; fade check %u reads; gap %u",
                          menu == (uint8_t)LogMenu::Command ? "command menu" : menu == (uint8_t)LogMenu::Moves ? "move list" : "other",
                          (unsigned long)(nowMs - s_logSince), (unsigned)s_logBattle.exchange(0), (unsigned)s_logThinned.exchange(0),
                          (unsigned)s_logXMenu.exchange(0), (unsigned)s_logFade.exchange(0), (unsigned)BattleGap());
            line = text;
            s_logSince = nowMs;
            return true;
        }

        bool BlackWatch::Due(bool gate, bool wanted, bool calm)
        {
            if (gate && !wanted)
            {
                black = skipped = 0;
                watching = false;
                return false;
            }
            // Not in a layer's first frame, nor once a read was black.
            if (gate && calm && watching && black == 0 && ++skipped < CalmEvery)
                return false;
            skipped = 0;
            if (!gate) watching = true;        // every frame, as before the gate
            return true;
        }

        void BlackWatch::Note(bool isBlack)
        {
            black = !isBlack ? 0 : !watching || black >= 2 ? 2 : black + 1;
            watching = true;
        }
    }
}
