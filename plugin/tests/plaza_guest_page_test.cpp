// The Plaza's guest list as read from the game's layout (Screens/OnlinePlaza.cpp, the part only the 3DS builds), with names on
// it and with nobody in it. The layout is played by the test: a page, its rows Parts_18..25, in each "Main" with a name.
// Also the wait card from the message window (Null_Pos > TextBox_2): none on the way to the Internet (scene Connection).
// The trade's notice (Message_L10) read whole, as long as the longest language's, also where readable memory ends just after it.
// Invites (Message > All > TextBox_00): a short one where readable memory ends; again after the Bag and after a link this player
// didn't join (shown); the one accepted, back from its link (held back, the Plaza card stays, the keys stay the game's).
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

#include <3ds.h>
#include <CTRPluginFramework.hpp>

#include "Buttons.hpp"
#include "Cursor.hpp"
#include "InputCapture.hpp"
#include "Lang.hpp"
#include "LinkGuard.hpp"
#include "Screens/FestivalPlaza.hpp"
#include "Screens/OnlineBattle.hpp"
#include "Screens/OnlineCallsStyled.hpp"
#include "Screens/OnlineFlow.hpp"
#include "Screens/OnlinePlaza.hpp"
#include "Screens/OnlineTrade.hpp"
#include "Screens/PlazaStyled.hpp"
#include "Screens/SubScreens.hpp"
#include "Settings.hpp"
#include "UI/Device.hpp"
#include "UI/Layer.hpp"
#include "UI/Record.hpp"
#include "Panel.hpp"
#include "UI/SplitLayer.hpp"
#include "UI/Theme.hpp"
#include "Widescreen.hpp"

#include "online_notice_samples.hpp"

// A text box holds its text's address in 32 bits, which a PC's pointers don't fit: here it is a place in this, and the Makefile's copy
// of the source reads it through AtText. Readable memory ends at s_readableEnd for those places, and past this array (the
// panes' own addresses, cut to 32 bits, are far above them and always readable).
alignas(8) static u8 s_texts[8192];
static u32 s_readableEnd = sizeof(s_texts);
static const void *AtText(u32 at) { return s_texts + at; }

// What the stubs leave out.
namespace CTRPluginFramework
{
    struct GameProcess : Process { static bool CheckAddress(u32 at, u32) { return at < s_readableEnd || at >= 0x100000; } };
    struct Utils { template <typename... A> static std::string Format(const char *f, A... a) { char b[512]; std::snprintf(b, sizeof(b), f, a...); return b; } };
    enum Key : u32 { A = KEY_A, B = KEY_B, X = KEY_X, Y = KEY_Y, L = KEY_L, Select = KEY_SELECT };
}
static constexpr u32 MEMPERM_READ = 1;
namespace OneScreen
{
    bool FestivalPlazaDetected(u32 sceneManager, const std::string &scene);
    bool OnlineFlowTakesTaps(void);
    bool OnlineSessionActive(void);
}

#define __3DS__ 1
#define Process GameProcess
#include "build/online_plaza_reader.inc"
#undef Process
#undef __3DS__

namespace OneScreen
{
    bool FestivalPlazaDetected(u32, const std::string &) { return true; }
    bool OnlineBattleShown(void) { return false; }
    bool OnlineTradeShown(void) { return false; }
    bool OnlineFlowShown(void) { return false; }
    static const char *s_drawn = nullptr;     // the sub screen SubScreens draws: "festival-plaza" while the game's Plaza screen is up
    const char *SubScreenDrawn(void) { return s_drawn; }
    bool FieldDialogueLines(std::string &, std::string &, std::string &) { return false; }
    static int s_captures = 0;      // InputCaptureBegin calls
    void InputCaptureBegin(u32, bool, bool, u32) { s_captures++; }
    void InputCaptureEnd(u32) {}
    PanelMode GetPanelMode(void) { return PanelMode::Off; }
    u32 CaptureRealPressed(void) { return 0; }
    bool CaptureRealTouch(u32 &, u32 &) { return false; }
    void CursorHideTouch(u32, bool) {}
    void TouchToLayer(u32, u32, float &x, float &y) { x = y = 0.f; }
    void ButtonsPress(u32, u32) {}
    static std::vector<u8> s_pixels(400 * 240 * 3, 0);
    UI::Surface SurfaceFromScreen(const CTRPluginFramework::Screen &) { return UI::Surface{ s_pixels.data(), 3, 400 * 3, UI::PixelFormat::BGR8, 400, 240 }; }
}

using namespace OneScreen;

static int s_failures = 0, s_checks = 0;
#define CHECK(c) do { s_checks++; if (!(c)) { std::printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #c); s_failures++; } } while (0)

struct Pane
{
    alignas(8) u8 raw[0xB0] = {};
    void Set(const char *name, const Pane *up, bool visible, u8 alpha)
    {
        const u8 *parent = up != nullptr ? up->raw : nullptr;
        std::memcpy(raw + 0xC, &parent, sizeof(parent));
        raw[0x44] = visible; raw[0x46] = alpha;
        std::memset(raw + 0x80, 0, 24); std::strncpy((char *)raw + 0x80, name, 23);
    }
    const char *Name(void) const { return (const char *)raw + 0x80; }
};

// As the game lays a page out, once a pass: each pane is visited, those in a hidden one aren't.
struct Page
{
    Pane root, row[8], main[8], box[8];
    bool up = false, rootShown = true;
    std::string name[8];
    bool rowsHidden = true;     // whether the game hides a row nobody is in, or leaves the layout's placeholder on it
    u8 alpha = 255;
    void Pass(void)
    {
        s_tick = s_tick + 1;
        if (!up) return;
        root.Set("RootPane", nullptr, rootShown, 255);
        if (!rootShown) return;
        for (int i = 0; i < 8; i++)
        {
            char id[16]; std::snprintf(id, sizeof(id), "Parts_%d", 18 + i);
            const bool here = !name[i].empty(), shown = here || !rowsHidden;
            row[i].Set(id, &root, shown, 255);
            OnlinePanesVisit(row[i].raw, id, "RootPane", "");
            if (!shown) continue;
            main[i].Set("Main", &row[i], true, 255);
            box[i].Set("TextBox_00", &main[i], true, alpha);
            const u32 at = 400u * (u32)(i + 1);
            u16 *t = reinterpret_cast<u16 *>(s_texts + at);
            std::memset(t, 0, 400);
            if (here) for (size_t k = 0; k < name[i].size(); k++) t[k] = (u8)name[i][k];
            else for (int k = 0; k < 5; k++) t[k] = 0x3042;
            const float x = -102.f, y = 60.f - 24.f * (float)i;
            std::memcpy(box[i].raw + 0xA4, &at, 4); std::memcpy(box[i].raw + 0x54, &x, 4); std::memcpy(box[i].raw + 0x64, &y, 4);
            OnlinePanesVisit(box[i].raw, "TextBox_00", "Main", id);
        }
    }
    OnlineNativeText Play(int passes) { for (int i = 0; i < passes; i++) Pass(); OnlineNativeText t; OnlineNativeRead(t); return t; }
};

// The game's notice before a trade (Message_L10 > All > TextBox_00) as the game holds it, laid out once; what the reader gives.
static std::string Notice(const std::vector<u16> &units, u32 at)
{
    static Pane holder, all, box;
    ResetSession();             // nothing read before (a text refused now must not leave the last one standing)
    std::memcpy(s_texts + at, units.data(), 2 * units.size());
    s_tick = s_tick + 1;
    holder.Set("Message_L10", nullptr, true, 255);
    all.Set("All", &holder, true, 255);
    box.Set("TextBox_00", &all, true, 255);
    std::memcpy(box.raw + 0xA4, &at, 4);
    OnlinePanesVisit(box.raw, "TextBox_00", "All", "Message_L10");
    OnlineNativeText t;
    OnlineNativeRead(t);
    return t.notice;
}

static void NoticeRead(void)
{
    s_session = true;
    ResetSession();
    for (const NoticeSamples::Sample &sample : NoticeSamples::All())
    {
        const std::vector<u16> units = NoticeSamples::Units(sample);
        CHECK(units.size() == sample.units + 1);
        // Whole (the English one was cut 6 units before its end), wherever it lies; the longest also where readable memory
        // ends with it (read in full only up to its end: a read of the whole room there was refused, and the card went).
        std::memset(s_texts, 0x55, sizeof(s_texts));
        CHECK(Notice(units, 2000) == NoticeSamples::Body(sample));
        CHECK(Notice(units, (u32)(sizeof(s_texts) - 2 * units.size())) == NoticeSamples::Body(sample));
    }
    // Readable memory ends inside it (at a 4 KB page): what can be read, up to before the control code that runs past the end,
    // nothing after it.
    const NoticeSamples::Sample &english = NoticeSamples::All()[1];
    const std::vector<u16> units = NoticeSamples::Units(english);
    const std::string head = english.lines[0] + "  " + english.lines[1];
    size_t third = 0;                                   // the third control code, before the second line after the empty one
    for (int seen = 0; third < units.size() && seen < 3; third++) seen += units[third] == 0x10;
    third--;
    s_readableEnd = 4096;
    for (u32 cut = 1; cut <= 2; cut++)                  // its count, then its word, the first unit past the end
    {
        std::memset(s_texts, 0x55, sizeof(s_texts));
        CHECK(Notice(units, (u32)(4096 - 2 * (third + cut))) == head);
    }
    CHECK(Notice(units, (u32)(4096 - 2 * units.size())) == NoticeSamples::Body(english));     // ends right at it: whole
    s_readableEnd = sizeof(s_texts);
    s_session = false;
    ResetSession();
}

// The invited player's Plaza, frame by frame (16 ms): the scene, and the game's invite screen with `invite` in its message
// ("" none: the game's Plaza screen instead).
struct Invited
{
    Pane holder, all, box;
    std::string invite;
    // The game's message window in a link: its one block, or two lines.
    Pane pos, two, line[3];
    std::string words[3];
    void Say(void)
    {
        static const char *const names[] = { "TextBox_2", "TextBox_1a", "TextBox_1b" };
        for (int k = 0; k < 3; k++)
        {
            if (words[k].empty()) continue;
            const u32 to = 6400 + 200 * (u32)k;
            u16 *t = reinterpret_cast<u16 *>(s_texts + to);
            for (size_t c = 0; c < words[k].size(); c++) t[c] = (u8)words[k][c];
            t[words[k].size()] = 0;
            pos.Set("Null_Pos", nullptr, true, 255);
            two.Set("Null_Text1", &pos, true, 255);
            line[k].Set(names[k], k == 0 ? &pos : &two, true, 255);
            std::memcpy(line[k].raw + 0xA4, &to, 4);
            OnlinePanesVisit(line[k].raw, names[k], k == 0 ? "Null_Pos" : "Null_Text1", k == 0 ? "" : "Null_Pos");
        }
    }
    void Frames(const std::string &scene, int n, u32 at = 6000)
    {
        for (int i = 0; i < n; i++)
        {
            s_stubMs += 16;
            Say();
            s_drawn = scene == "FieldRo" && invite.empty() ? "festival-plaza" : nullptr;
            if (!invite.empty() && scene == "FieldRo")
            {
                u16 *t = reinterpret_cast<u16 *>(s_texts + at);
                for (size_t k = 0; k < invite.size(); k++) t[k] = (u8)invite[k];
                t[invite.size()] = 0;
                holder.Set("Message", nullptr, true, 255);
                all.Set("All", &holder, true, 255);
                box.Set("TextBox_00", &all, true, 255);
                std::memcpy(box.raw + 0xA4, &at, 4);
                OnlinePanesVisit(box.raw, "TextBox_00", "All", "Message");
            }
            OnlinePlazaUpdate(scene, 0);
        }
    }
    Card Now(void) const { return s_now.card; }
    // Whether the Plaza card is drawn now (OnlinePlazaOnScreen: the game's Plaza screen is up, or held for it).
    bool PlazaDrawn(void) const
    {
        CTRPluginFramework::Screen top;
        OnlinePlazaOnScreen(top);
        return s_plazaUp;
    }
};

static void Invites(void)
{
    UI::Record::Init();
    UI::Record::BlockForTest().hostFlags = UI::Record::HostDraws;
    const std::string kai = "Kai is inviting you to a Link Trade!", kaiBattle = "Kai is inviting you to a Link Battle!";
    // A short invite whose text ends just before readable memory does: shown (the whole room's read was refused every frame).
    {
        s_session = true;
        ResetSession();
        Invited p;
        p.Frames("FieldRo", 40);
        p.invite = kai;
        p.Frames("FieldRo", 5, (u32)(sizeof(s_texts) - 2 * (kai.size() + 1)));
        CHECK(p.Now() == Card::Invite && s_now.invite.inviter == "Kai");
    }
    // Kai's invite, not joined (it times out); the Bag and back; the same invite: shown at once.
    {
        s_session = true;
        ResetSession();
        Invited p;
        p.Frames("FieldRo", 40);
        p.invite = kai;
        p.Frames("FieldRo", 30);
        CHECK(p.Now() == Card::Invite);
        p.invite.clear();
        p.Frames("FieldRo", 30);
        CHECK(p.Now() == Card::None);
        p.Frames("Bag", 60);
        p.Frames("FieldRo", 60);
        p.invite = kai;
        p.Frames("FieldRo", 5);
        CHECK(p.Now() == Card::Invite);
    }
    // Kai's invite not joined; later this player trades with Kai, starting it from the Plaza's Trade (the box, then the field
    // again); Kai invites again for a trade right after: shown (it was the same text as the old one).
    {
        s_session = true;
        ResetSession();
        Invited p;
        p.Frames("FieldRo", 40);
        p.invite = kai;
        p.Frames("FieldRo", 30);
        p.invite.clear();
        p.Frames("FieldRo", 60 * 30);
        OnlineNoteMode(OnlineMode::Trade);
        p.Frames("JoinFestaPlayerListSelect", 60);
        p.Frames("Box", 600);
        OnlineFlowNoteBoxNotice();      // the game's "Do you want to quit trading?" over the box (OnlineFlowUpdate)
        p.Frames("Box", 30);
        p.Frames("FieldRo", 120);
        p.invite = kai;
        p.Frames("FieldRo", 5);
        CHECK(p.Now() == Card::Invite);
    }
    // Kai's invite joined: its card, then the trade box, the trade, the field again. Within 30 s the same invite comes back
    // (the replay): no card, the Plaza card stays, nothing of ours takes the keys (Y and B are the game's). Another invite
    // (Kai, for a battle) shows at once; the same one after 30 s too.
    {
        s_session = true;
        ResetSession();
        Invited p;
        p.Frames("FieldRo", 40);
        CHECK(p.PlazaDrawn());
        p.invite = kai;
        p.Frames("FieldRo", 60);
        CHECK(p.Now() == Card::Invite);
        p.invite.clear();
        p.Frames("P2PTrade", 30);
        p.Frames("Box", 600);
        OnlineFlowNoteBoxNotice();
        p.Frames("Box", 30);
        p.Frames("FieldRo", 60 * 8);
        CHECK(p.Now() == Card::None && p.PlazaDrawn());
        const int captures = s_captures;
        p.invite = kai;
        p.Frames("FieldRo", 60 * 5);
        CHECK(p.Now() == Card::None && s_holdPlaza && p.PlazaDrawn() && !OnlinePlazaShown());
        CHECK(s_captures == captures && !OnlinePlazaTakesTaps());
        p.invite = kaiBattle;
        p.Frames("FieldRo", 5);
        CHECK(p.Now() == Card::Invite && s_now.invite.mode == OnlineMode::Battle && !s_holdPlaza);
        p.invite = kai;
        p.Frames("FieldRo", 5);
        CHECK(p.Now() == Card::None);
        p.Frames("FieldRo", 60 * 20);
        CHECK(p.Now() == Card::Invite);
    }
    // The same page in the three looks: its keys while the game's Plaza screen is up, none while it stands behind an invite that has
    // no card of ours (Y joins there), also one that can't be read. Back with the Plaza screen, in that frame.
    for (UiStyle look : { UiStyle::Current, UiStyle::AlolaEdge, UiStyle::Honeycomb })
    {
        UI::Record::BlockForTest().hostFlags = UI::Record::HostDraws | UI::Record::HostSlices;
        Settings st = GetSettings();
        st.uiStyle = look; st.menuMotion = 2;
        SetSettings(st);
        s_session = true;
        ResetSession();
        Invited p;
        const auto draws = [&](const char *what) {
            CHECK(p.PlazaDrawn());
            std::string all;
            for (const UI::Record::Slot &r : UI::Record::BlockForTest().slot) if (r.used != 0) all.append((const char *)r.data, r.used);
            return all.find(what) != std::string::npos;
        };
        const char *const key = look == UiStyle::Current ? "button_key_46" : "button_Y_32";
        const auto page = [&](bool keys) {
            return draws("Festival Plaza") && draws("Link Trade") && draws(key) == keys && draws("button_L_32") == keys
                && draws("button_select") == keys && draws("Leave the Plaza") == keys;
        };
        p.Frames("FieldRo", 40);
        CHECK(page(true));
        p.invite = "Kai l\xE4""dt dich zu einem Linktausch ein!";
        for (int i = 0; i < 90; i++) { p.Frames("FieldRo", 1); CHECK(p.Now() == Card::None && page(false)); }
        // Its text unread for a frame: nothing changes.
        s_readableEnd = 16; p.Frames("FieldRo", 1); s_readableEnd = sizeof(s_texts);
        CHECK(page(false));
        p.Frames("FieldRo", 1);
        CHECK(page(false));
        p.invite.clear();
        p.Frames("FieldRo", 1);
        CHECK(page(true));
        // Another scene comes over it (Y was pressed): no page.
        p.invite = "Kai l\xE4""dt dich zu einem Linktausch ein!";
        p.Frames("FieldRo", 30);
        CHECK(page(false));
        p.Frames("Bag", 1);
        CHECK(!p.PlazaDrawn());
        st.uiStyle = UiStyle::Current;
        SetSettings(st);
        UI::Record::BlockForTest().hostFlags = UI::Record::HostDraws;
    }
    // A lobby after Kai's invite, and Kai asks again a few seconds after it ended (the same words). Kai had backed out: a new
    // invite, shown at once, however the game said it. This player had: the replay, held, but only until it has gone.
    struct Said { const char *block, *a, *b; bool theirs; const char *scene; };
    static const Said said[] = {
        { "Ending communication...", "The battle will end", "communication.", true, "NBR" },
        { "", "The battle will end because", "somebody ended communication.", true, "NBR" },
        { "The battle will end because somebody ended communication.", "", "", true, "TeamSelect" },
        { "Your communication partner has ended the trade.", "", "", true, "Box" },
        { "Kai chose to quit trading.", "", "", true, "Box" },
        { "Ending communication...", "Which rules do you want?", "", false, "NBR" },
        { "", "", "", false, "NBR" },
    };
    for (const Said &how : said)
        for (int wait = 1; wait <= 20; wait += 3)       // seconds until Kai asks again
        {
            s_session = true;
            ResetSession();
            const std::string words = std::string(how.scene) == "Box" ? kai : kaiBattle;
            Invited p;
            p.Frames("FieldRo", 40);
            p.invite = words;
            p.Frames("FieldRo", 60);
            CHECK(p.Now() == Card::Invite);
            p.invite.clear();
            p.Frames(how.scene, 600);
            p.words[0] = how.block; p.words[1] = how.a; p.words[2] = how.b;
            if (std::string(how.scene) == "Box") OnlineFlowNoteBoxNotice();
            p.Frames(how.scene, 90);
            for (std::string &w : p.words) w.clear();
            p.Frames(how.scene, 30);
            p.Frames("FieldRo", 62 * wait);
            p.invite = words;
            p.Frames("FieldRo", 5);
            CHECK(p.Now() == (how.theirs ? Card::Invite : Card::None));
            if (how.theirs) continue;
            p.Frames("FieldRo", 60);
            CHECK(p.Now() == Card::None && p.PlazaDrawn());
            // A frame or half a second unread, or the Bag over it, isn't gone.
            p.invite.clear(); p.Frames("FieldRo", 30); p.Frames("Bag", 200); p.Frames("FieldRo", 30);
            p.invite = words; p.Frames("FieldRo", 5);
            CHECK(p.Now() == Card::None);
            // Gone for longer: the next one is new.
            p.invite.clear(); p.Frames("FieldRo", 140);
            p.invite = words; p.Frames("FieldRo", 5);
            CHECK(p.Now() == Card::Invite);
            // And the link that comes of it counts for itself.
            p.invite.clear(); p.Frames(how.scene, 300);
            p.Frames("FieldRo", 120);
            p.invite = words; p.Frames("FieldRo", 5);
            CHECK(p.Now() == Card::None);
        }
    // An invite worded as the reader doesn't know: no card; the Plaza card stays all the while; one line in the log after a
    // second, saying which texts were there and the scene, no names and no text.
    {
        s_session = true;
        ResetSession();
        Invited p;
        p.Frames("FieldRo", 40);
        (void)OnlinePlazaTakeLog();
        p.invite = "Kai wants to play with you!";
        p.Frames("FieldRo", 30);
        CHECK(p.Now() == Card::None && p.PlazaDrawn() && OnlinePlazaTakeLog().empty());
        p.Frames("FieldRo", 40);
        const std::string log = OnlinePlazaTakeLog();
        CHECK(log.find("no card") != std::string::npos && log.find("scene FieldRo") != std::string::npos
              && log.find("invite") != std::string::npos && log.find("Plaza card kept") != std::string::npos);
        CHECK(log.find("Kai") == std::string::npos && log.find("play") == std::string::npos);
        p.Frames("FieldRo", 120);
        CHECK(OnlinePlazaTakeLog().empty() && p.PlazaDrawn());     // once
        // A shown invite card: nothing logged.
        p.invite.clear();
        p.Frames("FieldRo", 30);
        p.invite = kaiBattle;
        p.Frames("FieldRo", 120);
        CHECK(p.Now() == Card::Invite && OnlinePlazaTakeLog().empty());
    }
    s_session = false;
    ResetSession();
}

int main()
{
    for (int hidden = 0; hidden < 2; hidden++)
    {
        Page g;
        g.rowsHidden = hidden != 0;
        s_session = true;
        ResetSession();
        CHECK(!g.Play(60).noGuests);                    // the Plaza, no list
        g.up = true;
        CHECK(!g.Play(5).noGuests);                     // just opened: the names may still come
        OnlineNativeText t = g.Play(30);
        CHECK(t.noGuests && t.guests.empty());
        CHECK(BuildNativePrompt(t, "JoinFestaPlayerListSelect", OnlineMode::Trade).card.emptyList);
        std::string status;
        CHECK(OnlinePlazaCommand("status", status) && status.find("guest page empty") != std::string::npos);
        // A guest arrives, first still fading in.
        g.name[0] = "Kai"; g.alpha = 90;
        t = g.Play(3);
        CHECK(!t.noGuests && t.guests.empty());
        g.alpha = 255;
        t = g.Play(2);
        CHECK(!t.noGuests && t.guests.size() == 1 && t.guests[0].text == "Kai" && t.guests[0].x == -102.f && t.guests[0].y == 60.f);
        CHECK(BuildNativePrompt(t, "", OnlineMode::Trade).card.choices == std::vector<std::string>{ "Kai" });
        g.name[1] = "Mo";
        CHECK(g.Play(2).guests.size() == 2);
        // All eight, then nobody again.
        for (int i = 0; i < 8; i++) g.name[i] = "Guest" + std::to_string(i);
        CHECK(g.Play(30).guests.size() == 8 && !g.Play(1).noGuests);
        for (std::string &n : g.name) n.clear();
        CHECK(!g.Play(5).noGuests);
        CHECK(g.Play(30).noGuests);
        // The page closed, or still loaded and hidden: not the list.
        g.rootShown = false;
        CHECK(!g.Play(15).noGuests);
        g.rootShown = true;
        CHECK(!g.Play(5).noGuests && g.Play(30).noGuests);
        g.up = false;
        CHECK(!g.Play(15).noGuests);
        // Outside the Plaza nothing is read.
        g.up = true; s_session = false; ResetSession();
        CHECK(!g.Play(60).noGuests);
    }
    // GTS and Wonder Trade on the way to the Internet (scene Connection, device 25 Dec): "Connecting. Please stand by..." in the
    // message window is no wait for a partner, so no card of ours ("Waiting for your partner", "Connected" ticked). The same line in
    // a link's lobby is the wait card as before: no tick without a partner, "Connected to Kai" once the lobby names Kai.
    {
        UI::Record::Init();
        UI::Record::BlockForTest().hostFlags = UI::Record::HostDraws;
        s_session = true;
        ResetSession();
        Pane holder, line, info, simple, name;
        const auto put = [](Pane &box, u32 at, const std::string &text) {
            u16 *t = reinterpret_cast<u16 *>(s_texts + at);
            std::memset(t, 0, 2 * (text.size() + 1));
            for (size_t k = 0; k < text.size(); k++) t[k] = (u8)text[k];
            std::memcpy(box.raw + 0xA4, &at, 4);
        };
        const auto play = [&](const std::string &scene, bool partner, int frames) {
            for (int i = 0; i < frames; i++)
            {
                holder.Set("Null_Pos", nullptr, true, 255);
                line.Set("TextBox_2", &holder, true, 255);
                put(line, 5000, "Connecting. Please stand by...");
                OnlinePanesVisit(line.raw, "TextBox_2", "Null_Pos", "");
                if (partner)
                {
                    info.Set("PlayerInfoSimple", nullptr, true, 255);
                    simple.Set("PlayerSimple_00", &info, true, 255);
                    name.Set("TextBox_00", &simple, true, 255);
                    put(name, 6000, "Kai");
                    OnlinePanesVisit(name.raw, "TextBox_00", "PlayerSimple_00", "PlayerInfoSimple");
                }
                OnlinePlazaUpdate(scene, 0);
            }
        };
        play("Connection", false, 20);
        CHECK(!OnlinePlazaShown() && s_now.card == Card::None);
        play("NBR", false, 20);
        CHECK(OnlinePlazaShown() && s_now.card == Card::Wait && s_now.wait.kind == WaitKind::Waiting && s_now.wait.partner.empty());
        const OnlineSteps nobody = OnlineWaitSteps(s_now.wait);
        CHECK(nobody.steps.size() == 1 && nobody.steps[0].state == OnlineStep::Busy);
        play("Connection", false, 20);
        CHECK(!OnlinePlazaShown() && s_now.card == Card::None);
        play("NBR", true, 20);
        CHECK(OnlinePlazaShown() && s_now.card == Card::Wait && s_now.wait.partner == "Kai");
        const OnlineSteps kai = OnlineWaitSteps(s_now.wait);
        CHECK(kai.steps.size() == 2 && kai.steps[0].state == OnlineStep::Done && kai.steps[0].text == "Connected to Kai"
              && kai.steps[1].text == "Waiting for Kai");
        s_session = false;
        ResetSession();
    }
    NoticeRead();
    Invites();
    std::printf("plaza_guest_page_test: %d checks, %d failed\n", s_checks, s_failures);
    return s_failures != 0;
}
