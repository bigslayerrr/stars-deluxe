#pragma once

// The clothing shops and fitting rooms in Alola Edge and Hau'oli Honeycomb (layout:
// the design files). Pure code: tests/ build it. KisekaeScreen.cpp reads the game's screen.

#include <string>
#include <utility>
#include <vector>

#include "UI/Raster.hpp"
#include "Widescreen.hpp"

namespace OneScreen
{
namespace Screens
{
    struct ClothesView
    {
        std::vector<KisekaeRow> rows;               // prices: digits only
        int cursor = -1, tab = -1, tabs = 0, choice = -1;
        std::string message, buttonY, buttonX;      // the buttons that can be pressed now
        std::string question, empty, mirrorTitle;
        std::vector<std::string> choices, help;
        bool above = false, below = false, dressing = false;
    };
    // The pieces round the player's model, a layer each. Which of them are up.
    // Its rows and tabs take taps (UI::Theme::CaptureRows): a row by its number on the list, a tab by its own with this added; while the
    // question is up, only its answers.
    static constexpr int TapTab = 100;
    enum class ClothesPart { List, Card, Ask, Keys, Mirror };
    bool ClothesShows(const ClothesView &view, ClothesPart part);

    // Seconds since it came up, the gold plate moved (from the place `from` on the list), the category changed, and the
    // card and the question changed places; 99: long ago (Menu Motion Off gives only that).
    struct ClothesClock { float shown = 99.f, moved = 99.f, tab = 99.f, swap = 99.f; int from = -1; bool reduced = false; };
    bool ClothesMoving(const ClothesClock &clock);
    // The card, the hints and the question are still seen while they fade out.
    bool ClothesSwapping(const ClothesClock &clock);

    // `leaving`: it goes, `view` is the one it was last drawn for.
    void DrawClothes(UI::Canvas &canvas, ClothesPart part, const ClothesView &view, bool honey, const ClothesClock &clock = ClothesClock(), bool leaving = false);
    UI::Rect ClothesBox(ClothesPart part);
    // The place on the list (0 to 4) of the row under the cursor; -1: none.
    int ClothesPlace(const ClothesView &view);
    // The mirror's help in pairs: a button, and what it does.
    std::vector<std::pair<std::string, std::string>> MirrorKeys(const std::vector<std::string> &help);
}
}
