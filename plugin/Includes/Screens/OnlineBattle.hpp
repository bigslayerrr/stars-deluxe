#pragma once

// Stars Deluxe: the link battle screens in style D "Alola Edge" (the owner approved the online
// mockups on 17 Dec; the design files, screens 04 rules, 05 team,
// 06 ready, and after a battle 14 again, 15 again-cant, 16 cancel). The Battle Tree keeps its own look (Screens/BattleTree.cpp); in a link battle
// BattleTree.cpp hands its two screens (the format picker, the pick screen) over to these.
// The game keeps every key: these screens follow its cursor, as the Battle Tree's do.
//
// The pure parts (view structs, the link flow, the level rule, Draw) build on the PC
// (tests/online_screens_test.cpp); the reading and the OSD hookup are in OnlineBattle.cpp.

#include <string>
#include <vector>

#include "PartyData.hpp"
#include "UI/PokeIcons.hpp"
#include "UI/Raster.hpp"
#include "Widescreen.hpp"
#include "UI/StyleD.hpp"

namespace CTRPluginFramework { class Screen; }

namespace OneScreen
{
    // --- Pure helpers ---

    // Whether the format picker / pick screen in front is a link battle's. A link battle's
    // lobby is scene NBR; it goes NBR > RegulationSelect > NBR (maybe a blank scene between) for
    // the player who picks the rules, then the pick screen (main:006481A0) and Battle. The
    // Battle Tree and Battle Royal go through the field (FieldRo) between their screens, never
    // NBR. So NBR starts a link flow and the field ends it; other scenes keep it.
    class LinkFlow
    {
    public:
        void Scene(const std::string &scene)
        {
            if (scene == "NBR") m_link = true;
            else if (scene == "FieldRo") m_link = false;
        }
        bool Link(void) const { return m_link; }
        void Reset(void) { m_link = false; }
    private:
        bool m_link = false;
    };

    // The rules' "Pokémon level" row as it applies to a team (04: "Lv. 20 -> 50").
    // cap 0: levels stay as they are. raise: lower levels go up to cap too ("Set all to Lv. 50");
    // otherwise only higher ones come down ("Lv. 50 and below").
    struct LinkLevelRule
    {
        int cap = 0;
        bool raise = false;
    };
    // From the row's text: the first number is the cap; "all" in it (the English "Set all to")
    // raises. No number: levels stay. Other languages without "all" read as a cap only, which
    // under-claims (a Lv. 20 shows as 20) rather than shows a wrong level.
    inline LinkLevelRule ParseLevelRule(const std::string &content)
    {
        LinkLevelRule rule;
        for (size_t i = 0; i < content.size(); i++)
            if (content[i] >= '0' && content[i] <= '9')
            {
                int n = 0;
                while (i < content.size() && content[i] >= '0' && content[i] <= '9' && n < 1000)
                    n = n * 10 + (content[i++] - '0');
                rule.cap = n > 0 && n <= 100 ? n : 0;
                break;
            }
        if (rule.cap != 0)
            for (size_t i = 0; i + 3 <= content.size(); i++)
                if ((content[i] == 'a' || content[i] == 'A') && content[i + 1] == 'l' && content[i + 2] == 'l'
                    && (i == 0 || content[i - 1] == ' ') && (i + 3 == content.size() || content[i + 3] == ' '))
                    rule.raise = true;
        return rule;
    }
    inline int LinkBattleLevel(int level, const LinkLevelRule &rule)
    {
        if (rule.cap == 0 || level <= 0) return level;
        return level > rule.cap || rule.raise ? rule.cap : level;
    }

    // The order badge a pick tile's label means (05): "1st"... or "First"...: 1-6, 0 unknown
    // (the label is then shown as it is).
    inline int PickOrder(const std::string &label)
    {
        size_t i = 0;
        while (i < label.size() && label[i] == ' ') i++;
        if (i < label.size() && label[i] >= '1' && label[i] <= '6' && (i + 1 == label.size() || label[i + 1] < '0' || label[i + 1] > '9'))
            return label[i] - '0';
        static const char *const words[6] = { "First", "Second", "Third", "Fourth", "Fifth", "Sixth" };
        for (int k = 0; k < 6; k++)
            if (label.compare(i, std::string(words[k]).size(), words[k]) == 0) return k + 1;
        return 0;
    }

    // A name the game really shows: not empty, not its placeholders ("---", "????", full-width
    // or ASCII digits "１２３...", "ああああ").
    inline bool RealName(const std::string &text)
    {
        if (text.empty() || text[0] == '-' || text[0] == '?') return false;
        if (text.compare(0, 3, "123") == 0) return false;
        if (text.compare(0, 3, "\xEF\xBC\x91") == 0) return false;          // full-width 1
        if (text.compare(0, 6, "\xE3\x81\x82\xE3\x81\x82") == 0) return false;   // ああ
        return true;
    }

    // A Festival Plaza rank as a layout shows it ("Rank 22", "22", "Rang 22"): its number as text
    // ("22"). Empty when the text holds no number, or one outside the game's 1-999 (never a guess).
    inline std::string ParsePlazaRank(const std::string &text)
    {
        for (size_t i = 0; i < text.size(); i++)
        {
            if (text[i] < '0' || text[i] > '9') continue;
            size_t end = i;
            while (end < text.size() && text[end] >= '0' && text[end] <= '9') end++;
            if (end - i > 3 || text[i] == '0') return std::string();
            return text.substr(i, end - i);
        }
        return std::string();
    }

    // Who won a link battle, from the last reading of both sides before the battle scene ended:
    // Pokémon with HP left on this player's side (battle clients 0 and 2) and on the partner's (1
    // and 3); < 0: no reading. Unknown when both or neither still had one (a time-out the game
    // judged, a forfeit, a lost connection): never a guessed result.
    enum class LinkResult : u8 { Unknown, Won, Lost };
    inline LinkResult JudgeLinkBattle(int mineLeft, int theirsLeft)
    {
        if (mineLeft < 0 || theirsLeft < 0) return LinkResult::Unknown;
        if (mineLeft > 0 && theirsLeft == 0) return LinkResult::Won;
        if (mineLeft == 0 && theirsLeft > 0) return LinkResult::Lost;
        return LinkResult::Unknown;
    }

    // The series with one partner since the link started (14's "you won 3-1": this player's wins
    // and losses). Always told from this player's side: their wins
    // first, "you won 3-1" when ahead, "you lost 2-3" when behind, "tied 2-2" when level. One
    // battle whose result isn't known makes the whole score unknown until the link ends: the card
    // then shows no score, never a wrong one.
    struct LinkSeries
    {
        std::string partner;
        int wins = 0, losses = 0;
        bool unsure = false;
        LinkResult last = LinkResult::Unknown;
        void Reset(const std::string &name = std::string())
        {
            partner = name;
            wins = losses = 0;
            unsure = false;
            last = LinkResult::Unknown;
        }
        void Add(LinkResult r)
        {
            if (r == LinkResult::Won) wins++;
            else if (r == LinkResult::Lost) losses++;
            else unsure = true;
            last = r;
        }
        bool Known(void) const { return !unsure && last != LinkResult::Unknown && wins + losses > 0; }
        // Where this player stands over the series: > 0 ahead, < 0 behind, 0 level.
        int Lead(void) const { return wins - losses; }
        // "3–1": this player's wins, then the partner's (en dash, as the mockup). Always this
        // player's side, whoever won the last battle.
        std::string Score(void) const
        {
            return std::to_string(wins) + "\xE2\x80\x93" + std::to_string(losses);
        }
    };

    // --- Views (what each screen shows) ---

    // A Pokémon on a team plate or disc.
    struct OnlineMon
    {
        std::string name;
        int level = 0;
        u8 gender = 2;          // 0 male, 1 female, 2 none
        bool shiny = false, egg = false;
        u8 type = 0;            // first type, for the plate colour
        u16 icon = 0;           // UI::Icons index, 0 none
        bool iconReady = false;
        bool operator==(const OnlineMon &o) const
        {
            return name == o.name && level == o.level && gender == o.gender && shiny == o.shiny && egg == o.egg
                && type == o.type && icon == o.icon && iconReady == o.iconReady;
        }
    };

    // 04: "Who decides the rules?" (this player decided: the picker is only up for them), the
    // format picker with its rules, and the party under the highlighted rules.
    struct OnlineRulesView
    {
        RegulationView v;
        std::vector<std::string> choices;   // the game's question after A (Confirm / Info / Back)
        int choice = -1;
        std::string ask;                    // a question's own text (B: "Would you like to ...?")
        std::string partner;                // empty: not known (no name shown)
        std::string partnerRank;            // "22" (ParsePlazaRank); empty: no rank line
        OnlineMon team[6];
        int teamCount = 0;
        bool operator==(const OnlineRulesView &o) const;
    };

    // 05: the link pick screen.
    struct OnlineTeamView
    {
        PickView v;
        OnlineMon mons[6];                  // by tile
        std::string ask1, ask2;             // the question after Confirm, with its choices
        std::vector<std::string> choices;
        int choice = -1;
        std::string partner;
        std::string partnerRank;            // as OnlineRulesView
        std::string ruleType, ruleName;     // from the format picker, if this player picked it
        std::string ruleChips[4];           // "Lv. 50", "3 to 6 Pokémon"...; empty ones skipped
        std::string allowed;                // the rules' "No. of Pokémon" ("3 to 6"), if known
        std::string timeLeft;               // the game's "TIME REMAINING" ("01:27"), empty if not seen
        bool operator==(const OnlineTeamView &o) const;
    };

    // The game's own prompts in a link flow, as our card (OnlineFlow.cpp): a question or notice
    // with its choices (the cursor gold), or a message alone.
    struct OnlineNativeCardView
    {
        std::string title;                  // the question, or a list's heading
        std::string body;                   // a notice's or message's text
        std::vector<std::string> choices;   // top first
        int cursor = -1;
        bool okChip = false;                // A OK under a notice / message
        bool yesNoChips = false;            // A Yes / B No: a message asking (its buttons unread)
        bool backChip = true;               // B Back under a list
        bool emptyList = false;             // the guest list with nobody in it: the body says so, B Back under it
        bool plazaQuit = false;             // the Plaza's "leave?": a window of its own in Alola Edge and Honeycomb
        // Only there: the title over it (None: the Plaza's), and a page of its own rather than a window over the game.
        UI::StyleD::Mode mode = UI::StyleD::Mode::None;
        bool page = false;
        bool operator==(const OnlineNativeCardView &o) const
        {
            return title == o.title && body == o.body && choices == o.choices && cursor == o.cursor && okChip == o.okChip
                && yesNoChips == o.yesNoChips
                && backChip == o.backChip && emptyList == o.emptyList && plazaQuit == o.plazaQuit && mode == o.mode && page == o.page;
        }
        bool operator!=(const OnlineNativeCardView &o) const { return !(*this == o); }
    };

    // 06: the slim plates over the game's VS intro.
    struct OnlineReadyView
    {
        std::string left, right;            // the names as the game's VS intro has them
        std::string rules;                  // "Single Battle · Normal Rules"
        int count = 0;                      // Pokémon each (this player's pick), 0 unknown
        int level = 0;                      // the rules' level cap (Lv. 50), 0 unknown or none
        bool operator==(const OnlineReadyView &o) const
        {
            return left == o.left && right == o.right && rules == o.rules && count == o.count && level == o.level;
        }
    };

    // 14 / 15: "Would you like to keep playing?" after a link battle (scene NBR): the game's two
    // options (its own words), the same-rules one greyed when the party no longer fits (15).
    // 16: "Cancel the battle?" (B there), the game's Yes / No list on top.
    struct OnlineAgainView
    {
        std::string question;               // the game's question (empty: our wording)
        std::string options[2];             // "Play with the same rules", "Play with different rules"
        int cursor = 0;                     // the game's cursor on them
        bool cant = false;                  // 15: same rules can't be played
        std::string partner;
        std::string rules;                  // "Single Battle · Normal Rules" if known
        LinkSeries series;                  // the score line ("you won 3–1") when series.Known()
        // 16: the Yes / No card over it (cancelQuestion non-empty).
        std::string cancelQuestion;
        std::vector<std::string> cancelChoices;
        int cancelCursor = -1;
        bool operator==(const OnlineAgainView &o) const
        {
            return question == o.question && options[0] == o.options[0] && options[1] == o.options[1] && cursor == o.cursor
                && cant == o.cant && partner == o.partner && rules == o.rules && series.Known() == o.series.Known()
                && series.Score() == o.series.Score() && series.last == o.series.last && cancelQuestion == o.cancelQuestion
                && cancelChoices == o.cancelChoices && cancelCursor == o.cancelCursor;
        }
    };

    // --- Drawing (the game's scene stays visible behind) ---
    // Authored in the mockups' 1080p design px with UI/Design (slices, Nunito text): the canvas
    // must be a recording one whose list started with Design::Begin (SplitLayer::wide).
    void DrawOnlineRules(UI::Canvas &canvas, const OnlineRulesView &view);
    void DrawOnlineTeam(UI::Canvas &canvas, const OnlineTeamView &view);
    void DrawOnlineReady(UI::Canvas &canvas, const OnlineReadyView &view);
    void DrawOnlineNativeCard(UI::Canvas &canvas, const OnlineNativeCardView &view);
    // The native card's choice plates as tap areas (the layers' 400 x 240 space), in order,
    // collected while `sink` is set (OnlineFlow: hosts whose taps land on the picture).
    void CaptureNativeChoiceHits(std::vector<UI::Rect> *sink);
    void DrawOnlineAgain(UI::Canvas &canvas, const OnlineAgainView &view);

    // Shared by the battle and trade screens (OnlineBattle.cpp).
    namespace OnlineDraw
    {
        // Mockup px (1920 x 1080) to the 400 x 240 canvas.
        constexpr int X(int px) { return px * 400 / 1920; }
        constexpr int Y(int px) { return px * 240 / 1080; }
        // Text in a box, shrunk by the host to the box's height (the mockups' type is smaller
        // than the theme's Small line).
        void Text(UI::Canvas &canvas, const std::string &text, const UI::Rect &box, UI::Color color,
                  bool center = false, bool right = false);
        // The "Link Battle" / "Link Trade" header tab with "with Kai" beside it (every screen).
        void Header(UI::Canvas &canvas, bool trade, const std::string &partner, const std::string &sub = std::string());
        // A partner / player plate: disc with the initial, name, a status chip on the right.
        void PlayerPlate(UI::Canvas &canvas, const UI::Rect &r, const std::string &name, const std::string &line,
                         const std::string &status, UI::Color statusFill, UI::Color disc);
        // A team plate (05, 07): type-coloured hex plate, the icon disc, name and level.
        void TeamPlate(UI::Canvas &canvas, const UI::Rect &r, const OnlineMon &mon, bool selected, bool dimmed, u16 tag,
                       const UI::PokeIcon *icon = nullptr);
        // The Pokémon's icon in a round disc (UI::Icons; nothing inside when not loaded).
        // `icon` (a box icon from the PC's own cache) wins over mon.icon.
        void MonDisc(UI::Canvas &canvas, int cx, int cy, int radius, const OnlineMon &mon, const UI::PokeIcon *icon = nullptr);
        // "with {name}", or empty for an unknown partner.
        std::string WithPartner(const std::string &partner);
        // The partner's name, or "Your partner".
        std::string PartnerName(const std::string &partner);
    }

    // --- Plugin (OnlineBattle.cpp) ---

    // The partner's name as the Plaza's invite / connection layout showed it last (Parts_00 >
    // TextBox_00, see the 03b device dumps); empty if not seen.
    std::string OnlinePartner(void);
    void OnlineSetPartner(const std::string &name);
    // The partner's Festival Plaza rank ("22"), empty if not read. TODO(device): no pane or
    // address for it is known yet (OnlineBattle.cpp PartnerRankPane); until one is, this stays
    // empty and the plates show no rank line, as before.
    std::string OnlinePartnerRank(void);
    // In the Festival Plaza or one of the scenes it opens (the field with JoinFestaSubScreen was
    // the last field seen). The online screens only read panes while this holds.
    bool OnlineInPlaza(void);
    // The rules picked last in this link flow ("Single Battle", "Normal Rules", the five rows).
    bool OnlineLastRules(RegulationView &out);

    // Plugin thread, from BattleTreeUpdate each frame: reads the link battle screens when
    // `link` (LinkFlow) says the format picker / pick screen is a link battle's. True while one
    // of 04 / 05 / 06 shows (BattleTree then draws nothing of its own).
    // `team` / `teamCount`: the battle team BattleTree read on its team select (TeamSelect), whose
    // nicknames name the pick screen's tiles; the party is tried after it.
    bool OnlineBattleUpdate(const std::string &scene, u32 sceneManager, bool link, const Pk7 *team, int teamCount);
    bool OnlineBattleShown(void);
    bool OnlineBattleTakesTaps(void);       // its button hints take taps (phones, Mac), only in the new looks
    // 05 is up (the link pick screen): START confirms there (OnlineFlow taps the game's Confirm).
    bool OnlineTeamPickShown(void);
    // The NBR buttons' cursor (Common_Cursor_L), its height on screen; false if not seen.
    bool OnlineNbrCursorY(float &y);
    // Drawing thread, from BattleTreeOnScreen (the Panel's callback, so screenshots have it).
    bool OnlineBattleOnScreen(const CTRPluginFramework::Screen &screen);

    // Console: "online preview rules|team|ready|again|cant|cancel|tpick|offer|tconfirm|tsend|tevo|off" and
    // "online status". Previews draw sample data (Kai, Charjabug <-> Machoke, as in the
    // mockups) over whatever is on screen until "online preview off". False if not ours.
    bool OnlineBattleTradeCommand(const std::string &line, std::string &out);
    // The preview asked for ("" none); the trade screens read it (OnlineTrade.cpp).
    const std::string &OnlinePreview(void);
}
