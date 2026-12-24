#pragma once

// Stars Deluxe (link robustness): what the plugin must not do while a link may be live.
//
// The plugin runs inside the emulated console, so every SD-card call and every Process::Pause
// stops the whole emulated game, and with it the game's local-wireless frames (seen in the 17 Dec
// QA). While Festival Plaza, or a link started from it, is up,
// the plugin:
//   - writes nothing to the SD card on its own (screenshots, bursts, the quick-reset note, log
//     flushes; the log is kept in memory, capped, and written once that is over);
//   - looks for the command file far less often when no host app watches it;
//   - never pauses the game (photo mode, the plugin menu).
// It can't see host stalls itself: emulated time stops with the game, so a gap measured in the
// plugin is not the host's. Host stalls in a link are for the emulator to log.
// The decisions are pure (host tested, tests/link_guard_test.cpp). Whether a link may be live comes from the
// Festival Plaza watch (FestivalPlazaWatchActive, Screens/FestivalPlaza.hpp).

// With online play built in, the Plaza's session (OnlineSessionActive, Screens/OnlinePlaza.cpp) answers instead.
#include <cstddef>
#include <cstdint>
#include <string>

namespace OneScreen
{
    namespace LinkGuard
    {
        // Plugin passes run about 60 times a second.
        constexpr uint32_t CommandPollIdle = 30;     // no host watcher, no link: about twice a second (as before)
        constexpr uint32_t CommandPollLink = 300;    // no host watcher, in a link: about every 5 s
        constexpr size_t LogCap = 48 * 1024;         // in-memory log while a link may be live; the oldest lines go past this
        constexpr uint32_t TradeHoldPasses = 3600;   // about 60 s: no "Nothing was traded" this soon after a trade scene

        // Screenshots, bursts, the quick-reset note: never while a link may be live.
        inline bool AllowSdWrite(bool link) { return !link; }
        // Writing the buffered log: not while a link may be live (TrimLog bounds the memory).
        inline bool AllowLogFlush(bool link) { return !link; }
        // Photo mode and the plugin menu pause the whole game.
        inline bool AllowPause(bool link) { return !link; }
        // The plugin menu kept shut by AllowPause: whether its notice shows now. Select is also the Plaza's Leave key,
        // so at most once a minute. noticeAt: when it last showed (ms, 0: never), kept by the caller; set when it shows.
        inline bool MenuNoticeDue(uint64_t nowMs, uint64_t &noticeAt)
        {
            if (noticeAt != 0 && nowMs - noticeAt < 60000) return false;
            noticeAt = nowMs;
            return true;
        }
        // Cutscene skip: its key, Y, is the Plaza's own; it presses A on every other
        // frame, ends a demo (the trade's) at once and speeds scripts up. Never while a link may be live.
        inline bool AllowCutsceneSkip(bool link) { return !link; }
        // The command file. With the host app watching, its flag is a memory read and the file is
        // only opened when the app says one is waiting (the tester sent it on purpose).
        inline bool AllowCommandPoll(bool link, bool hostWatching, uint32_t frame)
        {
            if (hostWatching) return true;
            return frame % (link ? CommandPollLink : CommandPollIdle) == 0;
        }

        // Keeps the newest `cap` bytes of a line-per-entry log, cut at a line start. Returns the
        // bytes dropped (0: nothing to do).
        inline size_t TrimLog(std::string &buffer, size_t cap)
        {
            if (buffer.size() <= cap) return 0;
            size_t cut = buffer.size() - cap;
            const size_t nl = buffer.find('\n', cut == 0 ? 0 : cut - 1);
            cut = nl == std::string::npos ? buffer.size() : nl + 1;
            buffer.erase(0, cut);
            return cut;
        }

        // Festival Plaza, or a link started from it, is up: from the first look that finds the Plaza until the field
        // shows twice without it. A link battle's or trade's scenes in between (no field) keep it, so the trade's demo
        // is still inside. A look every 30 passes in the field (FestivalPlazaDetected: 16 reads of the scene manager).
        struct PlazaWatch
        {
            bool active = false;
            uint32_t passes = 0, misses = 0;
            // Each pass: whether to look now.
            bool Due(const std::string &scene) { return scene == "FieldRo" && ++passes >= 30; }
            void Looked(bool plaza)
            {
                passes = 0;
                misses = plaza ? 0 : misses + 1;
                if (plaza) active = true;
                else if (misses >= 2) active = false;
            }
        };

        // Scenes in which Pokémon may change hands in a link trade (or right after it): the trade
        // box, the trade scene, the trade evolution and its Pokédex entry.
        inline bool IsTradeScene(const std::string &scene)
        {
            return scene == "Box" || scene == "P2PTrade" || scene == "Evolution" || scene == "Zukan";
        }

        // Whether the error card may say "Your Pokémon are safe. Nothing was traded."
        //   battle: the session's link is a battle (as the Plaza reads it);
        //   unknownScene: a scene outside the Plaza / battle lobby / battle was seen this session;
        //   tradeSceneAt / now: the pass a trade scene was last seen (0: never) and this pass.
        // A trade scene seen this session or within TradeHoldPasses always wins over the mode, so
        // a stale "battle" mode (or a session that restarted under the error) can't claim it.
        inline bool SafeToClaim(bool battle, bool unknownScene, uint32_t tradeSceneAt, uint32_t now)
        {
            if (tradeSceneAt != 0 && now - tradeSceneAt <= TradeHoldPasses) return false;
            return battle || !unknownScene;
        }
    }

#ifdef __3DS__
    // A Festival Plaza session, or a link started from it, is up (Screens/OnlinePlaza.cpp).
    bool OnlineSessionActive(void);
#endif
}
