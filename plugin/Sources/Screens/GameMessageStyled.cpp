#include "Screens/GameMessageStyled.hpp"

#include "Screens/CardKit.hpp"
#include "Screens/TreeParts.hpp"
#include "Screens/OnlinePageParts.hpp"

namespace OneScreen
{
namespace Screens
{
    using namespace TreeParts;
    using namespace CardKit;
    using CardKit::Hints;
    using UI::u8;
    using UI::u16;
    using namespace OnlinePage;

    bool LinkMoving(const LinkClock &c)
    {
        return !c.still && (c.shown < 0.32f + In + 0.02f || (c.from >= 0 && c.moved < CursorTime + 0.02f) || c.window < WindowTime + 0.02f || (c.choiceFrom >= 0 && c.chosen < Fade + 0.02f));
    }

    static Hints Choose(bool back)
    {
        Hints h = { { Button::A, TR("online.choose", "Choose", "Online screens: A prompt. Max 14") } };
        if (back) h.push_back({ Button::B, BackWord() });
        return h;
    }

    // What lies behind goes dark in the look's own colour: as much as a full window covers, or less where that is one of our screens.
    static Pen Under(UI::Canvas &canvas, const Tone &k, const LinkClock &c, int id, float cover)
    {
        DZ::Begin(canvas);
        if (c.still) UI::StyleD::Page(canvas, (u16)(id + (k.honey ? 1 : 0)));
        const Pen pen = P::PagePen(canvas);
        const u8 a = (u8)(cover * 255.f);
        Pen(canvas).Faded(Ease(c.still, c.shown, 0.f, 0.2f)).Cover(k.honey ? Rgb(6, 38, 52, a) : Rgb(9, 22, 58, a));
        return pen;
    }

    // The window, its middle at 500, with its words, its answers and the hints under it.
    static void Card(const Pen &page, const Tone &k, const std::string &text, bool body, const std::vector<std::string> &choices, int cursor, const Hints &hints,
                     const LinkClock &c, std::vector<UI::Rect> *plates)
    {
        const int n = std::min((int)choices.size(), 8);
        const bool side = n == 2;
        const float w = side || n == 0 ? 960.f : 780.f, x = 960.f - w / 2.f;
        const float high = n > 6 ? 56.f : 72.f, step = high + (n > 6 ? 10.f : 14.f), aw = side ? 422.f : 640.f;
        const Flow flow = body ? Wrap(O3(32.f, false), text, w - 130.f, 5, 1.35f, 20.f) : Wrap(O3(34.f, true), text, w - 150.f, n > 4 ? 2 : 3, 1.25f, 20.f);
        const float words = flow.lines.empty() ? 0.f : flow.Height(), gap = n > 0 && words > 0.f ? 28.f : 0.f;
        const float list = n == 0 ? 0.f : side ? high : step * (float)n - (step - high);
        const float in = 44.f + words + gap + list + 44.f;
        // The panels come in steps of a row; what is left over goes above and below.
        const int tall = std::max(2, std::min(9, (int)std::ceil((in - 46.f) / 76.f)));
        const float h = 76.f * (float)tall + 46.f, y = std::max(156.f, std::round(500.f - h / 2.f));     // clear of the title
        // The first one comes up as the other cards do, the next in its place as a question's window does.
        const Pen pen = c.still ? page : c.window < c.shown - 0.001f ? Rising(page, c) : CardPen(page, PageClock(c));
        TalkPanel(pen, k, x, y, w, tall);
        Flower(pen, k, "corner", x + w - 88.f, y - 62.f);
        float at = y + (h - (words + gap + list)) / 2.f;
        for (const std::string &s : flow.lines)
        {
            pen.Text(s, 960.f, at + flow.pitch / 2.f, flow.font, White, k.ink, DZ::Anchor::Mid, DZ::Align::Center);
            at += flow.pitch;
        }
        at += gap;
        const std::vector<std::string> shown(choices.begin(), choices.begin() + n);
        const float room = aw - high * 0.6f - 40.f, size = Common(shown, O2(30.f, true), [&](size_t) { return room; }, 14.f);
        for (int gold = 0; gold < 2; gold++)        // the gold one last: its white line reaches over its neighbours
            for (int i = 0; i < n; i++)
            {
                const float sel = Weight(c.still, c.chosen, c.choiceFrom, i, cursor);
                const float ax = side ? x + 48.f + 442.f * (float)i : 960.f - aw / 2.f, ay = side ? at : at + step * (float)i;
                if (gold == 0 && plates != nullptr) plates->push_back(PageSpot(ax, ay, aw, high));
                if ((sel > 0.f) != (gold == 1)) continue;
                Entry(pen, k, ax, ay, aw, high, sel);
                const bool on = sel >= 0.5f;
                Mid(pen, shown[i], ax + aw / 2.f, ay + high / 2.f, Bare(O2(size, true), on), on ? Dark : White, k.ink, room, 10.f, DZ::Align::Center);
            }
        if (!hints.empty()) PutHints(pen, hints, 960.f, y + h + 26.f);
    }

    void DrawGameMessageStyled(UI::Canvas &canvas, const OnlineNativeCardView &v, bool honey, const LinkClock &c, std::vector<UI::Rect> *plates)
    {
        if (!UI::Slices::On(canvas)) return;
        const Tone &k = honey ? HoneyTone : EdgeTone;
        const Pen page = v.page ? Page(canvas, k, 105) : Under(canvas, k, c, 107, DZ::ModalCover);
        // On a page of its own the title stands with the page, else at the picture's edge.
        Head(HeadPen(v.page ? page : Pen(canvas).At(DZ::PictureLeft(), 0.f), PageClock(c)), k, v.mode, std::string());
        Hints hints;
        if (v.choices.size() == 2) hints = OkBack();
        else if (!v.choices.empty()) hints = Choose(v.backChip);
        // A question whose buttons weren't read: the game's A is Yes and B No.
        else if (v.yesNoChips) hints = { { Button::A, TR("online.yes", "Yes", "Online screens: A prompt on a question card. Max 10") },
                                         { Button::B, TR("online.no", "No", "Online screens: B prompt on a question card. Max 10") } };
        else if (v.okChip) hints = { { Button::A, TR("online.ok", "OK", "Online screens: A prompt on a yes/no card. Max 10") } };
        else if (v.emptyList) hints = { { Button::B, BackWord() } };
        const std::string text = v.title.empty() || v.emptyList ? v.body : v.body.empty() ? v.title : v.title + " " + v.body;
        Card(page, k, text, v.choices.empty(), v.choices, v.cursor, hints, c, plates);
    }

    void DrawCableQuestionStyled(UI::Canvas &canvas, const CableQuestion &v, bool honey, const LinkClock &c, std::vector<UI::Rect> *plates)
    {
        if (!UI::Slices::On(canvas)) return;
        const Tone &k = honey ? HoneyTone : EdgeTone;
        // Over our own Bag or the game's; it has no way back, so no B.
        Card(Under(canvas, k, c, 109, 0.6f), k, v.text, false, { v.answers[0], v.answers[1] }, v.cursor, Choose(false), c, plates);
    }
}
}
