#include "Screens/XMenu.hpp"
#include "Screens/FestivalPlaza.hpp"
#include "UI/Design.hpp"
#include <cmath>
#include "UI/Record.hpp"
#include "UI/Entrance.hpp"

#include <CTRPluginFramework.hpp>

#include "Actions.hpp"
#include "AutoPanel.hpp"
#include "Buttons.hpp"
#include "Framebuffer.hpp"
#include "PerfGate.hpp"
#include "Panel.hpp"
#include "Scene.hpp"
#include "Widescreen.hpp"
#include "QuickSave.hpp"
#include "Screens/PartyScreen.hpp"
#include "Screens/Pokedex.hpp"
#include "Screens/Bag.hpp"
#include "Screens/Map.hpp"
#include "Screens/XMenuGrid.hpp"
#include "Screens/XMenuStyled.hpp"
#include "Cursor.hpp"
#include "UI/Assets.hpp"
#include "UI/Device.hpp"
#include "UI/ScreenBuffer.hpp"
#include "UI/Layer.hpp"
#include "UI/StyleD.hpp"
#include "UI/Theme.hpp"
#include "Settings.hpp"

namespace OneScreen
{
    using namespace CTRPluginFramework;

    // Keys the native menu takes from the game while it shows. B, X and Y
    // stay with the game (close / close / save dialog), so the game's own
    // menu logic handles them exactly as without the plugin.
    static const u32 MoveUp    = Key::DPadUp | Key::CPadUp;
    static const u32 MoveDown  = Key::DPadDown | Key::CPadDown;
    static const u32 MoveLeft  = Key::DPadLeft | Key::CPadLeft;
    static const u32 MoveRight = Key::DPadRight | Key::CPadRight;
    // Y is captured too (Stars Deluxe): the game's own save question exists only on
    // the bottom screen, so Y closes the menu and runs the quick save instead.
    static const u32 CaptureKeys = Key::A | Key::Y | Key::DPadUp | Key::DPadDown | Key::DPadLeft | Key::DPadRight | Key::L | Key::R | Key::Start;

    // Held direction: first repeat after RepeatDelay frames, then every RepeatEvery.
    static const u32 RepeatDelay = 15, RepeatEvery = 5;
    // Field state turned 4: hold the panel off this long while the X menu
    // slides in (the probe sees it ~12 frames after X; coming back from
    // Party it shows ~20 frames after FieldRo).
    static const u32 PendingFrames = 45;
    // After the menu shows, look for the game's cursor this long.
    static const u32 ScanFrames = 60;
    static const u32 ScanStable = 3;
    // The probe drops for a frame or two while the game slides its page in;
    // the menu only counts as gone after this many frames without it.
    static const u32 GoneFrames = 6;

    // --- Shared with the OSD callback (game thread) ---
    static volatile bool s_shown = false;
    bool XMenuShownNow(void) { return s_shown; }
    // Stars Deluxe: drawn from the X press itself, before the game's menu has slid in (~12
    // frames later); input stays with the game until its menu is really up.
    static volatile bool s_early = false;
    static u32 s_earlyUntil = 0, s_prevHeld = 0;
    static int s_earlyFs = -1;
    static const u32 EarlyFrames = 24;
    // The game now and then drops an X press (tester, Mac: the menu drew from the press, then
    // vanished ~0.4 s later with no menu sound). Still free in the field when the early draw
    // runs out: press X once more for the player (s_retryX marks that press as ours).
    static bool s_earlyRetried = false, s_retryX = false;
    // Input during the early draw (Stars Deluxe, speed pass): the menu's keys are taken from the
    // X press on, not ~12 frames later when the game's menu is up. Moves show at once; A or Y is
    // kept (s_buffered: 1 open the cursor's entry, 2 save) and carried out BufferedDelay frames
    // after the game's menu is up. Before, keys pressed in that window went to the game's
    // half-open menu, and an early A was lost. EarlyInput = false: as before.
    static const bool EarlyInput = true;
    static const u32 BufferedDelay = 2;
    static int  s_buffered = 0;
    static bool s_movedEarly = false;   // the player moved the cursor during the early draw
    static volatile int  s_viewCursor = 0;
    static volatile int  s_viewOpening = -1;
    // The Edge / Honeycomb menu's header, under s_layoutLock: the place's name and the money.
    static std::string s_place;
    static volatile u32 s_money = 0;
    static volatile bool s_hasMoney = false;
    static volatile u32  s_viewVersion = 0;     // bumped whenever the view changes
    static volatile bool s_scanWanted = false;
    static volatile int  s_scanPage = -1, s_scanSlot = -1;
    static volatile u32  s_scanCount = 0;
    static const char *const Owner = "xmenu";   // UI::ScreenBuffer

    // --- Plugin thread ---
    static bool s_enabled = true;
    static XMenuCursor s_cursor;
    static unsigned s_enabledMask = 0;
    static bool s_forcedOff = false;    // we hold the panel off (AutoPanel manual override)
    static bool s_yield = false;        // the player turned the panel on: stay hidden until the X menu closes
    static bool s_capturing = false;
    static int  s_opening = -1;         // entry whose action is running
    // The opening card (owner, 13 Dec: cover the game's own loading "with a clean Alola-style
    // transition"). A on an entry with an HD screen of its own: from that frame the chosen button
    // grows into a full-screen card in its colour, its icon and name in a soft halo and three
    // dots going round, up through the game's tap animation, field fade and loading (~1-2 s on
    // the Thor) until the HD screen has come up (a new screen-sized layer). Before, the menu sat
    // still for that second with "Opening..." in its footer. Menu Motion = Reduced: the card
    // fades in whole; Off: it is up at once, no fade. The plugin thread
    // decides (s_cover*), the OSD callback draws (s_card*).
    static int  s_coverFor = -1;
    static u32  s_coverUntil = 0;
    static u32  s_coverSeen = 0;          // frames since the HD screen came up (hide after 2)
    static u32  s_coverInTarget = 0;      // frames in the target scene with no HD screen yet
    static volatile int  s_cardEntry = -1;    // the card's entry; -1: none
    static volatile u32  s_cardSerial = 0;    // +1 per card (its motion tags are fresh)
    static volatile u32  s_cardBase = ~0u;    // NewScreenLayerCount once the card was up (OSD)
    // The way back (B on that screen): the game fades to black for ~1 s before the field (Thor,
    // Bag: 0.9 s of black). The card comes back over it, in full, and once the field and the
    // X menu are up it shrinks into its button (Menu Motion = Reduced: it fades out).
    static int  s_returnFor = -1;             // plugin thread: entry whose screen is open (armed)
    static bool s_returnUp = false;           // the return card is up
    static u32  s_returnFrames = 0;           // frames since it went up
    static u32  s_returnMenu = 0;             // frames the X menu has been drawn under it
    static u32  s_screenPresents = 0;         // UI::Record::ScreenPresentCount last frame
    static u32  s_screenStill = 0;            // frames in a row no HD screen was presented
    static u32  s_lastB = 0;                  // frame of the last B press (the player's or a tap's)
    static bool s_bHeld = false;
    static u32  s_resumed = 0;                // frames an HD screen presented under the return card
    static u32  s_stillRun = 0;               // ... frames in a row it didn't
    static bool s_wasStill = false;           // the HD screen had stopped since the card went up
    static volatile bool s_cardReturn = false;   // this card is the way back: no zoom in
    static volatile bool s_cardShrink = false;   // shrink into the button now
    static volatile u32  s_cardDone = 0;         // serial of the card that finished shrinking
    static volatile bool s_fieldLit = false;     // the game's top screen is out of its black fade (OSD)
    static bool s_mapAfter = false;     // Map: open the native map once the X menu has closed
    // Save: the quick save from the open menu (its Y; QuickSaveFromMenuAction). false: as before,
    // close the menu, wait SaveDelay, and the quick save opens it again with X.
    static const bool SaveInMenu = true;
    static u32 s_saveAt = 0;            // Save: frame at which to request the quick save (0: none)
    static const u32 SaveDelay = 20;    // frames after the menu closed, so the field is idle again
    static bool s_synced = false;       // the game's cursor was read (or given up on) since the menu showed
    static u32  s_frames = 0;
    static u32  s_shownAt = 0;
    static u32  s_pendingUntil = 0;
    static bool s_pendingMenu = false;  // ... and it is our menu that comes (MenuFollows)
    static bool s_retried = false;   // the last open was already tapped a second time
    static int  s_prevFieldState = -1;
    static std::string s_prevScene;
    static u32 s_awayAt = 0;            // the last frame outside the field
    static u32  s_repeatKey = 0, s_repeatAt = 0;
    static u32  s_lastScan = 0;
    static int  s_stablePage = -1, s_stableSlot = -1;
    static u32  s_stableCount = 0;
    static u32  s_probeMissing = GoneFrames;    // frames in a row the X menu probe was off
    // B and X stay with the game, which closes its menu on them. From that press the native menu
    // gives the keys back (speed pass): the D-pad and circle pad were taken until the game's menu
    // had slid out and the probe had missed it GoneFrames more frames, and a direction still held
    // then stayed hidden until it was let go, so walking off after B felt dead. If the game's menu
    // is still up CloseGrace frames later (it ignored the press), the native menu takes them again.
    static const bool ReleaseOnClose = true;
    static const u32 CloseGrace = 30;
    static u32  s_closingAt = 0;                // frame of that B / X; 0: none

    // --- OSD callback ---

    static Mutex s_layoutLock;
    static std::vector<UI::Theme::PromptHit> s_prompts;   // the footer's prompts (HandleTouch)
    static UI::Layer s_layer;
    static u32 s_drawnVersion = ~0u;
    // The layer draws in the shared screen buffer (UI/ScreenBuffer.hpp),
    // borrowed while the menu shows.
    static bool s_drawnGameFont = false;    // the game font was loaded when last drawn

    // The game's cursor is a red arrow left of the pill it points at
    // (docs/LAYOUTS.md); it bobs a few pixels, so scan two rows across the gutter.
    static bool ArrowRed(const FbLayout &fb, s32 x, s32 y)
    {
        u8 r, g, b;
        DecodePixel(fb.origin + x * fb.stepX + y * fb.stepY, fb.format, r, g, b);
        return r > 200 && g < 60 && b < 60;
    }

    static void ScanGameCursor(const Screen &screen)
    {
        const FbLayout fb = GetLayout(screen);
        int found = -1;
        for (int slot = 0; slot < 6 && found != -2; slot++)
        {
            const s32 x0 = slot % 2 == 0 ? 14 : 156, y0 = 50 + 60 * (slot / 2);
            int hits = 0;
            for (s32 y = y0; y <= y0 + 1; y++)
                for (s32 x = x0; x < x0 + 26; x++)
                    hits += ArrowRed(fb, x, y);
            if (hits >= 2)
                found = found == -1 ? slot : -2;
        }
        s_scanPage = (ActionProbeFlags() & WorldXMenuPage2) ? 1 : 0;
        s_scanSlot = found >= 0 ? found : -1;
        s_scanCount = s_scanCount + 1;
    }

    static UI::Color CardMix(UI::Color a, UI::Color b, int t)
    {
        return UI::Rgb((u8)(a.r + (b.r - a.r) * t / 255), (u8)(a.g + (b.g - a.g) * t / 255),
                       (u8)(a.b + (b.b - a.b) * t / 255), 255);
    }

    // The opening card (see s_coverFor). Stage 0: the card grows out of the chosen button
    // (GrowMs, eased out). Its layer's area is the card itself, sent every frame: the host dims
    // everything behind a full-screen layer at once, so a full-screen area from the first frame
    // turned the field dark before the card had grown. Stage 1: the card at full size; 2: the
    // halo and name (the host grows and fades them in, tagged); 3: the icon and the dots. Past
    // the zoom, a list goes out only when the stage or the lit dot changes.
    static int s_cardOwner = 0;
    static const u32 GrowMs = 280, ShrinkMs = 240;
    static const u16 CardPage = 3200;    // the card's page id (Menu Motion Off only), above its tags (3000-3127)
    static void DrawCard(void)
    {
        static int slot = -1;
        static u32 serial = 0;
        static int stage = -1, dot = -1;
        static u64 start = 0, shrinkStart = 0;
        static bool shrinking = false;
        const int entry = s_cardEntry;
        if (entry < 0 || entry >= (int)XMenuEntries().size() || !UI::Record::HostActive())
        {
            if (slot >= 0)
                UI::Record::Hide(&s_cardOwner);
            slot = -1;
            return;
        }
        const bool reduced = GetSettings().reducedMotion;
        if (slot < 0 || serial != s_cardSerial)
        {
            serial = s_cardSerial;
            start = svcGetSystemTick();
            stage = -1;
            dot = -1;
            shrinking = false;
        }
        const u32 ms = (u32)((svcGetSystemTick() - start) / (SYSCLOCK_ARM11 / 1000));
        const UI::Rect cell = XMenuCellRect(entry);
        if (s_cardShrink && !shrinking)
        {
            shrinking = true;
            shrinkStart = svcGetSystemTick();
        }
        if (shrinking)
        {
            // The way back, last part: into the button, eased out (Reduced: the host fades it).
            const u32 sm = (u32)((svcGetSystemTick() - shrinkStart) / (SYSCLOCK_ARM11 / 1000));
            if (reduced || cell.Empty() || sm >= ShrinkMs || slot < 0)
            {
                if (slot >= 0)
                    UI::Record::Hide(&s_cardOwner);
                slot = -1;
                s_cardDone = serial;
                return;
            }
            const XMenuEntry &e = XMenuEntries()[entry];
            const float t = (float)sm / ShrinkMs, k = 1.0f - (1.0f - t) * (1.0f - t) * (1.0f - t);
            const UI::Rect full{ 0, 0, 400, 240 };
            const UI::Rect area{ (s32)(full.x + (cell.x - full.x) * k), (s32)(full.y + (cell.y - full.y) * k),
                                 (s32)(full.w + (cell.w - full.w) * k), (s32)(full.h + (cell.h - full.h) * k) };
            const s32 radius = (s32)(std::max(cell.h / 2.0f, 16.0f) * (1.0f - (1.0f - k) * (1.0f - k)) + 0.5f);
            const int next = UI::Record::Begin(&s_cardOwner, area, std::min<s32>(radius, area.h / 2));
            if (next < 0)
                return;
            slot = next;
            UI::Record::Gradient(slot, full, 0, CardMix(e.color, UI::Rgb(255, 255, 255), 90), e.color,
                                 CardMix(e.color, UI::Rgb(0, 0, 0), 110));
            UI::Record::Present(slot, 1);
            return;
        }
        const bool grow = !reduced && !s_cardReturn && !cell.Empty() && ms < GrowMs;
        const bool whole = reduced || s_cardReturn;   // up in full at once
        const int want = grow ? 0 : whole ? 3 : ms >= GrowMs + 120 ? 3 : ms >= GrowMs ? 2 : 1;
        const int wantDot = want == 3 ? (int)((whole ? ms : ms - GrowMs - 120) / 340 % 3) : -1;
        if (want != 0 && want == stage && wantDot == dot && slot >= 0)
        {
            UI::Record::Present(slot, 1);
            return;
        }
        // Where the card is: the button, easing out to the whole screen.
        const UI::Rect full{ 0, 0, 400, 240 };
        UI::Rect area = full;
        s32 radius = 0;
        if (grow)
        {
            const float t = (float)ms / GrowMs, e = 1.0f - (1.0f - t) * (1.0f - t) * (1.0f - t);
            area = UI::Rect{ (s32)(cell.x + (full.x - cell.x) * e), (s32)(cell.y + (full.y - cell.y) * e),
                             (s32)(cell.w + (full.w - cell.w) * e), (s32)(cell.h + (full.h - cell.h) * e) };
            radius = (s32)(std::max(cell.h / 2.0f, 16.0f) * (1.0f - e * e) + 0.5f);   // round until it nears full size
        }
        const int next = UI::Record::Begin(&s_cardOwner, area, radius);
        if (next < 0)
            return;
        const bool first = slot < 0;
        slot = next;
        stage = want;
        dot = wantDot;

        // Menu Motion Off (no motion at all): a page tag that says PageInstant,
        // so the host puts the card up and takes it down at once instead of fading it (Reduced
        // keeps that plain fade). First in the list: hosts look for the page tag there.
        const int pageByte = UI::Entrance::LayerPageByte(UI::Entrance::MotionOf(GetSettings().menuMotion));
        if (pageByte >= 0)
            UI::Record::Tag(slot, CardPage, 0, UI::Record::TagPage, (u8)pageByte);

        // At full size the card is as wide as the picture: the layer's 400 px left 60 px of the old screen on
        // each side of a 16:9 one (the blue of the Party beside the green card, 23 Dec).
        UI::Rect card = full;
        if (stage >= 1 && UI::Record::HostDrawsSlices())
        {
            UI::Record::Wide(slot);
            const s32 left = std::min<s32>(0, (s32)std::floor(UI::Design::Sx(UI::Design::PictureLeft())));
            const s32 right = std::max<s32>(400, (s32)std::ceil(UI::Design::Sx(UI::Design::PictureRight())));
            card = UI::Rect{ left, 0, right - left, 240 };
        }

        const XMenuEntry &e = XMenuEntries()[entry];
        const UI::Color white = UI::Rgb(255, 255, 255), black = UI::Rgb(0, 0, 0);
        const u16 tag = (u16)(3000 + (serial % 16) * 8);
        const float cx = 200.0f, cy = 100.0f;
        // The card: the button's colour, lit from above and deeper below (stretched over the
        // whole screen so the light does not move while it grows).
        // (Tagged, still: from its first list the layer has a tagged element, so the host fades in
        // the tagged halo and name when they arrive instead of popping them in.)
        UI::Record::Tag(slot, (u16)(tag + 5), 0);
        UI::Record::Gradient(slot, card, 0, CardMix(e.color, white, 90), e.color, CardMix(e.color, black, 110));
        if (stage >= 1)
        {
            // Two soft bands of light across the card, slanted as Alola's menus are.
            const float band1[8] = { 150, 0, 250, 0, 130, 240, 30, 240 };
            const float band2[8] = { 270, 0, 300, 0, 180, 240, 150, 240 };
            UI::Record::Path(slot, band1, 4, UI::Rgb(255, 255, 255, 0x12));
            UI::Record::Path(slot, band2, 4, UI::Rgb(255, 255, 255, 0x0C));
        }
        UI::Surface surface{};
        surface.format = UI::PixelFormat::RGBA8;
        surface.width = 400;
        surface.height = 240;
        UI::Canvas canvas(surface, 0, 0, 1.0f);
        canvas.SetRecord(slot);
        if (stage >= 2)
        {
            // Sunlit rings behind the icon: they grow out of the centre.
            const bool grown = stage >= 3;
            const float r1 = grown ? 74.0f : 8.0f, r2 = grown ? 48.0f : 6.0f;
            UI::Record::Tag(slot, (u16)(tag + 1), 280);
            UI::Record::FillRect(slot, UI::Rect{ (s32)(cx - r1), (s32)(cy - r1), (s32)(2 * r1), (s32)(2 * r1) }, (s32)r1,
                                 UI::Rgb(255, 255, 255, 0x1C));
            UI::Record::Tag(slot, (u16)(tag + 2), 240);
            UI::Record::FillRect(slot, UI::Rect{ (s32)(cx - r2), (s32)(cy - r2), (s32)(2 * r2), (s32)(2 * r2) }, (s32)r2,
                                 UI::Rgb(255, 255, 255, 0x30));
            // The name, large, white with an outline in the card's dark tone.
            const std::string label = XMenuEntryLabel(entry);
            const s32 h = 26;
            if (GetSettings().uiStyle != UiStyle::Current && UI::Record::HostDrawsSlices())
            {
                // Edge / Honeycomb: in the player's font (ui_font), as the menu it comes from and the screen it opens.
                UI::MenuKit::TextStyle name;
                name.size = 80.f;
                name.colour = white;
                name.outline = UI::Design::Outline::O3;
                name.outlineColour = CardMix(e.color, black, 150);
                // Faded in as a group: the hosts cut a tagged OpText2's fade at its baseline (they take that for its top).
                const bool off = UI::Entrance::MotionOf(GetSettings().menuMotion) == UI::Entrance::Motion::Off;
                if (!off) canvas.Group((u16)(tag + 3), UI::Entrance::Pack(UI::Entrance::From::Still, 0));
                UI::MenuKit::Text(canvas, label, UI::Rect{ (s32)cx - 190, (s32)cy + 58, 380, h }, name, UI::Align::Center);
                if (!off) canvas.Group(0);
            }
            else
            {
                const s32 w = std::min<s32>(380, UI::Theme::MeasureText(label, UI::Theme::TextSize::Body) * h / 19 + 4);
                const bool game = UI::Theme::UsingGameFont();
                UI::Record::Tag(slot, (u16)(tag + 3), 220);
                UI::Record::Text(slot, label, (s32)cx - w / 2, (s32)cy + 58, w, h, white, CardMix(e.color, black, 150),
                                 (UI::Record::Font)((game ? UI::Record::FontGame : UI::Record::FontSystem) | UI::Record::FontFit));
            }
        }
        if (stage >= 3)
        {
            // The icon in the halo, drawn as the X menu draws it, larger.
            XMenuDrawIcon(canvas, e.name, cx, cy, 22.0f, white, CardMix(e.color, white, 60));
            // Three dots under the name, one lit, going round while the game loads.
            for (int i = 0; i < 3; i++)
                UI::Record::FillRect(slot, UI::Rect{ (s32)cx - 19 + i * 16 - 3, (s32)cy + 96 - 3, 6, 6 }, 3,
                                     UI::Rgb(255, 255, 255, 0x60));
            UI::Record::Tag(slot, (u16)(tag + 4), reduced ? 0 : 180);
            UI::Record::FillRect(slot, UI::Rect{ (s32)cx - 19 + dot * 16 - 4, (s32)cy + 96 - 4, 8, 8 }, 4, white);
        }
        UI::Record::Present(slot, 1);
        if (first)
            s_cardBase = UI::Record::NewScreenLayerCount();
    }

    static bool XMenuOnScreen(const Screen &screen)
    {
        if (!screen.IsTop)
        {
            if (s_scanWanted && s_shown)
                ScanGameCursor(screen);
            return false;
        }
        // Under the return card: is the game's own picture (no overlay in it) lit yet? A sparse
        // grid's mean brightness; a dark cave or night field is still far above the fade's black.
        static PerfGate::ReadPace s_litPace;
        if (s_cardReturn && s_cardEntry >= 0
            && ((PerfGate::Get() & PerfGate::BlackGate) == 0 || s_litPace.Due(osGetTime(), PerfGate::ReadGap)))
        {
            const FbLayout fb = GetLayout(screen);
            u32 sum = 0, n = 0;
            for (s32 y = 20; y < 240; y += 40)
                for (s32 x = 20; x < 400; x += 40)
                {
                    u8 r, g, b;
                    DecodePixel(fb.origin + x * fb.stepX + y * fb.stepY, fb.format, r, g, b);
                    sum += (u32)r * 3 + (u32)g * 6 + b;
                    n++;
                }
            s_fieldLit = n > 0 && sum / (n * 10) >= 16;
        }
        DrawCard();
        // Also while a quick save runs: it goes through the game's X menu, which dims the field.
        SetXMenuDimHidden((s_shown || s_early || QuickSaveRunning()) && UI::Record::HostActive());
        // Edge / Honeycomb: the entrance runs from the frame the menu is first drawn.
        static bool s_styledUp = false, s_styledMoved = false;
        static u32 s_styledAt = 0, s_movedAt = 0, s_pressAt = 0;
        static int s_styledCursor = -1, s_styledFrom = -1, s_styledOpening = -1;
        if (!s_shown && !s_early)
        {
            s_styledUp = false;
            s_layer.Hide();
            UI::ScreenBuffer::GiveBack(Owner);
            return false;
        }
        bool fresh = false;
        u8 *const pixels = UI::ScreenBuffer::Borrow(Owner, fresh);
        if (pixels == nullptr)
        {
            s_layer.Hide();
            return false;   // another screen holds it: next frame
        }

        UiInitFont();
        const UI::Surface fb = SurfaceFromScreen(screen);
        const u32 version = s_viewVersion;
        // Also once the game's font and icons have loaded (UI::Theme draws
        // with them from then on).
        const bool gameFont = UI::Theme::UsingGameFont();
        bool redraw = version != s_drawnVersion || gameFont != s_drawnGameFont;
        // fresh: another screen drew in the buffer since we last held it.
        // The dock while the host draws (16:9), the centred grid otherwise.
        const bool dock = UI::Record::HostActive();
        static bool s_wasDock = false;
        static s32 s_wasHeight = 0;
        if (dock != XMenuDocked())
            XMenuSetDock(dock);
        // The dock's height follows the entries the save has unlocked.
        static UI::Rect s_wasArea = { 0, 0, 0, 0 };
        const UI::Rect areaNow = XMenuActiveArea();
        if (fresh || !s_layer.Matches(fb) || dock != s_wasDock || areaNow.h != s_wasHeight || areaNow.x != s_wasArea.x
            || areaNow.y != s_wasArea.y || areaNow.w != s_wasArea.w)
        {
            s_wasArea = areaNow;
            s_wasHeight = XMenuActiveArea().h;
            if (!s_layer.SetupHiRes(fb, XMenuActiveArea(), XMenuStyledOn() ? 0 : XMenuRadius, UI::MenuSlot, pixels, UI::ScreenBuffer::Bytes))
                return false;
            s_wasDock = dock;
            redraw = true;
        }
        XMenuView view;
        view.cursor = s_viewCursor;
        view.opening = s_viewOpening;
        const bool styled = dock && XMenuStyledOn();
        if (styled)
        {
            const u32 now = (u32)osGetTime();
            if (!s_styledUp)
            {
                s_styledUp = true;
                s_styledAt = now;
                s_movedAt = now - 1000;
                s_styledCursor = view.cursor;
                s_styledFrom = -1;
                s_styledOpening = view.opening;
                s_pressAt = 0;
            }
            if (view.cursor != s_styledCursor)
            {
                s_styledFrom = s_styledCursor;
                s_styledCursor = view.cursor;
                s_movedAt = now;
            }
            if (view.opening != s_styledOpening)
            {
                s_pressAt = view.opening >= 0 ? now : 0;
                s_styledOpening = view.opening;
            }
            view.shown = (float)(now - s_styledAt) / 1000.f;
            view.moved = (float)(now - s_movedAt) / 1000.f;
            view.from = s_styledFrom;
            view.press = s_pressAt != 0 ? (float)(now - s_pressAt) / 1000.f : -1.f;
            view.reduced = GetSettings().reducedMotion;
            // Every frame while something moves, then once more at rest.
            const bool moving = XMenuStyledMoving(view);
            redraw = redraw || moving || s_styledMoved;
            s_styledMoved = moving;
        }
        if (redraw)
        {
            s_layoutLock.Lock();
            view.enabled = s_enabledMask;
            view.place = s_place;
            view.hasMoney = s_hasMoney;
            view.money = s_money;
            UI::Canvas canvas = s_layer.Begin();
            std::vector<UI::Theme::PromptHit> hits;
            UI::Theme::CapturePrompts(&hits);
            DrawXMenu(canvas, view);
            UI::Theme::CapturePrompts(nullptr);
            s_prompts = hits;
            s_layoutLock.Unlock();
            s_drawnVersion = version;
            s_drawnGameFont = gameFont;
        }
        return s_layer.Present(fb);
    }

    static const char *EntryName(int index);
    static void RefreshEnabled(void)
    {
        unsigned mask = 0;
        for (int i = 0; i < (int)XMenuEntries().size(); i++)
        {
            if (CheckAction(XMenuAction(i)).empty())
                mask |= 1u << i;
        }
        const int map = XMenuFind("map");
        if (map >= 0 && MapEnabled() && !MapThere())
            mask &= ~(1u << map);
        if (mask != s_enabledMask) s_viewVersion = s_viewVersion + 1;
        s_enabledMask = mask;
    }

    static void RefreshLayout(std::vector<std::string> &log);

    void StartXMenu(void)
    {
        UI::Record::IgnoreScreenOwner(&s_cardOwner);
        ActionSetXMenuPrepare(RefreshLayout);
        XMenuInstallStyles();
        RefreshEnabled();
        OSD::Run(XMenuOnScreen);
    }

    // --- Plugin thread ---

    static const char *EntryName(int index)
    {
        const std::vector<XMenuEntry> &entries = XMenuEntries();
        return index >= 0 && index < (int)entries.size() ? entries[index].name : "?";
    }

    static bool Readable(u32 address, u32 size)
    {
        return address != 0 && Process::CheckAddress(address, MEMPERM_READ)
               && Process::CheckAddress(address + size - 1, MEMPERM_READ);
    }

    static u32 Read32(u32 address)
    {
        u32 value = 0;
        Process::Read32(address, value);
        return value;
    }

    static XMenuGameLayout ReadLayout(void)
    {
        XMenuGameLayout layout;
        if (!Readable(0x6A59C4, 4))
            return layout;
        const u32 manager = Read32(0x6A59C4);
        const u32 data = Readable(manager + 0x24, 4) ? Read32(manager + 0x24) : 0;
        const u32 save = Readable(data + 4, 4) ? Read32(data + 4) : 0;
        if (!Readable(save, 0x3AE0 + 0x34) || Read32(save) != 0x64F4A0)
            return layout;
        const u32 menu = save + 0x3AE0;
        if (Read32(menu) != 0x64F510)
            return layout;
        for (int i = 0; i < 12; i++)
            if (!Process::Read8(menu + 0x0C + i, layout.ids[i]))
                return XMenuGameLayout();
        u32 flags = 0;
        if (!Process::Read32(menu + 0x30, flags))
            return XMenuGameLayout();
        layout.unlocked = (u16)((flags >> 15) & 0xFFF);
        layout.read = true;
        return layout;
    }

    // The save's Misc block (vtable 0x64F384, savetool.py's MISC at 0x4400), found through the game's own
    // pointers; 0 where one of them isn't what it should be.
    static u32 MiscBlock(void)
    {
        if (!Readable(0x6A59C4, 4))
            return 0;
        const u32 manager = Read32(0x6A59C4);
        const u32 data = Readable(manager + 0x24, 4) ? Read32(manager + 0x24) : 0;
        const u32 save = Readable(data + 4, 4) ? Read32(data + 4) : 0;
        if (!Readable(save, 0x38E0 + 0x128) || Read32(save) != 0x64F4A0 || Read32(save + 0x38E0) != 0x64F384)
            return 0;
        return save + 0x38E0;
    }

    // The money at +8, 9,999,999 at most. Checked on the Thor against a test save's own bytes, 21 Dec.
    static bool ReadMoney(u32 &money)
    {
        const u32 misc = MiscBlock();
        if (misc == 0)
            return false;
        money = Read32(misc + 8);
        return money <= 9999999;
    }

    // The place's name (as on the HD map) and the money, for the Edge / Honeycomb header.
    static void RefreshHeader(void)
    {
        const std::string place = MapPlaceName();
        u32 money = 0;
        const bool has = ReadMoney(money);
        s_layoutLock.Lock();
        const bool changed = place != s_place || money != s_money || has != s_hasMoney;
        s_place = place;
        s_money = money;
        s_hasMoney = has;
        s_layoutLock.Unlock();
        if (changed)
            s_viewVersion = s_viewVersion + 1;
    }

    static void RefreshLayout(std::vector<std::string> &log)
    {
        // Actions retain their definitions and routing until they finish.
        if (ActionRunning())
            return;
        const XMenuGameLayout layout = ReadLayout();
        static bool logged = false;
        s_layoutLock.Lock();
        const bool changed = XMenuSetLayout(layout);
        if (changed)
        {
            RefreshEnabled();
            s_viewVersion = s_viewVersion + 1;
            s_synced = false;
            s_shownAt = s_frames;
            s_stableCount = 0;
            s_scanWanted = true;
        }
        if (changed || !logged)
        {
            logged = true;
            if (!XMenuCurrentLayout().read)
                log.push_back("xmenu: layout unreadable, using the default");
            std::string line = "xmenu: layout p1";
            for (int i = 0; i < 12; i++)
            {
                if (i == 6)
                    line += " | p2";
                const int entry = XMenuAtSlot(i / 6, i % 6);
                line += std::string(" ") + (entry < 0 ? "-" : EntryName(entry));
            }
            log.push_back(line);
        }
        s_layoutLock.Unlock();
    }

    static void Publish(void)
    {
        if (s_viewCursor != s_cursor.Index() || s_viewOpening != s_opening)
        {
            s_viewCursor = s_cursor.Index();
            s_viewOpening = s_opening;
            s_viewVersion = s_viewVersion + 1;
        }
    }

    static void MoveTo(int index, std::vector<std::string> &log)
    {
        s_synced = true;            // the player moved first: don't jump to the game's cursor
        s_scanWanted = false;
        if (!s_shown)
            s_movedEarly = true;    // during the early draw: also once the menu is up
        if (!XMenuVisible(index) || index == s_cursor.Index())
            return;
        s_cursor.Set(index);
        log.push_back(Utils::Format("xmenu: cursor %s", EntryName(index)));
    }

    // Entry `index` opens a screen the plugin shows natively (and it is on).
    static bool OpensNative(int index)
    {
        const char *native = XMenuNativeScreen(index);
        return native != nullptr && std::string(native) == "pokedex" && PokedexEnabled();
    }

    // Save from the menu: close the game's X menu, then save through the quick
    // save, which shows Saving... / Saved on the top screen.
    static void SaveFromMenu(u32 sceneManager, std::vector<std::string> &log)
    {
        if (SaveInMenu)
        {
            log.push_back("xmenu: save (quick save from the open menu)");
            QuickSaveRequest(sceneManager, log, true);
            return;
        }
        log.push_back("xmenu: save (closing the menu, then quick save)");
        if (!ActionStart(XMenuCloseAction(), sceneManager, log))
            return;
        s_opening = XMenuFind("save");
        s_mapAfter = false;
        s_saveAt = ~0u;   // armed; the frame is set once the close action has finished
    }

    // Entry `index` opens a screen with an HD screen of its own: the opening card covers the wait.
    static bool OpensWithCard(int index)
    {
        if (!UI::Record::HostActive())
            return false;
        const std::string name = EntryName(index);
        return name == "pokemon" || name == "bag" || OpensNative(index) || XMenuOpensNative(index);
    }

    static void Open(int index, u32 sceneManager, std::vector<std::string> &log)
    {
        if (((s_enabledMask >> index) & 1u) == 0)
        {
            log.push_back(Utils::Format("xmenu: %s not available: %s", EntryName(index),
                                        CheckAction(XMenuAction(index)).c_str()));
            return;
        }
        if (std::string(EntryName(index)) == "pokemon_refresh")
        {
            // Stars Deluxe: after five or more days without Refresh the game opens it with
            // the Pokémon's back turned, a state only a fast double tap on the touch
            // screen ends (dead end with a cursor). The day counter (save block Misc +0x127, the
            // game's getter 0x4C66B0) is cleared here, which is also what leaving Refresh normally
            // does. Only where the block checks out: any other byte of the save could be a Pokémon's.
            const u32 misc = MiscBlock();
            u8 days = 0;
            if (misc != 0 && Process::Read8(misc + 0x127, days) && days >= 5 && Process::Write8(misc + 0x127, 0))
                log.push_back(Utils::Format("xmenu: refresh day counter %u cleared", (unsigned)days));
        }
        s_cursor.Chosen(index);
        s_synced = true;
        s_scanWanted = false;
        const bool native = std::string(EntryName(index)) == "map" && MapEnabled();
        log.push_back(Utils::Format("xmenu: open %s%s", EntryName(index),
                                    native ? " (native map)" : OpensNative(index) ? " (native)" : ""));
        if (!ActionStart(native ? XMenuCloseAction() : XMenuAction(index), sceneManager, log))
            return;
        s_opening = index;
        s_mapAfter = native;
        // Every entry with an HD screen of its own (Pokemon, Bag, Pokedex, Options, Passport,
        // Battle Video): the opening card, from this frame until that screen is up (XMenuUpdate).
        if (OpensWithCard(index))
        {
            s_coverFor = index;
            s_coverUntil = s_frames + 480;
            s_coverSeen = 0;
            s_coverInTarget = 0;
            s_cardBase = ~0u;
            s_cardReturn = false;
            s_cardShrink = false;
            s_returnFor = -1;
            s_returnUp = false;
            s_cardSerial = s_cardSerial + 1;
            s_cardEntry = index;
        }
        // The Bag has a native screen: it takes over once the game's Bag is
        // up, and keeps the panel off until then.
        if (XMenuEntries()[index].opens == SceneBag)
            BagExpectOpen();
        // Pokémon opens the game's Party screen, which the native Party
        // screen takes over (Screens/PartyScreen.hpp): it holds the panel
        // off from here, so the panel doesn't flash on in between.
        if (index == XMenuFind("pokemon"))
            PartyScreenExpect();
    }

    // Taps on the HD dock (phones, Mac; host flag 8): the game's touch screen spans the picture,
    // so touch is hidden from the game (its own menu is under the dock) and a tap on an entry
    // does what A on it does.
    // The footer's prompts as last drawn ("A Open", "B Close", "Y Save", L / "R Page"): a tap on
    // one does what its button does, as on the HD Party and Bag (B goes to the game, which closes
    // its own menu). s_prompts, under s_layoutLock.
    static bool s_takesTaps = false;
    bool XMenuTakesTaps(void) { return s_takesTaps; }
    static void HandleTouch(u32 sceneManager, std::vector<std::string> &log)
    {
        static bool s_was = false;
        u32 tx = 0, ty = 0;
        const bool touching = CaptureRealTouch(tx, ty);
        const bool began = touching && !s_was;
        s_was = touching;
        if (!began)
            return;
        float fx, fy;
        TouchToLayer(tx, ty, fx, fy);
        const int x = (int)fx, y = (int)fy;
        {
            UI::Theme::Button button;
            s_layoutLock.Lock();
            const bool onPrompt = UI::Theme::HitPrompt(s_prompts, x, y, button);
            s_layoutLock.Unlock();
            if (onPrompt)
            {
                using UI::Theme::Button;
                log.push_back(Utils::Format("xmenu: tap %d,%d on prompt %d", x, y, (int)button));
                if (button == Button::B)
                    ButtonsPress(Key::B, 3);
                else if (button == Button::Y
                         || (button == Button::A && std::string(EntryName(s_cursor.Index())) == "save"))
                    SaveFromMenu(sceneManager, log);
                else if (button == Button::A)
                    Open(s_cursor.Index(), sceneManager, log);
                else if (button == Button::L || button == Button::R)
                    MoveTo(XMenuFlipPage(s_cursor.Index(), button == Button::R ? 1 : 0, ~0u), log);
                return;
            }
        }
        for (int i = 0; i < (int)XMenuEntries().size(); i++)
        {
            const UI::Rect r = XMenuCellRect(i);
            if (r.w <= 0 || x < r.x || x >= r.Right() || y < r.y || y >= r.Bottom())
                continue;
            log.push_back(Utils::Format("xmenu: tap %d,%d on %s", x, y, EntryName(i)));
            MoveTo(i, log);
            if (std::string(EntryName(i)) == "save")
                SaveFromMenu(sceneManager, log);
            else
                Open(i, sceneManager, log);
            return;
        }
    }

    static void HandleInput(u32 sceneManager, std::vector<std::string> &log, bool early)
    {
        const u32 held = CaptureRealHeld();
        const u32 pressed = CaptureRealPressed();

        // One direction at a time, with key repeat while it is held.
        const u32 dirs[] = { MoveUp, MoveDown, MoveLeft, MoveRight };
        u32 dir = 0;
        for (u32 d : dirs)
            if (pressed & d)
                dir = d;
        if (dir != 0)
        {
            s_repeatKey = dir;
            s_repeatAt = s_frames + RepeatDelay;
        }
        else if (s_repeatKey != 0 && (held & s_repeatKey) && s_frames >= s_repeatAt)
        {
            dir = s_repeatKey;
            s_repeatAt = s_frames + RepeatEvery;
        }
        else if (!(held & s_repeatKey))
            s_repeatKey = 0;

        const int from = s_cursor.Index();
        if (dir == MoveUp)         MoveTo(XMenuMove(from, 0, -1, ~0u), log);
        else if (dir == MoveDown)  MoveTo(XMenuMove(from, 0, 1, ~0u), log);
        else if (dir == MoveLeft)  MoveTo(XMenuMove(from, -1, 0, ~0u), log);
        else if (dir == MoveRight) MoveTo(XMenuMove(from, 1, 0, ~0u), log);

        if (pressed & Key::L)
            MoveTo(XMenuFlipPage(s_cursor.Index(), 0, ~0u), log);
        else if (pressed & Key::R)
            MoveTo(XMenuFlipPage(s_cursor.Index(), 1, ~0u), log);
        // A Y meant for the page that just closed, pressed before the menu is up: not kept as Save either (see below).
        else if (early && (pressed & Key::Y) && s_awayAt != 0 && s_frames - s_awayAt < 180)
            log.push_back("xmenu: Y before the menu was up, right after a page closed, not taken as Save");
        else if (early && (pressed & (Key::A | Key::Y)))
        {
            // The game's menu isn't up yet: kept until it is (XMenuUpdate).
            s_buffered = (pressed & Key::Y) || std::string(EntryName(s_cursor.Index())) == "save" ? 2 : 1;
            log.push_back(Utils::Format("xmenu: %s before the menu was up, kept", s_buffered == 2 ? "save" : "A"));
        }
        else if (pressed & Key::Y)
        {
            // Back from a page: a Y meant for that page (Move, in the Party) came late, and saved over the old save.
            if (s_awayAt != 0 && s_shownAt - s_awayAt < 180 && s_frames - s_shownAt < 24)
                log.push_back("xmenu: Y right after a page closed, not taken as Save");
            else
                SaveFromMenu(sceneManager, log);
        }
        else if (pressed & Key::A)
        {
            if (std::string(EntryName(s_cursor.Index())) == "save")
                SaveFromMenu(sceneManager, log);
            else
                Open(s_cursor.Index(), sceneManager, log);
        }
    }

    // While the menu shows, follow the game's cursor once it reads the same
    // ScanStable times in a row.
    static void SyncFromGame(std::vector<std::string> &log)
    {
        if (s_synced)
            return;
        if (s_frames - s_shownAt > ScanFrames)
        {
            s_synced = true;
            s_scanWanted = false;
            log.push_back("xmenu: game cursor not found, keeping " + std::string(EntryName(s_cursor.Index())));
            return;
        }
        if (s_scanCount == s_lastScan)
            return;
        s_lastScan = s_scanCount;
        const int page = s_scanPage, slot = s_scanSlot;
        if (slot < 0 || page != s_stablePage || slot != s_stableSlot)
        {
            s_stablePage = page;
            s_stableSlot = slot;
            s_stableCount = slot < 0 ? 0 : 1;
            return;
        }
        if (++s_stableCount < ScanStable)
            return;
        s_synced = true;
        s_scanWanted = false;
        const bool moved = s_cursor.FromGame(page, slot);
        log.push_back(Utils::Format("xmenu: game cursor page %d slot %d, native cursor %s%s", page + 1, slot,
                                    EntryName(s_cursor.Index()), moved ? " (followed)" : ""));
    }

    void XMenuUpdate(u32 sceneManager, const std::string &scene, int fieldState, std::vector<std::string> &log)
    {
        s_frames++;
        // The save's menu layout (which entries are unlocked) read ahead, once a second in the field:
        // it was read only when an entry opened, so the first X after starting drew the default
        // layout (every entry) for a moment before the locked ones went (tester, phone, alpha.8).
        if (!s_shown && scene == "FieldRo" && s_frames % 60 == 0)
            RefreshLayout(log);
        if (QuickSaveRunning())
        {
            // Do not retain a stale menu probe into the frame save finishes.
            // The action owns capture, so this screen must not end it.
            s_shown = false;
            s_scanWanted = false;
            s_probeMissing = GoneFrames;
            s_pendingUntil = 0;
            s_prevFieldState = fieldState;
            s_prevScene = scene;
            // The save's own X presses are not the player's: no early draw or retry after it.
            s_prevHeld = ButtonsXPresses();
            s_earlyUntil = 0;
            Publish();
            return;
        }
        const bool inField = scene == SceneField;
        if (!inField) s_awayAt = s_frames;
        if ((ActionProbeFlags() & WorldXMenu) != 0)
            s_probeMissing = 0;
        else if (s_probeMissing < GoneFrames)
            s_probeMissing++;

        if (s_coverFor >= 0)
        {
            // Down once the HD screen has come up (a new screen-sized layer since the card's first
            // list) and been presented for two frames: the host shows a full-screen layer that
            // follows another at once, with no fade. Also down when the time is up, when no
            // screen opened (the field with nothing running), or when the target scene has been
            // up ~1.5 s with no HD screen (one the plugin doesn't draw there).
            const char *target = XMenuEntries()[s_coverFor].opens;
            const bool inTarget = target != nullptr && scene == target;
            s_coverInTarget = inTarget ? s_coverInTarget + 1 : 0;
            const u32 base = s_cardBase;
            const bool hdUp = base != ~0u && UI::Record::NewScreenLayerCount() != base;
            s_coverSeen = hdUp ? s_coverSeen + 1 : 0;
            const bool nothing = inField && !ActionRunning() && s_opening < 0 && s_frames > s_coverUntil - 470;
            if (s_coverSeen >= 2 || s_frames >= s_coverUntil || nothing || s_coverInTarget > 90)
            {
                log.push_back(Utils::Format("xmenu: opening card down (%s)", s_coverSeen >= 2 ? "HD screen up"
                                            : s_frames >= s_coverUntil ? "timed out" : nothing ? "nothing opened"
                                            : "no HD screen in the target scene"));
                // The screen is up: its way back gets the card too.
                s_returnFor = s_coverSeen >= 2 ? s_coverFor : -1;
                s_screenPresents = UI::Record::ScreenPresentCount();
                s_screenStill = 0;
                s_lastB = 0;
                s_cardEntry = -1;
                s_coverFor = -1;
            }
        }
        else if (s_returnFor >= 0 && !s_returnUp)
        {
            // Armed while the screen is open: it closes to the game's black fade (its scene gives
            // way to none). Back in the field another way (a Repel used from the Bag): disarmed.
            // Its HD screen has stopped presenting for 2 frames (the host lets a layer go after
            // ~150 ms, so the card is up before the screen leaves), or the scene went (the
            // Pokedex keeps its scene through its black fade, the Bag doesn't).
            const char *target = XMenuEntries()[s_returnFor].opens;
            const u32 presents = UI::Record::ScreenPresentCount();
            s_screenStill = presents == s_screenPresents ? s_screenStill + 1 : 0;
            s_screenPresents = presents;
            // Only within ~1.5 s of a B: A into a sub-screen (the Party's Summary) is not the way back.
            const bool b = ((CaptureRealHeld() | ButtonsGameHeld()) & (u32)Key::B) != 0;
            if (b && !s_bHeld)
                s_lastB = s_frames;
            s_bHeld = b;
            const bool afterB = s_lastB != 0 && s_frames - s_lastB < 90;
            const bool here = target != nullptr && (scene == target || scene.empty());
            if (here && afterB && ((scene.empty() && s_prevScene == target) || s_screenStill >= 2) && UI::Record::HostActive())
            {
                s_returnUp = true;
                s_returnFrames = 0;
                s_resumed = 0;
                s_stillRun = 0;
                s_wasStill = s_screenStill >= 2;
                s_returnMenu = 0;
                s_cardBase = ~0u;
                s_cardReturn = true;
                s_cardShrink = false;
                s_fieldLit = false;
                s_cardSerial = s_cardSerial + 1;
                s_cardEntry = s_returnFor;
                log.push_back(Utils::Format("xmenu: return card up (%s)", EntryName(s_returnFor)));
            }
            else if (inField)
                s_returnFor = -1;
        }
        else if (s_returnUp)
        {
            // Shrinks once the X menu is drawn under it and the game's picture is lit again (or
            // after ~0.7 s of X menu); down at once if another screen comes up (the Bag giving way to the Party),
            // in ~4 s at most, or in the field with no X menu.
            s_returnFrames++;
            s_returnMenu = inField && (s_shown || s_early) ? s_returnMenu + 1 : 0;
            const u32 base = s_cardBase;
            // An HD screen presenting again (its pause wasn't the way back; a sub-screen of the
            // Party) or a new one: down.
            const u32 presents = UI::Record::ScreenPresentCount();
            // Only once it had stopped: after the Summary, the Party keeps presenting through the
            // game's fade (the card is over it); a closing screen may present a frame or two more.
            s_stillRun = presents == s_screenPresents ? s_stillRun + 1 : 0;
            if (s_stillRun >= 2)
                s_wasStill = true;
            if (presents != s_screenPresents && !s_cardShrink && s_wasStill)
                s_resumed++;
            const bool other = (base != ~0u && UI::Record::NewScreenLayerCount() != base) || s_resumed >= 4;
            s_screenPresents = presents;
            const bool lost = s_returnFrames > 240 || other || (inField && fieldState == 0 && s_returnFrames > 60);
            if (((s_returnMenu >= 2 && s_fieldLit) || s_returnMenu >= 40) && !s_cardShrink && !lost)
                s_cardShrink = true;
            if (lost || (s_cardShrink && s_cardDone == s_cardSerial))
            {
                log.push_back(Utils::Format("xmenu: return card down (%s)", lost ? (other ? (s_resumed >= 4 ? "a screen presenting again" : "a new screen")
                                                                                    : "no X menu") : "back in its button"));
                s_cardEntry = -1;
                s_cardShrink = false;
                s_returnUp = false;
                // Another screen (Summary back to the Party): armed again for the real way back.
                s_returnFor = other && !inField ? s_returnFor : -1;
                s_screenStill = 0;
                s_lastB = 0;
            }
        }
        const bool menuUp = inField && s_probeMissing < GoneFrames;

        // Field state 4 just began (or the field came back with it): most
        // likely the X menu sliding in, so keep the panel from flashing on.
        if (inField && fieldState == FieldStateMenu && (s_prevFieldState != FieldStateMenu || s_prevScene != scene))
        {
            s_pendingUntil = s_frames + PendingFrames;
            // The Ride Pager (Y) puts the field into the same state: our X menu slid in for a moment before the rides.
            // Only a field that has just come back, or an X press, means that the menu follows.
            s_pendingMenu = MenuFollows(s_frames, s_awayAt, s_earlyUntil);
        }
        if (!inField || (fieldState >= 0 && fieldState != FieldStateMenu))
            s_pendingUntil = 0;
        s_prevFieldState = fieldState;
        s_prevScene = scene;

        if (!menuUp && s_frames >= s_pendingUntil)
            s_yield = false;

        // The panel: off while the native menu is (about to be) up. A panel
        // turned on while we hold it off is the player's doing (L+R): step aside.
        // Also while an entry with a native screen opens (field and loading
        // frames): the X menu is gone then, and the panel would show until
        // the native screen holds it off in its own scene.
        const bool nativeOpening = (inField || scene.empty()) && s_opening >= 0 && ActionRunning()
                                   && OpensNative(s_opening);
        bool holdOff = s_enabled && !s_yield && (menuUp || s_frames < s_pendingUntil || nativeOpening);
        // Only a real L+R / F9 counts: on a slow phone (~28 fps) the automatic panel came on
        // before the HD menu held it off, the menu took that for L+R and stood aside, and the
        // game's own menu showed in the corner at every X (tester, Galaxy A35, beta.1).
        static u32 s_seenCycles = 0;
        const bool byHand = PanelCycles() != s_seenCycles;
        s_seenCycles = PanelCycles();
        if (holdOff && s_forcedOff && GetPanelMode() != PanelMode::Off && byHand)
        {
            s_yield = true;
            holdOff = false;
            log.push_back("xmenu: panel turned on by hand, native menu hidden until the X menu closes");
        }
        if (holdOff)
        {
            if (GetPanelMode() != PanelMode::Off)
            {
                SetPanelMode(PanelMode::Off);
                log.push_back("xmenu: native menu up -> " + PanelStatus());
            }
            AutoPanelManualOverride();
            s_forcedOff = true;
        }
        else if (s_forcedOff)
        {
            // Clears the override: AutoPanel picks the mode for whatever is
            // up now (Quick Link and the save dialog: panel; Party: full).
            s_forcedOff = false;
            AutoPanelSetEnabled(AutoPanelEnabled());
        }

        if (s_opening >= 0 && !ActionRunning())
        {
            // The game sometimes drops the tap (about 1 in 50 in soaks 69-70: its menu
            // flickers and comes back, no screen opens). Still in the field with the menu
            // up and nothing opened: tap once more (no other screen for it to land on).
            const int dropped = s_opening;
            const bool stillHere = inField && menuUp && !s_mapAfter;
            s_opening = -1;
            if (stillHere && !s_retried && std::string(EntryName(dropped)) != "save")
            {
                s_retried = true;
                log.push_back(Utils::Format("xmenu: %s did not open, tapping again", EntryName(dropped)));
                Open(dropped, sceneManager, log);
            }
            else
                s_retried = false;
            if (s_mapAfter)
                MapRequestOpen();
            s_mapAfter = false;
            if (s_saveAt == ~0u)
                s_saveAt = s_frames + SaveDelay;
        }

        if (s_saveAt != 0 && s_saveAt != ~0u && s_frames >= s_saveAt)
        {
            s_saveAt = 0;
            if (!menuUp)
                QuickSaveRequest(sceneManager, log);
            else
                log.push_back("xmenu: save skipped, the menu is still up");
        }

        const bool shown = s_enabled && !s_yield && menuUp;
        {
            // A new X press while walking freely (or the frame after: the game may already
            // have moved on when we look) opens the menu: draw it now.
            const u32 presses = ButtonsXPresses();
            if (ActionRunning())
                s_earlyUntil = 0;   // an action's own presses (taps, quick save): not the player's
            else if (presses != s_prevHeld && inField && (fieldState == 0 || s_earlyFs == 0) && !s_shown)
            {
                s_earlyUntil = s_frames + EarlyFrames;
                s_pendingMenu = true;
                if (!s_retryX)
                    s_earlyRetried = false;   // the player's own press: it may be retried once
            }
            if (presses != s_prevHeld)
                s_retryX = false;
            s_prevHeld = presses;
            if (s_earlyUntil != 0 && s_frames >= s_earlyUntil && !shown && !menuUp && inField && fieldState == 0
                && !s_earlyRetried && s_enabled && !s_yield && !ActionRunning())
            {
                s_earlyRetried = true;
                s_retryX = true;
                s_earlyUntil = s_frames + EarlyFrames;   // keeps drawing until the new press lands
                ButtonsPress(Key::X, 3);
                log.push_back("xmenu: the game dropped the X press, pressing X again");
            }
            s_earlyFs = fieldState;
            // Back from a screen the menu opened, the field returns in its menu state and the
            // game's menu slides in ~0.5 s later (Thor, 13 Dec: HD menu 530 ms after the field):
            // drawn from the field's first frame, as after an X press.
            // Not in Festival Plaza: out of the Party there the field has the same state, and the menu that comes is
            // the Plaza's own (our X menu slid in over it for a moment, 23 Dec).
            const bool returning = inField && fieldState == FieldStateMenu && s_pendingMenu && s_frames < s_pendingUntil
                                   && !FestivalPlazaDetected(sceneManager, scene);
            s_early = !shown && s_enabled && !s_yield && UI::Record::HostActive() && inField
                      && (s_frames < s_earlyUntil || returning);
            static bool s_earlyWas = false;
            if (s_early && !s_earlyWas)
                RefreshEnabled();       // the Map: only once the Rotom Dex is there
            s_earlyWas = s_early;
            SetFieldDimHidden(s_enabled && !s_yield && UI::Record::HostActive() && inField);
            if (shown)
                s_earlyUntil = 0;
        }
        if (menuUp && (!s_shown || s_frames % 30 == 0))
            RefreshLayout(log);
        if ((menuUp || s_early) && XMenuStyledOn() && (!s_shown || s_frames % 30 == 0))
            RefreshHeader();
        if (shown && !s_shown)
        {
            // The game's font and icons (normally loaded at the first field
            // already); the menu redraws with them once they are in.
            UI::RequestAssets();
            RefreshEnabled();
            s_shownAt = s_frames;
            s_synced = s_movedEarly;    // moved during the early draw: the player's cursor stands
            s_stableCount = 0;
            s_stableSlot = s_stablePage = -1;
            s_lastScan = s_scanCount;
            s_scanWanted = !s_movedEarly;
            s_repeatKey = 0;
            log.push_back(Utils::Format("xmenu: shown (game page %d)", (ActionProbeFlags() & WorldXMenuPage2) ? 2 : 1));
            log.push_back(UI::ScreenBuffer::HeapLog("xmenu shown"));
        }
        else if (!shown && s_shown)
        {
            s_scanWanted = false;
            log.push_back("xmenu: hidden");
            log.push_back(UI::ScreenBuffer::HeapLog("xmenu hidden"));
        }
        s_shown = shown;

        // Not while an entry opens: the game turns its page then, and its
        // cursor is the entry being tapped anyway (Chosen).
        if (shown && s_opening < 0)
            SyncFromGame(log);

        // Input: ours while the menu shows and nothing is being opened. The
        // action layer captures everything while it runs and gives our
        // capture back afterwards, so ours is only ended once it is done.
        if (ReleaseOnClose && shown && s_opening < 0 && s_closingAt == 0 && !ActionRunning()
            && (CaptureRealPressed() & (Key::B | Key::X)) != 0)
        {
            s_closingAt = s_frames;
            s_buffered = 0;
            if (s_capturing)
            {
                // Walking keys still held are not hidden; A, Y, L, R, Start stay hidden until let go.
                InputCaptureEndLetGo(MoveUp | MoveDown | MoveLeft | MoveRight);
                s_capturing = false;
            }
            log.push_back("xmenu: B / X, the game closes its menu: keys given back");
        }
        if (s_closingAt != 0 && (!shown || s_frames - s_closingAt > CloseGrace))
            s_closingAt = 0;
        const bool owning = shown && s_opening < 0 && s_closingAt == 0;
        // The early draw takes the keys too (EarlyInput): moves at once, A / Y kept for later.
        // Only once the field is in its menu state: the game has taken the X press (a dropped
        // press leaves walking alone).
        const bool early = EarlyInput && s_early && !shown && s_opening < 0 && fieldState == FieldStateMenu;
        s_takesTaps = shown && s_closingAt == 0 && UI::Record::HostTapsOnPicture();
        CursorHideTouch(8, s_takesTaps);
        if (owning && !ActionRunning() && s_takesTaps)
            HandleTouch(sceneManager, log);
        if ((owning || early) && !ActionRunning())
        {
            if (!s_capturing)
            {
                InputCaptureBegin(CaptureKeys, true, false);
                s_capturing = true;
            }
            if (owning && s_buffered != 0 && s_frames - s_shownAt >= BufferedDelay)
            {
                const int what = s_buffered;
                s_buffered = 0;
                log.push_back(Utils::Format("xmenu: the kept %s, %lu frames after the menu came up", what == 2 ? "save" : "A",
                                            (unsigned long)(s_frames - s_shownAt)));
                if (what == 2)
                    SaveFromMenu(sceneManager, log);
                else
                    Open(s_cursor.Index(), sceneManager, log);
            }
            else if (!owning || s_buffered == 0)
                HandleInput(sceneManager, log, !owning);
        }
        else if (s_capturing && !owning && !ActionRunning())
        {
            InputCaptureEnd();
            s_capturing = false;
        }
        if (!owning && !early)
        {
            // The early draw ran out without a menu (or the menu went): nothing kept.
            if (s_buffered != 0 && !shown)
                log.push_back("xmenu: kept press dropped, the menu did not come up");
            if (!shown)
            {
                s_buffered = 0;
                s_movedEarly = false;
            }
        }
        if (owning && s_synced && s_buffered == 0)
            s_movedEarly = false;

        Publish();
    }

    bool XMenuCommand(const std::string &args, u32 sceneManager, std::vector<std::string> &log)
    {
        if (args == "on" || args == "off")
        {
            s_enabled = args == "on";
            log.push_back(XMenuStatus());
        }
        else if (args == "status")
            log.push_back(XMenuStatus());
        else if (args == "droptest")
        {
            // Test: the early draw as if the player pressed X and the game dropped it.
            s_earlyUntil = s_frames + EarlyFrames;
            s_earlyRetried = false;
            log.push_back("xmenu: early draw without a press (drop test)");
        }
        else if (args.compare(0, 7, "select ") == 0 || args.compare(0, 5, "open ") == 0)
        {
            const bool open = args[0] == 'o';
            const std::string name = args.substr(open ? 5 : 7);
            const int index = XMenuFind(name);
            if (index < 0)
                log.push_back("xmenu: no entry '" + name + "'");
            else if (!s_shown || s_opening >= 0 || ActionRunning())
                log.push_back("xmenu: " + args + " refused: the native menu isn't waiting for input");
            else if (open)
                Open(index, sceneManager, log);
            else
            {
                MoveTo(index, log);
                if (log.empty())
                    log.push_back(Utils::Format("xmenu: cursor %s", EntryName(index)));
            }
            Publish();
        }
        else
            return false;
        return true;
    }

    std::string XMenuStatus(void)
    {
        return Utils::Format("xmenu: %s, %s, cursor %s%s%s%s%s, layout %s v%lu", s_enabled ? "on" : "off",
                             s_shown ? "shown" : "hidden", EntryName(s_cursor.Index()),
                             s_opening >= 0 ? (std::string(", opening ") + EntryName(s_opening)).c_str() : "",
                             s_yield ? ", panel on by hand" : "", s_forcedOff ? ", holding panel off" : "",
                             s_capturing ? ", input captured" : "", XMenuCurrentLayout().read ? "saved" : "default",
                             (unsigned long)XMenuLayoutVersion());
    }
}
