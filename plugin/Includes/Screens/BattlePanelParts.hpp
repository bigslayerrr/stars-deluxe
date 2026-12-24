#pragma once

// What the battle's panel on the right (the Bag, the Pokemon list, move learning) draws the same way everywhere:
// the panel's places, its slices, pills, the button hints, a note. Only for the panels' own .cpp files:
// it opens the names they share, as MenuParts.hpp does.

#include "Screens/MenuParts.hpp"

namespace OneScreen
{
namespace BattlePanelParts
{
    using namespace MenuParts;
    using UI::Theme::Button;

    // --- Places: 1080p px on a 16:9 picture; the panel hangs on the real right edge ---

    struct Skin { bool honey; float x, w, pocket, pocketStep, pocketY, gauge; Tone tone; operator const Tone &(void) const { return tone; } };
    inline const Skin Edge = { false, 1088.f, 800.f, 90.f, 102.f, 84.f, 220.f, EdgeTone };
    inline const Skin Honey = { true, 1080.f, 752.f, 76.f, 94.f, 88.f, 172.f, HoneyTone };
    inline const Skin &SkinOf(bool honey) { return honey ? Honey : Edge; }

    inline constexpr float PanelX = 1040.f, PanelY = 54.f, FootY = 950.f;
    // The card below a list, and the line below the Pokemon.
    inline constexpr float CardY = 672.f, CardH = 252.f, LineY = 844.f, LineH = 60.f;
    // --- Small parts ---

    inline constexpr Color Navy = Rgb(0x0B, 0x15, 0x30), Amber = Rgb(0xFF, 0xE5, 0x8A);
    inline constexpr float Quantum = 4.5f / 8.f;    // the host gets places in eighths of a layer px

    // A ring's thickness that comes out the same on every side after `scale`.
    inline float Even(float ring, float scale) { return std::max(1.f, std::round(ring * scale / Quantum)) * Quantum / scale; }

    inline void Own(const Pen &pen, const Skin &k, const char *name, float x, float y, float alpha = 1.f)
    {
        char full[48];
        std::snprintf(full, sizeof(full), "%sbl_%s", k.honey ? "hc_" : "", name);
        pen.Slice(full, x, y, alpha);
    }
    inline Font Ol(float size, bool italic = false, float rim = 2.6f, float drop = 3.f) { return Font{ size, 1000, italic, rim, drop, 0.f }; }
    inline void ItemIcon(const Pen &pen, const UI::Image *icon, float cx, float cy, float size) { if (icon != nullptr) pen.Picture(*icon, 24, cx, cy, size); }

    // A small pill (HA, No effect, In battle) from `x`, or ending there. Its width.
    inline float SmallPill(const Pen &pen, float scale, const std::string &text, float x, float y, Color fill, Color ink, bool toRight, bool draw = true)
    {
        const Font f = P::Fit(Font{ 18.f, 1000, false, 0.f, 0.f, 0.5f }, text, 150.f, 12.f);
        const float w = std::round(P::TextWidth(text, f) + 22.f), ring = Even(2.5f, scale);
        if (toRight) x -= w;
        if (!draw) return w;
        pen.Fill(x - ring, y - ring, w + 2.f * ring, 28.f + 2.f * ring, 14.f + ring, Navy);
        pen.Fill(x, y, w, 28.f, 14.f, fill);
        pen.Text(text, x + w / 2.f, y + 14.f, f, ink, ink, DZ::Anchor::Mid, DZ::Align::Center);
        return w;
    }

    // A condition as the game numbers it (1 to 5), and its big pill.
    struct Status { std::string text; Color fill; const char *icon; };
    inline Status StatusFor(u32 status)
    {
        switch (status)
        {
        case 1: return { TR("mon.status.par", "PAR", "Status pill: paralysis, as the game abbreviates it. Max 4"), Rgb(0xD8, 0xA8, 0x00), "bl_st_PAR" };
        case 2: return { TR("mon.status.slp", "SLP", "Status pill: asleep, as the game abbreviates it. Max 4"), Rgb(0x7A, 0x7F, 0x99), "bl_st_SLP" };
        case 3: return { TR("mon.status.frz", "FRZ", "Status pill: frozen, as the game abbreviates it. Max 4"), Rgb(0x3F, 0xB8, 0xD8), "bl_st_FRZ" };
        case 4: return { TR("mon.status.brn", "BRN", "Status pill: burned, as the game abbreviates it. Max 4"), Rgb(0xE8, 0x60, 0x3A), "bl_st_BRN" };
        case 5: return { TR("mon.status.psn", "PSN", "Status pill: poisoned, as the game abbreviates it. Max 4"), Rgb(0xA0, 0x40, 0xC8), "bl_st_PSN" };
        default: return { "", Clear, "" };
        }
    }
    inline Font StatusFont(void) { return Font{ 27.f, 1000, false, 1.8f, 0.f, 0.5f }; }
    inline float StatusWidth(const Status &s) { return std::round(54.f + P::TextWidth(s.text, StatusFont())); }
    inline void StatusPill(const Pen &pen, float scale, const Status &s, float x, float y)
    {
        const float w = StatusWidth(s), white = Even(6.f, scale), ring = Even(3.f, scale);
        const auto pill = [&](float dy, float r, Color c) { pen.Fill(x - r, y + dy - r, w + 2.f * r, 40.f + 2.f * r, 20.f + r, c); };
        pill(6.f, white, Rgb(8, 12, 30, 0x59));
        pill(0.f, white, White);
        pill(0.f, ring, Navy);
        pill(0.f, 0.f, s.fill);
        pen.Slice(s.icon, x + 9.f, y + 7.f);
        pen.Text(s.text, x + 40.f, y + 20.f, StatusFont(), White, Rgb((u8)(s.fill.r * 2 / 5), (u8)(s.fill.g * 2 / 5), (u8)(s.fill.b * 2 / 5)), DZ::Anchor::Mid);
    }

    inline void Foot(const Pen &pen, const Skin &k, const std::string &a, const std::string &b)
    {
        // Side by side from the left, 14 px apart; smaller words if two long ones don't fit.
        float size = 22.f;
        const auto width = [&] { return (a.empty() ? 0.f : P::ChipWidth(a, size)) + (b.empty() ? 0.f : P::ChipWidth(b, size)) + 14.f; };
        while (size > 14.f && width() > k.w) size -= 1.f;
        float x = k.x;
        if (!a.empty()) x += pen.Chip(x, FootY, Button::A, a, size) + 14.f;
        if (!b.empty()) pen.Chip(x, FootY, Button::B, b, size);
    }
    inline std::string Back(void) { return TR("prompt.back", "Back", "Button hint beside B: go back. Max 10"); }

    // A note (yellow, with its mark) or what is happening, in the place of the description or the line under the plates.
    inline void Say(const Pen &pen, const Skin &k, const std::string &text, bool wait, bool card)
    {
        const float y = card ? CardY : LineY, h = card ? CardH : LineH, x = k.x + (card ? 36.f : 26.f), w = k.w - 2.f * (x - k.x) - 52.f;
        if (card) Own(pen, k, "card", k.x, y);
        else InfoRow(pen, k, k.x, y, k.w, h);
        pen.Slice(wait ? "bl_wait_34" : "bl_note_34", x, y + h / 2.f - 17.f);
        const Flow f = Wrap(O2(card ? 30.f : 26.f), text, w, 2, 1.2f, 19.f, h - 8.f);
        Put(pen, f, x + 52.f, y + (h - f.Height()) / 2.f, wait ? White : Amber, k.tone.ink);
    }
}
}
