#include "Screens/OnlinePlaza.hpp"
#include "Screens/OnlineTrade.hpp"
#include "Screens/OnlineBattle.hpp"
#include "Screens/OnlineFlow.hpp"
#include "Screens/OnlineCallsStyled.hpp"
#include "Screens/PlazaStyled.hpp"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

#include "Lang.hpp"
#include "LinkGuard.hpp"
#include "UI/Design.hpp"
#include "UI/Theme.hpp"

#ifdef __3DS__
#include <3ds.h>
#include <CTRPluginFramework.hpp>
#include "Buttons.hpp"
#include "InputCapture.hpp"
#include "Cursor.hpp"
#include "Panel.hpp"
#include "Screens/FestivalPlaza.hpp"
#include "UI/Device.hpp"
#include "UI/Layer.hpp"
#include "UI/Record.hpp"
#include "UI/SplitLayer.hpp"
#include "Widescreen.hpp"
#include "Screens/SubScreens.hpp"
#endif

// The online screens in style D, built to the design files' BUILD-SPEC.md (mockups 01 plaza,
// 02 invite, 03 wait, 17 ending, 12 error; online-d/index.html is the source of truth). Every
// number is the mockup's own 1080p design px, drawn with UI/Design: pre-rendered slices for the
// panels, plates, cards, avatars, ticks and buttons, CSS-exact Nunito text, and a few flat parts.
//
// TODO(motion, BUILD-SPEC §4): no entrances yet. Each element's kind and delay is noted where it
// is drawn ("r .12": 140 px from the right, 0.05 s + 0.12 s, 0.42 s outCubic, opacity 1.5 p);
// they go there once the host plays per-element entrances.
namespace OneScreen
{
    namespace Dz = UI::Design;
    namespace T = UI::Theme;
    using UI::Rect;
    using UI::Rgb;
    using UI::Color;
    using Dz::Style;
    static constexpr Dz::Anchor Top = Dz::Anchor::Top, Mid = Dz::Anchor::Mid, Baseline = Dz::Anchor::Baseline;
    static constexpr Dz::Align Left = Dz::Align::Left, Centre = Dz::Align::Center;

    // The first character of a name (UTF-8), for an avatar.
    static std::string Initial(const std::string &name)
    {
        if (name.empty()) return "?";
        const unsigned char c = (unsigned char)name[0];
        const size_t n = c < 0x80 ? 1 : c < 0xE0 ? 2 : c < 0xF0 ? 3 : 4;
        return name.substr(0, std::min(n, name.size()));
    }

    // "your partner" style fallbacks start lower case; a title starting with one gets a capital.
    static std::string Capital(std::string s)
    {
        if (!s.empty() && s[0] >= 'a' && s[0] <= 'z') s[0] = (char)(s[0] - 'a' + 'A');
        return s;
    }

    static std::string Partner(const std::string &name)
    {
        return name.empty() ? std::string(TR("online.partner", "your partner", "Stands in for the other player's name when "
                                             "it isn't known (\"Connecting to your partner\"). Max 16"))
                            : name;
    }

    std::string OnlineModeTitle(OnlineMode mode)
    {
        return mode == OnlineMode::Trade ? TR("online.link_trade", "Link Trade", "Online mode name. Max 16")
                                         : TR("online.link_battle", "Link Battle", "Online mode name. Max 16");
    }

    // ===================================================================================
    // Local parts (what UI/Design doesn't have)
    // ===================================================================================

    // Opacity, for the screen drawn again behind a modal (§3 "dim"). Each element is faded on its
    // own (the host has no group opacity), so overlaps inside one element come out a bit denser.
    static u8 A8(float a) { return (u8)std::lround(std::max(0.f, std::min(1.f, a)) * 255.f); }
    static Color Fade(Color c, float a) { c.a = (u8)std::lround(c.a * std::max(0.f, std::min(1.f, a))); return c; }
    static Style Fade(Style s, float a)
    {
        s.colour = Fade(s.colour, a);
        s.outlineColour = Fade(s.outlineColour, a);
        return s;
    }
    static void Slice(UI::Canvas &c, const char *id, float x, float y, float a = 1.f) { Dz::DrawSlice(c, id, x, y, A8(a)); }
    static void Hit(float x, float y, float w, float h, T::Button b) { T::AddPromptHit(Dz::HitRect(x, y, w, h), b); }

    static Style TextStyle(float size, Color colour, Dz::Outline outline, u16 weight = 1000)
    {
        Style s;
        s.size = size;
        s.colour = colour;
        s.outline = outline;
        s.weight = weight;
        return s;
    }
    // avatar_*: the letter is live text, S = 0.48 x the disc, white, no outline, centred.
    static void AvatarLetter(UI::Canvas &c, const std::string &name, float x, float y, float size, float a = 1.f)
    {
        Dz::DrawText(c, Initial(name), x + size / 2.f, y + size / 2.f, Fade(TextStyle(size * 0.48f, Dz::White, Dz::Outline::None), a),
                     Mid, Centre);
    }

    // --- Chips (§3): Design::Chip, but the SELECT / START face is its PNG (62 x 33), 8 px in and
    // centred like the CSS .chip .sel, with the label 10 px after it (Design::Chip places the face
    // by its 70 px slice box, 7 px further right).
    static const char *Face(T::Button b)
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
    static bool WideFace(T::Button b) { return b == T::Button::Start || b == T::Button::Select; }

    static float ChipW(T::Button b, const std::string &label)
    {
        if (!WideFace(b)) return Dz::ChipWidth(Face(b), label);
        const Dz::Slice *f = Dz::FindSlice(Face(b));
        return 8.f + (f ? (float)f->pngW : 0.f) + (label.empty() ? 8.f : 10.f + Dz::TextWidth(label, Dz::ChipText()) + 20.f);
    }

    static void ChipBase(UI::Canvas &c, float x, float y, float w)
    {
        Dz::Fill(c, x, y + 5.f, w, 46.f, 23.f, Rgb(8, 12, 30, 89));
        Dz::Fill(c, x, y, w, 46.f, 23.f, Dz::ChipFill);
        Dz::Inset(c, x, y, w, 46.f, 23.f, Rgb(255, 255, 255, 41));
    }

    // A button-hint chip at (x, y), h 46, that taps as `b`: its width.
    static float Chip(UI::Canvas &c, float x, float y, T::Button b, const std::string &label)
    {
        const float w = ChipW(b, label);
        if (!WideFace(b))
            Dz::Chip(c, x, y, Face(b), label);
        else
        {
            ChipBase(c, x, y, w);
            if (const Dz::Slice *f = Dz::FindSlice(Face(b)))
            {
                Dz::DrawSlice(c, f->id, x + 8.f - f->ox, y + 7.f - f->oy);
                if (!label.empty()) Dz::DrawText(c, label, x + 8.f + f->pngW + 10.f, y + 23.f, Dz::ChipText(), Mid);
            }
        }
        Hit(x, y, w, 46.f, b);
        return w;
    }

    // A status pill (h 34, 3 px ink ring), as Design::StatusPill but with an opacity.
    static float Pill(UI::Canvas &c, float x, float y, const std::string &text, Color fill, Color textColour, float a)
    {
        const float w = Dz::StatusPillWidth(text);
        Dz::Fill(c, x - 3.f, y - 3.f, w + 6.f, 40.f, 20.f, Fade(Dz::Ink, a));
        Dz::Fill(c, x, y, w, 34.f, 17.f, Fade(fill, a));
        Dz::DrawText(c, text, x + 16.f, y + 17.f, Fade(Dz::Status(textColour), a), Mid);
        return w;
    }

    // --- Line icons (§3): index.html's 24-unit paths `I`, stroke 2.6 units, round caps and joins,
    // as polylines (the link's arcs in 12 steps). Each stroke is lines plus a disc at every point.
    enum class Icon : u8 { Battle, Trade, Link };
    struct Poly { int n; float p[40]; };

    static int IconPolys(Icon icon, Poly *out)
    {
        int count = 0;
        auto add = [&](std::initializer_list<float> pts) {
            Poly &q = out[count++];
            q.n = 0;
            for (float v : pts) q.p[q.n++] = v;
            q.n /= 2;
        };
        // a5 5 0 0 x 0 10 from (cx, 7) to (cx, 17): the left half (sweep 0) or the right half.
        auto arc = [&](float sx, float sy, float ex, float ey, float cx, bool left) {
            Poly &q = out[count++];
            q.n = 0;
            q.p[q.n++] = sx; q.p[q.n++] = sy;
            for (int i = 0; i <= 12; i++)
            {
                const float t = 3.14159265f * i / 12.f;
                q.p[q.n++] = cx + (left ? -std::sin(t) : std::sin(t)) * 5.f;
                q.p[q.n++] = 12.f - std::cos(t) * 5.f;
            }
            q.p[q.n++] = ex; q.p[q.n++] = ey;
            q.n /= 2;
        };
        switch (icon)
        {
        case Icon::Battle:   // M4 4l9 9M4 4v4M4 4h4M20 4l-9 9M20 4v4M20 4h-4M8 16l-3 3M16 16l3 3M6 14l4 4M18 14l-4 4
            add({ 4, 4, 13, 13 }); add({ 4, 4, 4, 8 }); add({ 4, 4, 8, 4 });
            add({ 20, 4, 11, 13 }); add({ 20, 4, 20, 8 }); add({ 20, 4, 16, 4 });
            add({ 8, 16, 5, 19 }); add({ 16, 16, 19, 19 }); add({ 6, 14, 10, 18 }); add({ 18, 14, 14, 18 });
            break;
        case Icon::Trade:    // M4 8h14l-4-4M20 16H6l4 4
            add({ 4, 8, 18, 8, 14, 4 }); add({ 20, 16, 6, 16, 10, 20 });
            break;
        case Icon::Link:     // M9 7H6a5 5 0 0 0 0 10h3M15 7h3a5 5 0 0 1 0 10h-3M8 12h2M14 12h2
            arc(9, 7, 9, 17, 6, true); arc(15, 7, 15, 17, 18, false);
            add({ 8, 12, 10, 12 }); add({ 14, 12, 16, 12 });
            break;
        }
        return count;
    }

    // The icon in a `size` px box at (x, y); dropY > 0 adds the hard ink drop under it first.
    static void DrawIcon(UI::Canvas &c, Icon icon, float x, float y, float size, Color colour, float dropY = 0.f, float a = 1.f)
    {
        Poly polys[12];
        const int n = IconPolys(icon, polys);
        const float k = size / 24.f, w = 2.6f * k;
        for (int pass = dropY > 0.f ? 0 : 1; pass < 2; pass++)
        {
            const Color col = Fade(pass == 0 ? Dz::Ink : colour, a);
            const float oy = pass == 0 ? dropY : 0.f;
            for (int i = 0; i < n; i++)
            {
                const Poly &q = polys[i];
                for (int j = 0; j < q.n; j++)
                {
                    const float px = x + q.p[j * 2] * k, py = y + q.p[j * 2 + 1] * k + oy;
                    if (j > 0) Dz::Line(c, x + q.p[j * 2 - 2] * k, y + q.p[j * 2 - 1] * k + oy, px, py, w, col);
                    Dz::Circle(c, px, py, w / 2.f, col);
                }
            }
        }
    }

    // Word wrap at `width` design px in `style` (at most `maxLines`; the last keeps the rest).
    static std::vector<std::string> Wrap(const std::string &text, const Style &style, float width, size_t maxLines)
    {
        std::vector<std::string> lines;
        std::string line;
        size_t i = 0;
        while (i < text.size())
        {
            const size_t sp = text.find(' ', i);
            const std::string word = text.substr(i, sp == std::string::npos ? std::string::npos : sp - i);
            i = sp == std::string::npos ? text.size() : sp + 1;
            const std::string next = line.empty() ? word : line + " " + word;
            if (!line.empty() && Dz::TextWidth(next, style) > width && lines.size() + 1 < maxLines)
            {
                lines.push_back(line);
                line = word;
            }
            else
                line = next;
        }
        if (!line.empty()) lines.push_back(line);
        return lines;
    }

    // --- Shared header (§5): the plate at (48, 48), title left 94 / mid 84, subtitle on a backing
    // from x 596. Kind d, delay 0.
    static const char *HeaderSlice(OnlineMode mode)
    {
        return mode == OnlineMode::Battle ? "header_red_520x72" : mode == OnlineMode::Trade ? "header_teal_520x72" : "header_navy_520x72";
    }

    static void TopHeader(UI::Canvas &c, const std::string &title, const std::string &sub, OnlineMode mode, float a = 1.f)
    {
        Slice(c, HeaderSlice(mode), 48.f, 48.f, a);
        Dz::DrawText(c, title, 94.f, 84.f, Fade(Dz::HTitle(), a), Mid, Left, 440.f);
        if (sub.empty()) return;
        // TX(M + 548, M + 36): padding 9 / 16, line-height 1, centred on y 84.
        const Style s = Dz::SubBack();
        const float w = std::min(Dz::TextWidth(sub, s), 600.f);
        if (a >= 1.f) Dz::TextBacking(c, 596.f, 84.f - 20.f, w + 32.f, 40.f);
        Dz::DrawText(c, sub, 612.f, 84.f, Fade(s, a), Mid, Left, 600.f);
    }

    // ===================================================================================
    // 01 Plaza: the dock on the right (PLAY ONLINE: Link Battle X, Link Trade Y; the guests)
    // ===================================================================================

    const char *OnlineGuestState(GuestState s)
    {
        switch (s)
        {
        case GuestState::InPlaza:  return TR("online.guest.in_plaza", "In your Plaza", "Guest status chip. Max 14");
        case GuestState::Battling: return TR("online.guest.battling", "Battling", "Guest status chip. Max 14");
        case GuestState::Trading:  return TR("online.guest.trading", "Trading", "Guest status chip. Max 14");
        case GuestState::Offline:  return TR("online.guest.offline", "Offline", "Guest status chip. Max 14");
        default:                   return "";
        }
    }

    static Color GuestStateColor(GuestState s)
    {
        return s == GuestState::InPlaza ? Rgb(0x1F, 0xAE, 0x6A) : s == GuestState::Battling ? Rgb(0xE8, 0x45, 0x3C)
             : s == GuestState::Trading ? Rgb(0x14, 0xA0, 0xA8) : Rgb(0x5A, 0x62, 0x78);
    }

    // A section head (index.html .hd) has no line-height 1: its box is Nunito's normal line
    // (1.364 S), so its baseline is the top + the ascender, 1.011 S (§5's "top" would put it
    // 3.6 px higher than the mockup).
    static float HdBaseline(float top) { return top + 1.011f * 20.f; }

    // plazaDock(): PX 1220, content GX 1268, 604 wide.
    static constexpr float PlazaX = 1220.f, GX = 1268.f, GW = 604.f;

    std::string OnlineGuestRank(const OnlineGuest &g)
    {
        return Lang::Fill(TR("online.rank", "Rank {rank}", "Festival Plaza rank of a guest. Max 10"), { { "rank", g.rank } });
    }

    // The dock and what is on it. `a` < 1: drawn again behind a modal (no taps then).
    static void PlazaDock(UI::Canvas &c, const PlazaView &v, float a, bool hits)
    {
        Slice(c, "dock_plaza_700x984", PlazaX, 48.f, a);                                               // r 0
        Dz::DrawText(c, TR("online.play_online", "PLAY ONLINE", "Section label on the Plaza card, caps. Max 20"),
                     GX, HdBaseline(92.f), Fade(Dz::SectionHead(), a), Baseline, Left, GW);           // r .08
        struct Option { const char *slice, *key; Icon icon; const char *name, *sub; T::Button button; };
        const Option options[2] = {
            { "option_battle_604x150_sel", "button_key_46", Icon::Battle,                              // r .12 (the cursor)
              TR("online.link_battle", "Link Battle", "Online mode name. Max 16"),
              TR("online.link_battle.sub", "Single or Double, with a guest", "Under Link Battle on the Plaza card. Max 32"), T::Button::X },
            { "option_trade_604x150", "button_key_46_Y", Icon::Trade,                                   // r .17
              TR("online.link_trade", "Link Trade", "Online mode name. Max 16"),
              TR("online.link_trade.sub", "Swap Pokémon with a guest", "Under Link Trade on the Plaza card. Max 32"), T::Button::Y },
        };
        Style sub = Dz::Sub(22.f);
        sub.colour = Dz::White;
        for (int i = 0; i < 2; i++)
        {
            const Option &o = options[i];
            const float y = 132.f + 172.f * i;
            // Behind an invite: pale, no cursor, no key (Y joins there).
            const float oa = v.held ? a * 0.55f : a;
            Slice(c, v.held && i == 0 ? "option_battle_604x150" : o.slice, GX, y, oa);
            DrawIcon(c, o.icon, GX + 55.f, y + 45.f, 60.f, Dz::White, 3.f, oa);
            // 330, not 350: the italic slant and rim reach ~10 px past the fit width, and the key badge starts at +501.
            Dz::DrawText(c, o.name, GX + 141.f, y + 44.f, Fade(Dz::Title(44.f), oa), Top, Left, 330.f);
            Dz::DrawText(c, o.sub, GX + 143.f, y + 98.f, Fade(sub, oa), Top, Left, 350.f);
            if (!v.held) Slice(c, o.key, GX + 524.f - 23.f, y + 75.f - 23.f, a);
            if (hits) Hit(GX, y, GW, 150.f, o.button);
        }
        if (v.guests.empty()) return;
        int online = 0;
        bool states = false;
        for (const OnlineGuest &g : v.guests)
        {
            online += g.state != GuestState::Offline;
            states = states || g.state != GuestState::Unknown;
        }
        // With statuses the count is who is online (mockup: "· 4 ONLINE"); without, everyone listed.
        const std::string head = states
            ? Lang::Fill(TR("online.guests_online", "GUESTS IN YOUR PLAZA · {count} ONLINE",
                            "Plaza card section label, caps; {count} is a number. Max 34"), { { "count", std::to_string(online) } })
            : Lang::Fill(TR("online.guests", "GUESTS IN YOUR PLAZA · {count}",
                            "Plaza card section label, caps; {count} is a number. Max 30"), { { "count", std::to_string(v.guests.size()) } });
        Dz::DrawText(c, head, GX, HdBaseline(502.f), Fade(Dz::SectionHead(), a), Baseline, Left, GW); // r .22
        // Rows 604 x 70, 84 apart from y 542 (r .26 + .04 i). More than five (the game lists up to
        // eight) share the room down to the dock's foot, the avatar still 46.
        static const char *const avatars[] = { "avatar_ff4a5a_46", "avatar_a86cff_46", "avatar_2ec4b6_46", "avatar_ff9f1c_46",
                                               "avatar_6e7890_46" };
        const size_t n = v.guests.size();
        const float pitch = n <= 5 ? 84.f : (1016.f - 542.f) / (float)n;
        const float rowH = n <= 5 ? 70.f : std::min(70.f, pitch - 8.f);
        const Style name = TextStyle(28.f, Dz::White, Dz::Outline::O2), rank = Dz::Sub(19.f);
        // The rank's column: at 200, further right when a name needs it (a long name was
        // squeezed into 116 px, up to 40 %), and never so far that a rank would lose room.
        float rankX = 200.f, room = GW - 80.f - 16.f;
        for (const OnlineGuest &g : v.guests)
        {
            const char *state = OnlineGuestState(g.state);
            const std::string r = g.rank.empty() ? std::string() : OnlineGuestRank(g);
            rankX = std::max(rankX, 80.f + Dz::TextWidth(g.name, name) + 14.f);
            room = std::min(room, GW - 17.f - (state[0] ? Dz::StatusPillWidth(state) : 0.f) - 16.f - Dz::TextWidth(r, rank));
        }
        rankX = std::max(200.f, std::min(rankX, room));
        for (size_t i = 0; i < n; i++)
        {
            const OnlineGuest &g = v.guests[i];
            const float y = 542.f + pitch * i, mid = y + rowH / 2.f;
            const float ra = g.state == GuestState::Offline ? a * 0.55f : a;   // the offline row's box at .55
            Dz::Fill(c, GX, y, GW, rowH, 12.f, Fade(Rgb(8, 24, 70, 107), ra));
            Dz::Inset(c, GX, y, GW, rowH, 12.f, Fade(Rgb(255, 255, 255, 26), ra));
            const float ay = y + (rowH - 46.f) / 2.f;
            Slice(c, avatars[i % 5], GX + 14.f, ay, a);
            AvatarLetter(c, g.name, GX + 14.f, ay, 46.f, a);
            Dz::DrawText(c, g.name, GX + 80.f, mid, Fade(name, a), Mid, Left, rankX - 84.f);
            const char *state = OnlineGuestState(g.state);
            const float pillW = state[0] ? Dz::StatusPillWidth(state) : 0.f;
            if (!g.rank.empty())
                Dz::DrawText(c, OnlineGuestRank(g), GX + rankX, mid + 2.f, Fade(rank, a), Mid, Left, std::max(40.f, GW - 16.f - pillW - 16.f - rankX));
            if (state[0])
                Pill(c, GX + GW - 16.f - pillW, mid - 17.f, state, GuestStateColor(g.state), Dz::White, a);
        }
    }

    // The Plaza drawn again at .30 behind a modal: index.html's `dim` (header + plazaDock).
    static void PlazaBehind(UI::Canvas &c, const PlazaView &v)
    {
        TopHeader(c, TR("online.festival_plaza", "Festival Plaza", "Header tab over the Plaza. Max 20"), "", OnlineMode::None, 0.3f);
        PlazaDock(c, v, 0.3f, false);
    }

    void DrawPlaza(UI::Canvas &canvas, const PlazaView &v)
    {
        TopHeader(canvas, TR("online.festival_plaza", "Festival Plaza", "Header tab over the Plaza. Max 20"), "", OnlineMode::None);
        if (!v.connection.empty())
        {
            // connPill(): a chip with padding-left 16, a 14 px dot (3 px ring), gap 10.      d .05
            const float x = 48.f, y = 144.f;
            const float w = 16.f + 14.f + 10.f + Dz::TextWidth(v.connection, Dz::ChipText()) + 20.f;
            ChipBase(canvas, x, y, w);
            // Green while linked; Offline grey, as an offline guest's chip.
            const UI::Color dot = v.offline ? Rgb(0x5A, 0x62, 0x78) : Rgb(0x38, 0xE0, 0x4A);
            Dz::Circle(canvas, x + 23.f, y + 23.f, 10.f, Rgb(dot.r, dot.g, dot.b, 77));
            Dz::Circle(canvas, x + 23.f, y + 23.f, 7.f, dot);
            Dz::DrawText(canvas, v.connection, x + 40.f, y + 23.f, Dz::ChipText(), Mid);
        }
        PlazaDock(canvas, v, 1.f, !v.held);
        if (v.held) return;
        // Chips at y 986 (u .3). Leave is Select, as today's bar (B is also run, and players
        // running across the Plaza left it).
        const std::string party = TR("online.party", "Party", "Prompt on the Plaza: open the party. Max 12");
        const float w = Chip(canvas, 48.f, 986.f, T::Button::L, party);
        Chip(canvas, std::max(198.f, 48.f + w + 16.f), 986.f, T::Button::Select,
             TR("online.leave_plaza", "Leave the Plaza", "Prompt on the Plaza. Max 20"));
    }

    u32 PlazaKey(const PlazaView &v)
    {
        // FNV-1a over what the card shows: a new key redraws it.
        u32 h = 2166136261u;
        auto mix = [&](const std::string &s) { for (char c : s) { h ^= (u8)c; h *= 16777619u; } h ^= 0xFF; h *= 16777619u; };
        mix(v.on ? "on" : "off");
        mix(v.connection);
        mix(v.offline ? "offline" : "");
        if (v.held) mix("held");
        for (const OnlineGuest &g : v.guests) { mix(g.name); mix(g.rank); h ^= (u32)g.state; h *= 16777619u; }
        return h | 1;
    }

    // ===================================================================================
    // 02 Invite: a card over the Plaza with the inviter, the mode and a real Time Left ring
    // ===================================================================================

    // ring_base_150 at (x, y), the arc (r 62, stroke 14, round caps, clockwise from 12 o'clock;
    // gold, red at 30 % or less), the seconds (S 50, centred at (75, 64)) and "TIME LEFT".
    static void TimeLeft(UI::Canvas &c, float x, float y, int left, int total)
    {
        Slice(c, "ring_base_150", x, y);
        const float cx = x + 75.f, cy = y + 75.f;
        const float f = total > 0 ? std::max(0.f, std::min(1.f, (float)left / (float)total)) : 1.f;
        const Color col = f > 0.3f ? Dz::Gold : Rgb(0xFF, 0x5A, 0x4A);
        if (f > 0.f)
        {
            Dz::Arc(c, cx, cy, 62.f, 14.f, f, col);
            const float end = f * 6.2831853f;
            Dz::Circle(c, cx, cy - 62.f, 7.f, col);
            Dz::Circle(c, cx + std::sin(end) * 62.f, cy - std::cos(end) * 62.f, 7.f, col);
        }
        Dz::DrawText(c, std::to_string(std::max(0, left)), cx, y + 64.f, TextStyle(50.f, Dz::White, Dz::Outline::O2), Mid, Centre);
        Dz::DrawText(c, TR("online.time_left", "TIME LEFT", "Under the invite's countdown, small caps. Max 10"), cx, y + 104.f,
                     Dz::Label(15.f, 1.f), Top, Centre, 130.f);
    }

    void DrawInvite(UI::Canvas &canvas, const InviteView &v, const PlazaView *behind)
    {
        if (behind != nullptr) PlazaBehind(canvas, *behind);
        // W 1060 x H 300 at x = 48 + (1220 - 48 - 1060) / 2, y = 48 + 140.                    d .05
        const float x = 104.f, y = 188.f;
        Slice(canvas, "card_invite_1060x300", x, y);
        Slice(canvas, "avatar_ff4a5a_120", x + 44.f, y + 60.f);
        AvatarLetter(canvas, v.inviter, x + 44.f, y + 60.f, 120.f);
        const float tw = (v.left >= 0 ? 870.f - 24.f : 1060.f - 40.f) - 196.f;
        Style line = Dz::Sub(26.f);
        line.colour = Dz::Ice;
        Dz::DrawText(canvas, Lang::Fill(TR("online.invite.line", "{name} is inviting you to",
                                           "Invite card, above the mode name (\"Link Trade\"). Max 34"), { { "name", v.inviter } }),
                     x + 196.f, y + 74.f, line, Top, Left, tw);
        Dz::DrawText(canvas, OnlineModeTitle(v.mode), x + 194.f, y + 110.f, Dz::Title(64.f), Top, Left, tw);
        if (!v.detail.empty())
            Dz::DrawText(canvas, v.detail, x + 196.f, y + 196.f, Dz::Sub(22.f), Top, Left, tw);
        if (v.left >= 0)
            TimeLeft(canvas, x + 870.f, y + 56.f, v.left, std::max(v.total, v.left));
        // Chips at y 516 (u .2): the prompts the game really takes (canJoin from its own "Press
        // the Y Button" line). Join at x 144, Not now 150 further, Block list ending at x 1124.
        const float cy = y + 300.f + 28.f;
        float cx = x + 40.f;
        if (v.canJoin)
            cx = std::max(x + 190.f, cx + Chip(canvas, cx, cy, T::Button::Y, TR("online.invite.join", "Join", "Invite prompt (Y). Max 10")) + 16.f);
        if (v.canDecline)
            Chip(canvas, cx, cy, T::Button::B, TR("online.invite.not_now", "Not now", "Invite prompt (B). Max 12"));
        if (v.canBlock)
        {
            const std::string label = TR("online.invite.block", "Block list", "Invite prompt (X). Max 14");
            Chip(canvas, x + 1060.f - 40.f - ChipW(T::Button::X, label), cy, T::Button::X, label);
        }
    }

    // ===================================================================================
    // 03 Wait / 17 Ending: the steps card (connected, sending with progress, partner accepts)
    // ===================================================================================

    OnlineSteps OnlineWaitSteps(const WaitView &v)
    {
        OnlineSteps out;
        const std::string p = Partner(v.partner);
        auto fill = [&](const char *text) { return Lang::Fill(text, { { "name", p } }); };
        std::string &title = out.title, &sub = out.sub;
        std::vector<OnlineStep> &steps = out.steps;
        sub = v.rules;
        out.ending = v.kind == WaitKind::PartnerStopped || v.kind == WaitKind::Ending;
        switch (v.kind)
        {
        case WaitKind::Requesting:
            title = fill(TR("online.wait.inviting", "Inviting {name}", "Wait card title (we sent an invite). Max 30"));
            sub = OnlineModeTitle(v.mode);
            steps = { { OnlineStep::Done, fill(TR("online.step.invite_sent", "Invitation sent to {name}", "Wait card step. Max 30")) },
                      { OnlineStep::Busy, fill(TR("online.step.answers", "{name} answers", "Wait card step. Max 30")) },
                      { OnlineStep::Todo, TR("online.step.connect", "Connecting", "Wait card step. Max 30") } };
            break;
        case WaitKind::Connecting:
            title = fill(TR("online.wait.connecting", "Connecting to {name}", "Wait card title. Max 30"));
            sub = OnlineModeTitle(v.mode);
            steps = { { OnlineStep::Done, TR("online.step.accepted", "You accepted", "Wait card step. Max 30") },
                      { OnlineStep::Busy, fill(TR("online.step.connecting", "Connecting to {name}", "Wait card step. Max 30")) },
                      { OnlineStep::Todo, TR("online.step.ready", "Getting ready", "Wait card step. Max 30") } };
            break;
        case WaitKind::Communicating:
            title = fill(TR("online.wait.communicating", "Communicating with {name}", "Wait card title. Max 30"));
            steps = { { OnlineStep::Done, fill(TR("online.step.connected", "Connected to {name}", "Wait card step. Max 30")) },
                      { OnlineStep::Busy, TR("online.step.exchanging", "Exchanging data", "Wait card step. Max 30") } };
            break;
        case WaitKind::SendingRules:
            title = fill(TR("online.wait.sending", "Sending the rules to {name}", "Wait card title. Max 30"));
            steps = { { OnlineStep::Done, fill(TR("online.step.connected", "Connected to {name}", "Wait card step. Max 30")) },
                      { OnlineStep::Busy, TR("online.step.sending", "Sending the rules", "Wait card step. Max 30") },
                      { OnlineStep::Todo, fill(TR("online.step.accepts", "{name} accepts the rules", "Wait card step. Max 30")) } };
            break;
        case WaitKind::PartnerDeciding:
            title = fill(TR("online.wait.deciding", "{name} is deciding the rules", "Wait card title. Max 30"));
            steps = { { OnlineStep::Done, fill(TR("online.step.connected", "Connected to {name}", "Wait card step. Max 30")) },
                      { OnlineStep::Busy, fill(TR("online.step.choosing", "{name} is choosing the rules", "Wait card step. Max 30")) },
                      { OnlineStep::Todo, TR("online.step.your_team", "You choose your team", "Wait card step. Max 30") } };
            break;
        case WaitKind::Waiting:
            title = fill(TR("online.wait.waiting", "Waiting for {name}", "Wait card title. Max 30"));
            steps = { { OnlineStep::Done, fill(TR("online.step.connected", "Connected to {name}", "Wait card step. Max 30")) },
                      { OnlineStep::Busy, fill(TR("online.step.waiting", "Waiting for {name}", "Wait card step. Max 30")) } };
            break;
        case WaitKind::PartnerStopped:
            // Mockup 17, the partner's side after a cancel.
            title = fill(TR("online.ending.stopped", "{name} stopped playing", "Ending card title. Max 30"));
            sub = TR("online.ending.sub", "Ending communication. You'll go back to your Plaza.", "Ending card subtitle. Max 56");
            steps = { { OnlineStep::Done, fill(TR("online.step.chose_stop", "{name} chose to stop", "Ending card step. Max 30")) },
                      { OnlineStep::Busy, TR("online.step.ending", "Ending communication", "Ending card step. Max 30") },
                      { OnlineStep::Todo, TR("online.step.back", "Back to the Plaza", "Ending card step. Max 30") } };
            break;
        case WaitKind::Ending:
            // Our own side: the game says it is ending; who stopped isn't claimed.
            title = TR("online.ending.title", "Ending communication", "Ending card title. Max 30");
            sub = TR("online.ending.sub_own", "You'll go back to your Plaza.", "Ending card subtitle. Max 40");
            steps = { { OnlineStep::Busy, TR("online.step.ending", "Ending communication", "Ending card step. Max 30") },
                      { OnlineStep::Todo, TR("online.step.back", "Back to the Plaza", "Ending card step. Max 30") } };
            break;
        default:
            return OnlineSteps();
        }
        // Nobody known: no tick says somebody is connected (a wait with no partner had "Connected to your partner" ticked
        // while nobody was there).
        if (v.partner.empty())
        {
            const std::string connected = fill(TR("online.step.connected", "Connected to {name}", "Wait card step. Max 30"));
            steps.erase(std::remove_if(steps.begin(), steps.end(), [&](const OnlineStep &s) { return s.state == OnlineStep::Done && s.text == connected; }),
                        steps.end());
        }
        title = Capital(title);
        return out;
    }

    void DrawWait(UI::Canvas &canvas, const WaitView &v, const PlazaView *behind)
    {
        const OnlineSteps texts = OnlineWaitSteps(v);
        if (texts.steps.empty()) return;
        const std::string &title = texts.title, &sub = texts.sub;
        const std::vector<OnlineStep> &steps = texts.steps;
        const bool ending = texts.ending;
        // 03: the Plaza dimmed, then the shade. 17: the shade over the battle, then its header.
#if SD_COVER_MODALS
        Dz::Shade(canvas, Dz::ModalCover);  // the game's own screens never read through
#endif
        if (!ending && behind != nullptr) PlazaBehind(canvas, *behind);
        // Over the game's own lobby (NBR: its "Double Battle" banner and name plate) nothing of it
        // may read through; over our Plaza or the battle the usual dim.
        Dz::ModalShade(canvas, ending || behind != nullptr ? 0.55f : 1.f);
        if (ending)
            TopHeader(canvas, OnlineModeTitle(v.mode), v.partner.empty() ? std::string()
                   : Lang::Fill(TR("online.with", "with {name}", "Header subtitle beside the mode (\"with Kai\"). Max 22"), { { "name", v.partner } }),
                   v.mode == OnlineMode::None ? OnlineMode::Battle : v.mode);
        // stepsModal(): 920 x (168 + 76 per step + 30), centred 30 px above the middle. Only the
        // three-step card is exported (card_steps3_920x426): two-step kinds use it too, their
        // third row left empty.                                                             d .05
        const float x = 500.f, y = 297.f, w = 920.f;
        Slice(canvas, "card_steps3_920x426", x, y);
        Dz::DrawText(canvas, title, x + 48.f, y + 50.f, Dz::Title(40.f), Top, Left, w - 96.f);
        Dz::DrawText(canvas, sub, x + 50.f, y + 108.f, Dz::Sub(22.f), Top, Left, w - 96.f);
        const size_t n = std::min<size_t>(steps.size(), 3);
        for (size_t i = 0; i < n; i++)
        {
            static const char *const ticks[] = { "tick_done_40", "tick_busy_40", "tick_todo_40" };
            const OnlineStep &s = steps[i];
            const float ry = y + 76.f * i;
            Slice(canvas, ticks[(int)s.state], x + 48.f, ry + 168.f);
            const bool busy = s.state == OnlineStep::Busy;
            Dz::DrawText(canvas, s.text, x + 110.f, ry + 188.f, Dz::Step(s.state == OnlineStep::Todo), Mid, Left,
                         busy ? w - 48.f - 300.f - 24.f - 110.f : w - 48.f - 110.f);
            // The bar follows the reader's progress (it moves it once a second).
            if (busy) Dz::ProgressBar(canvas, x + w - 48.f - 300.f, ry + 182.f, v.progress);
        }
        // Foot: centred under the card at y 749 (u .2).
        const float fy = y + 426.f + 26.f, centre = x + w / 2.f;
        if (ending)
        {
            // A backed note (padding 9 / 16), S 20 #BFE6FF.
            const std::string note = TR("online.ending.note", "No button needed: this closes by itself.", "Note under the ending card. Max 44");
            const Style s = Dz::Sub(20.f);
            const float nw = std::min(Dz::TextWidth(note, s), w) + 32.f;
            Dz::TextBacking(canvas, centre - nw / 2.f, fy, nw, 38.f);
            Dz::DrawText(canvas, note, centre - nw / 2.f + 16.f, fy + 19.f, s, Mid, Left, nw - 32.f);
        }
        else if (v.canCancel)
        {
            const std::string cancel = TR("online.cancel", "Cancel", "Wait card prompt (B). Max 12");
            Chip(canvas, centre - ChipW(T::Button::B, cancel) / 2.f, fy, T::Button::B, cancel);
        }
    }

    // ===================================================================================
    // 12 Error: "The connection was lost", what happened to your Pokémon, and the way back
    // ===================================================================================

    // error_btn_470x84(_sel) at (x, y): the badge centred at (51, 42) (index.html's 30 px .btn,
    // drawn with the 32 px face), the label S 32 italic from x 84.                          u .2
    static void ErrorButton(UI::Canvas &c, float x, float y, bool gold, T::Button b, const std::string &label)
    {
        Slice(c, gold ? "error_btn_470x84_sel" : "error_btn_470x84", x, y);
        Slice(c, Face(b), x + 51.f - 16.f, y + 42.f - 16.f);
        Dz::DrawText(c, label, x + 84.f, y + 42.f, gold ? Dz::OnGoldText(32.f) : Dz::Plate(32.f), Mid, Left, 470.f - 84.f - 40.f);
        Hit(x, y, 470.f, 84.f, b);
    }

    OnlineProblem OnlineErrorTexts(const ErrorView &v)
    {
        OnlineProblem out;
        const std::string p = Partner(v.partner);
        std::string &title = out.title, &sub = out.sub, &body = out.body;
        if (v.kind == ErrorKind::Declined)
        {
            title = Lang::Fill(TR("online.error.declined", "{name} turned down the request", "Error card title. Max 34"), { { "name", p } });
            body = TR("online.error.declined.body", "You can ask someone else in your Plaza.", "Error card text. Max 60");
        }
        else
        {
            title = TR("online.error.lost", "The connection was lost", "Error card title. Max 34");
            sub = Lang::Fill(TR("online.error.lost.sub", "{name}'s game stopped responding.", "Under the error title. Max 44"), { { "name", p } });
            if (v.partner.empty()) sub = TR("online.error.lost.sub_any", "The link stopped responding.", "Under the error title. Max 44");
            body = v.askRetry
                ? Lang::Fill(TR("online.error.lost.body", "Try again to call {name} back into your Plaza, or go back and pick someone else.",
                                "Error card text. Max 90"), { { "name", p } })
                : std::string(TR("online.error.lost.back", "You'll go back to your Plaza.", "Error card text. Max 60"));
            // A trade that may have gone through (the link dropped in or after the trade scene).
            if (!v.safe && v.mode == OnlineMode::Trade && !v.askRetry)
                body = TR("online.error.lost.check", "Check your boxes to see whether the trade went through.", "Error card text. Max 70");
        }
        title = Capital(title);
        return out;
    }

    void DrawError(UI::Canvas &canvas, const ErrorView &v, const PlazaView *behind)
    {
#if SD_COVER_MODALS
        Dz::Shade(canvas, Dz::ModalCover);  // the game's own screens never read through
#endif
        if (behind != nullptr) PlazaBehind(canvas, *behind);
        Dz::ModalShade(canvas, behind != nullptr ? 0.55f : 1.f);   // see DrawWait
        // W 960 x H 470, centred 40 px above the middle.                                       d .05
        const float x = 480.f, y = 265.f, w = 960.f;
        Slice(canvas, "card_error_960x470", x, y);
        Slice(canvas, "iconbase_dark_110", x + 48.f, y + 48.f);
        // The link icon fills the 110 px disc: index.html asks for 66 px, but base.css's
        // `svg { width: 100% }` stretches it to its .av box, and the still (12-error.png) shows that.
        DrawIcon(canvas, Icon::Link, x + 48.f, y + 48.f, 110.f, Rgb(0xFF, 0x8A, 0x6A));
        const OnlineProblem texts = OnlineErrorTexts(v);
        const std::string &title = texts.title, &sub = texts.sub, &body = texts.body;
        const Color rose = Rgb(0xFF, 0xE4, 0xDE);
        Dz::DrawText(canvas, title, x + 190.f, y + 74.f, Dz::Title(42.f), Top, Left, w - 190.f - 40.f);
        Style subStyle = Dz::Sub(24.f);
        subStyle.colour = rose;
        Dz::DrawText(canvas, sub, x + 192.f, y + 128.f, subStyle, Top, Left, w - 192.f - 40.f);
        float by = y + 200.f;
        if (v.safe)
        {
            // Only when nothing can have been traded (see ReadError). A .row, 864 x 84, its .v
            // (no outline) 24 in: the tick, a 12 px gap, S 26.
            const float rx = x + 48.f, ry = y + 200.f, rw = w - 96.f;
            Dz::Fill(canvas, rx, ry, rw, 84.f, 12.f, Rgb(10, 20, 50, 128));
            Dz::Inset(canvas, rx, ry, rw, 84.f, 12.f, Rgb(255, 255, 255, 26));
            Slice(canvas, "tick_done_40", rx + 24.f, ry + 22.f);
            Dz::DrawText(canvas, TR("online.error.safe", "Your Pokémon are safe. Nothing was traded.", "Error card reassurance line. Max 50"),
                         rx + 76.f, ry + 42.f, Dz::RowValue(26.f), Mid, Left, rw - 76.f - 24.f);
            by = y + 306.f;
        }
        // .body at 23 px, weight 800, line-height 1.35, no outline in index.html; 860 wide.
        Style bodyStyle = Dz::Body(23.f, rose);
        bodyStyle.outline = Dz::Outline::None;
        const std::vector<std::string> lines = Wrap(body, bodyStyle, 860.f, 3);
        for (size_t i = 0; i < lines.size(); i++)
            Dz::DrawText(canvas, lines[i], x + 50.f, by + 1.004f * 23.f + 1.35f * 23.f * i, bodyStyle, Baseline, Left, 860.f);
        // The game's own answer: a Yes / No question maps A to Yes (try again) and B to No; a plain
        // message closes on A and the game goes back to the Plaza, so that is the one button.
        const float fy = y + 470.f + 26.f;
        if (v.askRetry)
        {
            ErrorButton(canvas, x, fy, true, T::Button::A, TR("online.error.retry", "Try again", "Error card button (A). Max 16"));
            ErrorButton(canvas, x + 490.f, fy, false, T::Button::B, TR("online.error.back", "Back to the Plaza", "Error card button. Max 20"));
        }
        else
            ErrorButton(canvas, x + (w - 470.f) / 2.f, fy, true, T::Button::A,
                        TR("online.error.back", "Back to the Plaza", "Error card button. Max 20"));
    }


    // ===================================================================================
    // Reading the game's lines (pure)
    // ===================================================================================

    static std::string Lower(const std::string &s)
    {
        std::string out = s;
        for (char &c : out) if (c >= 'A' && c <= 'Z') c = (char)(c - 'A' + 'a');
        return out;
    }

    static bool Has(const std::string &lower, const char *word) { return lower.find(word) != std::string::npos; }

    // The words before `marker` ("Kai is inviting..." -> "Kai"); empty if the line doesn't have it.
    static std::string NameBefore(const std::string &text, const char *marker)
    {
        const size_t at = Lower(text).find(marker);
        if (at == std::string::npos || at == 0 || at > 40) return std::string();
        std::string name = text.substr(0, at);
        while (!name.empty() && name.back() == ' ') name.pop_back();
        return name;
    }

    static bool Letters(const std::string &s)
    {
        for (char c : s) if ((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z')) return true;
        return false;
    }

    // English wording only for now (the game's lines in other languages fall back to its own
    // screen); the words come from the device dumps (17 Dec).
    OnlineMessage ClassifyOnlineMessage(const std::string &block, const std::string &line1,
                                        const std::string &line2, const std::string &talk)
    {
        OnlineMessage m;
        const std::string two = line1 + " " + line2;
        const std::string *texts[] = { &block, &two, &talk };
        for (int i = 0; i < 3; i++)
        {
            const std::string *text = texts[i];
            const std::string l = Lower(*text);
            if (!Letters(l)) continue;
            // The talk window also carries the Plaza's people ("I'm waiting for..."): only the
            // link's own wording counts there.
            const bool loose = i < 2;
            if (Has(l, "interrupted") || Has(l, "connection was lost") || Has(l, "lost the connection") || Has(l, "communication error"))
            { m.error = ErrorKind::Lost; return m; }
            if (loose && (Has(l, " turned down") || Has(l, " declined")))
            {
                m.error = ErrorKind::Declined;
                m.name = NameBefore(*text, Has(l, " turned down") ? " turned down" : " declined");
                return m;
            }
            if (loose && Has(l, "ending communication"))
            {
                // 22-partner-cancelled-mac: the partner's side adds "The battle will end /
                // communication." under it; the side that cancelled (22-after-cancel-thor) doesn't.
                // Other questions leave old text in these lines, so only that wording counts.
                m.wait = Has(Lower(two), "will end") ? WaitKind::PartnerStopped : WaitKind::Ending;
                return m;
            }
            if (Has(l, " is deciding")) { m.wait = WaitKind::PartnerDeciding; m.name = NameBefore(*text, " is deciding"); return m; }
            if (Has(l, "sending the rules") || (Has(l, "sending") && Has(l, "rules"))) { m.wait = WaitKind::SendingRules; return m; }
            if (loose && Has(l, "requesting a link"))
            {
                m.wait = WaitKind::Requesting;
                m.mode = Has(l, "trade") ? OnlineMode::Trade : Has(l, "battle") ? OnlineMode::Battle : OnlineMode::None;
                return m;
            }
            if (loose && Has(l, "accepting")) { m.wait = WaitKind::Connecting; return m; }
            if (Has(l, "communicating")) { m.wait = WaitKind::Communicating; return m; }
            if (loose && (Has(l, "please stand by") || Has(l, "waiting for"))) { m.wait = WaitKind::Waiting; return m; }
        }
        return m;
    }

    bool ParseInvite(const std::string &message, std::string &name, OnlineMode &mode)
    {
        // 02-invite-received-thor: "Connor is inviting ..." (Message > All > TextBox_00).
        name = NameBefore(message, " is inviting");
        const std::string l = Lower(message);
        mode = Has(l, "trade") ? OnlineMode::Trade : Has(l, "battle") ? OnlineMode::Battle : OnlineMode::None;
        return !name.empty() && mode != OnlineMode::None;
    }

    PlazaLink PlazaConnectionPill(const std::string &banner, const PlazaLink &was, u32 unread)
    {
        PlazaLink out = was;
        const std::string l = Lower(banner);
        const bool off = !banner.empty() && (Has(l, "not ") || Has(l, "disconnect") || Has(l, "lost") || Has(l, "ended")
                                             || Has(l, "interrupt") || Has(l, "unable") || Has(l, "fail"));
        if (!off && Has(l, "internet")) out = PlazaLink{ TR("online.conn.internet", "Online · Internet", "Plaza connection pill. Max 24"), false };
        else if (!off && Has(l, "local")) out = PlazaLink{ TR("online.conn.local", "Online · Local wireless", "Plaza connection pill. Max 24"), false };
        else if (off || (banner.empty() && !was.pill.empty() && !was.offline && unread >= PlazaBannerGone))
            out = PlazaLink{ TR("online.guest.offline", "Offline", "Guest status chip. Max 14"), true };
        return out;
    }

    // ===================================================================================
    // Samples (online preview, tests): the mockups' people
    // ===================================================================================

    PlazaView SamplePlaza(void)
    {
        PlazaView v;
        v.on = true;
        v.connection = TR("online.conn.internet", "Online · Internet", "Plaza connection pill. Max 24");
        v.guests = { { "Kai", "22", GuestState::InPlaza }, { "Mika", "9", GuestState::Battling },
                     { "Ravi", "31", GuestState::Trading }, { "Ana", "5", GuestState::InPlaza },
                     { "Tomas", "17", GuestState::Offline } };
        return v;
    }

    InviteView SampleInvite(int left)
    {
        InviteView v;
        v.on = true;
        v.inviter = "Kai";
        v.detail = "Rank 22 · Akala Island";
        v.mode = OnlineMode::Trade;
        v.left = left;
        v.total = 15;
        v.canJoin = v.canDecline = v.canBlock = true;
        return v;
    }

    WaitView SampleWait(WaitKind kind, float progress)
    {
        WaitView v;
        v.on = true;
        v.kind = kind;
        v.mode = OnlineMode::Battle;
        v.partner = "Kai";
        v.rules = "Single Battle · Normal Rules";
        v.progress = progress;
        v.canCancel = kind != WaitKind::PartnerStopped && kind != WaitKind::Ending;
        return v;
    }

    ErrorView SampleError(void)
    {
        ErrorView v;
        v.on = true;
        v.kind = ErrorKind::Lost;
        v.mode = OnlineMode::Trade;
        v.partner = "Kai";
        v.safe = true;
        v.askRetry = true;
        return v;
    }

    // ===================================================================================
    // Plugin glue (3DS): capture, readers, the layer, taps, the console
    // ===================================================================================

    enum class Preview : u8 { Off, Plaza, Invite, Wait, Ending, Error };
    static volatile Preview s_preview = Preview::Off;
    static volatile OnlineMode s_mode = OnlineMode::None;
    void OnlineNoteMode(OnlineMode mode) { s_mode = mode; }
    OnlineMode OnlineNotedMode(void) { return s_mode; }

    UI::Rect OnlinePlazaDockArea(void)
    {
        // plazaDock(): x 1220 to the right edge (mockup 01).
        return Dz::HitRect(PlazaX, 0.f, 1920.f - PlazaX, 1080.f);
    }

#ifndef __3DS__
    // Host builds (tests): no game, so no Plaza data; FestivalPlazaScreen draws the card without it.
    PlazaView OnlinePlazaSnapshot(void) { PlazaView v; v.on = true; return v; }
    bool OnlineNativeRead(OnlineNativeText &out) { out = OnlineNativeText(); return false; }
    u32 OnlinePlazaKey(void) { return PlazaKey(OnlinePlazaSnapshot()); }
    bool OnlinePlazaCommand(const std::string &line, std::string &out)
    {
        if (line.compare(0, 8, "preview ") != 0) return false;
        const std::string what = line.substr(8);
        s_preview = what == "plaza" ? Preview::Plaza : what == "invite" ? Preview::Invite : what == "wait" ? Preview::Wait
                  : what == "ending" ? Preview::Ending : what == "error" ? Preview::Error : Preview::Off;
        out = "online: preview " + what;
        return what == "plaza" || what == "invite" || what == "wait" || what == "ending" || what == "error" || what == "off";
    }
#else
    using namespace CTRPluginFramework;

    // Pane fields (as in Widescreen.cpp's hook).
    static constexpr u32 PaneParent = 0xC, PaneFlags = 0x44, PaneAlpha = 0x46, PaneName = 0x80, TextBoxString = 0xA4;
    static constexpr u32 PaneX = 0x54, PaneY = 0x64;

    // --- Pane names (device dumps, 17 Dec; parent < grandparent) ---
    // 01-plaza: the hub's connection line, Button_00 > Main > TextBox_00 "Connected to local ..."
    //   (the invite's "Press the Y Button ..." uses the same chain: told apart by its first letter).
    // 01c-guest-list (mac): one guest per Parts_18..25 > Main > TextBox_00 (x -102), names only.
    static constexpr int kGuestRowFirst = 18, kGuestRowLast = 25;
    // TODO(device): the guests' status ("In your Plaza", "Battling"...) and rank: TextBox_01 next
    // to each name is empty in 01c; the status is probably an icon pane. Until named, no chips.
    static constexpr const char *kPaneGuestStatus = "TODO";
    // 02-invite-received-thor: Message > All > TextBox_00 "Connor is inviting ...", RootPane >
    // TextBox_00 "Time Left" with TextBox_01 the seconds beside it.
    static constexpr const char *kPaneInviteMessage = "Message";
    // TODO(device): do B ("Not now") and X ("Block list") work on the invite? The game's own
    // screen names Y only (its Block List is a touch button). Until checked, only Y is shown.
    static constexpr bool kInviteBDeclines = false, kInviteXBlockList = false;
    // 22-partner-cancelled-mac / 21-quit-ask-thor: Null_Pos > TextBox_2 (the one-block message),
    // Null_Pos > Null_Text1 > TextBox_1a / 1b (two lines), All < Command_00 / 01 (Yes / No).
    // 03a/03b/03c: "Requesting a Link T...", "Accepting... Please...", "Communicating. Please..."
    // are Null_Pos > TextBox_2. TODO(device): "Sending the rules... Please stand by", "X is deciding
    // the battle rules", "X turned down..." and "The connection has been interrupted" were not in a
    // dump yet; they are looked for in the two Null_Pos messages and the field talk window. If they sit elsewhere,
    // put the text pane's parent name here (its TextBox_00 / 01 are read as two lines).
    static constexpr const char *kPaneWaitParent = "TODO";
    // TODO(device): does B cancel "Communicating..."? Until checked the wait card shows no prompt.
    static constexpr bool kWaitBCancels = false;
    // 02-invite-sent-waiting-mac: the lobby's partner name, PlayerInfoSimpl(e) > PlayerSimple_00 >
    // TextBox_00, and its title TitleOneLine > TextOneLine "Single Battle". 03a-inviting: the
    // player we invite, RootPane > Parts_00 > TextBox_00, under "Requesting a Link Trade...".

    static inline int NameCmp(const void *name, const char *literal, size_t n)
    {
        return *static_cast<const u8 *>(name) != (u8)literal[0] ? 1 : std::memcmp(name, literal, n);
    }

    enum Slot { SBlock, S1a, S1b, SInvite, SJoin, SConnection, STime, SRules, SPartner, SInvitee, SCmd0, SCmd1, SExtra0, SExtra1,
                // Gate 18 Dec: the game's own prompts (OnlineNativeRead).
                SMsgB, SMsgC, SNotice, SBtnB0, SBtnB1, SBtnB2, SBtnC0, SBtnC1, SBtnC2, SBtnC3,
                SNbrS0, SNbrS1, SNbrS2, SNbrL2a, SNbrL2b, SNbrGreen0, SNbrGreen1, SVid0, SVid1,
                SPickTime, SLobbyType, SLobbyRule, SLobbyCount, SLobbyLevel, SlotCount };
    // Room for a slot's text, its end included. The trade's "Attention!" notice (Message_L10) is the one long text: up to 205
    // units with its control codes and end (the longest language; English 166 was cut at 160). Only it has the larger room.
    static constexpr u32 CapUnits = 160, NoticeUnits = 256;
    struct Captured { volatile u32 seen; float x, y; };
    static Captured s_cap[SlotCount];
    static u16 s_capText[(SlotCount - 1) * CapUnits + NoticeUnits];
    static const char *const SlotNames[] = { "block", "1a", "1b", "invite", "join", "connection", "time", "rules",
                                             "partner", "invitee", "cmd0", "cmd1", "extra0", "extra1",
                                             "msgB", "msgC", "notice", "btnB0", "btnB1", "btnB2", "btnC0", "btnC1", "btnC2", "btnC3",
                                             "nbrS0", "nbrS1", "nbrS2", "nbrL2a", "nbrL2b", "green0", "green1", "vid0", "vid1",
                                             "pickTime", "lobbyType", "lobbyRule", "lobbyCount", "lobbyLevel" };
    static_assert(sizeof(SlotNames) / sizeof(SlotNames[0]) == SlotCount, "a name per slot");
    static u32 Cap(int slot) { return slot == SNotice ? NoticeUnits : CapUnits; }
    static u16 *Buf(int slot) { return s_capText + slot * CapUnits + (slot > SNotice ? NoticeUnits - CapUnits : 0); }
    struct GuestRow { u16 text[24]; volatile u32 seen; float x, y; };
    static GuestRow s_guestRow[kGuestRowLast - kGuestRowFirst + 1];
    static GuestPage s_guestPage;
    static volatile u32 s_timeParent = 0, s_timeLabelSeen = 0;
    static volatile u32 s_tick = 1;
    static volatile bool s_session = false;      // in the Plaza or a link started from it

    static bool PaneShown(const u8 *pane)
    {
        // Visible flag (bit 0) and alpha of the pane and three holders: a layout that stays loaded
        // with an old message keeps its text but not its visibility.
        const u8 *at = pane;
        for (int depth = 0; depth < 4 && at != nullptr; depth++)
        {
            if (!Process::CheckAddress((u32)(uintptr_t)at + PaneName + 23, MEMPERM_READ)) break;
            if (!(at[PaneFlags] & 1) || at[PaneAlpha] == 0) return false;
            at = *reinterpret_cast<const u8 *const *>(at + PaneParent);
        }
        return true;
    }

    static u32 TextOf(const u8 *pane, u32 units)
    {
        const u32 text = *reinterpret_cast<const u32 *>(pane + TextBoxString);
        return text != 0 && (text & 1) == 0 && Process::CheckAddress(text, MEMPERM_READ)
            && Process::CheckAddress(text + units * 2 - 1, MEMPERM_READ) ? text : 0;
    }

    // No name, or the layout's placeholder: what Text() below reads as empty, without building a string (game thread).
    static bool Blank(const u16 *t)
    {
        return t[0] == 0 || (t[0] >= 0xFF10 && t[0] <= 0xFF19) || t[0] == 0x3042 || (t[0] == '-' && t[1] == '-' && t[2] == '-')
            || (t[0] == '1' && t[1] == '2' && t[2] == '3');
    }

    // The game's text at `text` (its first unit readable) into `out`, up to its end or cap - 1 units, ended. Read to the end the
    // game wrote, not a fixed length: TextOf over the whole room refused a short text that sat that close to the end of readable
    // memory, every frame it was up. Each further 4 KB page is checked before it is read. A control code (0x10, n, n words; a
    // word may be 0) is kept whole or not at all.
    static void CopyText(u16 *out, u32 cap, u32 text)
    {
        const u16 *t = reinterpret_cast<const u16 *>(text);
        u32 page = text & ~0xFFFu;
        const auto readable = [&](u32 i) {
            const u32 at = text + 2 * i;
            if ((at & ~0xFFFu) == page) return true;
            if (!Process::CheckAddress(at, MEMPERM_READ)) return false;
            page = at & ~0xFFFu;
            return true;
        };
        u32 n = 0;
        while (n + 1 < cap && readable(n) && t[n] != 0)
        {
            if (t[n] != 0x10) { out[n] = t[n]; n++; continue; }
            if (n + 2 >= cap || !readable(n + 1)) break;
            const u32 end = n + 2 + t[n + 1];
            if (end >= cap || !readable(end - 1)) break;
            for (; n < end; n++) out[n] = t[n];
        }
        out[n] = 0;
    }

    static void Capture(Slot slot, const u8 *pane)
    {
        const u32 text = TextOf(pane, 1);
        if (text == 0) return;
        // A layout often holds a second, unused copy of a message group with its placeholder
        // ("１２３...", "あ..."; 03a-inviting: two Null_Pos > TextBox_2): it must not overwrite the
        // live one.
        const u16 first = *reinterpret_cast<const u16 *>(text);
        if (first == 0 || (first >= 0xFF10 && first <= 0xFF19) || first == 0x3042 || !PaneShown(pane)) return;
        CopyText(Buf(slot), Cap(slot), text);
        s_cap[slot].x = *reinterpret_cast<const float *>(pane + PaneX);
        s_cap[slot].y = *reinterpret_cast<const float *>(pane + PaneY);
        s_cap[slot].seen = s_tick;
    }

    static volatile u32 s_pickTimeParent = 0;   // the pick screen's "TIME REMAINING:" holder

    void OnlinePanesVisit(const u8 *pane, const char *name, const char *up, const char *up2)
    {
        if (!s_session) return;
        if (name[0] == 'P')
        {
            // The guest list's top and bottom row, empty or hidden too (GuestPage), on a page that shows.
            const bool top = NameCmp(name, "Parts_18", 9) == 0, bottom = NameCmp(name, "Parts_25", 9) == 0;
            const u8 *holder = *reinterpret_cast<const u8 *const *>(pane + PaneParent);
            if ((top || bottom) && holder != nullptr && PaneShown(holder)) s_guestPage.Row(bottom, s_tick);
            return;
        }
        if (name[1] == 'e' && NameCmp(name, "TextBox_", 8) == 0)
        {
            const char *k = name + 8;
            if (k[0] == '2' && k[1] == 0 && NameCmp(up, "Null_Pos", 9) == 0)
                Capture(SBlock, pane);
            else if (k[0] == '1' && (k[1] == 'a' || k[1] == 'b') && k[2] == 0
                     && NameCmp(up, "Null_Text1", 11) == 0 && NameCmp(up2, "Null_Pos", 9) == 0)
                Capture(k[1] == 'a' ? S1a : S1b, pane);
            else if (k[0] == '0' && (k[1] == '0' || k[1] == '1') && k[2] == 0)
            {
                const bool first = k[1] == '0';
                // Gate 18 Dec: the game's own prompts (the Plaza menus, NBR's buttons, the
                // video question, the trade's notice, the pick screen's countdown).
                if (first && NameCmp(up, "All", 4) == 0)
                {
                    if (NameCmp(up2, "MessageB_00", 12) == 0) { Capture(SMsgB, pane); return; }
                    if (NameCmp(up2, "MessageC_00", 12) == 0) { Capture(SMsgC, pane); return; }
                    if (NameCmp(up2, "Message_L10", 12) == 0) { Capture(SNotice, pane); return; }
                }
                if (NameCmp(up, "Main", 5) == 0)
                {
                    const char d = up2[9];
                    if (first && NameCmp(up2, "ButtonB_0", 9) == 0 && d >= '0' && d <= '2' && up2[10] == 0) { Capture((Slot)(SBtnB0 + (d - '0')), pane); return; }
                    if (first && NameCmp(up2, "ButtonC_0", 9) == 0 && d >= '0' && d <= '3' && up2[10] == 0) { Capture((Slot)(SBtnC0 + (d - '0')), pane); return; }
                    if (first && NameCmp(up2, "ButtonS_0", 9) == 0 && d >= '0' && d <= '2' && up2[10] == 0) { Capture((Slot)(SNbrS0 + (d - '0')), pane); return; }
                    if (NameCmp(up2, "Button_L2", 10) == 0) { Capture(first ? SNbrL2a : SNbrL2b, pane); return; }
                    if (first && NameCmp(up2, "Button_Green_0", 14) == 0 && (up2[14] == '0' || up2[14] == '1') && up2[15] == 0)
                    { Capture(up2[14] == '0' ? SNbrGreen0 : SNbrGreen1, pane); return; }
                    if (first && NameCmp(up2, "Button_01", 10) == 0) Capture(SVid1, pane);
                    if (first && NameCmp(up2, "Button_00", 10) == 0) Capture(SVid0, pane);   // and below: the hub's line
                }
                if (NameCmp(up, "All", 4) == 0 && NameCmp(up2, "RootPane", 9) == 0)
                {
                    // The pick screen: "TIME REMAINING:" (TextBox_00), the time (TextBox_01) beside it.
                    const u32 parent = *reinterpret_cast<const u32 *>(pane + PaneParent);
                    const u32 text = TextOf(pane, 4);
                    if (first && text != 0 && NameCmp((const void *)text, "T\0I\0M\0E\0", 8) == 0 && PaneShown(pane))
                        s_pickTimeParent = parent;
                    else if (!first && parent == s_pickTimeParent && s_pickTimeParent != 0)
                        Capture(SPickTime, pane);
                }
                if (first && NameCmp(up, "All", 4) == 0 && NameCmp(up2, kPaneInviteMessage, std::strlen(kPaneInviteMessage) + 1) == 0)
                    Capture(SInvite, pane);
                else if (first && NameCmp(up, "Main", 5) == 0 && NameCmp(up2, "Button_00", 10) == 0)
                {
                    const u32 text = TextOf(pane, 2);
                    if (text != 0)
                        Capture(*reinterpret_cast<const u16 *>(text) == 'C' ? SConnection : SJoin, pane);
                }
                else if (first && NameCmp(up, "Main", 5) == 0 && NameCmp(up2, "Parts_", 6) == 0
                         && up2[6] >= '0' && up2[6] <= '9' && up2[7] >= '0' && up2[7] <= '9' && up2[8] == 0)
                {
                    const int row = (up2[6] - '0') * 10 + (up2[7] - '0');
                    const float x = *reinterpret_cast<const float *>(pane + PaneX);
                    const u32 text = TextOf(pane, 24);
                    const bool shown = row >= kGuestRowFirst && row <= kGuestRowLast && x > -125.f && x < -80.f && text != 0 && PaneShown(pane);
                    // A name still fading in counts as somebody.
                    if (shown && !Blank(reinterpret_cast<const u16 *>(text))) s_guestPage.Name(s_tick);
                    if (shown && pane[PaneAlpha] >= 200)
                    {
                        GuestRow &g = s_guestRow[row - kGuestRowFirst];
                        std::memcpy(g.text, (const void *)text, sizeof(g.text) - 2);
                        g.text[23] = 0;
                        g.x = x;
                        g.y = *reinterpret_cast<const float *>(pane + PaneY);
                        g.seen = s_tick;
                    }
                }
                else if (first && NameCmp(up, "All", 4) == 0 && NameCmp(up2, "Command_0", 9) == 0
                         && (up2[9] == '0' || up2[9] == '1') && up2[10] == 0)
                    Capture(up2[9] == '0' ? SCmd0 : SCmd1, pane);
                else if (first && NameCmp(up, "PlayerSimple_00", 16) == 0 && NameCmp(up2, "PlayerInfoSimpl", 15) == 0)
                    Capture(SPartner, pane);
                else if (first && NameCmp(up, "Parts_00", 9) == 0 && NameCmp(up2, "RootPane", 9) == 0)
                    Capture(SInvitee, pane);     // 03a-inviting: who we are inviting
                else if (NameCmp(up, "RootPane", 9) == 0)
                {
                    // Time Left: the label's holder, then the number in the same holder.
                    const u32 parent = *reinterpret_cast<const u32 *>(pane + PaneParent);
                    const u32 text = TextOf(pane, 4);
                    if (first && text != 0 && NameCmp((const void *)text, "T\0i\0m\0e\0", 8) == 0 && PaneShown(pane))
                    {
                        s_timeParent = parent;
                        s_timeLabelSeen = s_tick;
                    }
                    else if (!first && parent == s_timeParent && s_timeParent != 0)
                        Capture(STime, pane);
                }
                else if (kPaneWaitParent[0] != 'T' && NameCmp(up, kPaneWaitParent, std::strlen(kPaneWaitParent) + 1) == 0)
                    Capture(first ? SExtra0 : SExtra1, pane);
            }
        }
        else if (NameCmp(name, "TextOneLine", 12) == 0 && NameCmp(up, "TitleOneLine", 13) == 0)
            Capture(SRules, pane);
        else if (NameCmp(up, "All", 4) == 0 && NameCmp(up2, "RootPane", 9) == 0 && name[1] == 'e')
        {
            // NBR's top screen: the lobby's rules, for the player who didn't pick them.
            if (NameCmp(name, "Text_BattleType", 16) == 0) Capture(SLobbyType, pane);
            else if (NameCmp(name, "Text_BattleRule", 16) == 0) Capture(SLobbyRule, pane);
            else if (NameCmp(name, "TextContent_00", 15) == 0) Capture(SLobbyCount, pane);
            else if (NameCmp(name, "TextContent_01", 15) == 0) Capture(SLobbyLevel, pane);
        }
        (void)kPaneGuestStatus;
    }

    // The game's UTF-16, as UTF-8: line breaks become spaces, its control codes (0x10, n, n words)
    // are skipped, the layout's placeholders ("１２３...", "123", "---", "あああ") read as empty.
    static std::string Text(const u16 *t, u32 max)
    {
        if (t[0] == 0 || (t[0] >= 0xFF10 && t[0] <= 0xFF19) || t[0] == 0x3042) return std::string();
        std::string out;
        for (u32 i = 0; i < max && t[i] != 0; i++)
        {
            u16 c = t[i];
            if (c == 0x10) { i += 1 + (i + 1 < max ? t[i + 1] : 0); continue; }
            if (c == 0x0A || c == 0x0D) c = ' ';
            if (c < 0x20) continue;
            if (c < 0x80) out += (char)c;
            else if (c < 0x800) { out += (char)(0xC0 | (c >> 6)); out += (char)(0x80 | (c & 0x3F)); }
            else { out += (char)(0xE0 | (c >> 12)); out += (char)(0x80 | ((c >> 6) & 0x3F)); out += (char)(0x80 | (c & 0x3F)); }
        }
        while (!out.empty() && out.back() == ' ') out.pop_back();
        if (out == "---" || out.compare(0, 3, "123") == 0) return std::string();
        return out;
    }

    static bool Fresh(Slot slot) { return s_cap[slot].seen != 0 && s_tick - s_cap[slot].seen <= 10; }
    static std::string Read(Slot slot) { return Fresh(slot) ? Text(Buf(slot), Cap(slot)) : std::string(); }

    // --- State (plugin thread) ---
    static std::vector<OnlineGuest> s_guests;    // the last guest list read this session
    static std::string s_partner, s_rules;
    static PlazaLink s_link;                     // the connection pill
    static u32 s_bannerUnread = 0;               // frames the hub's banner went unread with the hub up
    static bool s_tradeRisk = false;             // a scene that could trade was seen this session
    // the pass a trade scene (LinkGuard::IsTradeScene) was last seen in a session. Not
    // cleared with the session: if the Plaza check misses under an error message and the session
    // restarts, the card must still not say "Nothing was traded".
    static u32 s_tradeSceneAt = 0;
    static WaitKind s_waitKind = WaitKind::None;
    static u64 s_waitSince = 0, s_previewSince = 0;
    static int s_inviteTotal = 0;
    static std::string s_lastScene;
    static int s_plazaMisses = 0, s_plazaCheck = 0;

    // A link battle that drops straight back to the field (the partner's game stopped: the game
    // says nothing and lands in the Plaza): our "connection was lost" card until A / B.
    static bool s_lostCard = false;
    static OnlineMode s_lostMode = OnlineMode::Battle;
    static bool s_lostCapturing = false;
    static std::string s_realScene;          // the last non-empty scene
    // The invite this player accepted, and the link it started. A guest who ends a link themself gets the invite they accepted
    // back from the Plaza for a while (5-20 s after the field returns; gate 18 Dec): the same invite within 30 s of coming back
    // from that link is that one. Only an invite whose card was up just before a link scene counts as accepted, and only the
    // field coming back from that link starts the 30 s (it started on coming back from anything, the Bag too, and any invite
    // shown counted, accepted or not, so a new invite from the same player for the same link stayed hidden). No capture
    // shows the replay apart from a new invite from the same player for the same link (nothing but its text was ever read),
    // so that one alone is still taken for the replay.
    static std::string s_inviteShown, s_inviteAccepted;
    static u64 s_inviteShownAt = 0;          // when (ms) its card was last up
    static bool s_inviteLink = false;        // a link started from the accepted invite is on
    static u64 s_inviteBackAt = 0;           // when (ms) the field came back from that link
    static constexpr u64 InviteToLink = 20000, ReplayFor = 30000;
    // Only the guest who ended the link themself gets that invite back. The partner said to have ended it: whatever comes next is
    // new. So is the same invite once the one held back has been gone for a while. Both used to stay hidden for those 30 s, and
    // the inviter read "turned down the request" when the time was up.
    static bool s_inviteTheyEnded = false;   // in that link the game said that the other side ended it
    static u64 s_replaySeenAt = 0;           // when (ms) the invite held back was last up (in the field)
    static constexpr u64 ReplayGone = 2000;
    static volatile bool s_holdPlaza = false;    // the game's invite screen is up with no card of ours: the Plaza card stays
    // The Plaza screen went (PlazaScreenUp) and no card came: logged once after a second (OnlinePlazaTakeLog).
    static u64 s_plazaGoneAt = 0;
    static bool s_plazaWasUp = false, s_cardSinceGone = false;
    static std::string s_logLine;
    static bool IsLinkScene(const std::string &scene)
    {
        return LinkGuard::IsTradeScene(scene) || scene == "NBR" || scene == "RegulationSelect" || scene == "TeamSelect" || scene == "Battle";
    }

    static void ResetSession(void)
    {
        s_lostCard = false;
        s_guests.clear();
        s_link = PlazaLink(); s_bannerUnread = 0; s_partner.clear(); s_rules.clear();
        s_tradeRisk = false;
        s_mode = OnlineMode::None;
        for (Captured &c : s_cap) c.seen = 0;
        for (GuestRow &g : s_guestRow) g.seen = 0;
        s_guestPage = GuestPage();
        s_inviteShown.clear(); s_inviteAccepted.clear();
        s_inviteShownAt = s_inviteBackAt = 0;
        s_inviteLink = s_inviteTheyEnded = false;
        s_replaySeenAt = 0;
        s_holdPlaza = false;
        s_plazaGoneAt = 0; s_plazaWasUp = false;
    }

    static bool PlazaScreenUp(void);

    static void ReadPlaza(PlazaView &v)
    {
        v.on = s_session;
        // The banner is only counted missing where it would be: the hub up, no card of ours or the game's prompt over it.
        const std::string conn = Read(SConnection);
        if (!conn.empty()) s_bannerUnread = 0;
        else if (PlazaScreenUp() && !OnlinePlazaShown() && !OnlineFlowShown()) s_bannerUnread++;
        s_link = PlazaConnectionPill(conn, s_link, s_bannerUnread);
        v.connection = s_link.pill;
        v.offline = s_link.offline;
        // The guest list is only laid out while its screen is open: keep the last one read.
        std::vector<std::pair<float, std::string>> rows;
        for (const GuestRow &g : s_guestRow)
            if (g.seen != 0 && s_tick - g.seen <= 10)
            {
                const std::string name = Text(g.text, 24);
                if (!name.empty()) rows.push_back({ g.y, name });
            }
        if (!rows.empty())
        {
            std::sort(rows.begin(), rows.end(), [](const auto &a, const auto &b) { return a.first > b.first; });   // layout y is up
            s_guests.clear();
            for (const auto &r : rows) s_guests.push_back(OnlineGuest{ r.second, std::string(), GuestState::Unknown });
        }
        v.guests = s_guests;
    }

    static void ReadInvite(InviteView &v)
    {
        v = InviteView();
        const std::string text = Read(SInvite);
        if (s_replaySeenAt != 0)
        {
            if (s_lastScene != "FieldRo") s_replaySeenAt = osGetTime();     // the Bag over the Plaza: the game shows no invite there
            else if (osGetTime() - s_replaySeenAt >= ReplayGone) s_replaySeenAt = s_inviteBackAt = 0;
        }
        if (!ParseInvite(text, v.inviter, v.mode)) { s_inviteTotal = 0; v = InviteView(); return; }
        // The replay of the invite accepted (s_inviteAccepted): no card; the Plaza card stays (s_holdPlaza).
        if (text == s_inviteAccepted && s_inviteBackAt != 0 && osGetTime() - s_inviteBackAt < ReplayFor)
        {
            s_inviteTotal = 0;
            v = InviteView();
            s_replaySeenAt = osGetTime();
            return;
        }
        s_inviteShown = text;
        s_inviteShownAt = osGetTime();
        v.on = true;
        s_mode = v.mode;
        s_partner = v.inviter;
        if (s_timeLabelSeen != 0 && s_tick - s_timeLabelSeen <= 10)
        {
            const std::string t = Read(STime);
            if (!t.empty() && t[0] >= '0' && t[0] <= '9')
            {
                v.left = std::atoi(t.c_str());
                s_inviteTotal = std::max(s_inviteTotal, v.left);   // the first value is the whole time
                v.total = s_inviteTotal;
            }
        }
        const std::string join = Read(SJoin);
        v.canJoin = join.find('Y') != std::string::npos;
        v.canDecline = kInviteBDeclines;
        v.canBlock = kInviteXBlockList;
    }

    static OnlineMessage ReadMessage(void)
    {
        std::string talk, t2, speaker;
        if (FieldDialogueLines(talk, t2, speaker)) talk += " " + t2;
        const std::string extra = Read(SExtra0) + " " + Read(SExtra1);
        const bool swapped = s_cap[S1b].y > s_cap[S1a].y;   // see OnlineNativeRead
        OnlineMessage m = ClassifyOnlineMessage(Read(SBlock), Read(swapped ? S1b : S1a), Read(swapped ? S1a : S1b), talk);
        if (m.wait == WaitKind::None && m.error == ErrorKind::None)
            m = ClassifyOnlineMessage(extra, "", "", "");
        return m;
    }

    // The game's words when the other side ends a link: the lobby's "Ending communication..." with "The battle will end" under it,
    // or "because somebody ended communication", the trade's "... has ended the trade" and "... chose to quit". The player who
    // ends it gets none of them.
    static bool PartnerEnded(const OnlineMessage &m)
    {
        if (m.wait == WaitKind::PartnerStopped) return true;
        const std::string l = Lower(Read(SBlock) + "\n" + Read(S1a) + " " + Read(S1b) + "\n" + Read(S1b) + " " + Read(S1a));
        return Has(l, "somebody ended communication") || Has(l, "has ended the trade") || Has(l, "chose to quit");
    }

    static void ReadWait(const OnlineMessage &m, WaitView &v)
    {
        v = WaitView();
        if (m.wait == WaitKind::None) { s_waitKind = WaitKind::None; return; }
        const u64 now = osGetTime();
        if (m.wait != s_waitKind) { s_waitKind = m.wait; s_waitSince = now; }
        if (m.mode != OnlineMode::None) s_mode = m.mode;
        v.on = true;
        v.kind = m.wait;
        v.mode = s_mode;
        v.partner = m.name.empty() ? s_partner : m.name;
        // The rules line is a battle's: a trade after a battle in the same Plaza visit kept
        // "Double Battle" under its wait card (Thor, gate 18 Dec).
        v.rules = s_mode == OnlineMode::Battle ? s_rules : std::string();
        // No step reports its progress: the bar fills with the time the step has been up, easing
        // towards 90 % (a step that takes long never looks done), whole seconds only.
        const float secs = (float)((now - s_waitSince) / 1000);
        v.progress = 0.15f + 0.75f * (1.f - std::exp(-secs / 5.f));
        v.canCancel = kWaitBCancels;
    }

    static void ReadError(const OnlineMessage &m, ErrorView &v)
    {
        v = ErrorView();
        if (m.error == ErrorKind::None) return;
        v.on = true;
        v.kind = m.error;
        v.mode = s_mode;
        v.partner = m.name.empty() ? s_partner : m.name;
        // "Nothing was traded" only when nothing could have been: a battle never moves Pokémon,
        // and otherwise no scene but the Plaza and the battle lobby was seen since the Plaza.
        // A trade scene this session (or in the last minute) always wins, so a mode left
        // at Battle from an earlier link, or a session restarted under the message, can't claim it.
        v.safe = LinkGuard::SafeToClaim(v.mode == OnlineMode::Battle, s_tradeRisk, s_tradeSceneAt, s_tick);
        v.askRetry = Fresh(SCmd0) && Fresh(SCmd1);
    }

    // --- The layer ---
    enum class Card : u8 { None, Plaza, Invite, Wait, Error };
    struct Cards
    {
        Card card = Card::None;
        PlazaView plaza;
        InviteView invite;
        WaitView wait;
        ErrorView error;
        std::string key;
    };
    static Cards s_now, s_draw;
    static Mutex s_lock;
    static bool s_dirty = false;
    // The cards and the Plaza card are each drawn on two wide half-height layers (UI/SplitLayer):
    // the host dims everything behind a layer of 360 x 200 or more as a modal menu (nearly
    // opaque), which hid the Plaza the mockups keep in view (Thor, 17 Dec). Wide: each half draws
    // across the whole 16:9 picture in design px, clipped only top and bottom.
    static UI::SplitLayer s_cards, s_plazaLayer;
    static u32 s_plazaLayerKey = 0xFFFFFFFFu, s_behindKey = 0;
    static u32 s_plazaUpAt = 0;                   // drawing thread: when the Plaza card came up
    static bool s_plazaUp = false;
    static Screens::CallClock s_callClock;         // drawing thread: Alola Edge / Honeycomb, how long ours has been up
    static u32 s_callUpAt = 0, s_callCardAt = 0, s_callLook = 0;
    static Card s_callCard = Card::None;
    static bool s_callMoving = false;
    static bool s_cardUp = false;                 // drawing thread: a card of ours covers the Plaza
    static std::vector<T::PromptHit> s_hits;      // under s_lock
    static PlazaView s_plazaDraw, s_plazaOsd;     // for FestivalPlazaScreen (s_plazaOsd: drawing thread)
    static volatile u32 s_plazaKey = 1;
    static volatile bool s_shown = false;
    static volatile bool s_takesTaps = false;
    static constexpr u32 TouchOwner = 1u << 15;   // CursorHideTouch: our cards (bits 1..8192 are taken)

    static std::string KeyOf(const Cards &c)
    {
        std::string k(1, (char)('0' + (int)c.card));
        switch (c.card)
        {
        case Card::Plaza: k += std::to_string(PlazaKey(c.plaza)); break;
        case Card::Invite:
            k += c.invite.inviter + "|" + std::to_string((int)c.invite.mode) + "|" + std::to_string(c.invite.left) + "|"
               + std::to_string(c.invite.total) + (c.invite.canJoin ? "J" : "");
            break;
        case Card::Wait:
            k += std::to_string((int)c.wait.kind) + c.wait.partner + "|" + c.wait.rules + "|" + std::to_string((int)(c.wait.progress * 100))
               + std::to_string((int)c.wait.mode);
            break;
        case Card::Error:
            k += std::to_string((int)c.error.kind) + c.error.partner + (c.error.safe ? "S" : "") + (c.error.askRetry ? "R" : "") + std::to_string((int)c.error.mode);
            break;
        default: break;
        }
        return k;
    }

    void OnlinePlazaUpdate(const std::string &scene, u32 sceneManager)
    {
        s_tick = s_tick + 1;
        // The session: from the Plaza until the field shows again without it (a link battle's
        // scenes in between keep it). Checked every 30 frames (16 reads of the scene manager).
        if (scene == "FieldRo" && ++s_plazaCheck >= 30)
        {
            s_plazaCheck = 0;
            const bool plaza = FestivalPlazaDetected(sceneManager, scene);
            if (plaza && !s_session) { ResetSession(); s_session = true; }
            s_plazaMisses = plaza ? 0 : s_plazaMisses + 1;
            if (s_plazaMisses >= 2 && s_session) { s_session = false; ResetSession(); }
        }
        if (scene != s_lastScene)
        {
            // Scenes that can't trade: the Plaza (field), the battle lobby and its rules / team
            // screens, the battle. Anything else (the trade box, the trade scene) might have.
            static const char *const safe[] = { "FieldRo", "NBR", "RegulationSelect", "TeamSelect", "main:006481A0", "Battle", "" };
            bool known = false;
            for (const char *s : safe) known = known || scene == s;
            if (s_session && !known) s_tradeRisk = true;
            s_lastScene = scene;
            if (!scene.empty())
            {
                // The normal end goes Battle -> SequencePlayer -> the video question -> NBR.
                if (s_session && scene == "FieldRo" && s_realScene == "Battle") { s_lostCard = true; s_lostMode = OnlineMode::Battle; }
                // A trade box always says something before the field (the quit question, the
                // partner's "chose to quit"): straight back with nothing said is a lost link
                // (the partner cut on the offer screen, gate 18 Dec).
                if (scene == "Box") OnlineFlowClearBoxNotice();
                // A link scene right after an invite's card: that invite was accepted. The field back from that link: its
                // replay may come.
                if (s_session && IsLinkScene(scene) && !s_inviteShown.empty() && osGetTime() - s_inviteShownAt < InviteToLink)
                {
                    s_inviteAccepted = s_inviteShown;
                    s_inviteShown.clear();
                    s_inviteLink = true;
                    s_inviteTheyEnded = false;
                    s_inviteBackAt = s_replaySeenAt = 0;
                }
                if (scene == "FieldRo" && s_realScene != "FieldRo" && s_inviteLink)
                {
                    s_inviteLink = false;
                    s_inviteBackAt = s_inviteTheyEnded ? 0 : osGetTime();
                }
                // The trade scenes never lead to the field on their own either (P2PTrade, the
                // evolution and its Pokedex entry, then the box); main:0064787C is the scene the
                // trade animation hands over to (Mac, partner cut mid-animation, gate 18 Dec).
                const bool fromTrade = s_realScene == "P2PTrade" || s_realScene == "Evolution" || s_realScene == "Zukan"
                                       || s_realScene == "main:0064787C";
                if (s_session && scene == "FieldRo" && ((s_realScene == "Box" && !OnlineFlowBoxNotice()) || fromTrade))
                {
                    s_lostCard = true;
                    s_lostMode = OnlineMode::Trade;
                }
                s_realScene = scene;
            }
        }
        if (s_session && LinkGuard::IsTradeScene(scene)) s_tradeSceneAt = s_tick;
        if (s_session)
        {
            const std::string partner = Read(SPartner), invitee = Read(SInvitee), rules = Read(SRules);
            if (!partner.empty()) s_partner = partner;
            else if (!invitee.empty()) s_partner = invitee;
            if (!rules.empty()) s_rules = rules;
            if (Has(Lower(rules), "battle") && s_mode == OnlineMode::None) s_mode = OnlineMode::Battle;
        }

        Cards now;
        PlazaView plaza;
        if (s_preview != Preview::Off)
        {
            const u64 t = (osGetTime() - s_previewSince) / 1000;
            switch (s_preview)
            {
            case Preview::Plaza:  now.card = Card::Plaza; now.plaza = SamplePlaza(); break;
            case Preview::Invite: now.card = Card::Invite; now.invite = SampleInvite(15 - (int)(t % 16)); break;
            case Preview::Wait:
                now.card = Card::Wait;
                now.wait = SampleWait(WaitKind::SendingRules, 0.15f + 0.75f * (1.f - std::exp(-(float)t / 5.f)));
                break;
            case Preview::Ending:
                now.card = Card::Wait;
                now.wait = SampleWait(WaitKind::PartnerStopped, 0.15f + 0.75f * (1.f - std::exp(-(float)t / 5.f)));
                break;
            default:              now.card = Card::Error; now.error = SampleError(); break;
            }
        }
        else if (s_session && UI::Record::HostActive())
        {
            ReadPlaza(plaza);
            // On the way to the Internet there is no partner and no link: its "Connecting. Please stand by..." read as our
            // "Waiting for your partner" card. OnlineFlow says why it can't work instead.
            const OnlineMessage m = OnlineInternetScene(scene) ? OnlineMessage() : ReadMessage();
            if (s_inviteLink && PartnerEnded(m)) s_inviteTheyEnded = true;
            ReadError(m, now.error);
            ReadWait(m, now.wait);
            ReadInvite(now.invite);
            now.card = now.error.on ? Card::Error : now.wait.on ? Card::Wait : now.invite.on ? Card::Invite : Card::None;
            if (s_lostCard && now.card == Card::None && scene == "FieldRo")
            {
                now.error = ErrorView();
                now.error.on = true;
                now.error.kind = ErrorKind::Lost;
                now.error.mode = s_lostMode;
                now.error.partner = s_partner;
                now.error.safe = LinkGuard::SafeToClaim(s_lostMode == OnlineMode::Battle, s_tradeRisk, s_tradeSceneAt, s_tick);
                now.card = Card::Error;
            }
        }
        // The lost card is ours alone: A / B (or a tap on its chip) closes it, and the keys stay
        // away from the field (A would talk to whoever stands in front).
        const bool lostUp = s_lostCard && now.card == Card::Error && now.error.kind == ErrorKind::Lost && !now.error.askRetry
                            && scene == "FieldRo";
        if (lostUp != s_lostCapturing)
        {
            if (lostUp) InputCaptureBegin((u32)(Key::A | Key::B), false, false, CaptureOnlinePlaza);
            else InputCaptureEnd(CaptureOnlinePlaza);
            s_lostCapturing = lostUp;
        }
        if (lostUp && (CaptureRealPressed() & (u32)(Key::A | Key::B)) != 0) s_lostCard = false;
        // The game's invite screen (its message, or its Time Left) with no card of ours over it: an invite we hold back (the
        // replay) or can't read. The game took its Plaza screen away for it; ours stays, so the player is never left with
        // neither. Its keys stay the game's (Y joins the invite, B as the game has it): nothing here takes them.
        const bool inviteScreen = Fresh(SInvite) || (s_timeLabelSeen != 0 && s_tick - s_timeLabelSeen <= 10);
        s_holdPlaza = s_preview == Preview::Off && s_session && scene == "FieldRo" && now.card == Card::None && inviteScreen
                      && !OnlineFlowShown();
        // The Plaza screen went in the Plaza field and no card came within a second: which texts were there, and the scene
        // (no names, no text). Another scene (the Bag, the party) has its own screens.
        {
            const bool up = PlazaScreenUp();
            const u64 ms = osGetTime();
            if (s_session && s_plazaWasUp && !up) { s_plazaGoneAt = ms; s_cardSinceGone = false; }
            if (up || !s_session || scene != "FieldRo") s_plazaGoneAt = 0;
            s_plazaWasUp = up;
            if (now.card != Card::None || OnlineFlowShown() || OnlineBattleShown() || OnlineTradeShown()) s_cardSinceGone = true;
            if (s_plazaGoneAt != 0 && ms - s_plazaGoneAt >= 1000)
            {
                if (!s_cardSinceGone)
                {
                    std::string fresh;
                    for (int i = 0; i < SlotCount; i++)
                        if (Fresh((Slot)i)) fresh += std::string(fresh.empty() ? "" : " ") + SlotNames[i];
                    if (s_timeLabelSeen != 0 && s_tick - s_timeLabelSeen <= 10) fresh += std::string(fresh.empty() ? "" : " ") + "timeLabel";
                    s_logLine = "online: Plaza screen gone 1 s, no card: scene " + scene + ", fresh: " + (fresh.empty() ? "none" : fresh)
                              + (s_holdPlaza ? ", Plaza card kept" : "");
                }
                s_plazaGoneAt = 0;
            }
        }
        now.key = KeyOf(now);
        const u32 plazaKey = PlazaKey(plaza);
        if (now.key != s_now.key || plazaKey != s_plazaKey)
        {
            s_lock.Lock();
            if (now.key != s_now.key) { s_draw = s_now = now; s_dirty = true; }
            s_plazaDraw = plaza;
            s_plazaKey = plazaKey;
            s_lock.Unlock();
        }
        s_shown = now.card != Card::None;

        // Taps on our prompts and buttons (phones, Mac): as if the button were pressed; the game
        // (or FestivalPlazaScreen) does the rest.
        s_lock.Lock();
        const bool prompts = s_shown && !s_hits.empty();
        const std::vector<T::PromptHit> hits = prompts ? s_hits : std::vector<T::PromptHit>();
        s_lock.Unlock();
        const bool takes = prompts && UI::Record::HostTapsOnPicture() && GetPanelMode() == PanelMode::Off;     // not under the game's own screen
        s_takesTaps = takes;
        CursorHideTouch(TouchOwner, takes);
        static bool s_was = false;
        u32 tx = 0, ty = 0;
        const bool touching = CaptureRealTouch(tx, ty);
        if (touching && !s_was && takes)
        {
            float fx, fy;
            TouchToLayer(tx, ty, fx, fy);
            T::Button b;
            if (T::HitPrompt(hits, (s32)fx, (s32)fy, b))
            {
                const u32 k = b == T::Button::A ? (u32)Key::A : b == T::Button::B ? (u32)Key::B : b == T::Button::X ? (u32)Key::X
                            : b == T::Button::Y ? (u32)Key::Y : b == T::Button::L ? (u32)Key::L : b == T::Button::Select ? (u32)Key::Select : 0u;
                if (s_lostCapturing) s_lostCard = false;   // ours: nothing for the game
                else if (k != 0) ButtonsPress(k, 3);
            }
        }
        s_was = touching;
    }

    bool OnlinePlazaShown(void) { return s_shown; }
    std::string OnlinePlazaTakeLog(void)
    {
        std::string out;
        out.swap(s_logLine);
        return out;
    }
    bool OnlinePlazaTakesTaps(void) { return s_takesTaps; }
    bool OnlineSessionActive(void) { return s_session; }

    bool OnlineNativeRead(OnlineNativeText &out)
    {
        out = OnlineNativeText();
        if (!s_session) return false;
        auto button = [](Slot slot, std::vector<OnlineNativeButton> &list)
        {
            const std::string t = Read(slot);
            if (!t.empty()) list.push_back(OnlineNativeButton{ t, s_cap[slot].x, s_cap[slot].y });
        };
        auto byHeight = [](std::vector<OnlineNativeButton> &list)
        {
            std::sort(list.begin(), list.end(), [](const OnlineNativeButton &a, const OnlineNativeButton &b) { return a.y > b.y; });
        };
        out.msgB = Read(SMsgB);
        out.msgC = Read(SMsgC);
        out.block = Read(SBlock);
        out.line1a = Read(S1a);
        out.line1b = Read(S1b);
        // The window scrolls a long message by swapping its two lines' places (1a goes below
        // 1b): top line first, or "Decide myself. Pok�mon Sun or ..." reads backwards.
        if (s_cap[S1b].y > s_cap[S1a].y) std::swap(out.line1a, out.line1b);
        out.notice = Read(SNotice);
        for (int i = 0; i < 3; i++) button((Slot)(SBtnB0 + i), out.plazaB);
        for (int i = 0; i < 4; i++) button((Slot)(SBtnC0 + i), out.plazaC);
        for (int i = 0; i < 3; i++) button((Slot)(SNbrS0 + i), out.nbr);
        {
            // The team button: "Participating team" with the team under it, one choice.
            const std::string head = Read(SNbrL2a), value = Read(SNbrL2b);
            if (!head.empty())
                out.nbr.push_back(OnlineNativeButton{ value.empty() ? head : head + ": " + value, s_cap[SNbrL2a].x, s_cap[SNbrL2a].y });
        }
        button(SNbrGreen0, out.nbr);
        button(SNbrGreen1, out.nbr);
        // Both or neither: Button_00 > Main > TextBox_00 is also the hub's connection line.
        if (!Read(SVid0).empty() && !Read(SVid1).empty())
        {
            button(SVid0, out.video);
            button(SVid1, out.video);
        }
        button(SCmd0, out.commands);
        button(SCmd1, out.commands);
        byHeight(out.commands);
        byHeight(out.plazaB);
        byHeight(out.plazaC);
        byHeight(out.nbr);
        byHeight(out.video);
        for (const GuestRow &g : s_guestRow)
            if (g.seen != 0 && s_tick - g.seen <= 3)
            {
                const std::string name = Text(g.text, 24);
                if (!name.empty()) out.guests.push_back(OnlineNativeButton{ name, g.x, g.y });
            }
        byHeight(out.guests);
        out.noGuests = out.guests.empty() && s_guestPage.Nobody(s_tick);
        out.pickTime = Read(SPickTime);
        // Kept for the session (the pick screen comes after NBR's top screen is gone).
        auto kept = [](Slot slot) { return s_cap[slot].seen != 0 ? Text(Buf(slot), Cap(slot)) : std::string(); };
        out.lobbyType = kept(SLobbyType);
        out.lobbyRule = kept(SLobbyRule);
        out.lobbyCount = kept(SLobbyCount);
        out.lobbyLevel = kept(SLobbyLevel);
        return true;
    }

    PlazaView OnlinePlazaSnapshot(void)
    {
        // Drawing thread: never wait on the plugin thread; the last copy stands if it is busy.
        if (!s_lock.TryLock())
        {
            s_plazaOsd = s_plazaDraw;
            s_lock.Unlock();
        }
        return s_plazaOsd;
    }

    u32 OnlinePlazaKey(void) { return s_plazaKey; }

    static bool PlazaScreenUp(void)
    {
        const char *drawn = SubScreenDrawn();
        return drawn != nullptr && std::strcmp(drawn, "festival-plaza") == 0;
    }

    // The Plaza card (mockup 01) while the Plaza screen is up and no card of ours covers it (a
    // card draws the Plaza again, dimmed, itself). Taps: FestivalPlazaScreen lays the same card out
    // for its prompt hits.
    static void DrawPlazaLayer(const UI::Surface &fb)
    {
        // A battle or trade screen of ours owns the whole screen (the game can still report the
        // Plaza sub screen under the rules, team and trade box screens).
        if (s_cardUp || !(PlazaScreenUp() || s_holdPlaza) || OnlineBattleShown() || OnlineTradeShown())
        {
            s_plazaLayer.Hide();
            s_plazaLayerKey = 0xFFFFFFFFu;
            s_plazaUp = false;
            return;
        }
        PlazaView v = OnlinePlazaSnapshot();
        v.held = s_holdPlaza && !PlazaScreenUp();
        u32 key = PlazaKey(v);
        s_plazaLayer.wide = true;
        const u32 now = (u32)osGetTime();
        if (!s_plazaUp) s_plazaUpAt = now;
        s_plazaUp = true;
        if (Screens::PlazaIsStyled())
        {
            // Alola Edge / Honeycomb: comes in, then stays still.
            const Screens::PlazaClock clock = Screens::PlazaClockAt(now, s_plazaUpAt);
            key = (key ^ Screens::PlazaLookKey()) * 16777619u;
            if (Screens::PlazaMoving(v, clock)) key = (key ^ now) * 16777619u;
            s_plazaLayer.Present(fb, key != s_plazaLayerKey, 0, [&](UI::Canvas &canvas, int) { Screens::DrawPlazaStyled(canvas, v, Screens::PlazaIsHoney(), clock); });
            s_plazaLayerKey = key;
            return;
        }
        s_plazaLayer.Present(fb, key != s_plazaLayerKey, 0, [&](UI::Canvas &canvas, int) { DrawPlaza(canvas, v); });
        s_plazaLayerKey = key;
    }

    // Alola Edge / Honeycomb: whether the card has to be drawn again: it moves (and once more after that), or the look changed.
    // A card that says something new stays where it is; only another kind of card comes in.
    static bool CallTick(Card card)
    {
        const bool styled = card != Card::None && Screens::PlazaIsStyled();
        const u32 now = (u32)osGetTime(), look = styled ? Screens::PlazaLookKey() : 0;
        if (styled && s_callCard == Card::None) s_callUpAt = now;
        if (styled && s_callCard != card) s_callCardAt = now;
        s_callCard = styled ? card : Card::None;
        s_callClock.page = Screens::PlazaClockAt(now, s_callUpAt);
        s_callClock.card = Screens::PlazaClockAt(now, s_callCardAt);
        const bool moving = styled && Screens::CallMoving(s_callClock), again = moving || s_callMoving || look != s_callLook;
        s_callMoving = moving;
        s_callLook = look;
        return again;
    }

    bool OnlinePlazaOnScreen(const Screen &screen)
    {
        if (!screen.IsTop) return false;
        if (!UI::Record::HostActive())
        {
            s_cards.Hide();
            s_plazaLayer.Hide();
            s_cardUp = false;
            return false;
        }
        const UI::Surface fb = SurfaceFromScreen(screen);
        if (!s_lock.TryLock())
        {
            s_cardUp = s_draw.card != Card::None;
            const bool again = CallTick(s_draw.card);
            if (!s_cardUp)
                s_cards.Hide();
            else
            {
                // What the card is drawn over: the Plaza again at .30 when the Plaza screen is up
                // (and in a preview, as the mockups); the 17 ending card never draws it.
                PlazaView behind;
                bool hasBehind = false;
                if (s_preview != Preview::Off) { behind = SamplePlaza(); hasBehind = true; }
                else if (PlazaScreenUp()) { behind = s_plazaDraw; hasBehind = true; }
                const u32 behindKey = hasBehind ? PlazaKey(behind) : 0;
                const PlazaView *under = hasBehind ? &behind : nullptr;
                std::vector<T::PromptHit> hits;
                bool drew = false;
                s_cards.wide = true;
                s_cards.Present(fb, s_dirty || again || behindKey != s_behindKey, 1, [&](UI::Canvas &canvas, int i) {
                    // Both halves lay out the whole card (so the hits are complete); each keeps
                    // only its own half.
                    T::CapturePrompts(i == 0 ? &hits : nullptr);
                    const bool styled = Screens::PlazaIsStyled(), honey = Screens::PlazaIsHoney();
                    switch (s_draw.card)
                    {
                    case Card::Plaza:
                        if (styled) Screens::DrawPlazaStyled(canvas, s_draw.plaza, honey, Screens::PlazaClock());
                        else DrawPlaza(canvas, s_draw.plaza);
                        break;
                    case Card::Invite:
                        if (styled) Screens::DrawInviteStyled(canvas, s_draw.invite, under, honey, s_callClock);
                        else DrawInvite(canvas, s_draw.invite, under);
                        break;
                    case Card::Wait:
                        if (styled) Screens::DrawWaitStyled(canvas, s_draw.wait, under, honey, s_callClock);
                        else DrawWait(canvas, s_draw.wait, under);
                        break;
                    case Card::Error:
                        if (styled) Screens::DrawErrorStyled(canvas, s_draw.error, under, honey, s_callClock);
                        else DrawError(canvas, s_draw.error, under);
                        break;
                    default: break;
                    }
                    T::CapturePrompts(nullptr);
                    if (i == 0) drew = true;
                });
                if (drew) s_hits = hits;
                s_behindKey = behindKey;
            }
            s_dirty = false;
            s_lock.Unlock();
        }
        DrawPlazaLayer(fb);
        return false;
    }

    bool OnlinePlazaCommand(const std::string &line, std::string &out)
    {
        if (line.compare(0, 8, "preview ") == 0)
        {
            const std::string what = line.substr(8);
            const Preview p = what == "plaza" ? Preview::Plaza : what == "invite" ? Preview::Invite : what == "wait" ? Preview::Wait
                            : what == "ending" ? Preview::Ending : what == "error" ? Preview::Error : Preview::Off;
            if (p == Preview::Off && what != "off") return false;
            s_previewSince = osGetTime();
            s_preview = p;
            out = "online: preview " + what + (UI::Record::HostActive() ? "" : " (needs the HD host: nothing shows natively)");
            return true;
        }
        if (line == "status")
        {
            out = std::string("online: session ") + (s_session ? "on" : "off") + ", mode " + std::to_string((int)s_mode)
                + ", partner '" + s_partner + "', rules '" + s_rules + "', trade risk " + (s_tradeRisk ? "yes" : "no")
                + ", trade scene " + (s_tradeSceneAt == 0 ? std::string("never") : std::to_string((s_tick - s_tradeSceneAt) / 60) + " s ago")
                + ", card " + std::to_string((int)s_now.card) + ", guests " + std::to_string(s_guests.size())
                + ", guest page " + (s_guestPage.Nobody(s_tick) ? "empty" : s_guestPage.Up(s_tick) ? "up" : "no");
            for (int i = 0; i < SlotCount; i++)
                if (s_cap[i].seen != 0)
                    out += std::string("\n  ") + SlotNames[i] + (Fresh((Slot)i) ? " (now)" : " (old)") + Utils::Format(" (%.0f,%.0f)", (double)s_cap[i].x, (double)s_cap[i].y) + ": '" + Text(Buf(i), Cap(i)) + "'";
            for (const OnlineGuest &g : s_guests) out += "\n  guest: " + g.name;
            return true;
        }
        return false;
    }
#endif
}
