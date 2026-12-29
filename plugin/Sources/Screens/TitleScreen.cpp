#include "Screens/Dialogue.hpp"

#include "Buttons.hpp"
#include "Cursor.hpp"
#include "Screens/AnswerTap.hpp"
#include "Screens/TitleStyled.hpp"
#include "Settings.hpp"
#include "UI/Assets.hpp"
#include "UI/Design.hpp"
#include "UI/Device.hpp"
#include "UI/Layer.hpp"
#include "UI/Record.hpp"
#include "UI/Theme.hpp"
#include "Widescreen.hpp"

namespace OneScreen
{
    using namespace CTRPluginFramework;

    // Stars Deluxe: our own title screen. From boot until the game's TitleMenu (Continue /
    // New Game) the scene stack is empty: the opening movie and the "Press Start" title both
    // run there. While the host draws, one full-screen layer asks it for the title scene
    // (Record::ArtTitle: animated background, logo, prompt, all drawn at display resolution),
    // which covers the game's own opening and title.
    //
    // One press of Start or A goes through to the game's menu: the game wants one press to
    // skip the opening and another on its title, so while the scene is still empty after the
    // player's press, Start is pressed for them once a second (at most a few times).
    //
    // It comes back when the player leaves the TitleMenu with B (the game returns to its
    // title), not after New Game (the intro's name entry also runs with an empty scene).
    static bool s_bootPhase = true;     // no scene seen yet since the plugin started
    static bool s_backFromMenu = false; // the TitleMenu was left with B
    static bool s_active = false;
    static bool s_leaving = false;
    static u64 s_leftAt = 0, s_lastPush = 0;
    static int s_pushes = 0;
    static u32 s_prevHeld = 0;
    static std::string s_lastScene;
    static UI::Layer s_layer;
    static volatile bool s_show = false, s_showLeaving = false, s_showMenu = false, s_showCard = false;
    // The game's title menu in HD (scene TitleMenu): its texts and cursor, read from the
    // game's layout each frame (Widescreen.cpp, TitleMenuText). Plugin thread writes, the OSD
    // callback draws; under s_lock.
    static Mutex s_lock;
    static TitleMenu s_menu;
    static int s_menuCursor = 0;
    static bool s_debugNoMenu = false;
    static volatile u32 s_menuDraws = 0, s_menuRecords = 0;
    static bool s_menuDirty = false;
    // The card waits (at most FontWaitMs) for the game's font while it is still loading, so it
    // doesn't open in the stand-in font and change a moment later (a player, Windows).
    static volatile bool s_menuWaitFont = false;
    static u64 s_menuSince = 0;
    // The menu's texts are the layout's own digits. For a moment while it opens; for good when the game asks whether the
    // save is deleted: then nothing of ours is drawn, so the question is seen.
    static volatile bool s_menuStandIn = false;
    static constexpr u64 StandInMs = 300;
    static u64 s_nameAt = 0;                    // plugin thread: when the save's name was read
    static constexpr u64 NameTapMs = 400;       // no tap on the styled menu right after it: the entries may have moved
    static constexpr u64 FontWaitMs = 2500;
    static UI::Layer s_menuLayer;
    static constexpr UI::Rect MenuArea = { 50, 92, 300, 140 };
    static constexpr UI::Rect Area = { 0, 0, 400, 240 };
    static constexpr u64 TicksPerMs = 268111856ull / 1000;
    static u64 NowMs(void) { return svcGetSystemTick() / TicksPerMs; }

    static std::string Trim(const std::string &t);
    static std::string Label(const std::string &game, const char *fallback);

    // --- Alola Edge and Honeycomb (Screens/TitleStyled.hpp) ---

    static volatile bool s_menuOpens = false;   // plugin thread: opened, its texts not taken over yet
    static bool s_menuNew = false;              // the next drawing starts the entrance; under s_lock, as all below
    static std::vector<UI::Theme::PromptHit> s_menuPrompts;
    static bool MenuStyled(void) { return GetSettings().uiStyle != UiStyle::Current && UI::Record::HostDrawsSlices(); }
    static bool MenuHoney(void) { return GetSettings().uiStyle == UiStyle::Honeycomb; }

    static Screens::TitleView StyledView(const TitleMenu &m, int cursor)
    {
        Screens::TitleView v;
        v.proceed = m.rows[0].empty() ? std::string("Continue") : m.rows[0];
        v.player = m.player;
        v.place = m.place;
        v.dexLabel = Label(m.dexLabel, "Pok\xC3\xA9" "dex");
        v.dex = Trim(m.dex);
        v.timeLabel = Label(m.timeLabel, "Time");
        v.time = Trim(m.hours) + ":" + Trim(m.minutes);
        v.entries[0] = m.rows[1];
        v.entries[1] = m.rows[2];
        v.cursor = cursor;
        return v;
    }

    // The clocks of the drawing now; `fresh`: something other than the texts changed since the last one.
    static Screens::TitleClock StyledClock(const Screens::TitleView &v, bool &fresh)
    {
        static u64 s_openedAt = 0, s_movedAt = 0;
        static int s_at = -1, s_from = -1;
        static u32 s_drawn = 0;
        static bool s_moving = false;
        const u64 now = NowMs();
        const int at = Screens::TitleChosen(v);
        if (s_menuNew)
        {
            s_openedAt = now;
            s_from = -1;
            s_at = at;
            fresh = true;
        }
        s_menuNew = false;
        if (at != s_at)
        {
            // Not while it comes in: the game's cursor is read a moment after its texts.
            s_from = now - s_openedAt < 250 ? -1 : s_at;
            s_at = at;
            s_movedAt = now;
            fresh = true;
        }
        const u32 drawn = UI::Design::FontEpoch() * 16u + (u32)GetSettings().uiStyle * 4u + GetSettings().menuMotion;
        if (drawn != s_drawn) fresh = true;
        s_drawn = drawn;
        Screens::TitleClock c;
        c.still = GetSettings().menuMotion == 2;
        c.reduced = GetSettings().reducedMotion;
        if (!c.still)
        {
            c.shown = (float)(now - s_openedAt) / 1000.f;
            c.moved = (float)(now - s_movedAt) / 1000.f;
            c.from = s_from;
        }
        const bool moving = Screens::TitleMenuMoving(c);
        if (moving || s_moving) fresh = true;       // and once more, at rest
        s_moving = moving;
        return c;
    }

    // Taps on the HD title menu (phones without a controller: the on-screen buttons sit behind
    // the title; tester, Galaxy S23 Ultra). A tap on a row moves the cursor to it, a tap on the
    // chosen row picks it (Continue is chosen first, so one tap goes into the save).
    static bool s_takesTaps = false;
    // A tap on another row moves the game's cursor all the way there; the next tap on it is A. (It went one row only: the
    // card tapped from Live Competition chose Mystery Gift.)
    static AnswerTap s_walk;
    static void PickRow(int hit, int cursor)
    {
        if (hit < 0)
            return;
        if (hit == cursor)
            ButtonsPress(Key::A, 3);
        else
            s_walk.Start(hit, false);
    }
    static void MenuTaps(bool shown, const TitleMenu &m, int cursor)
    {
        static bool s_was = false;
        static u32 s_after = 0;
        const bool take = shown && UI::Record::HostTapsOnPicture();
        if (take) s_after = 12;
        else if (s_after > 0) s_after--;
        s_takesTaps = take;
        CursorHideTouch(256, take || s_after > 0);
        const AnswerTap::Press press = s_walk.Step(take, cursor, 3);
        if (press == AnswerTap::Press::Up || press == AnswerTap::Press::Down)
            ButtonsPress(press == AnswerTap::Press::Up ? Key::DPadUp : Key::DPadDown, AnswerTap::PressFrames);
        u32 tx = 0, ty = 0;
        const bool touching = CaptureRealTouch(tx, ty);
        const bool began = touching && !s_was;
        s_was = touching;
        if (!take || !began || (MenuStyled() && (s_menuOpens || NowMs() - s_nameAt < NameTapMs)))
            return;
        float fx, fy;
        TouchToLayer(tx, ty, fx, fy);
        if (MenuStyled())
        {
            const Screens::TitleView v = StyledView(m, cursor);
            const int at = Screens::TitleHit(v, MenuHoney(), fx, fy);
            UI::Theme::Button button = UI::Theme::Button::A;
            s_lock.Lock();
            const bool hint = at < 0 && UI::Theme::HitPrompt(s_menuPrompts, (s32)fx, (s32)fy, button);
            s_lock.Unlock();
            if (hint)
                ButtonsPress(button == UI::Theme::Button::B ? Key::B : Key::A, 3);
            else
                PickRow(at, cursor);
            return;
        }
        // The rows as DrawMenu lays them out.
        const s32 x = MenuArea.x + 20, w = MenuArea.w - 40;
        s32 y = MenuArea.y + 4;
        int hit = -1;
        if (!m.player.empty())
        {
            if (fx >= x && fx < x + w && fy >= y - 4 && fy < y + 58 + 4) hit = 0;
            y += 58 + 8;
        }
        for (int i = 1; i <= 2 && hit < 0; i++)
        {
            if (m.rows[i].empty()) continue;
            if (fx >= x + 24 - 6 && fx < x + w - 24 + 6 && fy >= y - 3 && fy < y + 22 + 3) hit = i;
            y += 22 + 6;
        }
        PickRow(hit, cursor);
    }

    // Taps on PRESS START (phones): a tap presses Start, as a controller's Start or A does. Off
    // the HD menu the host held every tap back from the game (its bottom screen is hidden), so on
    // a phone without the on-screen buttons (some report a built-in controller) nothing got past
    // the title (a player, Galaxy S23 Ultra, beta.8). PC and Mac clicks already press A there
    // ("rotom talk"); this covers every host that maps taps onto the picture.
    static bool s_startTakes = false;
    static void StartTaps(bool shown)
    {
        static bool s_was = false;
        static u32 s_after = 0;
        const bool take = shown && UI::Record::HostTapsOnPicture();
        if (take) s_after = 12;
        else if (s_after > 0) s_after--;
        s_startTakes = take;
        CursorHideTouch(2048, take || s_after > 0);
        u32 tx = 0, ty = 0;
        const bool touching = CaptureRealTouch(tx, ty);
        const bool began = touching && !s_was;
        s_was = touching;
        if (take && began)
            ButtonsPress(Key::Start, 4);
    }

    bool TitleMenuTakesTaps(void) { return s_takesTaps || s_startTakes; }

    static bool s_tapsRan = false;   // MenuTaps ran this frame (the menu branch)

    // Quick reset: on until the game is back in the field (or B, a new game, 60 s).
    static bool s_quick = false;
    static u64 s_quickUntil = 0, s_quickPush = 0;
    void TitleScreenQuickReset(bool on)
    {
        s_quick = on;
        s_quickUntil = NowMs() + 60000;
        s_quickPush = 0;
    }

    // One frame of a quick reset; true while it runs (the title stays hidden meanwhile).
    static bool QuickResetStep(const std::string &scene, u32 held)
    {
        if (!s_quick)
            return false;
        const u64 now = NowMs();
        if ((held & Key::B) || now > s_quickUntil || scene == "LangSelect"
            || (!scene.empty() && scene != "TitleMenu"))
        {
            s_quick = false;      // back in the game (or cancelled): normal from here
            return false;
        }
        if (now - s_quickPush >= (scene.empty() ? 450u : 700u))
        {
            // The opening and the game's title move on with Start; Continue (the first row) with A.
            ButtonsPress(scene.empty() ? Key::Start : Key::A, 4);
            s_quickPush = now;
        }
        return true;
    }
    static void TitleScreenUpdateInner(const std::string &scene);

    // Something of ours stands in front of the title (the first-time setup): the sky with the small logo
    // stays, and the game gets no buttons and no taps. Letting go: only once every button is up, so the press
    // that ends it is not the game's.
    static volatile bool s_holdWant = false;
    static bool s_holding = false;
    void TitleScreenHold(bool on) { s_holdWant = on; }
    bool TitleScreenHeld(void) { return s_holding; }
    // With no save the game has no title: it opens on "Play the game in" (LangSelect), so there too.
    static void HoldStep(const std::string &scene)
    {
        const bool front = ((s_active && !s_leaving) || (scene == "LangSelect" && UI::Record::HostActive())) && !s_quick;
        InputModalScope ours;
        u32 tx = 0, ty = 0;
        if (s_holdWant && front && !s_holding)
        {
            s_holding = true;
            InputModalOpen();
        }
        else if (s_holding && (!front || (!s_holdWant && CaptureRealHeld() == 0 && !CaptureRealTouch(tx, ty))))
        {
            s_holding = false;
            InputModalClose();
        }
        CursorHideTouch(1u << 28, s_holding);   // 32768 (1u << 15) is the Plaza cards'
    }

    void TitleScreenUpdate(const std::string &scene)
    {
        s_tapsRan = false;
        TitleScreenUpdateInner(scene);
        if (!s_tapsRan)
            MenuTaps(false, TitleMenu(), 0);   // off the menu: taps go back to whoever takes them
        HoldStep(scene);
        StartTaps(s_active && !s_leaving && !s_quick && !s_holding);
    }

    static void TitleScreenUpdateInner(const std::string &scene)
    {
        const u32 held = ButtonsGameHeld();
        const u32 pressed = held & ~s_prevHeld;
        s_prevHeld = held;
        if (QuickResetStep(scene, held & ~(Key::Start | Key::A)))
        {
            s_active = s_leaving = false;
            s_show = s_showMenu = s_showLeaving = s_showCard = false;
            s_menuSince = 0;
            return;
        }

        if (!scene.empty())
        {
            if (scene != s_lastScene)
                s_backFromMenu = false;
            s_lastScene = scene;
            if (scene == "TitleMenu")
            {
                if (pressed & Key::B)
                    s_backFromMenu = true;
                else if (pressed & (Key::A | Key::Start))
                    s_backFromMenu = false;
            }
            else
                s_backFromMenu = false;
            s_bootPhase = false;
            s_active = s_leaving = false;
            if (scene == "TitleMenu" && UI::Record::HostActive())
            {
                TitleMenu now;
                const bool read = TitleMenuText(now);
                const bool standIn = read && Screens::TitleStandIn(now.rows[0]);
                const bool have = read && !standIn;
                s_menuStandIn = standIn;
                // Rows by the cursor's height: Continue about 32, then the buttons below.
                int cursor = s_menuCursor;
                if (now.cursorFresh)
                    cursor = now.cursorY > -20.f ? 0 : (now.cursorY > -84.f ? 1 : 2);
                if (s_menuSince == 0)
                {
                    s_menuSince = NowMs();
                    s_menuOpens = true;
                }
                const UI::AssetsState assets = UI::AssetsStatus();
                const bool wait = (assets == UI::AssetsState::NotStarted || assets == UI::AssetsState::Loading)
                                  && !UI::Theme::UsingGameFont() && NowMs() - s_menuSince < FontWaitMs;
                if (s_menu.player.empty() && !now.player.empty()) s_nameAt = NowMs();
                if (have && !s_lock.TryLock())   // CTRPF: TryLock() returns false when it got the lock
                {
                    // Opening, or the save turns up a moment after the rest: it comes in (the styled looks).
                    if (s_menuOpens || (s_menu.player.empty() && !now.player.empty() && NowMs() - s_menuSince < 1000))
                        s_menuNew = true;
                    if (wait != s_menuWaitFont) { s_menuWaitFont = wait; s_menuDirty = true; }
                    static bool s_hadFont = false;
                    const bool font = UI::Theme::UsingGameFont();
                    if (font != s_hadFont) { s_hadFont = font; s_menuDirty = true; }
                    if (cursor != s_menuCursor || now.player != s_menu.player || now.place != s_menu.place
                        || now.hours != s_menu.hours || now.minutes != s_menu.minutes || now.dex != s_menu.dex
                        || now.dexLabel != s_menu.dexLabel || now.timeLabel != s_menu.timeLabel
                        || now.rows[1] != s_menu.rows[1] || now.rows[2] != s_menu.rows[2] || now.rows[0] != s_menu.rows[0])
                    {
                        s_menu = now;
                        s_menuCursor = cursor;
                        s_menuDirty = true;
                    }
                    // Not without the save's name (at most a second): without the card the entries stood higher, and the
                    // first of them looked chosen while the game's cursor was on Continue.
                    s_menuOpens = now.player.empty() && NowMs() - s_menuSince < 1000;
                    s_lock.Unlock();
                }
                const bool asks = standIn && NowMs() - s_menuSince >= StandInMs;
                if (asks)
                    s_backFromMenu = true;   // after its question the game goes back to its title, whatever was answered
                s_show = have || (standIn && !asks);
                s_showMenu = s_show;
                s_showLeaving = false;
                MenuTaps(have && !s_menuWaitFont, now, cursor);
                s_tapsRan = true;
                return;
            }
        }
        else
        {
            const bool want = UI::Record::HostActive() && (s_bootPhase || s_backFromMenu);
            if (want && !s_active)
            {
                s_active = true;
                s_leaving = false;
            }
            else if (!want)
                s_active = s_leaving = false;
            if (s_active && !s_leaving && !s_holding && !s_holdWant && (pressed & (Key::Start | Key::A)))
            {
                s_leaving = true;
                s_leftAt = s_lastPush = NowMs();
                s_pushes = 0;
            }
            if (s_leaving)
            {
                const u64 now = NowMs();
                if (now - s_lastPush >= 1100 && s_pushes < 4)
                {
                    ButtonsPress(Key::Start, 4);
                    s_lastPush = now;
                    s_pushes++;
                }
                else if (s_pushes >= 4 && now - s_lastPush > 1500)
                    s_leaving = false;       // the game didn't move on: show the prompt again
            }
        }
        // The opening movie's game logo (a new game, after the name entry): the Stars Deluxe
        // logo card in its place (owner's decision, 28 Nov).
        const bool card = !s_active && scene == "main:0064787C" && IntroLogoShown();
        s_show = s_active || card || s_holding;
        s_showCard = card;
        s_showLeaving = s_leaving && !card;
        s_showMenu = false;
        s_menuSince = 0;
    }

    static std::string Trim(const std::string &t)
    {
        size_t a = t.find_first_not_of(' '), b = t.find_last_not_of(' ');
        return a == std::string::npos ? std::string() : t.substr(a, b - a + 1);
    }
    // A game label without its colon ("Pok\xC3\xA9dex:", "Temps de jeu :"), or the fallback.
    static std::string Label(const std::string &game, const char *fallback)
    {
        std::string t = Trim(game);
        while (!t.empty() && (t.back() == ':' || t.back() == ' ')) t.pop_back();
        if (t.size() >= 3 && t.compare(t.size() - 3, 3, "\xEF\xBC\x9A") == 0) t = Trim(t.substr(0, t.size() - 3));  // full-width colon
        return t.empty() ? std::string(fallback) : t;
    }

    // A glass panel in the title's palette: deep navy to violet, a thin light edge.
    static void Glass(UI::Canvas &canvas, const UI::Rect &r, s32 radius)
    {
        canvas.Shadow(r, radius);
        if (!canvas.Gradient(r, radius, UI::Rgb(0x1A, 0x1F, 0x4A, 0xD8), UI::Rgb(0x14, 0x17, 0x3C, 0xD8),
                             UI::Rgb(0x1E, 0x14, 0x40, 0xD8)))
            canvas.FillRoundRect(r, radius, UI::Rgb(0x16, 0x1A, 0x40, 0xD8));
        canvas.StrokeRoundRect(r, radius, UI::Rgb(0xD8, 0xCC, 0xFF, 0x38), 1);
    }

    // The selection: a thin gold rim with a soft glow and a small gold star at the left, gliding
    // between the card and the rows (one tag).
    static void Selected(UI::Canvas &canvas, const UI::Rect &r, s32 radius)
    {
        canvas.Tag(701, 120);
        canvas.StrokeRoundRect(UI::Rect{ r.x - 2, r.y - 2, r.w + 4, r.h + 4 }, radius + 2, UI::Rgb(0xFF, 0xC9, 0x3C, 0x40), 3);
        canvas.Tag(702, 120);
        canvas.StrokeRoundRect(r, radius, UI::Rgb(0xFF, 0xD8, 0x6A, 0xF0), 1);
        const float cx = (float)r.x + 1, cy = (float)r.y + r.h / 2.f, d = 4.f;
        canvas.Tag(703, 120);
        canvas.FillTriangle(cx - d, cy, cx, cy - d, cx + d, cy, UI::Rgb(0xFF, 0xD8, 0x6A));
        canvas.Tag(704, 120);
        canvas.FillTriangle(cx - d, cy, cx, cy + d, cx + d, cy, UI::Rgb(0xFF, 0xD8, 0x6A));
    }

    static void DrawMenu(UI::Canvas &canvas)
    {
        namespace T = UI::Theme;
        canvas.Page(70);
        if (s_debugNoMenu) return;
        const TitleMenu &m = s_menu;
        // Before the game font loads (a moment after the menu opens) the host's wider fallback
        // font is fitted to the boxes; with the game font the plugin's own measure is right.
        const bool loose = !T::UsingGameFont();
        const s32 x = MenuArea.x + 20, w = MenuArea.w - 40;
        s32 y = MenuArea.y + 4;
        // The report card: who, where, how far, how long.
        if (!m.player.empty())
        {
            const UI::Rect card = { x, y, w, 58 };
            canvas.Group(71);
            Glass(canvas, card, 12);
            T::TextStyle label;
            label.size = T::TextSize::Small;
            label.color = UI::Rgb(0xFF, 0xD8, 0x6A);
            label.fit = loose;
            T::DrawText(canvas, m.rows[0].empty() ? std::string("Continue") : m.rows[0],
                        UI::Rect{ card.x + 14, card.y + 5, 110, 14 }, label);
            T::TextStyle name;
            name.color = T::WindowText;
            name.fit = loose;
            T::DrawText(canvas, m.player, UI::Rect{ card.x + 14, card.y + 20, 120, 18 }, name);
            T::TextStyle place;
            place.size = T::TextSize::Small;
            place.color = UI::Rgb(0x9F, 0xE6, 0xE2);
            place.fit = loose;
            T::DrawText(canvas, m.place, UI::Rect{ card.x + 14, card.y + 39, 120, 14 }, place);
            // A thin divider, then the numbers on the right.
            canvas.FillRect(UI::Rect{ card.x + 140, card.y + 10, 1, card.h - 20 }, UI::Rgb(0xFF, 0xFF, 0xFF, 0x22));
            T::TextStyle key;
            key.size = T::TextSize::Small;
            key.color = UI::Rgb(0xC8, 0xC4, 0xE8, 0xB0);
            key.fit = loose;
            T::TextStyle value;
            value.size = T::TextSize::Small;
            value.color = T::WindowText;
            value.align = UI::Align::Right;
            value.fit = loose;
            // The labels in the game's own words (its language); the values right-aligned after
            // them. No Pokédex yet (a new save): only the play time, centred on the card.
            key.fit = true;
            // The values' column is as wide as the longer value needs (a 999:59 play time cut to
            // "999:5..." in the game's font), at least 36.
            const bool dex = !Trim(m.dex).empty();
            const std::string time = Trim(m.hours) + ":" + Trim(m.minutes);
            s32 vw = T::MeasureText(time, T::TextSize::Small) + 2;
            if (dex && T::MeasureText(Trim(m.dex), T::TextSize::Small) + 2 > vw)
                vw = T::MeasureText(Trim(m.dex), T::TextSize::Small) + 2;
            if (vw < 36) vw = 36;
            const s32 kx = card.x + 152, vx = card.Right() - 14 - vw, kw = vx - 4 - kx;
            const s32 timeY = dex ? card.y + 32 : card.y + 22;
            if (dex)
            {
                T::DrawText(canvas, Label(m.dexLabel, "Pok\xC3\xA9" "dex"), UI::Rect{ kx, card.y + 13, kw, 14 }, key);
                T::DrawText(canvas, Trim(m.dex), UI::Rect{ vx, card.y + 13, vw, 14 }, value);
            }
            T::DrawText(canvas, Label(m.timeLabel, "Time"), UI::Rect{ kx, timeY, kw, 14 }, key);
            T::DrawText(canvas, time, UI::Rect{ vx, timeY, vw, 14 }, value);
            if (s_menuCursor == 0)
                Selected(canvas, card, 12);
            y += 58 + 8;
        }
        for (int i = 1; i <= 2; i++)
        {
            if (m.rows[i].empty()) continue;
            canvas.Group((u16)(71 + i));
            const UI::Rect row = { x + 24, y, w - 48, 22 };
            Glass(canvas, row, 11);
            T::TextStyle text;
            text.color = s_menuCursor == i ? UI::Rgb(0xFF, 0xE4, 0x9A) : T::WindowText;
            text.align = UI::Align::Center;
            text.fit = loose;
            T::DrawText(canvas, m.rows[i], UI::Rect{ row.x + 16, row.y + 2, row.w - 32, 18 }, text);
            if (s_menuCursor == i)
                Selected(canvas, row, 11);
            y += 22 + 6;
        }
        canvas.Group(0);
    }


    bool TitleScreenShown(void) { return s_show; }
    bool TitleScreenWaits(void) { return s_active && !s_leaving && !s_quick; }

    std::string TitleScreenDebug(void)
    {
        TitleMenu m;
        const bool have = TitleMenuText(m);
        return Utils::Format("title: active %d held %d show %d menu %d leaving %d | have %d player '%s' place '%s' dex '%s' time '%s:%s' rows '%s' '%s' '%s' cursorY %.1f fresh %d -> %d | draws %lu records %lu dirty %d",
                             (int)s_active, (int)s_holding, (int)s_show, (int)s_showMenu, (int)s_showLeaving, (int)have, m.player.c_str(), m.place.c_str(),
                             m.dex.c_str(), m.hours.c_str(), m.minutes.c_str(), m.rows[0].c_str(), m.rows[1].c_str(),
                             m.rows[2].c_str(), m.cursorY, (int)m.cursorFresh, s_menuCursor,
                             (unsigned long)s_menuDraws, (unsigned long)s_menuRecords, (int)s_menuDirty);
    }

    bool TitleScreenOnScreen(const Screen &screen)
    {
        if (!screen.IsTop)
            return false;
        if (!s_show || !UI::Record::HostActive())
        {
            s_layer.Hide();
            s_menuLayer.Hide();
            return false;
        }
        static bool drawnLeaving = false, drawnMenu = false, drawnSetup = false;
        const UI::Surface fb = SurfaceFromScreen(screen);
        static bool drawnCard = false;
        const bool setup = s_holding;                   // the first-time setup stands in front (the apps hide their version number)
        const bool sky = s_showMenu || setup;           // the small logo, and room under it
        bool fresh = drawnLeaving != s_showLeaving || drawnMenu != sky || drawnCard != s_showCard || drawnSetup != setup;
        if (!s_layer.Matches(fb))
        {
            s_layer.Setup(fb, Area, 0, nullptr, 0);
            fresh = true;
        }
        if (fresh)
        {
            UI::Canvas canvas = s_layer.Begin();
            if (canvas.Recording())
                canvas.ArtScene(Area, UI::Record::ArtTitle,
                                (s_showLeaving ? (u32)UI::Record::ArtLeaving : 0u) | (sky ? (u32)UI::Record::ArtMenu : 0u)
                                    | (s_showCard ? (u32)UI::Record::ArtCard : 0u) | (setup ? (u32)UI::Record::ArtSetup : 0u));
            drawnLeaving = s_showLeaving;
            drawnCard = s_showCard;
            drawnMenu = sky;
            drawnSetup = setup;
        }
        s_layer.Present(fb);
        const bool styled = MenuStyled();
        if (!s_showMenu || s_menuWaitFont || s_menuStandIn || (styled && s_menuOpens))
            s_menuLayer.Hide();
        else if (!s_lock.TryLock())
        {
            bool menuFresh = s_menuDirty;
            static bool drawnStyled = false;
            if (!s_menuLayer.Matches(fb) || drawnStyled != styled)
            {
                s_menuLayer.Setup(fb, styled ? Screens::TitleMenuBox() : MenuArea, 0, nullptr, 0);
                menuFresh = true;
            }
            drawnStyled = styled;
            Screens::TitleView view;
            Screens::TitleClock clock;
            if (styled)
            {
                view = StyledView(s_menu, s_menuCursor);
                clock = StyledClock(view, menuFresh);
            }
            if (menuFresh)
            {
                UI::Canvas canvas = s_menuLayer.Begin();
                s_menuDraws++;
                if (canvas.Recording())
                {
                    if (styled)
                    {
                        std::vector<UI::Theme::PromptHit> hits;
                        UI::Theme::CapturePrompts(&hits);
                        Screens::DrawTitleMenu(canvas, view, MenuHoney(), clock);
                        UI::Theme::CapturePrompts(nullptr);
                        s_menuPrompts.swap(hits);
                    }
                    else
                        DrawMenu(canvas);
                    s_menuRecords++;
                }
                s_menuDirty = false;
            }
            s_menuLayer.Present(fb);
            s_lock.Unlock();
        }
        return false;
    }
}
