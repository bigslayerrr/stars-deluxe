#include "Screens/FirstSetup.hpp"

#include <algorithm>
#include <cmath>

namespace OneScreen
{
namespace Screens
{
    namespace SM = SettingsMenu;

    SM::Row SetupRow(SetupPage page)
    {
        switch (page)
        {
        case SetupPage::Look: return SM::Row::UiStyle;
        case SetupPage::Font: return SM::Row::Font;
        case SetupPage::Size: return SM::Row::BattleSize;
        case SetupPage::Shape: return SM::Row::Shape;
        default: return SM::Row::Count;
        }
    }

    int SetupRowValue(SetupPage page, int option)
    {
        // The settings menu lists the looks Classic, Alola Edge, Honeycomb and the fonts Original, Nunito.
        if (page == SetupPage::Look) return option == SetupClassic ? 0 : option + 1;
        if (page == SetupPage::Font) return 1 - option;
        return option;
    }

    int SetupOption(SetupPage page, const Settings &s)
    {
        if (page == SetupPage::Hello) return std::max(0, SM::LanguageIndex(s.language));
        const SM::Row row = SetupRow(page);
        if (row == SM::Row::Count) return 0;
        const int value = SM::Get(s, row);
        for (int i = 0; i < SetupOptions(page); i++)
            if (SetupRowValue(page, i) == value) return i;
        return 0;
    }

    bool SetupOffers(SetupPage page, const Settings &s)
    {
        if (page == SetupPage::Hello) return SM::LanguageIndex(s.language) >= 0;
        // The settings menu calls every shape up to 2:1 "16:9" and every wider one "21:9".
        if (page == SetupPage::Shape) return std::fabs(s.aspect - 16.f / 9.f) < 0.001f || std::fabs(s.aspect - 21.f / 9.f) < 0.001f;
        return true;
    }

    void FirstSetup::Open(const Settings &now, bool shapes, const Hooks &hooks)
    {
        const std::string follows = m_view.follows;
        const bool font = m_view.gameFont;
        m_view = SetupView();
        m_clock = SetupClock();
        m_hooks = hooks;
        m_view.shapes = shapes;
        m_view.follows = follows;
        m_view.gameFont = font;
        for (int i = 0; i < (int)SetupPage::Count; i++)
        {
            m_view.at[i] = m_saved[i] = SetupOption((SetupPage)i, now);
            m_own[i] = !SetupOffers((SetupPage)i, now);
        }
        m_tried = false;
        m_view.lookBefore = At(SetupPage::Look);
        m_up = m_dirty = true;
    }

    // The open page's cursor to `option`: what it stands on is in use at once.
    void FirstSetup::Move(int option)
    {
        const SetupPage page = m_view.page;
        if (option < 0 || option >= SetupOptions(page) || option == At(page)) return;
        if (page == SetupPage::Look)
        {
            // Turning round in the middle of the crossfade goes back the way it came, from where it is.
            m_clock.restyled = option == m_view.lookBefore ? std::max(0.f, SetupLookTime - m_clock.restyled) : 0.f;
            m_view.lookBefore = At(page);
        }
        m_view.from = At(page);
        m_clock.moved = 0.f;
        At(page) = option;
        m_tried = true;
        m_dirty = true;
        if (m_hooks.show != nullptr) m_hooks.show(page, option);
    }

    void FirstSetup::PutBack(void)
    {
        const SetupPage page = m_view.page;
        if (SetupOptions(page) <= 0 || !m_tried) return;
        Move(m_saved[(int)page]);
        if (m_own[(int)page] && m_hooks.show != nullptr) m_hooks.show(page, SetupOwn);
        m_tried = false;
    }

    void FirstSetup::Drop(void)
    {
        if (m_up && !Leaving()) PutBack();
        m_up = false;
    }

    void FirstSetup::Turn(int by)
    {
        int to = (int)m_view.page + by;
        if (to == (int)SetupPage::Shape && !m_view.shapes) to += by;
        if (to < 0 || to >= (int)SetupPage::Count) return;
        m_view.before = m_view.page;
        m_view.page = (SetupPage)to;
        m_view.back = by < 0;
        m_view.from = -1;
        m_tried = false;
        m_clock.turned = 0.f;
        m_clock.moved = 100.f;
        m_dirty = true;
    }

    void FirstSetup::Leave(void)
    {
        m_clock.leaving = 0.f;
        m_dirty = true;
    }

    void FirstSetup::Press(SetupKey key)
    {
        if (!m_up || Leaving()) return;
        const SetupPage page = m_view.page;
        const int at = At(page);
        switch (key)
        {
        case SetupKey::Next:
            if (page == SetupPage::Done) { Leave(); return; }
            if (at != m_saved[(int)page] || (m_own[(int)page] && m_tried))
            {
                m_saved[(int)page] = at;
                m_own[(int)page] = false;
                if (m_hooks.save != nullptr) m_hooks.save(page, at);
            }
            Turn(1);
            return;
        case SetupKey::Back:
            if (page == SetupPage::Hello) return;
            PutBack();
            Turn(-1);
            return;
        case SetupKey::Skip:
            if (page == SetupPage::Done) return;
            PutBack();
            Leave();
            return;
        default: break;
        }
        if (page != SetupPage::Hello)
        {
            if (key == SetupKey::Up || key == SetupKey::Down) Move(at + (key == SetupKey::Up ? -1 : 1));
            return;
        }
        // Follow the game on top; under it two rows of three.
        if (at == 0) { if (key == SetupKey::Down) Move(2); return; }
        const int column = (at - 1) % 3, row = (at - 1) / 3;
        if (key == SetupKey::Up) Move(row == 0 ? 0 : at - 3);
        else if (key == SetupKey::Down) { if (row == 0) Move(at + 3); }
        else if (key == SetupKey::Left) { if (column > 0) Move(at - 1); }
        else if (column < 2) Move(at + 1);
    }

    void FirstSetup::Tap(float x, float y)
    {
        if (!m_up || Leaving()) return;
        // The second half of a double tap: Next and Back are in the same place on every page.
        if (m_clock.turned < TurnedTapTime) return;
        const SetupHit hit = SetupHitAt(m_view, x, y);
        switch (hit.kind)
        {
        case SetupHit::Option: Move(hit.option); break;
        case SetupHit::Next: Press(SetupKey::Next); break;
        case SetupHit::Back: Press(SetupKey::Back); break;
        case SetupHit::Skip: Press(SetupKey::Skip); break;
        default: break;
        }
    }

    void FirstSetup::Tick(float dt, int motion)
    {
        if (!m_up) return;
        const auto on = [dt](float &t) { t = std::min(100.f, t + dt); };
        on(m_clock.turned); on(m_clock.moved); on(m_clock.restyled); on(m_clock.font);
        if (m_clock.leaving >= 0.f) on(m_clock.leaving);
        if (m_clock.reduced != (motion == 1) || m_clock.still != (motion == 2)) m_dirty = true;
        m_clock.reduced = motion == 1;
        m_clock.still = motion == 2;
        // Gone once the fade is over; the last picture is the title again.
        if (m_clock.leaving >= 0.f && !SetupMoving(m_view, m_clock)) m_up = false;
        const bool moving = m_up && SetupMoving(m_view, m_clock);
        if (moving || m_moved) m_dirty = true;     // and once more, at rest
        m_moved = moving;
    }

    bool FirstSetup::TakeRedraw(void)
    {
        const bool dirty = m_dirty;
        m_dirty = false;
        return dirty;
    }

    void FirstSetup::GameFont(bool loaded)
    {
        if (loaded == m_view.gameFont) return;
        m_view.gameFont = loaded;
        m_clock.font = 0.f;
        m_dirty = true;
    }

    void FirstSetup::Follows(const std::string &language)
    {
        if (language == m_view.follows) return;
        m_view.follows = language;
        m_dirty = true;
    }
}
}
