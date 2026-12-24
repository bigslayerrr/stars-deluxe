// "(L+R shows it)" by tap. The real screens draw their lines, Record finds them, Screens/PanelHint.cpp
// runs whole. Made-up names, no game data.
#include "taps_host.hpp"

#include "AutoPanel.hpp"
#include "Screens/BagStyled.hpp"
#include "Screens/BoxesGrid.hpp"
#include "Screens/BoxesStyled.hpp"
#include "Screens/PartyMenu.hpp"
#include "Screens/PartyStyled.hpp"
#include "Screens/VideoStyled.hpp"
#include "UI/Layer.hpp"

#include <cstdlib>
#include <functional>

using namespace OneScreen;
static u32 s_hand = 0;
namespace OneScreen
{
    void CyclePanelMode(void) { s_mode = s_mode == PanelMode::Off ? PanelMode::Panel : s_mode == PanelMode::Panel ? PanelMode::Full : PanelMode::Off; }
    void AutoPanelManualOverride(void) { s_hand++; }
}
#include "../Sources/Screens/PanelHint.cpp"

static UI::Layer s_layer;
static std::function<void(UI::Canvas &)> s_draw;
static std::function<bool(int, int)> s_own;     // whether the screen itself answers a tap there
static std::vector<UI::Theme::PromptHit> s_hints;
static std::vector<UI::Theme::RowHit> s_rows;
static bool s_up = true, s_allowed = true;
static std::vector<std::string> s_log;
static void Draw(void)
{
    s_layer.Setup(SurfaceFromScreen(CTRPluginFramework::Screen()), UI::Rect{ 0, 0, 400, 240 }, 0, nullptr, 0);
    UI::Canvas canvas = s_layer.Begin();
    CHECK(canvas.Recording());
    s_hints.clear(); s_rows.clear();
    UI::Theme::CapturePrompts(&s_hints); UI::Theme::CaptureRows(&s_rows);
    s_draw(canvas);
    UI::Theme::CapturePrompts(nullptr); UI::Theme::CaptureRows(nullptr);
}
static void Play(int n)
{
    for (int i = 0; i < n; i++)
    {
        s_stubMs += 17;
        if (s_up) s_layer.Present(SurfaceFromScreen(CTRPluginFramework::Screen()));
        PanelHintUpdate(s_allowed, s_log);
    }
}
static u32 Tap(float x, float y) { const u32 was = s_hand; s_fx = x; s_fy = y; s_finger = true; Play(3); s_finger = false; Play(5); return s_hand - was; }
static UI::Rect Where(void) { UI::Rect r{ 0, 0, 0, 0 }; return UI::Record::PanelLine(UI::Theme::FormatPromptText("L+R"), r) ? r : UI::Rect{ 0, 0, 0, 0 }; }

// The screen with the line, and the same without one.
static void Page(const char *what, const std::function<void(UI::Canvas &)> &with, const std::function<void(UI::Canvas &)> &without)
{
    const std::string where = s_where;
    s_where += std::string(", ") + what;
    s_mode = PanelMode::Off; s_up = true; s_allowed = true;
    s_draw = without; Draw(); Play(40);
    CHECK(!PanelHintTakesTaps() && s_hiddenBy == 0);
    s_draw = with; Draw(); Play(3);
    const UI::Rect r = Where();
    CHECK(PanelHintTakesTaps() && s_hiddenBy == 1u << 26 && r.w >= 72 && r.w < 385 && r.h >= 22 && r.h < 48 && r.y > -6 && r.Bottom() < 256);
    if (std::getenv("SHOW")) std::printf("%s: %d,%d %dx%d\n", s_where.c_str(), (int)r.x, (int)r.y, (int)r.w, (int)r.h);
    // One tap, one answer: nothing of the screen's own is there.
    Btn hint;
    int own = 0;
    for (int y = r.y; y < r.Bottom(); y++)
        for (int x = r.x; x < r.Right(); x++)
            own += UI::Theme::HitPrompt(s_hints, x, y, hint) || UI::Theme::HitRow(s_rows, x, y) >= 0 || (s_own && s_own(x, y));
    CHECK(own == 0);
    if (std::getenv("SHOW")) for (const auto &h : s_rows) std::printf("  row %d,%d %dx%d\n", (int)h.r.x, (int)h.r.y, (int)h.r.w, (int)h.r.h);
    const float x = (float)r.x + (float)r.w / 2.f, y = (float)r.y + (float)r.h / 2.f;
    CHECK(Tap(x, y) == 0);                                          // it has only just come up
    Play(30);
    CHECK(Tap(x, (float)r.Bottom() + 3.f) == 0 && Tap(x, (float)r.y - 4.f) == 0);
    s_allowed = false; CHECK(Tap(x, y) == 0 && !PanelHintTakesTaps()); s_allowed = true; Play(60);
    HostFlags(UI::Record::HostDraws | UI::Record::HostSlices); CHECK(Tap(x, y) == 0); HostFlags(Touching); Play(60);
    // A double tap: one step, and the game doesn't get the second one on the window that has just come up.
    CHECK(Tap(x, y) == 1 && s_mode == PanelMode::Panel && !PanelHintTakesTaps() && s_hiddenBy == 1u << 26);
    CHECK(Tap(x, y) == 0 && s_mode == PanelMode::Panel);
    Play(30); CHECK(s_hiddenBy == 0);
    // Shown no more, though nobody hid the layer.
    s_mode = PanelMode::Off; Play(60); CHECK(PanelHintTakesTaps());
    s_up = false; Play(12); CHECK(!PanelHintTakesTaps() && Tap(x, y) == 0); s_up = true;
    s_layer.Hide(); Play(40);
    s_where = where;
}

int main()
{
    UI::Record::Init();
    HostFlags(Touching);
    s_stubBusy = false;
    s_stubMs = 100000;
    for (int family = 0; family < 4; family++)
        for (int look = 0; look < 3; look++)
        {
            Settings st = GetSettings(); st.glyphs = (GlyphFamily)family; SetSettings(st);
            Look(look, 0);
            s_where += ", buttons " + std::to_string(family);
            const PartyLook own = look == 0 ? PartyLook::Current : look == 1 ? PartyLook::Edge : PartyLook::Honeycomb;

            PartyView party;
            party.look = own;
            for (int i = 0; i < 3; i++) { PartyMonView m; m.species = (u16)(25 + i); m.name = "Friend"; m.level = 20; m.hp = 30; m.maxHp = 40; party.mons.push_back(m); }
            const auto draw = [look](UI::Canvas &c, const PartyView &v) { if (look) DrawPartyStyled(c, v, PartyClock()); else DrawParty(c, v); };
            PartyView ask = party, plain = party, note = party;
            ask.page = plain.page = PartyPage::Ask;
            ask.ask.choices = plain.ask.choices = { PartyChoice{ "Yes" }, PartyChoice{ "No" } };
            ask.ask.title = "The game asks about the Rare Candy:\nYes or No? (L+R shows it)";
            plain.ask.title = "Give the Rare Candy?";
            s_own = nullptr;
            Page("Party question", [&](UI::Canvas &c) { draw(c, ask); }, [&](UI::Canvas &c) { draw(c, plain); });
            note.note = "Finish on the bottom screen (L+R)";
            s_own = [&](int x, int y) { for (int i = 0; i < 3; i++) { const UI::Rect c = look ? PartyStyledRowRect(own, i) : PartyCardRect(i); if (x >= c.x && x < c.Right() && y >= c.y && y < c.Bottom()) return true; } return false; };
            Page("Party note", [&](UI::Canvas &c) { draw(c, note); }, [&](UI::Canvas &c) { draw(c, party); });

            BoxesView pc, busy;
            pc.look = busy.look = own;
            busy.mode = BoxMode::Unknown; busy.waiting = true;
            const auto boxes = [look](UI::Canvas &c, const BoxesView &v) { if (look) DrawBoxesStyled(c, v, BoxesClock(), nullptr); else DrawBoxes(c, v, nullptr); };
            s_own = [&](int x, int y) { return (look ? BoxesStyledHitTest(busy, x, y) : BoxesHitTest(busy, x, y)).kind != BoxesHit::None; };
            Page("PC", [&](UI::Canvas &c) { boxes(c, busy); }, [&](UI::Canvas &c) { boxes(c, pc); });

            BagView bag, failed;
            bag.look = failed.look = own;
            bag.items = failed.items = { BagItem() };
            failed.status = "Didn't work: use the bottom screen (L+R)";
            failed.say = "That didn't work: use the bottom screen (L+R)";
            const auto items = [look](UI::Canvas &c, const BagView &v) { if (look) DrawBagStyled(c, v, BagClock()); else DrawBag(c, v); };
            s_own = [&](int x, int y) { return (look ? BagStyledHitTest(failed, x, y) : BagHitTest(x, y, failed.mode, 0, 0)).kind != BagHit::None; };
            Page("Bag", [&](UI::Canvas &c) { items(c, failed); }, [&](UI::Canvas &c) { items(c, bag); });

            s_own = nullptr;
            if (look == 0) continue;
            Screens::VideoView slim, empty;
            empty.state = VideoState::Empty; slim.state = VideoState::Other;
            Page("Battle Video", [&](UI::Canvas &c) { Screens::DrawVideo(c, slim, look == 2, Screens::VideoClock()); },
                 [&](UI::Canvas &c) { Screens::DrawVideo(c, empty, look == 2, Screens::VideoClock()); });
        }
    std::printf("panel_hint_test: %d checks, %d failed\n", s_checks, s_failures);
    return s_failures != 0;
}
