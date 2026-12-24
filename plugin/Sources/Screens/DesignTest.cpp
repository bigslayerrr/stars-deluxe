#include "Screens/DesignTest.hpp"

#include "UI/Design.hpp"
#include "UI/Device.hpp"
#include "UI/Record.hpp"
#include "UI/SplitLayer.hpp"

namespace OneScreen
{
    using namespace UI::Design;

    static bool s_on = false, s_dirty = false;
    static UI::SplitLayer s_layer;

    bool DesignTestCommand(const std::string &line, std::string &out)
    {
        if (line == "design test on" || line == "design test off")
        {
            s_on = line == "design test on";
            s_dirty = true;
            out = s_on ? "design test: on" : "design test: off";
            return true;
        }
        return false;
    }

    // Mockup 01's header, connection chip, dock and the two option plates, plus the L / SELECT chips.
    static void Draw(UI::Canvas &canvas)
    {
        DrawSlice(canvas, "header_navy_520x72", 48, 48);
        DrawText(canvas, "Festival Plaza", 94, 84, HTitle(), Anchor::Mid);
        Fill(canvas, 48, 144 + 5, 230, 46, 23, UI::Rgb(8, 12, 30, 89));
        Fill(canvas, 48, 144, 230, 46, 23, ChipFill);
        Circle(canvas, 48 + 16 + 7, 144 + 23, 7, UI::Rgb(0x38, 0xE0, 0x4A));
        DrawText(canvas, "Link \xC2\xB7 Cable", 48 + 16 + 14 + 10, 144 + 23, ChipText(), Anchor::Mid);
        DrawSlice(canvas, "dock_plaza_700x984", 1220, 48);
        DrawText(canvas, "PLAY ONLINE", 1268, 92, SectionHead());
        DrawSlice(canvas, "option_battle_604x150_sel", 1268, 130);
        DrawText(canvas, "Link Battle", 1268 + 140, 130 + 52, Title(44), Anchor::Mid);
        DrawText(canvas, "Single or Double, with a guest", 1268 + 142, 130 + 98, Sub(22), Anchor::Mid);
        DrawSlice(canvas, "option_trade_604x150", 1268, 300);
        DrawText(canvas, "Link Trade", 1268 + 140, 300 + 52, Title(44), Anchor::Mid);
        DrawText(canvas, "Swap Pok\xC3\xA9mon with a guest", 1268 + 142, 300 + 98, Sub(22), Anchor::Mid);
        const float x = Chip(canvas, 48, 986, "button_L_32", "Party");
        Chip(canvas, 48 + x + 16, 986, "button_select", "Leave the Plaza");
        StatusPill(canvas, 1700, 520, "In your Plaza", UI::Rgb(0x1F, 0xAE, 0x6A));
        // Accent and symbol check (both fonts): de/es/it/fr/pt-BR letters and the gender signs.
        DrawSlice(canvas, "header_navy_520x72", 48, 420);
        DrawText(canvas, "Gr\xC3\xB6\xC3\x9F" "e \xC3\x9C" "ber Ni\xC3\xB1o \xE2\x99\x82\xE2\x99\x80", 94, 456, HTitle(), Anchor::Mid);
        DrawText(canvas, "Se\xC3\xB1" "al \xC2\xB7 Citt\xC3\xA0 \xC2\xB7 Pok\xC3\xA9mon \xC2\xB7 Tr\xC3\xA8s \xC2\xB7 \xC3\xA7\xC3\xA3\xC3\xB5 \xC2\xBF\xC2\xA1", 94, 530, Sub(30), Anchor::Mid);
    }

    bool DesignTestOnScreen(const CTRPluginFramework::Screen &screen)
    {
        if (!screen.IsTop) return false;
        if (!s_on || !UI::Record::HostActive())
        {
            s_layer.Hide();
            return false;
        }
        s_layer.wide = true;
        s_layer.Present(SurfaceFromScreen(screen), s_dirty, 1, [](UI::Canvas &canvas, int) { Draw(canvas); });
        s_dirty = false;
        return false;
    }
}
