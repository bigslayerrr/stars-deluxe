// The link trade's part of loss_double_tap_test.cpp (see its loss_guard table): a program of its own, since it builds
// Screens/OnlineTrade.cpp whole.
// TRADE: Screens/OnlineTrade.cpp built whole, as online_trade_hook_test.cpp builds it, with the game's offer list. The player says
// Trade on the game's card over the box (OnlineFlow.cpp takes that tap); the partner has offered already, so both offers come up at
// once under the finger. The second tap of that double tap, anywhere, presses nothing; Trade a moment later goes through.
#include <cstdio>
#include <string>
#include <utility>
#include <vector>

#include "Battle.hpp"
#include "PartyData.hpp"
namespace OneScreen { bool FestivalPlazaDetected(u32, const std::string &) { return false; } }
#include "online_battle_host.hpp"
#include "../Sources/Screens/OnlineTrade.cpp"

static std::vector<u8> s_pixels(400 * 240 * 3, 0);
// The game: the partner's offer and its four answers, while `s_list`.
static bool s_list = false;
static int s_cursor = 2;
namespace OneScreen
{
    PartyState ReadParty(u32) { return PartyState(); }
    BattleState ReadBattle(u32) { return BattleState(); }
    bool RegulationSelectRead(RegulationView &) { return false; }
    bool PickScreenRead(PickView &) { return false; }
    bool ButtonChoices(std::vector<std::string> &, int &) { return false; }
    bool TeamSelectQuestion(std::string &, std::string &) { return false; }
    std::string SpeciesName(u16) { return std::string(); }
    bool PaneWatchText(unsigned group, unsigned key, std::string &text, float *)
    {
        if (!s_list || group != 1 || key != KeyTheirName) return false;
        text = "Machoke";
        return true;
    }
    void SetPaneWatch(unsigned, const PaneKey *, unsigned) {}
    bool FieldChoices(std::vector<std::string> &out, int &cursor)
    {
        if (!s_list) return false;
        out = { "Trade", "Check Yours", "Check Partner's", "Cancel" };
        cursor = s_cursor;
        return true;
    }
    std::string ItemName(u16) { return std::string(); }
    std::string MsgLine(u32, u32, u32, u32) { return std::string(); }
    BoxStorage ReadBoxStorage(void) { return BoxStorage(); }
    BoxView ReadBoxView(u32) { return BoxView(); }
    std::string BoxName(const BoxStorage &, u32) { return std::string(); }
    Pk7 ReadBoxMon(const BoxStorage &, u32, u32) { return Pk7(); }
    Pk7 ReadParam(u32) { return Pk7(); }
    bool BoxDetailsShown(void) { return false; }
    bool OnlineFlowBoxNotice(void) { return false; }
    void OnlineFlowClearBoxNotice(void) {}
    void OnlineFlowNoteBoxNotice(void) {}
    UI::Surface SurfaceFromScreen(const CTRPluginFramework::Screen &) { return UI::Surface{ s_pixels.data(), 3, 400 * 3, UI::PixelFormat::BGR8, 400, 240 }; }
    namespace UI
    {
        void RequestAssets(void) {}
        MoveInfo AssetMove(u16) { return MoveInfo(); }
        std::string AssetMoveName(u16, const std::string &fallback) { return fallback; }
        std::string AssetAbilityName(u16, const std::string &fallback) { return fallback; }
        std::string AssetTypeName(u8, const std::string &fallback) { return fallback; }
    }
}
using namespace OneScreen;

static int s_failures = 0, s_checks = 0;
static std::string s_where;
#define CHECK(c) do { s_checks++; if (!(c)) { if (s_failures < 20) std::printf("FAIL %s:%d: %s (%s)\n", __FILE__, __LINE__, #c, s_where.c_str()); s_failures++; } } while (0)

static void Look(UiStyle style, int motion)
{
    Settings st = GetSettings();
    st.uiStyle = style; st.menuMotion = (u8)motion; st.reducedMotion = motion != 0;
    SetSettings(st);
}
static std::string s_scene = "Box";
static void Plugin(void) { OnlineTradeUpdate(0, s_scene); }
static void Draw(void) { OnlineTradeOnScreen(CTRPluginFramework::Screen()); }
// The game's cursor goes where the D-pad says.
static size_t s_followed = 0;
static void Frame(u32 ms = 17)
{
    s_stubMs += ms;
    Plugin();
    Draw();
    for (; s_followed < s_pressed.size(); s_followed++)
    {
        if (s_pressed[s_followed] == (u32)Key::DPadUp && s_cursor > 0) s_cursor--;
        if (s_pressed[s_followed] == (u32)Key::DPadDown && s_cursor < 3) s_cursor++;
    }
}
static void Play(int frames) { for (int i = 0; i < frames; i++) Frame(); }
static bool Point(T::Button b)
{
    for (const T::PromptHit &h : s_hints)
        if (h.button == b) { s_fingerX = (float)h.r.x + (float)h.r.w / 2.f; s_fingerY = (float)h.r.y + (float)h.r.h / 2.f; return true; }
    return false;
}
static void Clear(void) { s_pressed.clear(); s_followed = 0; s_tradeAnswers.clear(); }
static int Count(u32 key) { int n = 0; for (u32 k : s_pressed) n += k == key; return n; }
// Out of the trade and back into its box: nothing of the last offer goes on (as online_trade_hook_test.cpp leaves it).
static void Afresh(void)
{
    s_list = false; s_flowUp = false; s_finger = false;
    s_scene = "FieldRo"; Frame();
    s_scene = "Box"; s_linkTrade = true;
    Play(10);
    Clear();
}

int main()
{
    UI::Record::Init();
    UI::Record::BlockForTest().hostFlags = UI::Record::HostDraws | UI::Record::HostSlices | UI::Record::HostTouchSpansPicture;
    s_stubBusy = false;
    s_stubMs = 100000;
    using B = T::Button;
    for (UiStyle style : { UiStyle::AlolaEdge, UiStyle::Honeycomb, UiStyle::Current })
    {
        // Menu Motion Off: the hints stand where they end from the first frame.
        Look(style, 2);
        const std::string look = style == UiStyle::Honeycomb ? "Honeycomb" : style == UiStyle::AlolaEdge ? "Alola Edge" : "Current";
        s_where = look;
        // Where both offers' page has its hints, and a grid over the rest.
        Afresh();
        s_list = true; s_cursor = 2;
        Play(60);
        CHECK(s_screenNow == TradeScreen::Offer && OnlineTradeTakesTaps() && Point(B::A));
        std::vector<std::pair<float, float>> places;
        for (const T::PromptHit &h : s_hints) places.push_back({ (float)h.r.x + (float)h.r.w / 2.f, (float)h.r.y + (float)h.r.h / 2.f });
        for (int y = 10; y < 240; y += 30) for (int x = 10; x < 400; x += 40) places.push_back({ (float)x, (float)y });
        for (const auto &p : places)
            for (int late : { 1, 4, 10 })                   // frames from the card's tap to both offers
                for (int gap : { 3, 6, 11, 17 })            // frames between the two taps
                {
                    Afresh();
                    s_flowUp = true; s_cursor = 2;          // the game's card over the box: its taps are its own
                    Play(30);
                    Clear();
                    s_fingerX = p.first; s_fingerY = p.second;
                    int f = 0;
                    const auto frame = [&](bool finger) {
                        s_finger = finger;
                        if (f++ == late) { s_flowUp = false; s_list = true; }
                        Frame();
                    };
                    for (int i = 0; i < 4 + gap; i++) frame(i < 4);     // the card's "Trade"
                    for (int i = 0; i < 4; i++) frame(true);            // the second tap, quick after it
                    for (int i = 0; i < 120; i++) frame(false);
                    s_where = look + ", at " + std::to_string((int)p.first) + "," + std::to_string((int)p.second)
                              + ", late " + std::to_string(late) + ", gap " + std::to_string(gap);
                    CHECK(s_screenNow == TradeScreen::Offer);
                    CHECK(s_pressed.empty() && s_tradeAnswers.empty());
                }
        // In its own time Trade goes through: the game's cursor up to it, then A.
        s_where = look + ", later";
        Afresh();
        s_flowUp = true; s_cursor = 2;
        Play(30);
        s_flowUp = false; s_list = true;
        Play(40);
        Clear();
        s_stubMs += 600; Plugin(); Draw();
        CHECK(Point(B::A));
        s_finger = true; Frame(); Frame();
        s_finger = false; Play(120);
        CHECK(Count((u32)Key::A) == 1 && Count((u32)Key::DPadUp) == 2 && s_cursor == 0 && s_tradeAnswers.empty());
    }
    Afresh();
    std::printf("loss_double_tap_test TRADE: %d checks, %d failed\n", s_checks, s_failures);
    return s_failures != 0;
}
