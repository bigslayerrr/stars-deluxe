#pragma once

#include "Screens/NativeScreen.hpp"
#include "Screens/RideStyled.hpp"
#include "ScreenMatch.hpp"

namespace OneScreen
{
    constexpr int RidePagerRows = 7;
    constexpr int RidePagerTextPoints = 16;     // samples along each row's name (2 lines of 8)

    struct RidePagerState
    {
        u32 object = 0;
        u32 count = 0, cursor = 0;
        u8 current = 0xFF;
        u8 ids[RidePagerRows] = {};
        bool dialog = false;
        // The list object's first bytes, for the usable-flag learner.
        static const u32 RawBytes = 0x100;
        u8 raw[RawBytes] = {};
        bool rawValid = false;
    };

    // What the bottom screen shows of the list, read through a Match::Source
    // (the samples, or tolerant windows).
    struct RidePagerReading
    {
        bool valid = false;
        unsigned usable = 0, registered = 0;
        unsigned known = 0;   // rows whose usable bit is certain (tolerant: rows off the cursor)
        int inkCut = 50;      // the cursor row's ink threshold used
    };
    // Off (tolerant = false): exactly the older reading (button colours, name ink < 50 on every
    // row). On: rows off the cursor by their button (usable white-blue, unusable grey: flat
    // areas that survive scaling); the cursor row, whose button pulses either way, by its
    // name's ink against a threshold set between the other rows' black and grey names (a blurred
    // screen lifts black ink above 50).
    RidePagerReading RidePagerRead(const RidePagerState &state, const Match::Source &src, bool tolerant);

    // The game state for "usable". No field is known, so it is learned on the
    // device: each certain pixel reading (rows off the cursor) is checked against the list
    // object's bytes, keeping the layouts that agree every time: a byte per row (non-zero or
    // zero = usable), or a bit per row or per ride id in a u8 / u16 / u32. Once one layout is
    // left after three readings with usable and unusable rows (three different ones), it is
    // the game state; the pixels then only confirm.
    class RideUsableLearner
    {
    public:
        void Reset(void);
        void Observe(const RidePagerState &state, unsigned usable, unsigned known);
        bool Learned(void) const;
        unsigned Predict(const RidePagerState &state) const;
        std::string Describe(void) const;
    private:
        enum Kind : u8 { RowNonZero, RowZero, BitRow8, BitRow16, BitRow32, BitId8, BitId16, BitId32, Kinds };
        bool Holds(const RidePagerState &state, u32 offset, Kind kind, unsigned row) const;
        bool UsableAt(const RidePagerState &state, u32 offset, Kind kind, unsigned row, bool &ok) const;
        std::vector<u8> m_alive;     // [offset * Kinds + kind]
        unsigned m_mixed = 0;        // readings with both usable and unusable known rows
        unsigned m_lastMask = ~0u, m_distinct = 0;
    };

    bool RidePagerValid(const RidePagerState &state);
    const char *RidePagerName(unsigned id);
    const char *RidePagerHint(unsigned id, bool available);
    const char *RidePagerRowButton(unsigned row);
#ifdef __3DS__
    // Scans the scene stack; never recognises the Pager from field state alone.
    RidePagerState ReadRidePager(u32 sceneManager, const std::string &scene);
#endif

    class RidePagerScreen : public NativeScreen
    {
    public:
        const char *Name() const override { return "ride-pager"; }
        const char *Scene() const override { return "FieldRo"; }
        // HD: a dock on the right (the X menu's frame), so the field stays in view.
        UI::Rect Area() const override;
        u32 CaptureKeys() const override;
        const std::vector<SamplePoint> &Samples() const override;
        void Begin(std::vector<std::string> &log) override;
        void SetState(const RidePagerState &state);
        void Sampled(const Sample *samples, std::vector<std::string> &log) override;
        int SampleRadius() const override { return 1; }
        void SampledFrom(const Match::Source &src, const Sample *centres, std::vector<std::string> &log) override;
        bool Ready() const override;
        const ActionDef *Key(u32 key, std::vector<std::string> &log) override;
        bool TakesTaps(void) const override { return Ready(); }
        u32 Tap(s32 x, s32 y, std::vector<std::string> &log) override;
        u32 PendingKey(void) override;
        void ActionDone(std::vector<std::string> &log) override;
        u32 DrawKey() const override;
        void Draw(UI::Canvas &canvas) const override;
        std::string Status() const override;
        bool Available(unsigned row) const;
        bool Registered(unsigned row) const;
        // Alola Edge / Honeycomb (RideStyled.hpp), while the host draws our slices.
        static bool Styled(void);
        // The time now, before SetState and before DrawKey, and the rides' icons by ride id (0: not loaded yet).
        void SetClock(u32 ms) override { m_now = ms; }
        void SetIcons(const u16 *icons);
    private:
        Screens::RideView View(void) const;
        Screens::RideClock Clock(void) const;
        RidePagerState m_state;
        unsigned m_usable = 0, m_registered = 0;
        unsigned m_candidate = ~0u, m_stable = 0, m_badSamples = 0;
        unsigned m_glitch = 0;
        RideUsableLearner m_learner;
        bool m_learnLogged = false;
        void Apply(const RidePagerReading &read, std::vector<std::string> &log);
        bool m_moving = false;      // the running action is a cursor move      // frames a changed/invalid list has been read while ready
        std::string m_debug;
        unsigned m_samples = 0, m_begins = 0, m_structResets = 0, m_invalidResets = 0, m_sampleResets = 0;
        bool m_ready = false, m_busy = false;
        int m_tapTarget = -1;       // a tapped row the cursor walks to, then A
        int m_refusedRow = -1;              // A was pressed on this greyed row: say why
        u32 m_version = 0;
        u16 m_icons[RidePagerRows] = {};
        u32 m_now = 0, m_shownMs = 0, m_movedMs = 0;
        bool m_opened = false;              // came in since Begin: not again when the list is read anew
        bool m_calling = false;             // the running action is a ride being called or left
        int m_from = -1;                    // the row the cursor left at m_movedMs
        mutable u32 m_drawKey = 0;
    };
}
