#pragma once

// The HD battle menu's input fast-path, behind [battle] fast_input (default off).
//
// Today the menu taps the game's hidden touch menu only after it has been still for 30 frames
// (command menu) or 10 (move list): a tap while the game's menu slides in only moves its cursor.
// With fast_input on:
//  - Arrival: the tap goes on the first frame the game's menu reports it is input-ready, read
//    from one byte of the menu object ([battle] fast_ready_command / fast_ready_moves,
//    "OFFSET=VALUE" or "OFFSET&MASK=VALUE"). No byte known yet: the old still-frame wait is the
//    fallback, so the switch is safe to turn on before the byte is found. The candidates come
//    from the device log (ReadyCandidates below, logged as "fast-input: ready candidates ...").
//  - One press is kept while the game's menu is still coming (also across a gap of a few frames
//    in which the game shows no menu), sent once when it is ready: never dropped, never doubled.
//  - Flicker: once a choice is sent, the command bar stays hidden until the game's next command
//    menu is input-ready (or, without the byte, has been up ShowFrames in a row): the command
//    menu the game flashes between move animations no longer brings the bar back.
// Pure code (no game, framework or drawing calls): tests/battle_fast_input_test.cpp.

#include <cstdint>
#include <string>
#include <vector>

namespace OneScreen
{
namespace Screens
{
namespace FastInput
{
    // One byte of the game's menu object that says "input-ready".
    struct ReadyByte
    {
        uint16_t offset = 0;
        uint8_t mask = 0xFF;
        uint8_t value = 0;
        bool set = false;
        bool Matches(uint8_t b) const { return set && (uint8_t)(b & mask) == value; }
    };

    // "0x1F4=3", "0x1F4&0x0F=3", "500=3" (decimal); empty: not set. Returns false on a bad string
    // (`out` unchanged). The offset must lie inside the menu object (< 0x400).
    bool ParseReadyByte(const std::string &text, ReadyByte &out);
    std::string ReadyByteText(const ReadyByte &b);   // back to the ini form; "" when not set

    enum class By : uint8_t { None, Byte, Fallback };
    const char *ByName(By by);

    // Floor before any tap, whatever the byte says (a byte that matched on the first frame the
    // menu object exists would be the previous menu's state).
    static const uint32_t MinFrames = 2;

    // Per page (command menu, move list): when the game's menu has arrived.
    struct Arrival
    {
        uint32_t frames = 0;   // frames this page's game menu has been up
        bool ready = false;    // latched once true, until Reset
        By by = By::None;
        void Reset(void) { frames = 0; ready = false; by = By::None; }
        // One frame with the game's menu up. byteValid: the byte was read this frame. fallback:
        // the still frames the old path waits (CommandSettleFrames / MovesSettleFrames).
        bool Step(const ReadyByte &cfg, bool byteValid, uint8_t byte, uint32_t fallback);
    };

    // The press kept while the game's menu is coming: one choice (an action name), the latest
    // one the player made. Never more than one; a repeat of the same choice is not a second.
    struct Kept
    {
        const char *choice = nullptr;
        int page = -1;          // the page it was made on (BattlePage as int)
        uint32_t age = 0;       // frames kept while the game showed no menu
        uint32_t repeats = 0;   // the same choice pressed again (not sent twice)
        void Clear(void) { choice = nullptr; page = -1; age = 0; }
        void Offer(const char *c, int p)
        {
            if (choice == c && page == p) { repeats++; return; }
            choice = c; page = p; age = 0;
        }
    };
    // How long a kept press survives the game showing no menu (its menu re-showing in between).
    static const uint32_t KeepGapFrames = 45;
    // Without the byte: after a choice went, the command bar comes back once the game's command
    // menu has been up this long in a row (was 6 at the start of a turn: a menu the game flashed
    // between move animations brought the bar back for a moment). TODO(device): the log's
    // "command menu flashed Nf" lines say how long those flashes are; the byte makes it exact.
    static const uint32_t ReshowFrames = 12;

    // Timing for the device test: frames from the bar shown to the press, and from the press to
    // the tap. One line per choice: "fast-input: command shown->press 14f, press->tap 3f (byte)".
    struct Timing
    {
        uint32_t clock = 0, shownAt = 0, pressAt = 0;
        bool shown = false, pressed = false;
        std::string Line(const char *page, uint32_t sentAt, By by, bool fast) const;
    };

    // Device discovery of the ready byte: snapshots of the menu object's first bytes, one per frame
    // from the frame it appears. A candidate changes during the first frames, then holds its last
    // value from some frame on to the end (the slide-in finished). Listed as "+0x1F4 3 from f18",
    // earliest settle first, at most `max`.
    struct Candidate { uint16_t offset; uint8_t value; uint32_t from; };
    std::vector<Candidate> ReadyCandidates(const std::vector<std::vector<uint8_t>> &frames, size_t max = 8);
    std::string CandidatesLine(const char *page, const std::vector<Candidate> &c);
}
}
}
