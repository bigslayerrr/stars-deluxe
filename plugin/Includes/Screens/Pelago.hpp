#pragma once
#include "Screens/NativeScreen.hpp"
#include "ScreenMatch.hpp"

namespace OneScreen
{
    constexpr const char *PelagoScene = "main:0064787C";
    constexpr UI::Rect PelagoArea = { 4, 216, 392, 24 };
    // The B Back / B No hint in Mohn's menus: above his nameplate, clear of the game's message
    // box (a two-line message, e.g. on a Pokemon's page, reaches down to the bar's row).
    constexpr UI::Rect PelagoHintArea = { 36, 128, 120, 24 };
    const u32 WorldPelagoIsle = 1u << 22;
    const u32 WorldPelagoAsk = 1u << 23;
    const u32 WorldPelagoMessage = 1u << 24;
    const u32 WorldPelagoClear = 1u << 25; // stable dimmed-isle goodbye, neither bright arrows nor pills
    const u32 WorldPelagoMask = WorldPelagoIsle | WorldPelagoAsk | WorldPelagoMessage | WorldPelagoClear;

    // Menu: one of Mohn's menus with the game's back arrow (bottom-left), not the isle. Only the
    // screen decides it (DecodePelago never returns it).
    enum class PelagoView : u8 { Other, Isle, Ask, Menu };
    constexpr u32 PelagoBottomSampleCount = 12;
    // The screen's samples: the 12 above, then three on Mohn's back arrow.
    constexpr u32 PelagoScreenSampleCount = PelagoBottomSampleCount + 3;
    const std::vector<SamplePoint> &PelagoScreenPoints();
    bool PelagoBackArrow(const Sample *arrow); // the three arrow samples, bright (no modal dimmer)
    PelagoView DecodePelagoScreen(const Sample *samples); // PelagoScreenPoints() order
    const std::vector<SamplePoint> &PelagoSamplePoints();
    PelagoView DecodePelago(const Sample *samples);
    bool PelagoClear(const Sample *samples);
    u32 PelagoBottomFlags(const Sample *samples);
    // Ask can flicker between matching and unknown. Require three matches,
    // hold for six missing observations, cancel on another recognised view.
    class PelagoBottomProbe
    {
    public:
        static constexpr u32 AskHoldSamples = 6;
        u32 Update(u32 flags);
    private:
        u32 m_candidate = 0, m_hits = 0, m_askHits = 0, m_askAge = 0;
    };
    bool PelagoMessage(const Sample *samples); // Mohn's blue nameplate + cyan message edges
    // the same checks read straight from the screen; tolerant: small windows
    // and wider colour ranges (ScreenMatch.hpp); off: exactly the single-pixel checks above.
    // squeeze: the top screen's widescreen squeeze about x=200 (1 = none), as in Actions.cpp.
    u32 PelagoBottomFlagsAt(const Match::Source &src, bool tolerant);
    bool PelagoMessageAt(const Match::Source &src, float squeeze, bool tolerant);
    // The Pelago screen's view (DecodePelagoScreen) from a Source.
    PelagoView PelagoScreenViewAt(const Match::Source &src, bool tolerant);
    const std::vector<SamplePoint> &PelagoMessagePoints();
    bool IsPelago(const std::string &scene, bool resortLoaded);
    // Poké Pelago's place for the game's touch screen, once a frame: also while it closes (its parts are gone, no scene
    // is read yet), else the window would jump to the usual place for its last frames.
    bool PelagoPlace(bool before, const std::string &scene, bool detected);
#ifdef __3DS__
    bool PelagoDetected(u32 sceneManager, const std::string &scene);
#endif
    const ActionDef &PelagoLeaveAction(bool close = false);

    class PelagoScreen : public NativeScreen
    {
    public:
        const char *Name() const override { return "pelago"; }
        const char *Scene() const override { return PelagoScene; }
        UI::Rect Area() const override;
        u32 CaptureKeys() const override;
        const std::vector<SamplePoint> &Samples() const override { return PelagoScreenPoints(); }
        void Begin(std::vector<std::string> &log) override;
        void Sampled(const Sample *samples, std::vector<std::string> &log) override;
        int SampleRadius() const override { return 2; }
        void SampledFrom(const Match::Source &src, const Sample *centres, std::vector<std::string> &log) override;
        // Isle: L/R/Start/B bar. Menu (Mohn's menus): B taps the game's back arrow. Ask (a Yes/No
        // the player reached): B taps No. Without these B did nothing in Mohn's menu, and in beta.9
        // the arrow was hidden too, so the menu could not be left (a player, Windows, 8 Dec).
        bool Ready() const override { return m_view != PelagoView::Other && m_hits >= 3 && !m_busy; }
        const ActionDef *Key(u32 key, std::vector<std::string> &log) override;
        void ActionDone(std::vector<std::string> &log) override;
        bool Shows() const override;
        void SetClock(u32 ms) override;
        u32 DrawKey() const override;
        void Draw(UI::Canvas &canvas) const override;
        std::string Status() const override;
    private:
        void Reset(void);
        PelagoView m_view = PelagoView::Other;
        u32 m_hits = 0;
        bool m_busy = false;
        // Alola Edge / Honeycomb (Screens/PelagoStyled.hpp), milliseconds
        static const s32 StepHold = 1500;   // the plate waits so long for the next isle
        static const s32 Away = 400;        // no time came for so long: it was gone in between
        PelagoView m_drawn = PelagoView::Isle;
        u32 m_now = 0, m_shownAt = 0, m_stepAt = 0;
        int m_step = 0;                     // -1: L, 1: R was the last key
    };
}
