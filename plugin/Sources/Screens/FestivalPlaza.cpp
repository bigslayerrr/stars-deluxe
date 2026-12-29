#include "SceneStack.hpp"
#include "Screens/FestivalPlaza.hpp"
#include "LinkGuard.hpp"
#include "Screens/PlazaStyled.hpp"
#include "Screens/OnlinePlaza.hpp"
#include "UI/Record.hpp"
#ifdef __3DS__
#include <CTRPluginFramework.hpp>
#include "Scene.hpp"
#endif

namespace OneScreen
{
    bool IsFestivalPlaza(const std::string &scene, bool subScreenLoaded)
    {
        return scene == "FieldRo" && subScreenLoaded;
    }
#ifdef __3DS__
    bool FestivalPlazaDetected(u32 sceneManager, const std::string &scene)
    {
        if (scene != "FieldRo") return false;
        using CTRPluginFramework::Process;
        u32 manager = 0;
        if (!Process::Read32(sceneManager, manager) || !manager) return false;
        // Observed after FieldRo: seven JoinFestaSubScreen responders.
        // Resolve ownership by CRO name; the research load address is not stable.
        for (u32 i = 0; i < SceneStackSlots; ++i)
        {
            u32 object = 0, vt = 0;
            if (!Process::Read32(manager + 4*i, object) || !object) break;
            if (Process::Read32(object, vt) && CroModuleName(CroModuleOf(vt)) == "JoinFestaSubScreen")
                return true;
        }
        return false;
    }

    static LinkGuard::PlazaWatch s_watch;
    static volatile bool s_watchActive = false;
    void FestivalPlazaWatchUpdate(u32 sceneManager, const std::string &scene)
    {
        if (!s_watch.Due(scene)) return;
        s_watch.Looked(FestivalPlazaDetected(sceneManager, scene));
        s_watchActive = s_watch.active;
    }
    bool FestivalPlazaWatchActive(void) { return s_watchActive; }
#endif
    const std::vector<SamplePoint> &FestivalPlazaSamplePoints()
    {
        // rs-fp1 and rs-fp-walk: identical circle interiors and icon colours.
        // Quit: both pill edges plus two dark message-border points (no text).
        static const std::vector<SamplePoint> points = {
            {40,113},{280,113},{103,203},{145,203},{187,203},
            {40,124},{280,124},{5,8},{5,38}
        };
        return points;
    }
    static bool Near(const Sample &s, const Sample &t)
    {
        const int tolerance = 20;
        return (int)s.r >= (int)t.r-tolerance && (int)s.r <= (int)t.r+tolerance
            && (int)s.g >= (int)t.g-tolerance && (int)s.g <= (int)t.g+tolerance
            && (int)s.b >= (int)t.b-tolerance && (int)s.b <= (int)t.b+tolerance;
    }
    FestivalView DecodeFestivalPlaza(const Sample *s)
    {
        if (Near(s[0],{229,55,14}) && Near(s[1],{47,212,229})
            && Near(s[2],{255,238,68}) && Near(s[3],{238,136,255}) && Near(s[4],{136,221,0}))
            return FestivalView::Hub;
        if (Near(s[0],{51,167,255}) && Near(s[1],{51,167,255})
            && Near(s[5],{113,187,253}) && Near(s[6],{113,187,253})
            && Near(s[7],{78,64,32}) && Near(s[8],{78,64,32}))
            return FestivalView::Quit;
        return FestivalView::Other;
    }
    FestivalView DecodeFestivalPlazaAt(const Match::Source &src, bool tolerant)
    {
        const auto &p = FestivalPlazaSamplePoints();
        if (!tolerant)
        {
            Sample s[FestivalSampleCount];
            for (u32 i = 0; i < FestivalSampleCount; i++) s[i] = Match::At(src, p[i].x, p[i].y);
            return DecodeFestivalPlaza(s);
        }
        // Hub: the five circles' interiors, flat colour; all five, anywhere within 2 px.
        const Match::Want hub[] = {
            { p[0].x, p[0].y, {229,55,14} }, { p[1].x, p[1].y, {47,212,229} }, { p[2].x, p[2].y, {255,238,68} },
            { p[3].x, p[3].y, {238,136,255} }, { p[4].x, p[4].y, {136,221,0} } };
        if (Match::CountNear(src, hub, 5, 32, 2) == 5) return FestivalView::Hub;
        // Quit: the two dark message-border points are what tell it from the Battle and Trade
        // views (identical at every other point, captures rs-fp-battle / -trade), so both must
        // match, within 1 px. The border is a thin line that blurs toward the salmon beside it
        // ((78,64,32) reads up to ~(140,105,75)), so a dark-brown range, still far from the
        // salmon (255,169,144) those views show at (5,38). The four blue Quit-pill points (on its
        // edges: what scaling blurs) 3 of 4 anywhere within 2 px.
        const Sample lo = {40, 30, 0}, hi = {160, 125, 100};
        const bool border = Match::InRangeAt(src, p[7].x, p[7].y, lo, hi, 1)
                         && Match::InRangeAt(src, p[8].x, p[8].y, lo, hi, 1);
        const Match::Want pill[] = {
            { p[0].x, p[0].y, {51,167,255} }, { p[1].x, p[1].y, {51,167,255} },
            { p[5].x, p[5].y, {113,187,253} }, { p[6].x, p[6].y, {113,187,253} } };
        if (border && Match::CountNear(src, pill, 4, 32, 2) >= 3) return FestivalView::Quit;
        return FestivalView::Other;
    }
    u32 FestivalPlazaProbe::Update(FestivalView view)
    {
        m_hubHits = view == FestivalView::Hub ? (m_hubHits < 3 ? m_hubHits+1 : 3) : 0;
        if (view == FestivalView::Quit)
        {
            if (m_quitHits < 3) ++m_quitHits;
            m_quitAge = 0;
        }
        else if (view == FestivalView::Hub || (m_quitHits && ++m_quitAge > 6))
            m_quitHits = m_quitAge = 0;
        return m_hubHits >= 3 ? WorldFestivalHub : m_quitHits >= 3 ? WorldFestivalQuit : 0;
    }
    const ActionDef &FestivalPlazaLeaveAction()
    {
        static const ActionDef def = [] {
            const auto hub = InScene("FieldRo").With(WorldFestivalActive | WorldFestivalHub);
            const auto quit = InScene("FieldRo").With(WorldFestivalActive | WorldFestivalQuit).Without(WorldFestivalHub);
            return ActionDef{"festival-leave", "Festival Plaza: Back, Quit once, wait for walking field", hub, {
                StepTap("festival_plaza.back").Guard(hub), StepWaitFor(quit,240), StepWait(20),
                StepTap("festival_plaza.quit").Guard(quit),
                StepWaitFor(InScene("FieldRo").With(WorldFestivalField).Without(WorldFestivalActive),1200)
            }};
        }();
        return def;
    }
    u32 FestivalPlazaScreen::CaptureKeys() const
    {
        // Leave is Select, not B: B is also run, and players running across the plaza left it
        // (tester, beta.1). The prompt takes a tap too.
        // X and Y: the hub's Battle and Trade circles, which link play starts from (the bottom
        // screen is hidden while the bar is up, so they were out of reach on desktop, 17 Dec).
        return Ready() ? ScreenKey::X | ScreenKey::Y | ScreenKey::L | ScreenKey::R | ScreenKey::Start | ScreenKey::Select : 0;
    }
    static bool s_quitShown = false;
    bool FestivalPlazaQuitShown(void) { return s_quitShown; }
    void FestivalPlazaScreen::Begin(std::vector<std::string> &log)
    {
        (void)log; m_probe = FestivalPlazaProbe{}; m_hub = m_busy = false; s_quitShown = false;
    }
    void FestivalPlazaScreen::Sampled(const Sample *samples, std::vector<std::string> &log)
    {
        (void)log;
        const u32 world = m_probe.Update(DecodeFestivalPlaza(samples));
        m_hub = world == WorldFestivalHub;
        s_quitShown = world == WorldFestivalQuit;
    }
    void FestivalPlazaScreen::SampledFrom(const Match::Source &src, const Sample *centres, std::vector<std::string> &log)
    {
        (void)centres; (void)log;
        const u32 world = m_probe.Update(DecodeFestivalPlazaAt(src, true));
        m_hub = world == WorldFestivalHub;
        s_quitShown = world == WorldFestivalQuit;
    }
    const ActionDef *FestivalPlazaScreen::Key(u32 key, std::vector<std::string> &log)
    {
        if (!Ready()) return nullptr;
        const auto hub = InScene("FieldRo").With(WorldFestivalActive | WorldFestivalHub);
        static const ActionDef party = {"festival-party", "Festival Plaza: Pokemon", hub,
            {StepTap("festival_plaza.pokemon").Guard(hub),StepWait(30)}};
        static const ActionDef bag = {"festival-bag", "Festival Plaza: Bag", hub,
            {StepTap("festival_plaza.bag").Guard(hub),StepWait(30)}};
        static const ActionDef profile = {"festival-profile", "Festival Plaza: Profile", hub,
            {StepTap("festival_plaza.profile").Guard(hub),StepWait(30)}};
        static const ActionDef battle = {"festival-battle", "Festival Plaza: Battle", hub,
            {StepTap("festival_plaza.battle").Guard(hub),StepWait(30)}};
        static const ActionDef trade = {"festival-trade", "Festival Plaza: Trade", hub,
            {StepTap("festival_plaza.trade").Guard(hub),StepWait(30)}};
        const ActionDef *def = key == ScreenKey::X ? &battle : key == ScreenKey::Y ? &trade
            : key == ScreenKey::L ? &party : key == ScreenKey::R ? &bag
            : key == ScreenKey::Start ? &profile : key == ScreenKey::Select ? &FestivalPlazaLeaveAction() : nullptr;
        if (def) { m_busy = true; log.push_back(std::string("festival-plaza: ")+def->name); }
        // The wait and error cards (Screens/OnlinePlaza.cpp) take their colour from what was started.
        if (def == &battle) OnlineNoteMode(OnlineMode::Battle);
        else if (def == &trade) OnlineNoteMode(OnlineMode::Trade);
        return def;
    }
    UI::Rect FestivalPlazaScreen::Area() const
    {
        // HD: only the docked panel (mockup 01). The host dims everything behind a layer of
        // 360 x 200 or more as a modal menu, which turned the Plaza nearly black (Thor, 17 Dec);
        // the header, connection pill and Party / Leave prompts on the left are drawn by
        // OnlinePlaza's own narrow layer (OnlinePlazaOnScreen).
        // The whole card is drawn by OnlinePlaza on two plain layers (left column, docked panel):
        // this screen's own hi-res menu layer rendered about 40% darker when it covered only the
        // panel (Thor, 17 Dec). It keeps a 1 px layer and lays the card out clipped away, so its
        // prompt hits (taps on the plates and chips) stay complete.
        return UI::Record::HostActive() ? UI::Rect{ UI::ScreenW - 1, UI::ScreenH - 1, 1, 1 } : FestivalPlazaArea;
    }
    u32 FestivalPlazaScreen::DrawKey() const
    {
        if (Screens::PlazaIsStyled()) return OnlinePlazaKey() ^ Screens::PlazaLookKey();
        return UI::Record::HostActive() ? OnlinePlazaKey() : 0;
    }
    void FestivalPlazaScreen::Draw(UI::Canvas &canvas) const
    {
        using namespace UI::Theme;
        // In HD the hub is the style D card (owner approved the online mockups, 17 Dec; screen 01):
        // Link Battle X, Link Trade Y and the guests on a panel docked right, L Party and Select
        // Leave at the bottom left. The keys stay as below; the card's plates and chips tap as them.
        if (Modern(canvas))
        {
            // OnlinePlaza draws the card on its own wide layers (UI/Design lists); here it is only
            // laid out for its prompt hits (taps on the plates and chips), with nothing recorded.
            const int slot = canvas.RecordSlot();
            canvas.SetRecord(-1);
            if (Screens::PlazaIsStyled()) Screens::DrawPlazaStyled(canvas, OnlinePlazaSnapshot(), Screens::PlazaIsHoney(), Screens::PlazaClock());
            else DrawPlaza(canvas, OnlinePlazaSnapshot());
            canvas.SetRecord(slot);
            return;
        }
        // Four fit the bar (392 px): Battle and Trade first, for link play. Bag (R) and Profile
        // (Start) still work from their buttons.
        DrawPromptBar(canvas, FestivalPlazaArea, { { Button::X, "Battle" }, { Button::Y, "Trade" }, { Button::L, "Party" },
                                                   { Button::Select, "Leave" } });
    }
    std::string FestivalPlazaScreen::Status() const
    {
        return m_busy ? "action running" : Ready() ? "hub; X Battle, Y Trade, L Pokemon, R Bag, Start Profile, Select Leave" : "unrecognised/menu; game controls";
    }
}
