#include "Screens/TeamSelect.hpp"

#include <algorithm>
#include <cmath>

#include "Lang.hpp"
#include "UI/IconService.hpp"
#include "UI/Layout.hpp"
#include "UI/PokeIcons.hpp"
#include "UI/Theme.hpp"

namespace OneScreen
{
    namespace T = UI::Theme;

    static std::string Lower(const std::string &s)
    {
        std::string out = s;
        for (char &c : out)
            if (c >= 'A' && c <= 'Z') c = (char)(c - 'A' + 'a');
        return out;
    }

    int TeamNeed(const std::string &rules)
    {
        const std::string s = Lower(rules);
        auto has = [&](const char *w) { return s.find(w) != std::string::npos; };
        // en, fr, de, es, it (the game's own text; Japanese / Korean / Chinese fall to 6).
        if (has("royal") || has("royale") || has("reale")) return 3;
        if (has("multi")) return 2;
        if (has("double") || has("doppel") || has("doble") || has("doppi")) return 4;
        if (has("single") || has("simple") || has("einzel") || has("individual") || has("singol")) return 3;
        return 6;
    }

    std::string TeamCountText(int count, int need)
    {
        if (need <= 0) return std::string();
        const int have = std::max(0, std::min(count, need));
        return Lang::Fill(TR("online.tsel.count", "{count}/{need}", "Team select: chip, Pok\xC3\xA9mon of this team the mode takes, like 3/3. Max 8"),
                          { { "count", std::to_string(have) }, { "need", std::to_string(need) } });
    }

    int TeamRingStep(const std::vector<TeamSlot> &ring, int prev, const std::string &name, bool unset, int dir, bool partyWord)
    {
        const int n = (int)ring.size();
        if (n == 0) return -1;
        std::vector<int> match;
        for (int i = 0; i < n; i++)
            if (unset ? ring[i].name.empty() : ring[i].name == name) match.push_back(i);
        if (match.size() == 1) return match[0];
        if (match.empty() && !unset && partyWord && name.find_first_not_of("0123456789") != std::string::npos)
            for (int i = 0; i < n; i++)
                if (ring[i].box == PartyTeam) return i;
        if (match.empty() && !unset && name.find_first_not_of("0123456789") == std::string::npos)
            for (int i = 0; i < n; i++)
                if (ring[i].qr) return i;
        if (match.empty() || prev < 0 || prev >= n) return match.empty() ? -1 : match[0];
        // Several (unset teams): the one the turn reaches first.
        int best = -1, bestCost = 1 << 30;
        for (int i : match)
        {
            const int fwd = ((i - prev) % n + n) % n, back = ((prev - i) % n + n) % n;
            int cost;
            if (dir > 0) cost = fwd == 0 ? n : fwd;
            else if (dir < 0) cost = back == 0 ? n : back;
            else cost = std::min(fwd == 0 ? n : fwd, back == 0 ? n : back) * 2 + (fwd <= back ? 0 : 1);
            if (cost < bestCost) { bestCost = cost; best = i; }
        }
        return best;
    }

    void PickMatch(const std::string tiles[6], const std::string team[6], int teamCount, int of[6])
    {
        bool taken[6] = {};
        for (int i = 0; i < 6; i++)
        {
            of[i] = i < teamCount && !tiles[i].empty() && team[i] == tiles[i] ? i : -1;
            if (of[i] >= 0) taken[i] = true;
        }
        for (int i = 0; i < 6; i++)
            for (int k = 0; k < teamCount && k < 6 && of[i] < 0 && !tiles[i].empty(); k++)
                if (!taken[k] && team[k] == tiles[i])
                {
                    of[i] = k;
                    taken[k] = true;
                }
    }

#if SD_TEAM_CAROUSEL
    static const UI::Color Dim = UI::Rgb(0xA8, 0xB6, 0xCC);

    // The words (the same as the new looks', Screens/TreeStyled.cpp).
    static const char *SaySelect(void) { return TR("team.tsel.title", "Please select a Battle Team.", "Team select: the line under the title (the game's own text replaces it when read)."); }
    static const char *SayQr(void) { return TR("team.tsel.qr", "Scan a QR Code", "Team select: the card for a rental team from a QR Code (the game's own words). Max 20"); }
    static const char *SayNoTeam(void) { return TR("team.tsel.none", "No team", "Team select: the card's title for an unset team. Max 20"); }
    static std::string SayQrBody(void) { return UI::Theme::KeyText(TR("team.tsel.qrbody", "Use a Rental Team: press {a} to scan its QR Code.", "Team select: card text on the QR Code card, up to 2 lines; {a} is the button A")); }
    static const char *SayRegister(void) { return TR("team.tsel.register", "Register a team in the PC's Battle Box.", "Team select: card text for an unset team, up to 2 lines"); }
    static const char *SayEmpty(void) { return TR("team.tsel.empty", "This team is empty.", "Team select: card text for a team with no Pok\xC3\xA9mon, up to 2 lines"); }
    static const char *SayLevel(void) { return TR("mon.level", "Lv. {level}", "Level on plates and cards; {level} a number. Max 8"); }
    static const char *SayStart(void) { return TR("prompt.confirm", "Confirm", "Button hint beside A: confirm. Max 10"); }
    static const char *SaySwitch(void) { return TR("prompt.switch", "Switch", "Button hint beside A in battle: switch to this Pok\xC3\xA9mon. Max 10"); }
    static const char *SayBack(void) { return TR("prompt.back", "Back", "Button hint beside B: go back. Max 10"); }

    static void Question(UI::Canvas &canvas, const TeamView &t, const UI::Rect &area)
    {
        // Our own screen under the game's question: dimmed, and its prompts aren't drawn.
        canvas.FillRect(area, UI::Rgb(0x04, 0x0A, 0x16, 0x90));
        const s32 n = (s32)t.choices.size();
        const s32 w = std::min<s32>(220, area.w - 40);
        const UI::Rect card = { area.x + (area.w - w) / 2, area.y + 66, w, 58 + n * 28 };
        T::DrawSurface(canvas, card, 12);
        T::TextStyle q;
        q.color = T::WindowText;
        q.align = UI::Align::Center;
        q.fit = true;
        T::DrawText(canvas, t.ask1, UI::Rect{ card.x + 8, card.y + 8, card.w - 16, 20 }, q);
        T::DrawText(canvas, t.ask2, UI::Rect{ card.x + 8, card.y + 28, card.w - 16, 20 }, q);
        for (s32 i = 0; i < n; i++)
        {
            const UI::Rect r = { card.x + 30, card.y + 54 + i * 28, card.w - 60, 24 };
            canvas.FillRoundRect(r, 9, T::SurfaceRaised);
            canvas.StrokeRoundRect(r, 9, T::SurfaceEdge, 1);
            if (i == t.choice)
            {
                canvas.Tag(642, 110);
                canvas.StrokeRoundRect(UI::Inset(r, -1), 10, T::SunGold, 2);
            }
            T::TextStyle text;
            text.color = T::WindowText;
            text.align = UI::Align::Center;
            text.fit = true;
            T::DrawText(canvas, t.choices[i], UI::Rect{ r.x + 4, r.y + 2, r.w - 8, 20 }, text);
        }
    }

    // A neighbour team: a dimmed stub with the arrow that turns to it and a dot per Pokémon.
    static void Stub(UI::Canvas &canvas, const UI::Rect &r, bool left, const TeamSlot *slot)
    {
        if (r.w < 14) return;
        canvas.FillRoundRect(r, 10, UI::Rgb(0x1A, 0x2A, 0x44, 0xE0));
        canvas.StrokeRoundRect(r, 10, T::SurfaceEdge, 1);
        const float mx = (float)r.x + r.w / 2.f, my = (float)r.y + r.h / 2.f;
        if (left) canvas.FillTriangle(mx - 6.f, my, mx + 5.f, my - 9.f, mx + 5.f, my + 9.f, Dim);
        else canvas.FillTriangle(mx + 6.f, my, mx - 5.f, my - 9.f, mx - 5.f, my + 9.f, Dim);
        if (slot == nullptr) return;
        // Up to three under the arrow, the rest over it.
        const int dots = std::min(slot->count, 6), below = std::min(dots, 3), above = dots - below;
        const s32 room = r.h / 2 - 16 - 6;          // each side of the arrow, inside the stub
        const s32 step = std::min<s32>(8, (room - 5) / 2);
        if (step < 6) return;
        for (int k = 0; k < below; k++)
            canvas.FillRoundRect(UI::Rect{ (s32)mx - 2, (s32)my + 16 + k * step, 5, 5 }, 2, Dim);
        for (int k = 0; k < above; k++)
            canvas.FillRoundRect(UI::Rect{ (s32)mx - 2, (s32)my - 21 - k * step, 5, 5 }, 2, Dim);
    }

    void DrawTeamSelect(UI::Canvas &canvas, const TeamView &t, const UI::Rect &area, float slide)
    {
        const s32 W = area.w, ax = area.x, ay = area.y;
        canvas.FillRect(area, UI::Rgb(0x0E, 0x1B, 0x2E));

        // The count chip at the top right, then the facility in what's left of the line.
        const std::string chip = t.qr ? std::string() : TeamCountText(t.unset ? 0 : t.count, t.need);
        s32 chipW = 0;
        if (!chip.empty())
        {
            chipW = T::MeasureText(chip, T::TextSize::Body) + 18;
            const bool full = std::min(t.unset ? 0 : t.count, t.need) >= t.need;
            const UI::Rect r = { ax + W - 16 - chipW, ay + 9, chipW, 22 };
            canvas.FillRoundRect(r, 11, full ? T::SunGold : UI::Rgb(0x6A, 0x2E, 0x38));
            T::TextStyle c;
            c.color = full ? UI::Rgb(0x1A, 0x14, 0x05) : T::WindowText;
            c.align = UI::Align::Center;
            c.fit = true;
            T::DrawText(canvas, chip, UI::Rect{ r.x + 2, r.y + 1, r.w - 4, 20 }, c);
        }
        T::TextStyle brand;
        brand.color = T::WindowText;
        brand.fit = true;
        T::DrawText(canvas, t.facility, UI::Rect{ ax + 16, ay + 10, W - 32 - (chipW ? chipW + 8 : 0), 20 }, brand);
        T::TextStyle head;
        head.size = T::TextSize::Small;
        head.color = Dim;
        const std::string message = t.message.empty()
            ? std::string(SaySelect())
            : t.message;
        const std::vector<std::string> lines = T::WrapText(message, W - 32, T::TextSize::Small, 2);
        const s32 lh = std::max<s32>(15, T::LineHeight(T::TextSize::Small));
        for (size_t i = 0; i < lines.size(); i++)
            T::DrawText(canvas, lines[i], UI::Rect{ ax + 16, ay + 30 + (s32)i * lh, W - 32, lh }, head);

        // The carousel: the middle team's card, stubs for the teams either side.
        const s32 py = ay + area.h - 8 - T::PromptHeight;
        const s32 top = ay + 30 + (s32)lines.size() * lh + 4;
        const s32 bottom = py - 14;             // the position dots between the card and the prompts
        const s32 cw = std::min<s32>(260, W - 68);
        const UI::Rect card = { ax + (W - cw) / 2, top, cw, bottom - top };
        const int n = (int)t.ring.size();
        const bool placed = n > 0 && t.index >= 0 && t.index < n;
        // The list stops at both ends (no wrap): no stub past the first or the last card.
        const TeamSlot *prev = placed && t.index > 0 ? &t.ring[t.index - 1] : nullptr;
        const TeamSlot *next = placed && t.index < n - 1 ? &t.ring[t.index + 1] : nullptr;
        if (!placed || prev != nullptr)
            Stub(canvas, UI::Rect{ ax + 8, card.y + 12, card.x - 6 - (ax + 8), card.h - 24 }, true, prev);
        if (!placed || next != nullptr)
            Stub(canvas, UI::Rect{ card.Right() + 6, card.y + 12, ax + W - 8 - (card.Right() + 6), card.h - 24 }, false, next);

        const bool chosen = !t.ask1.empty();
        canvas.FillRoundRect(card, 12, T::SurfaceRaised);
        // The selected team: the gold frame (and a gold title band once A has picked it).
        canvas.StrokeRoundRect(card, 12, T::SunGold, 2);
        const s32 dx = (s32)std::lround(std::max(-1.f, std::min(1.f, slide)) * cw);
        if (dx != 0) canvas.SetRoundClip(card, 12);
        if (chosen)
            canvas.FillRoundRect(UI::Rect{ card.x + 4, card.y + 4, card.w - 8, 24 }, 9, T::SunGold);
        T::TextStyle title;
        title.color = chosen ? UI::Rgb(0x1A, 0x14, 0x05) : T::WindowText;
        title.align = UI::Align::Center;
        title.fit = true;           // a long team name squeezes on the host, never cut
        T::DrawText(canvas, t.qr ? std::string(SayQr())
                    : t.unset ? std::string(SayNoTeam()) : t.team,
                    UI::Rect{ card.x + 10 + dx, card.y + 6, card.w - 20, 20 }, title);
        canvas.FillRect(UI::Rect{ card.x + 12 + dx, card.y + 30, card.w - 24, 1 }, T::SurfaceEdge);
        if (t.count == 0)
        {
            T::TextStyle empty;
            empty.size = T::TextSize::Small;
            empty.color = Dim;
            empty.align = UI::Align::Center;
            const std::string text = t.qr
                ? SayQrBody()
                : t.unset
                ? SayRegister()
                : n > 0 && !placed ? std::string() : std::string(SayEmpty());      // which team isn't known: only its name
            const std::vector<std::string> body = T::WrapText(text, card.w - 24, T::TextSize::Small, 2);
            const s32 y0 = card.y + 30 + (card.h - 30 - (s32)body.size() * 16) / 2;
            for (size_t i = 0; i < body.size(); i++)
                T::DrawText(canvas, body[i], UI::Rect{ card.x + 12 + dx, y0 + (s32)i * 16, card.w - 24, 16 }, empty);
        }
        const s32 stride = std::max<s32>(32, (card.h - 35) / 3);
        const s32 pw = (card.w - 20) / 2;
        for (int i = 0; i < t.count && i < 6; i++)
        {
            const TeamMon &m = t.mons[i];
            const UI::Rect r = { card.x + 8 + (i % 2) * (pw + 4) + dx, card.y + 35 + (i / 2) * stride, pw, stride - 2 };
            canvas.FillRoundRect(r, 8, UI::Rgb(0x24, 0x38, 0x58, 0xF0));
            if (m.iconReady)
            {
                UI::Icons::Lock();
                if (const UI::PokeIcon *icon = UI::Icons::Find(m.icon))
                    UI::DrawPokeIcon(canvas, *icon, r.x, r.y + (r.h - UI::PokeIconH) / 2);
                UI::Icons::Unlock();
            }
            T::TextStyle name;
            name.size = T::TextSize::Small;
            name.color = m.shiny ? T::SunGold : T::WindowText;
            name.fit = true;        // 12-letter nicknames squeeze, never cut
            T::DrawText(canvas, m.name, UI::Rect{ r.x + 38, r.y, r.w - 40, 15 }, name);
            T::TextStyle lv;
            lv.size = T::TextSize::Small;
            lv.color = UI::Rgb(0xB8, 0xC4, 0xD6);
            lv.fit = true;
            std::string line = m.level.empty() ? std::string()
                : Lang::Fill(SayLevel(), { { "level", m.level } });
            if (m.gender < 2) line += m.gender == 0 ? "  \xE2\x99\x82" : "  \xE2\x99\x80";
            T::DrawText(canvas, line, UI::Rect{ r.x + 38, r.y + r.h - 15, r.w - 40, 15 }, lv);
        }
        if (dx != 0) canvas.ResetClip();

        // Where the middle team is in the ring.
        if (placed && n > 1)
        {
            const s32 step = 11, x0 = ax + W / 2 - (n - 1) * step / 2 - 3;
            for (int i = 0; i < n; i++)
                canvas.FillRoundRect(UI::Rect{ x0 + i * step, card.Bottom() + 4, 6, 6 }, 3,
                                     i == t.index ? T::SunGold : UI::Rgb(0x50, 0x60, 0x78));
        }

        if (chosen)
        {
            Question(canvas, t, area);
            return;                 // the question's own buttons answer it
        }
        // The prompts: Body; if they don't fit the width (320, long words), the compact form; then
        // Y as its button alone (A and B keep their words), at a 12 px margin.
        const std::string a = SayStart();
        std::string y = SaySwitch();
        const std::string b = SayBack();
        T::TextSize size = T::TextSize::Body;
        s32 gap = 6, margin = 16;
        auto row = [&](void) { return T::PromptWidth(T::Button::A, a, size) + T::PromptWidth(T::Button::Y, y, size)
                                      + T::PromptWidth(T::Button::B, b, size) + 2 * gap; };
        if (row() > W - 2 * margin) size = T::TextSize::Small, gap = 4;
        if (row() > W - 2 * margin) y.clear(), margin = 12;
        s32 px = ax + margin;
        px += T::DrawButtonPrompt(canvas, px, py, T::Button::A, a, size) + gap;
        px += T::DrawButtonPrompt(canvas, px, py, T::Button::Y, y, size) + gap;
        T::DrawButtonPrompt(canvas, px, py, T::Button::B, b, size);
    }
#else
    // The old screen (once in BattleTree.cpp): fixed 400 x 240 coordinates.
    void DrawTeamSelect(UI::Canvas &canvas, const TeamView &t, const UI::Rect &area, float)
    {
        const UI::Rect Area = { 0, 0, 400, 240 };
        (void)area;
        canvas.FillRect(Area, UI::Rgb(0x0E, 0x1B, 0x2E));
        T::TextStyle brand;
        brand.color = T::WindowText;
        T::DrawText(canvas, t.facility, UI::Rect{ 16, 10, 200, 20 }, brand);
        T::TextStyle head;
        head.size = T::TextSize::Small;
        head.color = UI::Rgb(0xA8, 0xB6, 0xCC);
        T::DrawText(canvas, t.message.empty() ? std::string("Please select a Battle Team.") : t.message,
                    UI::Rect{ 16, 32, 368, 16 }, head);
        const UI::Rect card = { 70, 54, 260, 156 };
        canvas.FillRoundRect(card, 12, T::SurfaceRaised);
        canvas.StrokeRoundRect(card, 12, T::SunGold, 2);
        const float my = (float)(card.y + card.h / 2);
        const UI::Color arrow = UI::Rgb(0xA8, 0xB6, 0xCC);
        canvas.FillTriangle(48.f, my, 60.f, my - 9.f, 60.f, my + 9.f, arrow);
        canvas.FillTriangle(352.f, my, 340.f, my - 9.f, 340.f, my + 9.f, arrow);
        T::TextStyle title;
        title.color = T::WindowText;
        title.align = UI::Align::Center;
        T::DrawText(canvas, t.unset ? std::string("No team") : t.team, UI::Rect{ card.x + 10, card.y + 6, card.w - 20, 20 }, title);
        canvas.FillRect(UI::Rect{ card.x + 12, card.y + 30, card.w - 24, 1 }, T::SurfaceEdge);
        if (t.count == 0)
        {
            T::TextStyle empty;
            empty.size = T::TextSize::Small;
            empty.color = UI::Rgb(0xA8, 0xB6, 0xCC);
            empty.align = UI::Align::Center;
            T::DrawText(canvas, t.unset ? "Register a team in the PC's Battle Box." : "This team is empty.",
                        UI::Rect{ card.x + 10, card.y + 80, card.w - 20, 16 }, empty);
        }
        for (int i = 0; i < t.count; i++)
        {
            const TeamMon &m = t.mons[i];
            const UI::Rect r = { card.x + 8 + (i % 2) * 124, card.y + 36 + (i / 2) * 39, 120, 36 };
            canvas.FillRoundRect(r, 8, UI::Rgb(0x24, 0x38, 0x58, 0xF0));
            if (m.iconReady)
            {
                UI::Icons::Lock();
                if (const UI::PokeIcon *icon = UI::Icons::Find(m.icon))
                    UI::DrawPokeIcon(canvas, *icon, r.x + 1, r.y + (r.h - UI::PokeIconH) / 2);
                UI::Icons::Unlock();
            }
            T::TextStyle name;
            name.size = T::TextSize::Small;
            name.color = m.shiny ? T::SunGold : T::WindowText;
            T::DrawText(canvas, m.name, UI::Rect{ r.x + 42, r.y + 3, r.w - 46, 16 }, name);
            T::TextStyle lv;
            lv.size = T::TextSize::Small;
            lv.color = UI::Rgb(0xB8, 0xC4, 0xD6);
            std::string line = m.level.empty() ? std::string() : "Lv. " + m.level;
            if (m.gender < 2) line += m.gender == 0 ? "  \xE2\x99\x82" : "  \xE2\x99\x80";
            T::DrawText(canvas, line, UI::Rect{ r.x + 42, r.y + 18, r.w - 46, 16 }, lv);
        }
        if (!t.ask1.empty())
        {
            canvas.FillRect(Area, UI::Rgb(0x04, 0x0A, 0x16, 0x90));
            const s32 n = (s32)t.choices.size();
            const UI::Rect q = { 90, 70, 220, 54 + n * 28 };
            T::DrawSurface(canvas, q, 12);
            T::TextStyle s;
            s.color = T::WindowText;
            s.align = UI::Align::Center;
            T::DrawText(canvas, t.ask1, UI::Rect{ q.x + 8, q.y + 8, q.w - 16, 20 }, s);
            T::DrawText(canvas, t.ask2, UI::Rect{ q.x + 8, q.y + 26, q.w - 16, 20 }, s);
            for (s32 i = 0; i < n; i++)
            {
                const UI::Rect r = { q.x + 30, q.y + 50 + i * 28, q.w - 60, 24 };
                canvas.FillRoundRect(r, 9, T::SurfaceRaised);
                canvas.StrokeRoundRect(r, 9, T::SurfaceEdge, 1);
                if (i == t.choice)
                {
                    canvas.Tag(642, 110);
                    canvas.StrokeRoundRect(UI::Inset(r, -1), 10, T::SunGold, 2);
                }
                T::DrawText(canvas, t.choices[i], UI::Rect{ r.x + 4, r.y + 2, r.w - 8, 20 }, s);
            }
            return;
        }
        const s32 py = Area.Bottom() - 8 - T::PromptHeight;
        s32 px = 16;
        px += T::DrawButtonPrompt(canvas, px, py, T::Button::A, "Confirm") + 6;
        px += T::DrawButtonPrompt(canvas, px, py, T::Button::Y, "Switch") + 6;
        px += T::DrawButtonPrompt(canvas, px, py, T::Button::B, "Back") + 6;
    }
#endif
}
