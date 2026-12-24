// The redesigned switch prompt (Screens/BattleSwitchPrompt.hpp). Laid out and timed from
// the battle mockups' BUILD-SPEC (the design files, section 1 "Switch prompt (08)", section 2
// "Switch prompt motion"); the drawing itself is in BattleHud.cpp (flag, plates, chips), shared
// with the other D / E battle screens.

#include "Screens/BattleSwitchPrompt.hpp"

#include <algorithm>

#include "Lang.hpp"
#include "Screens/BattleMenu.hpp"
#include "UI/Theme.hpp"
#include "UI/Slices.hpp"

namespace OneScreen
{
namespace Screens
{
    using namespace UI;
    namespace SD = UI::StyleD;

    static const char *const EnglishQuestion = "Will you switch your Pok";   // é in either encoding after it
    static const char *const EnglishSending = " is about to send in ";

    bool IsSwitchQuestion(u16 question, const std::string &gameText)
    {
        if (question == QuestionNextPokemon || question == QuestionForgetMove)
            return false;
        if (QuestionSwitchPokemon != 0 && question == QuestionSwitchPokemon)
            return true;
        // Until the message ID is probed: the game's own English text, and in its other languages
        // a last sentence that is a question about a Pokémon and has that language's
        // word for switching. The words are common ones, not the game's lines (not available here): one
        // that doesn't match keeps the game's own screen, as before.
        if (gameText.find(EnglishQuestion) != std::string::npos) return true;
        std::string t = gameText;
        while (!t.empty() && (t.back() == ' ' || t.back() == '\n')) t.pop_back();
        const auto ends = [&](const std::string &tail) { return t.size() >= tail.size() && t.compare(t.size() - tail.size(), tail.size(), tail) == 0; };
        if (!ends("?") && !ends("\xEF\xBC\x9F")) return false;   // ? or full-width
        size_t start = 0;
        for (const char *stop : { ". ", "! ", "? ", "\n", "\xE3\x80\x82", "\xEF\xBC\x81", "\xC2\xBF" })   // 。 ！ ¿
        {
            const size_t at = t.rfind(stop);
            if (at != std::string::npos && at + 3 < t.size()) start = std::max(start, at + std::string(stop).size());
        }
        const std::string q = t.substr(start);
        const auto has = [&](const char *w) { return q.find(w) != std::string::npos; };
        const bool pokemon = has("Pok") || has("\xE3\x83\x9D\xE3\x82\xB1\xE3\x83\xA2\xE3\x83\xB3")       // ポケモン
                             || has("\xED\x8F\xAC\xEC\xBC\x93\xEB\xAA\xAC")                                // 포켓몬
                             || has("\xE5\xAE\x9D\xE5\x8F\xAF\xE6\xA2\xA6") || has("\xE5\xAF\xB6\xE5\x8F\xAF\xE5\xA4\xA2");   // 宝可梦 / 寶可夢
        // Spanish and Italian cambi-, German wechseln / austauschen, French changer; then
        // いれかえ, 入れ替え, こうたい, 交代; 교체, 바꾸; 替换, 替換, 更换, 更換.
        static const char *const change[] = { "cambi", "Cambi", "wechsel", "tausch", "chang", "Chang",
            "\xE3\x81\x84\xE3\x82\x8C\xE3\x81\x8B\xE3\x81\x88", "\xE5\x85\xA5\xE3\x82\x8C\xE6\x9B\xBF\xE3\x81\x88",
            "\xE3\x81\x93\xE3\x81\x86\xE3\x81\x9F\xE3\x81\x84", "\xE4\xBA\xA4\xE4\xBB\xA3",
            "\xEA\xB5\x90\xEC\xB2\xB4", "\xEB\xB0\x94\xEA\xBE\xB8",
            "\xE6\x9B\xBF\xE6\x8D\xA2", "\xE6\x9B\xBF\xE6\x8F\x9B", "\xE6\x9B\xB4\xE6\x8D\xA2", "\xE6\x9B\xB4\xE6\x8F\x9B" };
        if (!pokemon) return false;
        for (const char *w : change)
            if (has(w)) return true;
        return false;
    }

    static bool WordByte(unsigned char c)
    {
        return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c >= 0x80;
    }

    static std::string Trim(const std::string &s)
    {
        size_t a = 0, b = s.size();
        while (a < b && s[a] == ' ') a++;
        while (b > a && s[b - 1] == ' ') b--;
        return s.substr(a, b - a);
    }

    // `line` as runs, with every whole-word occurrence of a name marked (longest names first, no
    // overlaps).
    static std::vector<SD::Run> Mark(const std::string &line, std::vector<std::string> names)
    {
        std::sort(names.begin(), names.end(), [](const std::string &a, const std::string &b) { return a.size() > b.size(); });
        std::vector<bool> marked(line.size(), false);
        for (const std::string &name : names)
        {
            if (name.empty()) continue;
            for (size_t at = line.find(name); at != std::string::npos; at = line.find(name, at + 1))
            {
                const size_t end = at + name.size();
                const bool startOk = at == 0 || !WordByte((unsigned char)line[at - 1]) || !WordByte((unsigned char)name[0]);
                const bool endOk = end == line.size() || !WordByte((unsigned char)line[end])
                                   || !WordByte((unsigned char)name[name.size() - 1]);
                bool free = true;
                for (size_t i = at; i < end && free; i++) free = !marked[i];
                if (startOk && endOk && free)
                    for (size_t i = at; i < end; i++) marked[i] = true;
            }
        }
        std::vector<SD::Run> runs;
        for (size_t i = 0; i < line.size();)
        {
            size_t j = i;
            while (j < line.size() && marked[j] == marked[i]) j++;
            runs.push_back(SD::Run{ line.substr(i, j - i), marked[i] });
            i = j;
        }
        return runs;
    }

    // Where the question starts in the game's message: the English question, else after the last
    // sentence end (". ", "! ", "? ") before the end. npos: no second sentence.
    static size_t QuestionStart(const std::string &text)
    {
        const size_t english = text.find(EnglishQuestion);
        if (english != std::string::npos && english > 0)
            return english;
        // Japanese and Chinese have no space after a sentence.
        for (const char *stop : { "\xE3\x80\x82", "\xEF\xBC\x81" })
            if (const size_t at = text.rfind(stop); at != std::string::npos && at + 3 < text.size()) return at + 3;
        size_t best = std::string::npos;
        for (size_t i = 0; i + 2 < text.size(); i++)
            if ((text[i] == '.' || text[i] == '!' || text[i] == '?') && text[i + 1] == ' ')
                best = i + 2;
        return best;
    }

    SwitchPromptText BuildSwitchPromptText(const std::string &gameText, const std::vector<std::string> &names)
    {
        SwitchPromptText out;
        const std::string text = Trim(gameText);
        std::string line[2];
        if (!text.empty())
        {
            const size_t q = QuestionStart(text);
            line[0] = Trim(q == std::string::npos ? text : text.substr(0, q));
            line[1] = q == std::string::npos ? std::string() : Trim(text.substr(q));
            out.fromGame = true;
        }
        else
        {
            line[0] = TR("battle.switch.sending", "Your opponent is about to send in another Pok\xC3\xA9mon.",
                         "Switch prompt, line 1, when the game's own message can't be read. Max 52");
            line[1] = TR("battle.switch.question", "Will you switch your Pok\xC3\xA9mon?",
                         "Switch prompt, line 2 (the question), when the game's own message can't be read. Max 40");
        }
        std::vector<std::string> marks = names;
        // English: the trainer is everything before "is about to send in" (their class and name).
        const size_t sending = line[0].find(EnglishSending);
        if (out.fromGame && sending != std::string::npos && sending > 0)
            marks.push_back(line[0].substr(0, sending));
        for (int i = 0; i < 2; i++)
            out.lines[i] = Mark(line[i], marks);
        return out;
    }

    std::string PlainLine(const SwitchPromptText &text, int line)
    {
        std::string out;
        for (const SD::Run &r : text.lines[line & 1]) out += r.text;
        return out;
    }

    SD::Look SwitchPromptLook(UiStyle style)
    {
        return style == UiStyle::Honeycomb ? SD::Look::E : SD::Look::D;
    }

    SwitchPromptLabels SwitchPromptTr(void)
    {
        SwitchPromptLabels l;
        l.plate[0] = TR("battle.switch.switch", "Switch Pok\xC3\xA9mon", "Switch prompt: the green plate (send in another of yours). Max 16");
        l.plate[1] = TR("battle.switch.keep", "Keep Battling", "Switch prompt: the pink plate and the B chip (keep the one in battle). Max 16");
        l.choose = TR("battle.switch.choose", "Choose", "Switch prompt: the A chip under the plates. Max 12");
        return l;
    }

    Rect SwitchPromptArea(SD::Look look)
    {
        return Hud::SwitchPlatesBox(look);
    }

    SwitchPromptLayout LayoutSwitchPrompt(const SwitchPromptText &text, SD::Look look, const SwitchPromptLabels &labels)
    {
        SwitchPromptLayout l;
        const int count = text.lines[1].empty() ? 1 : 2;
        // Always the two-line flag (§1): a one-line text keeps its height, the second row empty.
        std::vector<SD::Run> lines[2] = { text.lines[0], text.lines[1] };
        l.flag = Hud::LayoutFlag(lines, 2, look);
        (void)count;
        l.flagBox = Hud::FlagBox(l.flag, look);
        l.plates = Hud::LayoutSwitchPlates(labels);
        l.area = SwitchPromptArea(look);
        l.linesFit = l.flag.fits && l.flag.size >= SwitchPromptMinSize;
        l.labelsFit = l.plates.fit[0] && l.plates.fit[1];
        l.chipsFit = UI::Slices::SX(l.plates.chipX[0]) >= l.area.x && UI::Slices::SX(l.plates.chipX[1] + l.plates.chipW[1]) <= 400.f;
        return l;
    }

    u16 SwitchPromptIcon(const SwitchPromptText &text, const std::vector<std::string> &names, const std::vector<u16> &icons)
    {
        u16 icon = 0;
        for (const SD::Run &r : text.lines[0])
            if (r.name)
                for (size_t i = 0; i < names.size() && i < icons.size(); i++)
                    if (names[i] == r.text && icons[i] != 0)
                        icon = icons[i];
        return icon;
    }

    void DrawSwitchPrompt(Canvas &canvas, const SwitchPromptText &, SD::Look look, u8 cursor, const SwitchPromptLabels &labels,
                          const Hud::Clock &clock)
    {
        Hud::DrawSwitchPlates(canvas, labels, look, cursor & 1, clock);
    }

    void DrawSwitchPromptFlag(Canvas &canvas, const SwitchPromptText &text, SD::Look look, u16 icon, const Hud::Clock &clock)
    {
        SwitchPromptLayout l = LayoutSwitchPrompt(text, look, SwitchPromptTr());
        l.flag.icon = icon;
        Hud::DrawSwitchFlag(canvas, l.flag, look, clock);
    }

    u32 TapSwitchPrompt(s32 x, s32 y, u8 &cursor, const SwitchPromptText &, SD::Look look)
    {
        const int i = Hud::SwitchPlateAt(x, y, look);
        if (i < 0) return 0;
        cursor = (u8)i;
        return i == 0 ? BattleKeys::A : BattleKeys::B;
    }
}
}
