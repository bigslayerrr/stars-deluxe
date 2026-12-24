#include "Screens/CaughtStyled.hpp"

#include "Screens/BattlePanelParts.hpp"
#include "Screens/PartyParts.hpp"

namespace OneScreen
{
namespace Screens
{
    using namespace BattlePanelParts;

    static constexpr Color Brown = Rgb(0x3A, 0x24, 0x00);
    static constexpr float TagW = 330.f, Settled = 4.f;

    static float At(float t, float from, float time) { return std::max(0.f, std::min(1.f, (t - from) / time)); }
    static float Out(float k) { return 1.f - std::pow(1.f - k, 5.f); }
    static float Back(float k, float s) { const float u = k - 1.f; return 1.f + (s + 1.f) * u * u * u + s * u * u; }

    bool CaughtMoving(const CaughtClock &c) { return c.closed >= 0.f ? c.closed < CaughtOut + 0.02f : c.shown < (c.reduced ? 1.f : Settled + 0.02f); }

    static void Gauge(const Pen &pen, const CaughtView &v, bool honey, float x, float y, float w, float h)
    {
        const Status st = StatusFor(v.status);
        if (!st.text.empty())
        {
            const float ring = Even(4.f, v.scale);
            pen.Fill(x - ring, y - ring, w + 2.f * ring, h + 2.f * ring, 7.f + ring, st.fill);
        }
        pen.Gauge(x, y, w, h, v.maxHp != 0 ? (float)v.hp / v.maxHp : 0.f, honey ? P::Look::Honeycomb : P::Look::Edge);
    }
    // The ball of a species caught before, the name, gender, shiny; all inside x..right.
    static void Name(const Pen &pen, const CaughtView &v, float x, float mid, float right, const Font &f, float least, bool honey)
    {
        if (v.before)
        {
            pen.Slice("ball_ok_26", honey ? x : x - 34.f, mid - 13.f);
            if (honey) x += 33.f;
        }
        const float after = 8.f + (v.gender <= 1 ? 34.f : 0.f) + (v.shiny ? 32.f : 0.f);
        x += Mid(pen, v.name, x, mid, f, White, Navy, right - x - after, least) + 8.f;
        if (v.gender <= 1)
        {
            pen.Slice(v.gender == 0 ? "gender_male_26" : "gender_female_26", x, mid - 13.f);
            x += 34.f;
        }
        if (v.shiny) pen.Slice("bl_star", x, mid - 15.f);
    }
    // Condition, Pokerus, hidden ability: from the plate to the left.
    static void Marks(const Pen &pen, const CaughtView &v, float right, float mid)
    {
        const Status st = StatusFor(v.status);
        if (!st.text.empty())
        {
            right -= StatusWidth(st);
            StatusPill(pen, v.scale, st, right, mid - 20.f);
            right -= 14.f;
        }
        if (v.pokerus != 0)
        {
            right -= PartyParts::PokerusWidth(v.pokerus, 28.f);
            PartyParts::Pokerus(pen, v.pokerus, right, mid - 14.f, 28.f);
            right -= 8.f;
        }
        if (v.hiddenAbility) SmallPill(pen, v.scale, TR("mon.ha", "HA", "Pill beside a hidden ability, abbreviated. Max 3"), right, mid - 14.f, Gold, Brown, true);
    }

    static void EdgePlate(const Pen &pen, const CaughtView &v)
    {
        const float x = 1450.f, y = 98.f;
        pen.Slice("hp_foe_470x64", x, y);
        const Font f = Ol(34.f);
        pen.Level(v.level, x + 424.f, y - 46.f, f, 22.f, Rgb(0xFF, 0xD2, 0x3F), White, Navy);
        Name(pen, v, x + 42.f, y - 29.f, x + 424.f - Pen::LevelWidth(v.level, f, 22.f) - 14.f, f, 18.f, false);
        Gauge(pen, v, false, x + 102.f, y + 18.f, 324.f, 28.f);
        Marks(pen, v, 1434.f, 130.f);
    }
    static void HoneyPlate(const Pen &pen, const CaughtView &v)
    {
        const float x = 1397.f, y = 46.f, L = x + 89.f;
        pen.Slice("hc_plate_foe_480x92", x, y);
        pen.Slice("hc_gem_white_114_back", x - 48.f, y - 5.f);
        if (v.icon != 0) pen.Icon(v.icon, x + 9.f, y + 45.f, 63.f, false);
        pen.Slice("hc_gem_114_frame", x - 48.f, y - 5.f);
        const Font f = { 27.f, 1000, false, 0.f, 0.f, 0.f };
        const float lw = std::round(Pen::LevelWidth(v.level, f, 19.f) + 30.f), lx = x + 440.f - lw, ring = Even(3.f, v.scale);
        pen.Fill(lx - ring, y + 11.f - ring, lw + 2.f * ring, 34.f + 2.f * ring, 17.f + ring, Navy);
        pen.Fill(lx, y + 11.f, lw, 34.f, 17.f, Rgb(0xFF, 0xD2, 0x40));
        pen.Level(v.level, lx + lw - 15.f, y + 14.5f, f, 19.f, Brown, Brown, Brown);
        Name(pen, v, L, y + 28.f, lx - 14.f, Ol(31.f), 13.f, true);
        Gauge(pen, v, true, L, y + 52.f, 351.f, 24.f);
        float tx = L;
        for (int i = 0; i < 2; i++)
            if (v.types[i] < 18 && (i == 0 || v.types[1] != v.types[0])) tx += pen.TypePill(v.types[i], tx, y + 90.f, 22.f) + 6.f;
        Marks(pen, v, 1335.f, 92.f);
    }

    void DrawCaught(UI::Canvas &canvas, const CaughtView &v, bool honey, const CaughtClock &c)
    {
        const float gone = c.closed < 0.f ? 0.f : std::pow(At(c.closed, 0.f, CaughtOut), 3.f), in = Out(At(c.shown, 0.f, 0.5f));
        if (gone >= 1.f || in <= 0.f) return;
        DZ::Begin(canvas);
        const Pen all = Pen(canvas).At(-DZ::PictureLeft(), 0.f).Scaled(v.scale, 1920.f, 0.f).At(c.reduced ? 0.f : 60.f * gone, 0.f).Faded(1.f - gone);
        // The plate comes in as the battle's own does (Hud::PlateMotionAt).
        const Pen plate = all.At(c.reduced || honey ? 0.f : 560.f * (1.f - in), c.reduced || !honey ? 0.f : -30.f * (1.f - in)).Faded(std::min(1.f, c.reduced ? in : 3.f * in));
        if (honey) HoneyPlate(plate, v); else EdgePlate(plate, v);

        const float q = At(c.shown, 0.35f, 0.4f);
        if (q <= 0.f) return;
        const float h = honey ? 64.f : 70.f, x = honey ? 1877.f - TagW : 1920.f - TagW, y = honey ? 184.f : 188.f;
        // No overshoot in Edge: it would open a gap at the picture's edge.
        const Pen tag = all.At(c.reduced ? 0.f : honey ? 60.f * (1.f - Back(q, 0.9f)) : 400.f * (1.f - Out(q)), 0.f).Faded(std::min(1.f, 2.f * q));
        tag.Slice(honey ? "hc_bl_caught" : "bl_caught", x, y);
        tag.Slice("bl_ball_44", x + (honey ? 28.f : 36.f), y + h / 2.f - 22.f);
        Mid(tag, TR("battle.caught", "Caught!", "Gold tag under the Pok\xC3\xA9mon you just caught. Max 12"), x + (honey ? 88.f : 98.f), y + h / 2.f,
            Font{ 38.f, 1000, true, 0.f, 0.f, 0.f }, Brown, Brown, TagW - 130.f, 22.f);
        static const float sparks[5][3] = { { -16.f, 4.f, 34.f }, { 30.f, -20.f, 22.f }, { 250.f, -18.f, 26.f }, { 200.f, 2.f, 20.f }, { -30.f, 52.f, 20.f } };
        for (int i = 0; i < 5; i++)
        {
            const float size = sparks[i][2], sx = x + sparks[i][0], sy = y + sparks[i][1] + (i == 3 ? h : 0.f);
            float pop = 1.f;
            if (!c.reduced)
            {
                // They pop, twinkle a while, then rest.
                const float calm = At(c.shown, 1.05f, 0.5f) * (1.f - At(c.shown, 2.8f, Settled - 2.8f));
                pop = Back(At(c.shown, 0.6f + 0.06f * i, 0.35f), 1.5f) * (1.f + 0.12f * calm * std::sin(5.f * c.shown + 1.7f * i));
            }
            if (pop <= 0.01f) continue;
            char name[16];
            std::snprintf(name, sizeof(name), "bl_spark_%d", (int)size);
            tag.Scaled(pop, sx + size / 2.f, sy + size / 2.f).Faded(std::min(1.f, pop)).Slice(name, sx, sy);
        }
    }

    UI::Rect CaughtBox(void) { return DZ::LayerRect(1040.f - DZ::PictureLeft(), 30.f, 888.f, 262.f); }
}
}
