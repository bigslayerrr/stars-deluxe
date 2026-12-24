#include "Screens/KeyboardStyled.hpp"

#include "Screens/MenuParts.hpp"
#include "Settings.hpp"
#include "UI/Slices.hpp"
#include "UI/StyleD.hpp"

namespace OneScreen
{
namespace Screens
{
    using namespace MenuParts;
    using UI::Theme::Button;

    static constexpr Color Dark = Rgb(0x3A, 0x24, 0x00), RingInk = Rgb(0x0B, 0x15, 0x30);
    static constexpr float KeyH = 100.f, KeyMid = 49.f, Near = 9.f, InTime = 0.2f, MoveTime = 0.08f, Middle = 960.f;
    static constexpr int NameMax = 16;      // KeyboardGame::text

    // --- Keys ---

    struct KeyLook { const char *slice; float w; };
    static KeyLook LookOf(KeyKind kind, bool on)
    {
        switch (kind)
        {
            case KeyKind::Delete: return { "k_delete_338x100", 338.f };
            case KeyKind::Ok:     return { "k_ok_406x100", 406.f };
            case KeyKind::Space:  return { "k_space_1338x100", 1338.f };
            case KeyKind::Shift:  return { on ? "k_shift_on_466x100" : "k_shift_466x100", 466.f };
            default:              return { "k_letter_122x100", 122.f };
        }
    }

    struct KeyBox { float x, y, w; };
    // As on the game's own screen, 6.76 times as wide. The Space key starts right under the first one (7 px further left there).
    static KeyBox BoxOf(int index)
    {
        const KeyboardKey &k = KeyboardKeys()[index];
        const float x = k.kind == KeyKind::Space ? 56.f : std::round(49.f + ((float)KeyboardGameRect(index).x - 20.f) * 6.76f);
        return { x, 292.f + 118.f * (float)k.row, LookOf(k.kind, false).w };
    }

    int KeyboardStyledTap(float x, float y)
    {
        // Back from the layer to the page, which shrinks about its middle on a narrow picture (PagePen).
        const float fit = DZ::Fit();
        const float px = Middle + ((x + DZ::Left) * DZ::Scale - Middle) / fit, py = 540.f + (y * DZ::Scale - 540.f) / fit;
        int best = -1;
        float bestD = 0.f;
        for (int i = 0; i < (int)KeyboardKeys().size(); i++)
        {
            const KeyBox b = BoxOf(i);
            const float dx = std::max(0.f, std::max(b.x - px, px - (b.x + b.w))), dy = std::max(0.f, std::max(b.y - py, py - (b.y + KeyH)));
            if (dx > Near || dy > Near) continue;
            const float d = dx * dx + dy * dy;
            if (best < 0 || d < bestD) { best = i; bestD = d; }
        }
        return best;
    }

    // `sel`: how gold it is.
    static void Key(const Pen &page, const Tone &k, const KeyboardView &v, int index, float sel)
    {
        const KeyboardKey &key = KeyboardKeys()[index];
        const bool on = key.kind == KeyKind::Shift && v.game.shift;
        const KeyBox b = BoxOf(index);
        const Pen pen = page.At(b.x, b.y);
        const std::string own = k.honey ? "hc_" : "";
        if (sel < 1.f) pen.Slice((own + LookOf(key.kind, on).slice).c_str(), 0.f, 0.f);
        if (sel > 0.f) pen.H3((own + "c_pslot_gold_sel").c_str(), 0.f, 0.f, b.w, 50.f, 50.f, sel);
        const bool gold = sel >= 0.5f;
        const auto text = [&](const std::string &s, float size, float room) {
            Mid(pen, s, b.w / 2.f, KeyMid, Bare(Font{ size, 1000, false, 2.6f, 3.f, 0.f }, gold), gold ? Dark : White, k.ink, room, 20.f, DZ::Align::Center);
        };
        const auto sign = [&](const std::string &name, float x) { pen.Slice((name + (gold ? "_dark" : "")).c_str(), x, 19.f); };
        switch (key.kind)
        {
            case KeyKind::Delete:
                text(TR("keyboard.key.delete", "Delete", "HD name keyboard: the Delete key's label (the game's own word: Effacer, Entf., Borrar, Canc). Max 8"), 40.f, b.w - 44.f);
                break;
            case KeyKind::Space:
                text(TR("keyboard.key.space", "Space", "HD name keyboard: the wide Space key's label (the game's own word: Espace, Leerzeichen, Espacio, Spazio). Max 14"), 40.f, b.w - 44.f);
                break;
            case KeyKind::Ok:    sign("k_return_72x60", 167.f); break;
            case KeyKind::Shift: sign(on ? "k_up_on_72x60" : "k_up_72x60", 197.f); break;
            default:             text(KeyboardKeyText(index, v.game.shift), 52.f, b.w - 24.f); break;
        }
    }

    static void Keys(const Pen &pen, const Tone &k, const KeyboardView &v, const KeyboardClock &c)
    {
        const float p = c.from >= 0 && c.from != v.cursor ? Ease(false, c.moved, 0.f, MoveTime) : 1.f;
        const int from = p < 1.f ? c.from : -1;
        for (int i = 0; i < (int)KeyboardKeys().size(); i++) if (i != v.cursor && i != from) Key(pen, k, v, i, 0.f);
        // The white outline of the gold ones reaches over their neighbours.
        if (from >= 0) Key(pen, k, v, from, 1.f - p);
        Key(pen, k, v, v.cursor, p);
    }

    // --- The name ---

    static void Ringed(const Pen &pen, float x, float y, float w, float h, float r)
    {
        pen.Fill(x - 3.f, y - 3.f, w + 6.f, h + 6.f, r + 3.f, RingInk);
        pen.Fill(x, y, w, h, r, Gold);
    }

    static void Name(const Pen &pen, const Tone &k, const KeyboardView &v)
    {
        pen.Slice(k.honey ? "hc_bl_talk_box" : "bl_talk_box", 192.f, 52.f);
        pen.Slice(k.honey ? "hc_bl_talk_flora" : "bl_talk_flora", 1632.f, 2.f);
        const Font f{ 78.f, 1000, false, 3.f, 5.f, 0.f };
        const int length = std::max(0, std::min(v.game.length, NameMax)), slots = v.game.max > 0 && v.game.max <= NameMax ? v.game.max : 0;
        if (slots == 0)
        {
            const float w = Mid(pen, KeyboardUtf8(v.game.text, length), 256.f, 150.f, f, White, k.ink, 1360.f, 30.f);
            if (v.game.max == 0 || length < v.game.max) Ringed(pen, 256.f + w + 8.f, 110.f, 6.f, 80.f, 3.f);
            return;
        }
        const float p = std::min(88.f, 1400.f / (float)slots), first = Middle - (float)slots * p / 2.f, line = 0.84f * p;
        for (int i = 0; i < slots; i++)
        {
            const float at = first + ((float)i + 0.5f) * p;
            if (i == length) Ringed(pen, at - line / 2.f, 204.f, line, 10.f, 5.f);
            else pen.Fill(at - line / 2.f, 204.f, line, 10.f, 5.f, Rgb(0xFF, 0xFF, 0xFF, 0x57));
            if (i < length) Mid(pen, KeyboardUtf8(&v.game.text[i], 1), at, 150.f, f, White, k.ink, p, 30.f, DZ::Align::Center);
        }
        if (length < slots) Ringed(pen, first + ((float)length + 0.5f) * p - 3.f, 110.f, 6.f, 80.f, 3.f);
    }

    // --- Below the keys ---

    static void Message(const Pen &pen, const Tone &k, const KeyboardView &v)
    {
        const std::string text = UI::Theme::FormatPromptText(v.message);
        const Font f = P::Fit(O2(32.f), text, 1500.f, 20.f);
        const float t = P::TextWidth(text, f), x = Middle - t / 2.f;
        const bool switching = !v.game.qwerty;
        InfoRow(pen, k, x - 70.f, 904.f, t + 118.f, 62.f);
        pen.Slice(switching ? "bl_wait_34" : "bl_note_34", x - 44.f, 918.f);
        pen.Text(text, x + 8.f, 935.f, f, switching ? White : Rgb(0xFF, 0xE5, 0x8A), k.ink, DZ::Anchor::Mid);
    }

    static float StartWidth(const std::string &label, float size) { return P::TextWidth(label, Flat(size, 900)) + 114.f; }
    // PlateKit's chips have the round buttons only; START's name stands on a pill.
    static void StartChip(const Pen &pen, float x, float y, const std::string &label, float size)
    {
        const Color ink = Rgb(0x14, 0x18, 0x2B);
        const float w = StartWidth(label, size);
        pen.H3("chip_46", x, y, w, 25.f, 25.f);
        pen.Fill(x + 8.f, y + 8.f, 76.f, 30.f, 15.f, White);
        Mid(pen, UI::Theme::ButtonName(Button::Start, GetSettings().glyphs), x + 46.f, y + 23.f, Flat(18.f), ink, ink, 66.f, 12.f, DZ::Align::Center);
        pen.Text(label, x + 94.f, y + 23.f, Flat(size, 900), White, ink, DZ::Anchor::Mid);
        if (pen.Alpha() > 0.5f) UI::Theme::AddPromptHit(DZ::PageRect(x, y, w, 46.f), Button::Start);
    }

    static void Hints(const Pen &pen)
    {
        const std::pair<Button, std::string> chips[4] = {
            { Button::A, TR("keyboard.prompt.type", "Type", "HD name keyboard footer: A types the key under the cursor. Max 8") },
            { Button::B, TR("keyboard.prompt.delete", "Delete", "HD name keyboard footer: B deletes the last character. Max 8") },
            { Button::Y, TR("keyboard.prompt.shift", "Shift", "HD name keyboard footer: Y switches capitals. Max 8") },
            { Button::X, TR("keyboard.prompt.space", "Space", "HD name keyboard footer: X types a space. Max 8") } };
        const std::string ok = TR("keyboard.prompt.ok", "OK", "HD name keyboard footer: START finishes the name. Max 6");
        constexpr float Gap = 14.f, Y = 912.f;
        float size = 22.f, all = 0.f;
        for (;; size -= 1.f)
        {
            all = 4.f * Gap + StartWidth(ok, size);
            for (const auto &c : chips) all += P::ChipWidth(c.second, size);
            if (all <= 1800.f || size <= 14.f) break;
        }
        float x = Middle - all / 2.f;
        for (const auto &c : chips) x += pen.Chip(x, Y, c.first, c.second, size) + Gap;
        StartChip(pen, x, Y, ok, size);
    }

    // --- The page ---

    bool KeyboardStyledMoving(const KeyboardClock &c) { return c.shown < InTime + 0.02f || (c.from >= 0 && c.moved < MoveTime + 0.02f); }

    void DrawKeyboardStyled(UI::Canvas &canvas, const KeyboardView &v, bool honey, const KeyboardClock &c)
    {
        if (!UI::Slices::On(canvas)) return;
        DZ::Begin(canvas);
        const Tone &k = honey ? HoneyTone : EdgeTone;
        UI::StyleD::Page(canvas, honey ? 62 : 61);
        const Pen screen = P::PagePen(canvas);
        Backdrop(canvas, k);
        const float in = Ease(false, c.shown, 0.f, InTime);
        const Pen page = screen.Faded(in);
        Name(page, k, v);
        if (v.message != nullptr) Message(page, k, v);
        else Hints(page);
        Keys(page.At(0.f, c.reduced ? 0.f : 30.f * (1.f - in)), k, v, c);
    }
}
}
