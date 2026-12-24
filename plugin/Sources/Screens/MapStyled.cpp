#include "Screens/MapStyled.hpp"

#include <cstring>

#include "Screens/BattlePanelParts.hpp"
#include "Screens/MenuParts.hpp"
#include "UI/Entrance.hpp"

namespace OneScreen
{
namespace Screens
{
    using namespace MenuParts;
    using UI::Theme::Button;

    // 1080p mockup px, in the picture's middle at every width, as the app's rectangle for the bottom screen.
    static constexpr float Left = 412.f, Room = 740.f;

    // The island in the player's language; "" for other maps (Aether Paradise, a building's own).
    static std::string Island(const MapView &v)
    {
        if (!v.hasIsland) return "";
        switch (v.island)
        {
        case 0: return TR("map.island.melemele", "Melemele Island", "Map: the island's name as the game writes it. Max 24");
        case 1: return TR("map.island.akala", "Akala Island", "Map: the island's name as the game writes it. Max 24");
        case 2: return TR("map.island.ulaula", "Ula'ula Island", "Map: the island's name as the game writes it. Max 24");
        case 3: return TR("map.island.poni", "Poni Island", "Map: the island's name as the game writes it. Max 24");
        default: return "";
        }
    }

    int MapNeedle(int yaw)
    {
        const int turned = ((180 - yaw) % 360 + 360) % 360;
        return (turned + 7) / 15 % 24;
    }

    bool MapDrawnSame(const MapView &a, const MapView &b)
    {
        return a.known == b.known && a.indoor == b.indoor && a.hasIsland == b.hasIsland && a.island == b.island
            && a.zone == b.zone && MapNeedle(a.yaw) == MapNeedle(b.yaw) && std::strcmp(a.place, b.place) == 0
            && std::strcmp(a.sub, b.sub) == 0 && std::strcmp(a.key, b.key) == 0;
    }

    static void Place(const Pen &pen, const Tone &k, const MapView &v)
    {
        const bool two = v.sub[0] != 0;
        const std::string place = v.place[0] ? std::string(v.place) : "Zone " + std::to_string(v.zone);
        Mid(pen, place, Left, two ? 146.f : 176.f, Font{ 62.f, 1000, true, 3.4f, 5.f, 0.f }, White, k.ink, Room, 34.f);
        if (two) Mid(pen, v.sub, Left, 212.f, Font{ 34.f, 1000, false, 2.6f, 3.f, 0.f }, k.soft, k.ink, Room, 20.f);

        const float y = two ? 262.f : 250.f;
        float x = Left;
        const std::string island = Island(v);
        if (!island.empty())
        {
            const Font f{ 30.f, 1000, false, 2.4f, 2.f, 0.f };
            const float w = std::round(P::TextWidth(island, f) + 104.f);
            InfoRow(pen, k, x, y, w, 60.f);
            pen.Slice("m_pin_36x42", x + 20.f, y + 9.f);
            Mid(pen, island, x + 74.f, y + 30.f, f, White, k.ink);
            x += w + 20.f;
        }
        if (v.indoor)
            BattlePanelParts::SmallPill(pen, 1.f, TR("map.indoors", "Indoors", "Map: small pill, the player is inside a building. Max 12"),
                                        x, y + 16.f, Gold, Rgb(0x3A, 0x24, 0x00), false);
    }

    static void Compass(const Pen &pen, const Tone &k, const MapView &v)
    {
        if (k.honey) pen.At(1260.f, 98.f).Scaled(0.8f, 0.f, 0.f).Slice("hc_p_gem_egg_330", 0.f, 0.f);
        else pen.At(1272.f, 94.f).Scaled(0.8f, 0.f, 0.f).Slice("p_disc_300", 0.f, 0.f);
        pen.Slice(k.honey ? "hc_m_ticks_224" : "m_ticks_224", 1280.f, 102.f);
        const Color navy = Rgb(0x0B, 0x15, 0x30);
        pen.Text("N", 1392.f, k.honey ? 134.f : 126.f, Flat(34.f), navy, navy, DZ::Anchor::Mid, DZ::Align::Center);
        if (!v.known) return;
        char needle[16];
        std::snprintf(needle, sizeof(needle), "m_needle_%02d", MapNeedle(v.yaw));
        pen.Slice(needle, 1322.f, 144.f);
    }

    // "none": KeysToString without a map key.
    static bool PlainKey(const char *key) { return key[0] == 0 || std::strcmp(key, "none") == 0 || std::strcmp(key, "B") == 0; }
    static std::string CloseWord(void) { return TR("prompt.close", "Close", "Button hint beside B: close this menu. Max 10"); }
    static Font KeyFont(const char *key) { return P::Fit(Flat(19.f), key, 180.f, 10.f); }
    static float KeyPill(const char *key) { return std::max(50.f, std::round(P::TextWidth(key, KeyFont(key)) + 20.f)); }

    float MapHintWidth(const char *key)
    {
        const std::string close = CloseWord();
        if (PlainKey(key)) return P::ChipWidth(close);
        return std::round(P::TextWidth(close, Flat(22.f, 900)) + 128.f) + KeyPill(key) - 50.f;
    }

    static void Hint(const Pen &pen, const MapView &v)
    {
        const float x = std::round(MapHintMid - MapHintWidth(v.key) / 2.f), y = MapHintY;
        const std::string close = CloseWord();
        if (PlainKey(v.key)) { pen.Chip(x, y, Button::B, close); return; }
        const Font word = Flat(22.f, 900), key = KeyFont(v.key);
        const float pill = KeyPill(v.key), more = pill - 50.f;
        const Color dark = Rgb(0x14, 0x18, 0x2B);
        pen.H3("chip_46", x, y, MapHintWidth(v.key), 25.f, 25.f);
        pen.Face(Button::B, x + 8.f, y + 7.f);
        pen.Fill(x + 46.f, y + 8.f, pill, 30.f, 15.f, White);
        pen.Text(v.key, x + 46.f + pill / 2.f, y + 23.f, key, dark, dark, DZ::Anchor::Mid, DZ::Align::Center);
        pen.Text(close, x + 108.f + more, y + 23.f, word, White, White, DZ::Anchor::Mid);
    }

    void DrawMapStyled(UI::Canvas &canvas, const MapView &v, bool honey)
    {
        if (!UI::Slices::On(canvas)) return;
        // At once in every Menu Motion: the app shows and hides the map under it at once too.
        canvas.Page(54, (u8)UI::Entrance::PageInstant);
        DZ::Begin(canvas);
        const Tone &k = honey ? HoneyTone : EdgeTone;
        const Pen pen(canvas);
        pen.Slice(honey ? "hc_m_panel_1228x1000" : "m_panel_1228x1000", 346.f, 18.f);
        pen.Slice(honey ? "hc_x_flora_corner_212" : "x_flora_corner_192", 246.f, honey ? 860.f : 896.f);
        Flower(pen, k, "title", 1496.f, -4.f);
        if (v.known) Place(pen, k, v);
        Compass(pen, k, v);
        Hint(pen, v);
    }

    void DrawFlyingMapStyled(UI::Canvas &canvas, bool honey)
    {
        if (!UI::Slices::On(canvas)) return;
        canvas.Page(54, (u8)UI::Entrance::PageInstant);
        DZ::Begin(canvas);
        const Pen pen = Pen(canvas).At(-DZ::PictureLeft(), 0.f);
        pen.Slice(honey ? "hc_m_fly_1008x756" : "m_fly_1008x756", FlyingMap[0], FlyingMap[1]);
        Flower(pen, honey ? HoneyTone : EdgeTone, "title", 1800.f, 0.f);
    }

    UI::Rect FlyingMapStyledBox(void) { return DZ::LayerRect(838.f - DZ::PictureLeft(), 0.f, 1082.f, 840.f); }

    UI::Rect MapStyledBox(void) { return DZ::LayerRect(246.f, 0.f, 1428.f, 1080.f); }
}
}
