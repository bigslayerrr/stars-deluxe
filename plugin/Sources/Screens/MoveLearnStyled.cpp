#include "Screens/MoveLearnStyled.hpp"

#include "Screens/BattlePanelParts.hpp"

namespace OneScreen
{
namespace Screens
{
    using namespace BattlePanelParts;

    // --- Places ---

    static constexpr float RowH = 66.f, NewY = 138.f, MovesY = 262.f, MoveStep = 77.f, SkipY = 578.f;
    static constexpr float AskW = 580.f, AskH = 262.f, AskX = PanelX - 26.f - AskW, AnswerX = AskX + 32.f, AnswerW = AskW - 64.f, AnswerH = 66.f;
    static float RowY(int row) { return row >= LearnSkipRow ? SkipY : MovesY + row * MoveStep; }
    static float AskY(int row) { return std::round(std::max(330.f, std::min(742.f - AskH, RowY(row) + RowH / 2.f - AskH / 2.f))); }
    static constexpr float FieldX = PanelX / 2.f;       // the middle of what the panel leaves free, at every picture width

    // --- Text ---

    static std::string NameOf(const LearnMove &m) { return m.name.empty() ? "#" + std::to_string(m.move) : m.name; }
    static std::string MonOf(const LearnSnapshot &s) { return s.monName.empty() ? std::string("Pok\xC3\xA9mon") : s.monName; }

    // `text` with its {name}s filled in; those are the names (yellow).
    using Names = std::initializer_list<std::pair<const char *, std::string>>;
    static std::vector<Hud::Run> Runs(const std::string &text, Names names)
    {
        std::vector<Hud::Run> out;
        size_t at = 0;
        while (at < text.size())
        {
            size_t next = std::string::npos, length = 0;
            const std::string *value = nullptr;
            for (const auto &n : names)
            {
                const std::string mark = "{" + std::string(n.first) + "}";
                const size_t i = text.find(mark, at);
                if (i < next) { next = i; length = mark.size(); value = &n.second; }
            }
            const std::string plain = text.substr(at, value ? next - at : std::string::npos);
            if (!plain.empty()) { Hud::Run r; r.text = plain; out.push_back(r); }
            if (value == nullptr) break;
            Hud::Run r;
            r.text = *value;
            r.name = true;
            out.push_back(r);
            at = next + length;
        }
        return out;
    }

    static void Heading(const Pen &pen, const Skin &k, const LearnSnapshot &s)
    {
        const std::string text = std::string("{name} ") + TR("learn.wants", "wants to learn {move}", "Move learning, the line under the Pok\xC3\xA9mon's name; {move} a move. Max 34");
        const std::vector<Hud::Run> runs = Runs(text, { { "name", MonOf(s) }, { "move", NameOf(s.newMove) } });
        Font f = O3(36.f, false);
        const auto width = [&] { float w = 0.f; for (const Hud::Run &r : runs) w += P::TextWidth(r.text, f); return w; };
        while (f.size > 12.f && width() > k.w) f.size -= 1.f;
        float x = k.x;
        for (const Hud::Run &r : runs)
        {
            pen.Text(r.text, x, 100.f, f, r.name ? Rgb(0xFF, 0xE4, 0x5C) : White, k.tone.ink, DZ::Anchor::Mid);
            x += P::TextWidth(r.text, f);
        }
    }

    // --- The rows ---

    static void MoveRow(const Pen &pen, const Skin &k, const LearnMove &m, float y, float sel, bool fresh, bool dim, float scale)
    {
        const u8 type = m.type < 18 ? m.type : 0;
        const Color ink = P::TypeInk(type, 0.62f);
        const float mid = y + RowH / 2.f + 1.f;
        char name[40];
        std::snprintf(name, sizeof(name), "move_%s", P::TypeSlug(type));
        Own(pen, k, name, k.x, y);
        if (sel > 0.f)
        {
            std::snprintf(name, sizeof(name), "move_%s_sel", P::TypeSlug(type));
            Own(pen, k, name, k.x, y, sel);
        }
        const auto outlined = [](float size, bool italic) { return Font{ size, 1000, italic, 2.5f, 3.f, 0.f }; };
        // From the right: PP, NEW.
        const std::string pp = std::to_string(m.pp) + "/" + std::to_string(m.maxPp), word = TR("move.pp", "PP", "PP label, as the game abbreviates it. Max 3");
        const Font big = outlined(27.f, false), small = outlined(18.f, false);
        float right = k.x + k.w - 48.f;
        const Color low = m.maxPp == 0 ? White : m.pp == 0 ? Rgb(0xFF, 0xB0, 0xA4) : m.pp * 4 <= m.maxPp ? Amber : White;
        const float base = mid + 0.329f * big.size, w = P::TextWidth(pp, big);
        pen.Text(pp, right, base, big, low, ink, DZ::Anchor::Baseline, DZ::Align::Right);
        pen.Text(word, right - w - 6.f, base, small, White, ink, DZ::Anchor::Baseline, DZ::Align::Right);
        right -= w + 6.f + P::TextWidth(word, small) + 16.f;
        if (fresh) right -= SmallPill(pen, scale, TR("bag.new", "NEW", "Badge on a newly found item, capitals. Max 6"), right, y + 19.f, Gold, Rgb(0x3A, 0x24, 0x00), true) + 14.f;
        float x = k.x + 38.f;
        x += pen.TypePill(type, x, y + 19.f, 28.f, 116.f) + 12.f;
        if (m.category <= 2)
        {
            static const char *const cats[3] = { "cat_stat_28", "cat_phys_28", "cat_spec_28" };
            pen.Slice(cats[m.category], x, y + 23.f);
        }
        x += 42.f;
        Mid(pen, NameOf(m), x, mid, outlined(30.f, true), White, ink, right - x, 17.f);
        if (dim) Own(pen, k, "move_veil", k.x, y);
    }

    static void SkipRow(const Pen &screen, const Skin &k, const LearnSnapshot &s, float sel, bool dim)
    {
        const Pen pen = dim ? screen.Faded(0.5f) : screen;
        const bool gold = sel > 0.5f;
        Own(pen, k, "skip", k.x, SkipY);
        if (sel > 0.f) Own(pen, k, "skip_sel", k.x, SkipY, sel);
        const std::string text = Filled(TR("learn.skip", "Don't learn {move}", "Move learning, the last entry; {move} a move. Max 34"), { { "move", NameOf(s.newMove) } });
        Mid(pen, text, k.x + (k.honey ? 44.f : 48.f), SkipY + RowH / 2.f, Bare(O2(30.f, true), gold), gold ? k.tone.ink : White, k.tone.ink, k.w - 96.f, 18.f);
    }

    // The card: the chosen move's power, accuracy and description; on "Don't learn" the new move's.
    static void Info(const Pen &pen, const Skin &k, const LearnView &v)
    {
        const LearnSnapshot &s = *v.snap;
        const bool skip = v.cursor >= s.moveCount || v.cursor >= LearnSkipRow;
        const LearnMove &m = skip ? s.newMove : s.moves[v.cursor];
        const float left = k.x + 34.f, right = k.x + k.w - 30.f, y = CardY + 22.f, mid = y + 21.f;
        Own(pen, k, "card", k.x, CardY);
        const auto tile = [&](float x, const std::string &label, int value) {
            const std::string text = value > 0 && value <= 250 ? std::to_string(value) : "\xE2\x80\x94";
            InfoRow(pen, k, x, y, 194.f, 42.f);
            Mid(pen, text, x + 176.f, mid, O2(24.f), White, k.tone.ink, 0.f, 0.f, DZ::Align::Right);
            Font f = LabelFont(17.f);
            f.spacing = 0.5f;
            Mid(pen, UI::Theme::Upper(label), x + 16.f, mid, f, k.tone.label, k.tone.ink, 176.f - P::TextWidth(text, O2(24.f)) - 24.f, 11.f);
        };
        tile(right - 398.f, TR("move.power", "Power", "Move detail label. Max 12"), m.power);
        tile(right - 194.f, TR("move.accuracy", "Accuracy", "Move detail label. Max 12"), m.accuracy > 100 ? 0 : m.accuracy);
        const float w = Mid(pen, NameOf(m), left, mid, O2(28.f, true), Gold, k.tone.ink, right - 414.f - left - (skip ? 86.f : 0.f), 16.f);
        if (skip) SmallPill(pen, v.scale, TR("bag.new", "NEW", "Badge on a newly found item, capitals. Max 6"), left + w + 14.f, y + 7.f, Gold, Rgb(0x3A, 0x24, 0x00), false);
        std::string text = skip ? s.newDescription : s.cursorDescriptions[v.cursor];
        for (char &c : text) if (c == '\n' || c == '\r') c = ' ';
        Put(pen, Wrap(Font{ 27.f, 800, false, 2.2f, 2.f, 0.f }, text, right - left, 5, 1.28f, 19.f, 146.f, true), left, y + 62.f, White, k.tone.ink);
    }

    static void Panel(const Pen &pen, const LearnView &v, const Skin &k, const LearnClock &c)
    {
        const LearnSnapshot &s = *v.snap;
        const bool dim = v.page != LearnPage::Choose;
        const int n = std::min<int>(s.moveCount, LearnSkipRow);
        const bool skip = v.cursor >= n;
        Own(pen, k, "panel", PanelX, PanelY);
        Heading(pen, k, s);
        MoveRow(pen, k, s.newMove, NewY, 0.f, true, dim, v.scale);
        Mid(pen, skip ? TR("learn.keep_all", "Keep all four moves", "Move learning, heading while \xE2\x80\x9C" "Don't learn\xE2\x80\x9D is chosen. Max 28")
                      : TR("learn.which", "Forget which move?", "Move learning, over the four moves. Max 28"),
            k.x + 4.f, 233.f, O2(26.f), k.tone.soft, k.tone.ink, k.w - 8.f, 18.f);
        const auto weight = [&](int row) { return Weight(c.still, c.cursor, c.from, row, v.cursor); };
        // The chosen one last: its white outline lies over its neighbours.
        for (int pass = 0; pass < 2; pass++)
            for (int i = 0; i < n; i++)
                if ((i == v.cursor) == (pass == 1)) MoveRow(pen, k, s.moves[i], RowY(i), weight(i), false, dim && i != v.cursor, v.scale);
        SkipRow(pen, k, s, weight(LearnSkipRow), dim && !skip);
        if (!v.note.empty() && v.page == LearnPage::Choose) Say(pen, k, v.note, false, true);
        else Info(pen, k, v);
        if (v.page == LearnPage::Working) return;
        Foot(pen, k, TR("prompt.choose", "Choose", "Button hint beside A: choose this. Max 10"),
             v.page == LearnPage::Confirm ? Back() : std::string(TR("learn.dont", "Don't learn", "Move learning, button hint beside B: goes to that entry. Max 16")));
    }

    static void Ask(const Pen &screen, const LearnView &v, const Skin &k, const LearnClock &c)
    {
        const LearnSnapshot &s = *v.snap;
        const bool skip = v.cursor >= s.moveCount || v.cursor >= LearnSkipRow;
        const float q = c.still ? 1.f : Ease(false, c.ask, 0.02f, 0.2f), y = AskY(skip ? LearnSkipRow : v.cursor), x = AskX + 36.f, room = AskW - 72.f;
        const Pen pen = screen.At(c.still || c.reduced ? 0.f : 50.f * (1.f - q), 0.f).Faded(q);
        const std::string mon = MonOf(s), fresh = NameOf(s.newMove);
        Own(pen, k, "confirm", AskX, y);
        Mid(pen, skip ? Filled(TR("learn.ask_skip", "Don't learn {move}?", "Move learning, question; {move} a move. Max 34"), { { "move", fresh } })
                      : Filled(TR("learn.ask_forget", "Forget {move}?", "Move learning, question; {move} a move. Max 34"), { { "move", NameOf(s.moves[v.cursor]) } }),
            x, y + 52.f, O3(36.f), White, k.tone.ink, room, 20.f);
        Mid(pen, skip ? Filled(TR("learn.keeps", "{name} keeps its moves.", "Move learning, under the question; {name} a Pok\xC3\xA9mon. Max 40"), { { "name", mon } })
                      : Filled(TR("learn.learns", "{name} learns {move}.", "Move learning, under the question; {name} a Pok\xC3\xA9mon, {move} a move. Max 40"), { { "name", mon }, { "move", fresh } }),
            x, y + 104.f, O2(27.f), skip ? White : Gold, k.tone.ink, room, 17.f);
        if (v.page == LearnPage::Working)
        {
            pen.Slice("bl_wait_34", AskX + 40.f, y + 170.f);
            Mid(pen, TR("party.busy.telling", "Telling the game...", "While the game takes the player's answer. Max 34"), AskX + 92.f, y + 187.f, O2(27.f), White, k.tone.ink, AskW - 130.f, 18.f);
            return;
        }
        Own(pen, k, "cfbtn_sel", AnswerX, y + 154.f);
        Mid(pen, skip ? TR("learn.skip_it", "Don't learn it", "Move learning, the answer's button. Max 20") : TR("learn.forget_it", "Forget it", "Move learning, the answer's button. Max 20"),
            AskX + AskW / 2.f, y + 187.f, Flat(32.f, 1000, true), k.tone.ink, k.tone.ink, AskW - 150.f, 20.f, DZ::Align::Center);
    }

    // Outside battle: the Pokemon at the left, its first type's symbol behind it.
    static void Learner(const Pen &pen, const LearnSnapshot &s, const Skin &k)
    {
        const u8 type = s.monType < 18 ? s.monType : 0;
        char name[40];
        std::snprintf(name, sizeof(name), "bl_bigmotif_%s", P::TypeSlug(type));
        pen.Stretched(name, FieldX - 450.f, 40.f, 900.f, 900.f);
        std::snprintf(name, sizeof(name), "bigdisc_%s", P::TypeSlug(type));
        Own(pen, k, name, FieldX - 200.f, k.honey ? 290.f : 270.f);
        if (s.iconReady) pen.Icon(s.icon, FieldX, k.honey ? 466.f : 470.f, 220.f, false);
        Mid(pen, MonOf(s), FieldX, 760.f, O3(60.f), White, k.tone.ink, 700.f, 34.f, DZ::Align::Center);
        if (s.level == 0) return;
        const Font f = O3(42.f, false);
        pen.Level(s.level, FieldX + Pen::LevelWidth(s.level, f, 28.f) / 2.f, 826.f - 21.f, f, 28.f, Gold, White, k.tone.ink);
    }

    static void Result(UI::Canvas &canvas, const LearnView &v, const LearnClock &c)
    {
        const auto look = v.honey ? UI::StyleD::Look::E : UI::StyleD::Look::D;
        // One line, or two when that is wider than its room: beside the foe's plate, or on the screen.
        std::vector<Hud::Run> lines[2], one;
        if (v.oldMove.empty())
        {
            one = Runs(TR("learn.not_learned", "{name} did not learn {move}", "Move learning, result; {name} a Pok\xC3\xA9mon, {move} a move. Max 44"), { { "name", v.mon }, { "move", v.newMove } });
            Hud::Run stop;
            stop.text = ".";
            one.push_back(stop);
        }
        else
        {
            lines[0] = Runs(TR("learn.forgot", "{name} forgot {move}", "Move learning, result, first line; {name} a Pok\xC3\xA9mon, {move} a move. Max 36"), { { "name", v.mon }, { "move", v.oldMove } });
            lines[1] = Runs(TR("learn.learned", "and learned {move}!", "Move learning, result, second line, after \xE2\x80\x9CX forgot Y\xE2\x80\x9D; {move} a move. Max 36"), { { "move", v.newMove } });
            one = lines[0];
            Hud::Run space;
            space.text = " ";
            one.push_back(space);
            one.insert(one.end(), lines[1].begin(), lines[1].end());
        }
        Hud::Flag flag = Hud::LayoutFlag(&one, 1, look);
        const float room = v.snap->field ? DZ::PictureRight() - DZ::PictureLeft() - 40.f : Hud::FlagBesidePlateW;
        if (!lines[1].empty() && (!flag.fits || flag.W > room)) flag = Hud::LayoutFlag(lines, 2, look);
        flag.icon = v.snap->iconReady ? v.snap->icon : 0;
        Hud::CapFlag(flag, room);
        Hud::Clock h;
        h.shown = c.still ? 100.f : c.done;
        h.reduced = c.reduced;
        Hud::DrawMessageFlag(canvas, flag, look, h, true, v.snap->field ? DZ::PictureLeft() : 0.f);
    }

    void DrawMoveLearn(UI::Canvas &canvas, const LearnView &v, const LearnClock &c)
    {
        if (v.snap == nullptr || v.page == LearnPage::Hidden) return;
        const Skin &k = SkinOf(v.honey);
        const bool field = v.snap->field, done = v.page == LearnPage::Done;
        DZ::Begin(canvas);
        if (field)
        {
            Backdrop(canvas, k);
            const Pen left = Pen(canvas).At(0.f, done ? 60.f : 0.f);
            Learner(v.page == LearnPage::Choose || done ? left : left.Faded(0.45f), *v.snap, k);
        }
        if (done) { Result(canvas, v, c); return; }
        const Pen screen = Pen(canvas).At(-DZ::PictureLeft(), 0.f).Scaled(v.scale, 1920.f, PanelY);
        const float linear = c.still ? 1.f : std::max(0.f, std::min(1.f, c.shown / 0.36f));
        Panel(screen.At(c.still || c.reduced ? 0.f : 260.f * (1.f - Ease(false, c.shown, 0.f, 0.36f)), 0.f).Faded(std::min(1.f, 2.f * linear)), v, k, c);
        if (v.page == LearnPage::Confirm || v.page == LearnPage::Working) Ask(screen, v, k, c);
    }

    bool MoveLearnMoving(const LearnClock &c)
    {
        if (c.still) return false;
        Hud::Clock h;
        h.shown = c.done;
        return c.shown < 0.38f || (c.from >= 0 && c.cursor < Fade) || c.ask < 0.23f || Hud::MessageFlagMoving(h);
    }

    static UI::Rect Spot(float x, float y, float w, float h, float scale)
    {
        return DZ::SpotRect(DZ::PictureRight() + (x - 1920.f) * scale, PanelY + (y - PanelY) * scale, w * scale, h * scale);
    }

    int MoveLearnHitTest(const LearnView &v, UI::s32 x, UI::s32 y)
    {
        if (v.snap == nullptr) return -1;
        const Skin &k = SkinOf(v.honey);
        const auto in = [&](float rx, float ry, float w, float h) {
            const UI::Rect r = Spot(rx, ry, w, h, v.scale);
            return x >= r.x && x < r.Right() && y >= r.y && y < r.Bottom();
        };
        const int n = std::min<int>(v.snap->moveCount, LearnSkipRow);
        if (v.page == LearnPage::Confirm) return in(AnswerX, AskY(v.cursor < n ? v.cursor : LearnSkipRow) + 154.f, AnswerW, AnswerH) ? 0 : -1;
        if (v.page != LearnPage::Choose) return -1;
        for (int i = 0; i < n; i++) if (in(k.x, RowY(i), k.w, RowH)) return i;
        return in(k.x, SkipY, k.w, RowH) ? LearnSkipRow : -1;
    }

    UI::Rect MoveLearnBox(LearnPage page, bool field, bool honey, float scale)
    {
        if (page == LearnPage::Hidden) return UI::Rect{ 0, 0, 0, 0 };
        if (field) return UI::Rect{ 0, 0, 400, 240 };
        if (page == LearnPage::Done)
        {
            // The battle's message flag's layer.
            Hud::Flag widest;
            widest.lines = 2;
            widest.W = Hud::FlagBesidePlateW;
            return Hud::FlagBox(widest, honey ? UI::StyleD::Look::E : UI::StyleD::Look::D);
        }
        const UI::Rect r = Spot(AskX - 8.f, PanelY - 8.f, 1920.f - AskX + 8.f, 994.f, scale);
        const UI::s32 l = std::min<UI::s32>(399, std::max<UI::s32>(0, r.x)), end = std::max<UI::s32>(l + 1, std::min<UI::s32>(400, r.Right()));
        return UI::Rect{ l, r.y, end - l, r.h };
    }
}
}
