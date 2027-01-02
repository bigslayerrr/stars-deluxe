#include "Screens/PlazaStyled.hpp"

#include <functional>

#include "Screens/OnlineParts.hpp"
#include "Settings.hpp"
#include "UI/StyleD.hpp"

namespace OneScreen
{
namespace Screens
{
    using namespace OnlineParts;

    // 1080p mockup px, from the left of a 16:9 picture. The left side hangs on the picture's left edge, the panel on its right one.
    static constexpr float PanelX = 1220.f, FootY = 986.f, PlateY = 132.f, PlateStep = 172.f, PlateH = 150.f, GuestY = 542.f;
    static constexpr float AskW = 900.f, AnswerW = 600.f, AnswerH = 64.f, AnswerStep = 78.f, AskIn = 0.18f;

    static float PanelW(bool honey) { return honey ? 652.f : 700.f; }
    static float InX(bool honey) { return PanelX + (honey ? 40.f : 48.f); }
    static float InW(bool honey) { return honey ? 564.f : 604.f; }

    bool PlazaIsStyled(void) { return GetSettings().uiStyle != UiStyle::Current && UI::Record::HostDrawsSlices(); }
    bool PlazaIsHoney(void) { return GetSettings().uiStyle == UiStyle::Honeycomb; }
    u32 PlazaLookKey(void)
    {
        u32 key = 2166136261u;
        for (u32 v : { (u32)GetSettings().uiStyle, UI::Design::FontEpoch(), (u32)(s32)(DZ::PictureLeft() * 8.f), (u32)GetSettings().glyphs })
            key = (key ^ v) * 16777619u;
        return key;
    }
    PlazaClock PlazaClockAt(u32 now, u32 shownAt)
    {
        PlazaClock c;
        c.shown = (s32)(now - shownAt) < 0 ? 0.f : (float)(now - shownAt) / 1000.f;
        c.reduced = GetSettings().reducedMotion;
        c.still = GetSettings().menuMotion == 2;
        return c;
    }

    // --- Parts ---

    static std::string PartyWord(void) { return TR("online.party", "Party", "Prompt on the Plaza: open the party. Max 12"); }
    static std::string LeaveWord(void) { return TR("online.leave_plaza", "Leave the Plaza", "Prompt on the Plaza. Max 20"); }

    static Color StateColor(GuestState s)
    {
        return s == GuestState::InPlaza ? Rgb(0x1F, 0xAE, 0x6A) : s == GuestState::Battling ? Rgb(0xE8, 0x45, 0x3C)
             : s == GuestState::Trading ? Rgb(0x14, 0xA0, 0xA8) : Rgb(0x5A, 0x62, 0x78);
    }
    static const Font StateFont = { 19.f, 1000, false, 0.f, 0.f, 0.5f };

    static void Plate(const Pen &pen, const Tone &k, int i, bool key = true)
    {
        const float x = InX(k.honey), y = PlateY + PlateStep * (float)i, w = InW(k.honey), room = w - 141.f - 124.f;
        pen.Slice(k.honey ? (i ? "hc_pz_trade" : "hc_pz_battle") : i ? "pz_trade" : "pz_battle", x, y);
        pen.Slice(i ? "pz_icon_trade" : "pz_icon_battle", x + 55.f, y + 45.f);
        Lines(pen, i ? TR("online.link_trade", "Link Trade", "Online mode name. Max 16") : TR("online.link_battle", "Link Battle", "Online mode name. Max 16"),
              x + 141.f, y + 60.f, O3(44.f), room, 32.f, 30.f, k.ink);
        Lines(pen, i ? TR("online.link_trade.sub", "Swap Pokémon with a guest", "Under Link Trade on the Plaza card. Max 32")
                     : TR("online.link_battle.sub", "Single or Double, with a guest", "Under Link Battle on the Plaza card. Max 32"),
              x + 143.f, y + 108.f, Font{ 22.f, 800, false, 2.2f, 2.f, 0.f }, room + 8.f, 17.f, 18.f, k.ink);
        if (key) KeyCap(pen, k, i ? Button::Y : Button::X, x + w - 80.f, y + 75.f);
    }

    // --- The guests ---

    static void Guests(const Tone &k, const PlazaView &v, const std::function<Pen(float)> &in)
    {
        const std::vector<OnlineGuest> &g = v.guests;
        const size_t n = g.size();
        const float x = InX(k.honey), w = InW(k.honey), nx = x + 80.f;
        int online = 0;
        bool states = false, ranks = false;
        float pills = 0.f, rankW = 0.f, wide = 0.f;
        for (const OnlineGuest &one : g)
        {
            online += one.state != GuestState::Offline;
            if (one.state != GuestState::Unknown) { states = true; pills = std::max(pills, P::TextWidth(OnlineGuestState(one.state), StateFont) + 32.f); }
            if (!one.rank.empty()) { ranks = true; rankW = std::max(rankW, P::TextWidth(OnlineGuestRank(one), Flat(19.f))); }
            wide = std::max(wide, P::TextWidth(one.name, O2(25.f)));
        }
        const std::string head = states
            ? Filled(TR("online.guests_online", "GUESTS IN YOUR PLAZA · {count} ONLINE",
                        "Plaza card section label, caps; {count} is a number. Max 34"), { { "count", std::to_string(online) } })
            : Filled(TR("online.guests", "GUESTS IN YOUR PLAZA · {count}",
                        "Plaza card section label, caps; {count} is a number. Max 30"), { { "count", std::to_string(n) } });
        Label(in(0.16f), k, head, x, 515.f, w);

        // Up to five: 70 high, 84 apart. More share the room down to the panel's foot.
        const bool few = n <= 5;
        const float pitch = few ? 84.f : (1016.f - GuestY) / (float)n, rowH = few ? 70.f : std::min(70.f, pitch - 8.f);
        // A long name: the rank goes under it, on every row.
        const float room = w - 96.f - (states ? pills + 16.f : 0.f);
        const bool under = ranks && wide > room - rankW - 16.f;
        const float most = room - (ranks && !under ? rankW + 16.f : 0.f), drop = under ? (few ? 13.f : 10.f) : 0.f;
        Font name = O2(under ? (few ? 26.f : 21.f) : 28.f), rank = Flat(under ? 16.f : 19.f);
        for (const OnlineGuest &one : g) name = P::Fit(name, one.name, most, 12.f);
        float rankX = 200.f;
        for (const OnlineGuest &one : g) rankX = std::max(rankX, 80.f + std::min(most, P::TextWidth(one.name, name)) + 14.f);
        rankX = under ? nx + 1.f : x + rankX;
        for (size_t i = 0; i < n; i++)
        {
            const OnlineGuest &one = g[i];
            const bool off = one.state == GuestState::Offline;
            const float y = GuestY + pitch * (float)i, mid = y + rowH / 2.f, size = std::min(46.f, rowH - 6.f);
            const Pen row = in(0.18f + 0.03f * (float)i), pale = row.Faded(off ? 0.6f : 1.f);
            InfoRow(pale, k, x, y, w, rowH);
            const std::string badge = std::string(k.honey ? "hc_pz_av_" : "pz_av_") + (char)('1' + i % 5);
            const float ax = x + 14.f + (46.f - size) / 2.f, ay = mid - size / 2.f;
            pale.At(ax, ay + (k.honey ? size * 0.06f : 0.f)).Scaled(size / 46.f, 0.f, 0.f).Slice(badge.c_str(), 0.f, 0.f);
            pale.Text(First(one.name), ax + size / 2.f, mid + 1.f, Flat(std::round(size * 0.48f)), White, k.ink, DZ::Anchor::Mid, DZ::Align::Center);
            Mid(pale, one.name, nx, mid - drop, name, White, k.ink, most, 10.f);
            if (!one.rank.empty())
                row.Faded(off ? 0.75f : 1.f).Text(OnlineGuestRank(one), rankX, mid + (under ? drop + 2.f : 1.f), rank, Rgb(0xCF, 0xE9, 0xFF), k.ink, DZ::Anchor::Mid);
            const std::string state = OnlineGuestState(one.state);
            if (state.empty()) continue;
            const float pw = P::TextWidth(state, StateFont) + 32.f, px = x + w - 16.f - pw;
            row.Fill(px - 3.f, mid - 20.f, pw + 6.f, 40.f, 20.f, DZ::Ink);
            row.Fill(px, mid - 17.f, pw, 34.f, 17.f, StateColor(one.state));
            row.Text(state, px + 16.f, mid, StateFont, White, k.ink, DZ::Anchor::Mid);
        }
    }

    // --- The Plaza ---

    static void Connection(const Pen &pill, const Tone &k, const std::string &text, bool offline)
    {
        if (text.empty()) return;
        const Font f = P::Fit(Flat(22.f), text, 420.f, 12.f);
        const float pw = P::TextWidth(text, f) + 60.f;
        pill.Fill(45.f, 141.f, pw + 6.f, 52.f, 26.f, k.ink);
        pill.Fill(48.f, 144.f, pw, 46.f, 23.f, DZ::ChipFill);
        // Green while linked; Offline grey, as an offline guest's chip.
        const Color dot = offline ? StateColor(GuestState::Offline) : Rgb(0x38, 0xE0, 0x4A);
        pill.Fill(61.f, 157.f, 20.f, 20.f, 10.f, Rgb(dot.r, dot.g, dot.b, 0x4D));
        pill.Fill(64.f, 160.f, 14.f, 14.f, 7.f, dot);
        pill.Text(text, 88.f, 167.f, f, White, k.ink, DZ::Anchor::Mid);
    }

    bool PlazaMoving(const PlazaView &v, const PlazaClock &c)
    {
        const float last = v.guests.empty() ? 0.3f : std::max(0.3f, 0.18f + 0.03f * (float)(v.guests.size() - 1));
        return !c.still && c.shown < Lead + last + In + 0.02f;
    }

    static void Dock(const Pen &pen, const Tone &k)
    {
        pen.Slice(k.honey ? "hc_pz_dock" : "pz_dock", PanelX, 48.f);
        Flower(pen, k, "line_right", PanelX + PanelW(k.honey) - 330.f, 732.f);
        Label(pen, k, TR("online.play_online", "PLAY ONLINE", "Section label on the Plaza card, caps. Max 20"), InX(k.honey), 105.f, InW(k.honey));
    }

    void DrawPlazaBehind(UI::Canvas &canvas, const PlazaView &v, bool honey)
    {
        const Tone &k = honey ? HoneyTone : EdgeTone;
        const float left = DZ::PictureLeft();
        const Pen right = Pen(canvas).At(-left, 0.f);
        Dock(right, k);
        for (int i = 0; i < 2; i++) Plate(right, k, i);
        if (!v.guests.empty()) Guests(k, v, [&](float) { return right; });
        Connection(Pen(canvas).At(left, 0.f), k, v.connection, v.offline);
    }

    void DrawPlazaStyled(UI::Canvas &canvas, const PlazaView &v, bool honey, const PlazaClock &c)
    {
        const Tone &k = honey ? HoneyTone : EdgeTone;
        const float left = DZ::PictureLeft(), right = -left, x = InX(honey), w = InW(honey);
        const std::string party = PartyWord(), leave = LeaveWord();
        const float partyW = HintWidth(Button::L, party);
        const float selectX = 48.f + partyW + 14.f;
        for (int i = 0; i < 2 && !v.held; i++)
            UI::Theme::AddPromptHit(DZ::SpotRect(right + x, PlateY + PlateStep * (float)i, w, PlateH), i ? Button::Y : Button::X);
        if (!v.held)
        {
            UI::Theme::AddPromptHit(DZ::SpotRect(left + 48.f, FootY, partyW, 46.f), Button::L);
            UI::Theme::AddPromptHit(DZ::SpotRect(left + selectX, FootY, HintWidth(Button::Select, leave), 46.f), Button::Select);
        }

        if (!UI::Slices::On(canvas)) return;
        DZ::Begin(canvas);
        if (c.still) UI::StyleD::Page(canvas, honey ? 76 : 75);     // without the host's own fade
        P::PagePen(canvas);     // its clip: nothing on the bars beside the picture
        const Pen screen(canvas), atLeft = screen.At(left, 0.f), atRight = screen.At(right, 0.f);
        const auto in = [&](const Pen &pen, float delay, float dx, float dy) {
            return Arrive(pen, c.still, c.shown, Lead + delay, c.reduced ? 0.f : dx, c.reduced ? 0.f : dy);
        };
        const auto fromRight = [&](float delay) { return in(atRight, delay, 140.f, 0.f); };

        const Pen dock = fromRight(0.f);
        Dock(dock, k);
        Flower(dock, k, "corner", honey ? PanelX + 564.f : PanelX - 86.f, honey ? -14.f : -10.f);
        // Behind an invite of the game's: pale, no key on them (Y joins there), no hints at the foot.
        for (int i = 0; i < 2; i++) Plate(fromRight(0.05f + 0.05f * (float)i).Faded(v.held ? 0.6f : 1.f), k, i, !v.held);
        const float cx = x + w / 2.f;
        if (v.guests.empty()) Flower(in(atRight, 0.2f, 0.f, 0.f), k, "spray", cx - 220.f, 590.f);
        else
        {
            if (v.guests.size() < 4) Flower(in(atRight, 0.24f, 0.f, 0.f), k, "spray_small", cx - 132.f, v.guests.size() < 2 ? 740.f : 812.f);
            Guests(k, v, fromRight);
        }

        Title(in(atLeft, 0.f, 0.f, -60.f), k, TR("online.festival_plaza", "Festival Plaza", "Header tab over the Plaza. Max 20"), "hc_t_ticket_36");
        Connection(in(atLeft, 0.05f, 0.f, -60.f), k, v.connection, v.offline);
        if (v.held) return;
        const Pen foot = in(atLeft, 0.3f, 0.f, 60.f);
        Hint(foot, 48.f, FootY, Button::L, party);
        Hint(foot, selectX, FootY, Button::Select, leave);
    }

    // --- The question ---

    bool PlazaQuitMoving(const PlazaQuitClock &c)
    {
        return !c.window.still && (c.window.shown < AskIn + 0.02f || (c.from >= 0 && c.moved < Fade + 0.02f));
    }

    void DrawPlazaQuit(UI::Canvas &canvas, const PlazaQuitView &v, bool honey, const PlazaQuitClock &c, std::vector<UI::Rect> *plates)
    {
        const Tone &k = honey ? HoneyTone : EdgeTone;
        const Flow text = Wrap(O3(34.f), v.text, AskW - 120.f, 2, 1.25f, 20.f);
        const bool two = text.lines.size() > 1;
        const float h = two ? 361.f : 319.f, x = 960.f - AskW / 2.f, y = std::round(520.f - h / 2.f), box = two ? 85.f : 42.5f;
        const float ax = 960.f - AnswerW / 2.f, ay = y + 88.f + box, hintY = y + h + 22.f;
        const std::string choose = TR("online.choose", "Choose", "Online screens: A prompt. Max 14"), stay = v.answers[1];
        const float stayX = ax + HintWidth(Button::A, choose) + 14.f;
        for (int i = 0; i < 2 && plates != nullptr; i++) plates->push_back(DZ::SpotRect(ax, ay + AnswerStep * (float)i, AnswerW, AnswerH));
        UI::Theme::AddPromptHit(DZ::SpotRect(ax, hintY, HintWidth(Button::A, choose), 46.f), Button::A);
        UI::Theme::AddPromptHit(DZ::SpotRect(stayX, hintY, HintWidth(Button::B, stay), 46.f), Button::B);

        if (!UI::Slices::On(canvas)) return;
        DZ::Begin(canvas);
        const bool still = c.window.still;
        if (still) UI::StyleD::Page(canvas, honey ? 78 : 77);
        const float in = Ease(still, c.window.shown, 0.f, AskIn);
        P::PagePen(canvas);
        const Pen screen(canvas);
        Shade(screen, in);
        const Pen pen = screen.At(0.f, still || c.window.reduced ? 0.f : 40.f * (1.f - in)).Faded(in);
        pen.Slice(honey ? (two ? "hc_pz_ask_2" : "hc_pz_ask_1") : two ? "pz_ask_2" : "pz_ask_1", x, y);
        Flower(pen, k, "corner", x + AskW - 88.f, y - 62.f);
        const float top = y + 54.f + (box - text.Height()) / 2.f;
        for (size_t i = 0; i < text.lines.size(); i++)
            pen.Text(text.lines[i], 960.f, top + text.pitch * ((float)i + 0.5f), text.font, White, k.ink, DZ::Anchor::Mid, DZ::Align::Center);
        for (int i = 0; i < 2; i++)
            Answer(pen, k, ax, ay + AnswerStep * (float)i, AnswerW, v.answers[i], Weight(still, c.moved, c.from, i, v.cursor));
        Hint(pen, ax, hintY, Button::A, choose);
        Hint(pen, stayX, hintY, Button::B, stay);
    }
}
}
