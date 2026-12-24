#pragma once
// The first-time setup's pages and settings: which page is up, where its cursor stands, what is tried
// out and what is saved. Screens/SetupStyled.hpp draws it, Screens/SetupScreen.cpp is the thin part that runs in the game.
// Pure code: tests/setup_styled_test.cpp builds it.
//
//   A setting is tried out while the cursor stands on it (Hooks::show) and saved when its page is left with Next
//   (Hooks::save), if the player changed it: a page only looked at leaves the settings file as it is. Back and Skip put
//   the open page back to what was saved last; the pages confirmed before stay.
#include "Screens/SetupStyled.hpp"
#include "SettingsMenu.hpp"

namespace OneScreen
{
namespace Screens
{
    enum class SetupKey : UI::u8 { Up, Down, Left, Right, Next, Back, Skip };

    // The settings row a page sets (Count: the menus' language, which has no row; the last page: none) and its values in
    // the order of the page's options.
    SettingsMenu::Row SetupRow(SetupPage page);
    int SetupRowValue(SetupPage page, int option);
    // The option the settings in use stand on; the first one for a value the page doesn't offer.
    int SetupOption(SetupPage page, const Settings &s);
    // The page offers the value in use. Not: one written into the file by hand (aspect = off, a language of the player's own).
    bool SetupOffers(SetupPage page, const Settings &s);

    constexpr int SetupOwn = -1;        // for Hooks::show: no option, the value from before the setup

    class FirstSetup
    {
    public:
        struct Hooks
        {
            // Use it from now on, don't save it. SetupOwn: the value from before the setup, which the page doesn't offer.
            void (*show)(SetupPage page, int option) = nullptr;
            void (*save)(SetupPage page, int option) = nullptr;     // save it (it is shown already)
        };

        // Up, on the first page, every cursor on the setting in use. `shapes`: there is a page for the picture's shape.
        void Open(const Settings &now, bool shapes, const Hooks &hooks);
        // Up: it takes the keys and the taps. Still up while it fades away after Skip or Play.
        bool Up(void) const { return m_up; }
        bool Leaving(void) const { return m_up && m_clock.leaving >= 0.f; }

        void Press(SetupKey key);
        static constexpr float TurnedTapTime = 0.4f;    // for so long a new page takes no tap (its keys work at once)
        void Tap(float x, float y);     // a layer px
        // The clocks go on by `dt` seconds. `motion`: Menu Motion as the settings hold it (0 full, 1 reduced, 2 off).
        void Tick(float dt, int motion);
        // Something changed since the last call, or still moves: draw again.
        bool TakeRedraw(void);
        // The app went away under it: the open page goes back as with Skip, and it is gone at once.
        void Drop(void);
        void GameFont(bool loaded);                     // the game's own font is there (every frame)
        void Follows(const std::string &language);      // the name of the language the game itself is in

        const SetupView &View(void) const { return m_view; }
        const SetupClock &Clock(void) const { return m_clock; }

    private:
        int &At(SetupPage page) { return m_view.at[(int)page]; }
        void Move(int option);
        void Turn(int by);
        void PutBack(void);
        void Leave(void);

        SetupView m_view;
        SetupClock m_clock;
        Hooks m_hooks;
        int m_saved[(int)SetupPage::Count] = {};
        bool m_own[(int)SetupPage::Count] = {};     // the setting has a value the page doesn't offer: the option it stands on isn't it
        bool m_tried = false;                       // the open page's cursor has moved: with m_own, that option was chosen after all
        bool m_up = false, m_dirty = false, m_moved = false;
    };
}
}
