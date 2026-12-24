#pragma once

// The redesigned switch prompt: "X is about to send in Y. Will you
// switch your Pokémon?", asked by the game in the Switch battle style after a foe faints. It
// replaces the game's bottom-screen panel with a two-line message (names in yellow), a green
// "Switch Pokémon" plate, a pink "Keep Battling" plate and A / B chips, in style D (Alola Edge)
// or E (Hau'oli Honeycomb) from the Battle/UI Style setting. Off unless [battle] switch_prompt = on,
// and only with the host drawing (the 3DS screens keep the game's own). The layout and
// motion of the mockups' frame 08 (BUILD-SPEC sections 1 and 2), drawn by BattleHud.
//
// Pure code (no CTRPF): BattleMenu routes the page and answers the game's question with the
// existing battle_ask.first / battle_ask.second taps; this file holds what is shown and where.

#include <string>
#include <vector>

#include "Settings.hpp"
#include "UI/Raster.hpp"
#include "UI/StyleD.hpp"
#include "Screens/BattleHud.hpp"

namespace OneScreen
{
namespace Screens
{
    using UI::u8;
    using UI::u16;
    using UI::u32;
    using UI::s32;

    // The message ID (Battle.cpp: question view +0x230 -> +0x104) of "Will you switch your
    // Pokémon?". TODO(device probe): not read on a device yet, so 0 (unknown). Until it is, the
    // prompt is recognised only by the game's own English text (below), and every other question
    // keeps the game's screen. To probe: switch_prompt = on, Switch battle style, KO a trainer's
    // Pokémon; the log's "battle-ui: page game, message 0x.." line while the question is up.
    static const u16 QuestionSwitchPokemon = 0;

    // Whether the battle's two-choice question `question` (with the game's current message
    // `gameText`, may be empty) is the switch question. Never the two questions the menu already
    // knows ("Use next Pokémon?", learning a move).
    bool IsSwitchQuestion(u16 question, const std::string &gameText);

    // The two lines: the send-in line and the question, as runs (names marked). From the game's own
    // message when it was read (its language), else from our own texts (TR).
    struct SwitchPromptText
    {
        std::vector<UI::StyleD::Run> lines[2];
        bool fromGame = false;
    };
    // `names`: names to show in yellow when they appear in the message (the foe's party, the
    // trainer when known). Longest first, whole words only.
    SwitchPromptText BuildSwitchPromptText(const std::string &gameText, const std::vector<std::string> &names);
    std::string PlainLine(const SwitchPromptText &text, int line);

    UI::StyleD::Look SwitchPromptLook(UiStyle style);   // Current and AlolaEdge: D; Honeycomb: E

    // Where everything goes (BUILD-SPEC §1 "Switch prompt (08)"). Two layers: the
    // two-line message flag at the top left (BattleScreen's flag layer, FlagBox) and the plates
    // with their chips at the bottom right (the menu layer, SwitchPromptArea).
    struct SwitchPromptLayout
    {
        Hud::Flag flag;
        Hud::SwitchPlates plates;
        UI::Rect flagBox, area;
        bool linesFit = true;   // W <= 1400 at S >= 26 (else the host squeezes the lines)
        bool labelsFit = true;  // both plate labels within 360 px at S >= 20
        bool chipsFit = true;   // the chip row stays inside the plates' layer
    };
    static const s32 SwitchPromptMinSize = 26;
    // The page's labels: plate 0, plate 1 (also the B chip), the A chip.
    using SwitchPromptLabels = Hud::SwitchLabels;
    SwitchPromptLabels SwitchPromptTr(void);   // ours (TR)
    SwitchPromptLayout LayoutSwitchPrompt(const SwitchPromptText &text, UI::StyleD::Look look,
                                          const SwitchPromptLabels &labels);
    UI::Rect SwitchPromptArea(UI::StyleD::Look look = UI::StyleD::Look::D);
    // The incoming Pokémon's icon: the last name marked in line 1 that is one of the foe's party
    // (`names`, with their icons in `icons`); 0 if none.
    u16 SwitchPromptIcon(const SwitchPromptText &text, const std::vector<std::string> &names, const std::vector<u16> &icons);

    // The plates and chips (the menu layer); `cursor` 0 Switch, 1 Keep Battling; `clock` the motion
    // (BUILD-SPEC §2 "Switch prompt motion"; the default is at rest).
    void DrawSwitchPrompt(UI::Canvas &canvas, const SwitchPromptText &text, UI::StyleD::Look look, u8 cursor,
                          const SwitchPromptLabels &labels, const Hud::Clock &clock = Hud::Clock());
    // The message flag (the flag layer).
    void DrawSwitchPromptFlag(UI::Canvas &canvas, const SwitchPromptText &text, UI::StyleD::Look look, u16 icon,
                              const Hud::Clock &clock = Hud::Clock());

    // A tap at (x, y) (layer space): on the Switch plate the cursor goes there and A is pressed; on
    // Keep Battling, B. 0 when on neither. (The chips are prompts and are hit-tested before this.)
    u32 TapSwitchPrompt(s32 x, s32 y, u8 &cursor, const SwitchPromptText &text, UI::StyleD::Look look);
}
}
