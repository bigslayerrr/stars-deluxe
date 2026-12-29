// How Screens/OnlineTrade.cpp shows its pages in the three looks, and what a tap on them does. The file is built
// whole and driven with its own `online preview`, and with the game's offer list: a frame of the plugin, a frame drawn, a finger.
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

#include "Battle.hpp"
#include "PartyData.hpp"
namespace OneScreen { bool FestivalPlazaDetected(u32, const std::string &) { return false; } }
#include "online_battle_host.hpp"
#include "../Sources/Screens/OnlineTrade.cpp"
#include "UI/Slices.hpp"

static std::vector<u8> s_pixels(400 * 240 * 3, 0);
// The game: the partner's offer and its four answers, while `s_list`.
static bool s_list = false, s_details = false;
static int s_cursor = 0;
static std::string s_theirName = "Machoke";
static std::string s_theirLevel;
// The game's box is up, and its window over it with these answers.
static bool s_boxUp = false;
static std::vector<std::string> s_window;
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
        if (!s_list || group != 1 || (key != KeyTheirName && key != KeyTheirLevel)) return false;
        text = key == KeyTheirName ? s_theirName : s_theirLevel;
        return true;
    }
    void SetPaneWatch(unsigned, const PaneKey *, unsigned) {}
    bool FieldChoices(std::vector<std::string> &out, int &cursor)
    {
        if (!s_window.empty()) { out = s_window; cursor = s_cursor; return true; }
        if (!s_list) return false;
        out = { "Trade", "Check Yours", "Check Partner's", "Cancel" };
        cursor = s_cursor;
        return true;
    }
    std::string ItemName(u16) { return std::string(); }
    std::string MsgLine(u32, u32, u32, u32) { return std::string(); }
    BoxStorage ReadBoxStorage(void) { return BoxStorage(); }
    BoxView ReadBoxView(u32) { BoxView v; v.valid = s_boxUp; return v; }
    std::string BoxName(const BoxStorage &, u32) { return std::string(); }
    Pk7 ReadBoxMon(const BoxStorage &, u32, u32) { return Pk7(); }
    Pk7 ReadParam(u32) { return Pk7(); }
    bool BoxDetailsShown(void) { return s_details; }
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
#define CHECK(c) do { s_checks++; if (!(c)) { std::printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #c); s_failures++; } } while (0)

static void Look(UiStyle style, int motion = 0)
{
    Settings st = GetSettings();
    st.uiStyle = style; st.menuMotion = (u8)motion; st.reducedMotion = motion != 0;
    SetSettings(st);
}
static std::string s_scene = "FieldRo";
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
        if (s_pressed[s_followed] == (u32)Key::DPadDown && s_cursor < (s_window.empty() ? 3 : (int)s_window.size() - 1)) s_cursor++;
    }
}
static void Play(int frames) { for (int i = 0; i < frames; i++) Frame(); }
static std::string Raw(void)
{
    std::string all;
    for (const UI::Record::Slot &s : UI::Record::BlockForTest().slot) if (s.used != 0) all.append((const char *)s.data, s.used);
    return all;
}
static bool Draws(const std::string &slice) { return Raw().find(slice) != std::string::npos; }
static void Show(const std::string &what) { std::string out; CHECK(OnlineBattleTradeCommand("online preview " + what, out)); Frame(); Frame(); }
static bool Point(T::Button b)
{
    for (const T::PromptHit &h : s_hints)
        if (h.button == b) { s_fingerX = (float)h.r.x + (float)h.r.w / 2.f; s_fingerY = (float)h.r.y + (float)h.r.h / 2.f; return true; }
    return false;
}
// A finger down and up on the hint for `b`, `after` ms from now.
static bool Tap(T::Button b, u32 after = 1000)
{
    s_stubMs += after;
    Plugin(); Draw();
    if (!Point(b)) return false;
    s_finger = true; Frame(); Frame();
    s_finger = false; Frame(); Frame();
    return true;
}
static void Clear(void) { s_pressed.clear(); s_followed = 0; s_tradeAnswers.clear(); }
static constexpr u32 Owner = 1u << 21;
static int Count(u32 key) { int n = 0; for (u32 k : s_pressed) n += k == key; return n; }
// The plugin's frames alone: nothing is drawn (the drawing late, or its lock taken).
static void Unseen(int frames) { for (int i = 0; i < frames; i++) { s_stubMs += 17; Plugin(); } }
// The game's offers go (it took an answer) and come back: a new question.
static void ListAgain(void)
{
    s_list = false; Play(10);
    CHECK(s_screenNow != TradeScreen::Offer);
    s_list = true; Play(40);
    CHECK(s_screenNow == TradeScreen::Offer);
}

int main()
{
    UI::Record::Init();
    const u32 flags = UI::Record::HostDraws | UI::Record::HostSlices | UI::Record::HostTouchSpansPicture;
    UI::Record::BlockForTest().hostFlags = flags;
    s_stubBusy = false;
    s_stubMs = 100000;

    using B = T::Button;
    // The current look: its hints take taps as well.
    Look(UiStyle::Current);
    const struct { const char *name; std::vector<B> hints; } old[] = {
        { "tpick", { B::A, B::B, B::Y, B::L, B::R } }, { "tbox", { B::A, B::B, B::Y, B::L, B::R } }, { "offer", { B::A, B::B, B::X, B::Y } },
        { "tconfirm", { B::B } }, { "tsend", {} }, { "tevo", {} } };
    for (const auto &p : old)
    {
        Show("off");
        CHECK(s_hints.empty() && !OnlineTradeTakesTaps() && s_hiddenBy == 0);
        Show(p.name);
        CHECK(!Raw().empty() && !Draws("o_card_mon") && s_rows.empty() && s_hints.size() == p.hints.size());
        CHECK(OnlineTradeTakesTaps() == !p.hints.empty() && ((s_hiddenBy & Owner) != 0) == !p.hints.empty());
        for (B b : p.hints)
        {
            if (std::string(p.name) == "offer") { Show("off"); Show(p.name); }     // an offer takes one answer by tap
            Clear();
            CHECK(Tap(b));
            Play(20);
            if (std::string(p.name) == "offer" && b != B::A) CHECK(s_pressed.empty() && s_tradeAnswers == std::vector<int>{ b == B::X ? 1 : b == B::Y ? 2 : 3 });
            else
            {
                const u32 key = b == B::A ? (u32)Key::A : b == B::B ? (u32)Key::B : b == B::Y ? (u32)Key::Y : b == B::L ? (u32)Key::L : (u32)Key::R;
                CHECK(s_pressed == std::vector<u32>{ key } && s_tradeAnswers.empty());
            }
            Play(10);
        }
    }
    Clear();
    Show("offer");
    Frame(1000);        // its cards in (they come in for 0.05 + 0.42 s)

    // Another look while it is up: at once, and back.
    Look(UiStyle::AlolaEdge); Frame();
    CHECK(Draws("o_card_mon_830") && !Draws("hc_o_card_mon_830"));
    Look(UiStyle::Honeycomb); Frame();
    CHECK(Draws("hc_o_card_mon_830"));
    Look(UiStyle::Current); Frame();
    CHECK(!Draws("o_card_mon"));

    const struct { const char *name, *slice; std::vector<B> hints; } pages[] = {
        { "tpick", "o_card_mon_640", { B::A, B::B, B::Y, B::L, B::R } }, { "tbox", "o_card_mon_640", { B::A, B::B, B::Y, B::L, B::R } },
        { "offer", "o_disc", { B::A, B::B, B::X, B::Y } }, { "tconfirm", "o_card_steps_3", { B::B } }, { "tsend", "o_send", {} }, { "tevo", "o_card_evo", {} } };
    for (int motion = 0; motion < 3; motion++)
        for (int honey = 0; honey < 2; honey++)
        {
            Look(honey ? UiStyle::Honeycomb : UiStyle::AlolaEdge, motion);
            for (const auto &p : pages)
            {
                Show("off");
                CHECK(s_hints.empty() && !OnlineTradeShown() && !OnlineTradeTakesTaps() && (s_hiddenBy & Owner) == 0);
                Show(p.name);
                if (std::string(p.name) != "tconfirm")      // its bar goes on by itself
                {
                    // Drawn until it stands, then no more. Motion Off: there at once.
                    std::string last = Raw();
                    int moved = 0;
                    for (int i = 0; i < 120; i++) { Frame(); const std::string now = Raw(); moved += now != last; last = now; }
                    CHECK(motion == 2 ? moved == 0 : moved > 0);
                    const std::string rest = Raw();
                    Frame();
                    CHECK(Raw() == rest);
                }
                else Play(40);
                CHECK(Draws(p.slice) && s_hints.size() == p.hints.size() && OnlineTradeTakesTaps() == !p.hints.empty() && ((s_hiddenBy & Owner) != 0) == !p.hints.empty());
                for (B b : p.hints)
                {
                    if (std::string(p.name) == "offer") { Show("off"); Show(p.name); }     // an offer takes one answer by tap
                    Clear();
                    CHECK(Tap(b));
                    Play(20);
                    const bool offer = std::string(p.name) == "offer";
                    if (offer && b != B::A) CHECK(s_pressed.empty() && s_tradeAnswers == std::vector<int>{ b == B::X ? 1 : b == B::Y ? 2 : 3 });
                    else
                    {
                        const u32 key = b == B::A ? (u32)Key::A : b == B::B ? (u32)Key::B : b == B::Y ? (u32)Key::Y : b == B::L ? (u32)Key::L : (u32)Key::R;
                        CHECK(s_pressed == std::vector<u32>{ key } && s_tradeAnswers.empty());
                    }
                    Play(10);
                }
            }
        }
    Look(UiStyle::AlolaEdge);
    Show("off");

    // The game's own offers: Trade, wherever its cursor stands.
    s_linkTrade = true;
    s_scene = "Box";
    s_list = true;
    for (int from = 0; from < 4; from++)
    {
        s_cursor = from;
        ListAgain();
        CHECK(s_screenNow == TradeScreen::Offer && Draws("o_answer_sel"));
        Clear();
        CHECK(Tap(B::A));
        Play(120);
        CHECK(s_cursor == 0 && Count(Key::A) == 1 && s_pressed.back() == (u32)Key::A && Count(Key::DPadUp) == from && s_tradeAnswers.empty());
    }
    // Unread, it is never pressed blindly.
    ListAgain();
    s_cursor = -1;
    Play(4);
    Clear();
    CHECK(Tap(B::A));
    Play(200);
    CHECK(s_pressed.empty());
    s_cursor = 2;

    // Check Yours...: not while the finger is down (the game would see it held), and its own tap isn't hidden from the game.
    Play(60);
    Clear();
    s_stubMs += 1000; Plugin(); Draw();
    CHECK(Point(B::X));
    s_finger = true;
    for (int i = 0; i < 60; i++) { Frame(); CHECK(s_tradeAnswers.empty() && (s_hiddenBy & Owner) != 0); }
    s_finger = false;
    int open = 0;
    for (int i = 0; i < 60; i++) { Frame(); open += (s_hiddenBy & Owner) == 0; }
    CHECK(s_tradeAnswers == std::vector<int>{ 1 } && open >= 18 && open <= 22 && (s_hiddenBy & Owner) != 0);
    // The game's status page, and back to the offers.
    s_details = true; Frame(); s_details = false; Play(60);
    // The page went away before the finger did: nothing. The status page is not ours.
    CHECK(Point(B::B));
    s_finger = true; Frame();
    s_details = true; Frame();
    CHECK(!OnlineTradeShown() && !OnlineTradeTakesTaps());
    s_finger = false; Frame(); Frame();
    CHECK(s_tradeAnswers.size() == 1);
    s_details = false;

    // The second tap of a double tap never answers for another offer that came up under it.
    Play(60);
    Clear();
    s_cursor = 0;
    s_stubMs += 1000; Plugin(); Draw();
    s_theirName = "Haunter";
    CHECK(Tap(B::A, 120));
    Play(30);
    CHECK(s_pressed.empty());
    CHECK(Tap(B::A, 600));
    Play(30);
    CHECK(Count(Key::A) == 1);
    // Another one of the same name is another offer too.
    Play(60);
    Clear();
    s_theirName = "Magikarp"; s_theirLevel = "100";
    Play(60);
    s_theirLevel = "5";
    CHECK(Tap(B::A, 120));
    Play(30);
    CHECK(s_pressed.empty());
    // And a yes on its way, a few presses from "Cancel" up to "Trade", is not one to the offer that comes in between.
    for (int when : { 1, 5, 12, 20, 30 })
        for (int what : { 0, 1 })
        {
            s_theirName = "Magikarp"; s_theirLevel = "100"; s_cursor = 3;
            ListAgain();
            Play(20);
            Clear();
            s_stubMs += 1000; Plugin(); Draw();
            CHECK(Point(B::A));
            s_finger = true; Frame();
            s_finger = false; Play(when);
            if (Count(Key::A) != 0) continue;       // that quick: it was for the old one
            if (what == 0) s_theirName = "Feebas"; else s_theirLevel = "5";
            Play(200);
            CHECK(Count(Key::A) == 0);
        }
    s_theirLevel.clear();
    s_theirName = "Machoke";

    // A tap answers an offer once. The game may show its list a while after it took the yes: a second tap, quick or later, on
    // any answer says nothing more. Once the list has gone and come back, a tap answers again.
    for (UiStyle style : { UiStyle::AlolaEdge, UiStyle::Current, UiStyle::Honeycomb })
    {
        Look(style);
        s_cursor = 2;
        ListAgain(); Play(60);
        Clear();
        CHECK(Tap(B::A));
        Play(60);
        CHECK(Count(Key::A) == 1 && s_cursor == 0);
        for (u32 after : { 120u, 600u, 2000u })
            for (B b : { B::A, B::X, B::Y, B::B }) { CHECK(Tap(b, after)); Play(40); }
        CHECK(Count(Key::A) == 1 && s_pressed.size() == 3 && s_tradeAnswers.empty());
        // Check Yours, likewise: one.
        ListAgain(); Play(60);
        Clear();
        CHECK(Tap(B::X));
        Play(60);
        for (u32 after : { 120u, 600u, 2000u })
            for (B b : { B::X, B::Y, B::B, B::A }) { CHECK(Tap(b, after)); Play(40); }
        CHECK(s_tradeAnswers == std::vector<int>{ 1 } && s_pressed.empty());
        ListAgain(); Play(60);
        Clear();
        CHECK(Tap(B::A));
        Play(60);
        CHECK(Count(Key::A) == 1);
    }

    // The look switched under the offer (here at once; on the device through the panel, or an app that stops drawing slices).
    // A tap before the new look's first picture says nothing, also where the last look had the answer and however late that
    // picture comes; nor one in its first 0.4 s. After that it answers, once.
    for (UiStyle from : { UiStyle::Current, UiStyle::AlolaEdge, UiStyle::Honeycomb })
        for (B b : { B::A, B::X, B::B })
        {
            const UiStyle to = from == UiStyle::Current ? UiStyle::Honeycomb : UiStyle::Current;
            Look(from);
            s_cursor = 2;
            ListAgain(); Play(60);
            Clear();
            s_stubMs += 1000; Plugin(); Draw();
            CHECK(Point(b));
            Look(to);
            s_finger = true; Unseen(2);         // the switch's own frame
            s_finger = false; Unseen(2);
            Unseen(40);                         // 0.7 s on, still nothing of the new look drawn
            s_finger = true; Unseen(2);
            s_finger = false; Unseen(2);
            CHECK(s_pressed.empty() && s_tradeAnswers.empty() && OnlineTradeTakesTaps());
            Draw();                             // its first picture
            CHECK(Point(b));
            s_stubMs += 100;
            s_finger = true; Frame(); Frame();
            s_finger = false; Play(60);
            CHECK(s_pressed.empty() && s_tradeAnswers.empty());
            CHECK(Tap(b, 600));
            Play(60);
            CHECK(Tap(b, 600));
            Play(60);
            if (b == B::A) CHECK(Count(Key::A) == 1 && s_cursor == 0 && s_tradeAnswers.empty());
            else CHECK(s_pressed.empty() && s_tradeAnswers == std::vector<int>{ b == B::X ? 1 : 3 });
        }
    Look(UiStyle::AlolaEdge);

    // The current look's window over the box: a tap on an answer takes that one, wherever the game's cursor is. The hints under it
    // are out of reach, and beside the answers nothing happens.
    s_list = false; s_boxUp = true;
    Look(UiStyle::Current);
    const auto rowAt = [](int i) {
        for (const T::RowHit &h : s_rows)
            if (h.index == i) { s_fingerX = (float)h.r.x + (float)h.r.w / 2.f; s_fingerY = (float)h.r.y + (float)h.r.h / 2.f; return true; }
        return false;
    };
    const auto touch = [] { s_finger = true; Frame(); Frame(); s_finger = false; Frame(); Frame(); };
    for (const std::vector<std::string> &window : { std::vector<std::string>{ "Offer for trade", "Summary", "Back" }, std::vector<std::string>{ "Yes", "No" } })
        for (int from = 0; from < (int)window.size(); from++)
            for (int to = 0; to < (int)window.size(); to++)
            {
                s_window.clear();
                Play(40);
                CHECK(s_screenNow == TradeScreen::Box && s_rows.empty() && s_hints.size() == 5 && OnlineTradeTakesTaps());
                s_window = window; s_cursor = from;
                Clear();
                Frame(); Frame();
                CHECK(s_hints.empty() && s_rows.size() == window.size() && OnlineTradeTakesTaps() && (s_hiddenBy & Owner) != 0);
                CHECK(rowAt(to));
                touch();                                    // the second tap of the double tap that brought the window up
                Play(30);
                CHECK(s_pressed.empty() && s_cursor == from);
                s_fingerX = 4.f; s_fingerY = 236.f;
                touch();
                Play(30);
                CHECK(s_pressed.empty());
                CHECK(rowAt(to));
                touch();
                Play(120);
                CHECK(s_cursor == to && Count(Key::A) == 1 && s_pressed.back() == (u32)Key::A && (int)s_pressed.size() == 1 + std::abs(from - to));
                // The game slow to close it: the same window takes no second answer.
                for (int again = 0; again < (int)window.size(); again++) { CHECK(rowAt(again)); s_stubMs += 600; touch(); Play(60); }
                CHECK(Count(Key::A) == 1 && (int)s_pressed.size() == 1 + std::abs(from - to));
            }
    s_window.clear(); s_boxUp = false; s_list = true;
    Look(UiStyle::AlolaEdge);
    Play(40);
    Clear();
    // Nor a question over the box.
    s_list = false; s_linkTrade = false; s_scene = "FieldRo";
    Frame();
    Show("tconfirm"); Show("tpick");
    Clear();
    CHECK(Tap(B::B, 120) && s_pressed.empty());
    CHECK(Tap(B::B, 600) && s_pressed.size() == 1);

    // Not with the panel up, under the Plaza's or the game's card, or where the finger isn't on the picture.
    const auto dead = [&] { Clear(); Tap(B::A); CHECK(s_pressed.empty() && !OnlineTradeTakesTaps() && (s_hiddenBy & Owner) == 0); };
    s_panel = PanelMode::Panel; dead(); s_panel = PanelMode::Off;
    s_plazaUp = true; dead(); s_plazaUp = false;
    s_flowUp = true; dead(); s_flowUp = false;
    UI::Record::BlockForTest().hostFlags = UI::Record::HostDraws | UI::Record::HostSlices;
    dead();
    // An app that doesn't draw our slices keeps the current look, with its taps.
    UI::Record::BlockForTest().hostFlags = UI::Record::HostDraws | UI::Record::HostTouchSpansPicture;
    Frame();
    CHECK(!Draws("o_card_mon") && OnlineTradeTakesTaps());

    // Another Pokémon of the partner's is another offer, one with the same name and level too; the same one again is not.
    {
        const TradeOfferView was = s_offerNow;
        s_offerNow.theirs.mon.name = "Magikarp"; s_offerNow.theirs.mon.level = 5; s_offerNow.theirs.pid = 1;
        const u32 one = OnlineTradeOfferKey();
        CHECK(OnlineTradeOfferKey() == one);
        s_offerNow.theirs.pid = 2;
        CHECK(OnlineTradeOfferKey() != one);
        s_offerNow.theirs.pid = 1; s_offerNow.theirs.mon.level = 6;
        CHECK(OnlineTradeOfferKey() != one);
        s_offerNow.theirs.mon.level = 5; s_offerNow.theirs.mon.name = "Gyarados";
        CHECK(OnlineTradeOfferKey() != one);
        s_offerNow = was;
    }

    std::printf("online_trade_hook_test: %d checks, %d failed\n", s_checks, s_failures);
    return s_failures != 0;
}
