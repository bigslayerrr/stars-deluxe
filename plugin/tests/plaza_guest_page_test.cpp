// The Plaza's guest list as read from the game's layout (Screens/OnlinePlaza.cpp, the part only the 3DS builds), with names on
// it and with nobody in it. The layout is played by the test: a page, its rows Parts_18..25, in each "Main" with a name.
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
#include "UI/SplitLayer.hpp"
#include "UI/Theme.hpp"
#include "Widescreen.hpp"

// What the stubs leave out.
namespace CTRPluginFramework
{
    struct GameProcess : Process { static bool CheckAddress(u32, u32) { return true; } };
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

// A text box holds its text's address in 32 bits, which a PC's pointers don't fit: here it is a place in this, and the Makefile's copy
// of the source reads it through AtText.
alignas(8) static u8 s_texts[8192];
static const void *AtText(u32 at) { return s_texts + at; }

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
    const char *SubScreenDrawn(void) { return nullptr; }
    bool FieldDialogueLines(std::string &, std::string &, std::string &) { return false; }
    void InputCaptureBegin(u32, bool, bool, u32) {}
    void InputCaptureEnd(u32) {}
    u32 CaptureRealPressed(void) { return 0; }
    bool CaptureRealTouch(u32 &, u32 &) { return false; }
    void CursorHideTouch(u32, bool) {}
    void TouchToLayer(u32, u32, float &x, float &y) { x = y = 0.f; }
    void ButtonsPress(u32, u32) {}
    UI::Surface SurfaceFromScreen(const CTRPluginFramework::Screen &) { return UI::Surface(); }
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
    std::printf("plaza_guest_page_test: %d checks, %d failed\n", s_checks, s_failures);
    return s_failures != 0;
}
