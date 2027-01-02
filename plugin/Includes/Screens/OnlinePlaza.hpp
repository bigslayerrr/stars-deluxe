#pragma once

// Stars Deluxe: the redesigned online screens in style D (owner approved the mockups, 17 Dec;
// the design files): 01 the Plaza card, 02 the invite, 03 the wait
// card, 17 the "Ending communication" card and 12 the error card. One widescreen view: the
// Plaza (or the battlefield) stays visible behind them.
//
// Each screen is a view struct, a pure Draw (view -> canvas, host tested), and a reader that fills
// the view from the game's own layout texts (captured by name in the Widescreen pane hook). A
// reader with nothing to go on leaves its view off, and the game's own screen shows as today:
// never a blank or a guessed card.
//
// Everything is drawn on this file's own wide half-height layers (UI/SplitLayer.hpp): the Plaza
// card at level 0 while the Plaza screen is up, the invite, wait, ending and error cards above
// everything (level 1). FestivalPlazaScreen keeps the Plaza's X / Y / L / Select keys and lays the
// card out (not drawn) for its prompt hits.

#include <string>
#include <vector>

#include "UI/Raster.hpp"
#include "UI/StyleD.hpp"

#ifdef __3DS__
#include <3ds/types.h>
#include <CTRPluginFramework.hpp>
#else
#include <cstdint>
typedef uint8_t  u8;      // libctru's, for the host build (as ActionQueue.hpp)
typedef uint16_t u16;
typedef uint32_t u32;
typedef int32_t  s32;
#endif

namespace OneScreen
{
    using OnlineMode = UI::StyleD::Mode;

    // --- 01 Plaza ---
    enum class GuestState : u8 { Unknown, InPlaza, Battling, Trading, Offline };
    struct OnlineGuest
    {
        std::string name, rank;              // rank empty: not shown
        GuestState state = GuestState::Unknown;
    };
    const char *OnlineGuestState(GuestState state);     // "Battling"; Unknown: ""
    std::string OnlineGuestRank(const OnlineGuest &guest);  // "Rank 22"
    struct PlazaView
    {
        bool on = false;
        std::string connection;              // "Online · Internet"; empty: no pill
        bool offline = false;                // the pill says the link is gone: a grey dot
        std::vector<OnlineGuest> guests;     // empty: the guests section is left out
        bool held = false;                   // up only behind an invite of the game's: all keys are the game's, so none is named
    };
    // Design-px lists (UI/Design.hpp): the caller starts the list with Design::Begin (a wide
    // SplitLayer does). Nothing is drawn on a canvas that isn't recording; prompt hits still are.
    void DrawPlaza(UI::Canvas &canvas, const PlazaView &v);
    // The docked panel's rect in screen px (mockup 01: x 1220 to the right edge).
    UI::Rect OnlinePlazaDockArea(void);

    // --- 02 Invite ---
    struct InviteView
    {
        bool on = false;
        std::string inviter, detail;         // detail: "Rank 22 · Akala Island" (empty: none)
        OnlineMode mode = OnlineMode::None;
        int left = -1, total = 0;            // Time Left in seconds; left < 0: no ring
        bool canJoin = false, canDecline = false, canBlock = false;   // which prompts are real
    };
    // `behind`: the Plaza drawn again at .30 behind the card (mockups 02, 03, 12); null: nothing.
    void DrawInvite(UI::Canvas &canvas, const InviteView &v, const PlazaView *behind = nullptr);

    std::string OnlineModeTitle(OnlineMode mode);           // "Link Trade"

    // --- 03 Wait and 17 Ending ---
    enum class WaitKind : u8
    {
        None,
        Requesting,        // "Requesting a Link Trade..." (we invited; 03a-inviting)
        Connecting,        // "Accepting... Please wait." (we accepted an invite; 03b-communicating)
        Communicating,     // "Communicating. Please wait." (after the rules / team; 03c, 04d, 04e)
        SendingRules,      // "Sending the rules..."
        PartnerDeciding,   // "Kai is deciding the battle rules"
        Waiting,           // "Please stand by" / "Waiting for..."
        PartnerStopped,    // 17: the partner cancelled; "Ending communication..." + "The battle will end..."
        Ending,            // "Ending communication..." on our own side (no claim about who stopped)
    };
    struct WaitView
    {
        bool on = false;
        WaitKind kind = WaitKind::None;
        OnlineMode mode = OnlineMode::None;
        std::string partner, rules;          // rules: "Single Battle" (empty: none)
        float progress = 0;                  // the active step's bar, 0..1
        bool canCancel = false;
    };
    // What the card says, in both the old look and the new ones.
    struct OnlineStep { enum State : u8 { Done, Busy, Todo } state; std::string text; };
    struct OnlineSteps
    {
        std::string title, sub;
        std::vector<OnlineStep> steps;       // empty: nothing to show
        bool ending = false;                 // over the battle, closes by itself
    };
    OnlineSteps OnlineWaitSteps(const WaitView &v);
    void DrawWait(UI::Canvas &canvas, const WaitView &v, const PlazaView *behind = nullptr);   // 17: never the Plaza

    // --- 12 Error ---
    enum class ErrorKind : u8 { None, Lost, Declined };
    struct ErrorView
    {
        bool on = false;
        ErrorKind kind = ErrorKind::None;
        OnlineMode mode = OnlineMode::None;
        std::string partner;
        bool safe = false;                   // nothing can have been traded: "Your Pokémon are safe."
        bool askRetry = false;               // the game asks Yes / No: A Try again, B Back
    };
    struct OnlineProblem { std::string title, sub, body; };
    OnlineProblem OnlineErrorTexts(const ErrorView &v);
    void DrawError(UI::Canvas &canvas, const ErrorView &v, const PlazaView *behind = nullptr);

    // --- Pure helpers (host tested) ---
    // The game's scene for going on the Internet: GTS and Wonder Trade from the Plaza's Trade menu ask "You will be connected to
    // the Internet..." there, then save and wait ("Connecting. Please stand by...") until they give up (device, 25 Dec). Nintendo's
    // servers are closed, so nobody can be on the other side: no link title, no partner, no wait card (OnlineFlow says why instead).
    // A Link Trade or Link Battle wasn't seen there (the Plaza, the guest list, NBR, its rules and team pick, the box, the battle).
    inline bool OnlineInternetScene(const std::string &scene) { return scene == "Connection"; }
    // Reads the game's English lines. Unknown wording: None, so the game's own screen stays.
    struct OnlineMessage
    {
        WaitKind wait = WaitKind::None;
        ErrorKind error = ErrorKind::None;
        std::string name;                    // a name the line starts with ("Kai is deciding...")
        OnlineMode mode = OnlineMode::None;  // a mode the line names ("Requesting a Link Trade")
    };
    // `block` the one-block message (Null_Pos > TextBox_2), `line1` / `line2` the two-line one
    // (Null_Text1 > TextBox_1a / 1b), `talk` the field's talk window.
    OnlineMessage ClassifyOnlineMessage(const std::string &block, const std::string &line1,
                                        const std::string &line2, const std::string &talk);
    // The connection pill from the hub's banner ("Connected to local wireless communication"): `banner` as read now ("" not read),
    // `was` the pill so far, `unread` frames the banner has gone unread while the hub shows with nothing over it. A banner that
    // says it isn't connected, or none for PlazaBannerGone frames after one that was: "Offline". (After the room's server went,
    // the pill still said "Online · Local wireless", kept from the last line read; device, 23 Dec.) Wording it doesn't know
    // changes nothing.
    struct PlazaLink { std::string pill; bool offline = false; };
    constexpr u32 PlazaBannerGone = 120;
    PlazaLink PlazaConnectionPill(const std::string &banner, const PlazaLink &was, u32 unread);
    // "Kai is inviting you to a Link Battle!" -> Kai, Battle. False if the wording isn't known.
    bool ParseInvite(const std::string &message, std::string &name, OnlineMode &mode);
    // Sample data for `online preview` and the tests (names from the mockups).
    PlazaView SamplePlaza(void);
    InviteView SampleInvite(int left);
    WaitView SampleWait(WaitKind kind, float progress);
    ErrorView SampleError(void);
    u32 PlazaKey(const PlazaView &v);

    // The Plaza card's data now and its draw key (FestivalPlazaScreen, drawing thread).
    PlazaView OnlinePlazaSnapshot(void);
    u32 OnlinePlazaKey(void);
    // FestivalPlazaScreen's X / Y: the mode the wait and error cards are coloured for.
    void OnlineNoteMode(OnlineMode mode);
    // That mode now (also from an invite or a wait line this session; None at its start): the link the player started.
    OnlineMode OnlineNotedMode(void);

    // Console: `online preview plaza|invite|wait|ending|error|off`, `online status`. False if
    // `line` (after "online ") isn't one of them.
    bool OnlinePlazaCommand(const std::string &line, std::string &out);

    bool OnlinePlazaShown(void);        // a card of ours is up
#ifdef __3DS__
    void OnlinePlazaUpdate(const std::string &scene, u32 sceneManager);   // plugin thread, every frame
    std::string OnlinePlazaTakeLog(void);   // a line for the log since the last call ("" none): the Plaza screen gone, no card
    bool OnlinePlazaOnScreen(const CTRPluginFramework::Screen &screen);  // OSD callback
    bool OnlinePlazaTakesTaps(void);                                      // its buttons take taps (phones, Mac)
    // The Widescreen pane hook, for every pane whose name starts with 'T' or "Pa" (game thread). `up` and
    // `up2` are its parent's and grandparent's names ("" when unreadable).
    void OnlinePanesVisit(const u8 *pane, const char *name, const char *up, const char *up2);
#endif

    // The game's own prompts in a link flow (gate 18 Dec dumps), as
    // captured by OnlinePanesVisit this session: shown panes only, seen in the last few frames.
    // x / y: the text's centre on the bottom screen in layout units (centre 0, up +y); a tap at
    // (160 + x, 120 - y) lands on its button.
    struct OnlineNativeButton { std::string text; float x = 0.f, y = 0.f; };
    // The guest list with nobody in it: no name to read, so the page is known by its eight rows alone (the panes
    // Parts_18..25). The game lays them out whether they hold a name or are hidden. "Nobody" only once that has been so for
    // Settle ticks: the names come a moment after the page.
    struct GuestPage
    {
        static constexpr u32 Gone = 10, Settle = 20;
        u32 first = 0, last = 0;        // when its top and bottom row were last laid out (0: never)
        u32 since = 0, named = 0;       // when the page came up; when a name was last on it
        void Row(bool bottom, u32 tick)
        {
            if (!Up(tick)) since = tick;
            (bottom ? last : first) = tick;
        }
        void Name(u32 tick) { named = tick; }
        bool Up(u32 tick) const { return first != 0 && last != 0 && tick - first <= Gone && tick - last <= Gone; }
        bool Nobody(u32 tick) const { return Up(tick) && tick - since >= Settle && (named == 0 || tick - named >= Settle); }
    };
    struct OnlineNativeText
    {
        std::string msgB, msgC;                 // the Plaza menus' questions (MessageB_00 / MessageC_00)
        std::string block, line1a, line1b;      // the message window: Null_Pos > TextBox_2 or 1a / 1b
        std::string notice;                     // a full notice (Message_L10: "Attention! ...")
        std::vector<OnlineNativeButton> plazaB; // the Plaza menus' buttons, top first (ButtonB_0N / ButtonC_0N)
        std::vector<OnlineNativeButton> plazaC;
        std::vector<OnlineNativeButton> nbr;    // NBR's buttons, top first (ButtonS_0N, Button_L2, Button_Green_0N)
        std::vector<OnlineNativeButton> video;  // the battle video question's Yes / No (Button_00 / 01)
        std::vector<OnlineNativeButton> guests; // the guest list's rows, top first (Parts_18..25)
        bool noGuests = false;                  // the guest list is up with nobody in it (GuestPage)
        std::vector<OnlineNativeButton> commands; // a question's Yes / No (All < Command_00 / 01)
        std::string pickTime;                   // the pick screen's "TIME REMAINING" value ("01:27")
        // The lobby's rules (NBR top screen), kept for the session: the player who didn't pick
        // them reads them here ("Single Battle", "Normal Rules", "1 to 6", "Set all to Lv. 50").
        std::string lobbyType, lobbyRule, lobbyCount, lobbyLevel;
    };
    // False (and nothing) off the device.
    bool OnlineNativeRead(OnlineNativeText &out);
}
