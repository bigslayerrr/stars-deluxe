// The real Screens/RotomPrompt.cpp in Alola Edge and Honeycomb, against a small stand-in for the memory
// it reads: Rotom wants to talk, asks, gets an answer, replies, and runs a Roto Loto. What is on the screen, what a key
// and a tap start, how long a reply stays, that nothing is drawn again at rest, and that the looks swap cleanly.
#include <cstring>
#include <map>
#include <set>

#include "Actions.hpp"
#include "AutoPanel.hpp"
#include "Buttons.hpp"
#include "Cursor.hpp"
#include "Panel.hpp"
#include "Scene.hpp"
#include "Screens/Dialogue.hpp"
#include "Screens/Map.hpp"
#include "Screens/Notice.hpp"
#include "Screens/RotomPrompt.hpp"
#include "Screens/RotomStyled.hpp"
#include "Screens/SubScreens.hpp"
#include "Settings.hpp"
#include "UI/Assets.hpp"
#include "UI/Design.hpp"
#include "UI/Device.hpp"
#include "UI/GameAssets.hpp"
#include "UI/Layer.hpp"
#include "UI/PokeIcons.hpp"
#include "UI/Record.hpp"
#include "UI/ScreenBuffer.hpp"
#include "UI/Theme.hpp"
#include "Widescreen.hpp"

static int checks = 0, failures = 0;
#define CHECK(cond) do { checks++; if (!(cond)) { failures++; if (failures < 25) std::printf("FAIL %d: %s\n", __LINE__, #cond); } } while (0)

u64 g_hostMs = 5000;
u32 g_hostPressed = 0;
bool (*CTRPluginFramework::OSD::s_draw)(const CTRPluginFramework::Screen &) = nullptr;
static std::map<u32, u8> s_memory;
bool HostRead(u32 address, void *to, u32 size)
{
    for (u32 i = 0; i < size; i++)
    {
        const auto at = s_memory.find(address + i);
        if (at == s_memory.end()) return false;
        ((u8 *)to)[i] = at->second;
    }
    return true;
}
static void Put(u32 address, u32 value, u32 size = 4) { for (u32 i = 0; i < size; i++) s_memory[address + i] = (u8)(value >> (8 * i)); }

static u8 s_pixels[400 * 240 * 3];
static std::vector<std::string> s_started;      // the actions, by name
static int s_running = 0;
static OneScreen::PanelMode s_panel = OneScreen::PanelMode::Off;
static bool s_touching = false;
static float s_touchX = 0.f, s_touchY = 0.f;

namespace OneScreen
{
#include "rotom_art.inc"
    void OtherRotom(UI::Canvas &canvas) { DrawRotomDexArt(canvas, 0.f, 0.f, 1.f); }
    bool ActionRunning(void) { return s_running > 0; }
    bool ActionStart(const ActionDef &def, u32, std::vector<std::string> &) { s_started.push_back(def.name); s_running = 5; return true; }
    bool AutoPanelEnabled(void) { return false; }
    void AutoPanelManualOverride(void) {}
    void AutoPanelSetEnabled(bool) {}
    void ButtonsSetTalkKey(u32) {}
    u32 CaptureRealPressed(void) { return g_hostPressed; }
    bool CaptureRealTouch(u32 &, u32 &) { return s_touching; }
    void CursorHideTouch(u32, bool) {}
    void TouchToLayer(u32, u32, float &x, float &y) { x = s_touchX; y = s_touchY; }
    void InputCaptureBegin(u32, bool, bool, u32) {}
    void InputCaptureEnd(u32) {}
    u32 InputCaptureRequest(void) { return 0; }
    bool InputModalBlocks(void) { return false; }
    u32 CroModuleOf(u32) { return 0x100000; }
    std::string CroModuleName(u32) { return "FieldMenu"; }
    bool FieldDialogueLines(std::string &, std::string &, std::string &) { return false; }
    PanelMode GetPanelMode(void) { return s_panel; }
    void SetPanelMode(PanelMode mode) { s_panel = mode; }
    std::string PanelStatus(void) { return ""; }
    void MapClose(const char *, std::vector<std::string> &) {}
    bool MapIsOpen(void) { return false; }
    void MapRequestOpen(const char *) {}
    bool NoticeShowing(void) { return false; }
    void ShowNotice(const std::string &, NoticeKind, unsigned) {}
    bool SubScreenUp(void) { return false; }
    bool UiInitFont(void) { return true; }
    UI::Surface SurfaceFromScreen(const CTRPluginFramework::Screen &) { return UI::Surface{ s_pixels, 3, 400 * 3, UI::PixelFormat::BGR8, 400, 240 }; }
    namespace Lang
    {
        const char *Get(const char *, const char *english) { return english; }
        std::string Code(void) { return "en"; }     // PartyStyled groups numbers for it (Lang::Thousands)
        std::string Fill(std::string text, std::initializer_list<std::pair<const char *, std::string>>) { return text; }
    }
    namespace UI
    {
        void RequestAssets(void) {}
        namespace Icons
        {
            void Lock(void) {}
            void Unlock(void) {}
            const PokeIcon *Find(u16) { return nullptr; }
            u16 Index(u16, u8, u8, bool) { return 0; }
        }
    }
}
using namespace OneScreen;

// --- The game ---
static constexpr u32 Manager = 0x1000, Slots = 0x2000, Applet = 0x3000, Name = 0x4000, Msg = 0x5000, Header = 0x5100, Section = 0x20000,
                     Part = 0x7000, Save = 0x7100, Module = 0x100000, Table = Module + 0x164DC;
static u32 s_end = 0;
static void Line(u32 line, const std::string &text)
{
    u16 key = (u16)(0x2983 * (line + 3));
    Put(Section + 4 + line * 8, s_end);
    Put(Section + 4 + line * 8 + 4, (u32)text.size() + 1, 2);
    for (size_t i = 0; i <= text.size(); i++)
    {
        Put(Section + s_end, (u16)((i < text.size() ? (u8)text[i] : 0) ^ key), 2);
        key = (u16)((key << 3) | (key >> 13));
        s_end += 2;
    }
    Put(Section, s_end);
}
static const std::string Question = "Bzzt, listen, this one is a really long story! Yesterday I dreamt that we sailed around all four islands in a boat made of malasadas, and wherever we stopped, the trainers there wanted to battle with us for a bite of it. In the end the boat was gone, we were sitting on the beach, and I was still hungry. What do you think that means?";
static const std::string Reply = "That is what I thought too! Next time we take a bigger boat, and we don't stop anywhere until the sun goes down. I will keep a list of everything we need, and you carry the Bag, because I don't have a back to carry it on. And if somebody asks, we never had a boat at all.";
static void Game(void)
{
    for (u32 i = 0; i < 0x200; i++) { Put(Applet + i, 0, 1); Put(Name + i, 0, 1); Put(Msg + i, 0, 1); Put(Part + i, 0, 1); }
    for (u32 i = 0; i < 0x40; i++) Put(Slots + i, 0, 1);
    Put(Manager, Slots); Put(Slots, Applet);
    Put(Applet, Module + 0x18284);
    Put(Applet + 0xA0, Name); Put(Applet + 0xC4, Msg); Put(Applet + 0xE8, Part);
    Put(Name, 0x64F460); Put(Name + 0x40, 'H', 2); Put(Name + 0x42, 'e', 2); Put(Name + 0x44, 'x', 2);
    Put(Msg, 0x64B104); Put(Msg + 8, 1, 1); Put(Msg + 0x14, Header); Put(Msg + 0x18, Section);
    Put(Header, 0); Put(Header + 2, 1488, 2);
    Put(Part + 4, Save); Put(Save, 0x64F510);
    for (u32 i = 0; i < 16; i++) Put(Table + i, 0, 1);
    const u16 words[8] = { 961, 962, 963, 964, 965, 0, 0xFFFF, 0xFFFF };
    for (u32 i = 0; i < 8; i++) Put(Table + 2 * i, words[i], 2);
    s_end = 4 + 1488 * 8;
    for (u32 i = 0; i < s_end; i++) Put(Section + i, 0, 1);
    Line(961, Question); Line(962, "Tell me more about it"); Line(963, "Not now"); Line(964, Reply); Line(965, "Bzzt!");
    Line(1470, "Bzzt! It is time to turn the wheel!"); Line(1469, "What a fine one!"); Line(1400, "Your Pokemon grow a little faster for a while.");
    for (u32 i = 0; i < 11; i++) for (u32 k = 0; k < 8; k += 2) Put(Module + 0x1645C + 8 * i + k, 1400, 2);
}
static void Ready(bool on) { Put(Applet + 0xF0, on ? 0x5C : 0); }
static void Chat(int answers) { Put(Applet + 0xF8, answers > 0 ? Table : 0); Put(Applet + 0xC8, (u32)std::max(0, answers)); }
static void Loto(u32 state) { Put(Applet + 0x100, state); Put(Applet + 0x104, Module + 0x1645C + 8); }

static std::vector<std::string> s_log;
static void Tick(void)
{
    g_hostMs += 33;
    if (s_running > 0) s_running--;
    RotomPromptUpdate(Manager, SceneField, 0, s_log);
    s_log.clear();
    CTRPluginFramework::OSD::s_draw(CTRPluginFramework::Screen());
}
static void Run(int frames) { while (frames-- > 0) Tick(); }
static void Press(u32 key) { g_hostPressed = key; Tick(); g_hostPressed = 0; }
static void Tap(float x, float y) { s_touchX = (x - 60.f) / 4.5f; s_touchY = y / 4.5f; s_touching = true; Tick(); s_touching = false; Tick(); }

// What the host shows, all layers that are up.
struct Shown { std::string all; std::set<std::string> slices; u32 seq = 0; int layers = 0; };
static Shown Screen(void)
{
    Shown out;
    for (const UI::Record::Slot &s : UI::Record::BlockForTest().slot)
    {
        out.seq += s.seq;
        out.layers += s.used > 0;
        for (u32 at = 0; at + 4 <= s.used;)
        {
            const u8 *d = s.data + at;
            if (d[1] == 0) break;
            if (d[0] == UI::Record::OpText2) out.all += std::string((const char *)d + 24, d[3]) + " ";
            else if (d[0] == UI::Record::OpText) out.all += std::string((const char *)d + 20, d[3]) + " ";
            else if (d[0] == UI::Record::OpSlice) out.slices.insert(std::string((const char *)d + 20, d[3]));
            at += d[1] * 4u;
        }
    }
    return out;
}
static bool Has(const Shown &s, const std::string &part) { return s.all.find(part) != std::string::npos; }
static bool Slice(const Shown &s, const std::string &part)
{
    for (const std::string &n : s.slices) if (n.find(part) != std::string::npos) return true;
    return false;
}

static void Look(int style, int motion = 0)
{
    Settings s = GetSettings();
    s.uiStyle = style == 0 ? UiStyle::Current : style == 1 ? UiStyle::AlolaEdge : UiStyle::Honeycomb;
    s.menuMotion = (u8)motion;
    s.reducedMotion = motion != 0;
    s.rotomStyle = 1;
    SetSettings(s);
}
static void Quiet(void)
{
    Ready(false); Chat(0); Loto(0);
    Run(900);
    CHECK(Screen().layers == 0);
    s_started.clear();
}

static void Plate(int style)
{
    Look(style);
    Quiet();
    Ready(true);
    Run(5);
    CHECK(Has(Screen(), "Rotom wants to talk") && Has(Screen(), "D-pad") && Slice(Screen(), "bl_talk_money"));
    const u32 seq = Screen().seq;
    Run(200);
    CHECK(Screen().seq == seq);                 // still
    const UI::Rect big = Screens::RotomPlateRect(false, style == 2);
    Tap(big.x * 4.5f + 60.f - 90.f, 80.f); CHECK(s_started.empty());
    Run(110);
    CHECK(!Has(Screen(), "wants") && Has(Screen(), "Rotom") && Has(Screen(), "D-pad"));
    Tap(big.x * 4.5f + 80.f, 80.f); CHECK(s_started.empty());       // the long plate has gone from there
    s_panel = PanelMode::Full;
    Run(2); CHECK(Screen().layers == 0);
    s_panel = PanelMode::Off;
    Run(2); CHECK(Screen().layers == 1);
    Tap(1800.f, 80.f);
    CHECK(s_started == std::vector<std::string>{ "rotom-talk" });
    Quiet();
    Ready(true);
    Run(5);
    Press(KEY_DUP);
    CHECK(s_started == std::vector<std::string>{ "rotom-talk" });
}

static int s_replyFrames[3] = {};
static void Chatting(int style, bool tap)
{
    Look(style);
    Quiet();
    Chat(2);
    Run(400);
    Shown s = Screen();
    CHECK(Has(s, "Not now") && Has(s, "Tell me more about it"));
    if (style != 0)
    {
        CHECK(Has(s, Question));                // to its last word
        CHECK(Slice(s, "bl_talk_box") && Slice(s, "bl_talk_list_2") && !Slice(s, "bl_talk_next") && s.layers == 2);
    }
    if (tap)
    {
        Screens::ChoiceView list;
        list.labels = { "Tell me more about it", "Not now" };
        const Screens::ChoiceRows rows = Screens::ChoiceRowsFor(list, style == 2);
        Tap(rows.x * 4.5f + 160.f, (rows.y + 0.4f * rows.pitch) * 4.5f);
    }
    else { Press(KEY_DDOWN); Run(2); Press(KEY_DUP); Run(2); Press(KEY_A); }
    CHECK(s_started == std::vector<std::string>{ "rotom-answer-1" });
    s_started.clear();
    Run(3);
    if (tap) Tap(1500.f, 660.f);
    Press(KEY_A);
    CHECK(s_started.empty());                   // on its way: not again
    Chat(0);
    Tick();
    int frames = 0;
    const u64 from = g_hostMs;
    while (frames < 2000 && Screen().layers > 0)
    {
        if (frames == 280 && style != 0) CHECK(Has(Screen(), Reply) && !Slice(Screen(), "bl_talk_next") && Screen().layers == 1);
        Tick();
        frames++;
    }
    s_replyFrames[style] = frames;
    CHECK(frames >= 299);
    if (style == 0) CHECK(frames <= 301);
    else CHECK(g_hostMs - from + 40 >= Screens::RotomReplyMs(Reply) && g_hostMs - from <= std::max<u64>(301 * 33, Screens::RotomReplyMs(Reply) + 80));
}

static void Wheel(int style)
{
    Look(style);
    Quiet();
    Loto(3);
    Run(200);
    CHECK(Has(Screen(), "time to turn the wheel!") && Slice(Screen(), "bl_talk_next") && !Slice(Screen(), "chip_46"));
    Press(KEY_A);
    CHECK(s_started == std::vector<std::string>{ "rotom-loto-next" });
    Run(3);
    CHECK(!Slice(Screen(), "bl_talk_next"));    // busy
    s_started.clear();
    Loto(5);
    Run(100);
    CHECK(Has(Screen(), "The reel is spinning!") && Has(Screen(), "Stop the reel") && !Slice(Screen(), "bl_talk_next"));
    Tap(300.f, 400.f); CHECK(s_started.empty());
    Tap(900.f, 950.f); CHECK(s_started == std::vector<std::string>{ "rotom-loto-stop" });
    s_started.clear();
    Loto(8);
    Run(60);
    CHECK(!Slice(Screen(), "bl_talk_next") && !Has(Screen(), "Stop the reel"));
    CHECK(Slice(Screen(), "bl_talk_box") && Has(Screen(), "The reel is spinning!"));        // the box stays, with its line
    Press(KEY_A); CHECK(s_started.empty());
    // Nothing said before: no box, and no Rotom beside where it would be. The next line brings both.
    Quiet();
    Loto(8);
    Run(60);
    CHECK(Screen().layers == 0);
    Loto(9);
    Run(200);
    CHECK(Has(Screen(), "grow a little faster") && Slice(Screen(), "bl_talk_next"));
}

static void AtRest(int style)
{
    Look(style, 2);                             // Menu Motion off
    Quiet();
    Chat(2);
    Run(5);
    CHECK(Has(Screen(), Question));             // all of it at once
    const u32 seq = Screen().seq;
    Run(300);
    CHECK(Screen().seq == seq);
    Look(style, 1);
    Quiet();
    Loto(3);
    Run(400);                                   // reduced: a blink now and then, and that is all
    const u32 calm = Screen().seq;
    Run(100);
    CHECK(Screen().seq - calm <= 4);
}

static void Swap(void)
{
    Look(1);
    Quiet();
    Chat(2);
    Run(300);
    for (int style : { 0, 2, 0, 1 })
    {
        Look(style);
        Run(200);
        const Shown s = Screen();
        CHECK(Has(s, "Not now") && (style == 0 ? s.slices.empty() && s.layers == 1 : s.layers == 2 && Has(s, Question)));
        CHECK(s.all.find("Not now") == s.all.rfind("Not now"));
        if (style == 2) CHECK(Slice(s, "hc_bl_talk_box")); else CHECK(!Slice(s, "hc_"));
    }
    Look(0);
    Quiet();
    Ready(true);
    Run(5);
    CHECK(Has(Screen(), "Rotom wants") && Screen().slices.empty() && Screen().layers == 1);
    Quiet();
}

int main(void)
{
    UI::Record::Init();
    UI::Record::BlockForTest().hostFlags = UI::Record::HostDraws | UI::Record::HostSlices | UI::Record::HostTouchSpansPicture | UI::Record::HostAspectFlag;
    UI::ScreenBuffer::Init();
    UI::Design::SetPictureAspect(16.f / 9.f);
    Game();
    StartRotomPrompt();
    RotomPromptCommand("badgetaps on", Manager, s_log);
    CHECK(CTRPluginFramework::OSD::s_draw != nullptr);
    for (int style = 1; style < 3; style++)
    {
        Plate(style);
        Chatting(style, true);
        Chatting(style, false);
        Wheel(style);
        AtRest(style);
    }
    Chatting(0, false);
    Swap();
    std::printf("  a reply of %d letters stays %d frames in Current, %d in Edge, %d in Honeycomb\n", (int)Reply.size(), s_replyFrames[0], s_replyFrames[1], s_replyFrames[2]);
    std::printf("rotom_field_test: %d checks, %d failed\n", checks, failures);
    return failures ? 1 : 0;
}
