#include "Screens/OnlineCallsStyled.hpp"

#include "Screens/OnlineParts.hpp"

namespace OneScreen
{
namespace Screens
{
    using namespace OnlineParts;

    static constexpr float DimIn = 0.18f;

    bool CallMoving(const CallClock &c)
    {
        return !c.card.still && (c.page.shown < Lead + In + 0.02f || c.card.shown < Lead + CardIn + 0.02f);
    }

    // What the card stands on. Returns the card's pen: a page in the middle, smaller on a narrow picture.
    enum class Ground { Plaza, Game, Page };
    static Pen Under(UI::Canvas &canvas, const Tone &k, const PlazaView *behind, Ground ground, bool cover, const CallClock &c, int page)
    {
        DZ::Begin(canvas);
        // A page of its own takes the host's page change; a card only has to say when nothing may fade.
        if (c.card.still || ground == Ground::Page) UI::StyleD::Page(canvas, (u16)(page + (k.honey ? 1 : 0)));
        const Pen pen = P::PagePen(canvas), screen(canvas);
        if (ground == Ground::Page) { Backdrop(canvas, k); return pen; }
        const float in = Ease(c.page.still, c.page.shown, 0.f, DimIn);
        // In the look's own dark colour. With the Plaza between them, the two together cover as much as the one.
        const Color dark = !cover ? Rgb(5, 10, 30, 0x99) : k.honey ? Rgb(6, 38, 52, (u8)(DZ::ModalCover * 255.f)) : Rgb(9, 22, 58, (u8)(DZ::ModalCover * 255.f));
        if (behind == nullptr) { screen.Faded(in).Cover(dark); return pen; }
        if (cover) screen.Faded(in).Cover(Rgb(dark.r, dark.g, dark.b, 0xA6));
        DrawPlazaBehind(canvas, *behind, k.honey);
        screen.Faded(in).Cover(Rgb(dark.r, dark.g, dark.b, 0x99));
        return pen;
    }
    // The game's own text under a card must not read through.
    static constexpr bool Cover = SD_COVER_MODALS != 0;

    // --- The invitation ---

    // The time left as a ring from 12 o'clock on: gold, red from 30 % down.
    static void Ring(const Pen &pen, const Tone &k, float cx, float cy, int left, int total)
    {
        const float turn = total > 0 ? std::max(0.f, std::min(1.f, (float)left / (float)total)) : 1.f, r = 60.f;
        const Color c = turn > 0.3f ? Gold : Rgb(0xFF, 0x5A, 0x5A);
        pen.Fill(cx - 73.f, cy - 73.f, 146.f, 146.f, 73.f, Rgb(0x0B, 0x15, 0x30));
        pen.Fill(cx - 68.f, cy - 68.f, 136.f, 136.f, 68.f, Rgb(0x2A, 0x35, 0x58));
        pen.Fill(cx - 52.f, cy - 52.f, 104.f, 104.f, 52.f, Rgb(0x0B, 0x15, 0x30));
        if (turn > 0.f)
        {
            const int steps = std::max(1, (int)std::ceil(turn * 60.f));
            float x = cx, y = cy - r;
            pen.Fill(x - 8.f, y - 8.f, 16.f, 16.f, 8.f, c);
            for (int i = 1; i <= steps; i++)
            {
                const float a = turn * 6.2831853f * (float)i / (float)steps, nx = cx + std::sin(a) * r, ny = cy - std::cos(a) * r;
                pen.Line(x, y, nx, ny, 16.f, c);
                x = nx; y = ny;
            }
            pen.Fill(x - 8.f, y - 8.f, 16.f, 16.f, 8.f, c);
        }
        pen.Text(std::to_string(std::max(0, left)), cx, cy - 11.f, Flat(46.f), White, k.ink, DZ::Anchor::Mid, DZ::Align::Center);
        Lines(pen, UI::Theme::Upper(TR("online.time_left", "TIME LEFT", "Under the invite's countdown, small caps. Max 10")), cx, cy + 23.f,
              Flat(15.f), 92.f, 13.f, 13.f, k.ink, k.label, DZ::Align::Center);
    }

    void DrawInviteStyled(UI::Canvas &canvas, const InviteView &v, const PlazaView *behind, bool honey, const CallClock &c)
    {
        if (!UI::Slices::On(canvas)) return;
        const Tone &k = honey ? HoneyTone : EdgeTone;
        const Pen page = Under(canvas, k, behind, Ground::Plaza, false, c, 81);
        Head(HeadPen(Pen(canvas).At(DZ::PictureLeft(), 0.f), c.page), k, v.mode, "");
        const Pen pen = CardPen(page, c.card);
        const float x = 104.f, y = 222.f, w = 1060.f, tx = x + 212.f, room = v.left < 0 ? w - 260.f : w - 420.f;
        const float drop = v.detail.empty() ? 18.f : 0.f;       // two lines stand in the middle, too
        Card(pen, k, "o_card_invite", x, y, w);
        Badge(pen, k, "o_av_kai", v.inviter, x + 54.f, y + 88.f, 124.f);
        Mid(pen, Filled(TR("online.invite.line", "{name} is inviting you to", "Invite card, above the mode name (\"Link Trade\"). Max 34"),
                        { { "name", v.inviter } }), tx, y + 82.f + drop, O2(30.f), White, k.ink, room, 18.f);
        Mid(pen, OnlineModeTitle(v.mode), tx, y + 146.f + drop, O3(60.f), White, k.ink, room, 30.f);
        if (!v.detail.empty()) Mid(pen, v.detail, tx + 2.f, y + 214.f, O2(24.f), PaleText, k.ink, room, 15.f);
        if (v.left >= 0) Ring(pen, k, x + w - 123.f, y + 157.f, v.left, std::max(v.total, v.left));
        // Only what the game takes.
        Hints hints;
        if (v.canJoin) hints.push_back({ Button::Y, TR("online.invite.join", "Join", "Invite prompt (Y). Max 10") });
        if (v.canDecline) hints.push_back({ Button::B, TR("online.invite.not_now", "Not now", "Invite prompt (B). Max 12") });
        if (v.canBlock) hints.push_back({ Button::X, TR("online.invite.block", "Block list", "Invite prompt (X). Max 14") });
        PutHints(pen, hints, x + 48.f, y + 326.f, true);
    }

    // --- Waits and endings ---

    void DrawWaitStyled(UI::Canvas &canvas, const WaitView &v, const PlazaView *behind, bool honey, const CallClock &c)
    {
        const OnlineSteps s = OnlineWaitSteps(v);
        if (s.steps.empty() || !UI::Slices::On(canvas)) return;
        const Tone &k = honey ? HoneyTone : EdgeTone;
        const Pen page = Under(canvas, k, s.ending ? nullptr : behind, s.ending ? Ground::Game : behind ? Ground::Plaza : Ground::Page, Cover, c, 83);
        const OnlineMode mode = v.mode == OnlineMode::None && s.ending ? OnlineMode::Battle : v.mode;
        Head(HeadPen(Pen(canvas).At(DZ::PictureLeft(), 0.f), c.page), k, mode, With(v.partner));
        const Pen pen = CardPen(page, c.card);
        const float h = StepsHeight(s), y = std::round((s.ending ? 500.f : 520.f) - h / 2.f);
        OnlineSteps shown = s;
        if (shown.sub.empty() && v.mode != OnlineMode::None) shown.sub = OnlineModeTitle(v.mode);
        Steps(pen, k, shown, y, v.progress);
        if (s.ending)
            Backed(pen, k, TR("online.ending.note", "No button needed: this closes by itself.", "Note under the ending card. Max 44"), 960.f, y + h + 26.f, StepsW, true);
        else if (v.canCancel)
            PutHints(pen, { { Button::B, TR("online.cancel", "Cancel", "Wait card prompt (B). Max 12") } }, 960.f, y + h + 26.f);
    }

    // --- Problems ---

    void DrawErrorStyled(UI::Canvas &canvas, const ErrorView &v, const PlazaView *behind, bool honey, const CallClock &c)
    {
        if (!UI::Slices::On(canvas)) return;
        const Tone &k = honey ? HoneyTone : EdgeTone;
        const Pen page = Under(canvas, k, behind, behind ? Ground::Plaza : Ground::Page, Cover, c, 85);
        Head(HeadPen(Pen(canvas).At(DZ::PictureLeft(), 0.f), c.page), k, v.mode, "");
        const OnlineProblem p = OnlineErrorTexts(v);
        const Pen pen = CardPen(page, c.card);
        const float w = 960.f, x = 480.f, h = v.safe ? 520.f : 424.f, y = 520.f - h / 2.f;
        Card(pen, k, v.safe ? "o_card_problem_safe" : "o_card_problem", x, y, w);
        pen.Fill(x + 48.f, y + 46.f, 110.f, 110.f, 55.f, Rgb(11, 21, 48, 0xB8));
        pen.Ring(x + 48.f, y + 46.f, 110.f, 110.f, 55.f, 3.f, Rgb(0xFF, 0xFF, 0xFF, 0x40));
        pen.Slice("o_link", x + 73.f, y + 71.f);
        Lines(pen, p.title, x + 184.f, y + (p.sub.empty() ? 101.f : 82.f), O3(42.f), w - 284.f, 28.f, 28.f, k.ink);
        if (!p.sub.empty()) Mid(pen, p.sub, x + 186.f, y + 130.f, O2(24.f), Rgb(0xFF, 0xE3, 0xDF), k.ink, w - 240.f, 15.f);
        const Flow body = Wrap(Font{ 28.f, 800, false, 2.2f, 2.f, 0.f }, p.body, w - 96.f, 2, 1.32f, 20.f);
        Put(pen, body, x + 48.f, y + 233.f - body.Height() / 2.f, White, k.ink);
        if (v.safe)
        {
            const float sy = y + 292.f, r = k.honey ? 33.f : 14.f;
            pen.Fill(x + 48.f, sy, w - 96.f, 66.f, r, Rgb(40, 6, 20, 0x6B));
            pen.Ring(x + 48.f, sy, w - 96.f, 66.f, r, 2.f, Rgb(0xFF, 0xFF, 0xFF, 0x24));
            pen.SliceD("tick_done_40", x + 64.f, sy + 13.f);
            Lines(pen, TR("online.error.safe", "Your Pokémon are safe. Nothing was traded.", "Error card reassurance line. Max 50"), x + 120.f, sy + 33.f,
                  Flat(25.f), w - 200.f, 19.f, 19.f, k.ink);
        }
        // The game's own answer: a Yes / No question maps A to Yes (try again) and B to No; a plain message closes on A.
        const float by = y + h - 116.f, bw = v.askRetry ? 422.f : 560.f;
        const std::string back = TR("online.error.back", "Back to the Plaza", "Error card button. Max 20");
        for (int i = 0; i < (v.askRetry ? 2 : 1); i++)
        {
            const float bx = v.askRetry ? x + 48.f + 442.f * (float)i : 960.f - bw / 2.f;
            Answer(pen, k, bx, by, bw, i == 0 && v.askRetry ? TR("online.error.retry", "Try again", "Error card button (A). Max 16") : back, i == 0 ? 1.f : 0.f, true);
            UI::Theme::AddPromptHit(PageSpot(bx, by, bw, 64.f), i == 0 ? Button::A : Button::B);
        }
        if (v.askRetry)
            PutHints(pen, { { Button::A, TR("online.choose", "Choose", "Online screens: A prompt. Max 14") }, { Button::B, TR("online.back", "Back", "Online screens: B prompt. Max 14") } }, 960.f, y + h + 26.f);
        else
            PutHints(pen, { { Button::A, TR("online.ok", "OK", "Online screens: A prompt on a yes/no card. Max 10") } }, 960.f, y + h + 26.f);
    }
}
}
