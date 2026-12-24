#include "Screens/GameHelperStyled.hpp"

#include "Screens/BattlePanelParts.hpp"

namespace OneScreen
{
namespace Screens
{
    using namespace BattlePanelParts;

    // The corner window is the host's: 480 px tall with a 12 px rim on Android and Windows (from y 548), 540 on the Mac (from 526).
    // The bar ends above the taller one.
    struct BarAt { float x, y, w, h, text, right; };
    static const BarAt EdgeBar = { 1136.f, 448.f, 784.f, 72.f, 44.f, 1894.f }, HoneyBar = { 1162.f, 444.f, 739.f, 70.f, 40.f, 1867.f };
    static constexpr float HelpW = 640.f, HelpY = 40.f;
    static float CardLeft(bool honey) { return (honey ? 1880.f : 1920.f) - HelpW; }

    static std::string Choose(void) { return TR("prompt.choose", "Choose", "Button hint beside A: choose this. Max 10"); }
    static bool IsBar(GameHelper what) { return what == GameHelper::Screen || what == GameHelper::Question; }

    bool GameHelperMoving(const GameHelperClock &c) { return c.shown < 0.32f; }

    static void Bar(const Pen &pen, bool all, bool honey)
    {
        const BarAt &b = honey ? HoneyBar : EdgeBar;
        const float mid = b.y + b.h / 2.f, top = mid - 23.f;
        pen.Slice(honey ? "hc_bl_ghbar" : "bl_ghbar", b.x, b.y);
        float right = b.right;
        const auto chip = [&](float w) { right -= w; const float x = right; right -= 10.f; return x; };
        if (all) pen.Chip(chip(P::ChipWidth(Back())), top, Button::B, Back());
        pen.Chip(chip(P::ChipWidth(Choose())), top, Button::A, Choose());
        pen.ChipOf(all ? "bl_button_pad_32" : "button_updown_32", chip(P::ChipWidth("")), top, "");
        const float x = b.x + b.text;
        Mid(pen, TR("battle.help.below", "Choose below", "On the game's own bottom screen: pick there. Max 18"), x, mid, O3(32.f), White, Navy, right - x - 2.f, 17.f);
    }

    static void Row(const Pen &pen, const Tone &k, float x, float y, float w, float key, const std::string &text)
    {
        Mid(pen, text, x + key + 16.f, y + 28.f, O2(27.f), White, k.ink, w - key - 40.f, 17.f);
    }
    static void Card(const Pen &pen, bool caught, const std::string &panelKey, bool honey)
    {
        const Tone &k = honey ? HoneyTone : EdgeTone;
        const float X = CardLeft(honey), x = X + (honey ? 30.f : 34.f), w = HelpW - (honey ? 60.f : 64.f), mid = HelpY + 41.f;
        char name[32];
        std::snprintf(name, sizeof(name), "%sbl_ghcard_%s", honey ? "hc_" : "", caught ? "caught" : "ask");
        pen.Slice(name, X, HelpY);
        if (caught)
        {
            pen.Slice("bl_ball_44", x, mid - 22.f);
            Mid(pen, TR("battle.caught", "Caught!", "Gold tag under the Pok\xC3\xA9mon you just caught. Max 12"), x + 60.f, mid, Font{ 40.f, 1000, true, 0.f, 0.f, 0.f },
                Rgb(0x3A, 0x24, 0x00), Navy, HelpW - 140.f, 26.f);
        }
        else
            Mid(pen, TR("battle.help.asks", "The game asks", "Title over a question on the game's own bottom screen. Max 20"), x, mid, O3(40.f),
                White, Navy, HelpW - 140.f, 26.f);
        const auto line = [&](int i) { return HelpY + 94.f + 64.f * i; };
        const float face = P::ChipWidth("");
        const auto button = [&](int i, float left, float wide, Button b, const std::string &text) {
            InfoRow(pen, k, left, line(i), wide, 56.f);
            pen.Chip(left + 6.f, line(i) + 5.f, b, "");
            pen.TapsAs(left, line(i), wide, 56.f, b);       // the whole row, not only the button's face
            Row(pen, k, left, line(i), wide, face, text);
        };
        if (caught)
        {
            button(0, x, w, Button::A, TR("battle.help.nick", "Give a nickname (keyboard below)", "Beside A, after a catch: the keyboard comes on the bottom screen. Max 36"));
            button(1, x, w, Button::B, TR("battle.help.no_nick", "Next, no nickname", "Beside B, after a catch. Max 28"));
        }
        else
        {
            InfoRow(pen, k, x, line(0), w, 56.f);
            pen.ChipOf("button_updown_32", x + 6.f, line(0) + 5.f, "");
            Row(pen, k, x, line(0), w, face, TR("battle.help.choices", "The choices are below", "The answers are on the game's own bottom screen. Max 32"));
            const float half = (w - 10.f) / 2.f;
            button(1, x, half, Button::A, Choose());
            button(1, x + half + 10.f, half, Button::B, Back());
        }
        // The key that shows the bottom screen, as the settings have it.
        const std::string keys = UI::Theme::FormatPromptText(panelKey);
        const Font f = P::Fit(Font{ 21.f, 1000, false, 0.f, 0.f, 0.f }, keys, 170.f, 12.f);
        const float in = std::max(66.f, std::round(P::TextWidth(keys, f) + 28.f)), y = line(2);
        InfoRow(pen, k, x, y, w, 56.f);
        pen.H3("chip_46", x + 6.f, y + 5.f, in + 16.f, 25.f, 25.f);
        pen.Fill(x + 14.f, y + 12.f, in, 32.f, 16.f, White);
        pen.Text(keys, x + 14.f + in / 2.f, y + 28.f, f, Rgb(0x14, 0x18, 0x2B), Rgb(0x14, 0x18, 0x2B), DZ::Anchor::Mid, DZ::Align::Center);
        Row(pen, k, x, y, w, in + 16.f, TR("battle.help.show", "Show the bottom screen", "Beside the key that shows it. Max 30"));
    }

    void DrawGameHelper(UI::Canvas &canvas, GameHelper what, const std::string &panelKey, bool honey, float scale, const GameHelperClock &c)
    {
        const float t = std::max(0.f, std::min(1.f, c.shown / 0.3f)), in = 1.f - std::pow(1.f - t, 3.f);
        if (t <= 0.f) return;
        DZ::Begin(canvas);
        const float away = c.reduced ? 0.f : 1.f - in;
        const bool bar = IsBar(what);
        const Pen pen = Pen(canvas).At(-DZ::PictureLeft(), 0.f).Scaled(bar ? 1.f : scale, 1920.f, 0.f)
                                   .At(honey ? 0.f : 300.f * away, honey ? (bar ? 30.f : -30.f) * away : 0.f).Faded(std::min(1.f, c.reduced ? in : 2.f * in));
        if (bar) Bar(pen, what == GameHelper::Screen, honey);
        else Card(pen, what == GameHelper::Caught, panelKey, honey);
    }

    UI::Rect GameHelperBox(GameHelper what)
    {
        return IsBar(what) ? DZ::LayerRect(1124.f - DZ::PictureLeft(), 434.f, 804.f, 126.f) : DZ::LayerRect(1228.f - DZ::PictureLeft(), 0.f, 700.f, 360.f);
    }
}
}
