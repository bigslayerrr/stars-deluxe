// How Screens/OnlineFlow.cpp shows the game's own messages in the three looks, and what taps and buttons on them
// do. The part of the file that is only for the 3DS is built here; the game's text, pad and touch screen are played by the test.
#include <cstdio>
#include <string>
#include <vector>

#include <3ds.h>
#include <CTRPluginFramework.hpp>

#include "PartyData.hpp"
#include "Buttons.hpp"
#include "Cursor.hpp"
#include "InputCapture.hpp"
#include "Lang.hpp"
#include "LinkGuard.hpp"
#include "Panel.hpp"
#include "Screens/Dialogue.hpp"
#include "Screens/FestivalPlaza.hpp"
#include "Screens/GameMessageStyled.hpp"
#include "Screens/LinkTimes.hpp"
#include "Screens/OnlinePlaza.hpp"
#include "Screens/OnlineTrade.hpp"
#include "Screens/PlazaStyled.hpp"
#include "Screens/PromptTaps.hpp"
#include "Settings.hpp"
#include "UI/Device.hpp"
#include "UI/Record.hpp"
#include "UI/Slices.hpp"
#include "UI/SplitLayer.hpp"
#include "UI/Theme.hpp"

// What those headers only say to the 3DS build.
namespace OneScreen { bool OnlineSessionActive(void); }
namespace CTRPluginFramework { struct Utils { template <typename... A> static std::string Format(const char *f, A... a) { char b[512]; std::snprintf(b, sizeof(b), f, a...); return b; } }; }

#define __3DS__ 1
#include "../Sources/Screens/OnlineFlow.cpp"
#undef __3DS__

static std::vector<u8> s_pixels(400 * 240 * 3, 0);
static OneScreen::OnlineNativeText s_text;
static bool s_session = true, s_trade = false, s_finger = false;
static float s_fx = 0.f, s_fy = 0.f;
static u32 s_hiddenBy = 0, s_captured = 0, s_pad = 0, s_held = 0;
static std::vector<u32> s_pressed;
// Link Trade's box (07): the game's cursor in its party (-1: elsewhere), one list 0-5; the keys pressed through the action layer.
static int s_slot = -1;
static bool s_details = false, s_plazaCard = false, s_window = false;     // the page about one Pokemon; a card of OnlinePlaza's; the game's own screen (L + R)
static bool s_lIsA = false, s_offer = false;     // Link Trade's both offers (08), and which Pokémon the partner's is
static u32 s_offerKey = 1;
static bool s_gameDeaf = false;             // the game takes no press
static std::vector<u32> s_actions;
struct At { u32 x, y; };
static std::vector<At> s_taps;              // on the game's touch screen
static At s_cursorAt = { 0, 0 };
static bool s_heldAtTap = false;

namespace OneScreen
{
    bool OnlineSessionActive(void) { return s_session; }
    bool OnlineNativeRead(OnlineNativeText &out) { out = s_text; return true; }
    bool OnlineBattleShown(void) { return false; }
    bool OnlineTradeShown(void) { return s_trade && !s_details; }
    bool OnlineTradeBoxActive(void) { return s_trade || s_details; }
    bool OnlineTradeOfferShown(void) { return s_offer && !s_details; }
    void OnlineTradeFreeTouch(void) { s_hiddenBy &= ~(1u << 21); }
    u32 OnlineTradeOfferKey(void) { return s_offerKey; }
    bool GameLIsA(void) { return s_lIsA; }
    int OnlineTradePartySlot(void) { return s_slot; }
    void ButtonsActionSet(u32 keys) { if (keys != 0) s_actions.push_back(keys); }
    bool OnlineTeamPickShown(void) { return false; }
    bool OnlinePlazaShown(void) { return s_plazaCard; }
    PanelMode GetPanelMode(void) { return s_window ? PanelMode::Panel : PanelMode::Off; }
    bool BoxDetailsShown(void) { return s_details; }
    bool FestivalPlazaQuitShown(void) { return false; }
    std::string OnlinePartner(void) { return "Kai"; }
    const char *OnlineGuestState(GuestState) { return ""; }
    std::string OnlineGuestRank(const OnlineGuest &) { return std::string(); }
    std::string OnlineModeTitle(OnlineMode mode) { return mode == OnlineMode::Trade ? "Link Trade" : "Link Battle"; }
    static OnlineMode s_link = OnlineMode::None;
    OnlineMode OnlineNotedMode(void) { return s_link; }
    static std::vector<UI::Rect> *s_sink = nullptr;
    void CaptureNativeChoiceHits(std::vector<UI::Rect> *sink) { s_sink = sink; }
    void DrawOnlineNativeCard(UI::Canvas &canvas, const OnlineNativeCardView &view)
    {
        UI::Theme::DrawText(canvas, "old " + (view.emptyList ? view.body : view.title + view.body), UI::Rect{ 10, 10, 300, 20 }, UI::Theme::TextStyle());
        if (view.emptyList) UI::Theme::DrawText(canvas, "over " + view.title, UI::Rect{ 10, 30, 300, 20 }, UI::Theme::TextStyle());
        for (size_t i = 0; i < view.choices.size(); i++) if (s_sink != nullptr) s_sink->push_back(UI::Rect{ 100, 50 + 20 * (UI::s32)i, 200, 18 });
    }
    void CursorMoveTo(u32 x, u32 y) { s_cursorAt = { x, y }; }
    void CursorTap(u32) { s_taps.push_back(s_cursorAt); s_heldAtTap |= s_finger || (s_hiddenBy & (1u << 16 | 1u << 21)) != 0; }
    void CursorHideTouch(u32 owner, bool hide) { s_hiddenBy = hide ? s_hiddenBy | owner : s_hiddenBy & ~owner; }
    bool CaptureRealTouch(u32 &, u32 &) { return s_finger; }
    void TouchToLayer(u32, u32, float &x, float &y) { x = s_fx; y = s_fy; }
    void ButtonsPress(u32 keys, u32) { s_pressed.push_back(keys); }
    void InputCaptureBegin(u32 keys, bool, bool, u32) { s_captured = keys; }
    void InputCaptureEnd(u32) { s_captured = 0; }
    u32 CaptureRealPressed(void) { return s_pad; }
    u32 CaptureRealHeld(void) { return s_held; }
    void CaptureRealStick(s32 &x, s32 &y) { x = y = 0; }
    UI::Surface SurfaceFromScreen(const CTRPluginFramework::Screen &) { return UI::Surface{ s_pixels.data(), 3, 400 * 3, UI::PixelFormat::BGR8, 400, 240 }; }
}

using namespace OneScreen;
using B = UI::Theme::Button;

static int s_failures = 0, s_checks = 0;
#define CHECK(c) do { s_checks++; if (!(c)) { std::printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #c); s_failures++; } } while (0)

static void Look(UiStyle style, int motion = 0)
{
    Settings st = GetSettings();
    st.uiStyle = style; st.menuMotion = (u8)motion; st.reducedMotion = motion != 0;
    SetSettings(st);
}
static std::string s_scene = "FieldRo";
// The game's party list in the trade box: Down and Up step through it, Right goes into the box.
static size_t s_followed = 0;
static void Frame(u32 ms = 17)
{
    s_stubMs += ms;
    OnlineFlowUpdate(s_scene);
    s_pad = 0;
    OnlineFlowOnScreen(CTRPluginFramework::Screen());
    for (; s_followed < s_actions.size(); s_followed++)
    {
        const u32 k = s_actions[s_followed];
        if (s_gameDeaf || s_slot < 0) continue;
        if (k == KEY_DDOWN && s_slot < 5) s_slot++;
        else if (k == KEY_DUP && s_slot > 0) s_slot--;
        else if (k == KEY_DRIGHT) s_slot = -1;
    }
}
static void Play(int frames) { for (int i = 0; i < frames; i++) Frame(); }
static std::string Raw(void)
{
    std::string all;
    for (const UI::Record::Slot &s : UI::Record::BlockForTest().slot) if (s.used != 0) all.append((const char *)s.data, s.used);
    return all;
}
static bool Draws(const std::string &what) { return Raw().find(what) != std::string::npos; }
static void Clear(void) { s_pressed.clear(); s_taps.clear(); s_heldAtTap = false; }
static void To(const UI::Rect &r) { s_fx = (float)r.x + (float)r.w / 2.f; s_fy = (float)r.y + (float)r.h / 2.f; }
static bool At(B b) { for (const auto &h : s_hits) if (h.button == b) { To(h.r); return true; } return false; }
static void Lift(void) { s_finger = true; Play(3); s_finger = false; Play(2); }
static bool Tap(B b) { if (!At(b)) return false; Lift(); return true; }
static bool TapPlate(size_t i) { if (i >= s_plates.size()) return false; To(s_plates[i]); Lift(); return true; }

static OnlineNativeText Message(const std::string &text) { OnlineNativeText t; t.block = text; return t; }
static OnlineNativeText Question(void) { OnlineNativeText t = Message("Save a Battle Video?"); t.commands = { { "Yes", 0.f, 20.f }, { "No", 0.f, -28.f } }; return t; }
static OnlineNativeText Menu(void)
{
    OnlineNativeText t;
    t.msgC = "What would you like to do?";
    t.plazaC = { { "Link Battle", 0.f, 52.f }, { "Link Trade", 0.f, 4.f }, { "Battle Spot", 0.f, -44.f }, { "Cancel", 0.f, -92.f } };
    return t;
}

int main()
{
    UI::Record::Init();
    const u32 flags = UI::Record::HostDraws | UI::Record::HostSlices | UI::Record::HostTouchSpansPicture;
    UI::Record::BlockForTest().hostFlags = flags;
    s_stubBusy = false;
    s_stubMs = 100000;

    // The current look: its own card. Another look while it is up: at once, and back.
    Look(UiStyle::Current);
    s_text = Message("That guest is busy.");
    Play(3);
    CHECK(Draws("old That guest") && !Draws("bl_talk_list"));
    Look(UiStyle::AlolaEdge); Play(1);
    CHECK(Draws("bl_talk_list") && !Draws("hc_bl_talk_list") && !Draws("old That guest"));
    Look(UiStyle::Honeycomb); Play(1);
    CHECK(Draws("hc_bl_talk_list"));
    Look(UiStyle::Current); Play(1);
    CHECK(Draws("old That guest"));

    for (int motion = 0; motion < 3; motion++)
        for (int look = 0; look < 3; look++)
        {
            Look(look == 0 ? UiStyle::Current : look == 1 ? UiStyle::AlolaEdge : UiStyle::Honeycomb, motion);
            s_scene = "FieldRo"; s_text = OnlineNativeText();
            Play(30);
            CHECK(!OnlineFlowShown() && !OnlineFlowTakesTaps() && s_captured == 0);
            // A message: up, at rest, no longer drawn.
            s_text = Message("That guest is busy.");
            Play(1);
            std::string last = Raw();
            int moved = 0;
            for (int i = 0; i < 60; i++) { Frame(); const std::string now = Raw(); moved += now != last; last = now; }
            CHECK(OnlineFlowShown() && (look > 0 && motion < 2 ? moved > 0 : moved <= 1));
            Frame();
            CHECK(Raw() == last);
            if (look == 0) continue;
            // A tap on OK is the game's A. The next message comes up, and the second tap of a double tap is not for it.
            Clear();
            CHECK(Tap(B::A) && s_pressed == std::vector<u32>{ KEY_A } && s_taps.empty());
            s_text = Message("Please try again in a little while.");
            Play(2);
            CHECK(Tap(B::A) && s_pressed.size() == 1);
            Play(30);
            CHECK(Tap(B::A) && s_pressed.size() == 2);
            // Pressed on one message, let go on the next: not for that one either.
            CHECK(At(B::A));
            s_finger = true; Play(2);
            s_text = Message("One more."); Play(40);
            s_finger = false; Play(2);
            CHECK(s_pressed.size() == 2);
            // A wait has nothing to tap.
            s_text = Message("Communicating... Please wait.");
            Play(40);
            CHECK(s_hits.empty() && !OnlineFlowTakesTaps());

            // Two answers: each by tap on the game's own button, the finger off it; by the pad; Back.
            s_text = Question(); s_scene = "NBR";
            Play(40);
            CHECK(s_captured == (KEY_A | KEY_DUP | KEY_DDOWN | KEY_DLEFT | KEY_DRIGHT) && s_plates.size() == 2 && Draws("Link Battle"));
            Clear();
            CHECK(TapPlate(1) && s_taps.size() == 1 && s_taps[0].y == 148 && !s_heldAtTap && s_captured == 0);
            Play(60);
            CHECK(TapPlate(0) && s_taps.size() == 2 && s_taps[1].y == 100);
            Play(60);
            s_pad = KEY_DRIGHT; Play(20); s_pad = KEY_A; Play(1);
            CHECK(s_taps.size() == 3 && s_taps[2].y == 148);
            Play(60);
            Clear();
            CHECK(Tap(B::B) && s_pressed == std::vector<u32>{ KEY_B } && s_taps.empty());

            // The Plaza's menu: four answers; its way back is a tap on the game's own.
            s_text = Menu(); s_scene = "FieldRo";
            Play(40);
            CHECK(s_plates.size() == 4 && Draws("Festival Plaza"));
            Clear();
            CHECK(TapPlate(2) && s_taps.size() == 1 && s_taps[0].y == 164);
            Play(60);
            CHECK(Tap(B::B) && s_taps.size() == 2 && s_taps[1].x == 20 && s_taps[1].y == 226 && s_pressed.empty());
            Play(60);
            // Over the trade box: a message with OK.
            s_trade = true; s_scene = "Box"; s_text = Message("Your partner has ended the trade.");
            Play(40);
            CHECK(Draws("Link Trade") && s_hits.size() == 1);
            s_trade = false;
        }

    // Where the finger isn't on the picture nothing is tapped, and a host without our slices keeps the old card.
    s_scene = "FieldRo"; s_text = Message("That guest is busy.");
    UI::Record::BlockForTest().hostFlags = UI::Record::HostDraws | UI::Record::HostSlices;
    Play(40);
    CHECK(!OnlineFlowTakesTaps() && (s_hiddenBy & (1u << 16)) == 0);
    UI::Record::BlockForTest().hostFlags = UI::Record::HostDraws | UI::Record::HostTouchSpansPicture;
    Play(2);
    CHECK(Draws("old That guest") && !Draws("bl_talk_list"));

    // The guest list after Y "Link Trade" > "Link Trade": Link Trade over it, in a scene that is neither the field nor the box.
    UI::Record::BlockForTest().hostFlags = flags;
    Look(UiStyle::AlolaEdge);
    s_scene = "main:006E5B9C";
    s_text = OnlineNativeText();
    s_text.guests = { { "Kai", -102.f, 60.f }, { "Mo", -102.f, 20.f } };
    s_link = OnlineMode::Trade;
    Play(40);
    CHECK(OnlineFlowShown() && Draws("Link Trade") && !Draws("Link Battle"));
    s_link = OnlineMode::Battle;
    Play(40);
    CHECK(Draws("Link Battle") && !Draws("Link Trade"));
    s_link = OnlineMode::None;
    Play(40);
    CHECK(Draws("Festival Plaza") && !Draws("Link Battle") && !Draws("Link Trade"));
    s_text = OnlineNativeText();
    Play(10);

    // Nobody in the list yet. Our page all the same, in each look: the link's title, the line, B Back. No A for it.
    for (int look = 0; look < 3; look++)
    {
        Look(look == 0 ? UiStyle::Current : look == 1 ? UiStyle::AlolaEdge : UiStyle::Honeycomb);
        s_scene = "JoinFestaPlayerListSelect";
        s_link = OnlineMode::Trade;
        s_text = OnlineNativeText();
        s_text.noGuests = true;
        Play(40);
        CHECK(OnlineFlowShown() && Draws("Nobody") && s_captured == (KEY_A | KEY_DUP | KEY_DDOWN | KEY_B) && s_plates.empty());
        CHECK(look == 0 ? Draws("over Guests") : Draws("Link Trade"));
        // A does nothing, here or in the game's page; B is a tap on the game's own Back.
        Clear();
        s_pad = KEY_A; Play(3);
        CHECK(s_taps.empty() && s_pressed.empty() && OnlineFlowShown());
        s_pad = KEY_B; Play(3);
        CHECK(s_taps.size() == 1 && s_taps[0].x == 20 && s_taps[0].y == 226 && s_pressed.empty() && !s_heldAtTap && s_captured == 0);
        Play(60);
        // Somebody arrives: the list, its cursor on them, A taps their row. Then a second one, and both leave.
        s_text = OnlineNativeText();
        s_text.guests = { { "Kai", -102.f, 60.f } };
        Play(40);
        CHECK(!Draws("Nobody") && s_plates.size() == 1 && s_captured == (KEY_A | KEY_DUP | KEY_DDOWN | KEY_B));
        Clear();
        s_pad = KEY_A; Play(2);
        CHECK(s_taps.size() == 1 && s_taps[0].x == 58 && s_taps[0].y == 60);
        Play(60);
        s_text.guests.push_back({ "Mo", -102.f, 20.f });
        Play(40);
        CHECK(s_plates.size() == 2);
        s_text = OnlineNativeText();
        s_text.noGuests = true;
        Play(40);
        CHECK(Draws("Nobody") && s_plates.empty() && s_captured == (KEY_A | KEY_DUP | KEY_DDOWN | KEY_B));
        if (look > 0)
        {
            // By touch: Back only, once, the finger off the game's button.
            Clear();
            CHECK(s_hits.size() == 1 && Tap(B::B) && s_taps.size() == 1 && s_taps[0].x == 20 && s_pressed.empty() && !s_heldAtTap);
            Play(60);
        }
        // The page closed: nothing of ours, no button taken.
        s_text = OnlineNativeText();
        Play(10);
        CHECK(!OnlineFlowShown() && s_captured == 0 && !OnlineFlowTakesTaps());
        // The Plaza under it is never covered, nor a Summary opened there.
        for (const char *other : { "FieldRo", "Status" })
        {
            s_scene = other; s_text.noGuests = true;
            Play(40);
            CHECK(!OnlineFlowShown() && s_captured == 0);
        }
        s_text = OnlineNativeText();
        Play(10);
    }

    // Link Trade, choosing from the party: two columns drawn (0 2 4 left, 1 3 5 right) over the game's one list. Our moves are the
    // game's presses to the slot drawn there; Right from the right column goes into the box as before; nothing past the edges.
    {
        const u32 dpad = KEY_DUP | KEY_DDOWN | KEY_DLEFT | KEY_DRIGHT;
        s_scene = "Box"; s_trade = true; s_text = OnlineNativeText();
        s_slot = 0;
        Play(4);
        CHECK(s_captured == dpad && !OnlineFlowShown());
        Clear();
        const auto move = [&](u32 key) { s_actions.clear(); s_followed = 0; s_pad = key; Play(60); };
        move(KEY_DDOWN);
        CHECK(s_slot == 2 && s_actions == std::vector<u32>({ KEY_DDOWN, KEY_DDOWN }) && s_pressed.empty());
        move(KEY_DDOWN);
        CHECK(s_slot == 4);
        move(KEY_DDOWN);                        // the bottom row: nothing
        CHECK(s_slot == 4 && s_actions.empty());
        move(KEY_DRIGHT);
        CHECK(s_slot == 5 && s_actions == std::vector<u32>({ KEY_DDOWN }));
        move(KEY_DUP);
        CHECK(s_slot == 3 && s_actions == std::vector<u32>({ KEY_DUP, KEY_DUP }));
        move(KEY_DLEFT);
        CHECK(s_slot == 2 && s_actions == std::vector<u32>({ KEY_DUP }));
        move(KEY_DLEFT);                        // the left column: nothing
        CHECK(s_slot == 2 && s_actions.empty());
        move(KEY_DUP);
        CHECK(s_slot == 0);
        move(KEY_DUP);                          // the top row: nothing
        CHECK(s_slot == 0 && s_actions.empty());
        move(KEY_DRIGHT);
        CHECK(s_slot == 1);
        // A press the game doesn't take: no more presses after it.
        s_gameDeaf = true;
        move(KEY_DDOWN);
        CHECK(s_slot == 1 && s_actions == std::vector<u32>({ KEY_DDOWN }));
        s_gameDeaf = false;
        // Down in the drawing is two places in the game's list: no A from the first press on until its cursor is there, then again.
        for (bool l : { false, true })
        {
            s_lIsA = l;
            const u32 aKeys = l ? KEY_A | KEY_L : KEY_A;
            s_slot = 1;
            Play(30);
            CHECK(s_captured == dpad);
            s_pad = KEY_DDOWN;
            int kept = 0, open = 0;
            for (int i = 0; i < 60; i++)
            {
                Frame();
                if (s_slot != 3) CHECK(s_captured == (dpad | aKeys));
                (s_captured == dpad ? open : kept)++;
            }
            CHECK(s_slot == 3 && s_captured == dpad && kept > 0 && kept < 16 && open > 40);
        }
        s_lIsA = false;
        s_slot = 1;
        Play(4);
        // From the right column Right is the game's own: into the box, and the D-pad is the game's again.
        move(KEY_DRIGHT);
        CHECK(s_slot == -1 && s_actions == std::vector<u32>({ KEY_DRIGHT }) && s_captured == 0);
        // The game's window over the box (or anything but its party): nothing of ours.
        Play(10);
        CHECK(s_captured == 0);
        s_trade = false;
        Play(4);
    }

    // Both offers: A and L = A are the game's (its cursor starts on Trade), but not in the first 0.4 s, nor pressed on from before,
    // and the same again when the partner changes their Pokémon. X, Y and B wait for nothing.
    for (u32 key : { (u32)KEY_A, (u32)KEY_L })
    {
        const u32 own = KEY_B | KEY_X | KEY_Y | (key == KEY_L ? (u32)KEY_L : 0u), aKeys = key == KEY_L ? KEY_A | KEY_L : KEY_A;
        s_lIsA = key == KEY_L;
        s_scene = "Trade"; s_trade = true; s_text = OnlineNativeText();
        const auto presses = [&](int gap, int times) {
            int through = 0;
            for (int t = 0; t < times; t++)
            {
                through += key == KEY_L ? s_pressed.size() : (s_captured & key) == 0;
                s_pad = s_held = key; Play(3); s_held = 0; Play(gap);
            }
            return through;
        };
        for (int gap : { 1, 4, 10, 17 })
        {
            s_offer = false; Play(20);
            s_offer = true; s_offerKey++;
            Frame();
            CHECK(s_captured == (own | aKeys));
            CHECK(presses(gap, 30) == 0);
            Play(30);
            CHECK(s_captured == own);
            // One calm press is the game's to its end.
            s_pad = s_held = key;
            for (int i = 0; i < 5; i++) { Frame(); CHECK(s_captured == own); }
            s_held = 0; Play(40);
            CHECK(s_captured == own);
            // L is never the game's: let go, it is one A. With R it is the way to the game's own screen, and nothing else.
            CHECK(key == KEY_L ? s_pressed == std::vector<u32>{ KEY_A } : s_pressed.empty());
            if (key == KEY_L)
            {
                Clear();
                s_pad = s_held = KEY_L | KEY_R; Play(5); s_held = 0; Play(40);
                s_pad = s_held = KEY_L; Play(2); s_held = KEY_L | KEY_R; Play(5); s_held = KEY_L; Play(3); s_held = 0; Play(40);
                CHECK(s_pressed.empty() && s_captured == own);
            }
            Clear();
            s_offerKey++;               // another Pokémon
            Frame();
            CHECK(s_captured == (own | aKeys));
            CHECK(presses(gap, 30) == 0);
            Play(30);
            CHECK(s_captured == own);
        }
        s_offer = false; Play(20);
        s_offer = true; Frame();
        Clear();
        s_pad = KEY_B; Play(3);
        CHECK(s_taps.size() == 1);
        s_offer = s_trade = s_lIsA = false;

        // The page about one Pokémon over 08, opened with X and with a finger or A on the game's own "Check": the game's question
        // with Trade first is still there below. No card over the page, no key for the game, and B is Cancel, once.
        for (const bool byKey : { true, false })
        {
            s_scene = "Box"; s_trade = s_offer = true; s_text = OnlineNativeText(); s_offerKey++;
            Play(60);
            Clear();
            if (byKey) { s_hiddenBy |= 1u << 21; s_pad = KEY_X; Play(1); CHECK(!s_heldAtTap && s_taps.size() == 1 && s_taps[0].x == 295 && s_taps[0].y == 107); Play(4); CHECK((s_captured & KEY_A) != 0); }
            Clear();
            // The page: 08 is told apart from it a frame later than it comes up.
            s_details = true; s_offer = s_trade = false;
            s_text = Message("This Pokémon will be traded. Is that OK?");
            s_text.commands = { { "Trade", 135.f, 41.f }, { "Check Yours", 135.f, 13.f } };
            for (int i = 0; i < 90; i++)
            {
                Frame();
                CHECK(!OnlineFlowShown());
                CHECK((s_captured & (KEY_A | KEY_B | KEY_X | KEY_Y | KEY_DUP | KEY_DDOWN | KEY_DLEFT | KEY_DRIGHT)) == (KEY_A | KEY_B | KEY_X | KEY_Y | KEY_DUP | KEY_DDOWN | KEY_DLEFT | KEY_DRIGHT));
            }
            for (const u32 k : { (u32)KEY_A, (u32)KEY_X, (u32)KEY_Y, (u32)KEY_DUP, (u32)KEY_DDOWN, (u32)KEY_DLEFT, (u32)KEY_DRIGHT }) { s_pad = k; Play(3); }
            CHECK(s_taps.empty() && s_pressed.empty() && !OnlineFlowShown());
            s_pad = KEY_B; Play(3);
            CHECK(s_taps.size() == 1 && s_taps[0].x == 295 && s_taps[0].y == 163 && s_pressed.empty());
            // The partner leaves meanwhile: that message comes through, and its A is the game's.
            s_text = Message("Your partner has ended the trade.");
            Play(40);
            CHECK(OnlineFlowShown() && Draws("ended the trade") && (s_captured & KEY_A) == 0);
            s_text = OnlineNativeText(); s_details = false; Play(20);
            CHECK(!OnlineFlowShown() && s_captured == 0);
        }
        s_scene = "FieldRo"; s_trade = s_offer = false; Play(10);
        Play(30);
        Clear();
    }

    // The page about one Pokemon over both offers: the game asks its own "Trade / Check Yours" again below it. No card of ours, and
    // none of its keys nor a finger reaches it, also if its answers read as gone just before or the page itself for a moment.
    {
        const u32 all = KEY_A | KEY_B | KEY_X | KEY_Y | KEY_DUP | KEY_DDOWN | KEY_DLEFT | KEY_DRIGHT;
        OnlineNativeText ask;
        ask.line1a = "This Pokemon will be traded."; ask.line1b = "Is that OK?";
        ask.commands = { { "Trade", 135.f, 41.f }, { "Check Yours", 135.f, 13.f } };
        for (int own = 0; own < 2; own++)               // opened with X, or by the game's own cursor
            for (int gap : { 0, 1, 2, 5, 20, 29 })
            {
                s_scene = "Box"; s_trade = true; s_details = false; s_offer = false; s_text = OnlineNativeText(); Play(60);
                s_offer = true; s_offerKey++; Play(60);
                if (own == 0) { s_pad = KEY_X; Play(1); }
                s_offer = false; Play(gap);
                s_offer = true; s_details = true; s_text = ask;
                Clear();
                for (int i = 0; i < 200; i++)
                {
                    if (i == 80 || i == 81) s_details = false, s_trade = false;       // not readable for two frames
                    if (i == 82) s_details = true, s_trade = true;
                    if (i == 80 || i == 81) { Frame(); CHECK((s_captured & KEY_A) != 0); continue; }
                    Frame();
                    CHECK((s_captured & all) == all && !OnlineFlowShown());
                }
                CHECK(s_taps.empty() && (s_hiddenBy & (1u << 16)) != 0);
                s_fx = 368.f; s_fy = 79.f; Lift();      // on the model: "Trade" lies there
                CHECK(s_taps.empty());
                CHECK(OnlineFlowTakesTaps());                           // else a second screen's app keeps the finger
                if (gap == 5) { s_fx = 40.f; s_fy = 216.f; Lift(); }    // the drawn Back
                else { s_pad = KEY_B; Play(2); }
                CHECK(s_taps.size() == 1 && s_taps[0].x == 295 && s_taps[0].y == 163 && !s_heldAtTap);
                s_details = s_offer = false; s_text = OnlineNativeText(); Play(40);
                CHECK(s_captured == 0);
            }
        // The partner leaves: that message is a card, and its A is the game's. So is it under "The connection was lost".
        s_offer = true; Play(60); s_pad = KEY_X; Play(1); s_details = true; s_text = ask; Play(60);
        s_text = OnlineNativeText(); s_text.block = "Kai has ended the trade."; Play(4);
        CHECK(OnlineFlowShown() && (s_captured & KEY_A) == 0);
        s_text = ask; Play(30);
        CHECK(!OnlineFlowShown() && (s_captured & KEY_A) != 0);
        s_plazaCard = true; Play(2);
        CHECK((s_captured & KEY_A) == 0);
        s_plazaCard = false; s_details = s_offer = false; s_text = OnlineNativeText(); Play(60);
        // A Summary from the window over the box: the game's list lies below as well. Its keys stay the game's, no card, no finger.
        s_details = true; s_text = ask; s_text.commands = { { "Offer for trade", 135.f, 41.f }, { "Summary", 135.f, 13.f } };
        Play(60);
        CHECK(!OnlineFlowShown() && s_captured == 0 && (s_hiddenBy & (1u << 16)) != 0);
        Clear();
        s_fx = 40.f; s_fy = 216.f; Lift();
        CHECK(s_taps.empty() && s_pressed == std::vector<u32>{ KEY_B });
        s_details = s_trade = false; s_text = OnlineNativeText(); Play(40);
        Clear();
    }

    // A question of the game's: an A pressed on from before answers nothing, the first calm one does. L + R answers nothing, L does.
    // Under the game's own screen (L + R) a finger is the game's.
    for (int l = 0; l < 2; l++)
    {
        s_lIsA = l != 0;
        const u32 key = l != 0 ? KEY_L : KEY_A;
        s_scene = "NBR";
        for (int gap : { 1, 4, 10, 17 })
        {
            s_text = OnlineNativeText(); Play(40);
            s_text = Question(); Clear();
            for (int t = 0; t < 20; t++) { s_pad = s_held = key; Play(3); s_held = 0; Play(gap); }
            CHECK(s_taps.empty() && s_pressed.empty());
            Play(30);
            if (l != 0) { s_pad = s_held = KEY_L | KEY_R; Play(5); s_held = 0; Play(40); CHECK(s_taps.empty() && s_pressed.empty()); }
            s_pad = s_held = key; Play(3); s_held = 0; Play(2);
            CHECK(s_taps.size() == 1);
        }
        s_text = OnlineNativeText(); Play(40);
    }
    s_lIsA = false;
    s_text = Question(); Play(40);
    CHECK((s_hiddenBy & (1u << 16)) != 0);
    s_window = true; Play(3);
    CHECK((s_hiddenBy & (1u << 16)) == 0 && !OnlineFlowTakesTaps());
    s_window = false; s_text = OnlineNativeText(); Play(40);
    Clear();

    // The team pick's "Is it OK?" (Link Battle): the game takes A for Yes and B for No, not taps on its buttons (device, 23 Dec).
    // Our A goes to the game as its A once the player's A is up (before, the end of our capture still hides it). After No the game
    // is back at its team list: the old line left in its window is no card of ours.
    UI::Record::BlockForTest().hostFlags = flags;
    Look(UiStyle::AlolaEdge);
    s_scene = "TeamSelect";
    OnlineNativeText team;
    team.line1a = "You'll battle with your Party.";
    team.line1b = "Is it OK?";
    team.nbr = { { "Yes", 0.f, 30.f }, { "No", 0.f, -29.f } };
    s_text = team;
    Play(40);
    CHECK(OnlineFlowShown() && (s_captured & KEY_A) != 0 && (s_captured & KEY_B) == 0 && s_plates.size() == 2);
    Clear();
    s_held = KEY_A; s_pad = KEY_A;
    Play(12);
    CHECK(s_taps.empty() && s_pressed.empty() && s_captured == 0 && !OnlineFlowShown());
    s_held = 0;
    Play(1);
    CHECK(s_taps.empty() && s_pressed == std::vector<u32>{ KEY_A });
    // No: the cursor on it, then A.
    Play(60);
    CHECK(OnlineFlowShown());
    Clear();
    s_pad = KEY_DDOWN; Play(1);
    s_pad = KEY_A; Play(2);
    CHECK(s_taps.empty() && s_pressed == std::vector<u32>{ KEY_B });
    // A tap on Yes is the game's A as well, once. The card is back some 20 frames after the answer; a tap in its first 0.4 s
    // (TapGuard) is the second half of a double tap and answers nothing, so the player's tap comes later than that.
    Play(60);
    Clear();
    CHECK(TapPlate(0) && s_taps.empty() && s_pressed == std::vector<u32>{ KEY_A });
    Play(60);
    CHECK(s_taps.empty() && s_pressed == std::vector<u32>{ KEY_A });
    // A tap on No is the game's B, once.
    Clear();
    CHECK(TapPlate(1) && s_taps.empty() && s_pressed == std::vector<u32>{ KEY_B });
    Play(60);
    CHECK(s_taps.empty() && s_pressed == std::vector<u32>{ KEY_B });
    // The question's line alone, its Yes / No gone: the team list shows, nothing is taken.
    team.nbr.clear();
    s_text = team;
    Play(40);
    CHECK(!OnlineFlowShown() && s_captured == 0 && !OnlineFlowTakesTaps());
    // Elsewhere a question's answers are still taps on the game's buttons.
    s_scene = "NBR"; s_text = Question();
    Play(40);
    Clear();
    s_pad = KEY_A; Play(2);
    CHECK(s_taps.size() == 1 && s_pressed.empty());
    Play(40);

    // GTS and Wonder Trade go on the Internet: Y on the Plaza, then the scene Connection (device, 25 Dec). Nobody can be on the other
    // side: no link title over it, the line that says why, and its questions answered No, so nothing is saved for a wait that can't
    // end. A real link's question (NBR, above) keeps its title.
    UI::Record::BlockForTest().hostFlags = flags;
    const auto noLinkTitle = [] { return !Draws("header_red_520x72") && !Draws("header_teal_520x72") && !Draws("hc_o_t_battle_36") && !Draws("hc_o_t_trade_36"); };
    for (int look = 0; look < 3; look++)
    {
        Look(look == 0 ? UiStyle::Current : look == 1 ? UiStyle::AlolaEdge : UiStyle::Honeycomb);
        if (look > 0)
        {
            s_scene = "NBR"; s_text = Question(); s_link = OnlineMode::Trade;
            Play(40);
            CHECK(Draws(look == 1 ? "header_red_520x72" : "hc_o_t_battle_36") && !Draws("This needed"));
            s_text = OnlineNativeText(); Play(10);
        }
        s_scene = "Connection"; s_link = OnlineMode::Trade;
        s_text = Message("You will be connected to the Internet. Would you like to continue?");
        s_text.commands = { { "Yes", 0.f, 20.f }, { "No", 0.f, -28.f } };
        Play(40);
        CHECK(OnlineFlowShown() && Draws("This needed") && !Draws("Would you like to continue") && noLinkTitle());
        CHECK(look == 0 || Draws(look == 1 ? "header_navy_520x72" : "hc_t_ticket_36"));     // the Plaza's, as over its own menus
        CHECK(s_captured == (KEY_A | KEY_DUP | KEY_DDOWN));     // B is the game's: its No
        Clear();
        s_pad = KEY_A; Play(2);
        CHECK(s_taps.size() == 1 && s_taps[0].x == 160 && s_taps[0].y == 148 && s_pressed.empty());
        Play(60);
        // Its next question with its buttons unread: A is the game's B, its No.
        s_text = Message("You will now proceed to connect to the Internet. Your game will be saved. Is that OK?");
        Play(40);
        CHECK(OnlineFlowShown() && Draws("This needed") && !Draws("will be saved") && noLinkTitle());
        Clear();
        s_pad = KEY_A; Play(3);
        CHECK(s_taps.empty() && s_pressed == std::vector<u32>{ KEY_B });
        Play(60);
        // Its wait: the same line, nothing to press, nothing taken.
        s_text = Message("Connecting. Please stand by...");
        Play(40);
        CHECK(OnlineFlowShown() && Draws("This needed") && !Draws("stand by") && noLinkTitle() && s_hits.empty() && s_captured == 0);
        s_text = OnlineNativeText();
        Play(10);
        CHECK(!OnlineFlowShown());

        // The Plaza's Trade menu: GTS and Wonder Trade open nothing and the menu says why; Link Trade still opens.
        s_scene = "FieldRo";
        s_text = OnlineNativeText();
        s_text.msgB = "What would you like to do?";
        s_text.plazaB = { { "Link Trade", 0.f, 42.f }, { "GTS", 0.f, 2.f }, { "Wonder Trade", 0.f, -38.f } };
        Play(40);
        CHECK(OnlineFlowShown() && s_plates.size() == 3 && !Draws("This needed"));
        Clear();
        s_pad = KEY_DDOWN; Play(1); s_pad = KEY_A; Play(2);
        CHECK(s_taps.empty() && s_pressed.empty() && OnlineFlowShown() && Draws("This needed") && s_plates.size() == 3);
        s_pad = KEY_DDOWN; Play(1); s_pad = KEY_A; Play(2);
        CHECK(s_taps.empty() && s_pressed.empty() && OnlineFlowShown());
        if (look > 0)
        {
            Play(60);
            CHECK(TapPlate(1) && s_taps.empty() && s_pressed.empty() && OnlineFlowShown());     // GTS by touch
            Play(60);
            s_pad = KEY_DDOWN; Play(1);
        }
        Play(30);
        s_pad = KEY_DDOWN; Play(1); s_pad = KEY_A; Play(2);
        CHECK(s_taps.size() == 1 && s_taps[0].x == 160 && s_taps[0].y == 78);
        Play(60);
        // The menu again: its own question.
        s_text = OnlineNativeText(); Play(10);
        s_text.msgB = "What would you like to do?";
        s_text.plazaB = { { "Link Trade", 0.f, 42.f }, { "GTS", 0.f, 2.f }, { "Wonder Trade", 0.f, -38.f } };
        Play(40);
        CHECK(OnlineFlowShown() && !Draws("This needed"));
        s_text = OnlineNativeText(); Play(10);
    }
    s_link = OnlineMode::None;

    std::printf("online_flow_hook_test: %d checks, %d failed\n", s_checks, s_failures);
    return s_failures != 0;
}
