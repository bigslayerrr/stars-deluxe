// The game's battle data fed to the D / E battle screens (Screens/BattleWire.hpp).

#include "Screens/BattleWire.hpp"

#include <algorithm>
#include <cmath>

#include "UI/Slices.hpp"

namespace OneScreen
{
namespace Screens
{
namespace Wire
{
    using UI::Slices::SX;
    using UI::Slices::SY;

    // --- Doubles target hexes ---

    int PlateForRecord(const PlateData plates[Plates], u32 record)
    {
        if (record == 0) return -1;
        for (int i = 0; i < Plates; i++)
            if (plates[i].valid && plates[i].record == record) return i;
        return -1;
    }

    TargetVitals TargetFromPlates(const PlateData plates[Plates], u32 record, u16 recordHp, u16 recordMaxHp)
    {
        TargetVitals out;
        if (record == 0) return out;
        const int k = PlateForRecord(plates, record);
        if (k >= 0 && plates[k].maxHp != 0)
        {
            out.hp = std::min(plates[k].hp, plates[k].maxHp);
            out.maxHp = plates[k].maxHp;
            out.icon = plates[k].icon;
            out.plate = k;
            return out;
        }
        // No plate up for it (its plate stepped aside, or a slot the HUD has no plate for): the
        // record's own HP, which the battle code reads for every record; no icon (none loaded).
        if (recordMaxHp != 0 && recordHp <= recordMaxHp)
        {
            out.hp = recordHp;
            out.maxHp = recordMaxHp;
        }
        return out;
    }

    // --- HP plates ---

    PlateDraw PlateDrawFor(bool styled, bool minimal, bool sideHasTwo)
    {
        if (minimal) return PlateDraw::Minimal;   // its own slim strip in every style
        if (!styled) return PlateDraw::Stock;
        return sideHasTwo ? PlateDraw::Double : PlateDraw::Single;
    }

    UI::Rect StyledPlateArea(int plate, PlateDraw draw, bool rail, Hud::Look look)
    {
        const bool foe = PlateIsFoe(plate);
        if (draw == PlateDraw::Double)
            return Hud::DoublesPlateBox(foe, DoublesPlateRow[plate & 3], rail, look);
        return foe ? Hud::FoePlateBox(rail, look) : Hud::PlayerPlateBox(look);
    }

    bool RailWithPlate(int plate, PlateDraw draw)
    {
        if (draw == PlateDraw::Single) return plate == 0 || plate == 1;
        if (draw == PlateDraw::Double)
            return PlateIsFoe(plate) ? DoublesPlateRow[plate] == 1 : DoublesPlateRow[plate] == 0;
        return false;
    }

    LagTiming LagFor(bool foe) { return foe ? LagTiming{ 0.85f, 0.45f } : LagTiming{ 0.75f, 0.4f }; }

    bool LagFollowing(float since, bool foe)
    {
        const LagTiming t = LagFor(foe);
        return since < t.delay + t.duration;
    }

    u16 LagHp(u16 from, u16 to, float since, bool foe)
    {
        if (from <= to || !LagFollowing(since, foe)) return 0;
        const LagTiming t = LagFor(foe);
        const float k = Hud::K(since, t.delay, t.duration, Hud::InOutCubic);
        const u16 hp = (u16)std::lround(from - (from - to) * k);
        return hp > to ? hp : 0;
    }

    Hud::HpPlate HudPlate(const PlateData &p)
    {
        Hud::HpPlate out;
        out.name = p.name;
        out.level = p.level;
        out.gender = p.gender <= 1 ? p.gender : 2;
        out.maxHp = p.maxHp;
        out.hp = std::min(p.hp, p.maxHp);
        out.lag = p.maxHp != 0 && p.lagHp > out.hp ? (float)std::min(p.lagHp, p.maxHp) / p.maxHp : -1.f;
        out.exp = p.exp >= 0 ? std::min<s32>(p.exp, 1000) : -1;
        out.icon = p.icon;
        out.types[0] = p.types[0];
        out.types[1] = p.types[1];
        out.status = p.status < 6 ? (u8)p.status : 0;
        out.pokerus = (p.pokerus & 0x0F) != 0;
        out.shiny = p.shiny;
        out.hiddenAbility = p.hiddenAbility;
        out.caught = p.caught;
        std::copy(p.stages, p.stages + 7, out.stages);
        return out;
    }

    // --- Party rails ---

    Hud::Ball BallFor(const RailMon &m)
    {
        // An Egg is no usable ball: the empty slot, as the game's row shows it (never Ok with its HP).
        if (!m.present || m.egg || m.maxHp == 0) return Hud::Ball::Empty;
        if (m.hp == 0) return Hud::Ball::Fainted;
        if (m.status != 0) return Hud::Ball::Status;
        return Hud::Ball::Ok;
    }

    int RailBalls(const RailMon *mons, int count, Hud::Ball out[6], bool byTeamIndex)
    {
        count = std::max(0, std::min(6, count));
        int order[6] = { 0, 1, 2, 3, 4, 5 };
        if (byTeamIndex)
        {
            // Only when every slot has its own index 0..5; otherwise the records' order.
            bool ok = true, seen[6] = {};
            for (int i = 0; i < count && ok; i++)
            {
                const u8 t = mons[i].teamIndex;
                ok = t < 6 && !seen[t];
                if (ok) seen[t] = true;
            }
            if (ok)
                std::stable_sort(order, order + count, [&](int a, int b) { return mons[a].teamIndex < mons[b].teamIndex; });
        }
        for (int i = 0; i < 6; i++)
            out[i] = i < count ? BallFor(mons[order[i]]) : Hud::Ball::Empty;
        return count;
    }

    int FoeRailBalls(bool optIn, const RailMon *mons, int count, Hud::Ball out[6])
    {
        if (!optIn)
        {
            for (int i = 0; i < 6; i++) out[i] = Hud::Ball::Empty;
            return 0;
        }
        return RailBalls(mons, count, out, FoeRailByTeamIndex);
    }

    StripNameRow StripNameLayout(s32 row, s32 lvW, s32 statusW, s32 pokerusW, bool shiny, s32 nameW, s32 dotsW)
    {
        StripNameRow out;
        out.status = statusW > 0;
        out.pokerus = pokerusW > 0;
        s32 room = row - lvW - 6 - (shiny ? StripShinyW : 0) - statusW - pokerusW;
        // A short name needs only its own width: "Mew" keeps its status pill on a Royal's strip.
        const s32 need = std::min(StripNameMin, std::max<s32>(0, nameW));
        if (room < need && out.pokerus) { out.pokerus = false; room += pokerusW; }
        if (room < need && out.status) { out.status = false; room += statusW; }
        out.nameBox = std::max<s32>(0, room);
        out.fit = nameW > out.nameBox && out.nameBox * 10 >= nameW * 6;
        out.cut = nameW > out.nameBox && !out.fit;
        out.textW = !out.cut ? out.nameBox : out.nameBox < std::max<s32>(1, dotsW) ? 0 : out.nameBox * 10 / 11;
        return out;
    }

    std::string TrimBlank(const std::string &text)
    {
        size_t end = text.size();
        for (;;)
        {
            if (end >= 1 && (u8)text[end - 1] <= 0x20)
                end -= 1;
            else if (end >= 2 && (u8)text[end - 2] == 0xC2 && (u8)text[end - 1] == 0xA0)
                end -= 2;
            else if (end >= 3 && (u8)text[end - 3] == 0xE3 && (u8)text[end - 2] == 0x80 && (u8)text[end - 1] == 0x80)
                end -= 3;
            else
                break;
        }
        return text.substr(0, end);
    }

    bool Asks(const std::string &text)
    {
        const std::string t = TrimBlank(text);
        return (!t.empty() && t.back() == '?') || (t.size() >= 3 && t.compare(t.size() - 3, 3, "\xEF\xBC\x9F") == 0);
    }

    // The code point starting at `i` (a stray or cut-off byte as itself).
    static u32 CodePointAt(const std::string &s, size_t i)
    {
        const u8 c = (u8)s[i];
        const size_t more = c >= 0xF0 ? 3 : c >= 0xE0 ? 2 : c >= 0xC0 ? 1 : 0;
        if (more == 0 || i + more >= s.size()) return c;
        u32 cp = c & (0x3F >> more);
        for (size_t k = 1; k <= more; k++)
        {
            const u8 b = (u8)s[i + k];
            if ((b & 0xC0) != 0x80) return c;
            cp = cp << 6 | (b & 0x3F);
        }
        return cp;
    }
    // Part of a word: Latin letters and digits (with the accented ones of Latin-1 and Latin Extended),
    // katakana and its long-vowel mark.
    static bool WordChar(u32 c)
    {
        return (c >= '0' && c <= '9') || (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z')
               || (c >= 0xC0 && c <= 0x24F && c != 0xD7 && c != 0xF7) || (c >= 0x30A1 && c <= 0x30FA) || c == 0x30FC;
    }

    bool NamesWhole(const std::string &text, const std::string &name)
    {
        if (name.empty()) return false;
        for (size_t at = text.find(name); at != std::string::npos; at = text.find(name, at + 1))
        {
            size_t prev = at;
            if (prev > 0)
            {
                prev--;
                while (prev > 0 && ((u8)text[prev] & 0xC0) == 0x80) prev--;   // the start of the char before
            }
            const size_t next = at + name.size();
            const bool joinedBefore = at > 0 && WordChar(CodePointAt(text, prev));
            const bool joinedAfter = next < text.size() && WordChar(CodePointAt(text, next));
            if (!joinedBefore && !joinedAfter) return true;
        }
        return false;
    }

    int PromptNamed(const std::string &text, const PromptMon *mons, int count)
    {
        int best = -1;
        size_t bestLen = 0;
        for (int i = 0; i < count; i++)
            for (const std::string *name : { &mons[i].name, &mons[i].shownAs })
                if (name->size() > bestLen && NamesWhole(text, *name))
                    best = i, bestLen = name->size();
        return best;
    }

    bool IsCommandPrompt(const std::string &text, const PromptMon *mons, int count, int chooser, bool sinceMenu)
    {
        if (PromptNamed(text, mons, count) < 0) return false;
        if (Asks(text)) return true;
        return sinceMenu && chooser >= 0 && chooser < count
               && (NamesWhole(text, mons[chooser].name) || NamesWhole(text, mons[chooser].shownAs));
    }

    bool PromptMemory::Has(const std::string &line1, const std::string &line2) const
    {
        for (int i = 0; i < 2; i++)
            if (used[i] && line[i][0] == line1 && line[i][1] == line2) return true;
        return false;
    }

    void PromptMemory::Keep(const std::string &line1, const std::string &line2)
    {
        for (u8 i = 0; i < 2; i++)
            if (used[i] && line[i][0] == line1 && line[i][1] == line2)
            {
                newest = i;   // seen again: the other one is now the older
                return;
            }
        const u8 at = used[newest] ? (u8)(newest ^ 1) : newest;
        line[at][0] = line1;
        line[at][1] = line2;
        used[at] = true;
        newest = at;
    }

    bool FoeRailKnown(BattleKind kind, bool multi)
    {
        return kind == BattleKind::Trainer && !multi;
    }

    // --- The battle message flag ---

    static bool Blank(const std::string &text)
    {
        for (size_t i = 0; i < text.size(); i++)
        {
            const u8 c = (u8)text[i];
            if (c <= 0x20) continue;
            if (c == 0xC2 && i + 1 < text.size() && (u8)text[i + 1] == 0xA0) { i++; continue; }
            if (c == 0xE3 && i + 2 < text.size() && (u8)text[i + 1] == 0x80 && (u8)text[i + 2] == 0x80) { i += 2; continue; }
            return false;
        }
        return true;
    }

    static bool WordChar(char c)
    {
        return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9');
    }

    // The runs of one line; `speaker` takes the plate of the first name found if it has none yet.
    static std::vector<UI::StyleD::Run> LineRuns(const std::string &line, const std::string names[Plates], int &speaker)
    {
        std::vector<UI::StyleD::Run> runs;
        size_t at = 0, plain = 0;
        while (at < line.size())
        {
            int best = -1;
            size_t bestAt = std::string::npos, bestLen = 0;
            for (int k = 0; k < Plates; k++)
            {
                const std::string &n = names[k];
                if (n.empty()) continue;
                for (size_t f = line.find(n, at); f != std::string::npos; f = line.find(n, f + 1))
                {
                    // Whole words only ("Mew" is not a name inside "Mewtwo").
                    const bool before = f == 0 || !WordChar(line[f - 1]);
                    const bool after = f + n.size() >= line.size() || !WordChar(line[f + n.size()]);
                    if (!before || !after) continue;
                    if (f < bestAt || (f == bestAt && n.size() > bestLen)) { best = k; bestAt = f; bestLen = n.size(); }
                    break;
                }
            }
            if (best < 0) break;
            if (bestAt > plain) runs.push_back(UI::StyleD::Run{ line.substr(plain, bestAt - plain), false });
            runs.push_back(UI::StyleD::Run{ line.substr(bestAt, bestLen), true });
            if (speaker < 0) speaker = best;
            at = plain = bestAt + bestLen;
        }
        if (plain < line.size()) runs.push_back(UI::StyleD::Run{ line.substr(plain), false });
        return runs;
    }

    MessageFlag MessageRuns(const std::string &line1, const std::string &line2, const PlateData plates[Plates])
    {
        std::string names[Plates];
        for (int k = 0; k < Plates; k++)
            if (plates[k].valid) names[k] = !plates[k].said.empty() ? plates[k].said : plates[k].name;
        MessageFlag out;
        for (const std::string *line : { &line1, &line2 })
        {
            if (Blank(*line)) continue;
            out.text[out.lines++] = LineRuns(*line, names, out.speaker);
        }
        return out;
    }

    void KeepTalkers(PlateData talkers[Plates], const PlateData now[Plates], const Talker *party, int partyCount, const std::string &text)
    {
        for (int k = 0; k < Plates; k++)
        {
            if (!now[k].valid || now[k].name.empty()) continue;
            PlateData &t = talkers[k];
            const u16 icon = now[k].icon != 0 ? now[k].icon : t.valid && t.name == now[k].name ? t.icon : 0;    // its picture may still load
            t = PlateData();
            t.valid = true;
            t.name = now[k].name;
            t.said = now[k].said;
            t.icon = icon;
        }
        if (MessageRuns(text, "", talkers).speaker >= 0) return;
        // "Go! Marowak!", or one on the bench that grew a level: on your side's free plate.
        const int slot = !now[2].valid ? 2 : !now[0].valid ? 0 : -1;
        for (int i = 0; slot >= 0 && i < partyCount; i++)
        {
            if (party[i].name.empty()) continue;
            PlateData one[Plates];
            one[slot].valid = true;
            one[slot].name = party[i].name;
            one[slot].icon = party[i].icon;
            if (MessageRuns(text, "", one).speaker < 0) continue;
            talkers[slot] = one[slot];
            return;
        }
    }

    Hud::Flag LayoutMessageFlag(const MessageFlag &m, u16 icon, Hud::Look look, bool foePlateUp, float trayLeft)
    {
        Hud::Flag f = Hud::LayoutFlag(m.text, std::max(1, m.lines), look);
        f.icon = m.speaker >= 0 ? icon : 0;
        if (foePlateUp)
            Hud::CapFlag(f, std::min(Hud::FlagBesidePlateW, std::max(900.f, trayLeft - (look == Hud::Look::E ? 60.f : 24.f))));
        return f;
    }
}
}
}
