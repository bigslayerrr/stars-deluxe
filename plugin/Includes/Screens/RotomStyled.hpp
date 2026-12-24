#pragma once
// Rotom's field prompts in Alola Edge and Hau'oli Honeycomb: the "Rotom wants to talk" plate and the chip on
// Rotom's text box. The box is TalkStyled's, the answers are ChoiceStyled's; RotomPrompt.cpp says what is up.
#include <string>

#include "Screens/ChoiceStyled.hpp"
#include "Screens/RotomPromptView.hpp"
#include "Screens/TalkStyled.hpp"
#include "UI/Raster.hpp"

namespace OneScreen
{
namespace Screens
{
    // The plate; `small`: after its first seconds, only the name. Rotom itself is the caller's to draw, on RotomSpot.
    void DrawRotomPlate(UI::Canvas &canvas, bool small, bool honey);
    UI::Rect RotomPlateBox(void);
    // The plate on the 400 x 240 layer, for taps.
    UI::Rect RotomPlateRect(bool small, bool honey);
    // Rotom's place on it, 1080p px: 84 high.
    struct Spot { float x, y, w, h; };
    Spot RotomSpot(bool small, bool honey);

    // Rotom's line in the text box: laid out for what else is on the box, and whether A goes on.
    TalkView RotomTalk(const RotomView &v);
    // "A Stop the reel" while the reel spins; "Answering..." while an answer is on its way, where the line leaves room.
    void DrawRotomChip(UI::Canvas &canvas, const RotomView &v, const TalkView &talk);

    // What a tap at (x, y) does: `rows` as the answers are drawn, `plate` the text box.
    RotomKey RotomStyledTap(const RotomView &v, const ChoiceRows &rows, const UI::Rect &plate, float x, float y, int &answer);
    // How long it takes to read a reply: 2 s, and 1 s for every 18 letters.
    u32 RotomReplyMs(const std::string &text);
}
}
