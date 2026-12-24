#include "Screens/VideoStyled.hpp"

#include "Screens/MenuParts.hpp"
#include "UI/StyleD.hpp"

namespace OneScreen
{
namespace Screens
{
    using namespace MenuParts;
    using UI::Theme::Button;

    // 1080p mockup px.
    static constexpr float PanelX = 760.f, PanelY = 54.f, BarY = 806.f, BarH = 104.f, FootY = 950.f;
    static constexpr float SlimX = 300.f, SlimY = 892.f, SlimW = 1320.f, SlimH = 132.f, SlimBarY = 916.f, SlimBarH = 84.f;
    static constexpr float Change = 0.2f, FootIn = 0.3f;
    static constexpr Color Dark = Rgb(0x3A, 0x24, 0x00), Badge = Rgb(0x14, 0x18, 0x2B);

    static float InnerX(bool honey) { return honey ? 808.f : 816.f; }
    static float InnerW(bool honey) { return honey ? 1016.f : 1044.f; }

    static std::string BackWord(void) { return TR("prompt.back", "Back", "Button hint beside B: go back. Max 10"); }
    // The X menu's two lines as one: "Kampf-", "video" is one word.
    static std::string TitleWord(void)
    {
        const std::string two = TR("xmenu.name.battle_video", "Battle\nVideo", "X menu button, two lines split by \\n. Game's own word. Max 10 per line");
        std::string out;
        for (size_t i = 0; i < two.size(); i++)
        {
            if (two[i] != '\n') out += two[i];
            else if (out.empty() || out.back() != '-') out += ' ';
            else if (i + 1 < two.size() && two[i + 1] >= 'a' && two[i + 1] <= 'z') out.pop_back();
        }
        return out;
    }

    // --- The bar ---

    struct Bar { float x, y, w, h; };
    static Bar BarOf(const VideoView &v, bool honey)
    {
        if (VideoIsPage(v)) return Bar{ InnerX(honey), BarY, InnerW(honey), BarH };
        const float back = std::round(P::ChipWidth(BackWord()));
        return Bar{ SlimX + 70.f + back, SlimBarY, SlimW - 118.f - back, SlimBarH };
    }

    // Three dots that hop while the game's recorder comes up.
    static void Dots(const Pen &pen, const Tone &k, float cx, float cy, const VideoClock &c)
    {
        for (int i = 0; i < 3; i++)
        {
            const float up = c.still || c.reduced ? 0.f : 2.5f + 2.5f * std::sin(c.wait * 7.f - (float)i * 1.1f);
            const float x = cx - 22.f + 16.f * (float)i, y = cy - 6.f - up;
            pen.Fill(x - 3.f, y - 3.f, 18.f, 18.f, 9.f, k.ink);
            pen.Fill(x, y, 12.f, 12.f, 6.f, i == VideoDot(c) ? Gold : White);
        }
    }

    static void DrawBar(const Pen &pen, const Tone &k, const Bar &b, float busy, const VideoClock &c)
    {
        const std::string plate = std::string(k.honey ? "hc_" : "") + (b.h > 90.f ? "v_bar_104" : "v_bar_84");
        const float cap = b.h > 90.f ? 60.f : 50.f, mid = b.y + b.h / 2.f, size = std::round(b.h * 0.36f), room = b.w - 250.f;
        const auto fit = [&](const std::string &text) { return P::Fit(O3(size), text, room, 10.f); };
        if (busy > 0.f)
        {
            pen.H3(plate.c_str(), b.x, b.y, b.w, cap, cap);
            const std::string text = TR("video.opening", "Opening...", "Battle Video screen: shown on the option while the Vs. Recorder opens. Max 16");
            const Font f = fit(text);
            const float x = b.x + (b.w - P::TextWidth(text, f) - 60.f) / 2.f;
            const Pen in = pen.Faded(busy);
            Dots(in, k, x + 22.f, mid, c);
            in.Text(text, x + 60.f, mid, f, White, k.ink, DZ::Anchor::Mid);
        }
        if (busy < 1.f)
        {
            const Pen out = pen.Faded(1.f - busy);
            out.H3((plate + "_sel").c_str(), b.x, b.y, b.w, cap, cap);
            Bloom(out, k, b.h > 90.f ? 60 : 48, b.x + 8.f, mid, 1.f);
            const std::string text = TR("video.open", "Open the Vs. Recorder", "Battle Video screen: the option that opens the game's Vs. Recorder. Max 26");
            const Font f = Bare(fit(text), true);
            const float disc = std::round(b.h * 0.54f), x = b.x + (b.w - disc - 16.f - P::TextWidth(text, f)) / 2.f;
            out.Fill(x, mid - disc / 2.f, disc, disc, disc / 2.f, Badge);
            out.Scaled(disc / 40.f, x + disc / 2.f, mid).Face(Button::A, x + disc / 2.f - 16.f, mid - 16.f);
            out.Text(text, x + disc + 16.f, mid, f, Dark, Dark, DZ::Anchor::Mid);
        }
    }

    // --- The page ---

    static void Recorder(const Pen &pen, const Tone &k, float busy, float off)
    {
        const std::string own = k.honey ? "hc_v_rec_" : "v_rec_";
        // The leaves last: behind a recorder still fading in they would show through it.
        Flower(pen.Faded(std::max(0.f, 3.f * pen.Alpha() - 2.f)).Scaled(1.48f, 378.f, 502.f), k, "nest", 138.f, 292.f);
        // Each over the one before, so nothing shows through while they change.
        const auto one = [&](const char *name, float alpha) { if (alpha > 0.f) pen.Slice((own + name).c_str(), 78.f, 236.f, alpha); };
        if (off < 1.f && busy < 1.f) one("on", 1.f);
        if (off < 1.f) one("busy", busy);
        one("off", off);
    }

    static void PageOf(const Pen &screen, const Tone &k, const VideoView &v, const VideoClock &c)
    {
        const bool still = c.still, honey = k.honey;
        const auto in = [&](float delay, float dx, float dy) { return Arrive(screen, still, c.shown, 0.05f + delay, c.reduced ? 0.f : dx, c.reduced ? 0.f : dy); };
        const float ix = InnerX(honey), iw = InnerW(honey);
        const float off = v.state == VideoState::Empty ? Ease(still, c.changed, 0.f, Change) : 0.f, stays = 1.f - off;
        const float busy = v.state == VideoState::Intro ? (v.opening ? Ease(still, c.opened, 0.f, Fade) : 0.f) : v.wasOpening ? 1.f : 0.f;

        Recorder(in(0.02f, -140.f, 0.f), k, busy, off);
        Title(in(0.f, 0.f, -60.f), k, TitleWord(), "hc_t_video_36");

        const Pen right = in(0.f, 140.f, 0.f);
        // The Pokedex's panel, 24 px narrower.
        right.H3(honey ? "hc_d_panel_top" : "d_panel_top", PanelX, PanelY, honey ? 1112.f : 1160.f + DZ::Side(), 110.f, honey ? 110.f : 12.f);
        Flower(right, k, "line_left", PanelX, PanelY + 532.f);
        if (stays > 0.f) Flower(right, k, "cluster", (honey ? 1872.f : 1920.f + DZ::Side()) - 380.f, PanelY + 692.f, stays);

        const Pen head = in(0.06f, 140.f, 0.f);
        const std::string title = v.title != nullptr && !v.title->empty() ? *v.title : TitleWord();
        head.Text(title, ix, 104.f, P::Fit(O3(58.f), title, iw, 10.f), White, k.ink);
        head.Fill(ix, 190.f, iw, 4.f, 2.f, Rgb(0xFF, 0xFF, 0xFF, 0x47));
        head.Fill(ix, 190.f, 150.f, 4.f, 2.f, Gold);

        // The game's explanation, its own lines, all in one size.
        const Pen body = in(0.1f, 140.f, 0.f);
        const std::vector<std::string> &lines = *v.lines;
        Font f = { 32.f, 800, false, 2.2f, 2.f, 0.f };
        for (const std::string &l : lines) f = P::Fit(f, l, iw - 72.f, 10.f);
        const float count = (float)lines.size(), pitch = std::min(std::round(f.size * 1.72f), std::floor(330.f / count));
        f.size = std::min(f.size, std::floor(pitch / 1.2f));
        const float boxH = count * pitch + 56.f, top = 226.f, end = top + boxH, r = honey ? 26.f : 16.f;
        body.Fill(ix, top, iw, boxH, r, honey ? Rgb(4, 40, 60, 0x80) : Rgb(8, 24, 70, 0x6B));
        body.Ring(ix, top, iw, boxH, r, 2.f, Rgb(0xFF, 0xFF, 0xFF, 0x1A));
        for (size_t i = 0; i < lines.size(); i++)
            body.Text(lines[i], ix + 36.f, top + 28.f + pitch * ((float)i + 0.5f), f, White, k.ink, DZ::Anchor::Mid);

        const float cx = ix + iw / 2.f;
        const Pen late = in(0.22f, 0.f, 0.f);
        const bool tall = boxH > 330.f;
        if (stays > 0.f)
        {
            if (!tall) Flower(late, k, "spray_small", cx - 132.f, (end + BarY) / 2.f - 92.f, stays);
            DrawBar(in(0.16f, 140.f, 0.f).Faded(stays), k, BarOf(v, honey), busy, c);
        }
        if (off > 0.f)
        {
            if (tall) Flower(late, k, "spray_small", cx - 132.f, end + 34.f, off);
            else Flower(late, k, "spray", cx - 220.f, end + 26.f, off);
            Mid(late.Faded(off), TR("video.empty", "There is no Battle Video.", "Battle Video screen: nothing recorded yet. Max 34"), cx, end + (tall ? 262.f : 384.f),
                O3(38.f), White, k.ink, iw - 40.f, 22.f, DZ::Align::Center);
        }
        // Not while it opens: no key does anything then.
        in(FootIn, 0.f, 60.f).Faded(std::max(1.f - busy, off)).Chip(ix, FootY, Button::B, BackWord());
    }

    // --- The slim bar ---

    static void Slim(const Pen &screen, const Tone &k, const VideoView &v, const VideoClock &c)
    {
        const Pen pen = Arrive(screen, c.still, c.shown, 0.05f, 0.f, c.reduced ? 0.f : 60.f);
        const float mid = SlimY + SlimH / 2.f, back = P::ChipWidth(BackWord());
        if (v.state == VideoState::Empty) { pen.Chip(SlimX, mid - 23.f, Button::B, BackWord()); return; }
        pen.Slice(k.honey ? "hc_v_slim" : "v_slim", SlimX, SlimY);
        const float busy = v.state == VideoState::Intro && v.opening ? Ease(c.still, c.opened, 0.f, Fade) : 0.f;
        // Less than half as strong while it opens: B does nothing then, and the hint takes no taps.
        pen.Faded(1.f - 0.55f * busy).Chip(SlimX + 42.f, mid - 23.f, Button::B, BackWord());
        if (v.state == VideoState::Intro) { DrawBar(pen, k, BarOf(v, k.honey), busy, c); return; }
        Mid(pen, TR("video.window", "Use the small window (L+R) for this page.", "Battle Video screen: a page this screen doesn't show. The small window is the game's bottom screen. Max 50"),
            SlimX + 78.f + back, mid, O3(34.f), White, k.ink, SlimW - 148.f - back, 22.f);
    }

    // --- All of it ---

    int VideoDot(const VideoClock &c) { return c.still ? 0 : (int)(c.wait * 3.f) % 3; }

    bool VideoMoving(const VideoView &v, const VideoClock &c)
    {
        if (c.still) return false;
        if (c.shown < 0.05f + FootIn + In + 0.02f) return true;
        if (v.state == VideoState::Empty) return VideoIsPage(v) && c.changed < Change + 0.02f;
        return v.state == VideoState::Intro && v.opening && (!c.reduced || c.opened < Fade + 0.02f);
    }

    void DrawVideo(UI::Canvas &canvas, const VideoView &v, bool honey, const VideoClock &c)
    {
        if (!UI::Slices::On(canvas) || v.state == VideoState::Unknown) return;
        DZ::Begin(canvas);
        const Tone &k = honey ? HoneyTone : EdgeTone;
        if (!VideoIsPage(v))
        {
            if (c.still) UI::StyleD::Page(canvas, honey ? 74 : 73);     // without the host's own fade
            Slim(P::PagePen(canvas), k, v, c);
            return;
        }
        UI::StyleD::Page(canvas, honey ? 72 : 71);
        const Pen screen = P::PagePen(canvas);
        Backdrop(canvas, k);
        PageOf(screen, k, v, c);
    }

    UI::Rect VideoBox(const VideoView &v)
    {
        if (VideoIsPage(v)) return UI::Rect{ 0, 0, 400, 240 };
        const float s = DZ::Fit();
        return DZ::LayerRect(960.f - 680.f * s, 540.f + 332.f * s, 1360.f * s, 208.f * s);
    }

    bool VideoOnBar(float x, float y, const VideoView &v, bool honey)
    {
        // Back from the layer to the page, which shrinks about its middle on a narrow picture (PagePen).
        const float fit = DZ::Fit(), px = 960.f + ((x + DZ::Left) * DZ::Scale - 960.f) / fit, py = 540.f + (y * DZ::Scale - 540.f) / fit;
        const Bar b = BarOf(v, honey);
        return v.state == VideoState::Intro && px >= b.x - 10.f && px <= b.x + b.w + 10.f && py >= b.y - 10.f && py <= b.y + b.h + 10.f;
    }
}
}
