#pragma once
// Taps on what a screen has drawn: its button hints and its rows, one DrawnTaps per screen. The drawing puts them on a TapSheet;
// the plugin thread calls Frame every frame, which presses the game's keys. Shares its rules with the other screens: AnswerTap
// walks the game's cursor and looks where it is, TapGuard keeps the second half of a double tap from answering what comes next.
#include <vector>

#include "ActionQueue.hpp"
#include "Buttons.hpp"
#include "Cursor.hpp"
#include "Panel.hpp"
#include "Screens/AnswerTap.hpp"
#include "Screens/PromptTaps.hpp"
#include "UI/Device.hpp"
#include "UI/Record.hpp"
#include "UI/Theme.hpp"

namespace OneScreen
{
    // What one layer drew last. Under the screen's own lock.
    struct TapSheet
    {
        std::vector<UI::Theme::PromptHit> hints;
        std::vector<UI::Theme::RowHit> rows;
        void Clear(void) { hints.clear(); rows.clear(); }
        void Add(const TapSheet &o)
        {
            hints.insert(hints.end(), o.hints.begin(), o.hints.end());
            rows.insert(rows.end(), o.rows.begin(), o.rows.end());
        }
        // Around a layer's drawing.
        struct Pen
        {
            explicit Pen(TapSheet &s) { s.Clear(); UI::Theme::CapturePrompts(&s.hints); UI::Theme::CaptureRows(&s.rows); }
            ~Pen() { UI::Theme::CapturePrompts(nullptr); UI::Theme::CaptureRows(nullptr); }
            Pen(const Pen &) = delete;
            Pen &operator=(const Pen &) = delete;
        };
    };

    // A row with this added is a tab: the game's cursor for it goes left and right.
    static constexpr int TapsTab = 100;

    struct TapCursor { int row = -1, rows = 0, tab = -1, tabs = 0; bool atOnce = false; };      // atOnce: one tap picks a row (Yes / No)

    class DrawnTaps
    {
    public:
        explicit DrawnTaps(UI::u32 owner) : m_owner(owner) {}
        bool Takes(void) const { return m_takes; }
        // The game still gets no touch: Frame has to go on until this is over, or the touch stays hidden for good.
        bool Holds(void) const { return m_takes || m_hides; }

        // `up`: the screen is there; `question`: any number that changes with what it asks.
        void Frame(bool up, const TapSheet &sheet, UI::u32 question, const TapCursor &at)
        {
            m_takes = up && UI::Record::HostTapsOnPicture() && GetPanelMode() == PanelMode::Off;
            // Hidden from the game a little longer: the host's own block comes back within a few frames.
            if (m_takes) m_after = 12;
            else if (m_after > 0) m_after--;
            const bool hide = m_takes || m_after > 0;
            if (hide || m_hides) CursorHideTouch(m_owner, hide);
            m_hides = hide;
            UI::u32 tx = 0, ty = 0;
            const bool touching = CaptureRealTouch(tx, ty), began = touching && !m_touching;
            m_touching = touching;
            if (!m_takes)
            {
                m_guard.Forget();
                m_row.Cancel();
                m_tab.Cancel();
                m_quiet = 0;
                return;
            }
            if (question != m_question) { m_row.Cancel(); m_tab.Cancel(); m_quiet = 0; }
            m_question = question;
            if (m_quiet > 0) m_quiet--;
            const bool settled = m_guard.Settled(question, (UI::u32)osGetTime());
            Walk(m_row.Step(true, at.row, at.rows), false);
            Walk(m_tab.Step(true, at.tab, at.tabs), true);
            if (!began || !settled || m_quiet > 0 || m_row.Active() || m_tab.Active()) return;
            float x = 0.f, y = 0.f;
            TouchToLayer(tx, ty, x, y);
            UI::Theme::Button b;
            if (UI::Theme::HitPrompt(sheet.hints, (UI::s32)x, (UI::s32)y, b)) { Press(b); return; }
            const int row = UI::Theme::HitRow(sheet.rows, (UI::s32)x, (UI::s32)y);
            if (row >= TapsTab) m_tab.Start(row - TapsTab, false);
            else if (row >= 0) m_row.Start(row, at.atOnce || row == at.row);
        }

        static UI::u32 KeyOf(UI::Theme::Button b)
        {
            using UI::Theme::Button;
            using namespace CTRPluginFramework;
            return b == Button::A ? (UI::u32)Key::A : b == Button::B ? (UI::u32)Key::B : b == Button::X ? (UI::u32)Key::X
                   : b == Button::Y ? (UI::u32)Key::Y : b == Button::L ? (UI::u32)Key::L : b == Button::R ? (UI::u32)Key::R : 0u;
        }

    private:
        void Press(UI::Theme::Button b)
        {
            const UI::u32 key = KeyOf(b);
            if (key == 0) return;
            ButtonsPress(key, 3);
            // The same hint again before the game has answered: once is enough. L and R may go on.
            if (b != UI::Theme::Button::L && b != UI::Theme::Button::R) m_quiet = 30;
        }
        void Walk(AnswerTap::Press p, bool across)
        {
            using namespace CTRPluginFramework;
            if (p == AnswerTap::Press::None) return;
            const bool on = p == AnswerTap::Press::Down;
            ButtonsPress(p == AnswerTap::Press::A ? (UI::u32)Key::A
                         : across ? (on ? (UI::u32)Key::DPadRight : (UI::u32)Key::DPadLeft)
                                  : (on ? (UI::u32)Key::DPadDown : (UI::u32)Key::DPadUp), AnswerTap::PressFrames);
            if (p == AnswerTap::Press::A) m_quiet = 30;
        }

        UI::u32 m_owner, m_question = 0;
        int m_after = 0, m_quiet = 0;
        bool m_takes = false, m_hides = false, m_touching = false;
        TapGuard m_guard;
        AnswerTap m_row, m_tab;
    };
}
