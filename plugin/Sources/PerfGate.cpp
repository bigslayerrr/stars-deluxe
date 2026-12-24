#include "PerfGate.hpp"

#include <atomic>

namespace OneScreen
{
    namespace PerfGate
    {
        // Read by the OSD callbacks (the game's present), written by the plugin thread.
        static std::atomic<uint32_t> s_bits{0};

        uint32_t Get(void) { return s_bits.load(std::memory_order_relaxed); }
        void Set(uint32_t bits) { s_bits.store(bits & (ProbeGate | BlackGate | BattleGate), std::memory_order_relaxed); }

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

        bool ParseCommand(const std::string &args, uint32_t &bits)
        {
            const std::string a = Squash(args);
            if (a.empty() || a == "status") return true;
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
                       || in.framesInField < FieldEntryFrames);
        }

        uint32_t ProbeWant(const ProbeInputs &in)
        {
            if (!in.gate)
                return WantAll;
            switch (in.scene)
            {
            case ProbeScene::Battle:
                return in.battleGate && !in.busy && in.framesSinceMoves >= MovesLinger ? 0 : WantBattle;
            case ProbeScene::Party:
                return WantParty;
            case ProbeScene::Field:
                return FieldActive(in) || in.framesSinceActive < FieldLinger ? WantXMenu : 0;
            default:
                // An action that waits on a probe in another scene (none today) still gets all of them.
                return in.busy ? WantAll : 0;
            }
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
