#pragma once

// The clothing shops' list: are there rows our panel doesn't show?
// The game's slider can't tell: it stands for its cursor, and counts as "at the top" over a stretch of its bar. What is sure is the
// place next to the first or last row: past the end of the list the game holds no piece there (KisekaeText::first, last). It is only
// there while the game's own view is at that end, so the row is kept in mind, one for each category.

#include <string>

#include "Widescreen.hpp"

namespace OneScreen
{
namespace Screens
{
    class ClothesEnds
    {
    public:
        // Once a frame while the list is up: puts text.above and text.below right. The slider's word stays where an end was never seen.
        void Look(KisekaeText &text, bool dressing)
        {
            if (dressing != m_dressing) *this = ClothesEnds();      // the fitting room has lists of its own
            m_dressing = dressing;
            if (text.rows.empty()) return;
            const std::string top = Id(text.rows.front()), bottom = Id(text.rows.back());
            // Rows and category don't change in the same frame: nothing is learned before they have stood still.
            m_calm = text.tab == m_tab && top == m_top && bottom == m_bottom ? (m_calm < Settled ? m_calm + 1 : m_calm) : 0;
            m_tab = text.tab; m_top = top; m_bottom = bottom;
            // The slider reads "at the end" a few rows early in a long list. Once the game has shown a place past an end, five rows
            // without one mean that the list goes on (without a slider there is nothing to scroll).
            m_marks = m_marks || text.first || text.last;
            const bool goesOn = m_marks && m_calm >= Settled && text.rows.size() >= 5 && (text.above || text.below);
            const bool known = text.tab >= 0 && text.tab < Tabs;
            End(text.above, text.first, top, known ? &m_first[text.tab] : nullptr, goesOn);
            End(text.below, text.last, bottom, known ? &m_last[text.tab] : nullptr, goesOn);
        }

    private:
        static constexpr int Tabs = 12, Settled = 8;
        static std::string Id(const KisekaeRow &r) { return r.name + "\n" + r.colour; }
        void End(bool &more, bool end, const std::string &row, std::string *kept, bool goesOn) const
        {
            if (end)
            {
                more = false;
                if (kept != nullptr && m_calm >= Settled) *kept = row;
            }
            else if (kept != nullptr && !kept->empty())
            {
                if (*kept == row) more = false;
                else if (m_calm >= Settled) more = true;
            }
            else if (goesOn) more = true;
        }
        std::string m_first[Tabs], m_last[Tabs], m_top, m_bottom;
        int m_tab = -1, m_calm = 0;
        bool m_dressing = false, m_marks = false;
    };
}
}
