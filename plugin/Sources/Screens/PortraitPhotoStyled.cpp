#include "Screens/PortraitPhotoStyled.hpp"

#include "Screens/MenuParts.hpp"
#include "UI/Slices.hpp"

namespace OneScreen
{
namespace Screens
{
    using namespace MenuParts;
    using UI::Theme::Button;

    static constexpr float InTime = 0.2f, OutTime = 0.1f, StepTime = 0.12f;
    static constexpr float X = 1512.f, W = 372.f, Mid1 = 1698.f;
    static constexpr float BigY = 806.f, BigH = 108.f, BackY = 950.f, RowX = 1538.f, RowW = 320.f, RowH = 66.f, YesY = 700.f, NoY = 780.f;
    static constexpr Color Dark = Rgb(0x3A, 0x24, 0x00), KeyInk = Rgb(0x14, 0x18, 0x2B);

    // --- Which step it is ---

    // Without spaces, line breaks and the game's button pictures (private-use characters).
    static std::string Bones(const std::string &s)
    {
        std::string out;
        for (size_t i = 0; i < s.size();)
        {
            const u8 c = (u8)s[i];
            const size_t n = c < 0x80 ? 1 : c < 0xE0 ? 2 : c < 0xF0 ? 3 : 4;
            const u32 wide = n == 3 && i + 2 < s.size() ? (c & 0x0Fu) << 12 | ((u8)s[i + 1] & 0x3Fu) << 6 | ((u8)s[i + 2] & 0x3Fu) : 0;
            const bool skip = c <= ' ' || (n == 2 && c == 0xC2 && i + 1 < s.size() && (u8)s[i + 1] == 0xA0) || (wide >= 0xE000 && wide < 0xF900) || wide == 0x3000 || wide == 0x202F;
            if (!skip) out.append(s, i, n);
            i += n;
        }
        return out;
    }

    PhotoView PhotoViewOf(const std::vector<std::string> &shown, const std::vector<std::string> &lines, const std::vector<std::string> &answers, int cursor)
    {
        PhotoView v;
        if (lines.size() < PhotoLines) return v;
        std::vector<std::string> on;
        for (const std::string &s : shown) on.push_back(Bones(s));
        const auto has = [&](size_t line) {
            const std::string want = Bones(lines[line]);
            if (want.empty()) return false;
            for (const std::string &s : on)
                if (s == want || (s.size() >= 24 && want.compare(0, s.size(), s) == 0)) return true;    // a long one may be read in part
            return false;
        };
        const auto flat = [](std::string s) { for (char &c : s) if (c == '\n' || c == '\r') c = ' '; return s; };
        if (has(7)) { v.step = PhotoStep::Saved; v.text = flat(lines[7]); return v; }
        if (has(4))
        {
            // Without its answers it would be a question nobody can answer.
            if (answers.size() != 2 || cursor < 0 || cursor > 1 || Bones(answers[0]) != Bones(lines[5]) || Bones(answers[1]) != Bones(lines[6])) return v;
            v.step = PhotoStep::Ask;
            v.text = flat(lines[4]); v.yes = flat(lines[5]); v.no = flat(lines[6]); v.cursor = cursor;
            return v;
        }
        // The long helps tell the steps apart even where the two buttons say the same.
        const bool pose = has(2), aim = has(3), first = has(0), second = has(1);
        if (aim != pose) v.step = aim ? PhotoStep::Aim : PhotoStep::Pose;
        else if (first != second) v.step = second ? PhotoStep::Aim : PhotoStep::Pose;
        else return v;
        v.text = flat(lines[v.step == PhotoStep::Aim ? 1 : 0]);
        return v;
    }

    void PhotoVisit::Frame(const PhotoView &read)
    {
        if (read.step != PhotoStep::None)
        {
            m_view = read;
            m_missing = 0;
            m_read = true;
            return;
        }
        if (m_missing < GiveUp) m_missing++;
        if (m_missing > Hold) m_view = PhotoView();
    }

    // --- Where it stands ---

    // Beside the photo's frame, which ends at x 1500 on every picture. With less room than at 16:9 it is smaller.
    static float Size(void) { return std::min(1.f, (DZ::PictureRight() - X) / 408.f); }
    bool PhotoStripFits(void) { return Size() >= 0.7f; }
    static float PlaceX(float x) { return X + (x - X) * Size(); }
    static float PlaceY(float y) { return 1080.f + (y - 1080.f) * Size(); }
    UI::Rect PhotoBox(void) { return DZ::LayerRect(X - 12.f, PlaceY(380.f), 408.f * Size() + 12.f, 1080.f - PlaceY(380.f)); }

    // --- Drawing ---

    // Move's key: a white circle with a small triangle to each side.
    static void MoveChip(const Pen &pen, float y)
    {
        const std::string label = TR("pc.move", "Move", "Button hint beside A: pick this Pok\xC3\xA9mon up. Max 10");
        pen.H3("chip_46", X, y, P::ChipWidth(label), 25.f, 25.f);
        const float cx = X + 24.f, cy = y + 23.f;
        pen.Fill(cx - 16.f, cy - 16.f, 32.f, 32.f, 16.f, White);
        for (int i = 0; i < 4; i++)
        {
            const float ux = i == 0 ? 1.f : i == 1 ? -1.f : 0.f, uy = i == 2 ? 1.f : i == 3 ? -1.f : 0.f;
            const float xy[6] = { cx + 12.5f * ux, cy + 12.5f * uy, cx + 6.f * ux - 5.f * uy, cy + 6.f * uy + 5.f * ux, cx + 6.f * ux + 5.f * uy, cy + 6.f * uy - 5.f * ux };
            pen.Path(xy, 3, KeyInk);
        }
        pen.Text(label, X + 50.f, y + 23.f, Font{ 22.f, 900, false, 0.f, 0.f, 0.f }, White, DZ::Ink, DZ::Anchor::Mid);
    }

    static bool Strip(const PhotoView &v) { return v.step == PhotoStep::Pose || v.step == PhotoStep::Aim; }

    static void Hints(const Pen &pen, const PhotoView &v)
    {
        const std::string turn = TR("clothes.turn", "Turn", "Clothing shop, button hint beside L and R: turn the character round. Max 12");
        const std::string zoom = TR("photo.zoom", "Zoom", "Taking the Trainer Passport's photo, button hint: zooms in and out. Max 12");
        const bool aim = v.step == PhotoStep::Aim;
        pen.Chip(X, aim ? 612.f : 672.f, Button::L, Button::R, turn);
        if (!aim) { pen.Chip(X, 732.f, Button::Y, zoom); return; }
        pen.Chip(X, 672.f, Button::Y, Button::X, zoom);
        MoveChip(pen, 732.f);
    }
    static void BigText(const Pen &pen, const Tone &k, const PhotoView &v)
    {
        Mid(pen, v.text, 1610.f, 860.f, Bare(O2(36.f, true), true), Dark, k.ink, 230.f, 20.f);
    }
    static void BigButton(const Pen &pen, const Tone &k)
    {
        pen.H3(k.honey ? "hc_b_party_gold" : "b_party_gold", X, BigY, W, 70.f, 70.f);
        pen.At(1546.f, 837.f).Scaled(46.f / 32.f, 0.f, 0.f).Face(Button::A, 0.f, 0.f);
        Flower(pen, k, "title", 1810.f, 728.f);
        pen.Chip(X, BackY, Button::B, TR("prompt.back", "Back", "Button hint beside B: go back. Max 10"));
    }

    static void Lines(const Pen &pen, const Tone &k, const std::string &text, float middle, float mid, float room, int most)
    {
        const Flow flow = Wrap(Font{ 32.f, 800, false, 2.6f, 3.f, 0.f }, text, room, most, 1.28f, 20.f);
        for (size_t i = 0; i < flow.lines.size(); i++)
            pen.Text(flow.lines[i], middle, mid + flow.pitch * ((float)i + 0.5f - (float)flow.lines.size() / 2.f), flow.font, White, k.ink, DZ::Anchor::Mid, DZ::Align::Center);
    }
    static void Ask(const Pen &pen, const Tone &k, const PhotoView &v)
    {
        TalkPanel(pen, k, 5, X, 474.f, W);
        Flower(pen, k, "title", 1810.f, 396.f);
        Lines(pen, k, v.text, Mid1, 584.f, 316.f, 3);
        // The chosen one last: its outline reaches over the other.
        for (int gilt = 0; gilt < 2; gilt++)
            for (int i = 0; i < 2; i++)
            {
                const bool on = i == v.cursor;
                if (on != (gilt == 1)) continue;
                const float y = i == 0 ? YesY : NoY;
                pen.H3(((k.honey ? "hc_" : "") + std::string(on ? "bl_talk_row_sel" : "bl_talk_row")).c_str(), RowX, y, RowW, 40.f, 40.f);
                Mid(pen, i == 0 ? v.yes : v.no, Mid1, y + 33.f, Bare(O2(36.f, true), on), on ? Dark : White, k.ink, 240.f, 20.f, DZ::Align::Center);
            }
    }
    static void Saved(const Pen &pen, const Tone &k, const PhotoView &v)
    {
        TalkPanel(pen, k, 1, X, 776.f, W);
        Flower(pen, k, "title", 1810.f, 698.f);
        // The flower's leaves reach down to the first of two lines: a longer note stands left of them.
        const bool small = P::TextWidth(v.text, Font{ 32.f, 800, false, 2.6f, 3.f, 0.f }) <= 200.f;
        Lines(pen, k, v.text, small ? Mid1 : 1668.f, 837.f, small ? 316.f : 256.f, 2);
    }
    static void One(const Pen &pen, const Tone &k, const PhotoView &v)
    {
        if (!pen.Visible()) return;
        if (v.step == PhotoStep::Ask) Ask(pen, k, v);
        else if (v.step == PhotoStep::Saved) Saved(pen, k, v);
        else if (Strip(v)) { BigButton(pen, k); Hints(pen, v); BigText(pen, k, v); }
    }

    bool PhotoMoving(const PhotoClock &c) { return c.shown < InTime + 0.02f || c.stepped < StepTime + 0.02f; }

    void DrawPhoto(UI::Canvas &canvas, const PhotoView &v, const PhotoView &was, bool honey, const PhotoClock &c)
    {
        if (!UI::Slices::On(canvas)) return;
        DZ::Begin(canvas);
        const Tone &k = honey ? HoneyTone : EdgeTone;
        const Pen pen = Pen(canvas).Scaled(Size(), X, 1080.f);
        const float in = Ease(false, c.shown, 0.f, InTime);
        if (Strip(v) && Strip(was) && v.step != was.step)
        {
            // From step to step the button stays, only the words change.
            const float t = Ease(false, c.stepped, 0.f, StepTime);
            const Pen all = pen.Faded(in);
            BigButton(all, k);
            if (t < 1.f) { Hints(all.Faded(1.f - t), was); BigText(all.Faded(1.f - t), k, was); }
            Hints(all.Faded(t), v);
            BigText(all.Faded(t), k, v);
            return;
        }
        if (was.step != PhotoStep::None && was.step != v.step) One(pen.Faded(1.f - Ease(false, c.shown, 0.f, OutTime)), k, was);
        One(pen.Faded(in), k, v);
    }

    PhotoTap PhotoTapAt(const PhotoView &v, float x, float y)
    {
        PhotoTap out;
        const float px = (x + DZ::Left) * DZ::Scale, py = y * DZ::Scale;
        const auto on = [&](float bx, float by, float w, float h) {
            const float r = 8.f;
            return px >= PlaceX(bx) - r && px < PlaceX(bx + w) + r && py >= PlaceY(by) - r && py < PlaceY(by + h) + r;
        };
        if (v.step == PhotoStep::Ask)
        {
            if (on(RowX, YesY, RowW, RowH)) out.answer = 0;
            // Between the two their reaches meet: the nearer one.
            if (on(RowX, NoY, RowW, RowH) && (out.answer < 0 || py >= PlaceY((YesY + RowH + NoY) / 2.f))) out.answer = 1;
        }
        else if (Strip(v))
        {
            const float back = P::ChipWidth(TR("prompt.back", "Back", "Button hint beside B: go back. Max 10"));
            if (on(X, BigY, W, BigH)) { out.button = true; out.key = Button::A; }
            else if (on(X, BackY, back, 46.f)) { out.button = true; out.key = Button::B; }
        }
        return out;
    }
}
}
