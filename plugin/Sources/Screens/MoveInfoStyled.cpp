#include "Screens/MoveInfoStyled.hpp"

#include "Screens/MenuParts.hpp"

namespace OneScreen
{
namespace Screens
{
    using namespace MenuParts;

    static constexpr float HeadH = 74.f, TileW = 212.f;
    struct Place { float x, y, w, h, left, right, top, tileH, tileStep; };
    static const Place Edge = { 1160.f, 312.f, 760.f, 270.f, 1196.f, 1886.f, 404.f, 48.f, 55.f };
    static const Place Honey = { 1172.f, 288.f, 700.f, 250.f, 1204.f, 1842.f, 378.f, 44.f, 50.f };

    float MoveInfoIn(const MoveInfoClock &c)
    {
        const auto k = [](float t, float d) { return std::max(0.f, std::min(1.f, t / d)); };
        const float in = 1.f - std::pow(1.f - k(c.shown, 0.3f), 3.f);
        return c.closed < 0.f ? in : in * (1.f - std::pow(k(c.closed, 0.2f), 3.f));
    }

    bool MoveInfoMoving(const MoveInfoClock &c)
    {
        return c.closed >= 0.f ? c.closed < 0.22f : c.shown < 0.32f || (c.from >= 0 && c.cursor < 0.16f);
    }

    static void Card(const Pen &pen, const Tone &k, const Place &at, const MoveRow &m)
    {
        const u8 type = m.type < 18 ? m.type : 0;
        char name[40];
        std::snprintf(name, sizeof(name), "%sbl_mdesc_%s", k.honey ? "hc_" : "", P::TypeSlug(type));
        pen.Slice(name, at.x, at.y);
        // The head: name and type.
        const float pill = std::max(116.f, P::TypePillWidth(type, 28.f)), px = at.right - pill;
        pen.TypePill(type, px, at.y + (k.honey ? 25.f : 23.f), 28.f, 116.f);
        Mid(pen, m.name, at.left, at.y + HeadH / 2.f + (k.honey ? 2.f : 0.f), Font{ 40.f, 1000, true, 2.6f, 3.f, 0.f }, White, P::TypeInk(type, 0.62f), px - at.left - 24.f, 24.f);
        // Category, power, accuracy.
        for (int i = 0; i < 3; i++)
        {
            const float y = at.top + i * at.tileStep, mid = y + at.tileH / 2.f;
            InfoRow(pen, k, at.left - 6.f, y, TileW, at.tileH);
            if (i == 0)
            {
                if (m.category > 2) continue;
                static const char *const cats[3] = { "cat_stat_28", "cat_phys_28", "cat_spec_28" };
                const std::string words[3] = { TR("move.cat.status", "Status", "Move category. Max 10"), TR("move.cat.physical", "Physical", "Move category. Max 10"),
                                               TR("move.cat.special", "Special", "Move category. Max 10") };
                pen.Slice(cats[m.category], at.left + 8.f, mid - 10.f);
                Mid(pen, words[m.category], at.left + 46.f, mid, O2(23.f), White, k.ink, TileW - 62.f, 15.f);
                continue;
            }
            const bool known = i == 1 ? m.power > 0 && m.power <= 250 && m.category != 0 : m.accuracy > 0 && m.accuracy <= 100;
            const std::string value = known ? std::to_string(i == 1 ? m.power : m.accuracy) : "\xE2\x80\x94";
            Mid(pen, value, at.left + TileW - 24.f, mid, O2(26.f), White, k.ink, 0.f, 0.f, DZ::Align::Right);
            Font f = LabelFont(18.f);
            f.spacing = 0.5f;
            Mid(pen, UI::Theme::Upper(i == 1 ? TR("move.power", "Power", "Move detail label. Max 12") : TR("move.accuracy", "Accuracy", "Move detail label. Max 12")),
                at.left + 10.f, mid, f, k.label, k.ink, TileW - 50.f - P::TextWidth(value, O2(26.f)), 11.f);
        }
        // The description, in the middle of its room.
        std::string text = m.description.empty() ? std::string(TR("move.no_description", "Description unavailable", "Move card in battle. Max 40")) : m.description;
        for (char &c : text) if (c == '\n' || c == '\r') c = ' ';
        const float x = at.left + TileW + 14.f, h = at.h - HeadH - (k.honey ? 34.f : 38.f);
        const Flow flow = Wrap(Font{ 26.f, 800, false, 2.2f, 2.f, 0.f }, text, at.right - x, 7, 1.26f, 17.f, h, true);
        Put(pen, flow, x, at.top + (h - flow.Height()) / 2.f, m.description.empty() ? k.soft : White, k.ink);
    }

    void DrawMoveInfo(UI::Canvas &canvas, const BattleSnapshot &snap, u8 cursor, bool honey, const MoveInfoClock &c)
    {
        const float q = MoveInfoIn(c);
        if (q <= 0.f || snap.moveCount == 0) return;
        const Tone &k = honey ? HoneyTone : EdgeTone;
        const Place &at = honey ? Honey : Edge;
        const int n = std::min<int>(snap.moveCount, 4), i = std::min<int>(cursor, n - 1);
        DZ::Begin(canvas);
        const float away = c.reduced ? 0.f : 1.f - q;
        const Pen pen = Pen(canvas).At(honey ? 0.f : (at.w + 40.f) * away, honey ? 26.f * away : 0.f).Faded(std::min(1.f, 1.6f * q));
        // Another move: its card over the last one's, 14 px up into place.
        const float p = c.from >= 0 && c.from < n && c.from != i ? 1.f - std::pow(1.f - std::max(0.f, std::min(1.f, c.cursor / 0.14f)), 3.f) : 1.f;
        if (p < 1.f) Card(pen, k, at, snap.moves[c.from]);
        Card(pen.At(0.f, c.reduced ? 0.f : 14.f * (1.f - p)).Faded(p), k, at, snap.moves[i]);
    }

    UI::Rect MoveInfoBox(bool honey)
    {
        const Place &at = honey ? Honey : Edge;
        return DZ::LayerRect(at.x - 8.f, at.y - 8.f, 1920.f - at.x + 8.f, at.h + 24.f);
    }
}
}
