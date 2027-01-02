#pragma once

// Native move learning (W6-1): when a Pokémon levels up and wants a fifth
// move, the game asks on the bottom screen whether to forget an old move and
// then lists the four moves and the new one (the WazaOshie screen). This is
// the top-screen version: the four moves and the new one with type, PP,
// power and category; pick the move to forget (or don't learn), confirm, and
// the choice is carried out on the game's own screens through the action
// layer (MoveLearnAction). Pure, with no CTRPF dependency, so tests/ can
// build it on the PC; Screens/MoveLearn.cpp feeds it the game
// (docs/MOVE-LEARN.md).

#include <string>

#include "ActionQueue.hpp"
#include "Settings.hpp"
#include "UI/Raster.hpp"

namespace OneScreen
{
namespace Screens
{
    // What the game's bottom screen shows of the move learning.
    enum class LearnStage : u8
    {
        None,       // nothing of it
        Ask,        // "Forget an old move" / "Keep old moves!"
        List,       // WazaOshie: the four moves and the new one
        Confirm,    // WazaOshie: one move's page, "Forget this move" / "Give up on learning the move"
    };

    // One move as the screen shows it; type and category 0xFF if unknown.
    struct LearnMove
    {
        u16 move = 0;
        std::string name;
        u8 type = 0xFF;
        u8 category = 0xFF;     // 0 status, 1 physical, 2 special
        u8 power = 0;           // 0: none ("—")
        u8 accuracy = 0;        // 101: never misses
        u8 pp = 0, maxPp = 0;
    };

    struct LearnSnapshot
    {
        LearnStage stage = LearnStage::None;
        std::string monName;
        u8 moveCount = 0;
        LearnMove moves[4];
        LearnMove newMove;
        bool actionRunning = false; // an action is driving the bottom screen
        std::string panelKey = "L+R";
        // Outside battle (TM, Rare Candy): the game shows nothing beside the list, so the HD page
        // adds a card with the Pokemon and the highlighted move's description.
        bool field = false;
        u8 level = 0;
        std::string newDescription, cursorDescriptions[5];   // the new move's; rows 0-3 and 4 (= new)
        // Alola Edge / Honeycomb (MoveLearnStyled.hpp).
        UiStyle uiStyle = UiStyle::Current;
        bool reducedMotion = false;
        UI::u32 nowMs = 0;              // 0: no motion
        float scale = 1.f;              // [battle] battle_size; 1 outside battle
        u8 monType = 0;                 // its first type
        u16 icon = 0;                   // UI/IconService index
        bool iconReady = false;
    };

    // Identity of the choice shown to the player, not the transient row number.
    struct LearnSelectionStamp
    {
        std::string mon;
        u8 count = 0, level = 0;
        bool field = false;
        u16 next = 0, rows[4] = {};
        static LearnSelectionStamp Of(const LearnSnapshot &snap)
        {
            LearnSelectionStamp r;
            r.mon = snap.monName; r.count = snap.moveCount; r.level = snap.level;
            r.field = snap.field; r.next = snap.newMove.move;
            for (u8 i=0; i<snap.moveCount && i<4; ++i) r.rows[i] = snap.moves[i].move;
            return r;
        }
        bool Same(const LearnSelectionStamp &o) const
        {
            if (mon!=o.mon || count!=o.count || level!=o.level || field!=o.field || next!=o.next) return false;
            for (u8 i=0; i<4; ++i) if (rows[i]!=o.rows[i]) return false;
            return true;
        }
    };

    enum class LearnPage : u8
    {
        Hidden,     // not asked, or not settled yet
        Choose,     // the four moves and the new one (row 4 = don't learn)
        Confirm,    // "Forget X and learn Y?" / "Don't learn Y?"
        Working,    // the action runs
        Done,       // the game is printing the result
    };

    struct LearnOutput
    {
        const ActionDef *action = nullptr;  // start now
        bool capture = false;               // keep LearnKeys from the game this frame
        bool holdA = false;                 // no capture, but keep A from it: its "Forget this move?" is up and nothing of ours
    };

    // HID key bits (same values as CTRPF's Key::).
    namespace LearnKeys
    {
        const u32 A = 1u << 0, B = 1u << 1, R = 1u << 8, L = 1u << 9, DUp = 1u << 6, DDown = 1u << 7;
        const u32 CPadUp = 1u << 30, CPadDown = 1u << 31;
        const u32 Up = DUp | CPadUp, Down = DDown | CPadDown;
    }
    // L and R too: with Button Mode L=A the game reads L as A, and answered its own list with it.
    const u32 LearnCaptureKeys = LearnKeys::A | LearnKeys::B | LearnKeys::DUp | LearnKeys::DDown | LearnKeys::L | LearnKeys::R;
    // The keys as our page reads them: L is A for a player with that Button Mode.
    inline u32 LearnPressed(u32 pressed, bool lIsA) { return lIsA && (pressed & LearnKeys::L) ? pressed | LearnKeys::A : pressed; }

    // Row the "don't learn" choice has (after the four moves).
    const u8 LearnSkipRow = 4;

    // The action that carries out a choice from Ask or List: row 0-3 forgets
    // that move and learns the new one, LearnSkipRow gives up on it. Both go
    // through the game's WazaOshie screen: tap the row, then the first
    // button of its page ("Forget this move" / "Give up on learning the
    // move"). nullptr for another row.
    const ActionDef *MoveLearnAction(u8 row);
    // The same choice outside battle (the WazaOshie scene of a TM or a Rare Candy).
    const ActionDef *MoveLearnFieldAction(const ActionDef *battleAction);

    struct LearnView;
    struct LearnClock;

    class MoveLearnMenu
    {
    public:
        // Frames the game's question or list must have been up before the
        // screen shows (it slides in), and how long the result stays.
        static const u32 ShowFrames = 30;
        static const u32 ShowUnreadFrames = 120;    // while the learner's moves aren't read yet
        static const u32 DoneFrames = 240;
        // The action's own timeouts are shorter; this only frees the screen
        // if it never hears back.
        static const u32 WorkingFrames = 900;

        // `pressed`: keys newly pressed this frame (real input, before capture).
        LearnOutput Update(const LearnSnapshot &snap, u32 pressed);
        // A tap at (x, y) (layer space; phones, Mac): on the list a move or "Don't learn" (the
        // cursor goes there, returns A); on the question "Forget it" (A) or Back (B). 0: nothing.
        u32 Tap(UI::s32 x, UI::s32 y, const LearnSnapshot &snap);
        // The action from Update ended.
        void ActionDone(bool ok);

        LearnPage Page(void) const { return m_page; }
        // The check has just come up: "A Choose" stands where the list had it, so the second tap of a
        // double tap forgot the move without a look.
        bool HintTooSoon(void) const { return m_page == LearnPage::Confirm && m_frames < 30; }
        u8 Cursor(void) const { return m_cursor; }
        bool Visible(void) const { return m_page != LearnPage::Hidden; }
        // Outside battle the game's own screen comes straight back after a TM or Rare Candy:
        // the result page steps aside then (it held the screen buffer, so the HD Bag couldn't
        // draw and the game's original Bag showed for a moment).
        void DismissDone(void) { if (m_page == LearnPage::Done) Go(LearnPage::Hidden); }
        const std::string &Note(void) const { return m_note; }
        // What was chosen ("forgot Splash, learned Baby-Doll Eyes"), for the
        // Done page and the log.
        const std::string &Result(void) const { return m_result; }      // in English, for the log
        const std::string &ForgotLine(void) const { return m_forgot; }  // the same as the player reads it, in two lines
        const std::string &LearnedLine(void) const { return m_learned; }

        UI::Rect Area(void) const;
        void Draw(UI::Canvas &canvas, const LearnSnapshot &snap) const;
        std::string DrawKey(const LearnSnapshot &snap) const;
        // Drawn by MoveLearnStyled.cpp (ui_style D / E on a host that has our slices), and whether something still moves.
        bool Styled(void) const { return m_style != UiStyle::Current; }
        bool PanelUp(void) const { return Styled() && m_page != LearnPage::Hidden && m_page != LearnPage::Done; }
        bool Moving(const LearnSnapshot &snap) const;
        // "move-learn: page choose, cursor 1 (Splash)" for the log.
        std::string Status(const LearnSnapshot &snap) const;

    private:
        void Go(LearnPage page);
        LearnView View(const LearnSnapshot &snap) const;
        LearnClock ClockAt(const LearnSnapshot &snap) const;

        LearnPage m_page = LearnPage::Hidden;
        bool m_unread = false;      // the page is up without the moves
        LearnSelectionStamp m_identity;
        bool m_identityShown = false;
        u8 m_cursor = 0;
        bool m_field = false;
        u32 m_stable = 0;       // frames the game's question / list has been up
        u32 m_frames = 0;       // frames on this page
        std::string m_note;
        std::string m_result;
        std::string m_choice;   // set when the action starts, becomes m_result
        std::string m_forgot, m_learned;
        bool m_answered = false;    // the game stays on Ask/List for a moment after the action
        // D / E: the look, the result's names, when things happened (ms).
        UiStyle m_style = UiStyle::Current;
        float m_scale = 1.f;
        std::string m_doneMon, m_doneOld, m_doneNew;
        UI::u32 m_now = 0, m_shownMs = 0, m_cursorMs = 0, m_askMs = 0, m_doneMs = 0;
        int m_from = -1;
    };

    // "Forget Splash and learn Baby-Doll Eyes?" / "Don't learn Baby-Doll Eyes?"
    std::string LearnQuestion(const LearnSnapshot &snap, u8 row);
    // "40" or "-" (no power), "100" or "-" (never misses); the small font
    // has only ASCII.
    std::string LearnPowerText(u8 power);
    std::string LearnAccuracyText(u8 accuracy);
}
}
