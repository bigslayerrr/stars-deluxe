#include "Screens/TalkStyled.hpp"

#include "Screens/MenuParts.hpp"
#include "UI/Slices.hpp"

namespace OneScreen
{
namespace Screens
{
    using namespace MenuParts;

    static constexpr float BoxX = 192.f, BoxY = TalkTop, BoxW = 1536.f, BoxH = 200.f, TagH = 66.f, Room = 1352.f, InTime = 0.22f;

    static bool Lead(char c) { return ((u8)c & 0xC0) != 0x80; }
    int TalkLetters(const std::string &text)
    {
        int n = 0;
        for (char c : text) n += Lead(c);
        return n;
    }
    static std::string First(const std::string &text, int letters)
    {
        size_t at = 0;
        for (; at < text.size(); at++)
            if (Lead(text[at]) && letters-- <= 0) break;
        return text.substr(0, at);
    }

    int TalkTyping::PerSecond(u8 speed) { return speed == 1 ? 30 : speed == 2 ? 60 : speed == 3 ? 120 : speed == 4 ? 0 : 55; }
    int TalkTyping::Step(const std::string &line1, const std::string &line2, u32 nowMs, int perSecond)
    {
        const std::string text = line1 + line2;
        if (text != m_text)
        {
            if (m_text.empty() || text.compare(0, m_text.size(), m_text) != 0)
                m_start = perSecond > 0 && !m_last.empty() && line1 == m_last ? nowMs - (u32)(TalkLetters(m_last) * 1000 / perSecond) : nowMs;
            m_text = text;
            m_last = line2.empty() ? line1 : line2;
        }
        const int all = TalkLetters(text);
        return perSecond <= 0 ? all : (int)std::min<uint64_t>((uint64_t)all, (uint64_t)(nowMs - m_start) * (uint64_t)perSecond / 1000);
    }

    int TalkBob(float waiting) { return waiting <= 0.f ? 0 : (int)std::lround(5.f * std::sin(5.f * waiting)); }

    // Rotom's long lines: S 44 for two, 38 for three, 32 for four.
    static Font FlowFont(float size) { return Font{ size, 800, false, 2.6f, 3.f, 0.f }; }
    void TalkFit(TalkView &v, const std::string &text, float room)
    {
        static constexpr float sizes[4] = { 44.f, 44.f, 38.f, 32.f };
        room *= 0.985f;     // the host gets sizes in eighths of a layer pixel: up to 1.4 % more
        std::string one = text;
        for (char &c : one) if (c == '\n' || c == '\r') c = ' ';
        for (int most = 1; most <= 4; most++)
            for (v.flowSize = sizes[most - 1]; v.flowSize >= (most < 4 ? sizes[most - 1] : 10.f); v.flowSize -= 1.f)
            {
                v.flow = P::WrapLines(FlowFont(v.flowSize), one, room);
                if (!v.flow.empty() && v.flow.back().empty()) v.flow.pop_back();
                bool fits = (int)v.flow.size() <= most;
                // A text op holds 200 bytes (UI/Record.cpp).
                for (const std::string &l : v.flow) fits = fits && l.size() <= 200 && P::TextWidth(l, FlowFont(v.flowSize)) <= room;
                if (fits) return;
            }
        v.flowSize = 10.f;
    }
    float TalkLineMid(int lines, int i)
    {
        static constexpr float mids[4][4] = { { 106.f }, { 78.f, 142.f }, { 60.f, 108.f, 156.f }, { 50.f, 88.f, 126.f, 164.f } };
        return mids[std::max(1, std::min(4, lines)) - 1][std::max(0, std::min(3, i))];
    }
    float TalkLineWidth(const TalkView &v, int i) { return P::TextWidth(v.flow[i], FlowFont(v.flowSize)); }

    static int All(const TalkView &v)
    {
        int n = TalkLetters(v.line1) + TalkLetters(v.line2);
        for (const std::string &l : v.flow) n += TalkLetters(l);
        return n;
    }
    bool TalkMoving(const TalkView &v, const TalkClock &c) { return c.shown < InTime + 0.02f || c.letters < All(v); }

    // The speaker's colour with its shadow, then the slice: light, shade and outline.
    static void Tag(const Pen &pen, const TalkView &v, bool honey)
    {
        const Font f{ 38.f, 1000, false, 0.f, 0.f, 0.f };
        const float w = std::round(P::TextWidth(v.name, f) + 84.f), h = TagH, y = BoxY - 42.f;
        const float x = BoxX + (v.rotom ? 66.f + 4.5f * (float)v.rotomIn : honey ? 44.f : 40.f);
        float xy[2 * 12];
        int n = 0;
        const auto to = [&](float px, float py) { xy[2 * n] = x + px; xy[2 * n + 1] = y + py; n++; };
        if (honey)
        {
            to(0.f, h / 2.f); to(h * 0.3f, 0.f);
            for (int i = 0; i <= 8; i++)
            {
                const float a = 3.14159265f * ((float)i / 8.f - 0.5f);
                to(w - h / 2.f + h / 2.f * std::cos(a), h / 2.f + h / 2.f * std::sin(a));
            }
            to(h * 0.3f, h);
        }
        else
        {
            to(22.f, 0.f); to(w, 0.f); to(w - 22.f, h); to(0.f, h);
        }
        pen.At(0.f, 7.f).Path(xy, n, Rgb(8, 10, 30, 0x5C));
        pen.Path(xy, n, v.tag);
        pen.H3(honey ? "hc_bl_talk_tag" : "bl_talk_tag", x, y, w, 40.f, 40.f);
        pen.Text(v.name, x + 42.f, y + h / 2.f, f, v.ink, v.ink, DZ::Anchor::Mid);
    }

    void DrawTalk(UI::Canvas &canvas, const TalkView &v, bool honey, const TalkClock &c)
    {
        if ((v.line1.empty() && v.line2.empty() && v.flow.empty()) || !UI::Slices::On(canvas)) return;
        DZ::Begin(canvas);
        const float t = std::max(0.f, std::min(1.f, c.shown / InTime)), in = 1.f - std::pow(1.f - t, 3.f);
        const Pen pen = Pen(canvas).At(0.f, c.reduced ? 0.f : 40.f * (1.f - in)).Faded(in);
        pen.Slice(honey ? "hc_bl_talk_box" : "bl_talk_box", BoxX, BoxY);
        pen.Slice(honey ? "hc_bl_talk_flora" : "bl_talk_flora", BoxX + BoxW - 96.f, BoxY - 52.f);

        // Both lines at one size, whatever is typed of them so far.
        Font f{ 44.f, 800, false, 2.6f, 3.f, 0.f };
        f = P::Fit(P::Fit(f, v.line1, Room, 22.f), v.line2, Room, 22.f);
        const Color ink = honey ? HoneyTone.ink : EdgeTone.ink;
        const bool two = !v.line1.empty() && !v.line2.empty(), named = !v.name.empty();
        const auto line = [&](const std::string &text, float y, int letters) {
            if (letters > 0) pen.Text(First(text, letters), BoxX + 64.f, BoxY + y, f, White, ink, DZ::Anchor::Mid);
        };
        if (!v.flow.empty())
        {
            f = FlowFont(v.flowSize);
            int left = c.letters;
            for (size_t i = 0; i < v.flow.size(); left -= TalkLetters(v.flow[i++])) line(v.flow[i], TalkLineMid((int)v.flow.size(), (int)i), left);
        }
        else if (two)
        {
            line(v.line1, named ? 78.f : 68.f, c.letters);
            line(v.line2, named ? 142.f : 134.f, c.letters - TalkLetters(v.line1));
        }
        else
            line(v.line1.empty() ? v.line2 : v.line1, named ? 106.f : 100.f, c.letters);
        if (!v.choosing && c.letters >= All(v))
            pen.Slice(honey ? "hc_bl_talk_next" : "bl_talk_next", BoxX + BoxW - 92.f, BoxY + BoxH - 66.f + (c.reduced ? 0.f : (float)TalkBob(c.waiting)));
        if (named) Tag(pen, v, honey);
    }

    UI::Rect TalkBox(bool rotom)
    {
        return rotom ? DZ::LayerRect(60.f, 580.f, 1720.f, 500.f) : DZ::LayerRect(170.f, 780.f, 1610.f, 300.f);
    }
    UI::Rect TalkPlate(void) { return UI::Rect{ 30, 188, 341, 44 }; }
}
}
