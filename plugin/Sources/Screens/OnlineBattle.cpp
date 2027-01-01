#include "Screens/OnlineBattle.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

#include <CTRPluginFramework.hpp>

#include "Battle.hpp"
#include "Buttons.hpp"
#include "Cursor.hpp"
#include "InputCapture.hpp"
#include "Lang.hpp"
#include "Panel.hpp"
#include "Party.hpp"
#include "SpeciesData.hpp"
#include "Screens/FestivalPlaza.hpp"
#include "Screens/LinkTimes.hpp"
#include "Screens/OnlineBattleStyled.hpp"
#include "Screens/OnlineFlow.hpp"
#include "Screens/OnlinePlaza.hpp"
#include "Screens/PlazaStyled.hpp"
#include "Screens/PromptTaps.hpp"
#include "Screens/OnlineTrade.hpp"
#include "UI/Assets.hpp"
#include "UI/Design.hpp"
#include "UI/Device.hpp"
#include "UI/IconService.hpp"
#include "UI/Layer.hpp"
#include "UI/SplitLayer.hpp"
#include "UI/Record.hpp"
#include "UI/StyleD.hpp"
#include "UI/Theme.hpp"
#include "Widescreen.hpp"

namespace OneScreen
{
    using namespace CTRPluginFramework;
    namespace T = UI::Theme;
    namespace SD = UI::StyleD;
    using OnlineDraw::X;
    using OnlineDraw::Y;

    bool OnlineRulesView::operator==(const OnlineRulesView &o) const
    {
        if (choices != o.choices || choice != o.choice || ask != o.ask || partner != o.partner || partnerRank != o.partnerRank || teamCount != o.teamCount) return false;
        if (v.type != o.v.type || v.rule != o.v.rule || v.description != o.v.description || v.rows != o.v.rows || v.cursor != o.v.cursor)
            return false;
        for (int i = 0; i < 5; i++)
            if (v.heads[i] != o.v.heads[i] || v.contents[i] != o.v.contents[i]) return false;
        for (int i = 0; i < v.rows && i < 6; i++)
            if (v.rowTop[i] != o.v.rowTop[i] || v.rowMain[i] != o.v.rowMain[i]) return false;
        for (int i = 0; i < teamCount; i++)
            if (!(team[i] == o.team[i])) return false;
        return true;
    }

    bool OnlineTeamView::operator==(const OnlineTeamView &o) const
    {
        if (v.count != o.v.count || v.cursor != o.v.cursor || v.picked != o.v.picked || v.confirmReady != o.v.confirmReady
            || v.menuMessage != o.v.menuMessage || v.menuItem != o.v.menuItem || v.menu != o.v.menu || v.menuCursor != o.v.menuCursor
            || ask1 != o.ask1 || ask2 != o.ask2 || choices != o.choices || choice != o.choice || partner != o.partner
            || partnerRank != o.partnerRank || ruleType != o.ruleType || ruleName != o.ruleName || allowed != o.allowed || timeLeft != o.timeLeft) return false;
        for (int i = 0; i < 4; i++)
            if (ruleChips[i] != o.ruleChips[i]) return false;
        for (int i = 0; i < 6; i++)
            if (v.tiles[i].shown != o.v.tiles[i].shown || v.tiles[i].name != o.v.tiles[i].name || v.tiles[i].level != o.v.tiles[i].level
                || v.tiles[i].label != o.v.tiles[i].label || !(mons[i] == o.mons[i])) return false;
        return true;
    }

    // ------------------------------------------------------------------------------------------
    // Shared drawing pieces (also used by OnlineTrade.cpp)
    // ------------------------------------------------------------------------------------------

    namespace OnlineDraw
    {
        void Text(UI::Canvas &canvas, const std::string &text, const UI::Rect &box, UI::Color color, bool center, bool right)
        {
            if (text.empty()) return;
            T::TextStyle s;
            s.size = box.h >= 12 ? T::TextSize::Body : T::TextSize::Small;
            s.color = color;
            s.fit = true;
            s.maxHeight = box.h;
            s.align = center ? UI::Align::Center : right ? UI::Align::Right : UI::Align::Left;
            T::DrawText(canvas, text, box, s);
        }

        std::string WithPartner(const std::string &partner)
        {
            if (partner.empty()) return std::string();
            return Lang::Fill(TR("online.with", "with {name}", "Header subtitle beside the mode (\"with Kai\"). Max 22"),
                              { { "name", partner } });
        }

        std::string PartnerName(const std::string &partner)
        {
            return partner.empty() ? std::string(TR("online.partner_title", "Your partner", "Online screens: the other player when their name isn't known. Max 16"))
                                   : partner;
        }

        // Every screen: the mode tab top-left on the 48 px margin, "with Kai" beside it (mockup header()).
        void Header(UI::Canvas &canvas, bool trade, const std::string &partner, const std::string &sub)
        {
            canvas.Group(700);
            const std::string label = trade ? TR("online.link_trade", "Link Trade", "Online mode name. Max 16")
                                            : TR("online.link_battle", "Link Battle", "Online mode name. Max 16");
            // The kit's header: tab, then the line beside it on its flat backing.
            SD::Header(canvas, label, sub.empty() ? WithPartner(partner) : sub, trade ? SD::Mode::Trade : SD::Mode::Battle);
            canvas.Group(0);
        }

        void MonDisc(UI::Canvas &canvas, int cx, int cy, int radius, const OnlineMon &mon, const UI::PokeIcon *icon)
        {
            SD::PortraitDisc(canvas, cx, cy, radius, SD::TypeColor(mon.type), std::string());
            const UI::Rect dst = { cx - radius * 4 / 5 - 2, cy - radius * 3 / 5 - 2, radius * 8 / 5 + 4, radius * 6 / 5 + 4 };
            if (icon != nullptr)
            {
                UI::DrawPokeIconIn(canvas, *icon, dst);
                return;
            }
            if (!mon.iconReady || mon.icon == 0) return;
            UI::Icons::Lock();
            if (const UI::PokeIcon *found = UI::Icons::Find(mon.icon))
                UI::DrawPokeIconIn(canvas, *found, dst);
            UI::Icons::Unlock();
        }

        void PlayerPlate(UI::Canvas &canvas, const UI::Rect &r, const std::string &name, const std::string &line,
                         const std::string &status, UI::Color statusFill, UI::Color disc)
        {
            SD::HexPlate(canvas, r, SD::PlateFill, false);
            const s32 d = r.h * 84 / 130;
            SD::PortraitDisc(canvas, r.x + r.h * 50 / 130 + d / 2, r.y + r.h / 2, d / 2, disc,
                             name.empty() ? std::string("?") : name.substr(0, (unsigned char)name[0] < 0x80 ? 1 : (unsigned char)name[0] < 0xE0 ? 2 : 3));
            const s32 tx = r.x + r.h * 156 / 130;
            // Name and line as one block, centred in the plate (40 + 12 + 24 of 130; the name alone
            // when there is no line).
            if (line.empty())
                Text(canvas, name, UI::Rect{ tx, r.y + r.h * 45 / 130, r.w / 2, r.h * 40 / 130 }, SD::Ink);
            else
            {
                Text(canvas, name, UI::Rect{ tx, r.y + r.h * 27 / 130, r.w / 2, r.h * 40 / 130 }, SD::Ink);
                Text(canvas, line, UI::Rect{ tx, r.y + r.h * 79 / 130, r.w / 2, r.h * 24 / 130 }, SD::Muted);
            }
            if (!status.empty())
                SD::StatusChip(canvas, r.x + r.w * 6 / 10, r.y + r.h * 76 / 130 - 2, status, statusFill);
        }

        void TeamPlate(UI::Canvas &canvas, const UI::Rect &r, const OnlineMon &mon, bool selected, bool dimmed, u16 tag,
                       const UI::PokeIcon *icon)
        {
            SD::HexPlate(canvas, r, dimmed ? UI::Rgb(0x6E, 0x78, 0x90, 0xF0) : SD::TypeColor(mon.type), selected, tag);
            const s32 d = r.h - r.h / 5;
            const s32 dx = r.x + r.h * 3 / 10 - 1;
            MonDisc(canvas, dx + d / 2, r.y + r.h / 2, d / 2, mon, icon);
            const s32 tx = dx + d + 3;
            // Name (30 %) + gap (5 %) + level (22 %) as one block, centred in the plate.
            if (mon.level <= 0)
                Text(canvas, mon.name, UI::Rect{ tx, r.y + r.h * 35 / 100, r.Right() - tx - r.h / 3, r.h * 3 / 10 }, dimmed ? SD::Muted : SD::Ink);
            else
            {
                Text(canvas, mon.name, UI::Rect{ tx, r.y + r.h * 21 / 100, r.Right() - tx - r.h / 3, r.h * 3 / 10 }, dimmed ? SD::Muted : SD::Ink);
                char lv[16];
                std::snprintf(lv, sizeof(lv), "Lv. %d", mon.level);
                Text(canvas, lv, UI::Rect{ tx, r.y + r.h * 56 / 100, r.w / 3, r.h * 22 / 100 }, SD::Gold);
            }
        }
    }

    using namespace OnlineDraw;

    // "Rank 22" under the partner's name (04, 05; mockup partner plate), empty when not read.
    static std::string RankLine(const std::string &rank)
    {
        return rank.empty() ? std::string()
                            : Lang::Fill(TR("online.rank", "Rank {rank}", "Festival Plaza rank of a guest. Max 10"), { { "rank", rank } });
    }

    // The mockup's extra chip: 04 "Y Info", right-aligned to the dock's 1872. Its tap
    // presses Y in the game, like every prompt chip. (05's START Confirm is a chip of its own.)
    // TODO(device): check on the Thor that Y on 04 shows the rules' info. If it does nothing, set
    // the flag false: the chip goes, nothing else.
    static constexpr bool kRulesYInfo = true;

    // ------------------------------------------------------------------------------------------
    // Online D kit for the link battle screens (the design files' BUILD-SPEC.md, source of
    // truth online-d/index.html): 1080p design px, the mockups' slices and CSS-exact Nunito text
    // (UI/Design). Every part takes an opacity `a` so a screen can be drawn again dimmed behind
    // a modal (16 cancel: the keep-playing card at .22).
    // TODO(motion): the §4 entrances (start 0.05 s + delay, 0.42 s outCubic, r/l 140 px, u/d
    // 60 px, opacity min(1, 1.5 p)) aren't played yet: the screens appear at once.
    // ------------------------------------------------------------------------------------------

    namespace
    {
        namespace D = UI::Design;

        constexpr float M = 48.f;                       // the margin
        constexpr float LX = 48.f, LW = 640.f;          // 04 / 05: the left column
        constexpr float RX = 736.f;                     // the dock (LX + LW + 48)
        constexpr float RGX = 784.f, RGW = 1088.f;      // the dock's content (RX + 48, to 1872)
        constexpr float ChipY = 942.f;                  // the chips row on dock screens

        constexpr UI::Color Coral = UI::Rgb(0xFF, 0x8A, 0x6A);      // an icon on a dark disc
        constexpr UI::Color Mist = UI::Rgb(0xDC, 0xEB, 0xFF);       // option subtitles
        constexpr UI::Color Blush = UI::Rgb(0xFF, 0xE4, 0xDE);      // body text on red

        u8 Alpha(float a, u8 base = 255)
        {
            return (u8)(base * std::max(0.f, std::min(1.f, a)) + 0.5f);
        }
        UI::Color Fade(UI::Color c, float a) { return UI::Rgb(c.r, c.g, c.b, Alpha(a, c.a)); }

        D::Style Plain(float size, UI::Color colour = D::White, u16 weight = 1000)
        {
            D::Style s;
            s.size = size;
            s.colour = colour;
            s.weight = weight;
            return s;
        }
        D::Style O2(D::Style s) { s.outline = D::Outline::O2; return s; }
        D::Style Upright(D::Style s) { s.italic = false; return s; }
        D::Style NoOutline(D::Style s) { s.outline = D::Outline::None; return s; }
        // .hd (section heads) keeps the page's line-height normal (1.364 S, no half-leading): its
        // baseline sits 1.011 S under the box top, not 0.829 S as for line-height 1 text.
        float HdBaseline(float top, float size) { return top + 1.011f * size; }

        void Txt(UI::Canvas &canvas, const std::string &text, float x, float y, D::Style s, float a,
                 D::Anchor anchor = D::Anchor::Top, D::Align align = D::Align::Left, float fitW = 0.f)
        {
            if (a <= 0.f || text.empty()) return;
            if (a < 1.f)
            {
                s.colour = Fade(s.colour, a);
                s.outlineColour = Fade(s.outlineColour, a);
            }
            D::DrawText(canvas, text, x, y, s, anchor, align, fitW);
        }

        void Slice(UI::Canvas &canvas, const std::string &id, float x, float y, float a = 1.f, float shapeW = 0.f)
        {
            D::DrawSlice(canvas, id.c_str(), x, y, Alpha(a), shapeW);
        }

        // .row without a key column (tiles, status rows): rgba(8,24,70,.42), inset 2 px white .1.
        void Row(UI::Canvas &canvas, float x, float y, float w, float h, float radius, float a)
        {
            D::Fill(canvas, x, y, w, h, radius, UI::Rgb(8, 24, 70, Alpha(a, 107)));
            D::Inset(canvas, x, y, w, h, radius, UI::Rgb(255, 255, 255, Alpha(a, 26)));
        }

        // A text backing (§3): radius 10, inset 2 px white .14.
        void Backing(UI::Canvas &canvas, float x, float y, float w, float h, UI::Color fill, float a)
        {
            D::Fill(canvas, x, y, w, h, 10.f, Fade(fill, a));
            D::Inset(canvas, x, y, w, h, 10.f, UI::Rgb(255, 255, 255, Alpha(a, 36)));
        }

        // Words onto lines no wider than `width` (the last line takes the rest; the host shrinks it).
        std::vector<std::string> Wrap(const std::string &text, const D::Style &s, float width, int maxLines)
        {
            std::vector<std::string> lines;
            std::string line;
            size_t i = 0;
            while (i < text.size())
            {
                size_t sp = text.find(' ', i);
                if (sp == std::string::npos) sp = text.size();
                const std::string word = text.substr(i, sp - i);
                const std::string trial = line.empty() ? word : line + " " + word;
                if (!line.empty() && (int)lines.size() + 1 < maxLines && D::TextWidth(trial, s) > width)
                {
                    lines.push_back(line);
                    line = word;
                }
                else
                    line = trial;
                i = sp + 1;
            }
            if (!line.empty()) lines.push_back(line);
            return lines;
        }

        // .body: line height 1.35 S, the first line box's top at `top`. `x` is the left edge, or
        // the centre with Align::Center.
        void Paragraph(UI::Canvas &canvas, const std::string &text, float x, float top, float width, const D::Style &s,
                       float a, D::Align align = D::Align::Left, int maxLines = 2)
        {
            const std::vector<std::string> lines = Wrap(text, s, width, maxLines);
            for (size_t i = 0; i < lines.size(); i++)
                Txt(canvas, lines[i], x, top + (1.35f / 2.f + 0.329f) * s.size + i * 1.35f * s.size, s, a,
                    D::Anchor::Baseline, align, width);
        }

        // --- Chips (§3: h 46, padding L 8 / R 20, gap 10, #14182B, inset .16, hard 5 px drop) ---

        const char *ButtonSlice(T::Button b)
        {
            switch (b)
            {
            case T::Button::A: return "button_A_32";
            case T::Button::B: return "button_B_32";
            case T::Button::X: return "button_X_32";
            case T::Button::Y: return "button_Y_32";
            case T::Button::L: return "button_L_32";
            case T::Button::R: return "button_R_32";
            case T::Button::Start: return "button_start";
            case T::Button::Select: return "button_select";
            default: return nullptr;
            }
        }
        // The face as laid out: the 32 px letter discs by their shape; START / SELECT by their
        // picture (their slice's shape box is 7 px larger all round than the face, so laying
        // them out by shape would put the face 7 px and the label 14 px too far right).
        float FaceW(const D::Slice *face)
        {
            return face == nullptr ? 0.f : face->ox > 0 ? (float)face->pngW : (float)face->shapeW;
        }
        float ChipW(T::Button b, const std::string &label)
        {
            const D::Slice *face = D::FindSlice(ButtonSlice(b));
            float w = 8.f + FaceW(face);
            if (!label.empty()) w += (face ? 10.f : 8.f) + D::TextWidth(label, D::ChipText());
            return w + (label.empty() ? 8.f : 20.f);
        }
        // `hit`: also a touch box for the button (not for a dimmed copy behind a modal).
        float Chip(UI::Canvas &canvas, float x, float y, T::Button b, const std::string &label, float a = 1.f, bool hit = true)
        {
            const float w = ChipW(b, label);
            D::Fill(canvas, x, y + 5.f, w, 46.f, 23.f, UI::Rgb(8, 12, 30, Alpha(a, 89)));
            D::Fill(canvas, x, y, w, 46.f, 23.f, Fade(D::ChipFill, a));
            D::Inset(canvas, x, y, w, 46.f, 23.f, UI::Rgb(255, 255, 255, Alpha(a, 41)));
            float at = x + 8.f;
            if (const D::Slice *face = D::FindSlice(ButtonSlice(b)))
            {
                if (face->ox > 0)
                    D::DrawSlice(canvas, face->id, at - face->ox, y + 23.f - face->oy - face->pngH / 2.f, Alpha(a));
                else
                    D::DrawSlice(canvas, face->id, at, y + (46.f - face->shapeH) / 2.f, Alpha(a));
                at += FaceW(face) + 10.f;
            }
            Txt(canvas, label, at, y + 23.f, D::ChipText(), a, D::Anchor::Mid);
            if (hit) T::AddPromptHit(D::HitRect(x, y, w, 46.f), b);
            return w;
        }
        // crow(): chips centred on `cx`, 16 px apart.
        void ChipRow(UI::Canvas &canvas, float cx, float y, const T::Button *buttons, const std::string *labels, int n,
                     float a = 1.f, bool hit = true)
        {
            float total = 0.f;
            for (int i = 0; i < n; i++) total += ChipW(buttons[i], labels[i]) + (i ? 16.f : 0.f);
            float x = cx - total / 2.f;
            for (int i = 0; i < n; i++) x += Chip(canvas, x, y, buttons[i], labels[i], a, hit) + 16.f;
        }

        // --- Status pills (.st: h 34, padding 16, gap 8, 19 / 1000, spacing .5, 3 px ink ring) ---

        struct PillLook
        {
            float h = 34.f, size = 19.f, pad = 16.f;
            const char *tick = nullptr;     // a tick slice before the text
            float tickSize = 0.f;
        };
        D::Style PillText(const PillLook &l, UI::Color c)
        {
            D::Style s = Plain(l.size, c);
            s.spacing = 0.5f;
            return s;
        }
        float PillW(const std::string &text, const PillLook &l = PillLook())
        {
            return 2.f * l.pad + (l.tick ? l.tickSize + 8.f : 0.f) + D::TextWidth(text, PillText(l, D::White));
        }
        float Pill(UI::Canvas &canvas, float x, float y, const std::string &text, UI::Color fill, UI::Color textColour,
                   float a = 1.f, const PillLook &l = PillLook())
        {
            const float w = PillW(text, l);
            D::Fill(canvas, x - 3.f, y - 3.f, w + 6.f, l.h + 6.f, l.h / 2.f + 3.f, Fade(D::Ink, a));
            D::Fill(canvas, x, y, w, l.h, l.h / 2.f, Fade(fill, a));
            float at = x + l.pad;
            if (l.tick)
            {
                Slice(canvas, l.tick, at, y + (l.h - l.tickSize) / 2.f, a);
                at += l.tickSize + 8.f;
            }
            Txt(canvas, text, at, y + l.h / 2.f, PillText(l, textColour), a, D::Anchor::Mid);
            return w;
        }

        // --- People and Pokémon ---

        std::string Initial(const std::string &name)
        {
            if (name.empty()) return std::string();
            const unsigned char c = (unsigned char)name[0];
            const size_t n = c < 0x80 ? 1 : c < 0xE0 ? 2 : c < 0xF0 ? 3 : 4;
            return T::Upper(name.substr(0, n));
        }
        // avatar_<colour>_<size>: the letter is live text, 0.48 S, white, no outline, centred.
        void Avatar(UI::Canvas &canvas, const char *slice, float x, float y, float size, const std::string &name, float a = 1.f)
        {
            Slice(canvas, slice, x, y, a);
            Txt(canvas, Initial(name), x + size / 2.f, y + size / 2.f, Plain(size * 0.48f), a, D::Anchor::Mid, D::Align::Center);
        }

        const char *TypeSlug(u8 type)
        {
            static const char *const names[T::TypeCount] = { "normal", "fighting", "flying", "poison", "ground", "rock",
                                                             "bug", "ghost", "steel", "fire", "water", "grass",
                                                             "electric", "psychic", "ice", "dragon", "dark", "fairy" };
            return names[type < T::TypeCount ? type : 0];
        }
        // "<prefix><type><suffix>", or the Normal slice where the set has none for this type and size yet.
        std::string TypedSlice(const char *prefix, u8 type, const char *suffix)
        {
            std::string id = std::string(prefix) + TypeSlug(type) + suffix;
            if (D::FindSlice(id.c_str()) == nullptr) id = std::string(prefix) + "normal" + suffix;
            return id;
        }

        // The Pokémon's box icon, `h` design px tall, centred on (cx, cy), nearest neighbour.
        // Image rects are whole screen px (4.5 design px): rounded to the nearest.
        void Sprite(UI::Canvas &canvas, const OnlineMon &mon, float cx, float cy, float h, float a)
        {
            if (!mon.iconReady || mon.icon == 0) return;
            const s32 ph = std::max<s32>(1, (s32)std::lround(D::Sl(h)));
            const s32 pw = ph * UI::PokeIconW / UI::PokeIconH;
            const UI::Rect dst = { (s32)std::lround(D::Sx(cx) - pw / 2.f), (s32)std::lround(D::Sy(cy) - ph / 2.f), pw, ph };
            UI::Icons::Lock();
            if (const UI::PokeIcon *icon = UI::Icons::Find(mon.icon))
                UI::DrawPokeIconIn(canvas, *icon, dst, Alpha(a));
            UI::Icons::Unlock();
        }
        // disc_<type>_<size> with the sprite on top at 78 % of the disc.
        void Disc(UI::Canvas &canvas, const OnlineMon &mon, int size, float x, float y, float a = 1.f)
        {
            char suffix[8];
            std::snprintf(suffix, sizeof(suffix), "_%d", size);
            Slice(canvas, TypedSlice("disc_", mon.type, suffix), x, y, a);
            Sprite(canvas, mon, x + size / 2.f, y + size / 2.f, size * 0.78f, a);
        }

        // "<small>Lv.</small>20" (level 22 / 28): "Lv." at 0.83 S in gold, the number after it, one baseline.
        void LevelText(UI::Canvas &canvas, float x, float top, int level, float size, float a)
        {
            const float base = top + 0.829f * size;
            D::Style lv = D::Level(size * 0.83f);
            lv.colour = D::Gold;
            Txt(canvas, "Lv.", x, base, lv, a, D::Anchor::Baseline);
            Txt(canvas, std::to_string(level), x + D::TextWidth("Lv.", lv), base, D::Level(size), a, D::Anchor::Baseline);
        }

        // Nunito has no "→": an arrow `w` wide on the math axis, with the text's O2 rim and drop.
        void Arrow(UI::Canvas &canvas, float x, float base, float w, float size, float a)
        {
            const float y = base - 0.32f * size, x0 = x + 0.12f * size, x1 = x + w - 0.12f * size;
            const float head = 0.26f * size, lw = 0.13f * size;
            const float seg[3][4] = { { x0, y, x1, y }, { x1, y, x1 - head, y - head }, { x1, y, x1 - head, y + head } };
            for (int pass = 0; pass < 3; pass++)
            {
                const float dy = pass == 0 ? 4.2f : 0.f, width = pass == 1 ? lw + 4.4f : lw;
                const UI::Color c = Fade(pass < 2 ? D::Ink : D::White, a);
                for (const auto &s : seg) D::Line(canvas, s[0], s[1] + dy, s[2], s[3] + dy, width, c);
            }
        }
        // "Lv. 20 → 50" centred on `cx` (S 20, O2, the new level gold); "Lv. 20" when it stays.
        void LevelChange(UI::Canvas &canvas, float cx, float top, int from, int to, float a)
        {
            constexpr float S = 20.f;
            const D::Style white = D::Level(S);
            D::Style gold = white;
            gold.colour = D::Gold;
            const float base = top + 0.829f * S;
            if (to == from)
            {
                Txt(canvas, "Lv. " + std::to_string(from), cx, base, white, a, D::Anchor::Baseline, D::Align::Center);
                return;
            }
            const std::string head = "Lv. " + std::to_string(from) + " ", tail = " " + std::to_string(to);
            const float arrow = 0.93f * S, wh = D::TextWidth(head, white), wt = D::TextWidth(tail, gold);
            const float x = cx - (wh + arrow + wt) / 2.f;
            Txt(canvas, head, x, base, white, a, D::Anchor::Baseline);
            Arrow(canvas, x + wh, base, arrow, S, a);
            Txt(canvas, tail, x + wh + arrow, base, gold, a, D::Anchor::Baseline);
        }

        // I.battle (24-unit paths, stroke 2.6, round caps) at (x, y), `size` px.
        void BattleIcon(UI::Canvas &canvas, float x, float y, float size, UI::Color c, float a)
        {
            static const float seg[10][4] = { { 4, 4, 13, 13 }, { 4, 4, 4, 8 }, { 4, 4, 8, 4 }, { 20, 4, 11, 13 }, { 20, 4, 20, 8 },
                                              { 20, 4, 16, 4 }, { 8, 16, 5, 19 }, { 16, 16, 19, 19 }, { 6, 14, 10, 18 }, { 18, 14, 14, 18 } };
            const float k = size / 24.f;
            for (const auto &s : seg)
                D::Line(canvas, x + s[0] * k, y + s[1] * k, x + s[2] * k, y + s[3] * k, 2.6f * k, Fade(c, a));
        }

        // A white selection halo (as the _sel slices bake it) around a tHex plate that has no
        // _sel slice (confirm_360x90).
        void HexHalo(UI::Canvas &canvas, float x, float y, float w, float h, float pad = 9.f)
        {
            const float X0 = x - pad, Y0 = y - pad, W = w + 2.f * pad, H = h + 2.f * pad, c = H * 0.3f;
            const float xy[12] = { X0 + c, Y0, X0 + W - c, Y0, X0 + W, Y0 + H / 2.f, X0 + W - c, Y0 + H, X0 + c, Y0 + H, X0, Y0 + H / 2.f };
            D::Shape(canvas, xy, 6, D::White);
        }

        // --- Shared screen parts ---

        // header(): header_red_520x72 at (48, 48), the title left at 94 / mid 84; the line
        // beside it (sub-back, left 596) on its backing (padding 9 / 16).
        void HeaderD(UI::Canvas &canvas, const std::string &sub, float a = 1.f)
        {
            Slice(canvas, "header_red_520x72", M, M, a);
            Txt(canvas, TR("online.link_battle", "Link Battle", "Online mode name. Max 16"), 94.f, 84.f, D::HTitle(), a,
                D::Anchor::Mid, D::Align::Left, 440.f);
            if (sub.empty()) return;
            const D::Style s = D::SubBack(22.f);
            const float w = std::min(D::TextWidth(sub, s), 1920.f - M - 596.f - 32.f);
            Backing(canvas, 596.f, 64.f, w + 32.f, 40.f, UI::Rgb(8, 16, 44, 168), a);
            Txt(canvas, sub, 612.f, 84.f, s, a, D::Anchor::Mid, D::Align::Left, w);
        }

        // "with Connor" at the dock's top right, level with the tabs: on 04 / 05 the header's spot
        // runs under the dock ("with Conno" on the Thor, 19 Dec), as it did on the trade's 07.
        // Returns the pill's width (0: none).
        float DockPill(UI::Canvas &canvas, const std::string &sub)
        {
            if (sub.empty()) return 0.f;
            const D::Style s = D::SubBack(22.f);
            const float w = std::min(D::TextWidth(sub, s), 480.f);
            const float x = RGX + RGW - w - 32.f;
            Backing(canvas, x, 100.f, w + 32.f, 40.f, UI::Rgb(8, 16, 44, 168), 1.f);
            Txt(canvas, sub, x + 16.f, 120.f, s, 1.f, D::Anchor::Mid, D::Align::Left, w);
            return w + 32.f;
        }

        // partner(): partner_640x130, avatar 84 at (50, 23), name title-38 at (156, 30), the line
        // (sub 20) at (158, 80), the status pill ending at 594, centred on 90.
        void PlayerPlateD(UI::Canvas &canvas, float x, float y, const char *avatar, const std::string &name,
                          const std::string &line, const std::string &status, UI::Color statusFill)
        {
            Slice(canvas, "partner_640x130", x, y);
            Avatar(canvas, avatar, x + 50.f, y + 23.f, 84.f, name);
            Txt(canvas, name, x + 156.f, y + 30.f, D::Title(38.f), 1.f, D::Anchor::Top, D::Align::Left, 300.f);
            Txt(canvas, line, x + 158.f, y + 80.f, D::Sub(20.f), 1.f, D::Anchor::Top, D::Align::Left, 220.f);
            if (!status.empty())
                Pill(canvas, x + 594.f - PillW(status), y + 90.f - 17.f, status, statusFill, D::Ink);
        }

        // teamPlate() at 530 x 150: team_<type>_530x150 (cursor _sel; not picked _dim at .62),
        // disc 120 at (39, 15), name title-30 at (171, 34), level 22 at (173, 76), the order
        // pill ending at 485, top 14.
        void TeamPlateD(UI::Canvas &canvas, float x, float y, const OnlineMon &mon, bool cursor, bool dimmed,
                        const std::string &order)
        {
            const float a = dimmed ? 0.62f : 1.f;
            const std::string base = TypedSlice("team_", mon.type, "_530x150");
            if (!dimmed)
                Slice(canvas, cursor ? base + "_sel" : base, x, y);
            else if (!cursor)
                Slice(canvas, base + "_dim", x, y, a);
            else
            {
                // No grey _sel slice: the halo of the _sel one (at .62, as the whole plate is
                // in the mockup), with the grey plate over its middle.
                Slice(canvas, base + "_sel", x, y, a);
                Slice(canvas, base + "_dim", x, y);
            }
            Disc(canvas, mon, 120, x + 39.f, y + 15.f, a);
            Txt(canvas, mon.name, x + 171.f, y + 34.f, D::Title(30.f), a, D::Anchor::Top, D::Align::Left, order.empty() ? 300.f : 230.f);
            if (mon.level > 0) LevelText(canvas, x + 173.f, y + 76.f, mon.level, 22.f, a);
            if (!order.empty()) Pill(canvas, x + 485.f - PillW(order), y + 14.f, order, D::Gold, D::OnGold, a);
        }

        // The game's own lists with no mockup (04's Confirm / Info / Back after A, 05's tile menu
        // and its question after Confirm): the steps card where 03 / 09 / 17 put it, the words
        // in its title and sub lines, the choices as yes/no plates (the cursor's gold), A / B under it.
        // OnlineFlow's sink for choice plates (CaptureNativeChoiceHits); null: not collecting.
        std::vector<UI::Rect> *s_choiceSink = nullptr;
        void AddChoiceHit(float x, float y, float w, float h)
        {
            if (s_choiceSink != nullptr && s_choiceSink->size() < 8) s_choiceSink->push_back(D::HitRect(x, y, w, h));
        }
        void ChoiceModal(UI::Canvas &canvas, const std::string &title, const std::string &sub, const std::string &extra,
                         const std::vector<std::string> &choices, int cursor)
        {
            D::ModalShade(canvas, 0.55f);
            const float x = 500.f, y = 297.f, W = 920.f, H = 426.f, inner = W - 96.f;
            Slice(canvas, "card_steps3_920x426", x, y);
            Txt(canvas, title, x + 48.f, y + 50.f, D::Title(40.f), 1.f, D::Anchor::Top, D::Align::Left, inner);
            Txt(canvas, sub, x + 50.f, y + 108.f, D::Sub(22.f), 1.f, D::Anchor::Top, D::Align::Left, inner);
            D::Style third = D::Sub(22.f);
            third.colour = D::Gold;
            Txt(canvas, extra, x + 50.f, y + 142.f, third, 1.f, D::Anchor::Top, D::Align::Left, inner);
            const int n = (int)choices.size();
            if (n > 0)
            {
                const float bw = (inner - 24.f * (n - 1)) / n, py = y + H - 48.f - 72.f;
                for (int i = 0; i < n; i++)
                {
                    const float px = x + 48.f + i * (bw + 24.f);
                    const bool sel = i == cursor;
                    Slice(canvas, sel ? "yesno_320x72_sel" : "yesno_320x72", px, py, 1.f, bw);
                    AddChoiceHit(px, py, bw, 72.f);
                    Txt(canvas, choices[i], px + bw / 2.f, py + 36.f, sel ? D::OnGoldText(32.f) : D::Plate(32.f), 1.f,
                        D::Anchor::Mid, D::Align::Center, bw - 64.f);
                }
            }
            const T::Button buttons[2] = { T::Button::A, T::Button::B };
            const std::string labels[2] = { TR("online.ok", "OK", "Online screens: A prompt on a yes/no card. Max 10"),
                                            TR("online.back", "Back", "Online screens: B prompt. Max 14") };
            ChipRow(canvas, x + W / 2.f, y + H + 26.f, buttons, labels, 2);
        }

        // A / B on a dock screen: A at 784, B at 944 (later only if a translated A would reach it).
        // Returns B's right edge.
        float DockChips(UI::Canvas &canvas)
        {
            const float w = Chip(canvas, RGX, ChipY, T::Button::A, TR("online.choose", "Choose", "Online screens: A prompt. Max 14"));
            const float bx = std::max(RGX + 160.f, RGX + w + 8.f);
            return bx + Chip(canvas, bx, ChipY, T::Button::B, TR("online.back", "Back", "Online screens: B prompt. Max 14"));
        }
    }

    // ------------------------------------------------------------------------------------------
    // 04 rules: who decides (left), the format picker and its rules in the right dock
    // ------------------------------------------------------------------------------------------

    void DrawOnlineRules(UI::Canvas &canvas, const OnlineRulesView &view)
    {
        // Live, the game's own layout is behind (NBR's rules text, the pick screen's frame, the
        // trade layout's plates): dark enough that none of it reads through (gate 18 Dec).
        D::Shade(canvas, 1.f);
        HeaderD(canvas, std::string());
        const std::string partner = PartnerName(view.partner);

        // Left column: the partner, then "Who decides the rules?" with this player's answer (the
        // picker is only up for the player who decides; the question itself is the game's,
        // earlier in NBR), and what that means for the partner.
        PlayerPlateD(canvas, LX, 158.f, "avatar_ff4a5a_84", partner, RankLine(view.partnerRank),
                     TR("online.rules.waiting", "Waiting for your rules", "04 rules: status chip on the partner's plate. Max 24"), D::Busy);
        const std::string who = TR("online.rules.who", "WHO DECIDES THE RULES?", "04 rules: section label, capitals. Max 28");
        const D::Style whoStyle = D::SectionHead(true);
        const float whoW = std::min(D::TextWidth(who, whoStyle), LW - 28.f);
        Backing(canvas, LX, 320.f, whoW + 28.f, 1.364f * 20.f + 16.f, D::ChipFill, 1.f);
        Txt(canvas, who, LX + 14.f, HdBaseline(328.f, 20.f), whoStyle, 1.f, D::Anchor::Baseline, D::Align::Left, whoW);
        Slice(canvas, "choice_gold_640x80", LX, 364.f);
        Txt(canvas, TR("online.rules.myself", "Decide myself", "04 rules: the answer this player gave. Max 24"), LX + 40.f, 404.f,
            Upright(D::OnGoldText(30.f)), 1.f, D::Anchor::Mid, D::Align::Left, 540.f);
        Slice(canvas, "tick_done_36", LX + 596.f, 386.f);
        Slice(canvas, "choice_grey_640x80", LX, 460.f);
        Txt(canvas, Lang::Fill(TR("online.rules.let", "Let {name} decide", "04 rules: the other answer; {name} the partner. Max 24"), { { "name", partner } }),
            LX + 40.f, 500.f, Upright(D::Plate(30.f)), 1.f, D::Anchor::Mid, D::Align::Left, 560.f);
        const std::string note = Lang::Fill(TR("online.rules.note", "{name} sees your rules first and can still say no.",
                                               "04 rules: note under the left column; {name} the partner. Max 52"), { { "name", partner } });
        const D::Style noteStyle = D::Body(22.f, D::Ice);
        const float noteW = std::min(D::TextWidth(note, noteStyle), LW - 32.f);
        Backing(canvas, LX, 588.f, noteW + 32.f, 22.f * 1.35f + 18.f, UI::Rgb(8, 16, 44, 168), 1.f);
        Txt(canvas, note, LX + 16.f, 597.f + (1.35f / 2.f + 0.329f) * 22.f, noteStyle, 1.f, D::Anchor::Baseline, D::Align::Left, noteW);

        // The dock: Single / Double, the formats, the highlighted format's rules. The type was
        // picked in the Plaza's Link Battle menu and can't change here (L / R move the game's
        // cursor), so the tabs only show it: no L / R chips (gate 18 Dec).
        Slice(canvas, "dock_link_1184x984", RX, M);
        DockPill(canvas, WithPartner(view.partner));
        const RegulationView &v = view.v;
        const bool isDouble = v.type.find("Double") != std::string::npos;
        const bool isSingle = v.type.find("Single") != std::string::npos;
        if (isDouble || isSingle)
        {
            const char *names[2] = { TR("online.rules.single", "Single", "04 rules: format tab (L/R). Max 10"),
                                     TR("online.rules.double", "Double", "04 rules: format tab (L/R). Max 10") };
            for (int i = 0; i < 2; i++)
            {
                const bool sel = i == (isDouble ? 1 : 0);
                const float x = 848.f + i * 246.f, y = sel ? 85.f : 88.f, a = sel ? 1.f : 0.35f;
                Slice(canvas, sel ? "tab_230x64_sel" : "tab_230x64", x, y, a);
                Txt(canvas, names[i], x + 115.f, y + 32.f, D::Plate(30.f, true), a, D::Anchor::Mid, D::Align::Center, 190.f);
            }
        }
        else
        {
            // Another language's type name: one tab over both places with the game's own words.
            Slice(canvas, "tab_230x64_sel", 848.f, 85.f, 1.f, 476.f);
            Txt(canvas, v.type, 848.f + 238.f, 85.f + 32.f, D::Plate(30.f, true), 1.f, D::Anchor::Mid, D::Align::Center, 430.f);
        }

        // Format plates (three: the layout's placeholder row is already dropped by the reader).
        for (int i = 0; i < v.rows && i < 4; i++)
        {
            const float y = 198.f + 124.f * i;
            Slice(canvas, i == v.cursor ? "format_470x104_sel" : "format_470x104", RGX, y);
            Txt(canvas, T::Upper(v.rowTop[i]), RGX + 43.f, y + 22.f, D::Label(19.f, 1.f), 1.f, D::Anchor::Top, D::Align::Left, 390.f);
            Txt(canvas, v.rowMain[i], RGX + 43.f, y + 48.f, D::Title(34.f), 1.f, D::Anchor::Top, D::Align::Left, 390.f);
        }

        // The highlighted format's rules.
        const float dx = RGX + 470.f + 36.f, dw = RGX + RGW - dx;
        D::Style detail = D::Label(20.f, 1.f);
        detail.colour = D::Gold;
        Txt(canvas, T::Upper(v.type), dx, 204.f, detail, 1.f, D::Anchor::Top, D::Align::Left, dw);
        Txt(canvas, v.rule, dx, 234.f, D::Title(40.f), 1.f, D::Anchor::Top, D::Align::Left, dw);
        int row = 0;
        for (int i = 0; i < 5; i++)
        {
            if (v.heads[i].empty()) continue;
            std::string head = v.heads[i];
            if (head.back() == ':') head.pop_back();
            D::InfoRow(canvas, dx, 298.f + 66.f * row, dw, 56.f, 230.f, head, v.contents[i]);
            row++;
        }
        Paragraph(canvas, v.description, dx, 642.f, dw, D::Body(23.f), 1.f);

        // Your team under these rules: each Pokémon's level as the rules set it.
        Txt(canvas, TR("online.rules.team", "YOUR TEAM UNDER THESE RULES", "04 rules: section label over the party row, capitals. Max 32"),
            RGX, HdBaseline(708.f, 20.f), D::SectionHead(), 1.f, D::Anchor::Baseline, D::Align::Left, RGW);
        const LinkLevelRule rule = ParseLevelRule(v.contents[1]);
        for (int i = 0; i < view.teamCount && i < 6; i++)
        {
            const OnlineMon &m = view.team[i];
            const float x = RGX + 184.f * i, y = 742.f;
            Row(canvas, x, y, 168.f, 150.f, 18.f, 1.f);
            Disc(canvas, m, 78, x + 45.f, y + 10.f);
            if (m.egg) continue;     // eggs can't battle: no level, no tick
            LevelChange(canvas, x + 84.f, y + 100.f, m.level, LinkBattleLevel(m.level, rule), 1.f);
            Slice(canvas, "tick_done_28", x + 156.f - 28.f, y + 10.f);
        }

        if (!view.choices.empty())
        {
            // The game's question after A (Confirm / Info / Back).
            // B's question ("Would you like to ...?") in its own words; Confirm / Info / Back
            // under the rules' name.
            if (!view.ask.empty()) ChoiceModal(canvas, view.ask, std::string(), std::string(), view.choices, view.choice);
            else ChoiceModal(canvas, v.rule, v.type, std::string(), view.choices, view.choice);
            return;
        }
        // Chips (mockup 04): A Choose, B Back, Y Info right-aligned to the dock's 1872; Y
        // is left out when it would meet B (a long translation), never drawn over it.
        {
            const float bEnd = DockChips(canvas);
            const std::string info = TR("online.rules.info", "Info", "04 rules: Y chip, the format's details. Max 10");
            const float yx = RGX + RGW - ChipW(T::Button::Y, info);
            if (kRulesYInfo && yx >= bEnd + 10.f) Chip(canvas, yx, ChipY, T::Button::Y, info);
        }
    }

    // ------------------------------------------------------------------------------------------
    // 05 team: the rules recap and both players (left), six plates in the game's tile order
    // ------------------------------------------------------------------------------------------

    void DrawOnlineTeam(UI::Canvas &canvas, const OnlineTeamView &view)
    {
        // Live, the game's own layout is behind (NBR's rules text, the pick screen's frame, the
        // trade layout's plates): dark enough that none of it reads through (gate 18 Dec).
        D::Shade(canvas, 1.f);
        HeaderD(canvas, std::string());
        const std::string partner = PartnerName(view.partner);

        // The rules card: label, title, the rule pills (gap 10, wrapping at 560).
        Slice(canvas, "card_rules_640x250", LX, 158.f);
        Txt(canvas, TR("online.team.rules", "THE RULES", "05 team: label on the rules card, capitals. Max 20"), LX + 40.f, 202.f,
            D::Label(20.f, 1.5f), 1.f, D::Anchor::Top, D::Align::Left, 560.f);
        const std::string title = view.ruleType.empty() && view.ruleName.empty()
                                      ? Lang::Fill(TR("online.team.their_rules", "Set by {name}", "05 team: rules card title when the partner picked them. Max 24"), { { "name", partner } })
                                      : view.ruleType + (view.ruleName.empty() ? "" : " \xC2\xB7 " + view.ruleName);
        Txt(canvas, title, LX + 40.f, 234.f, D::Title(40.f), 1.f, D::Anchor::Top, D::Align::Left, 560.f);
        float px = LX + 40.f, py = 308.f;
        for (int i = 0; i < 4; i++)
        {
            if (view.ruleChips[i].empty()) continue;
            const float w = PillW(view.ruleChips[i]);
            if (px > LX + 40.f && px + w > LX + 40.f + 560.f) { px = LX + 40.f; py += 44.f; }
            px += Pill(canvas, px, py, view.ruleChips[i], D::ChipFill, D::White) + 10.f;
        }

        // The partner's state isn't read yet: their plate has no status pill (never a wrong one).
        PlayerPlateD(canvas, LX, 438.f, "avatar_ff4a5a_84", partner, RankLine(view.partnerRank), std::string(), D::Busy);
        int chosen = 0;
        for (int i = 0; i < 6; i++)
            if (view.v.tiles[i].shown && !view.v.tiles[i].label.empty()) chosen++;
        const std::string you = TR("online.you", "You", "Online screens: this player's plate. Max 10");
        PlayerPlateD(canvas, LX, 596.f, "avatar_2e7bff_84", you,
                     Lang::Fill(TR("online.team.chosen_of", "{count} of {total} chosen", "05 team: under 'You', like '3 of 6 chosen'. Max 24"),
                                { { "count", std::to_string(chosen) }, { "total", std::to_string(view.v.count) } }),
                     TR("online.team.choosing", "Choosing", "05 team: status chip on this player's plate. Max 14"), D::Busy);

        Slice(canvas, "dock_link_1184x984", RX, M);
        const float pillW = DockPill(canvas, WithPartner(view.partner));
        Txt(canvas, TR("online.team.pick", "CHOOSE WHO TAKES PART \xC2\xB7 IN ORDER", "05 team: label over the plates, capitals. Max 40"),
            RGX, 98.f, D::SectionHead(), 1.f, D::Anchor::Top, D::Align::Left, RGW - (pillW > 0.f ? pillW + 24.f : 0.f));
        // The game's tiles: 0-2 its left column, 3-5 its right, so the D-pad moves as it looks.
        for (int i = 0; i < 6; i++)
        {
            const PickTileView &t = view.v.tiles[i];
            if (!t.shown) continue;
            OnlineMon m = view.mons[i];
            if (m.name.empty()) m.name = t.name;
            if (m.level == 0) m.level = std::atoi(t.level.c_str());
            const bool picked = !t.label.empty();
            TeamPlateD(canvas, RGX + 558.f * (i / 3), 148.f + 174.f * (i % 3), m, i == view.v.cursor, !picked, t.label);
        }

        // Confirm (confirm_360x90, "Confirm" 40 italic on gold, centred), faded until the game
        // takes it; and the count: "3 chosen · 3 to 6 allowed".
        const float cx = RGX + RGW - 360.f, cy = 686.f, ca = view.v.confirmReady ? 1.f : 0.5f;
        if (view.v.cursor == 6) HexHalo(canvas, cx, cy, 360.f, 90.f);
        Slice(canvas, "confirm_360x90", cx, cy, ca);
        Txt(canvas, TR("online.team.confirm", "Confirm", "05 team: the confirm plate. Max 12"), cx + 180.f, cy + 45.f, D::OnGoldText(40.f), ca,
            D::Anchor::Mid, D::Align::Center, 280.f);
        {
            const std::string tmpl = TR("online.team.chosen", "{count} chosen", "05 team: the count under the plates; {count} the number chosen (gold). Max 20");
            const size_t at = tmpl.find("{count}");
            const std::string before = at == std::string::npos ? std::string() : tmpl.substr(0, at);
            const std::string after = at == std::string::npos ? " " + tmpl : tmpl.substr(at + 7);
            const D::Style white = O2(Plain(26.f));
            D::Style gold = white;
            gold.colour = D::Gold;
            const float base = 712.f + 0.829f * 26.f;
            float x = RGX;
            Txt(canvas, before, x, base, white, 1.f, D::Anchor::Baseline);
            x += D::TextWidth(before, white);
            const std::string n = std::to_string(chosen);
            Txt(canvas, n, x, base, gold, 1.f, D::Anchor::Baseline);
            x += D::TextWidth(n, gold);
            Txt(canvas, after, x, base, white, 1.f, D::Anchor::Baseline);
            x += D::TextWidth(after + " ", white);
            if (!view.allowed.empty())
                Txt(canvas, "\xC2\xB7 " + Lang::Fill(TR("online.team.allowed", "{count} allowed", "05 team: after the count, like '3 to 6 allowed'. Max 24"),
                                                      { { "count", view.allowed } }),
                    x, base, D::Sub(22.f), 1.f, D::Anchor::Baseline, D::Align::Left, cx - 24.f - x);
        }

        if (!view.v.menuMessage.empty())
        {
            // A tile's menu (Enter / Summary / Back), as the game words it.
            ChoiceModal(canvas, view.v.menuMessage, std::string(),
                        view.v.menuItem.empty() ? std::string()
                                                : Lang::Fill(TR("online.team.holding", "Holding {item}", "05 team: tile menu, held item line. Max 30"), { { "item", view.v.menuItem } }),
                        view.v.menu, view.v.menuCursor);
            return;
        }
        if (!view.ask1.empty())
        {
            ChoiceModal(canvas, view.ask1, view.ask2, std::string(), view.choices, view.choice);
            return;
        }
        // A Choose, B Back, START Confirm (§5 05: 784 / 944 / 1084), and the game's countdown at
        // the right end: the pick ends by itself when it runs out (gate 18 Dec).
        {
            float x = RGX;
            x += Chip(canvas, x, ChipY, T::Button::A, TR("online.choose", "Choose", "Online screens: A prompt. Max 14")) + 10.f;
            x = std::max(RGX + 160.f, x);
            x += Chip(canvas, x, ChipY, T::Button::B, TR("online.back", "Back", "Online screens: B prompt. Max 14")) + 10.f;
            x = std::max(RGX + 300.f, x);
            Chip(canvas, x, ChipY, T::Button::Start, TR("online.team.start", "Confirm", "05 team: START prompt. Max 14"));
            if (!view.timeLeft.empty())
            {
                const std::string t = Lang::Fill(TR("online.team.time", "Time left {time}", "05 team: the pick's countdown, {time} like 01:27. Max 20"),
                                                 { { "time", view.timeLeft } });
                Pill(canvas, RGX + RGW - PillW(t), ChipY + 6.f, t, D::Gold, D::OnGold);
            }
        }
    }

    // ------------------------------------------------------------------------------------------
    // 06 ready: the two plates over the game's own VS intro
    // ------------------------------------------------------------------------------------------

    void DrawOnlineReady(UI::Canvas &canvas, const OnlineReadyView &view)
    {
        HeaderD(canvas, view.rules);
        const float y = 742.f;      // 1080 - 48 - 170 - 120
        const int balls = std::min(view.count, 6);
        const float ballsW = balls > 0 ? balls * 34.f + (balls - 1) * 8.f : 0.f;

        // This player: ready_me_760x170 at (48, 742); avatar 110 at (60, 30), name title-58 at
        // (196, 46), the balls at (198, 112). The partner mirrored: avatar at (590, 30) (W - 170),
        // name and balls right-aligned to 564.
        Slice(canvas, "ready_me_760x170", M, y);
        Avatar(canvas, "avatar_2e7bff_110", M + 60.f, y + 30.f, 110.f, view.left);
        Txt(canvas, view.left, M + 196.f, y + 46.f, D::Title(58.f), 1.f, D::Anchor::Top, D::Align::Left, 460.f);
        for (int i = 0; i < balls; i++) Slice(canvas, "ball_34", M + 198.f + i * 42.f, y + 112.f);
        const float kx = 1920.f - M - 760.f;
        Slice(canvas, "ready_kai_760x170", kx, y);
        Avatar(canvas, "avatar_ff4a5a_110", kx + 590.f, y + 30.f, 110.f, view.right);
        Txt(canvas, view.right, kx + 564.f, y + 46.f, D::Title(58.f), 1.f, D::Anchor::Top, D::Align::Right, 460.f);
        for (int i = 0; i < balls; i++) Slice(canvas, "ball_34", kx + 564.f - ballsW + i * 42.f, y + 112.f);

        Slice(canvas, "vs_160x140", 880.f, 757.f);
        Txt(canvas, "VS", 960.f, 829.f, D::OnGoldText(64.f), 1.f, D::Anchor::Mid, D::Align::Center);

        // Both ticks: the VS intro only plays once both players have confirmed their teams.
        PillLook ready;
        ready.h = 46.f;
        ready.size = 22.f;
        ready.pad = 22.f;
        ready.tick = "tick_done_30";
        ready.tickSize = 30.f;
        PillLook plain = ready;
        plain.tick = nullptr;
        std::string texts[3];
        for (int i = 0; i < 2; i++)
            texts[i] = Lang::Fill(TR("online.ready.is_ready", "{name} is ready", "06 ready: chip under the VS plates. Max 24"),
                                  { { "name", i == 0 ? view.left : view.right } });
        int n = 2;
        // "Lv. 50 · 3 Pokémon each": what the rules set, as far as it is known.
        std::string terms;
        if (view.level > 0)
            terms = Lang::Fill(TR("online.ready.level", "Lv. {level}", "06 ready: the rules' level in the last chip, like 'Lv. 50'. Max 10"),
                               { { "level", std::to_string(view.level) } });
        if (view.count > 0)
            terms += (terms.empty() ? "" : " \xC2\xB7 ")
                   + Lang::Fill(TR("online.ready.count", "{count} Pok\xC3\xA9mon each", "06 ready: chip, the team size. Max 20"),
                                { { "count", std::to_string(view.count) } });
        if (!terms.empty()) texts[n++] = terms;
        float total = 0.f;
        for (int i = 0; i < n; i++) total += PillW(texts[i], i < 2 ? ready : plain) + (i ? 28.f : 0.f);
        float x = 960.f - total / 2.f;
        for (int i = 0; i < n; i++)
            x += Pill(canvas, x, 962.f, texts[i], D::ChipFill, D::White, 1.f, i < 2 ? ready : plain) + 28.f;
    }

    // ------------------------------------------------------------------------------------------
    // 14 / 15 keep playing, 16 cancel (scene NBR after a link battle)
    // ------------------------------------------------------------------------------------------

    // againCard(): the header, card_again_1000x560 at (460, 220) with its two options and the
    // status row, the chips under it. `a` < 1 and no touch boxes when it is behind 16.
    static void DrawAgainCard(UI::Canvas &canvas, const OnlineAgainView &view, float a, bool hits)
    {
        HeaderD(canvas, WithPartner(view.partner), a);
        const std::string partner = PartnerName(view.partner);
        const float x = 460.f, y = 220.f;
        Slice(canvas, "card_again_1000x560", x, y, a);
        Slice(canvas, "iconbase_dark_96", x + 48.f, y + 44.f, a);
        BattleIcon(canvas, x + 48.f + 20.f, y + 44.f + 20.f, 56.f, Coral, a);
        Txt(canvas, view.question.empty() ? std::string(TR("online.again.title", "Would you like to keep playing?", "14 again: card title. Max 36")) : view.question,
            x + 172.f, y + 66.f, D::Title(40.f), a, D::Anchor::Top, D::Align::Left, 780.f);
        // "Link Battle with Kai · you won 3–1": the score only when every battle of this
        // link had a known winner (LinkSeries); otherwise the line stays as it was. Always from
        // this player's side: "you won 3–1" ahead, "you lost 2–3" behind,
        // "tied 2–2" level; the score is always this player's wins first.
        std::string sub = Lang::Fill(TR("online.again.sub", "Link Battle with {name}", "14 again: under the title; {name} the partner. Max 32"), { { "name", partner } });
        if (view.series.Known())
        {
            const int lead = view.series.Lead();
            const std::string score = view.series.Score();
            sub += " \xC2\xB7 " + (lead > 0 ? Lang::Fill(TR("online.again.series_won", "you won {score}", "14 again: after the sub line, when this player is ahead over the link's battles; {score} like 3–1, this player's wins first. Max 16"),
                                                       { { "score", score } })
                                  : lead < 0 ? Lang::Fill(TR("online.again.series_lost", "you lost {score}", "14 again: after the sub line, when this player is behind over the link's battles; {score} like 2–3, this player's wins first. Max 16"),
                                                          { { "score", score } })
                                             : Lang::Fill(TR("online.again.series_tied", "tied {score}", "14 again: after the sub line, when the link's battles are level; {score} like 2–2. Max 16"),
                                                          { { "score", score } }));
        }
        Txt(canvas, sub, x + 174.f, y + 116.f, D::Sub(22.f), a, D::Anchor::Top, D::Align::Left, 780.f);
        const std::string subs[2] = {
            view.rules.empty() ? std::string(TR("online.again.same_sub", "Pick your team again", "14 again: line under 'same rules' when the rules aren't known. Max 40"))
                               : Lang::Fill(TR("online.again.same_rules", "{rules} \xC2\xB7 pick your team again", "14 again: line under 'same rules'; {rules} like Single Battle · Normal Rules. Max 60"),
                                            { { "rules", view.rules } }),
            TR("online.again.different_sub", "Choose the battle type and rules again", "14 again: line under 'different rules'. Max 44") };
        const std::string cant = TR("online.again.cant", "Can\xE2\x80\x99t participate", "15 again-cant: tag on the greyed option. Max 20");
        for (int i = 0; i < 2; i++)
        {
            // 14: the cursor's option gold (_sel), the other navy. 15: same rules _off at .75.
            const bool off = view.cant && i == 0, on = !off && view.cursor == i;
            const float ox = x + 48.f, oy = y + 176.f + 126.f * i, oa = off ? a * 0.75f : a;
            Slice(canvas, off ? "again_904x104_off" : on ? "again_904x104_sel" : "again_904x104", ox, oy, oa);
            // Title 32 italic + gap 8 + line 21 as one block, centred in the 104 px plate.
            const float pillW = off ? PillW(cant) : 0.f, textW = off ? 852.8f - pillW - 24.f - 61.f : 904.f - 61.f - 60.f;
            Txt(canvas, view.options[i], ox + 61.f, oy + 21.5f, on ? D::OnGoldText(32.f) : D::Plate(32.f), oa, D::Anchor::Top,
                D::Align::Left, textW);
            Txt(canvas, subs[i], ox + 61.f, oy + 61.5f, on ? Plain(21.f, D::OnGold2) : O2(Plain(21.f, Mist)), oa, D::Anchor::Top,
                D::Align::Left, textW);
            if (off) Pill(canvas, ox + 852.8f - pillW, oy + 35.f, cant, D::Ink, D::Gold, oa);
        }
        // The status row: tick_busy_34 at 20, the line after it (gap 12), 24 white.
        const float ry = y + 448.f;
        Row(canvas, x + 48.f, ry, 904.f, 64.f, 12.f, a);
        Slice(canvas, "tick_busy_34", x + 68.f, ry + 15.f, a);
        Txt(canvas, view.cant ? std::string(TR("online.again.no_fit", "Your party no longer fits these rules.", "15 again-cant: the row at the bottom of the card. Max 48"))
                              : Lang::Fill(TR("online.again.choosing", "{name} is choosing too", "14 again: the row at the bottom; {name} the partner. Max 32"), { { "name", partner } }),
            x + 68.f + 34.f + 12.f, ry + 32.f, Plain(24.f), a, D::Anchor::Mid, D::Align::Left, 904.f - 20.f - 46.f - 20.f);
        const T::Button buttons[2] = { T::Button::A, T::Button::B };
        const std::string labels[2] = { TR("online.choose", "Choose", "Online screens: A prompt. Max 14"),
                                        TR("online.again.stop", "Stop playing", "14 again: B prompt. Max 16") };
        ChipRow(canvas, x + 500.f, y + 560.f + 26.f, buttons, labels, 2, a, hits);
    }

    void DrawOnlineAgain(UI::Canvas &canvas, const OnlineAgainView &view)
    {
        D::Shade(canvas, 1.f);       // over the game's NBR screen: none of it shows (its banner read through 0.92)
        if (view.cancelQuestion.empty())
        {
            DrawAgainCard(canvas, view, 1.f, true);
            return;
        }
        // 16: the keep-playing card at .22 between two shades, the game's Yes / No list as a red
        // card on top; its cursor starts on Yes, as the game's.
        DrawAgainCard(canvas, view, 0.22f, false);
        D::ModalShade(canvas, 0.55f);
        const float x = 580.f, y = 335.f, W = 760.f, H = 330.f;
        Slice(canvas, "card_cancel_760x330", x, y);
        Txt(canvas, view.cancelQuestion, x + W / 2.f, y + 62.f, D::Title(38.f), 1.f, D::Anchor::Top, D::Align::Center, W - 96.f);
        Paragraph(canvas, Lang::Fill(TR("online.cancel.body", "You and {name} stop playing and go back to the Plaza. Nothing is lost.",
                                        "16 cancel: the card's line; {name} the partner. Max 72"), { { "name", PartnerName(view.partner) } }),
                  x + W / 2.f, y + 116.f, W - 100.f, NoOutline(D::Body(24.f, Blush)), 1.f, D::Align::Center);
        const int n = (int)view.cancelChoices.size();
        if (n > 0)
        {
            const float bw = (W - 96.f - 24.f * (n - 1)) / n;
            for (int i = 0; i < n; i++)
            {
                const bool sel = i == view.cancelCursor;
                const float px = x + 48.f + i * (bw + 24.f), py = y + 222.f;
                Slice(canvas, sel ? "yesno_320x72_sel" : "yesno_320x72", px, py, 1.f, bw);
                Txt(canvas, view.cancelChoices[i], px + bw / 2.f, py + 36.f, sel ? D::OnGoldText(32.f) : D::Plate(32.f), 1.f,
                    D::Anchor::Mid, D::Align::Center, bw - 64.f);
            }
        }
        const T::Button buttons[2] = { T::Button::A, T::Button::B };
        const std::string labels[2] = { TR("online.ok", "OK", "Online screens: A prompt on a yes/no card. Max 10"),
                                        TR("online.back", "Back", "Online screens: B prompt. Max 14") };
        ChipRow(canvas, x + W / 2.f, y + H + 26.f, buttons, labels, 2);
    }

    // ------------------------------------------------------------------------------------------
    // Plugin: reading
    // ------------------------------------------------------------------------------------------

    // Pane keys of the link battle (Widescreen.hpp SetPaneWatch group 0), from the Thor's dumps
    // (03b, 04c, 04d, 20, 21).
    enum BattleKey : unsigned
    {
        KeyInviteName,      // the invite / connection layout: the other player's name (03b)
        KeyLobbyName,       // NBR's player info: the other player (04c, 20)
        KeyVsLeft,          // NBR's VS intro: "---" until it plays (06)
        KeyVsRight,
        KeyTitle,           // NBR's title: "Single Battle"
        KeyQuestion,        // NBR's message: "Who decides the rules?", "Would you like to keep playing?" (14)
        KeyOption0,         // NBR's buttons: "Play with the same rules" (14)
        KeyOption1,         //                "Play with different rules"
        KeyCant,            // "Can't participate" over the same-rules button (15)
        KeyCursor,          // the NBR buttons' cursor (14)
        KeyPartnerRank,     // the partner's Plaza rank (pane not known yet, see below)
        BattleKeyCount
    };
    // The NBR buttons' cursor: Common_Cursor_L, its height level with the selected button's text
    // (gate 18 Dec: y -63 with "Let the battle begin!" selected, its text at -63).
    static const char *const NbrCursorPane = "@Common_Cursor_L";
    // The buttons' texts sit in Main under the button ("in Main < ButtonS_00" in the dumps).
    // ButtonS_02's "Can't participate" is laid out in 14 too, under the lobby menu's group whose
    // visible bit is off (18 Dec): the pane watch checks every pane up the chain.
    // TODO(device): the pane that shows the partner's Festival Plaza rank (04 / 05 "Rank 22"). Not
    // in the 17 Dec text dumps. The likeliest place to look is the NBR lobby's player info
    // (PlayerInfoSimpl(e) > PlayerSimple_00, whose TextBox_00 is the partner's name): dump its
    // other text panes with the partner in the lobby. Put the pane (and its parent) here; until
    // then no pane matches, OnlinePartnerRank() stays empty and the plates show no rank line.
    static const char *const PartnerRankPane = "TODO_PartnerRankPane";
    static const PaneKey BattleKeys[BattleKeyCount] = {
        { "TextBox_00", "Parts_00", nullptr },
        { "TextBox_00", "PlayerSimple_00", nullptr },
        { "TextPlayerName_00", "VS", nullptr },
        { "TextPlayerName_01", "VS", nullptr },
        { "TextOneLine", "TitleOneLine", nullptr },
        { "TextBox_2", "Null_Pos", nullptr },
        { "TextBox_00", "Main", "ButtonS_00" },
        { "TextBox_00", "Main", "ButtonS_01" },
        { "TextBox_00", "Main", "ButtonS_02" },
        { NbrCursorPane, nullptr, nullptr },
        { PartnerRankPane, nullptr, nullptr },
    };

    // ------------------------------------------------------------------------------------------
    // The game's own prompts in a link flow (OnlineFlow.cpp, gate 18 Dec): no mockup, so the
    // house pattern: 03's steps card for a message or a yes / no, 04's choice plates stacked for
    // a longer list (the Plaza menus, the guest list, NBR's buttons), the chips under it.
    // ------------------------------------------------------------------------------------------

    void CaptureNativeChoiceHits(std::vector<UI::Rect> *sink) { s_choiceSink = sink; }

    void DrawOnlineNativeCard(UI::Canvas &canvas, const OnlineNativeCardView &view)
    {
        const int n = (int)view.choices.size();
        if (n == 0 || (n <= 2 && view.body.empty()))
        {
            if (n > 0)
            {
                D::Shade(canvas, 0.85f);    // with ChoiceModal's own .55: about .93
                ChoiceModal(canvas, view.title, std::string(), std::string(), view.choices, view.cursor);
                return;
            }
            // A notice or a message: the steps card, the text as a paragraph, A OK if it waits.
            D::Shade(canvas, 1.f);
            const float x = 500.f, y = 297.f, W = 920.f, H = 426.f, inner = W - 96.f;
            Slice(canvas, "card_steps3_920x426", x, y);
            float top = y + 50.f;
            if (!view.title.empty())
            {
                Txt(canvas, view.title, x + 48.f, top, D::Title(40.f), 1.f, D::Anchor::Top, D::Align::Left, inner);
                top += 70.f;
            }
            const bool longText = view.body.size() > 90;
            Paragraph(canvas, view.body, x + 48.f, top, inner, O2(Plain(longText ? 28.f : 34.f)), 1.f, D::Align::Left,
                      view.title.empty() ? (longText ? 7 : 5) : (longText ? 5 : 4));
            if (view.yesNoChips)
            {
                // A question whose buttons weren't read ("Would you like to quit playing in
                // Festival Plaza?"): the game's A is Yes and B No; "OK" would have read as harmless.
                const T::Button buttons[2] = { T::Button::A, T::Button::B };
                const std::string labels[2] = { TR("online.yes", "Yes", "Online screens: A prompt on a question card. Max 10"),
                                                TR("online.no", "No", "Online screens: B prompt on a question card. Max 10") };
                ChipRow(canvas, x + W / 2.f, y + H + 26.f, buttons, labels, 2);
            }
            else if (view.emptyList)
            {
                const T::Button buttons[1] = { T::Button::B };
                const std::string labels[1] = { TR("online.back", "Back", "Online screens: B prompt. Max 14") };
                ChipRow(canvas, x + W / 2.f, y + H + 26.f, buttons, labels, 1);
            }
            else if (view.okChip)
            {
                const T::Button buttons[1] = { T::Button::A };
                const std::string labels[1] = { TR("online.ok", "OK", "Online screens: A prompt on a yes/no card. Max 10") };
                ChipRow(canvas, x + W / 2.f, y + H + 26.f, buttons, labels, 1);
            }
            return;
        }

        // A list: the heading, then 640 x 80 plates 96 apart (gold = the cursor), A / B under it.
        D::Shade(canvas, 1.f);
        const float step = 96.f, plates = n * step - 16.f;
        const float head = view.title.empty() ? 0.f : (view.body.empty() ? 96.f : 150.f);
        float y = std::max(48.f, (1080.f - (head + plates + 26.f + 46.f)) / 2.f);
        const float px = (1920.f - 640.f) / 2.f;
        if (!view.title.empty())
        {
            Txt(canvas, view.title, 960.f, y, D::Title(44.f), 1.f, D::Anchor::Top, D::Align::Center, 1400.f);
            if (!view.body.empty())
                Paragraph(canvas, view.body, 960.f, y + 64.f, 1400.f, D::Sub(24.f), 1.f, D::Align::Center, 2);
            y += head;
        }
        for (int i = 0; i < n; i++, y += step)
        {
            const bool sel = i == view.cursor;
            Slice(canvas, sel ? "choice_gold_640x80" : "choice_grey_640x80", px, y);
            AddChoiceHit(px, y, 640.f, 80.f);
            Txt(canvas, view.choices[i], px + 320.f, y + 40.f, sel ? D::OnGoldText(32.f) : D::Plate(32.f), 1.f,
                D::Anchor::Mid, D::Align::Center, 560.f);
        }
        const T::Button buttons[2] = { T::Button::A, T::Button::B };
        const std::string labels[2] = { TR("online.choose", "Choose", "Online screens: A prompt. Max 14"),
                                        TR("online.back", "Back", "Online screens: B prompt. Max 14") };
        ChipRow(canvas, 960.f, y + 10.f, buttons, labels, view.backChip ? 2 : 1);
    }

    enum class BattleScreen : u8 { None, Rules, Team, Ready, Again };

    static Mutex s_lock;
    static bool s_dirty = false;
    static UI::SplitLayer s_layer;     // two half-height layers: no host scrim (UI/SplitLayer.hpp)
    static BattleScreen s_screenNow = BattleScreen::None, s_screenDraw = BattleScreen::None;
    static OnlineRulesView s_rulesNow, s_rulesDraw;
    static OnlineTeamView s_teamNow, s_teamDraw;
    static OnlineReadyView s_readyNow, s_readyDraw;
    static OnlineAgainView s_againNow, s_againDraw;
    static std::string s_partner;           // under s_lock
    static std::string s_partnerRank;       // under s_lock: "22", empty unknown
    // This link's battles: the score on 14, and the last reading of how many Pokémon
    // each side still had (-1: none yet) while a link battle runs.
    static LinkSeries s_series;
    static int s_mineLeft = -1, s_theirsLeft = -1;
    static u32 s_battleReadAt = 0;
    static std::string s_preview;           // plugin thread
    static std::string s_previewDrawn;
    static bool s_plaza = false;
    static u32 s_frames = 0, s_plazaCheckAt = 0;
    static std::string s_lastScene;
    // This link flow: the rules this player picked, whether the pick screen and a battle came.
    static bool s_haveRules = false, s_pickSeen = false, s_battleSeen = false;
    // 14's two options as first seen after a battle: once NBR shows other ones ("Decide myself"
    // after "different rules"), 14 is over and the prompt layer's list takes those.
    static std::string s_againFirst;
    static bool s_againOver = false;
    static u32 s_battleAt = 0;          // s_frames when this link's Battle scene came
    static constexpr u32 ReadyFrames = 150;     // 06 over the VS intro (~5 s at 30 fps)
    static RegulationView s_rules;
    static int s_pickCount = 0;

    std::string OnlinePartner(void)
    {
        s_lock.Lock();
        const std::string name = s_partner;
        s_lock.Unlock();
        return name;
    }

    void OnlineSetPartner(const std::string &name)
    {
        if (!RealName(name)) return;
        s_lock.Lock();
        if (name != s_partner) s_partnerRank.clear();    // a rank read for someone else
        s_partner = name;
        s_lock.Unlock();
    }

    std::string OnlinePartnerRank(void)
    {
        s_lock.Lock();
        const std::string rank = s_partnerRank;
        s_lock.Unlock();
        return rank;
    }

    // Both sides' Pokémon with HP left, from the battle as Battle.cpp reads it (the side panels'
    // read): this console's clients 0 and 2, the partner's 1 and 3. False if it didn't read.
    static bool CountLeft(u32 sceneManager, int &mine, int &theirs)
    {
        const BattleState state = ReadBattle(sceneManager);
        if (!state.valid || !state.link) return false;
        mine = theirs = 0;
        int seen[2] = { 0, 0 };
        for (u32 c = 0; c < 4; c++)
            for (u32 i = 0; i < state.partyCount[c] && i < 6; i++)
            {
                const BattleMon &m = state.clients[c][i];
                if (m.species == 0 || m.maxHp == 0) continue;
                seen[c & 1]++;
                if (m.hp > 0) (c & 1 ? theirs : mine)++;
            }
        return seen[0] > 0 && seen[1] > 0;
    }

    bool OnlineInPlaza(void) { return s_plaza; }
    const std::string &OnlinePreview(void) { return s_preview; }

    bool OnlineLastRules(RegulationView &out)
    {
        if (!s_haveRules) return false;
        out = s_rules;
        return true;
    }

    static std::string Nick(const Pk7 &mon)
    {
        std::string out;
        for (int i = 0; i < 12 && mon.nickname[i] != 0; i++)
        {
            const u16 c = mon.nickname[i];
            if (c < 0x80) out += (char)c;
            else if (c < 0x800) { out += (char)(0xC0 | (c >> 6)); out += (char)(0x80 | (c & 0x3F)); }
            else { out += (char)(0xE0 | (c >> 12)); out += (char)(0x80 | ((c >> 6) & 0x3F)); out += (char)(0x80 | (c & 0x3F)); }
        }
        return out.empty() ? SpeciesName(mon.species) : out;
    }

    static OnlineMon MonFrom(const Pk7 &m)
    {
        OnlineMon out;
        out.name = m.isEgg ? std::string(TR("mon.egg", "Egg", "Name shown for an Egg. Max 10")) : Nick(m);
        out.level = m.level;
        out.gender = m.gender;
        out.shiny = m.shiny;
        out.egg = m.isEgg;
        u8 types[2] = { 0, 0xFF };
        if (!m.isEgg && SpeciesTypes(m.species, m.altForm, types)) out.type = types[0];
        out.icon = UI::Icons::Index(m.species, m.altForm, m.gender < 2 ? m.gender : 0, m.isEgg);
        return out;
    }

    static void LoadIcons(OnlineMon *mons, int count)
    {
        u16 wanted[6] = {};
        bool ready[6] = {};
        for (int i = 0; i < count && i < 6; i++) wanted[i] = mons[i].icon;
        std::vector<std::string> ignored;
        UI::Icons::LoadAndCheck(wanted, ready, 6, ignored);
        for (int i = 0; i < count && i < 6; i++) mons[i].iconReady = ready[i];
    }

    static std::string Watched(unsigned key)
    {
        std::string text;
        PaneWatchText(0, key, text);
        return RealName(text) ? text : std::string();
    }

    // --- Sample data for `online preview` (the mockups' Kai, data.js) ---
    static OnlineMon Sample(const char *name, u16 species, int level, u8 type, u8 gender)
    {
        OnlineMon m;
        m.name = name;
        m.level = level;
        m.type = type;
        m.gender = gender;
        m.icon = UI::Icons::Index(species, 0, gender < 2 ? gender : 0, false);
        return m;
    }
    static void SampleTeam(OnlineMon team[6])
    {
        team[0] = Sample("Hoxogun", 723, 20, 11, 0);
        team[1] = Sample("Torracat", 726, 19, 9, 1);
        team[2] = Sample("Brionne", 729, 18, 10, 1);
        team[3] = Sample("Charjabug", 737, 18, 6, 0);
        team[4] = Sample("Noibat", 714, 16, 2, 1);
        team[5] = Sample("Yungoos", 734, 15, 0, 0);
        LoadIcons(team, 6);
    }
    static RegulationView SampleRules(void)
    {
        RegulationView v;
        v.type = "Single Battle";
        v.rule = "Normal Rules";
        const char *heads[5] = { "No. of Pok\xC3\xA9mon:", "Pok\xC3\xA9mon level:", "Special Pok\xC3\xA9mon:", "Same Pok\xC3\xA9mon:", "Same items:" };
        const char *values[5] = { "3 to 6", "Set all to Lv. 50", "Permitted", "Not permitted", "Not permitted" };
        for (int i = 0; i < 5; i++) { v.heads[i] = heads[i]; v.contents[i] = values[i]; }
        v.description = "All Pok\xC3\xA9mon will be set to Lv. 50.";
        const char *rows[3] = { "Normal Rules", "Flat Rules", "No Restrictions" };
        for (int i = 0; i < 3; i++) { v.rowTop[i] = "Single Battle"; v.rowMain[i] = rows[i]; }
        v.rows = 3;
        v.cursor = 0;
        return v;
    }

    // --- Alola Edge / Honeycomb (OnlineBattleStyled.cpp) ---

    static LinkTimes s_times;                        // under s_lock
    static std::vector<T::PromptHit> s_hints;        // the button hints as drawn
    static volatile bool s_takesTaps = false;

    static LinkTimes::Shown SeenNow(BattleScreen screen)
    {
        LinkTimes::Shown s;
        s.page = (int)screen;
        if (screen == BattleScreen::Rules) { s.cursor = s_rulesNow.v.cursor; s.window = !s_rulesNow.choices.empty(); s.choice = s_rulesNow.choice; }
        else if (screen == BattleScreen::Team)
        {
            const bool menu = !s_teamNow.v.menuMessage.empty();
            s.cursor = s_teamNow.v.cursor;
            s.window = menu || !s_teamNow.ask1.empty();
            s.choice = menu ? s_teamNow.v.menuCursor : s_teamNow.choice;
        }
        else if (screen == BattleScreen::Again) { s.cursor = s_againNow.cursor; s.window = !s_againNow.cancelQuestion.empty(); s.choice = s_againNow.cancelCursor; }
        return s;
    }

    // What the player is asked: the screen, and the window over it. Under s_lock.
    static u32 QuestionNow(void)
    {
        u32 key = 1 + (u32)s_screenDraw;
        const std::vector<std::string> *choices = nullptr;
        if (s_screenDraw == BattleScreen::Rules) { key = TapGuard::Of(s_rulesDraw.ask, key); choices = &s_rulesDraw.choices; }
        if (s_screenDraw == BattleScreen::Team) { key = TapGuard::Of(s_teamDraw.v.menuMessage + s_teamDraw.ask1, key); choices = s_teamDraw.v.menu.empty() ? &s_teamDraw.choices : &s_teamDraw.v.menu; }
        if (s_screenDraw == BattleScreen::Again) { key = TapGuard::Of(s_againDraw.cancelQuestion, key); choices = &s_againDraw.cancelChoices; }
        if (choices != nullptr) for (const std::string &c : *choices) key = TapGuard::Of(c, key);
        return key;
    }

    static constexpr u32 TouchOwner = 1u << 20;     // CursorHideTouch (PortraitPhoto has 1 << 19)

    // Taps on the button hints (phones, Mac), only in the new looks: as if the button were pressed. The game does the rest.
    static void Taps(void)
    {
        static PromptTaps s_taps;
        static bool s_confirm = false;
        static u32 s_free = 0;          // frames the game's own touch screen stays open for the tap on its Confirm
        s_lock.Lock();
        const std::vector<T::PromptHit> hits = s_screenDraw != BattleScreen::None && Screens::PlazaIsStyled() ? s_hints : std::vector<T::PromptHit>();
        const u32 question = QuestionNow();
        s_lock.Unlock();
        if (s_free > 0) s_free--;
        const bool takes = !hits.empty() && s_free == 0 && GetPanelMode() == PanelMode::Off && !OnlinePlazaShown() && UI::Record::HostTapsOnPicture();
        s_takesTaps = takes;
        CursorHideTouch(TouchOwner, takes);
        u32 tx = 0, ty = 0;
        const bool touching = CaptureRealTouch(tx, ty);
        float x = 0.f, y = 0.f;
        if (touching) TouchToLayer(tx, ty, x, y);
        T::Button b;
        const bool tapped = s_taps.Step(takes, touching, x, y, hits, question, (u32)osGetTime(), b);
        if (!takes || s_screenNow != BattleScreen::Team) s_confirm = false;
        if (s_confirm && !touching)
        {
            // Once the finger is off, or the game would see it held on its own button.
            s_confirm = false;
            s_free = 20;
            CursorHideTouch(TouchOwner, false);
            OnlineFlowConfirmTeam();
            return;
        }
        if (!tapped) return;
        if (b == T::Button::Start) { s_confirm = true; return; }
        // A again before the game's question can be read would answer it: the guard only knows what is up already.
        static u32 s_lastA = 0;
        if (b == T::Button::A)
        {
            if ((u32)osGetTime() - s_lastA < TapGuard::FreshMs) return;
            s_lastA = (u32)osGetTime();
        }
        const u32 key = b == T::Button::A ? (u32)Key::A : b == T::Button::B ? (u32)Key::B : b == T::Button::Y ? (u32)Key::Y : 0u;
        if (key != 0) ButtonsPress(key, 3);
    }

    static void Publish(BattleScreen screen)
    {
        bool changed = screen != s_screenNow;
        s_lock.Lock();
        s_times.See(SeenNow(screen), (u32)osGetTime());
        s_screenNow = screen;
        switch (screen)
        {
        case BattleScreen::Rules: changed = changed || !(s_rulesDraw == s_rulesNow); s_rulesDraw = s_rulesNow; break;
        case BattleScreen::Team: changed = changed || !(s_teamDraw == s_teamNow); s_teamDraw = s_teamNow; break;
        case BattleScreen::Ready: changed = changed || !(s_readyDraw == s_readyNow); s_readyDraw = s_readyNow; break;
        case BattleScreen::Again: changed = changed || !(s_againDraw == s_againNow); s_againDraw = s_againNow; break;
        default: break;
        }
        if (changed || s_previewDrawn != s_preview)
        {
            s_screenDraw = screen;
            s_previewDrawn = s_preview;
            s_dirty = true;
        }
        if (screen == BattleScreen::None) s_hints.clear();
        s_lock.Unlock();
        Taps();
    }

    static bool UpdatePreview(void)
    {
        const std::string &p = s_preview;
        if (p == "rules")
        {
            s_rulesNow = OnlineRulesView();
            s_rulesNow.v = SampleRules();
            s_rulesNow.partner = "Kai";
            s_rulesNow.partnerRank = "22";
            SampleTeam(s_rulesNow.team);
            s_rulesNow.teamCount = 6;
            Publish(BattleScreen::Rules);
            return true;
        }
        if (p == "team")
        {
            s_teamNow = OnlineTeamView();
            SampleTeam(s_teamNow.mons);
            // The mockup's tiles in the game's columns: 0-2 left, 3-5 right; picked 1st, 2nd, 3rd.
            const char *labels[6] = { "1st", "2nd", "", "3rd", "", "" };
            for (int i = 0; i < 6; i++)
            {
                s_teamNow.v.tiles[i].shown = true;
                s_teamNow.v.tiles[i].name = s_teamNow.mons[i].name;
                s_teamNow.v.tiles[i].level = std::to_string(s_teamNow.mons[i].level);
                s_teamNow.v.tiles[i].label = labels[i];
            }
            s_teamNow.v.count = 6;
            s_teamNow.v.cursor = 3;
            s_teamNow.v.picked = "3 / 6";
            s_teamNow.v.confirmReady = true;
            s_teamNow.partner = "Kai";
            s_teamNow.partnerRank = "22";
            s_teamNow.ruleType = "Single Battle";
            s_teamNow.ruleName = "Normal Rules";
            s_teamNow.ruleChips[0] = "Lv. 50";
            s_teamNow.ruleChips[1] = "3 to 6 Pok\xC3\xA9mon";
            s_teamNow.allowed = "3 to 6";
            Publish(BattleScreen::Team);
            return true;
        }
        if (p == "ready")
        {
            s_readyNow = OnlineReadyView();
            s_readyNow.left = "Elio";
            s_readyNow.right = "Kai";
            s_readyNow.rules = "Single Battle \xC2\xB7 Normal Rules";
            s_readyNow.count = 3;
            s_readyNow.level = 50;
            Publish(BattleScreen::Ready);
            return true;
        }
        if (p == "again" || p == "cant" || p == "cancel" || p == "againlost" || p == "againtied")
        {
            s_againNow = OnlineAgainView();
            s_againNow.options[0] = "Play with the same rules";
            s_againNow.options[1] = "Play with different rules";
            s_againNow.partner = "Kai";
            s_againNow.rules = "Single Battle \xC2\xB7 Normal Rules";
            s_againNow.cant = p == "cant";
            // The mockup's "you won 3–1"; againlost: "you lost 2–3", againtied: "tied 2–2".
            s_againNow.series.Reset("Kai");
            for (LinkResult r : { LinkResult::Won, LinkResult::Lost, LinkResult::Won, LinkResult::Won }) s_againNow.series.Add(r);
            if (p == "againlost")
            {
                s_againNow.series.Reset("Kai");
                for (LinkResult r : { LinkResult::Lost, LinkResult::Won, LinkResult::Lost, LinkResult::Won, LinkResult::Lost }) s_againNow.series.Add(r);
            }
            else if (p == "againtied")
            {
                s_againNow.series.Reset("Kai");
                for (LinkResult r : { LinkResult::Won, LinkResult::Lost, LinkResult::Lost, LinkResult::Won }) s_againNow.series.Add(r);
            }
            s_againNow.cursor = p == "cant" ? 1 : 0;
            if (p == "cancel")
            {
                s_againNow.cancelQuestion = "Would you like to cancel the battle?";
                s_againNow.cancelChoices = { "Yes", "No" };
                s_againNow.cancelCursor = 0;
            }
            Publish(BattleScreen::Again);
            return true;
        }
        return false;
    }

    static void UpdatePlaza(const std::string &scene, u32 sceneManager)
    {
        // The Plaza is the field with JoinFestaSubScreen loaded; checked twice a second while on the
        // field (16 pointer reads), kept through the scenes it opens (NBR, Box, P2PTrade, Battle...).
        if (scene == "FieldRo" && (s_frames - s_plazaCheckAt >= 30 || scene != s_lastScene))
        {
            s_plazaCheckAt = s_frames;
            s_plaza = FestivalPlazaDetected(sceneManager, scene);
        }
        else if (scene == "TitleMenu" || scene == "Title")
            s_plaza = false;
    }

    bool OnlineBattleUpdate(const std::string &scene, u32 sceneManager, bool link, const Pk7 *team, int teamCount)
    {
        s_frames++;
        UpdatePlaza(scene, sceneManager);
        const bool sceneChanged = scene != s_lastScene;
        if (sceneChanged)
        {
            // A link battle ended: its winner from the last reading (Unknown makes the
            // series' score unknown, never a guess).
            if (s_lastScene == "Battle" && link)
            {
                const std::string who = OnlinePartner();
                if (s_series.partner != who) s_series.Reset(who);
                s_series.Add(JudgeLinkBattle(s_mineLeft, s_theirsLeft));
            }
            if (scene == "Battle") { s_mineLeft = s_theirsLeft = -1; s_battleReadAt = s_frames; }
            if (scene == "FieldRo" && !link)
            {
                s_haveRules = s_pickSeen = s_battleSeen = false;
                s_pickCount = 0;
                s_series.Reset();
            }
            if (scene == "Battle" && link && !s_battleSeen) { s_battleSeen = true; s_battleAt = s_frames; s_againFirst.clear(); s_againOver = false; }
            if (scene == "main:006481A0" && link) { s_pickSeen = true; s_battleSeen = false; }
            if (scene == "RegulationSelect" && link) { s_pickSeen = s_battleSeen = false; }
            s_lastScene = scene;
        }

        if (!s_preview.empty() && UpdatePreview())
            return OnlineBattleShown();

        // A link battle: how many Pokémon each side has left, twice a second. The
        // battle's end messages run for seconds after the last faint, so the last reading is it.
        if (link && scene == "Battle" && s_frames - s_battleReadAt >= 30)
        {
            s_battleReadAt = s_frames;
            int mine = 0, theirs = 0;
            if (CountLeft(sceneManager, mine, theirs)) { s_mineLeft = mine; s_theirsLeft = theirs; }
        }

        // The pane watch costs a few compares per pane: only in the Plaza or a link flow.
        SetPaneWatch(0, BattleKeys, s_plaza || link ? (unsigned)BattleKeyCount : 0u);
        if (!(s_plaza || link) || !UI::Record::HostActive())
        {
            Publish(BattleScreen::None);
            return false;
        }

        // The other player's name: the connection layout's (with its message up) or NBR's.
        {
            std::string message, name = Watched(KeyLobbyName);
            if (name.empty() && PaneWatchText(0, KeyQuestion, message) && RealName(message)) name = Watched(KeyInviteName);
            if (!name.empty() && name != OnlinePartner()) OnlineSetPartner(name);
        }
        const std::string partner = OnlinePartner();
        // The partner's rank, when a pane shows it (KeyPartnerRank; see PartnerRankPane).
        {
            std::string text;
            const std::string rank = PaneWatchText(0, KeyPartnerRank, text) ? ParsePlazaRank(text) : std::string();
            if (!rank.empty())
            {
                s_lock.Lock();
                s_partnerRank = rank;
                s_lock.Unlock();
            }
        }
        const std::string partnerRank = OnlinePartnerRank();

        BattleScreen screen = BattleScreen::None;
        if (link && scene == "RegulationSelect")
        {
            OnlineRulesView now;
            if (RegulationSelectRead(now.v))
            {
                if (FieldChoices(now.choices, now.choice) && now.choices.empty()) now.choice = -1;
                std::string q1, q2;
                if (!now.choices.empty() && TeamSelectQuestion(q1, q2)) now.ask = q2.empty() ? q1 : q1 + " " + q2;
                now.partner = partner;
                now.partnerRank = partnerRank;
                // The party, re-read when the screen opens and twice a second (levels don't move here).
                static u32 readAt = 0;
                static OnlineMon partyMons[6];
                static int partyCount = 0;
                if (sceneChanged || s_frames - readAt >= 30)
                {
                    readAt = s_frames;
                    const PartyState party = ReadParty(sceneManager);
                    partyCount = 0;
                    for (int i = 0; party.valid && i < party.count && i < 6; i++)
                        if (party.slots[i].mon.species != 0) partyMons[partyCount++] = MonFrom(party.slots[i].mon);
                    LoadIcons(partyMons, partyCount);
                }
                for (int i = 0; i < partyCount; i++) now.team[i] = partyMons[i];
                now.teamCount = partyCount;
                s_rulesNow = now;
                // Kept for 05 / 06 / 14: the rules this player is on when the picker closes.
                s_rules = now.v;
                s_haveRules = true;
                screen = BattleScreen::Rules;
            }
        }
        else if (link && scene == "main:006481A0")
        {
            OnlineTeamView now;
            if (PickScreenRead(now.v))
            {
                for (int i = 0; i < 6; i++)
                {
                    if (!now.v.tiles[i].shown) continue;
                    // The tile's nickname names the Pokémon: the battle team first, then the party.
                    bool found = false;
                    for (int k = 0; k < teamCount && !found; k++)
                        if (Nick(team[k]) == now.v.tiles[i].name) { now.mons[i] = MonFrom(team[k]); found = true; }
                    if (!found)
                    {
                        const PartyState party = ReadParty(sceneManager);
                        for (int k = 0; party.valid && k < party.count && !found; k++)
                            if (Nick(party.slots[k].mon) == now.v.tiles[i].name) { now.mons[i] = MonFrom(party.slots[k].mon); found = true; }
                    }
                }
                LoadIcons(now.mons, 6);
                if (TeamSelectQuestion(now.ask1, now.ask2) && !(ButtonChoices(now.choices, now.choice) && !now.choices.empty()))
                {
                    now.choices.clear();
                    now.choice = -1;
                }
                now.partner = partner;
                now.partnerRank = partnerRank;
                if (s_haveRules)
                {
                    now.ruleType = s_rules.type;
                    now.ruleName = s_rules.rule;
                    now.ruleChips[0] = s_rules.contents[1];
                    now.allowed = s_rules.contents[0];
                    if (!s_rules.contents[0].empty())
                        now.ruleChips[1] = Lang::Fill(TR("online.team.count", "{count} Pok\xC3\xA9mon", "05 team: rules chip, like '3 to 6 Pokémon'. Max 20"),
                                                      { { "count", s_rules.contents[0] } });
                }
                else
                {
                    // The player who didn't pick the rules: NBR's top screen had them (gate 18 Dec).
                    OnlineNativeText native;
                    OnlineNativeRead(native);
                    now.ruleType = !native.lobbyType.empty() ? native.lobbyType : Watched(KeyTitle);
                    now.ruleName = native.lobbyRule;
                    now.ruleChips[0] = native.lobbyLevel;
                    now.allowed = native.lobbyCount;
                    if (!native.lobbyCount.empty())
                        now.ruleChips[1] = Lang::Fill(TR("online.team.count", "{count} Pok\xC3\xA9mon", "05 team: rules chip, like '3 to 6 Pokémon'. Max 20"),
                                                      { { "count", native.lobbyCount } });
                    // Levels as the rules set them (the picker's player gets this from 04).
                    const LinkLevelRule rule = ParseLevelRule(native.lobbyLevel);
                    for (int i = 0; i < 6; i++)
                        if (now.mons[i].level > 0) now.mons[i].level = LinkBattleLevel(now.mons[i].level, rule);
                }
                {
                    OnlineNativeText native;
                    if (OnlineNativeRead(native)) now.timeLeft = native.pickTime;
                }
                s_pickCount = 0;
                for (int i = 0; i < 6; i++)
                    if (now.v.tiles[i].shown && !now.v.tiles[i].label.empty()) s_pickCount++;
                s_teamNow = now;
                screen = BattleScreen::Team;
            }
        }
        else if (link && s_pickSeen && (!s_battleSeen || (scene == "Battle" && s_frames - s_battleAt < ReadyFrames)))
        {
            // 06 over the game's VS intro, which plays in the Battle scene's first seconds (gate
            // 18 Dec: NBR's VS names stay "---" and its layout is gone by then): this player,
            // then the partner, from the pick screen until the battle itself starts.
            std::string left = Watched(KeyVsLeft), right = Watched(KeyVsRight);
            if (left.empty()) left = TR("online.you", "You", "Online screens: this player's plate. Max 10");
            if (right.empty()) right = PartnerName(partner);
            if (scene == "Battle" || scene.empty() || scene == "(none)")
            {
                OnlineReadyView now;
                now.left = left;
                now.right = right;
                now.rules = s_haveRules ? s_rules.type + " \xC2\xB7 " + s_rules.rule : Watched(KeyTitle);
                now.count = s_pickCount;
                now.level = s_haveRules ? ParseLevelRule(s_rules.contents[1]).cap : 0;
                s_readyNow = now;
                screen = BattleScreen::Ready;
            }
        }
        else if (link && s_battleSeen && scene == "NBR")
        {
            // 14 / 15 / 16 after the battle.
            OnlineAgainView now;
            std::string question, cursorText;
            float y0 = 0, y1 = 0, cy = 0;
            const bool q = PaneWatchText(0, KeyQuestion, question) && RealName(question);
            const bool o0 = PaneWatchText(0, KeyOption0, now.options[0], &y0) && RealName(now.options[0]);
            const bool o1 = PaneWatchText(0, KeyOption1, now.options[1], &y1) && RealName(now.options[1]);
            const bool cursor = PaneWatchText(0, KeyCursor, cursorText, &cy);
            std::string cant;
            now.cant = PaneWatchText(0, KeyCant, cant) && RealName(cant);
            // No cursor drawn yet (the game shows it on the first D-pad press): the first option,
            // where the game's selection starts.
            now.cursor = cursor ? (std::fabs(cy - y0) <= std::fabs(cy - y1) ? 0 : 1) : 0;
            now.partner = partner;
            if (s_haveRules) now.rules = s_rules.type + " \xC2\xB7 " + s_rules.rule;
            if (s_series.partner == partner) now.series = s_series;
            std::vector<std::string> choices;
            int choice = -1;
            if (q && FieldChoices(choices, choice) && choices.size() == 2)
            {
                now.cancelQuestion = question;
                now.cancelChoices = choices;
                now.cancelCursor = choice;
            }
            else if (q)
                now.question = question;
            if (o0 && o1)
            {
                const std::string pair = now.options[0] + "\n" + now.options[1];
                if (s_againFirst.empty()) s_againFirst = pair;
                else if (pair != s_againFirst) s_againOver = true;
            }
            // Only with both options and a known cursor (or the Yes / No card, which has its own).
            if (o0 && o1 && !s_againOver && (now.cursor >= 0 || !now.cancelQuestion.empty()))
            {
                s_againNow = now;
                screen = BattleScreen::Again;
            }
        }
        Publish(screen);
        return screen != BattleScreen::None;     // BattleTree.cpp keeps the panel off while true
    }

    bool OnlineBattleShown(void) { return s_screenNow != BattleScreen::None; }
    bool OnlineBattleTakesTaps(void) { return s_takesTaps; }
    bool OnlineTeamPickShown(void) { return s_screenNow == BattleScreen::Team; }
    bool OnlineNbrCursorY(float &y)
    {
        std::string ignored;
        return PaneWatchText(0, KeyCursor, ignored, &y);
    }

    bool OnlineBattleOnScreen(const Screen &screen)
    {
        if (!screen.IsTop) return false;
        if (!UI::Record::HostActive())
        {
            s_layer.Hide();
            return false;
        }
        if (!s_lock.TryLock())
        {
            if (s_screenDraw == BattleScreen::None)
                s_layer.Hide();
            else
            {
                const UI::Surface fb = SurfaceFromScreen(screen);
                s_layer.wide = true;    // the 1080p design grid across the whole picture (UI/Design)
                const bool styled = Screens::PlazaIsStyled(), honey = Screens::PlazaIsHoney();
                const Screens::LinkClock clock = styled ? s_times.Clock((u32)osGetTime()) : Screens::LinkClock();
                const bool again = s_times.Again(styled, clock);
                s_layer.Present(fb, s_dirty || again, 0, [&](UI::Canvas &canvas, int half)
                {
                    if (styled)
                    {
                        // Both halves lay out the whole page: the hints are taken down once.
                        std::vector<T::PromptHit> hits;
                        T::CapturePrompts(&hits);
                        switch (s_screenDraw)
                        {
                        case BattleScreen::Rules: Screens::DrawRulesStyled(canvas, s_rulesDraw, kRulesYInfo, honey, clock); break;
                        case BattleScreen::Team: Screens::DrawTeamStyled(canvas, s_teamDraw, honey, clock); break;
                        case BattleScreen::Ready: Screens::DrawReadyStyled(canvas, s_readyDraw, honey, clock); break;
                        case BattleScreen::Again: Screens::DrawAgainStyled(canvas, s_againDraw, honey, clock); break;
                        default: break;
                        }
                        T::CapturePrompts(nullptr);
                        if (half == 0) s_hints = hits;
                        return;
                    }
                    switch (s_screenDraw)
                    {
                    case BattleScreen::Rules: DrawOnlineRules(canvas, s_rulesDraw); break;
                    case BattleScreen::Team: DrawOnlineTeam(canvas, s_teamDraw); break;
                    case BattleScreen::Ready: DrawOnlineReady(canvas, s_readyDraw); break;
                    case BattleScreen::Again: DrawOnlineAgain(canvas, s_againDraw); break;
                    default: break;
                    }
                });
            }
            s_dirty = false;
            s_lock.Unlock();
        }
        return false;
    }

    // ------------------------------------------------------------------------------------------
    // Console
    // ------------------------------------------------------------------------------------------

    bool OnlineBattleTradeCommand(const std::string &line, std::string &out)
    {
        if (line.compare(0, 7, "online ") != 0 && line != "online") return false;
        const std::string args = line.size() > 7 ? line.substr(7) : std::string();
        if (args.compare(0, 8, "preview ") == 0)
        {
            const std::string what = args.substr(8);
            static const char *const battle[] = { "rules", "team", "ready", "again", "againlost", "againtied", "cant", "cancel", "tsel", "tselq" };
            static const char *const trade[] = { "tpick", "tbox", "offer", "tconfirm", "tsend", "tevo" };
            bool known = what == "off";
            for (const char *n : battle) known = known || what == n;
            for (const char *n : trade) known = known || what == n;
            if (!known)
            {
                out = "online: unknown preview '" + what + "' (rules|team|ready|again|againlost|againtied|cant|cancel|tsel|tselq|tpick|tbox|offer|tconfirm|tsend|tevo|off)";
                return true;
            }
            s_preview = what == "off" ? std::string() : what;
            if (s_preview.empty()) Publish(BattleScreen::None);
            UI::RequestAssets();
            out = "online: preview " + what + (UI::Record::HostActive() ? "" : " (needs the HD host: nothing draws on a bare 3DS)");
            return true;
        }
        if (args == "status" || args.empty())
        {
            static const char *const names[] = { "none", "rules", "team", "ready", "again" };
            char buf[200];
            std::snprintf(buf, sizeof(buf), "online: plaza %d, battle screen %s, rules %d, pick %d, battle %d, preview '%s', partner '%s'",
                          s_plaza ? 1 : 0, names[(int)s_screenNow], s_haveRules ? 1 : 0, s_pickSeen ? 1 : 0, s_battleSeen ? 1 : 0,
                          s_preview.c_str(), OnlinePartner().c_str());
            out = buf;
            // The partner's rank and this link's battles (left: the last battle reading).
            std::snprintf(buf, sizeof(buf), "\nonline: rank '%s', series %d-%d (last %s%s), left %d / %d",
                          OnlinePartnerRank().c_str(), s_series.wins, s_series.losses,
                          s_series.last == LinkResult::Won ? "won" : s_series.last == LinkResult::Lost ? "lost" : "unknown",
                          s_series.unsure ? ", unsure: no score shown" : "", s_mineLeft, s_theirsLeft);
            out += buf;
            out += "\n" + OnlineTradeStatus();
            return true;
        }
        out = "online: unknown command '" + args + "' (preview NAME|off, status)";
        return true;
    }
}
