// The Battle Tree / link battle team select carousel (Screens/TeamSelect.cpp,
// drawn by BattleTree.cpp on scene TeamSelect), recorded as the host gets it, at 400 x 240 (the HD
// layer) and 320 x 240, in English and plugin/lang's es / pt-BR / de / it:
//   - nothing outside the screen, no text cut short ("..."), no two texts on top of each other;
//   - the count chip: "x/3" single, "x/4" double, "x/6" anything else (2 multi, 3 royal), the
//     team's own count capped at what the mode takes; gold when the team has enough;
//   - the selected team: one gold frame on the middle card, a gold title band once A has picked it;
//   - stubs either side with a dot per Pokémon of the neighbouring team; the game's list stops
//     at both ends ("Scan a QR Code" first, d30 device check), so no stub past an end;
//   - the dots under the card: one per team, the middle one gold;
//   - the slide: the card's content comes in from the side it was turned to, clipped to the card;
//   - the QR Code card: its own title and text, no count chip;
//   - TeamNeed / TeamRingStep (a name not in the list is the QR card; unset teams by the turn).
// `--old` (SD_TEAM_CAROUSEL=0): the old card, which runs off a 320-wide screen and has no count.
//
//   team_select_test [lang dir] [--old]

#include <cmath>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <map>
#include <sstream>
#include <string>
#include <vector>

#include "Lang.hpp"
#include "Screens/TeamSelect.hpp"
#include "UI/Design.hpp"
#include "UI/IconService.hpp"
#include "UI/PokeIcons.hpp"
#include "UI/Record.hpp"
#include "UI/Theme.hpp"

#if !SD_TEAM_CAROUSEL
#pragma GCC diagnostic ignored "-Wunused-function"
#endif

using namespace OneScreen;

// --- The icon service, faked: every non-zero index is an icon ---
namespace
{
    std::vector<UI::PokeIcon> s_fake(8);
}
namespace OneScreen { namespace UI { namespace Icons {
    u16 Index(u16 species, u8, u8, bool, std::vector<std::string> &) { return species ? 1 : 0; }
    u16 Index(u16 species, u8, u8, bool) { return species ? 1 : 0; }
    bool Load(const u16 *, u32, std::vector<std::string> &) { return false; }
    bool LoadAndCheck(const u16 *w, bool *ready, u32 count, std::vector<std::string> &)
    {
        for (u32 i = 0; i < count; i++) ready[i] = w[i] != 0;
        return false;
    }
    void Lock(void) {}
    void Unlock(void) {}
    const PokeIcon *Find(u16 index) { return index != 0 && index < s_fake.size() ? &s_fake[index] : nullptr; }
    void Reserve(u32) {}
    Stats GetStats(void) { return Stats{ DefaultIcons, 0, 0, 0, 0, 0 }; }
} } }

// --- Lang from plugin/lang/<code>.json ---
namespace
{
    std::map<std::string, std::map<std::string, std::string>> s_tables;
    const std::map<std::string, std::string> *s_current = nullptr;
    std::string s_code = "en";

    struct Json
    {
        const std::string &s;
        size_t i = 0;
        bool ok = true;
        explicit Json(const std::string &text) : s(text) {}
        void Ws() { while (i < s.size() && (s[i] == ' ' || s[i] == '\n' || s[i] == '\r' || s[i] == '\t')) i++; }
        bool Eat(char c) { Ws(); if (i < s.size() && s[i] == c) { i++; return true; } return false; }
        static void Utf8(std::string &out, unsigned cp)
        {
            if (cp < 0x80) out += (char)cp;
            else if (cp < 0x800) { out += (char)(0xC0 | (cp >> 6)); out += (char)(0x80 | (cp & 0x3F)); }
            else { out += (char)(0xE0 | (cp >> 12)); out += (char)(0x80 | ((cp >> 6) & 0x3F)); out += (char)(0x80 | (cp & 0x3F)); }
        }
        std::string Str()
        {
            std::string out;
            if (!Eat('"')) { ok = false; return out; }
            while (i < s.size() && s[i] != '"')
            {
                if (s[i] != '\\') { out += s[i++]; continue; }
                i++;
                const char e = i < s.size() ? s[i++] : 0;
                if (e == 'n') out += '\n';
                else if (e == 'u')
                {
                    unsigned v = 0;
                    for (int k = 0; k < 4 && i < s.size(); k++, i++)
                    {
                        const char c = s[i];
                        v = v * 16 + (c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : c >= 'A' && c <= 'F' ? c - 'A' + 10 : 0);
                    }
                    Utf8(out, v);
                }
                else out += e;
            }
            i++;
            return out;
        }
    };

    bool LoadTable(const std::string &dir, const std::string &code)
    {
        std::ifstream f(dir + "/" + code + ".json", std::ios::binary);
        if (!f) return false;
        std::stringstream ss;
        ss << f.rdbuf();
        const std::string text = ss.str();
        Json j(text);
        std::map<std::string, std::string> table;
        if (!j.Eat('{')) return false;
        while (j.ok && !j.Eat('}'))
        {
            const std::string key = j.Str();
            if (!j.Eat(':') || !j.Eat('{')) return false;
            while (j.ok && !j.Eat('}'))
            {
                const std::string field = j.Str();
                if (!j.Eat(':')) return false;
                const std::string value = j.Str();
                if (field == "text") table[key] = value;
                j.Eat(',');
            }
            j.Eat(',');
        }
        if (!j.ok) return false;
        s_tables[code] = table;
        return true;
    }
    void UseLanguage(const std::string &code)
    {
        s_code = code;
        auto it = s_tables.find(code);
        s_current = code == "en" || it == s_tables.end() ? nullptr : &it->second;
    }
}
namespace OneScreen { namespace Lang {
    const char *Get(const char *key, const char *english)
    {
        if (s_current != nullptr)
        {
            auto it = s_current->find(key);
            if (it != s_current->end() && !it->second.empty()) return it->second.c_str();
        }
        return english;
    }
    void Update(void) {}
    void SetOverride(const std::string &) {}
    std::string Code(void) { return s_code; }
    std::string Status(void) { return "lang: " + s_code + " (host test)"; }
    std::string Fill(std::string text, std::initializer_list<std::pair<const char *, std::string>> values)
    {
        for (const auto &v : values)
        {
            const std::string token = std::string("{") + v.first + "}";
            for (size_t at = text.find(token); at != std::string::npos; at = text.find(token, at + v.second.size()))
                text.replace(at, token.size(), v.second);
        }
        return text;
    }
} }

// --- Recording ---
namespace
{
    int s_checks = 0, s_failures = 0;
    float s_smallest = 1.f;
    std::map<std::string, int> s_compact;     // frames whose Y prompt lost its word (too narrow)
    std::string s_case;
    void Check(bool ok, const char *what, const std::string &detail = std::string())
    {
        s_checks++;
        if (ok) return;
        s_failures++;
        if (s_failures <= 60) std::printf("FAIL [%s] %s %s\n", s_case.c_str(), what, detail.c_str());
    }

    // eff: a fitted text's size after the host's shrink, as a share of its own (1 not shrunk).
    struct Item { int op; float l, t, r, b; u32 colour; std::string text; bool clipped; int index; float eff = 1.f; };
    // The host's HD font, as the style D screens measure it (Design::TextWidth, design px), at the
    // old theme's sizes: Body 16 px, Small 12.8 px (4 / 5) on the 240-high layer.
    float HostWidth(const std::string &text, float em)
    {
        UI::Design::Style st;
        st.size = em * UI::Design::Scale;
        st.weight = 700;
        return UI::Design::TextWidth(text, st) / UI::Design::Scale;
    }
    std::vector<Item> s_items;
    int s_owner;

    float Fx(const u8 *p) { int16_t v; std::memcpy(&v, p, 2); return v / 8.f; }
    u32 Rgba(UI::Color c) { return (u32)c.r | (u32)c.g << 8 | (u32)c.b << 16 | (u32)c.a << 24; }

    void Record(const TeamView &t, s32 w, float slide)
    {
        UI::Record::Init();
        const int slot = UI::Record::Begin(&s_owner, UI::Rect{ 0, 0, w, 240 }, 0);
        std::vector<u8> pixels(400 * 240 * 4, 0);
        UI::Canvas canvas(UI::Surface{ pixels.data(), 4, 400 * 4, UI::PixelFormat::RGBA8, 400, 240 });
        canvas.SetRecord(slot);
        DrawTeamSelect(canvas, t, UI::Rect{ 0, 0, w, 240 }, slide);
        const UI::Record::Slot &s = UI::Record::BlockForTest().slot[slot];
        s_items.clear();
        bool clip = false;
        for (int i = 0; i < s.used && s.data[i + 1] != 0; i += s.data[i + 1] * 4)
        {
            const u8 *p = s.data + i;
            Item it{ p[0], 0, 0, 0, 0, 0, std::string(), false, (int)s_items.size() };
            if (it.op == UI::Record::OpClip)
            {
                // A clip to the whole layer (or none) ends one.
                clip = !(Fx(p + 4) <= 0.f && Fx(p + 6) <= 0.f && Fx(p + 8) >= (float)w && Fx(p + 10) >= 240.f) && Fx(p + 8) > 0.f;
            }
            if (it.op == UI::Record::OpTriangle)
            {
                float xs[3], ys[3];
                for (int k = 0; k < 3; k++) { xs[k] = Fx(p + 4 + k * 4); ys[k] = Fx(p + 6 + k * 4); }
                it.l = std::fmin(xs[0], std::fmin(xs[1], xs[2])); it.r = std::fmax(xs[0], std::fmax(xs[1], xs[2]));
                it.t = std::fmin(ys[0], std::fmin(ys[1], ys[2])); it.b = std::fmax(ys[0], std::fmax(ys[1], ys[2]));
            }
            else if (it.op == UI::Record::OpFillRect || it.op == UI::Record::OpStrokeRect || it.op == UI::Record::OpText
                     || it.op == UI::Record::OpImage || it.op == UI::Record::OpClip)
            {
                it.l = Fx(p + 4); it.t = Fx(p + 6); it.r = it.l + Fx(p + 8); it.b = it.t + Fx(p + 10);
                if (it.op != UI::Record::OpImage && it.op != UI::Record::OpClip) std::memcpy(&it.colour, p + 12, 4);
                if (it.op == UI::Record::OpText)
                {
                    it.text.assign((const char *)p + 20, p[3]);
                    if (p[2] & UI::Record::FontFit)
                    {
                        // The host gets the whole box and shrinks the run into it.
                        const float boxW = it.r - it.l, em = (it.b - it.t) >= 18.f ? 16.f : 12.8f;
                        const float tw = HostWidth(it.text, em);
                        it.eff = tw > boxW ? boxW / tw : 1.f;
                        const float dw = tw * it.eff;
                        const float l = (p[2] & UI::Record::FontLeft) ? it.l : (p[2] & UI::Record::FontRight) ? it.r - dw : (it.l + it.r - dw) / 2.f;
                        it.l = l;
                        it.r = l + dw;
                    }
                }
            }
            else continue;
            it.clipped = clip;
            s_items.push_back(it);
        }
    }

    bool Overlap(const Item &a, const Item &b) { return a.l < b.r - 0.5f && b.l < a.r - 0.5f && a.t < b.b - 0.5f && b.t < a.b - 0.5f; }
    std::vector<const Item *> Texts(void)
    {
        std::vector<const Item *> out;
        for (const Item &it : s_items) if (it.op == UI::Record::OpText) out.push_back(&it);
        return out;
    }
    const Item *TextOf(const std::string &s)
    {
        for (const Item &it : s_items) if (it.op == UI::Record::OpText && it.text == s) return &it;
        return nullptr;
    }
    int Count(int op, u32 colour, float minW = 0.f, float maxW = 1e9f)
    {
        int n = 0;
        for (const Item &it : s_items)
            if (it.op == op && it.colour == colour && it.r - it.l >= minW && it.r - it.l <= maxW) n++;
        return n;
    }

    // Everything on the screen, nothing cut, no texts on each other (the question's apart: it is
    // drawn over a dimmed screen).
    void Layout(s32 w, const char *name)
    {
        int modalFrom = (int)s_items.size();
        for (const Item &it : s_items)
            if (it.op == UI::Record::OpFillRect && it.l <= 0.5f && it.t <= 0.5f && it.r >= w - 0.5f && it.b >= 239.5f && it.index > 0)
                modalFrom = std::min(modalFrom, it.index);
        for (const Item &it : s_items)
        {
            if (it.clipped || it.op == UI::Record::OpClip) continue;
            Check(it.l >= -0.5f && it.t >= -0.5f && it.r <= w + 0.5f && it.b <= 240.5f, "element outside the screen",
                  std::string(name) + " op " + std::to_string(it.op) + " '" + it.text + "' " + std::to_string((int)it.l) + "," + std::to_string((int)it.t)
                  + " " + std::to_string((int)it.r) + "," + std::to_string((int)it.b));
            if (it.op == UI::Record::OpText)
            {
                Check(it.eff >= 0.75f, "text squeezed below 75%", std::string(name) + " '" + it.text + "' " + std::to_string(it.eff));
                if (it.eff < s_smallest) s_smallest = it.eff;
            }
            if (it.op == UI::Record::OpText)
                Check(it.text.size() < 3 || it.text.compare(it.text.size() - 3, 3, "...") != 0, "text cut short", std::string(name) + " '" + it.text + "'");
        }
        const std::vector<const Item *> texts = Texts();
        for (size_t i = 0; i < texts.size(); i++)
            for (size_t k = i + 1; k < texts.size(); k++)
            {
                if ((texts[i]->index >= modalFrom) != (texts[k]->index >= modalFrom)) continue;
                if (texts[i]->clipped || texts[k]->clipped) continue;
                Check(!Overlap(*texts[i], *texts[k]), "texts overlap", std::string(name) + " '" + texts[i]->text + "' / '" + texts[k]->text + "'");
            }
    }

    TeamView Team(int count, int need, int index, bool unset = false)
    {
        static const char *names[6] = { "Maximilianus", "Fletchinder", "Crabominable", "Kommo-o", "Mimikyu", "Pikachu" };
        TeamView t;
        t.on = true;
        t.facility = "Battle Tree";
        t.team = unset ? "?????" : "Team 3";
        t.unset = unset;
        t.count = count;
        for (int i = 0; i < count; i++)
        {
            t.mons[i].species = (u16)(25 + i);
            t.mons[i].icon = 1;
            t.mons[i].iconReady = true;
            t.mons[i].name = names[i];
            t.mons[i].level = i == 0 ? "100" : "50";
            t.mons[i].gender = (u8)(i % 3);
            t.mons[i].shiny = i == 2;
        }
        t.ring = { { "", 0, true }, { "Party", 6 }, { "Team 1", 6 }, { "Team 2", 4 }, { "Team 3", count }, { "Team 6", 2 } };
        if (unset) t.ring[4] = TeamSlot{ "", 0 };
        t.index = index;
        t.need = need;
        return t;
    }

#if !SD_TEAM_CAROUSEL
    void Old(const std::string &dir)
    {
        (void)dir;
        // The old card: fixed 400-wide coordinates, so on 320 its right half is off the screen;
        // no count chip, no stubs, no position dots.
        s_case = "old";
        TeamView t = Team(6, 3, 3);
        t.facility = "Battle Tree";
        Record(t, 320, 0.f);
        int outside = 0;
        for (const Item &it : s_items) if (it.r > 320.5f) outside++;
        Check(outside > 0, "old card fits 320 (expected it not to)");
        Check(TextOf("3/3") == nullptr, "old card has a count chip");
        std::printf("team_select_test --old (SD_TEAM_CAROUSEL=0): %d elements past x=320, no count chip\n", outside);
    }
#endif
}

int main(int argc, char **argv)
{
    std::string dir = "../lang";
    bool old = false;
    for (int i = 1; i < argc; i++)
    {
        if (std::strcmp(argv[i], "--old") == 0) old = true;
        else dir = argv[i];
    }
    if (old)
    {
#if SD_TEAM_CAROUSEL
        std::printf("FAIL: --old needs the SD_TEAM_CAROUSEL=0 build\n");
        return 1;
#else
        Old(dir);
        std::printf("team_select_test --old: %d checks, %d failed\n", s_checks, s_failures);
        return s_failures ? 1 : 0;
#endif
    }
#if SD_TEAM_CAROUSEL
    // TeamNeed: the format's name in the game's languages.
    s_case = "need";
    const struct { const char *rules; int need; } needs[] = {
        { "Single Battle Normal Rules", 3 }, { "Super Single Battle", 3 }, { "Double Battle", 4 }, { "Super Double Battle", 4 },
        { "Multi Battle", 2 }, { "Battle Royal", 3 }, { "Combate Individual", 3 }, { "Combate Doble", 4 }, { "Einzelkampf", 3 },
        { "Doppelkampf", 4 }, { "Lotta in singolo", 3 }, { "Lotta in doppio", 4 }, { "Combat Simple", 3 }, { "Combat Double", 4 },
        { "Battle Tree Flat Rules", 6 }, { "", 6 },
    };
    for (const auto &n : needs)
        Check(TeamNeed(n.rules) == n.need, "TeamNeed", std::string(n.rules) + " -> " + std::to_string(TeamNeed(n.rules)));
    Check(TeamCountText(6, 3) == "3/3" && TeamCountText(2, 4) == "2/4" && TeamCountText(6, 6) == "6/6" && TeamCountText(0, 6) == "0/6"
          && TeamCountText(4, 0).empty(), "TeamCountText");

    // TeamRingStep: names; digits only are the QR card (the game's placeholder text), another unknown name nothing.
    s_case = "ring";
    const std::vector<TeamSlot> ring = { { "", 0, true }, { "Party", 3 }, { "Team 1", 6 }, { "Team 4", 3 } };
    Check(TeamRingStep(ring, -1, "Team 4", false, 0) == 3, "a name finds its team");
    Check(TeamRingStep(ring, 2, "Party", false, -1) == 1, "left from Team 1 to the party");
    Check(TeamRingStep(ring, 1, "12345", false, -1) == 0, "left from the party to the QR card");
    Check(TeamRingStep(ring, 0, "Party", false, 1) == 1, "right from the QR card to the party");
    Check(TeamRingStep(std::vector<TeamSlot>(), 0, "Team 1", false, 1) == -1, "no ring: unknown");
    // The party in another language: its own place, once the card shows Pokémon; digits are the QR card's.
    std::vector<TeamSlot> other = ring;
    other[1].box = PartyTeam;
    Check(TeamRingStep(other, -1, "Equipo", false, 0, true) == 1, "an unknown name with Pokémon on the card is the party");
    Check(TeamRingStep(other, -1, "Equipo", false, 0) == -1, "without them unknown, never the QR card");
    Check(TeamRingStep(other, 1, "12345", false, -1, true) == 0, "digits are the QR card's placeholder");
    Check(TeamRingStep(other, 1, "Team 4", false, 1, true) == 3, "a known name goes first");
    const std::vector<TeamSlot> noQr = { { "Party", 6 }, { "Team 1", 6 } };
    Check(TeamRingStep(noQr, -1, "Elsewhere", false, 0) == -1, "a name not in a list without a QR card: unknown");

    const char *langs[] = { "en", "es", "pt-BR", "de", "it" };
    int frames = 0;
    for (const char *lang : langs)
    {
        if (std::strcmp(lang, "en") != 0 && !LoadTable(dir, lang))
        {
            std::printf("FAIL: can't read %s/%s.json\n", dir.c_str(), lang);
            return 1;
        }
        UseLanguage(lang);
        const std::string switchText = Lang::Get("prompt.switch", "Switch"), backText = Lang::Get("prompt.back", "Back");
        const std::string qrText = Lang::Get("team.tsel.qr", "Scan a QR Code");
        for (s32 w : { 400, 320 })
        {
            const std::string at = std::string(lang) + " " + std::to_string(w);
            const float cw = (float)std::min<s32>(260, w - 68), cx = (w - cw) / 2.f;
            struct Case { const char *name; TeamView t; const char *chip; bool full; };
            std::vector<Case> cases;
            cases.push_back({ "full team, single", Team(6, 3, 4), "3/3", true });
            cases.push_back({ "full team, any", Team(6, 6, 4), "6/6", true });
            cases.push_back({ "two, double", Team(2, 4, 4), "2/4", false });
            cases.push_back({ "unset", Team(0, 3, 4, true), "0/3", false });
            cases.push_back({ "empty", Team(0, 6, 4), "0/6", false });
            cases.push_back({ "party (after the QR card)", Team(6, 3, 1), "3/3", true });
            cases.push_back({ "last (no stub right)", Team(6, 3, 5), "3/3", true });
            {
                TeamView t = Team(0, 3, 0);
                t.qr = true;
                t.team = "12345";
                cases.push_back({ "QR card (no stub left)", t, "", false });
            }
            {
                TeamView t = Team(6, 3, 4);
                t.facility = "Battle Royal";
                t.message = "Please choose the Battle Team you would like to use in this facility.";
                cases.push_back({ "long message", t, "3/3", true });
            }
            {
                TeamView t = Team(6, 3, 4);
                t.ring.clear();
                t.index = -1;
                cases.push_back({ "ring unknown", t, "3/3", true });
            }
            {
                TeamView t = Team(6, 4, 4);
                t.ask1 = "You'll battle with your Team 3.";
                t.ask2 = "Is it OK?";
                t.choices = { "Yes", "No" };
                t.choice = 0;
                cases.push_back({ "question", t, "4/4", true });
            }
            for (const Case &c : cases)
            {
                s_case = at + " " + c.name;
                Record(c.t, w, 0.f);
                frames++;
                Layout(w, c.name);
                // The QR Code card: the game's words, and no count chip (nothing to count).
                if (c.t.qr)
                {
                    Check(TextOf(qrText) != nullptr, "QR card title");
                    Check(TextOf("12345") == nullptr && TextOf("0/3") == nullptr, "no placeholder, no count chip on the QR card");
                }
                // The count chip, gold when the team has what the mode takes.
                const Item *chip = c.t.qr ? nullptr : TextOf(c.chip);
                Check(c.t.qr || chip != nullptr, "count chip", c.chip);
                int goldChips = 0, redChips = 0;
                for (const Item &it : s_items)
                    if (it.op == UI::Record::OpFillRect && chip != nullptr && it.l <= chip->l && it.r >= chip->r && it.t <= chip->t && it.b >= chip->b
                        && it.r - it.l < 80)
                    {
                        if (it.colour == Rgba(UI::Theme::SunGold)) goldChips++;
                        else redChips++;
                    }
                if (!c.t.qr) Check(c.full ? goldChips == 1 : redChips == 1, c.full ? "gold chip" : "red chip");
                // The selected team: one gold frame, the card's.
                int frame = 0;
                for (const Item &it : s_items)
                    if (it.op == UI::Record::OpStrokeRect && it.colour == Rgba(UI::Theme::SunGold) && std::fabs(it.l - cx) < 1.5f
                        && std::fabs((it.r - it.l) - cw) < 1.5f) frame++;
                Check(frame == 1, "one gold frame on the middle card");
                // The title band once A picked it.
                const bool band = Count(UI::Record::OpFillRect, Rgba(UI::Theme::SunGold), cw - 9, cw - 7) == 1;
                Check(band == !c.t.ask1.empty(), "gold title band only once picked");
                // Stubs: a dot per Pokémon of each neighbour; none past either end (no wrap).
                if (!c.t.ring.empty())
                {
                    const int n = (int)c.t.ring.size();
                    const int left = c.t.index > 0 ? std::min(c.t.ring[c.t.index - 1].count, 6) : 0;
                    const int right = c.t.index < n - 1 ? std::min(c.t.ring[c.t.index + 1].count, 6) : 0;
                    int stubs = 0;
                    for (const Item &it : s_items)
                        if (it.op == UI::Record::OpFillRect && it.colour == Rgba(UI::Rgb(0x1A, 0x2A, 0x44, 0xE0))) stubs++;
                    Check(stubs == (c.t.index > 0) + (c.t.index < n - 1), "a stub only where the list goes on", std::to_string(stubs));
                    int dl = 0, dr = 0, pos = 0, posGold = 0;
                    for (const Item &it : s_items)
                    {
                        if (it.op != UI::Record::OpFillRect || it.r - it.l > 6.5f || it.b - it.t > 6.5f) continue;
                        if (it.r <= cx) dl++;
                        else if (it.l >= cx + cw) dr++;
                        else { pos++; if (it.colour == Rgba(UI::Theme::SunGold)) posGold++; }
                    }
                    Check(dl == left && dr == right, "stub dots", std::to_string(dl) + "/" + std::to_string(left) + " " + std::to_string(dr) + "/" + std::to_string(right));
                    Check(pos == n && posGold == 1, "position dots", std::to_string(pos) + " gold " + std::to_string(posGold));
                    // The gold one under the middle team's place.
                    for (const Item &it : s_items)
                        if (it.op == UI::Record::OpFillRect && it.r - it.l <= 6.5f && it.colour == Rgba(UI::Theme::SunGold))
                            Check(std::fabs((it.l + 3.f) - (w / 2.f + (c.t.index - (n - 1) / 2.f) * 11.f)) < 1.5f, "gold dot at the middle team's place");
                }
                // Icons inside their plates, inside the card.
                for (const Item &it : s_items)
                    if (it.op == UI::Record::OpImage)
                        Check(it.l >= cx - 0.5f && it.r <= cx + cw + 0.5f, "icon inside the card");
                int icons = 0;
                for (const Item &it : s_items) icons += it.op == UI::Record::OpImage;
                Check(icons == c.t.count, "an icon per Pokémon");
                // Prompts (none under the question).
                Check((TextOf(backText) != nullptr) == c.t.ask1.empty(), "prompts only without the question");
                if (c.t.ask1.empty() && TextOf(switchText) == nullptr) s_compact[std::string(lang) + " " + std::to_string(w)]++;
            }
            // The slide: the content comes in from the turned side, clipped to the card.
            for (float slide : { 0.6f, -0.6f })
            {
                s_case = at + " slide " + std::to_string(slide);
                const TeamView t = Team(6, 3, 4);
                Record(t, w, slide);
                frames++;
                Layout(w, "slide");
                const Item *title = TextOf("Team 3");
                Record(t, w, 0.f);
                const Item *rest = TextOf("Team 3");
                const float restL = rest ? rest->l : 0.f;
                Record(t, w, slide);
                title = TextOf("Team 3");
                Check(title != nullptr && rest != nullptr && std::fabs((title->l - restL) - std::lround(slide * cw)) < 1.5f, "content offset by the slide");
                Check(title != nullptr && title->clipped, "content clipped to the card while it slides");
                bool clip = false;
                for (const Item &it : s_items)
                    if (it.op == UI::Record::OpClip && std::fabs(it.l - cx) < 1.5f && std::fabs((it.r - it.l) - cw) < 1.5f) clip = true;
                Check(clip, "the clip is the card");
                int stubsClipped = 0;
                for (const Item &it : s_items) if (it.clipped && (it.r <= cx || it.l >= cx + cw) && it.op == UI::Record::OpTriangle) stubsClipped++;
                Check(stubsClipped == 0, "the stubs stay put");
            }
        }
    }
    std::string compact;
    for (const auto &c : s_compact) compact += " " + c.first;
    std::printf("team_select_test: Y as its button alone (host font) in:%s\n", compact.empty() ? " none" : compact.c_str());
    std::printf("team_select_test: %d frames (en es pt-BR de it x 400 / 320), smallest fit %.0f%%, %d checks, %d failed\n", frames, s_smallest * 100.f, s_checks, s_failures);
    return s_failures ? 1 : 0;
#else
    std::printf("team_select_test: the SD_TEAM_CAROUSEL=0 build only runs --old\n");
    return 1;
#endif
}
