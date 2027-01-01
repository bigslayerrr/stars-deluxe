#include "Screens/Dialogue.hpp"
#include "Screens/Bag.hpp"
#include "Screens/ListDrag.hpp"
#include "Screens/DrawnTaps.hpp"
#include "Screens/PartyMenu.hpp"
#include "Screens/ShopStyled.hpp"
#include "Lang.hpp"

#include <algorithm>
#include <cmath>
#include <vector>

#include "ActionQueue.hpp"
#include "UI/Design.hpp"
#include "UI/Device.hpp"
#include "UI/Layer.hpp"
#include "UI/Record.hpp"
#include "UI/ScreenBuffer.hpp"
#include "UI/Theme.hpp"
#include "Widescreen.hpp"
#include "Buttons.hpp"
#include "Cursor.hpp"
#include "Settings.hpp"

namespace OneScreen
{
    using namespace CTRPluginFramework;
    namespace T = UI::Theme;

    // Stars Deluxe: the Poké Mart's list screen redrawn by the host: money at the top left,
    // the item list as a panel on the right with the chosen row in gold, the description
    // along the bottom, the quantity counter as a card. The game's own screen keeps running
    // underneath (input, cursor, prices); only its 2D is hidden. Its item picture stays.
    struct Shop
    {
        bool on = false;
        std::vector<std::string> names, prices;
        int cursor = -1;
        std::string money, inBag, description, amount, total;
        bool above = false, below = false;     // more items past the seven rows
        bool operator==(const Shop &o) const
        {
            return on == o.on && names == o.names && prices == o.prices && cursor == o.cursor && money == o.money
                   && inBag == o.inBag && description == o.description && amount == o.amount && total == o.total
                   && above == o.above && below == o.below;
        }
    };
    static Shop s_now, s_draw;
    static Mutex s_lock;
    static bool s_dirty = false, s_hidden = false;
    static u32 s_edition = 0;           // +1 with every change of s_draw
    static const char *const Owner = "shop";
    static UI::Layer s_list, s_money, s_desc, s_counter;
    static constexpr UI::Rect ListArea = { 168, 8, 224, 162 };
    static constexpr UI::Rect MoneyArea = { 8, 8, 152, 160 };
    // Under the list, so the left of the screen (the shop) stays in view.
    static constexpr UI::Rect DescArea = { 168, 174, 224, 62 };
    static constexpr UI::Rect CounterArea = { 216, 112, 168, 52 };
    // Seven rows fit the list's 162 px (a pitch of 20 put the seventh, e.g. Max Potion, past
    // the panel's bottom edge).
    static constexpr s32 RowPitch = 19, RowH = 18, HeaderH = 22;

    // Amounts without the currency sign (the coin stands for it): the digits, grouped as every
    // other number of ours (Lang::Thousands); the French game's spaces used to drop out here.
    static std::string Digits(const std::string &text) { return Lang::Regroup(text); }

    bool ShopUp(void) { return s_now.on; }
    // The quantity counter is up ("How many would you like?"): the message waits on it.
    bool ShopCounterUp(void) { return s_now.on && !s_now.amount.empty(); }

    // Alola Edge / Honeycomb (Screens/ShopStyled.cpp).
    static bool Styled(void) { return GetSettings().uiStyle != UiStyle::Current && UI::Record::HostDrawsSlices(); }
    static Screens::ShopView ViewOf(const Shop &s, bool asking, bool talking)
    {
        Screens::ShopView v;
        v.names = s.names; v.prices = s.prices; v.cursor = s.cursor;
        v.money = s.money; v.inBag = s.inBag; v.description = s.description;
        v.amount = s.amount; v.total = s.total;
        while (v.amount.size() > 1 && v.amount[0] == '0') v.amount.erase(0, 1);
        v.above = s.above; v.below = s.below;
        v.asking = asking; v.talking = talking;
        return v;
    }

    // "B Back" for taps: the list and the counter had no way out without a button. Only where taps land on the picture, and not
    // beside a Yes / No, which has its own.
    static TapSheet s_back;             // under s_lock: the hint as drawn
    static UI::Layer s_backLayer;
    static constexpr UI::Rect BackArea = { 8, 42, 84, 24 };         // the Current look: under the money

    // Taps / clicks on the HD shop (phones, Mac, Windows; host flag 8). Clicks did nothing here
    // (a player, Windows beta.11): the game's own list is on its hidden bottom screen, so the
    // tap is kept from the game and turned into its keys, as on the field's lists. A tap on a
    // row moves the cursor there, a tap on the chosen row buys it (A); just above or below the
    // rows scrolls one. On the counter: its up / down marks change the amount, the rest is A.
    // A question over the shop (Yes / No) is the field list's (FieldChoice.cpp).
    static bool s_takesTaps = false, s_sellTakesTaps = false;
    bool ShopTakesTaps(void) { return s_takesTaps || s_sellTakesTaps; }
    static void ShopTaps(const Shop &s, bool question)
    {
        static ListDrag s_drag;
        static ListDrag::Touch s_tap;           // a tap waiting for the last press to be done
        static int s_moves = 0, s_scroll = 0, s_still = 0;
        static bool s_pressA = false, s_pressed = false;
        static std::vector<std::string> s_before;
        static u32 s_wait = 0, s_after = 0;
        static u32 s_taken = 0;         // frames left in which the amount's A is still on its way: a second one bought, for it answered the question after it
        const bool take = s.on && !question && UI::Record::HostTapsOnPicture();
        if (take) s_after = 12;
        else if (s_after > 0) s_after--;
        s_takesTaps = take;
        CursorHideTouch(8192, take || s_after > 0);
        // A finger on the list (ListDrag.hpp). A drag scrolls it with the game's Up / Down, below.
        {
            u32 tx = 0, ty = 0;
            const bool touching = CaptureRealTouch(tx, ty), list = s.amount.empty();
            float fx, fy;
            TouchToLayer(tx, ty, fx, fy);
            u32 view = (u32)(s.cursor + 1);
            for (const std::string &name : s.names) for (char c : name) view = view * 31u + (u8)c;
            // The second tap of a double tap on an item is not the A of "How many?": it took one of it, unseen. And what the list
            // still had to press is not for the counter.
            static TapGuard s_guard;
            static bool s_wasList = true;
            if (!take) s_guard.Forget();
            const bool settled = s_guard.Settled(list ? 1u : 2u, (u32)osGetTime());
            if (list != s_wasList) { s_moves = 0; s_pressA = false; s_tap = ListDrag::Touch(); }
            s_wasList = list;
            const ListDrag::Touch t = s_drag.Step(take && !InputModalBlocks(), touching, fx, fy, list ? 1u + (u32)s.names.size() : 0u, view);
            if (t.began)
            {
                if (list && s.cursor >= 0) s_drag.Rows(Styled() ? 84.f * 240.f / 1080.f : (float)RowPitch);     // ShopStyled.cpp's RowStep
                if (s_scroll != 0 || !settled) s_drag.NoTap();          // it only stops the list
                s_scroll = 0;
                s_tap = ListDrag::Touch();
            }
            if (t.rows != 0) s_scroll += t.rows;
            if (t.tap)
            {
                s_tap = t;
                s_tap.sure = t.sure && s_moves == 0 && !s_pressA;
            }
            if (!take || !list) s_scroll = 0;
            if (!take) s_tap = ListDrag::Touch();
        }
        static u32 s_left = 0;          // frames in which the second half of a double tap on Back does nothing
        if (s_left > 0)
        {
            s_tap = ListDrag::Touch();
            s_left--;
            return;
        }
        if (s_taken > 0) s_taken = s.amount.empty() ? 0 : s_taken - 1;
        if (s_taken > 0) { s_tap = ListDrag::Touch(); return; }
        if (s_wait > 0) { s_wait--; return; }
        if (s_moves != 0 && take)
        {
            ButtonsPress(s_moves > 0 ? (u32)Key::DPadDown : (u32)Key::DPadUp, 3);
            s_moves += s_moves > 0 ? -1 : 1;
            s_wait = 6;
            return;
        }
        if (s_pressA && take)
        {
            ButtonsPress(Key::A, 3);
            s_pressA = false;
            s_wait = 6;
            if (!s.amount.empty()) s_taken = 30;
            return;
        }
        s_moves = 0;
        s_pressA = false;
        // One press at a time, each on what the last one did: a row less to go once other names show. Never
        // against the end, where the game would go round.
        if (s_scroll != 0)
        {
            const bool down = s_scroll > 0;
            if (s_pressed && s.names != s_before) { s_scroll += down ? -1 : 1; s_still = 0; }
            else if (s_pressed && ++s_still > 8) s_scroll = 0;
            s_pressed = false;
            if (s_scroll != 0 && s.names.size() >= 7 && (down ? s.below : s.above))
            {
                s_before = s.names;
                s_pressed = true;
                ButtonsPress(down ? (u32)Key::DPadDown : (u32)Key::DPadUp, 3);
                s_wait = 6;
                return;
            }
            if (s_scroll != 0) s_drag.AtEnd();
            s_scroll = 0;
        }
        s_pressed = false;
        s_still = 0;
        if (!take || !s_tap.tap)
            return;
        const s32 x = (s32)s_tap.x, y = (s32)s_tap.y;
        const bool sure = s_tap.sure;
        const float fx = s_tap.x, fy = s_tap.y;
        s_tap = ListDrag::Touch();
        {
            s_lock.Lock();
            const std::vector<T::PromptHit> back = s_back.hints;
            s_lock.Unlock();
            T::Button b;
            if (T::HitPrompt(back, x, y, b))
            {
                ButtonsPress(Key::B, 3);
                s_left = 24;
                return;
            }
        }
        if (Styled())
        {
            using Screens::ShopTap;
            int row = -1;
            const ShopTap tap = Screens::ShopTapAt(ViewOf(s, false, false), GetSettings().uiStyle == UiStyle::Honeycomb, fx, fy, row);
            if (tap == ShopTap::Row) s_moves = row - s.cursor;
            else if (tap == ShopTap::Up || tap == ShopTap::Down)
            {
                ButtonsPress(tap == ShopTap::Up ? (u32)Key::DPadUp : (u32)Key::DPadDown, 3);
                s_wait = 6;
            }
            s_pressA = sure && (tap == ShopTap::Ok || (tap == ShopTap::Row && s_moves == 0));
            return;
        }
        if (!s.amount.empty())
        {
            const UI::Rect box = { CounterArea.x, CounterArea.y, CounterArea.w, 46 };
            if (x < box.x || x >= box.Right() || y < box.y || y >= box.Bottom())
                return;
            if (x < box.x + 40)
                s_moves = y < box.y + box.h / 2 ? -1 : 1;     // up adds one: the game's Up
            else
                s_pressA = sure;
            if (s_moves != 0)
            {
                ButtonsPress(s_moves < 0 ? (u32)Key::DPadUp : (u32)Key::DPadDown, 3);
                s_moves = 0;
                s_wait = 6;
            }
            return;
        }
        if (x < ListArea.x || x >= ListArea.Right() || y < ListArea.y || y >= ListArea.Bottom() || s.cursor < 0)
            return;
        const s32 rowsTop = ListArea.y + HeaderH + 4, n = (s32)s.names.size();
        const s32 rowsBottom = rowsTop + n * RowPitch;
        if (y < rowsTop) { if (s.above || s.cursor > 0) s_moves = -1; return; }
        if (y >= rowsBottom) { if (s.below) s_moves = 1; return; }
        const int row = (int)((y - rowsTop) / RowPitch);
        if (row < 0 || row >= n)
            return;
        s_moves = row - s.cursor;
        s_pressA = row == s.cursor && sure;
    }

    void ShopUpdate(const std::string &scene)
    {
        const bool host = UI::Record::HostActive() && scene == SceneField;
        ShopText text;
        Shop now;
        if (host && ShopScreenText(text))
        {
            now.on = true;
            float best = 1e9f;
            for (int i = 0; i < 7; i++)
            {
                if (text.names[i].empty()) continue;
                const float d = std::fabs(text.rowY[i] - text.cursorY);
                if (d < best) { best = d; now.cursor = (int)now.names.size(); }
                now.names.push_back(text.names[i]);
                now.prices.push_back(Digits(text.prices[i]));
            }
            // More above / below (the game's list has a scroll bar, no arrows). The slider
            // runs from barH / 2 - 3 down to barH - 48 units lower (96, measured) over however many
            // rows the list scrolls (6 a row with 23 items, 32 with 10): at the bottom, the end.
            // The cursor going past the middle row (3) also means the list can't scroll on.
            // Fewer than seven rows can't scroll, whatever the bar says (a short stock).
            if (text.bar && text.barH > 60.f && now.names.size() >= 7)
            {
                const float top = text.barH / 2 - 3, travel = text.barH - 48;
                const float t = top - text.sliderY;
                now.above = t > 0.5f;
                now.below = !(t >= travel - 0.5f || now.cursor > 3);
            }
            now.money = Digits(text.money);
            now.inBag = Digits(text.inBag);
            now.description = text.description;
            now.amount = Digits(text.amount);
            now.total = Digits(text.total);
        }

        if (!(now == s_now))
        {
            s_lock.Lock();
            s_draw = s_now = now;
            s_dirty = true;
            s_edition++;
            s_lock.Unlock();
        }
        std::vector<std::string> labels;
        int choice = -1;
        // By what is drawn, not by what the game has: a list just answered stays up for a moment, and the amount box is
        // hidden as long. (FieldChoiceUpdate ran before this.)
        bool above = false, below = false, held = false;
        ShopTaps(now, now.on && FieldChoiceNow(labels, choice, above, below, held));
        if (now.on != s_hidden)
        {
            SetShopHidden(now.on);
            s_hidden = now.on;
        }
    }

    static void Coin(UI::Canvas &canvas, s32 x, s32 y, s32 size, bool onGold = false)
    {
        canvas.FillRoundRect(UI::Rect{ x, y, size, size }, size / 2, onGold ? UI::Rgb(0x0E, 0x1B, 0x2E) : T::SunGold);
        canvas.FillRoundRect(UI::Rect{ x + size / 4, y + size / 4, size / 2, size / 2 }, size / 4,
                             onGold ? T::SunGold : UI::Rgb(0xD0, 0x9A, 0x10));
    }

    static void DrawList(UI::Canvas &canvas, const Shop &s)
    {
        T::DrawSolidSurface(canvas, ListArea, 14);   // solid: the shop showed through
        T::TextStyle label;
        label.size = T::TextSize::Small;
        label.color = UI::Rgb(0xA8, 0xB6, 0xCC);
        const std::string inBag = TR("shop.in_bag", "IN BAG", "Shop, over the list: how many of this item the Bag has, capitals. Max 13");
        T::DrawText(canvas, inBag, UI::Rect{ ListArea.x + 14, ListArea.y + 4, 80, 16 }, T::Fitted(label, inBag, 80));
        label.color = T::WindowText;
        label.align = UI::Align::Right;
        T::DrawText(canvas, s.inBag, UI::Rect{ ListArea.x + 80, ListArea.y + 4, ListArea.w - 94, 16 }, label);
        canvas.FillRect(UI::Rect{ ListArea.x + 10, ListArea.y + HeaderH, ListArea.w - 20, 1 }, T::SurfaceEdge);
        for (int i = 0; i < (int)s.names.size(); i++)
        {
            const bool on = i == s.cursor;
            const UI::Rect row = { ListArea.x + 6, ListArea.y + HeaderH + 4 + i * RowPitch, ListArea.w - 12, RowH };
            canvas.Group((u16)(80 + i));     // the rows come in one after another
            if (on)
            {
                canvas.Tag(592, 110);     // glides to the next row (host drawing)
                canvas.FillRoundRect(row, RowH / 2, T::SunGold);
            }
            T::TextStyle text;
            text.size = T::TextSize::Small;
            text.color = on ? UI::Rgb(0x0E, 0x1B, 0x2E) : T::WindowText;
            T::DrawText(canvas, s.names[i], UI::Rect{ row.x + 10, row.y + 1, row.w - 90, 16 }, text);
            text.align = UI::Align::Right;
            T::DrawText(canvas, s.prices[i], UI::Rect{ row.x + row.w - 90, row.y + 1, 72, 16 }, text);
            Coin(canvas, row.Right() - 15, row.y + 4, 10, on);
        }
        canvas.Group(0);
        // More items above / below (the game's scroll bar): gold arrows on the panel's top and
        // bottom edges, as on the long field lists.
        const s32 cx = ListArea.x + ListArea.w / 2;
        if (s.above)
            canvas.FillTriangle(cx, ListArea.y + HeaderH - 4, cx - 6, ListArea.y + HeaderH + 2, cx + 6, ListArea.y + HeaderH + 2, T::SunGold);
        if (s.below)
            canvas.FillTriangle(cx, ListArea.Bottom() - 1, cx - 6, ListArea.Bottom() - 6, cx + 6, ListArea.Bottom() - 6, T::SunGold);
    }

    static void DrawMoney(UI::Canvas &canvas, const Shop &s)
    {
        const UI::Rect box = { MoneyArea.x, MoneyArea.y, MoneyArea.w, 30 };
        canvas.FillRoundRect(box, 15, T::SurfaceFill);
        canvas.StrokeRoundRect(box, 15, T::SurfaceEdge, 1);
        Coin(canvas, box.x + 9, box.y + 8, 14);
        T::TextStyle text;
        text.color = T::WindowText;
        text.align = UI::Align::Right;
        T::DrawText(canvas, s.money, UI::Rect{ box.x + 28, box.y + 5, box.w - 40, 20 }, text);
        // The game's own item picture stays where the game puts it, without a frame: the
        // picture is small and sits elsewhere on some layouts, so a fixed frame stood empty
        // and drew over the Yes / No choice (26 Nov).
    }

    static std::vector<std::string> Wrap(const std::string &all, s32 width, size_t most)
    {
        return T::WrapText(all, width, T::TextSize::Small, (int)most);
    }

    static void DrawDescription(UI::Canvas &canvas, const Shop &s)
    {
        T::DrawSolidSurface(canvas, DescArea, 14);
        // Up to four lines (a TM's text runs to four: "...only in a hailstorm." was cut after
        // three, a player, beta.11); a fifth tightens the lines, past that "...".
        std::string all = s.description;
        for (char &c : all) if (c == '\n' || c == '\r') c = ' ';
        const s32 width = DescArea.w - 28;
        std::vector<std::string> lines = Wrap(all, width, 16);
        if (lines.size() > 5)
        {
            lines.resize(5);
            std::string &last = lines.back();
            while (!last.empty() && T::MeasureText(last + "...", T::TextSize::Small) > width)
                last.pop_back();
            last += "...";
        }
        const s32 pitch = lines.size() <= 3 ? 15 : lines.size() == 4 ? 14 : 12;
        T::TextStyle text;
        text.size = T::TextSize::Small;
        text.color = T::WindowText;
        const s32 top = DescArea.y + (DescArea.h - (s32)lines.size() * pitch) / 2 - 1;
        for (size_t i = 0; i < lines.size(); i++)
            T::DrawText(canvas, lines[i], UI::Rect{ DescArea.x + 14, top + (s32)i * pitch, width, 16 }, text);
    }

    static void DrawCounter(UI::Canvas &canvas, const Shop &s)
    {
        const UI::Rect box = { CounterArea.x, CounterArea.y, CounterArea.w, 46 };
        canvas.FillRoundRect(box, 14, UI::Rgb(0x1B, 0x2C, 0x47, 0xF8));
        canvas.StrokeRoundRect(box, 14, T::SunGold, 1);
        // Up and down marks: the d-pad changes the amount.
        const float ax = (float)box.x + 22, top = (float)box.y + 7, bottom = (float)box.Bottom() - 7;
        canvas.FillTriangle(ax - 5, top + 6, ax, top, ax + 5, top + 6, T::SunGold);
        canvas.FillTriangle(ax - 5, bottom - 6, ax, bottom, ax + 5, bottom - 6, T::SunGold);
        T::TextStyle text;
        text.color = T::WindowText;
        T::DrawText(canvas, "\xC3\x97 " + s.amount, UI::Rect{ box.x + 36, box.y + 13, 60, 20 }, text);
        text.align = UI::Align::Right;
        T::DrawText(canvas, s.total, UI::Rect{ box.x + 90, box.y + 13, box.w - 120, 20 }, text);
        Coin(canvas, box.Right() - 24, box.y + 17, 12);
    }

    struct Sell
    {
        std::string question, amount, total, line1, line2;
        std::vector<std::string> choices;
        int cursor = -1;
        bool on = false;
        bool operator==(const Sell &o) const
        {
            return on == o.on && question == o.question && amount == o.amount && total == o.total && line1 == o.line1
                   && line2 == o.line2 && choices == o.choices && cursor == o.cursor;
        }
    };
    static Sell s_sellNow, s_sellDraw;
    static void DrawSell(UI::Canvas &canvas, const Sell &s);

    static void Show(UI::Layer &layer, const UI::Surface &fb, const UI::Rect &area, u8 *pixels, bool fresh, bool want,
                     void (*draw)(UI::Canvas &, const Shop &))
    {
        if (!want) { layer.Hide(); return; }
        if (fresh || !layer.Matches(fb))
        {
            if (!layer.Setup(fb, area, 0, pixels, UI::ScreenBuffer::Bytes)) return;
            fresh = true;
        }
        if (fresh)
        {
            UI::Canvas canvas = layer.Begin();
            if (canvas.Recording())
            {
                if (draw != nullptr) draw(canvas, s_draw);
                else DrawSell(canvas, s_sellDraw);
            }
        }
        layer.Present(fb);
    }

    // --- The sell counter (the Bag in sell mode asks "How many ... will you sell?") ---
    static bool s_sellDirty = false;
    static UI::Layer s_sellLayer;
    static const char *const SellOwner = "sell";
    static constexpr UI::Rect SellArea = { 12, 8, 376, 224 };

    // Where the sell card's parts are, for drawing and for taps.
    static constexpr UI::Rect SellCard = { SellArea.x + SellArea.w / 2 - 110, SellArea.y + 66, 220, 96 };
    static UI::Rect SellRow(int i)
    {
        return UI::Rect{ SellArea.x + (SellArea.w - 160) / 2, SellArea.y + 46 + 62 + i * T::RowPitch, 160, T::OptionHeight };
    }

    // What a tap at x, y does, as the game's own keys: `key` once, or for a question its `answer`
    // (AnswerTap). The counter: the card's upper half adds one, its lower half takes one
    // away, its ends add or take ten, and the prompts are their buttons. A question: its rows. A
    // message with nothing to choose: anywhere goes on.
    static u32 SellTap(const Sell &s, s32 x, s32 y, int &answer)
    {
        answer = -1;
        if (s.amount.empty())
        {
            if (s.choices.empty())
                return Key::A;
            for (int i = 0; i < (int)s.choices.size(); i++)
            {
                const UI::Rect r = SellRow(i);
                if (x < r.x || x >= r.Right() || y < r.y || y >= r.y + T::RowPitch) continue;
                answer = i;
                return 0;
            }
            return 0;
        }
        const UI::Rect &c = SellCard;
        if (x >= c.x && x < c.Right() && y >= c.y && y < c.Bottom())
        {
            if (x < c.x + 50) return Key::DPadLeft;
            if (x >= c.Right() - 50) return Key::DPadRight;
            return y < c.y + c.h / 2 ? Key::DPadUp : Key::DPadDown;
        }
        if (y >= SellArea.Bottom() - 38 && y < SellArea.Bottom())
        {
            const s32 back = SellArea.Right() - 24 - T::PromptWidth(T::Button::B, PartyWord("Back"));
            const s32 sell = back - T::PromptWidth(T::Button::A, TR("bag.sell", "Sell", "Button hint beside A: sell this many. Max 10")) - 6;
            if (x >= back - 3 && x < SellArea.Right()) return Key::B;
            if (x >= sell - 3 && x < back - 3) return Key::A;
        }
        return 0;
    }

    // Taps on the card (phones, Mac, Windows): they are kept from the game's hidden bottom screen,
    // so without this the amount and Yes / No needed buttons. As ShopTaps.
    static void SellTaps(const Sell &s)
    {
        static bool s_was = false;
        static AnswerTap s_answer;
        static std::string s_asked;         // the question the tap was for
        static u32 s_wait = 0, s_after = 0;
        static TapGuard s_guard;            // the A that takes the amount must not answer the price
        const bool take = s.on && UI::Record::HostTapsOnPicture();
        if (take) s_after = 12;
        else if (s_after > 0) s_after--;
        s_sellTakesTaps = take;
        CursorHideTouch(16384, take || s_after > 0);
        u32 tx = 0, ty = 0;
        const bool touching = CaptureRealTouch(tx, ty);
        const bool began = touching && !s_was;
        s_was = touching;
        if (!take) s_guard.Forget();
        u32 question = s.amount.empty() ? 1u : 2u;
        for (const std::string &l : s.choices) question = TapGuard::Of(l, question);
        const bool settled = s_guard.Settled(question, (u32)osGetTime());
        if (s_wait > 0) { s_wait--; return; }
        if (!take) { s_answer.Cancel(); return; }
        std::string asked = s.line1 + "\n" + s.line2;
        for (const std::string &l : s.choices) asked += "\n" + l;
        if (s_answer.Active())
        {
            PressAnswer(s_answer.Step(asked == s_asked, s.cursor, (int)s.choices.size()));
            return;
        }
        if (!began || !settled)
            return;
        float fx, fy;
        TouchToLayer(tx, ty, fx, fy);
        int answer = -1;
        const u32 key = SellTap(s, (s32)fx, (s32)fy, answer);
        if (answer >= 0)
        {
            s_asked = asked;
            s_answer.Start(answer, true);
        }
        else if (key != 0)
        {
            ButtonsPress(key, 3);
            s_wait = 6;
        }
    }

    void SellUpdate(const std::string &scene)
    {
        Sell now;
        if (UI::Record::HostActive() && scene == SceneBag && BagSellCounterActive())
        {
            now.on = true;
            if (!SellCounterText(now.question, now.amount, now.total))
            {
                now.question.clear(); now.amount.clear(); now.total.clear();
                SellMessage(now.line1, now.line2);
                FieldChoices(now.choices, now.cursor);
            }
        }
        if (!(now == s_sellNow))
        {
            s_lock.Lock();
            s_sellDraw = s_sellNow = now;
            s_sellDirty = true;
            s_lock.Unlock();
        }
        SellTaps(now);
    }

    static void DrawSell(UI::Canvas &canvas, const Sell &s)
    {
        T::DrawSolidSurface(canvas, SellArea, 16);
        if (s.amount.empty())
        {
            // The price question and the receipt: the game's lines, then its choices.
            T::TextStyle q;
            q.color = T::WindowText;
            q.align = UI::Align::Center;
            const s32 top = SellArea.y + (s.choices.empty() ? 82 : 46);
            T::DrawText(canvas, s.line1, UI::Rect{ SellArea.x + 20, top, SellArea.w - 40, 20 }, q);
            T::DrawText(canvas, s.line2, UI::Rect{ SellArea.x + 20, top + 22, SellArea.w - 40, 20 }, q);
            for (int i = 0; i < (int)s.choices.size(); i++)
                T::DrawRow(canvas, SellRow(i), T::RowKind::Option, s.choices[i], i == s.cursor);
            const s32 y = SellArea.Bottom() - 30;
            s32 px = SellArea.Right() - 24 - T::PromptWidth(T::Button::A, PartyWord(s.choices.empty() ? "OK" : "Choose"));
            T::DrawButtonPrompt(canvas, px, y, T::Button::A, PartyWord(s.choices.empty() ? "OK" : "Choose"));
            return;
        }
        // The question, as the game asks it.
        T::TextStyle q;
        q.color = T::WindowText;
        q.align = UI::Align::Center;
        T::DrawText(canvas, s.question, UI::Rect{ SellArea.x + 20, SellArea.y + 28, SellArea.w - 40, 20 }, q);
        // The amount, big, between up and down marks; the total under it.
        const s32 cx = SellArea.x + SellArea.w / 2;
        const UI::Rect card = SellCard;
        canvas.FillRoundRect(card, 16, UI::Rgb(0x1B, 0x2C, 0x47, 0xF8));
        canvas.StrokeRoundRect(card, 16, T::SunGold, 1);
        canvas.FillTriangle((float)cx - 8, (float)card.y + 16, (float)cx, (float)card.y + 8, (float)cx + 8, (float)card.y + 16, T::SunGold);
        canvas.FillTriangle((float)cx - 8, (float)card.Bottom() - 16, (float)cx, (float)card.Bottom() - 8, (float)cx + 8,
                            (float)card.Bottom() - 16, T::SunGold);
        T::TextStyle n;
        n.color = T::WindowText;
        n.align = UI::Align::Center;
        std::string amount = Digits(s.amount);
        while (amount.size() > 1 && amount[0] == '0') amount.erase(0, 1);
        T::DrawText(canvas, "\xC3\x97 " + amount, UI::Rect{ card.x, card.y + 24, card.w, 20 }, n);
        const std::string total = Digits(s.total);
        const s32 tw = T::MeasureText(total, T::TextSize::Body);
        T::TextStyle t;
        t.color = T::SunGold;
        T::DrawText(canvas, total, UI::Rect{ cx - (tw + 18) / 2 + 18, card.y + 52, tw + 4, 20 }, t);
        Coin(canvas, cx - (tw + 18) / 2, card.y + 56, 13);
        // Prompts: the game's own keys.
        s32 x = SellArea.x + 24;
        const s32 y = SellArea.Bottom() - 30;
        T::TextStyle hint;
        hint.size = T::TextSize::Small;
        hint.color = UI::Rgb(0xA8, 0xB6, 0xCC);
        T::DrawText(canvas, "\xE2\x86\x91\xE2\x86\x93 1    \xE2\x86\x90\xE2\x86\x92 10",
                    UI::Rect{ x, y + 2, 150, 16 }, hint);
        x = SellArea.Right() - 24;
        x -= T::PromptWidth(T::Button::B, PartyWord("Back"));
        T::DrawButtonPrompt(canvas, x, y, T::Button::B, PartyWord("Back"));
        x -= T::PromptWidth(T::Button::A, TR("bag.sell", "Sell", "Button hint beside A: sell this many. Max 10")) + 6;
        T::DrawButtonPrompt(canvas, x, y, T::Button::A, TR("bag.sell", "Sell", "Button hint beside A: sell this many. Max 10"));
    }

    bool SellOnScreen(const Screen &screen)
    {
        if (!screen.IsTop)
            return false;
        if (!UI::Record::HostActive() || !s_sellNow.on)
        {
            s_sellLayer.Hide();
            UI::ScreenBuffer::GiveBack(SellOwner);
            return false;
        }
        if (!s_lock.TryLock())
        {
            bool fresh = false;
            u8 *pixels = UI::ScreenBuffer::Borrow(SellOwner, fresh);
            if (pixels != nullptr)
            {
                const UI::Surface fb = SurfaceFromScreen(screen);
                Show(s_sellLayer, fb, SellArea, pixels, s_sellDirty || fresh, s_sellDraw.on, nullptr);
                s_sellDirty = false;
            }
            s_lock.Unlock();
        }
        return false;
    }

    // --- The buy page in Alola Edge and Honeycomb ---

    // What this frame shows (OSD callback only). The money window and the page are drawn by two callbacks one after the
    // other, and the plugin thread can change the page between them or hold its lock: both go by this copy, taken once
    // a frame, so the money is on the screen exactly once.
    static Shop s_frame;
    static u32 s_frameEdition = 0;
    static bool s_frameFresh = false;
    bool ShopPageFrame(const std::string &windowMoney)
    {
        if (!UI::Record::HostActive() || !Styled())
        {
            s_frame = Shop();
            s_frameEdition = 0;
            return false;
        }
        if (!s_lock.TryLock())
        {
            if (s_edition != s_frameEdition)
            {
                s_frame = s_draw;
                s_frameEdition = s_edition;
                s_frameFresh = true;
            }
            s_lock.Unlock();
        }
        // The page's own number not read yet: the window's, which goes now.
        if (s_frame.on && s_frame.money.empty() && !windowMoney.empty())
        {
            s_frame.money = Digits(windowMoney);
            s_frameFresh = true;
        }
        return s_frame.on;
    }

    static UI::Layer s_pageLayer, s_amountLayer;
    static void ShowStyled(UI::Layer &layer, const UI::Surface &fb, const UI::Rect &area, bool fresh, bool moving, bool &moved,
                           const Screens::ShopView &v, const Screens::ShopClock &c,
                           void (*draw)(UI::Canvas &, const Screens::ShopView &, bool, const Screens::ShopClock &))
    {
        fresh = fresh || moving || moved;       // one more after the last moving frame: at rest
        moved = moving;
        const UI::Rect at = layer.Area();
        if (!layer.Matches(fb) || at.x != area.x || at.y != area.y || at.w != area.w || at.h != area.h)
        {
            if (!layer.Setup(fb, area, 0, nullptr, 0)) return;
            fresh = true;
        }
        if (fresh)
        {
            UI::Canvas canvas = layer.Begin();
            if (canvas.Recording()) draw(canvas, v, GetSettings().uiStyle == UiStyle::Honeycomb, c);
        }
        layer.Present(fb);
    }

    static void StyledOnScreen(const Screen &screen)
    {
        static u32 s_seenMs = 0, s_pageMs = 0, s_cardMs = 0, s_amountMs = 0, s_moveMs = 0, s_look = 0;
        static bool s_card = false, s_amount = false, s_pageMoved = false, s_amountMoved = false, s_asking = false, s_talking = false;
        static std::vector<std::string> s_names;
        static int s_cursor = -1, s_from = -1;
        if (!s_frame.on)
        {
            s_pageLayer.Hide(); s_amountLayer.Hide();
            return;
        }
        const u32 now = (u32)osGetTime();
        const Screens::ShopView v = ViewOf(s_frame, FieldChoiceDrawn(), DialogueDrawn());
        bool fresh = s_frameFresh || v.asking != s_asking || v.talking != s_talking;
        s_frameFresh = false;
        s_asking = v.asking; s_talking = v.talking;
        // The look, the font or the picture's shape changed in the Stars menu: all of it again.
        const u32 look = (u32)GetSettings().uiStyle | (T::UsingGameFont() ? 8u : 0u) | (u32)(UI::Design::PictureLeft() * 8.f + 8000.f) << 4;
        if (look != s_look) fresh = true;
        s_look = look;
        // Away for a moment only (read again): it doesn't come in once more.
        const bool anew = now - s_seenMs > 300;
        s_seenMs = now;
        const bool card = Screens::ShopCardUp(v), amount = Screens::ShopAmountUp(v);
        if (anew) { s_pageMs = now; s_card = s_amount = false; }
        if (card && !s_card) s_cardMs = now;
        if (amount && !s_amount) s_amountMs = now;
        s_card = card; s_amount = amount;
        if (anew || v.names != s_names) s_from = -1;        // another list, or it scrolled: the gold is there at once
        else if (v.cursor != s_cursor) { s_from = s_cursor; s_moveMs = now; }
        s_names = v.names; s_cursor = v.cursor;
        Screens::ShopClock c;
        c.reduced = GetSettings().reducedMotion;
        if (GetSettings().menuMotion != 2)
        {
            c.page = (float)(now - s_pageMs) / 1000.f;
            c.card = (float)(now - s_cardMs) / 1000.f;
            c.amount = (float)(now - s_amountMs) / 1000.f;
            c.moved = (float)(now - s_moveMs) / 1000.f;
            c.from = s_from;
        }
        // Only the size of the buffer matters: recording layers never write to it.
        const UI::Surface fb = SurfaceFromScreen(screen);
        ShowStyled(s_pageLayer, fb, Screens::ShopPageBox(), fresh, Screens::ShopPageMoving(v, c), s_pageMoved, v, c, Screens::DrawShopPage);
        if (amount)
            ShowStyled(s_amountLayer, fb, Screens::ShopAmountBox(), fresh, Screens::ShopAmountMoving(v, c), s_amountMoved, v, c, Screens::DrawShopAmount);
        else
            s_amountLayer.Hide();
    }

    static void ShowBack(const Screen &screen)
    {
        // s_lock only to change the hint: taken every picture, it kept the page's own drawing from the lock, and the page
        // of before stayed up over the list the game had gone back to (shop_money_test, a busy plugin thread).
        static u32 s_drawnAs = 0;
        static bool s_shown = false;
        const bool up = UI::Record::HostActive() && s_now.on && !FieldChoiceDrawn() && UI::Record::HostTapsOnPicture();
        if (!up)
        {
            if (!s_shown || s_lock.TryLock()) return;
            s_backLayer.Hide();
            s_back.Clear();
            s_shown = false;
            s_lock.Unlock();
            return;
        }
        const bool styled = Styled();
        const UI::Rect area = styled ? Screens::ShopBackBox() : BackArea;
        const UI::Surface fb = SurfaceFromScreen(screen);
        const u32 as = (u32)GetSettings().uiStyle | UI::Design::FontEpoch() << 4 | (T::UsingGameFont() ? 8u : 0u) | (u32)GetSettings().glyphs << 28;
        const UI::Rect at = s_backLayer.Area();
        const bool moved = !s_backLayer.Matches(fb) || at.x != area.x || at.y != area.y || at.w != area.w || at.h != area.h;
        if (moved || !s_shown || as != s_drawnAs)
        {
            if (s_lock.TryLock()) return;
            if (moved) s_backLayer.Setup(fb, area, 0, nullptr, 0);
            UI::Canvas canvas = s_backLayer.Begin();
            {
                const TapSheet::Pen pen(s_back);
                if (canvas.Recording())
                {
                    if (styled) Screens::DrawShopBack(canvas);
                    else T::DrawButtonPrompt(canvas, BackArea.x, BackArea.y + 1, T::Button::B, PartyWord("Back"));
                }
            }
            s_drawnAs = as;
            s_shown = true;
            s_lock.Unlock();
        }
        s_backLayer.Present(fb);
    }

    bool ShopOnScreen(const Screen &screen)
    {
        if (!screen.IsTop)
            return false;
        ShowBack(screen);
        if (UI::Record::HostActive() && Styled())
        {
            s_list.Hide(); s_money.Hide(); s_desc.Hide(); s_counter.Hide();
            UI::ScreenBuffer::GiveBack(Owner);
            StyledOnScreen(screen);
            return false;
        }
        s_pageLayer.Hide(); s_amountLayer.Hide();
        if (!UI::Record::HostActive() || !s_now.on)
        {
            s_list.Hide(); s_money.Hide(); s_desc.Hide(); s_counter.Hide();
            UI::ScreenBuffer::GiveBack(Owner);
            return false;
        }
        if (!s_lock.TryLock())
        {
            bool fresh = false;
            u8 *pixels = UI::ScreenBuffer::Borrow(Owner, fresh);
            if (pixels != nullptr)
            {
                // Only the size of the buffer matters: recording layers never write to it.
                const UI::Surface fb = SurfaceFromScreen(screen);
                const bool redraw = s_dirty || fresh;
                Show(s_list, fb, ListArea, pixels, redraw, s_draw.on, DrawList);
                Show(s_money, fb, MoneyArea, pixels, redraw, s_draw.on && !s_draw.money.empty(), DrawMoney);
                Show(s_desc, fb, DescArea, pixels, redraw, s_draw.on && !s_draw.description.empty(), DrawDescription);
                Show(s_counter, fb, CounterArea, pixels, redraw, s_draw.on && !s_draw.amount.empty(), DrawCounter);
                s_dirty = false;
            }
            s_lock.Unlock();
        }
        return false;
    }
}
