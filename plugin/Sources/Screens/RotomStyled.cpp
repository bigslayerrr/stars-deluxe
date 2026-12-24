#include "Screens/RotomStyled.hpp"

#include "Screens/MenuParts.hpp"
#include "UI/Slices.hpp"

namespace OneScreen
{
namespace Screens
{
    using namespace MenuParts;

    // 1080p mockup px.
    static constexpr float PlateY = 40.f, PlateH = 72.f, TextX = 112.f, KeyGap = 22.f, KeyEnd = 64.f;
    static constexpr float ChipRight = 1692.f, ChipY = 984.f, FullRoom = 1352.f, ChipRoom = 1130.f, TextLeft = 256.f;
    static constexpr Font PlateFont{ 32.f, 1000, false, 2.6f, 3.f, 0.f };

    struct Plate { std::string text, key; float x, w, textW; };
    static Plate PlateOf(bool small, bool honey)
    {
        Plate p;
        p.text = small ? TR("rotom.name", "Rotom", "Speaker tag of Rotom Dex. Max 16")
                       : TR("rotom.wants_to_talk", "Rotom wants to talk", "Plate at the top right while Rotom has something to say. Max 26");
        p.key = TR("rotom.dpad", "D-pad", "On Rotom's plate, before an up arrow: the 3DS's + Control Pad (a bare arrow read as \"walk up\"). Max 14");
        p.textW = P::TextWidth(p.text, PlateFont);
        p.w = std::round(TextX + p.textW + KeyGap + P::TextWidth(p.key, O2(24.f)) + KeyEnd);
        p.x = (honey ? 1880.f : 1890.f) - p.w;
        return p;
    }

    void DrawRotomPlate(UI::Canvas &canvas, bool small, bool honey)
    {
        if (!UI::Slices::On(canvas)) return;
        DZ::Begin(canvas);
        const Tone &k = honey ? HoneyTone : EdgeTone;
        const Plate p = PlateOf(small, honey);
        const Pen pen = Pen(canvas).At(p.x - DZ::PictureLeft(), PlateY);
        // Edge's runs off the picture's side, as the money window does.
        pen.H3(honey ? "hc_bl_talk_money" : "bl_talk_money", 0.f, 0.f, honey ? p.w : p.w + 60.f, 50.f, 45.f);
        const float mid = PlateH / 2.f;
        pen.Text(p.text, TextX, mid, PlateFont, White, k.ink, DZ::Anchor::Mid);
        pen.Text(p.key, TextX + p.textW + KeyGap, mid, O2(24.f), k.label, k.ink, DZ::Anchor::Mid);
        const float cx = p.w - KeyEnd + 10.f + 18.f;
        pen.Fill(cx - 18.f, mid - 18.f, 36.f, 36.f, 18.f, White);
        pen.Arrow(true, cx, mid - 1.f, 18.f, k.ink);
    }

    UI::Rect RotomPlateBox(void) { return DZ::LayerRect(1000.f - DZ::PictureLeft(), 0.f, 920.f, 140.f); }
    UI::Rect RotomPlateRect(bool small, bool honey)
    {
        const Plate p = PlateOf(small, honey);
        return DZ::HitRect(p.x - DZ::PictureLeft(), PlateY, p.w, PlateH);
    }
    Spot RotomSpot(bool small, bool honey)
    {
        return Spot{ PlateOf(small, honey).x - DZ::PictureLeft() + 14.f, PlateY - 12.f, 84.f, 84.f };
    }

    static bool Spinning(const RotomView &v) { return v.mode == RotomMode::Loto && v.loto == RotoLotoStep::Spinning; }

    TalkView RotomTalk(const RotomView &v)
    {
        TalkView t;
        t.name = TR("rotom.name", "Rotom", "Speaker tag of Rotom Dex. Max 16");
        t.rotom = true;
        TalkFit(t, v.whole, Spinning(v) ? ChipRoom : FullRoom);
        // The arrow only where A goes on.
        t.choosing = v.mode != RotomMode::Loto || v.busy || Spinning(v) || v.loto == RotoLotoStep::Fading;
        return t;
    }

    void DrawRotomChip(UI::Canvas &canvas, const RotomView &v, const TalkView &talk)
    {
        if (!UI::Slices::On(canvas)) return;
        const Pen pen(canvas);
        if (Spinning(v) && !v.busy)
        {
            const std::string label = TR("rotom.stop_reel", "Stop the reel", "Button hint beside A while the Roto Loto's reel spins. Max 18");
            pen.Chip(ChipRight - P::ChipWidth(label), ChipY, UI::Theme::Button::A, label);
        }
        else if (v.mode == RotomMode::Choice && v.busy)
        {
            const std::string text = TR("rotom.answering", "Answering...", "On Rotom's text box while the player's answer is on its way. Max 20");
            const float w = P::TextWidth(text, Font{ 22.f, 900, false, 0.f, 0.f, 0.f }) + 40.f;
            for (size_t i = 0; i < talk.flow.size(); i++)
                if (TalkLineMid((int)talk.flow.size(), (int)i) + talk.flowSize / 2.f > ChipY - TalkTop && TextLeft + TalkLineWidth(talk, (int)i) > ChipRight - w - 24.f)
                    return;
            pen.MessageChip(ChipRight - w, ChipY, text, w + 1.f);
        }
    }

    RotomKey RotomStyledTap(const RotomView &v, const ChoiceRows &rows, const UI::Rect &plate, float x, float y, int &answer)
    {
        answer = -1;
        if (RotomKeys(v, RotomKeyA, 0) == RotomKey::None) return RotomKey::None;
        if (v.mode == RotomMode::Loto)
            return x >= plate.x && x < plate.Right() && y >= plate.y && y < plate.Bottom() ? RotomKey::Next : RotomKey::None;
        if (rows.pitch <= 0.f || x < rows.x || x >= rows.x + rows.w || y < rows.y || y >= rows.y + 2.f * rows.pitch) return RotomKey::None;
        answer = y < rows.y + rows.pitch ? 0 : 1;
        if (v.answer[answer][0] == 0) { answer = -1; return RotomKey::None; }
        return RotomKey::Answer;
    }

    u32 RotomReplyMs(const std::string &text) { return 2000 + (u32)TalkLetters(text) * 1000 / 18; }
}
}
