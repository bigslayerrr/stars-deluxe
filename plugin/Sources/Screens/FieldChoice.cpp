#include "Screens/Dialogue.hpp"
#include "QuickSave.hpp"

#include <algorithm>
#include <array>
#include <vector>

#include "ActionQueue.hpp"
#include "UI/Design.hpp"
#include "UI/Device.hpp"
#include "UI/Layer.hpp"
#include "UI/Record.hpp"
#include "UI/Theme.hpp"
#include "Widescreen.hpp"
#include "Buttons.hpp"
#include "Cursor.hpp"
#include "Screens/BattleScreen.hpp"
#include "Screens/Boxes.hpp"
#include "Screens/ChoiceStyled.hpp"
#include "Settings.hpp"

namespace OneScreen
{
    using namespace CTRPluginFramework;
    namespace T = UI::Theme;

    // Stars Deluxe: the field's choice list (Yes / No, Buy / Sell / No thanks, ...) and the
    // shop's money window, drawn by the host. The game's own stay in charge of input; they
    // are only hidden and read (Widescreen.cpp, FieldChoices / ShopMoney).
    struct Choice { std::vector<std::string> labels; int cursor = -1; std::string money; bool shop = false; bool above = false, below = false; };
    static Choice s_now, s_draw;        // plugin thread; s_draw under s_lock
    static Mutex s_lock;
    static bool s_dirty = false, s_hidden = false, s_held = false;
    static UI::Layer s_listLayer, s_moneyLayer;
    // The list stands at the right, its bottom just above the dialogue box (which starts
    // at y 172 with its speaker tag); the money at the top right.
    static constexpr UI::Rect ListArea = { 112, 4, 280, 166 };
    // In the shop the right side is its list: the question goes under the money instead.
    static constexpr UI::Rect ShopListArea = { 8, 40, 154, 130 };
    // Our A has gone to the list that is up. Once that list was gone, the one that comes is another question, also with the same rows.
    static bool s_took = false;
    // How much of the time since a list came no frame of ours ran in (a hitch): nobody has seen it then.
    static u32 s_unseenMs = 0;
    static UI::Rect s_listAt = {}, s_moneyAt = {};
    static constexpr UI::Rect MoneyArea = { 260, 8, 132, 28 };
    // The rows as last drawn (400 x 240), for taps: first row, pitch, count.
    static volatile float s_rowX = 0.f, s_rowY = 0.f, s_rowW = 0.f, s_rowPitch = 0.f;
    static volatile s32 s_rowCount = 0;
    // Alola Edge / Honeycomb: when the list came up and its cursor moved, under s_lock.
    static u32 s_listMs = 0, s_moveMs = 0;
    static int s_moveFrom = -1;
    static bool Styled(void) { return GetSettings().uiStyle != UiStyle::Current && UI::Record::HostDrawsSlices(); }
    static bool s_drawn = false;        // OSD callback
    static bool s_takesTaps = false;
    bool FieldChoiceTakesTaps(void) { return s_takesTaps; }

    bool FieldChoiceNow(std::vector<std::string> &labels, int &cursor, bool &above, bool &below, bool &held)
    {
        labels = s_now.labels;
        cursor = s_now.cursor;
        above = s_now.above;
        below = s_now.below;
        held = s_held;
        return !labels.empty();
    }

    int FieldChoiceHitTest(int x, int y, int &row)
    {
        row = -1;
        const float bottom = s_rowY + (float)s_rowCount * s_rowPitch;
        if (!s_drawn || s_rowCount <= 0 || s_rowPitch <= 0.f || x < s_rowX || x >= s_rowX + s_rowW || y < s_rowY - 16.f || y >= bottom + 16.f) return 0;
        if (y < s_rowY) return -1;
        if (y >= bottom) return 1;
        row = (int)(((float)y - s_rowY) / s_rowPitch);
        return 0;
    }

    // Taps on the field's HD list (phones, Mac; host flag 8): the game's touch screen spans the
    // picture there and would get the tap (the Rotom Dex under it), so it is hidden from the game
    // and the row under the tap is chosen with the game's own keys: Up / Down to it, then A.
    void PressAnswer(AnswerTap::Press press)
    {
        if (press == AnswerTap::Press::None) return;
        ButtonsPress(press == AnswerTap::Press::A ? (u32)Key::A : press == AnswerTap::Press::Down ? (u32)Key::DPadDown : (u32)Key::DPadUp,
                     AnswerTap::PressFrames);
    }

    // `held`: the game's list is gone and ours only stays drawn a moment longer. A tap on it is for
    // nothing (it pressed Up / Down and A on whatever came next).
    static void ChoiceTaps(bool listUp, bool held, int cursor, int count)
    {
        static bool s_was = false;
        static AnswerTap s_answer;
        static int s_step = 0;             // one row past the list's end (its scroll arrows)
        static std::string s_asked;        // the list the tap was for
        static u32 s_wait = 0, s_after = 0;
        static u32 s_answered = 0;         // frames left in which the list just answered takes no tap
        const bool take = listUp && UI::Record::HostTapsOnPicture();
        // Keeps the touch hidden a little after the list goes (the host's block comes back
        // within a few frames).
        if (take) s_after = 12;
        else if (s_after > 0) s_after--;
        s_takesTaps = take;
        CursorHideTouch(1, take || s_after > 0);
        // Also over the moment without a list: the next question often has the same Yes and No, and counts as the same list then.
        if (!listUp) s_answered = 0;
        else if (s_answered > 0) s_answered--;
        if (held || s_answered > 0)
        {
            u32 x = 0, y = 0;
            s_was = CaptureRealTouch(x, y);
            s_step = 0;
            s_answer.Cancel();
            return;
        }
        if (s_wait > 0) { s_wait--; return; }
        if (s_step != 0 && listUp)
        {
            ButtonsPress(s_step > 0 ? (u32)Key::DPadDown : (u32)Key::DPadUp, 3);
            s_step = 0;
            s_wait = 6;
            return;
        }
        s_step = 0;
        std::string asked;
        for (const std::string &l : s_now.labels) asked += l + "\n";
        if (s_answer.Active())
        {
            const AnswerTap::Press press = s_answer.Step(listUp && asked == s_asked, cursor, count);
            PressAnswer(press);
            if (press == AnswerTap::Press::A) { s_answered = 30; s_took = true; }
            return;
        }
        u32 tx = 0, ty = 0;
        const bool touching = CaptureRealTouch(tx, ty);
        const bool began = touching && !s_was;
        s_was = touching;
        // A list that just came up takes no tap for a moment: the shop's Yes / No stands where its amount box was,
        // so the second tap of a double tap on the amount answered "Yes" and bought. A touch
        // that begins in this time stays the player's until lifted (s_was), it never counts later.
        static constexpr u32 FreshMs = 400;
        if (take && began && s_listMs != 0 && (u32)osGetTime() - s_listMs < FreshMs + s_unseenMs)
            return;
        if (!take || !began || cursor < 0 || s_rowCount <= 0 || s_rowPitch <= 0)
            return;
        float fx, fy;
        TouchToLayer(tx, ty, fx, fy);
        const float ox = fx, oy = fy;
        if (ox < s_rowX || ox >= s_rowX + s_rowW)
            return;
        // Just above or below the rows (the scroll arrows of a long list): one step that way.
        const float bottom = s_rowY + (float)s_rowCount * s_rowPitch;
        if (oy < s_rowY && oy >= s_rowY - 16) { s_step = -1; return; }
        if (oy >= bottom && oy < bottom + 16) { s_step = 1; return; }
        if (oy < s_rowY || oy >= bottom)
            return;
        const int row = (int)((oy - s_rowY) / s_rowPitch);
        if (row < 0 || row >= count)
            return;
        // A short question (Yes / No) picks at once; a longer list (hairstyles, the Battle Tree's
        // music...) takes two taps: the first moves the cursor there, the second picks (tester:
        // a single tap picked rows they only meant to look at).
        s_asked = asked;
        s_answer.Start(row, count <= 3 || row == cursor);
    }

    // Buy -> the buy page -> "Is there anything else...": the game takes its money window away and brings it back a few
    // frames beside the page. While the page is up the window has the page's money, and it stays for a few frames
    // without either, so the money never goes out in between. (ShopPageFrame says which of the two is drawn.)
    static void KeepMoney(Choice &now, const ShopText &shop)
    {
        static constexpr u32 Hold = 10;
        static u32 s_gone = Hold;
        if (now.shop && !shop.money.empty()) now.money = shop.money;
        if (!now.money.empty()) s_gone = 0;
        else if (s_gone < Hold) { s_gone++; now.money = s_now.money; }
    }

    // A new game's questions ("So, you go by ...?"): the look picker, the name entry and the intro. Only a Yes / No under a
    // line of text: the other lists there stay the game's. DialogueUpdate runs first; its line is empty in Poke Pelago, which
    // shares the intro's scene.
    static bool IntroQuestion(const std::string &scene, Choice &now)
    {
        if (scene != "HeroSelect" && scene != "StrInput" && scene != "main:0064787C") return false;
        std::string line1, line2;
        if (DialogueNow(line1, line2) && FieldChoices(now.labels, now.cursor) && now.labels.size() == 2 && now.cursor >= 0) return true;
        now = Choice();
        return false;
    }

    void FieldChoiceUpdate(const std::string &scene)
    {
        const bool catchQuestion = BattleScreenCatchQuestion();
        const bool boxMenu = scene == SceneBox && BoxesMenuUp();
        const bool host = UI::Record::HostActive() && (scene == SceneField || catchQuestion || boxMenu);
        Choice now;
        // The evolution scene's question ("Should an old move be forgotten...?") is two
        // buttons on a black touch screen, as the catch's nickname question: drawn the same way.
        std::vector<std::string> evoLabels;
        int evoCursor = -1;
        const bool evoQuestion = UI::Record::HostActive() && scene == "Evolution" && ButtonChoices(evoLabels, evoCursor);
        const bool buttons = catchQuestion || evoQuestion;
        const bool intro = UI::Record::HostActive() && !buttons && IntroQuestion(scene, now);
        if (catchQuestion)
            ButtonChoices(now.labels, now.cursor);
        else if (evoQuestion)
        {
            now.labels = evoLabels;
            now.cursor = evoCursor;
        }
        else if (host)
        {
            // A quick save answers the game's save question itself: nothing to show (the
            // game's own list stays hidden too).
            if (!QuickSaveRunning() && FieldChoices(now.labels, now.cursor))
                FieldChoicesMore(now.above, now.below);
            ShopMoney(now.money);
            ShopText shop;
            now.shop = ShopScreenText(shop);
            if (Styled()) KeepMoney(now, shop);
        }
        // A list that drops out for a few frames (the PC's slot menu reads as no menu while
        // its cursor moves) stays up instead of vanishing and fading back in.
        static u32 s_frame = 0, s_seenAt = 0;
        static std::string s_seenScene;
        s_frame++;
        if (!now.labels.empty())
        {
            s_seenAt = s_frame;
            s_seenScene = scene;
        }
        bool grace = false;
        // The buy page comes or goes: the list before it (Buy / Sell) would stand on the page.
        const bool turned = Styled() && scene == SceneField && now.shop != s_now.shop;
        // The PC's slot menu isn't laid out again every frame, so its rows can read as gone for
        // a while: while the box screen says its menu is up, the last list stays.
        if (now.labels.empty() && !s_now.labels.empty() && scene == s_seenScene
            && (s_frame - s_seenAt <= 30 || boxMenu) && !turned)
        {
            const std::string money = now.money;
            now = s_now;
            if (Styled()) now.money = money;    // the money is read on: a purchase, or the window gone
            grace = true;
        }
        static u32 s_lastMs = 0;
        const u32 nowMs = (u32)osGetTime();
        const u32 gap = nowMs - s_lastMs;        // longer, or backwards after a save state: no hitch, and it must not lock the list
        if (gap > 180 && gap < 3000) s_unseenMs += gap;
        s_lastMs = nowMs;
        if (s_took && s_held && !grace)
        {
            s_took = false;
            if (!now.labels.empty()) { s_listMs = nowMs; s_unseenMs = 0; }
        }
        s_held = grace;
        if (now.labels != s_now.labels || now.cursor != s_now.cursor || now.money != s_now.money || now.shop != s_now.shop
            || now.above != s_now.above || now.below != s_now.below)
        {
            s_lock.Lock();
            if (now.labels != s_now.labels)
            {
                // Another list slides in. A long one that scrolls (as many rows, some of them the same) just changes.
                bool same = false;
                for (const std::string &l : now.labels)
                    same = same || std::find(s_now.labels.begin(), s_now.labels.end(), l) != s_now.labels.end();
                if (!same || now.labels.size() != s_now.labels.size()) { s_listMs = nowMs; s_unseenMs = 0; }
                s_moveFrom = -1;
            }
            else if (now.cursor != s_now.cursor)
            {
                s_moveMs = (u32)osGetTime();
                s_moveFrom = s_now.cursor;
            }
            s_draw = s_now = now;
            s_dirty = true;
            s_lock.Unlock();
        }
        // Field lists, and the catch / evolution questions (same list; tester: the nickname Yes / No
        // took no taps). In the shop too: its Yes / No under the money (clicks did nothing there,
        // a player, Windows beta.11).
        ChoiceTaps(UI::Record::HostActive() && (buttons || intro || (host && scene == SceneField)) && !now.labels.empty(), grace, now.cursor,
                   (int)now.labels.size());
        const bool hide = host || intro || grace;     // the game's own list stays hidden through the gap
        if (hide != s_hidden)
        {
            SetFieldChoiceHidden(hide);
            s_hidden = hide;
        }
        static bool s_buttonsHidden = false;
        if (buttons != s_buttonsHidden)
        {
            SetButtonListHidden(buttons);
            s_buttonsHidden = buttons;
        }
    }

    static void DrawList(UI::Canvas &canvas, const Choice &c, const UI::Rect &ListArea)
    {
        const s32 n = (s32)c.labels.size();
        s32 w = 0;
        for (const std::string &label : c.labels)
            w = std::max<s32>(w, T::MeasureText(label, T::TextSize::Body));
        // Room for the row's cursor inset and the host's HD font, which runs ~10% wider than
        // this measure ("Change music" was cut to "Change mu...").
        w = std::min<s32>(std::max<s32>(w * 11 / 10 + 48, 110), ListArea.w - 12);
        // Six choices (the PC's menu) fit by tightening the rows a little.
        const s32 pitch = std::min<s32>(T::RowPitch, (ListArea.h - 10) / std::max<s32>(n, 1));
        const s32 h = n * pitch + 10;
        const UI::Rect panel = { ListArea.Right() - w - 12, ListArea.Bottom() - h, w + 12, h };
        T::DrawSurface(canvas, panel, 14);
        s_rowX = panel.x + 6; s_rowY = panel.y + 6; s_rowW = w; s_rowPitch = pitch; s_rowCount = n;
        for (s32 i = 0; i < n; i++)
        {
            canvas.Group((u16)(80 + i));   // the choices come in one after another
            T::DrawRow(canvas, UI::Rect{ panel.x + 6, panel.y + 6 + i * pitch, w, std::min<s32>(T::OptionHeight, pitch - 1) },
                       T::RowKind::Option, c.labels[i], i == c.cursor);
        }
        canvas.Group(0);
        // A long list (Battle Tree music, hairstyles) goes on past its rows: the game's scroll
        // marks, as small gold arrows on the panel's top and bottom edges.
        const s32 cx = panel.x + panel.w / 2;
        if (c.above)
            canvas.FillTriangle(cx, panel.y - 3, cx - 7, panel.y + 4, cx + 7, panel.y + 4, T::SunGold);
        if (c.below)
            canvas.FillTriangle(cx, panel.Bottom() + 3, cx - 7, panel.Bottom() - 4, cx + 7, panel.Bottom() - 4, T::SunGold);
    }

    static void DrawMoney(UI::Canvas &canvas, const std::string &money)
    {
        const s32 textW = T::MeasureText(money, T::TextSize::Small);
        const s32 w = std::min<s32>(textW + 30, MoneyArea.w);
        const UI::Rect box = { MoneyArea.Right() - w, MoneyArea.y, w, 26 };
        canvas.Shadow(box, 13);
        canvas.FillRoundRect(box, 13, UI::Rgb(0x0E, 0x1B, 0x2E, 0xB0));
        canvas.StrokeRoundRect(box, 13, T::SurfaceEdge, 1);
        // A gold coin before the amount.
        canvas.FillRoundRect(UI::Rect{ box.x + 8, box.y + 7, 12, 12 }, 6, T::SunGold);
        canvas.FillRoundRect(UI::Rect{ box.x + 11, box.y + 10, 6, 6 }, 3, UI::Rgb(0xD0, 0x9A, 0x10));
        T::TextStyle text;
        text.size = T::TextSize::Small;
        text.color = T::WindowText;
        T::DrawText(canvas, money, UI::Rect{ box.x + 24, box.y + 5, box.w - 28, 16 }, text);
    }

    // The same list in Alola Edge and Honeycomb. True while it moves.
    static bool DrawStyledList(UI::Canvas *canvas, const Choice &c)
    {
        Screens::ChoiceView v;
        v.labels = c.labels;
        v.cursor = c.cursor;
        v.above = c.above;
        v.below = c.below;
        v.shop = c.shop;
        Screens::ChoiceClock clock;
        clock.reduced = GetSettings().reducedMotion;
        if (GetSettings().menuMotion != 2)
        {
            const u32 now = (u32)osGetTime();
            clock.shown = (float)(now - s_listMs) / 1000.f;
            clock.moved = (float)(now - s_moveMs) / 1000.f;
            clock.from = s_moveFrom;
        }
        const bool honey = GetSettings().uiStyle == UiStyle::Honeycomb;
        if (canvas != nullptr)
        {
            Screens::DrawChoices(*canvas, v, honey, clock);
            const Screens::ChoiceRows rows = Screens::ChoiceRowsFor(v, honey);
            s_rowX = rows.x; s_rowY = rows.y; s_rowW = rows.w; s_rowPitch = rows.pitch; s_rowCount = (s32)v.labels.size();
        }
        return Screens::ChoicesMoving(v, clock);
    }

    static volatile u32 s_dbgCalls = 0, s_dbgBusy = 0, s_dbgEmpty = 0, s_dbgShown = 0;
    std::string FieldChoiceDebug(void)
    {
        return Utils::Format("choice: calls %lu busy %lu empty %lu shown %lu", s_dbgCalls, s_dbgBusy, s_dbgEmpty, s_dbgShown);
    }

    bool FieldChoiceDrawn(void) { return s_drawn; }

    bool FieldChoiceOnScreen(const Screen &screen)
    {
        if (!screen.IsTop)
            return false;
        s_dbgCalls = s_dbgCalls + 1;
        if (!UI::Record::HostActive() || BoxesStyledShown())
        {
            s_listLayer.Hide();
            s_moneyLayer.Hide();
            s_drawn = false;
            ShopPageFrame("");
            return false;
        }
        if (!s_lock.TryLock())
        {
            const UI::Surface fb = SurfaceFromScreen(screen);
            // The look, the font or the picture's shape changed in the Stars menu: all of it again.
            static u32 s_look = 0;
            const u32 look = (u32)GetSettings().uiStyle | (T::UsingGameFont() ? 8u : 0u) | (u32)(UI::Design::PictureLeft() * 8.f + 8000.f) << 4;
            if (look != s_look) s_dirty = true;
            s_look = look;
            s_drawn = !s_draw.labels.empty();
            // Asked under this lock only: a frame that can't draw the window doesn't take the page away either.
            const bool page = ShopPageFrame(s_draw.money);
            if (s_draw.labels.empty())
            {
                s_dbgEmpty = s_dbgEmpty + 1;
                s_listLayer.Hide();
            }
            else
            {
                s_dbgShown = s_dbgShown + 1;
                const bool styled = Styled();
                static bool s_moved = false;        // one more after the last moving frame: at rest
                const bool moving = styled && DrawStyledList(nullptr, s_draw);
                bool fresh = s_dirty || moving || s_moved;
                s_moved = moving;
                const UI::Rect want = styled ? Screens::ChoiceBox(s_draw.shop) : s_draw.shop ? ShopListArea : ListArea;
                if (!s_listLayer.Matches(fb) || want.x != s_listAt.x || want.y != s_listAt.y || want.w != s_listAt.w)
                {
                    s_listLayer.Setup(fb, want, 0, nullptr, 0);
                    s_listAt = want;
                    fresh = true;
                }
                if (fresh)
                {
                    UI::Canvas canvas = s_listLayer.Begin();
                    if (canvas.Recording() && styled)
                        DrawStyledList(&canvas, s_draw);
                    else if (canvas.Recording())
                        DrawList(canvas, s_draw, want);
                }
                s_listLayer.SetLevel(1);
                s_listLayer.Present(fb);
            }
            if (s_draw.money.empty() || page)
                s_moneyLayer.Hide();
            else
            {
                bool fresh = s_dirty;
                const UI::Rect want = Styled() ? Screens::MoneyWindowBox() : MoneyArea;
                if (!s_moneyLayer.Matches(fb) || want.x != s_moneyAt.x || want.w != s_moneyAt.w)
                {
                    s_moneyLayer.Setup(fb, want, 0, nullptr, 0);
                    s_moneyAt = want;
                    fresh = true;
                }
                if (fresh)
                {
                    UI::Canvas canvas = s_moneyLayer.Begin();
                    if (canvas.Recording() && Styled())
                        Screens::DrawMoneyWindow(canvas, s_draw.money, GetSettings().uiStyle == UiStyle::Honeycomb);
                    else if (canvas.Recording())
                        DrawMoney(canvas, s_draw.money);
                }
                s_moneyLayer.SetLevel(1);
                s_moneyLayer.Present(fb);
            }
            s_dirty = false;
            s_lock.Unlock();
        }
        else
            s_dbgBusy = s_dbgBusy + 1;
        return false;
    }
}
