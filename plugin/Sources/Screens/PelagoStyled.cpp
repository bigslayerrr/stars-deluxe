#include "Screens/PelagoStyled.hpp"

#include "Screens/MenuParts.hpp"
#include "UI/StyleD.hpp"

namespace OneScreen
{
namespace Screens
{
    using namespace MenuParts;
    using UI::Theme::Button;

    // 1080p mockup px. The two hints hang on the picture's edges, the isle's plate and "No" on its middle.
    static constexpr float IsleY = 966.f, IsleH = 80.f, FootY = 986.f, NoX = 222.f, NoY = 614.f, Lead = 0.05f, Jump = 0.18f;

    static std::string NoWord(void) { return TR("online.no", "No", "Online screens: B prompt on a question card. Max 10"); }
    // Right above Mohn's name, and never past the picture's left edge.
    static float NoLeft(void) { return std::max(NoX, DZ::PictureLeft() + 48.f); }

    UI::Rect PelagoBox(PelagoView view)
    {
        if (view != PelagoView::Ask) return UI::Rect{ 0, 213, 400, 27 };    // 1080p: 958 to 1080, and past both sides
        const float x = NoLeft();
        return DZ::LayerRect(x - 150.f, NoY - 10.f, HintWidth(Button::B, NoWord()) + 164.f, 72.f);
    }

    bool PelagoMoving(PelagoView view, const PelagoClock &c)
    {
        if (c.still) return false;
        return c.shown < Lead + 0.05f + In + 0.02f || (view == PelagoView::Isle && c.step != 0 && !c.reduced && c.stepped < Jump + 0.02f);
    }

    static void Isle(const Pen &pen, const Tone &k, const PelagoClock &c)
    {
        const std::string word = TR("pelago.isle", "Isle", "Poké Pelago: L and R go to the previous / next isle. Max 10");
        const Font f = O3(36.f);
        const float w = std::max(440.f, std::round(P::TextWidth(word, f) + 330.f)), x = 960.f - w / 2.f, mid = IsleY + IsleH / 2.f;
        pen.H3(k.honey ? "hc_pz_isle" : "pz_isle", x, IsleY, w, 60.f, 60.f);
        // The arrow of the key just pressed jumps once.
        const float up = c.still || c.reduced || c.step == 0 ? 0.f : 7.f * std::max(0.f, 1.f - std::fabs(c.stepped / (Jump / 2.f) - 1.f));
        KeyCap(pen, k, Button::L, x + 62.f, mid);
        pen.Slice("pz_arrow_l", x + 100.f - (c.step < 0 ? up : 0.f), mid - 17.f);
        pen.Text(word, 960.f, mid, f, White, k.ink, DZ::Anchor::Mid, DZ::Align::Center);
        pen.Slice("pz_arrow_r", x + w - 126.f + (c.step > 0 ? up : 0.f), mid - 17.f);
        KeyCap(pen, k, Button::R, x + w - 62.f, mid);
        Bloom(pen, k, 48, x + 8.f, mid, 1.f);
    }

    void DrawPelago(UI::Canvas &canvas, PelagoView view, bool honey, const PelagoClock &c)
    {
        if (!UI::Slices::On(canvas) || view == PelagoView::Other) return;
        DZ::Begin(canvas);
        if (c.still) UI::StyleD::Page(canvas, honey ? 80 : 79);     // without the host's own fade
        P::PagePen(canvas);     // its clip
        const Tone &k = honey ? HoneyTone : EdgeTone;
        const Pen screen(canvas);
        const auto in = [&](float delay, float dx, float dy) { return Arrive(screen, c.still, c.shown, Lead + delay, c.reduced ? 0.f : dx, c.reduced ? 0.f : dy); };
        const float left = DZ::PictureLeft() + 48.f;
        const std::string back = TR("online.back", "Back", "Online screens: B prompt. Max 14");
        if (view == PelagoView::Ask) { Hint(in(0.05f, -140.f, 0.f), NoLeft(), NoY, Button::B, NoWord()); return; }
        if (view == PelagoView::Menu) { Hint(in(0.05f, -140.f, 0.f), left, FootY, Button::B, back); return; }
        const std::string leave = TR("pelago.leave", "Leave", "Poké Pelago: B, back to the game's map. Max 12"), mohn = TR("pelago.mohn", "Mohn", "Poké Pelago: START, Mohn's menu. The character's name. Max 12");
        Hint(in(0.05f, -140.f, 0.f), left, FootY, Button::B, leave);
        Hint(in(0.05f, 140.f, 0.f), DZ::PictureRight() - 48.f - HintWidth(Button::Start, mohn), FootY, Button::Start, mohn);
        Isle(in(0.f, 0.f, 60.f), k, c);
    }
}
}
