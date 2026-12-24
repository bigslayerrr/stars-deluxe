#include "Screens/LevelUpStyled.hpp"

#include "Screens/MenuParts.hpp"

namespace OneScreen
{
namespace Screens
{
    using namespace MenuParts;

    static constexpr float CardY = 306.f, CardH = 506.f, HeadH = 92.f, RowY = CardY + HeadH + 24.f, RowH = 54.f, RowStep = 62.f;
    struct Place { float x, w, left, right; };
    static const Place Edge = { 1340.f, 580.f, 1380.f, 1884.f }, Honey = { 1312.f, 560.f, 1346.f, 1840.f };
    static constexpr Color Brown = Rgb(0x3A, 0x24, 0x00), Risen = Rgb(0xFF, 0xE5, 0x8A);

    static float At(float t, float from, float time) { return std::max(0.f, std::min(1.f, (t - from) / time)); }
    static float Out(float k) { return 1.f - std::pow(1.f - k, 3.f); }
    static float InOut(float k) { return k < 0.5f ? 4.f * k * k * k : 1.f - std::pow(2.f - 2.f * k, 3.f) / 2.f; }
    static float Back(float k) { const float u = k - 1.f; return 1.f + 2.70158f * u * u * u + 1.70158f * u * u; }

    bool LevelUpMoving(const LevelUpView &v, const LevelUpClock &c)
    {
        return c.closed >= 0.f ? c.closed < LevelUpOut + 0.02f : c.shown < 1.65f || (v.totals && c.turned < 0.52f);
    }

    static std::string StatName(int i)
    {
        switch (i)
        {
        case 0:  return TR("mon.hp", "HP", "HP label, as the game abbreviates it. Max 3");
        case 1:  return TR("mon.stat.atk", "Attack", "Stat name, stats row. Max 12");
        case 2:  return TR("mon.stat.def", "Defense", "Stat name, stats row. Max 12");
        case 3:  return TR("mon.stat.spa", "Sp. Atk", "Stat name, stats row. Max 12");
        case 4:  return TR("mon.stat.spd", "Sp. Def", "Stat name, stats row. Max 12");
        default: return TR("mon.stat.spe", "Speed", "Stat name, stats row. Max 12");
        }
    }

    void DrawLevelUp(UI::Canvas &canvas, const LevelUpView &v, bool honey, const LevelUpClock &c)
    {
        const Tone &k = honey ? HoneyTone : EdgeTone;
        const Place &at = honey ? Honey : Edge;
        const float gone = c.closed < 0.f ? 0.f : std::pow(At(c.closed, 0.f, LevelUpOut), 3.f), in = Out(At(c.shown, 0.f, 0.34f));
        if (gone >= 1.f || in <= 0.f) return;
        DZ::Begin(canvas);
        const float away = c.reduced ? 0.f : 1.f - in * (1.f - gone);
        const Pen pen = Pen(canvas).At(-DZ::PictureLeft(), 0.f).Scaled(v.scale, 1920.f, CardY + CardH).At((honey ? 0.f : (at.w + 40.f) * away), honey && !c.reduced ? 30.f * (1.f - in) : 0.f)
                                   .Faded(std::min(1.f, 1.6f * in) * (1.f - gone));
        pen.Slice(honey ? "hc_bl_level" : "bl_level", at.x, CardY);
        const Font big = { 50.f, 1000, false, 0.f, 0.f, 0.f };
        const float head = CardY + HeadH / 2.f + 2.f, room = at.right - Pen::LevelWidth(v.level, big, 27.f) - 24.f - at.left;
        pen.Level(v.level, at.right, head - 25.f, big, 27.f, Brown, Brown, Brown);
        Mid(pen, v.name, at.left, head, Font{ 38.f, 1000, true, 0.f, 0.f, 0.f }, Brown, Brown, room, 24.f);
        // The second page: the numbers count up and move to the row's end, the gains go.
        const float p = !v.totals ? 0.f : c.reduced ? (c.turned > 0.f ? 1.f : 0.f) : InOut(At(c.turned, 0.f, 0.5f));
        static const char *const icons[6] = { "bl_st_hp_28", "bl_st_atk_28", "bl_st_def_28", "bl_st_spa_28", "bl_st_spd_28", "bl_st_spe_28" };
        for (int i = 0; i < 6; i++)
        {
            const float e = Out(At(c.shown, 0.12f + 0.05f * i, 0.28f)), y = RowY + RowStep * i, mid = y + RowH / 2.f;
            const Pen row = pen.At(c.reduced ? 0.f : 40.f * (1.f - e), 0.f).Faded(e);
            if (!row.Visible()) continue;
            const int gain = std::max(0, v.gain[i]);
            InfoRow(row, k, at.left - 12.f, y, at.right - at.left + 24.f, RowH);
            row.Slice(icons[i], at.left + 6.f, mid - 14.f);
            Mid(row, StatName(i), at.left + 48.f, mid, O2(27.f), k.soft, k.ink, at.right - 258.f - at.left, 17.f);
            const float slide = v.gain[i] < 0 ? 1.f : std::max(0.f, std::min(1.f, p * 1.6f - 0.6f));
            Mid(row, std::to_string((int)std::lround(v.before[i] + gain * p)), at.right - 122.f + 102.f * slide, mid,
                Font{ 34.f, 1000, false, 2.6f, 3.f, 0.f }, p > 0.5f && gain > 0 ? Risen : White, k.ink, 0.f, 0.f, DZ::Align::Right);
            const float up = c.reduced ? At(c.shown, 0.12f, 0.2f) : At(c.shown, 0.45f + 0.07f * i, 0.32f), g = (1.f - std::min(1.f, 2.f * p)) * (c.reduced ? up : Back(up));
            if (v.gain[i] < 0 || g <= 0.f) continue;
            const Pen pill = row.Scaled(c.reduced ? 1.f : 0.5f + 0.5f * g, at.right - 47.f, mid).Faded(std::min(1.f, 1.5f * g));
            const float x = at.right - 92.f, top = mid - 19.f;
            pill.Fill(x - 3.f, top - 3.f, 96.f, 44.f, 22.f, Rgb(0x0B, 0x15, 0x30));
            if (gain > 0)
            {
                pill.Fill(x, top, 90.f, 38.f, 19.f, Rgb(0x1F, 0xA2, 0x4C));
                pill.Fill(x + 3.f, top + 2.f, 84.f, 20.f, 10.f, Rgb(0x4F, 0xD8, 0x77, 0xB0));
            }
            else
                pill.Fill(x, top, 90.f, 38.f, 19.f, Rgb(0x1C, 0x2A, 0x52));
            Mid(pill, "+" + std::to_string(gain), at.right - 47.f, mid, Font{ 26.f, 1000, false, gain > 0 ? 1.8f : 0.f, 0.f, 0.f },
                gain > 0 ? White : Rgb(0xB9, 0xC6, 0xDE), gain > 0 ? Rgb(0x0E, 0x5A, 0x2C) : Rgb(0x1C, 0x2A, 0x52), 80.f, 16.f, DZ::Align::Center);
        }
    }

    UI::Rect LevelUpBox(bool honey)
    {
        const float x = (honey ? Honey : Edge).x;
        return DZ::LayerRect(x - 8.f - DZ::PictureLeft(), CardY - 8.f, 1928.f - x, CardH + 24.f);
    }
}
}
