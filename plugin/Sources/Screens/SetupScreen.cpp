#include "Screens/SetupScreen.hpp"

#include <3ds.h>

#include <cstdio>

#include "Buttons.hpp"
#include "Cursor.hpp"
#include "InputCapture.hpp"
#include "Lang.hpp"
#include "Screens/FirstSetup.hpp"
#include "Screens/SetupStart.hpp"
#include "Screens/Dialogue.hpp"
#include "Screens/StarsMenu.hpp"
#include "Settings.hpp"
#include "SettingsMenu.hpp"
#include "UI/Assets.hpp"
#include "UI/Design.hpp"
#include "UI/Device.hpp"
#include "UI/Layer.hpp"
#include "UI/Record.hpp"
#include "Widescreen.hpp"

namespace OneScreen
{
    using namespace CTRPluginFramework;
    namespace SM = SettingsMenu;
    using Screens::SetupKey;
    using Screens::SetupPage;

    static constexpr u32 TouchOwner = 1u << 17;     // CursorHideTouch (another screen has 1 << 16)
    static constexpr UI::Rect Whole = { 0, 0, 400, 240 };

    static Mutex s_lock;                            // the pages: main loop and drawing
    static Screens::FirstSetup s_setup;
    static Screens::SetupFontWait s_fontWait;       // plugin thread
    static Screens::LetGo s_letGo;                  // plugin thread: it has gone, the pad is still ours
    static volatile bool s_waiting = false;         // up, but the first page waits for the game's font: only the sky
    static volatile bool s_up = false, s_done = false;
    static Screens::SetupVeil s_veil;               // under s_lock
    static volatile bool s_skyUp = false;
    static bool s_touching = false;
    static UI::Layer s_sky, s_layer;

    static char s_ownLanguage[sizeof(Settings::language)];      // from before the setup
    // In use, not saved. The battle's size and the picture's shape only show in the preview: no battle is up, and the app
    // takes the shape from the file.
    static void Show(SetupPage page, int option)
    {
        Settings s = GetSettings();
        if (page == SetupPage::Hello)
        {
            const char *code = option == Screens::SetupOwn ? s_ownLanguage : SM::LanguageCode(option);
            std::snprintf(s.language, sizeof(s.language), "%s", code != nullptr ? code : "");
            SetSettings(s);
            Lang::SetOverride(s.language);
        }
        else if (page == SetupPage::Look || page == SetupPage::Font)
        {
            if (!SM::Set(s, Screens::SetupRow(page), Screens::SetupRowValue(page, option))) return;
            SetSettings(s);
            if (page == SetupPage::Font)
            {
                UI::Design::SetGameFont(s.gameFont);
                s_fontWait.Turned();
            }
        }
    }

    // The settings menu's own setters: they save, too.
    static void Save(SetupPage page, int option)
    {
        if (page == SetupPage::Hello) SM::g_language(option);
        else SM::g_apply(Screens::SetupRow(page), Screens::SetupRowValue(page, option));
    }

    // `answered`: by Play or Skip. The app going away is no answer: the setup may come again.
    static void Gone(bool answered)
    {
        s_up = false;
        s_done = answered;
        s_waiting = false;
        if (s_fontWait.Late()) UI::Design::SetGameFont(GetSettings().gameFont);
        s_fontWait.Turned();
        s_letGo.Start();
        TitleScreenHold(false);     // the title's sky and hold (TitleScreen.cpp) end once every button is up, as LetGo's
    }

    bool SetupScreenOpen(bool shapes)
    {
        // Not under the Stars menu (Select on the way here): both took every press, and its end gave the pad back too early. The box
        // or the title waits, so the setup comes once it is closed.
        if (StarsMenuShowing()) return false;
        if (s_up || s_letGo.On() || SM::g_apply == nullptr || SM::g_language == nullptr || !UI::Record::HostActive()) return false;
        s_lock.Lock();
        Screens::FirstSetup::Hooks hooks;
        hooks.show = Show;
        hooks.save = Save;
        std::snprintf(s_ownLanguage, sizeof(s_ownLanguage), "%s", GetSettings().language);
        s_setup.Open(GetSettings(), shapes, hooks);
        s_veil.Open(!TitleScreenShown(), GetSettings().menuMotion == 2);
        s_skyUp = s_veil.Sky();
        s_lock.Unlock();
        s_done = false;
        s_touching = true;      // a finger that is down already isn't a tap
        InputModalOpen();       // the game and all other screens get nothing until it closes
        CursorHideTouch(TouchOwner, true);
        TitleScreenHold(true);  // on the title (or the language screen): the sky with the small logo stays behind us
        UI::RequestAssets();
        s_fontWait.Start(GetSettings().gameFont, (u32)osGetTime());
        s_waiting = true;
        s_up = true;
        return true;
    }

    // Is there a save? Only looks, once, and only while our app runs the game. FS service: the plugin's own session.
    static Screens::SetupMoment::Save LookForSave(std::string &log)
    {
        Handle file = 0;
        const Result res = FSUSER_OpenFileDirectly(&file, ARCHIVE_SAVEDATA, fsMakePath(PATH_EMPTY, ""),
                                                   fsMakePath(PATH_ASCII, "/main"), FS_OPEN_READ, 0);
        if (R_SUCCEEDED(res)) FSFILE_Close(file);
        log = Utils::Format("setup: %s (0x%08lX)", R_SUCCEEDED(res) ? "there is a save" : "no save", (unsigned long)res);
        return R_SUCCEEDED(res) ? Screens::SetupMoment::There : Screens::SetupMoment::None;
    }

    // The game shows a message of its own, whichever box it uses.
    static bool MessageUp(void)
    {
        std::string line1, line2, name;
        return IntroMessageLines(line1, line2) || FieldDialogueLines(line1, line2, name) || DialogueNow(line1, line2);
    }

    std::string SetupStartFrame(const std::string &scene, bool marked, bool title)
    {
        static Screens::SetupMoment s_moment;
        std::string log;
        if (marked) return log;
        // A new player's setup: over the first box after the game's language screens. For another moment, this is the place.
        static Screens::NewGameBox s_box;
        // That box comes up while the scene is still the language screen's, which shows no message otherwise.
        const bool message = MessageUp();
        const bool box = s_box.Step(scene == "LangSelect" && !message, title || scene == "TitleMenu" || scene == "FieldRo", message);
        static bool s_boxWas = false;
        if (box && !s_boxWas) log = "setup: the first box after the language screen, scene \"" + scene + "\"";
        s_boxWas = box;
        s_moment.marked = marked;
        s_moment.host = UI::Record::HostDrawsSlices();
        s_moment.title = title;
        s_moment.newGame = box;
        s_moment.up = SetupScreenUp();
        if (s_moment.up || !s_moment.host) return log;
        if (s_moment.save == Screens::SetupMoment::Unknown)
        {
            std::string found;
            s_moment.save = LookForSave(found);
            log += (log.empty() ? "" : ", ") + found;
        }
        // The game only shows its language screen without a save. The file says nothing: the game makes an empty one at its
        // start, before anybody can look (Thor, 23 Dec).
        if (scene == "LangSelect") s_moment.save = Screens::SetupMoment::None;
        if (Screens::SetupOpens(s_moment) && SetupScreenOpen(UI::Record::HostFollowsAspect() && UI::Record::HostWide()))
            log += std::string(log.empty() ? "" : ", ") + "setup: opened " + (s_moment.title ? "on the title" : "over the first box");
        return log;
    }

    bool SetupScreenUp(void) { return s_up || s_letGo.On(); }
    bool SetupScreenHidesGame(void) { return s_up && s_skyUp; }

    bool SetupScreenDone(void)
    {
        const bool done = s_done;
        s_done = false;
        return done;
    }

    std::string SetupScreenFrame(void)
    {
        if (!s_up)
        {
            const InputModalScope mine;
            u32 x = 0, y = 0;
            // The title's hold lets the lock go by itself when the title goes away: until all is up it stays ours.
            if (s_letGo.On()) InputModalOpen();
            if (s_letGo.Step(CaptureRealHeld(), CaptureRealTouch(x, y)))
            {
                CursorHideTouch(TouchOwner, false);
                InputModalClose();
            }
            return "";
        }
        if (!UI::Record::HostActive())      // the app went away: never hold the pad for a screen nobody sees
        {
            const bool answered = s_setup.Leaving();
            s_lock.Lock();
            s_setup.Drop();                 // what was only tried out isn't kept
            s_lock.Unlock();
            Gone(answered);
            return "setup: closed (no app)";
        }
        InputModalOpen();       // (kept first: the pad stays ours while the sky comes)
        s_lock.Lock();
        s_veil.Step(1.f / 60.f);
        s_skyUp = s_veil.Sky();
        const bool coming = s_veil.Before();
        s_lock.Unlock();
        if (coming) return "";             // the sky comes first       // again each frame: the title's hold lets it go by itself when the title goes away
        if (s_waiting)
        {
            if (!s_fontWait.Step(UI::GameFontOrNull() != nullptr, (u32)osGetTime())) return "";
            if (s_fontWait.Late()) UI::Design::SetGameFont(false);
            s_waiting = false;
        }
        const InputModalScope mine;
        const u32 pressed = CaptureRealPressed();
        u32 tx = 0, ty = 0;
        const bool touching = CaptureRealTouch(tx, ty) && UI::Record::HostTapsOnPicture();

        s_lock.Lock();
        const SetupPage before = s_setup.View().page;
        const bool leaving = s_setup.Leaving();
        if (pressed & KEY_A) s_setup.Press(SetupKey::Next);
        else if (pressed & KEY_B) s_setup.Press(SetupKey::Back);
        else if (pressed & KEY_START) s_setup.Press(SetupKey::Skip);
        else if (pressed & (KEY_DUP | KEY_CPAD_UP)) s_setup.Press(SetupKey::Up);
        else if (pressed & (KEY_DDOWN | KEY_CPAD_DOWN)) s_setup.Press(SetupKey::Down);
        else if (pressed & (KEY_DLEFT | KEY_CPAD_LEFT)) s_setup.Press(SetupKey::Left);
        else if (pressed & (KEY_DRIGHT | KEY_CPAD_RIGHT)) s_setup.Press(SetupKey::Right);
        else if (touching && !s_touching)
        {
            float x = 0.f, y = 0.f;
            TouchToLayer(tx, ty, x, y);
            s_setup.Tap(x, y);
        }
        s_touching = touching;
        // "Follow the game (English)": the game's own language, read from the game, also while another one is chosen
        // (Thor, 2026-12-23). Nothing after it while the game hasn't set one, or has one we don't translate.
        {
            const int i = SM::LanguageIndex(Lang::GameCode().c_str());
            s_setup.Follows(i > 0 ? std::string(SM::LanguageName(i)) : std::string());
        }
        s_setup.GameFont(UI::GameFontOrNull() != nullptr);
        s_setup.Tick(1.f / 60.f, GetSettings().menuMotion);
        const SetupPage now = s_setup.View().page;
        const bool left = s_setup.Leaving();
        if (left && !leaving) s_veil.Leave(Screens::SetupOnSky(s_setup.View(), s_setup.Clock()), GetSettings().menuMotion == 2);
        s_skyUp = s_veil.Sky();
        const bool up = s_setup.Up() || s_veil.Moving();
        s_lock.Unlock();

        if (now != before && s_fontWait.Late())      // the font of the player's setting comes with a page, not in the middle of one
        {
            UI::Design::SetGameFont(GetSettings().gameFont);
            s_fontWait.Turned();
        }
        if (!up) Gone(true);
        if (left && !leaving) return now == SetupPage::Done ? "setup: finished" : "setup: skipped on page " + std::to_string((int)now + 1);
        return now != before ? "setup: page " + std::to_string((int)now + 1) : std::string();
    }

    bool SetupScreenOnScreen(const Screen &screen)
    {
        if (!screen.IsTop) return false;
        if (!s_up || !UI::Record::HostActive())
        {
            s_layer.Hide();
            s_sky.Hide();
            return false;
        }
        const UI::Surface fb = SurfaceFromScreen(screen);
        // The night sky with the small logo. The app draws it once, under all layers, for the first list that asks for it:
        // while the title is up, it is the title's.
        if (TitleScreenShown() || !s_skyUp) s_sky.Hide();
        else
        {
            if (!s_sky.Matches(fb))
            {
                s_sky.Setup(fb, Whole, 0, nullptr, 0);
                UI::Canvas canvas = s_sky.Begin();
                if (canvas.Recording()) canvas.ArtScene(Whole, UI::Record::ArtTitle, UI::Record::ArtMenu | UI::Record::ArtSetup);
            }
            s_sky.Present(fb);
        }
        static bool s_empty = false;             // nothing on the layer: only the sky
        if (!s_lock.TryLock())           // CTRPF: false when it got the lock
        {
            const bool page = !s_waiting;
            const float veil = s_veil.Level();
            s_empty = !page && veil <= 0.f;
            // Also drawn again when a language or a font has loaded, or the picture gets another shape.
            static std::string drawnLang;
            static u32 drawnFont = 0;
            static float drawnRight = 0.f, drawnVeil = 0.f;
            static bool drawnPage = false;
            const std::string lang = Lang::Code();
            const u32 font = UI::Design::FontEpoch();
            const float right = UI::Design::PictureRight();
            bool fresh = s_setup.TakeRedraw() || lang != drawnLang || font != drawnFont || right != drawnRight || veil != drawnVeil || page != drawnPage;
            if (!s_layer.Matches(fb))
            {
                s_layer.Setup(fb, Screens::SetupBox(), 0, nullptr, 0);
                fresh = true;
            }
            if (fresh)
            {
                UI::Canvas canvas = s_layer.Begin();
                if (canvas.Recording()) Screens::DrawSetup(canvas, s_setup.View(), s_setup.Clock(), veil, page);
                drawnVeil = veil;
                drawnPage = page;
                drawnLang = lang;
                drawnFont = font;
                drawnRight = right;
            }
            s_lock.Unlock();
        }
        if (s_empty)
        {
            s_layer.Hide();
            return false;
        }
        s_layer.SetLevel(2);        // over whatever else is up
        s_layer.Present(fb);
        return false;
    }
}
