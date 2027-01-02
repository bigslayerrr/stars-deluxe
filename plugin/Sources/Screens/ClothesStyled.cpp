#include "Screens/ClothesStyled.hpp"

#include "Screens/BattlePanelParts.hpp"
#include "Screens/MenuParts.hpp"
#include "UI/GameAssets.hpp"
#include "UI/Slices.hpp"

namespace OneScreen
{
namespace Screens
{
    using namespace MenuParts;
    using UI::Theme::Button;
    using BattlePanelParts::SmallPill;

    static constexpr float InTime = 0.22f, MoveTime = 0.12f, TabTime = 0.12f, SwapTime = 0.15f;
    static constexpr float RowX = 1224.f, RowW = 630.f, Mid1 = 1539.f, CardX = 96.f;
    static constexpr int Places = 5;
    static constexpr Color Dark = Rgb(0x3A, 0x24, 0x00), DarkSoft = Rgb(0x5A, 0x42, 0x08), RingInk = Rgb(0x0B, 0x15, 0x30);

    static std::string Own(const Tone &k, const char *name) { return (k.honey ? "hc_" : "") + std::string(name); }

    // The list hangs on the picture's right edge, the rest on its left one. On a picture narrower than 16:9 both are
    // smaller, so the model between them stays free.
    static Pen SidePen(UI::Canvas &canvas, bool right)
    {
        return right ? Pen(canvas).At(-DZ::PictureLeft(), 0.f).Scaled(DZ::Fit(), 1920.f, 0.f) : Pen(canvas).At(DZ::PictureLeft(), 0.f).Scaled(DZ::Fit(), 0.f, 0.f);
    }

    // --- What is up ---

    bool ClothesShows(const ClothesView &v, ClothesPart part)
    {
        const bool mirror = v.rows.empty() && !v.help.empty(), ask = !v.choices.empty() && !v.question.empty();
        switch (part)
        {
            case ClothesPart::List:   return !mirror;
            case ClothesPart::Mirror: return mirror;
            case ClothesPart::Ask:    return ask;
            case ClothesPart::Keys:   return !ask && !mirror;
            default:                  return !ask && !mirror && (!v.message.empty() || (v.cursor >= 0 && !v.dressing));
        }
    }

    // Five of the rows; a longer list scrolls under the cursor in the middle.
    static int FirstRow(const ClothesView &v)
    {
        const int n = (int)v.rows.size();
        return n > Places ? std::max(0, std::min(n - Places, v.cursor - Places / 2)) : 0;
    }
    int ClothesPlace(const ClothesView &v) { return v.cursor < 0 || v.cursor >= (int)v.rows.size() ? -1 : v.cursor - FirstRow(v); }

    static const KisekaeRow *Chosen(const ClothesView &v) { return v.cursor >= 0 && v.cursor < (int)v.rows.size() ? &v.rows[v.cursor] : nullptr; }

    // --- Shared pieces ---

    static void Coin(const Pen &pen, const Tone &k, float x, float y, float size) { pen.At(x, y).Scaled(size, 0.f, 0.f).Slice(Own(k, "bl_talk_coin").c_str(), 0.f, 0.f); }
    static void OwnedPill(const Pen &pen, float right, float y)
    {
        SmallPill(pen, DZ::Fit(), TR("clothes.owned", "Owned", "Clothing shop, pill on a piece the player has already. Max 10"), right, y, Rgb(0x38, 0xA8, 0x60), White, true);
    }
    static Font Thin(float size) { return Font{ size, 800, false, 2.2f, 2.f, 0.f }; }

    // --- The list ---

    static const char *const TabIcons[8] = { "tops", "bottoms", "socks", "shoes", "bags", "hats", "eyewear", "accessories" };
    static std::string TabName(const ClothesView &v)
    {
        if (v.tab < 0) return "";
        if (v.tabs != 8 || v.tab >= 8)
            return Filled(TR("clothes.tab.other", "Type {n}", "Clothing shop, a category without a known name; {n} is its number. Max 14"), { { "n", std::to_string(v.tab + 1) } });
        // The game's own word, in the player's language.
        const UI::GameAssets *assets = UI::GetGameAssets();
        if (assets != nullptr && assets->clothesTypes.size() == 8 && !assets->clothesTypes[v.tab].empty()) return assets->clothesTypes[v.tab];
        switch (v.tab)
        {
            case 0:  return TR("clothes.tab.tops", "Tops", "Category in the clothing shop (the game's own word). Max 26");
            case 1:  return TR("clothes.tab.bottoms", "Bottoms", "Category in the clothing shop: trousers and skirts (the game's own word). Max 26");
            case 2:  return TR("clothes.tab.socks", "Socks", "Category in the clothing shop (the game's own word). Max 26");
            case 3:  return TR("clothes.tab.shoes", "Shoes", "Category in the clothing shop (the game's own word). Max 26");
            case 4:  return TR("clothes.tab.bags", "Bags", "Category in the clothing shop (the game's own word). Max 26");
            case 5:  return TR("clothes.tab.hats", "Hats", "Category in the clothing shop (the game's own word). Max 26");
            case 6:  return TR("clothes.tab.eyewear", "Eyewear", "Category in the clothing shop: glasses (the game's own word). Max 26");
            default: return TR("clothes.tab.accessories", "Accessories", "Category in the clothing shop (the game's own word). Max 26");
        }
    }

    static void Disc(const Pen &pen, float cx, float cy, float r, Color c) { pen.Fill(cx - r, cy - r, 2.f * r, 2.f * r, r, c); }

    static void Tabs(const Pen &pen, const Tone &k, const ClothesView &v)
    {
        constexpr float Y = 122.f;
        if (v.tabs == 8)
        {
            static const float At[8] = { 1260.f, 1340.f, 1419.f, 1499.f, 1579.f, 1659.f, 1738.f, 1818.f };
            for (int i = 0; i < 8; i++)
            {
                const std::string icon = std::string("cl_") + TabIcons[i];
                if (i == v.tab)
                {
                    Disc(pen, At[i], Y, 39.f, RingInk);
                    Disc(pen, At[i], Y, 34.f, White);
                    pen.Slice(Own(k, (icon + "_46").c_str()).c_str(), At[i] - 23.f, Y - 23.f);
                    continue;
                }
                if (v.choices.empty()) pen.Row(TapTab + i, At[i] - 40.f, Y - 40.f, 80.f, 80.f);
                Disc(pen, At[i], Y, 28.f, Rgb(8, 20, 60, 0x73));
                pen.Ring(At[i] - 28.f, Y - 28.f, 56.f, 56.f, 28.f, 2.f, Rgb(0xFF, 0xFF, 0xFF, 0x2E));
                pen.Slice((icon + "_37").c_str(), At[i] - 18.f, Y - 18.f, 0.8f);
            }
        }
        else if (v.tabs > 1 && v.tabs <= 12)
            for (int i = 0; i < v.tabs; i++)
            {
                const float x = Mid1 + 26.f * ((float)i - (float)(v.tabs - 1) / 2.f);
                if (i != v.tab) { Disc(pen, x, Y, 7.f, Rgb(0xFF, 0xFF, 0xFF, 0x66)); continue; }
                Disc(pen, x, Y, 14.f, RingInk);
                Disc(pen, x, Y, 10.f, Gold);
            }
        Mid(pen, TabName(v), Mid1, 196.f, O3(34.f), White, k.ink, 510.f, 20.f, DZ::Align::Center);
        pen.Slice("cl_left_32x36", 1232.f, 178.f);
        pen.Slice("cl_right_32x36", 1814.f, 178.f);
        const bool taps = v.choices.empty();         // not behind the question
        if (taps && v.tab > 0) pen.Row(TapTab + v.tab - 1, 1212.f, 162.f, 90.f, 66.f);
        if (taps && v.tab >= 0 && v.tab + 1 < v.tabs) pen.Row(TapTab + v.tab + 1, 1776.f, 162.f, 90.f, 66.f);
    }

    static void ShopRow(const Pen &row, const Tone &k, const KisekaeRow &r, bool gold)
    {
        const Color ink = gold ? k.ink : White;
        float room = 538.f;
        if (r.fresh)
            room -= SmallPill(row, DZ::Fit(), TR("bag.new", "NEW", "Badge on a newly found item, capitals. Max 6"), 588.f, 18.f,
                              gold ? k.ink : Gold, gold ? Gold : Dark, true) + 14.f;
        Mid(row, r.name, 46.f, 36.f, Bare(O2(32.f), gold), ink, k.ink, room, 18.f);
        Mid(row, r.colour, 46.f, 76.f, Bare(Thin(25.f), gold), gold ? DarkSoft : k.soft, k.ink, 280.f, 16.f);
        if (r.bought) OwnedPill(row, 588.f, 62.f);
        else if (!r.price.empty())
        {
            Mid(row, r.price, 546.f, 76.f, Bare(O2(30.f), gold), ink, k.ink, 210.f, 18.f, DZ::Align::Right);
            Coin(row, k, 556.f, 61.f, 0.75f);
        }
    }
    static void FittingRow(const Pen &row, const Tone &k, const KisekaeRow &r, bool gold)
    {
        const Color ink = gold ? k.ink : White;
        if (r.check >= 0) row.Slice(r.check > 0 ? "cl_tick_40" : "cl_box_40", 46.f, 16.f);
        const float x = r.check >= 0 ? 106.f : 46.f;
        const float w = r.colour.empty() ? 0.f : Mid(row, r.colour, 586.f, 36.f, Bare(Thin(23.f), gold), gold ? DarkSoft : k.soft, k.ink, 170.f, 15.f, DZ::Align::Right) + 14.f;
        Mid(row, r.name, x, 36.f, Bare(O2(29.f), gold), ink, k.ink, 586.f - w - x, 16.f);
    }

    static void Rows(const Pen &pen, const Tone &k, const ClothesView &v, const ClothesClock &c)
    {
        const bool ask = ClothesShows(v, ClothesPart::Ask);
        const int first = FirstRow(v), count = std::min((int)v.rows.size() - first, Places), place = ClothesPlace(v);
        const float top = v.dressing ? 230.f : 234.f, pitch = v.dressing ? 84.f : 128.f, cap = v.dressing ? 50.f : 70.f;
        const std::string own = Own(k, v.dressing ? "b_row" : "b_party");
        const float moved = c.from >= 0 && c.from != place ? Ease(false, c.moved, 0.f, MoveTime) : 1.f;
        // The gold ones last: their white outline reaches over the rows beside them.
        for (int gilt = 0; gilt < 2; gilt++)
            for (int i = 0; i < count; i++)
            {
                const float sel = i == place ? moved : i == c.from ? 1.f - moved : 0.f;
                if ((sel > 0.f) != (gilt == 1)) continue;
                const Pen row = pen.At(RowX, top + pitch * (float)i).Faded(ask && i != place ? 0.45f : 1.f);
                if (sel < 1.f) row.H3(own.c_str(), 0.f, 0.f, RowW, cap, cap);
                if (sel > 0.f) row.H3((own + (ask ? "_gold" : "_gold_sel")).c_str(), 0.f, 0.f, RowW, cap, cap, sel);
                (v.dressing ? FittingRow : ShopRow)(row, k, v.rows[first + i], sel >= 0.5f);
                // Not behind a question, one whose words can't be read (not drawn) either: a tap there would answer it.
                if (v.choices.empty() && (i == place) == (gilt == 1)) row.Row(first + i, 0.f, 0.f, RowW, pitch - 8.f);
            }
        if (v.above || first > 0) pen.Slice(Own(k, "bl_talk_prev").c_str(), 1517.f, 34.f);
        if (v.below || first + count < (int)v.rows.size()) pen.Slice(Own(k, "bl_talk_next").c_str(), 1517.f, v.dressing ? 764.f : 872.f);
    }

    static void List(const Pen &pen, const Tone &k, const ClothesView &v, const ClothesClock &c)
    {
        if (v.dressing) TalkPanel(pen, k, 9, 1190.f, 54.f, k.honey ? 700.f : 780.f);
        else if (k.honey) pen.H3("hc_bl_panel", 1190.f, 54.f, 700.f, 60.f, 60.f);
        else pen.Slice("bl_panel", 1190.f, 54.f);
        Flower(pen, k, "title", k.honey ? 1822.f : 1106.f, k.honey ? 2.f : 0.f);
        Tabs(pen, k, v);
        const Pen in = pen.Faded(Ease(false, c.tab, 0.f, TabTime));
        if (!v.rows.empty()) Rows(in, k, v, c);
        else if (!v.empty.empty())
        {
            Flower(in, k, "spray_small", 1407.f, 330.f);
            const Flow flow = Wrap(O2(32.f), v.empty, 570.f, 3, 1.28f, 20.f);
            for (size_t i = 0; i < flow.lines.size(); i++)
                in.Text(flow.lines[i], Mid1, 540.f + flow.pitch * ((float)i + 0.5f - (float)flow.lines.size() / 2.f), flow.font, k.soft, k.ink, DZ::Anchor::Mid, DZ::Align::Center);
        }
        const std::string a = ClothesShows(v, ClothesPart::Ask) ? TR("prompt.ok", "OK", "Button hint beside A: go on. Max 10")
                              : v.dressing ? TR("prompt.choose", "Choose", "Button hint beside A: choose this. Max 10")
                                           : TR("clothes.buy", "Buy", "Clothing shop, button hint beside A: buy this piece. Max 10");
        const float y = v.dressing ? 694.f : 950.f, w = pen.Chip(1234.f, y, Button::A, a);
        pen.Chip(1234.f + w + 14.f, y, Button::B, TR("prompt.back", "Back", "Button hint beside B: go back. Max 10"));
    }

    // --- At the left ---

    static void Card(const Pen &pen, const Tone &k, const ClothesView &v)
    {
        if (v.dressing)
        {
            TalkPanel(pen, k, 1, CardX, 54.f, 600.f);
            Mid(pen, v.message, 136.f, 115.f, Thin(28.f), White, k.ink, 520.f, 14.f);
            return;
        }
        pen.Slice(Own(k, "bl_confirm").c_str(), CardX, 54.f);
        if (!v.message.empty() && P::WrapLines(Thin(28.f), v.message, 500.f * 0.985f).size() > 2)
        {
            const Flow flow = Wrap(Thin(28.f), v.message, 500.f, 5, 1.28f, 20.f);
            Put(pen, flow, 136.f, 186.f - flow.Height() / 2.f, k.soft, k.ink);
            return;
        }
        const Flow flow = Wrap(Thin(28.f), v.message, 500.f, 2, 1.28f, 20.f);
        Put(pen, flow, 136.f, 100.f - flow.pitch / 2.f, k.soft, k.ink);
        const KisekaeRow *r = Chosen(v);
        if (r == nullptr) return;
        const Font big{ 36.f, 1000, false, 2.6f, 3.f, 0.f };
        Font name = big;
        name.italic = true;
        Mid(pen, r->name, 136.f, 192.f, name, White, k.ink, 500.f, 20.f);
        Mid(pen, r->colour, 136.f, 240.f, Thin(27.f), k.soft, k.ink, 500.f, 16.f);
        if (r->bought) OwnedPill(pen, 636.f, 264.f);
        else if (!r->price.empty())
        {
            Mid(pen, r->price, 586.f, 278.f, big, White, k.ink, 440.f, 20.f, DZ::Align::Right);
            Coin(pen, k, 598.f, 260.f, 0.9f);
        }
    }

    static void Keys(const Pen &pen, const ClothesView &v)
    {
        float y = !v.dressing ? 344.f : v.message.empty() ? 54.f : 204.f;
        const auto key = [&](Button button, const std::string &label) {
            if (label.empty()) return;
            pen.Chip(CardX, y, button, label);
            y += 60.f;
        };
        key(Button::Y, v.buttonY);
        key(Button::X, v.buttonX);
        pen.Chip(CardX, y, Button::L, Button::R, TR("clothes.turn", "Turn", "Clothing shop, button hint beside L and R: turn the character round. Max 12"));
    }

    static void Ask(const Pen &pen, const Tone &k, const ClothesView &v)
    {
        constexpr float X = 396.f, Pitch = 44.f;
        const int n = std::min((int)v.choices.size(), 3);
        TalkPanel(pen, k, n > 2 ? 6 : 5, CardX, 54.f, 600.f);
        // The piece stands under the price's question; the others are about more than one.
        const KisekaeRow *r = v.question.find_first_of("0123456789") != std::string::npos ? Chosen(v) : nullptr;
        const Flow flow = Wrap(Font{ 34.f, 800, false, 2.6f, 3.f, 0.f }, v.question, 480.f, r != nullptr ? 2 : 3, Pitch / 34.f, 18.f);
        float y = 118.f;
        for (const std::string &line : flow.lines) { pen.Text(line, X, y, flow.font, White, k.ink, DZ::Anchor::Mid, DZ::Align::Center); y += Pitch; }
        if (r != nullptr)
        {
            y += 58.f - Pitch;
            Mid(pen, r->name, X, y, O2(28.f), k.soft, k.ink, 520.f, 16.f, DZ::Align::Center);
            Mid(pen, r->colour, X, y + 36.f, Thin(24.f), k.soft, k.ink, 520.f, 16.f, DZ::Align::Center);
        }
        for (int i = 0; i < n; i++)
        {
            const Pen row = pen.At(186.f, 292.f + 80.f * (float)i);
            const bool on = i == v.choice;
            row.H3(Own(k, on ? "bl_talk_row_sel" : "bl_talk_row").c_str(), 0.f, 0.f, 420.f, 40.f, 40.f);
            row.Row(i, 0.f, 0.f, 420.f, 72.f);
            Mid(row, v.choices[i], 210.f, 33.f, Bare(O2(36.f, true), on), on ? Dark : White, k.ink, 340.f, 20.f, DZ::Align::Center);
        }
    }

    // --- The mirror ---

    std::vector<std::pair<std::string, std::string>> MirrorKeys(const std::vector<std::string> &help)
    {
        static const std::string Wide = "\xEF\xBC\x9A", Hard = "\xC2\xA0";      // the full-width colon, the space French puts before one
        const auto trim = [](std::string s) {
            for (bool more = true; more && !s.empty();)
            {
                more = false;
                if (s.back() == ' ') { s.pop_back(); more = true; }
                else if (s.size() >= 2 && s.compare(s.size() - 2, 2, Hard) == 0) { s.resize(s.size() - 2); more = true; }
                else if (s[0] == ' ') { s.erase(0, 1); more = true; }
                else if (s.compare(0, 2, Hard) == 0) { s.erase(0, 2); more = true; }
            }
            return s;
        };
        std::vector<std::pair<std::string, std::string>> out;
        for (const std::string &line : help)
        {
            size_t at = line.find(':'), skip = 1;
            if (at == std::string::npos) { at = line.find(Wide); skip = Wide.size(); }
            if (at != std::string::npos) { out.emplace_back(trim(line.substr(0, at)), trim(line.substr(at + skip))); continue; }
            const std::string more = trim(line);
            if (more.empty()) continue;
            if (out.empty()) out.emplace_back("", "");
            std::string &text = out.back().second;
            text += (text.empty() ? "" : " ") + more;
        }
        return out;
    }

    static void Mirror(const Pen &pen, const Tone &k, const ClothesView &v)
    {
        TalkPanel(pen, k, 7, CardX, 54.f, 660.f);
        Flower(pen, k, "title", 700.f, 6.f);
        Mid(pen, v.mirrorTitle, 136.f, 106.f, O3(36.f), White, k.ink, 580.f, 20.f);
        const auto keys = MirrorKeys(v.help);
        for (size_t i = 0; i < keys.size() && i < 3; i++)
        {
            const float y = 176.f + 124.f * (float)i;
            Mid(pen, keys[i].first, 136.f, y, O2(24.f), k.label, k.ink, 580.f, 16.f);
            InfoRow(pen, k, 136.f, y + 24.f, 580.f, 64.f);
            Mid(pen, keys[i].second, 160.f, y + 56.f, Thin(28.f), White, k.ink, 532.f, 20.f);
        }
        pen.Chip(136.f, 566.f, Button::B, TR("prompt.back", "Back", "Button hint beside B: go back. Max 10"));
    }

    // --- All of it ---

    bool ClothesSwapping(const ClothesClock &c) { return c.swap < SwapTime; }
    bool ClothesMoving(const ClothesClock &c)
    {
        return c.shown < InTime + 0.02f || (c.from >= 0 && c.moved < MoveTime + 0.02f) || c.tab < TabTime + 0.02f || c.swap < SwapTime + 0.02f;
    }

    UI::Rect ClothesBox(ClothesPart part)
    {
        static const float Boxes[5][4] = { { 1090.f, 0.f, 830.f, 1080.f }, { 80.f, 40.f, 620.f, 300.f }, { 80.f, 40.f, 640.f, 540.f }, { 80.f, 40.f, 640.f, 500.f }, { 80.f, 0.f, 760.f, 660.f } };
        const float *b = Boxes[(int)part], fit = DZ::Fit();
        const float x = part == ClothesPart::List ? DZ::PictureRight() - (1920.f - b[0]) * fit : DZ::PictureLeft() + b[0] * fit;
        return DZ::LayerRect(x, b[1] * fit, b[2] * fit, b[3] * fit);
    }

    void DrawClothes(UI::Canvas &canvas, ClothesPart part, const ClothesView &v, bool honey, const ClothesClock &c, bool leaving)
    {
        if (!UI::Slices::On(canvas) || !ClothesShows(v, part)) return;
        DZ::Begin(canvas);
        const Tone &k = honey ? HoneyTone : EdgeTone;
        const bool list = part == ClothesPart::List;
        const float in = Ease(false, c.shown, 0.f, InTime), swap = Ease(false, c.swap, 0.f, SwapTime);
        const Pen pen = SidePen(canvas, list).At(c.reduced ? 0.f : (list ? 60.f : -60.f) * (1.f - in), 0.f).Faded(in * (list || part == ClothesPart::Mirror ? 1.f : leaving ? 1.f - swap : swap));
        switch (part)
        {
            case ClothesPart::List:   List(pen, k, v, c); break;
            case ClothesPart::Card:   Card(pen, k, v); break;
            case ClothesPart::Ask:    Ask(pen, k, v); break;
            case ClothesPart::Keys:   Keys(pen, v); break;
            case ClothesPart::Mirror: Mirror(pen, k, v); break;
        }
    }
}
}
