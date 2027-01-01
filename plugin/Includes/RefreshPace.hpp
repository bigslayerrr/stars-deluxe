#pragma once
#include "PerfGate.hpp"

namespace OneScreen
{
    namespace PerfGate
    {
        // Refresh's own rule, independent of fade, black and other readbacks.
        constexpr uint32_t RefreshIdleGap = 90, RefreshBurstMs = 250;
        constexpr uint64_t RefreshStallMs = 3000; // no successful bottom look, not a total command budget
        enum RefreshBits : unsigned { Tray = 1, Case = 2, Back = 4, Change = 8, Picker = 16 };
        struct RefreshPace
        {
            ReadPace pace;
            unsigned page = 0, generation = 1, raw = 0, bits = 0, trayHits = 0;
            uint64_t hotAt = 0, seenAt = 0, progressAt = 0;
            unsigned picture = 0, answeredPicture = 0, requestLooks = 0;
            bool pending = false;
            bool ready = false, haveRaw = false;
            void Scene(unsigned p, uint64_t t)
            {
                if (page == p) return;
                page = p; ++generation; raw = bits = trayHits = 0;
                pending = false; haveRaw = ready = false; hotAt = t; pace.Reset();
            }
            void Wake(uint64_t t) { hotAt = t; }
            unsigned Request(uint64_t t)
            {
                Wake(t); ready = false; pending = true; requestLooks = 0; progressAt = t;
                trayHits = 0; // a pre-input tray look cannot confirm a post-input command
                if (++generation == 0) ++generation;
                return generation;
            }
            void Cancel(unsigned ticket) { if (ticket && ticket == generation) pending = false; }
            unsigned Begin(uint64_t t, unsigned &samplePicture)
            {
                samplePicture = ++picture;
                if (pending && t - progressAt > RefreshStallMs)
                {
                    pending = ready = false;
                    if (++generation == 0) ++generation;
                }
                if (!page || !pace.Due(t, pending || t - hotAt <= RefreshBurstMs ? ReadGap : RefreshIdleGap))
                    return 0;
                ready = false;
                return generation;
            }
            bool Finish(unsigned ticket, unsigned samplePicture, unsigned reading, uint64_t t)
            {
                if (!page || !ticket || ticket != generation || samplePicture != picture ||
                    (pending && t - progressAt > RefreshStallMs)) return false;
                if (!haveRaw || reading != raw) Wake(t);
                haveRaw = true; raw = reading;
                trayHits = !(raw & Tray) ? 0 : trayHits < 2 ? trayHits + 1 : 2;
                bits = (raw & ~Tray) | (trayHits == 2 ? unsigned(Tray) : 0u);
                seenAt = t; answeredPicture = picture;
                if (pending) { progressAt = t; if (requestLooks < 2) ++requestLooks; }
                ready = trayHits != 1;
                return true;
            }
            bool Expired(unsigned ticket, unsigned expectedPage, uint64_t t) const
            {
                return ticket != generation || expectedPage != page || !pending ||
                       t - progressAt > RefreshStallMs;
            }
            bool Take(unsigned ticket, unsigned expectedPage, uint64_t now, unsigned &answer)
            {
                if (!pending || !requestLooks || !ready || answeredPicture != picture || !ticket || ticket != generation || expectedPage != page ||
                    now - seenAt > RefreshStallMs) return false;
                pending = false; answer = bits; return true;
            }
        };
    }
}
