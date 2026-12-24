#pragma once
// A finger on a list of ours: a tap or a drag, never both. No game and no plugin calls in here.
//
// The tap comes when the finger is lifted, and only if it stayed where it landed. A drag gives whole rows as the
// finger moves. Once a touch has moved, has come from another screen or has seen the list change under it, it
// can't become a tap any more: a drag chooses nothing.
#include <algorithm>
#include <cstdint>

namespace OneScreen
{
    class ListDrag
    {
    public:
        // Layer px (400 x 240). A row is 16 to 30 of them. The jump is another finger, or a touch lost and found.
        static constexpr float Slop = 8.f, Jump = 80.f;
        static const int LiftFrames = 3;        // no touch for this long is a lift: a shorter gap is a bad reading

        struct Touch
        {
            bool began = false;     // a finger landed at (x, y): the screen says with Rows() what it may drag
            bool tap = false;       // it was lifted there again
            bool sure = true;       // `tap`: false if the drawn list moved meanwhile. It may pick a row then, not choose one
            int rows = 0;           // rows to scroll by now: more than 0 further down the list
            float x = 0.f, y = 0.f; // where the finger landed
        };

        // Once per frame. `take`: the screen is up and takes taps. `list`: which list it is; `view`: its cursor and
        // first row as drawn.
        Touch Step(bool take, bool touching, float x, float y, uint32_t list = 0, uint32_t view = 0)
        {
            Touch t;
            if (!take)
            {
                if (touching || m_state != Idle) m_state = Dead;
                m_gap = touching ? 0 : m_gap + 1;
                if (m_gap >= LiftFrames) m_state = Idle;
                return t;
            }
            if (!touching)
            {
                if (m_state == Idle || ++m_gap < LiftFrames) return t;
                if (m_state == Down && list == m_list)
                {
                    t.tap = true;
                    t.sure = view == m_view;
                    t.x = m_x; t.y = m_y;
                }
                m_state = Idle;
                m_gap = 0;
                return t;
            }
            m_gap = 0;
            if (m_state == Idle)
            {
                m_state = Down;
                m_x = x; m_y = m_from = m_last = y;
                m_pitch = 0.f;
                m_list = list; m_view = view;
                t.began = true;
                t.x = x; t.y = y;
                return t;
            }
            if (m_state == Dead) return t;
            if (list != m_list) { m_state = Dead; return t; }
            if (m_state == Down && (Far(x - m_x) || Far(y - m_y))) m_state = Drag;
            if (m_state != Drag) { m_last = y; return t; }
            if (y - m_last > Jump || m_last - y > Jump) m_from += y - m_last;     // no scrolling for it
            m_last = y;
            if (m_pitch <= 0.f) return t;
            // A row at three quarters of its way, so a finger resting on the edge doesn't shake the list.
            while (m_from - y >= 0.75f * m_pitch) { t.rows++; m_from -= m_pitch; }
            while (y - m_from >= 0.75f * m_pitch) { t.rows--; m_from += m_pitch; }
            return t;
        }

        // The screen has just opened: a finger still down isn't for it.
        void Reset(void) { m_state = Dead; m_gap = LiftFrames - 1; }
        // After `began`: a drag from here scrolls rows this far apart. Not called: it scrolls nothing (a button).
        void Rows(float pitch) { m_pitch = pitch; }
        // This touch only stops a list that was still moving.
        void NoTap(void) { if (m_state == Down) m_state = Drag; }
        // The list is at its end: the way back starts under the finger.
        void AtEnd(void) { m_from = m_last; }
        bool Dragging(void) const { return m_state == Drag; }

    private:
        static bool Far(float d) { return d > Slop || d < -Slop; }
        enum State { Idle, Down, Drag, Dead } m_state = Idle;
        int m_gap = 0;
        float m_x = 0.f, m_y = 0.f, m_from = 0.f, m_last = 0.f, m_pitch = 0.f;
        uint32_t m_list = 0, m_view = 0;
    };

    // A list whose first row is ours to move. The cursor stays in sight. False: it can't go that way.
    inline bool DragList(int &top, int &cursor, int by, int count, int rows)
    {
        const int to = std::max(0, std::min(top + by, count - rows));
        if (count <= rows || to == top) return false;
        top = to;
        cursor = std::max(top, std::min(cursor, top + rows - 1));
        return true;
    }

    // A list that follows its cursor, `before` rows above it: the nearest cursor that puts row `top` first.
    inline int DragCursor(int cursor, int top, int count, int rows, int before)
    {
        const int last = count - rows;
        if (last <= 0) return cursor;
        top = std::max(0, std::min(top, last));
        const int low = top == 0 ? 0 : top + before, high = top == last ? count - 1 : top + before;
        return std::max(low, std::min(cursor, high));
    }
}
