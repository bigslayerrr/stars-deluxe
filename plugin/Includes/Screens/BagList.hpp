#pragma once

#include <algorithm>

// The native Bag (P2-4, W7-3): the game's Bag as the plugin reads it, the
// pocket and list logic, the driver that carries out a choice on the hidden
// bottom screen one tap or press at a time, what a choice did, the pocket
// icons and item descriptions read from the RomFS, and drawing. Pure C++ (no
// CTRPF), so tests/ can build it on the PC; Screens/Bag.cpp runs it in the
// plugin. See docs/BAG.md.

#include <string>
#include <vector>

#include "ActionQueue.hpp"
#include "RomfsText.hpp"
#include "Screens/PartyMenu.hpp"
#include "UI/GameAssets.hpp"
#include "UI/Raster.hpp"

namespace OneScreen
{
    // The Bag's pocket tabs, left to right, as numbered by the game (its tab
    // index, docs/BAG.md). The last, Z-Crystals, is there only once the player has
    // a Z-Crystal: then the game shows 8 tabs (BagGame::tabs), else 7.
    static const int BagTabCount = 8;
    static const int BagTabZCrystals = 7;

    struct BagTab
    {
        const char *name;       // for commands and the log: "medicine"
        const char *label;      // the pocket's name, as the game shows it
        const char *button;     // LayoutButtons name of the game's tab
        const char *icon;       // its icon in the Bag layout (a/0/6/5) when selected
        const char *iconOff;    // and when not
    };

    const BagTab &BagTabAt(int tab);
    const char *BagTabLabel(int tab);   // the label in the player's language
    int BagTabFind(const std::string &name);    // -1 if unknown

    // Entries of the game's item menu (and its Yes/No question), as the game
    // lists them in its menu param (docs/BAG.md).
    namespace BagCommand
    {
        static const u8 Use = 0x00, On = 0x01, Off = 0x02, Give = 0x03, FreeSpace = 0x04, ReturnToPocket = 0x05,
                        Cancel = 0x11, Yes = 0x12, No = 0x13;
    }
    // Short labels ("Give" for the game's "Give to Pokémon"); "Option 0x07"
    // style for unknown ones.
    const char *BagCommandLabel(u8 command);        // in English, for the log
    std::string BagCommandWord(u8 command);         // as the player reads it

    // What the game's Bag is doing.
    enum class BagMode : u8
    {
        None,       // not the field Bag, or its objects don't check out
        List,       // the item list waits for input
        Menu,       // a menu: the item menu, or Yes/No (BagGame::YesNo)
        Pick,       // "Which Pokémon...?": the party column takes the cursor
        Message,    // a message box waits for A
        Busy,       // between those (animations)
    };

    struct BagItem
    {
        u16 id = 0;
        u16 count = 0;
        bool isNew = false;
        // Stars Deluxe: the item's icon once loaded (Bag.cpp keeps it while shown), else nullptr.
        const UI::Image *icon = nullptr;
    };

    // One frame of the game's Bag, read by Screens/Bag.cpp.
    struct BagGame
    {
        BagMode mode = BagMode::None;
        int tab = -1;                   // 0..BagTabCount-1
        int tabs = BagTabCount - 1;     // tabs the game shows: 8 with the Z-Crystals pocket, else 7
        std::vector<BagItem> items;     // the open pocket, in the game's order
        int visible = 0;                // rows in the game's window (7, fewer for short lists)
        int cursorRow = 0;              // the game's cursor, row in its window
        int scroll = -1;                // first item in the window; -1 while it scrolls
        std::vector<u8> commands;       // Menu: its entries (BagCommand)
        int partyCursor = -1;           // Pick: the party slot the cursor is on
        u16 item = 0;                   // the item the game's menu / pick is about
        bool over = false;              // List: something lies over it (the "which move?" list of an Ether)
        // Stars Deluxe: the MyItem pocket (Party.hpp's Pocket order) whose slots hold every item listed
        // (Screens/BagRead.hpp BagListPocket); -1 for an empty list, the Free Space's mix, or unknown.
        int listPocket = -1;

        bool Valid(void) const { return mode != BagMode::None; }
        int  Index(void) const { return scroll < 0 ? -1 : scroll + cursorRow; }
        bool YesNo(void) const
        {
            return mode == BagMode::Menu && commands.size() == 2 && commands[0] == BagCommand::Yes;
        }
        // Rough identity of what is on the screen, to tell when it settles.
        u32 Signature(void) const;
    };

    // --- Native list cursor ---

    // Rows the native list shows.
    static const int BagListRows = 5;

    // What a tap at (x, y) in the HD Bag's 400 x 240 space is on (phones, Mac): the pocket tab's
    // left or right half, a list row (index on screen), a menu entry (of `menuCount`), or a
    // party plate (Pick mode).
    // Pocket: a pocket icon along the bottom (index = the pocket); PromptA / PromptB: the footer's
    // A and B prompts. Choice (an answer on a card), More / Less (the amount to sell): only from
    // BagStyledHitTest.
    struct BagHit { enum Kind { None, TabLeft, TabRight, Row, Menu, Plate, Pocket, PromptA, PromptB, Choice, More, Less } kind = None; int index = -1; };
    BagHit BagHitTest(int x, int y, BagMode mode, int menuCount, int plates, int tabs = BagTabCount - 1);
    // Up / down with wrap (as the game's list); 0 for an empty list.
    int BagMoveCursor(int cursor, int delta, int count);
    // First row to show so that `cursor` is visible, starting from `top`.
    int BagListTop(int top, int cursor, int count, int rows = BagListRows);

    // Whether the native menu can carry out entry `entry` of a menu: every
    // entry at a position the action layer may tap (1-4 from the bottom; a
    // fifth was never seen). The others are shown greyed.
    bool BagEntryEnabled(const std::vector<u8> &commands, int entry);
    // Whether the game's menu really holds these commands. At a shop's counter for the amount its menu object
    // has entries too: none at first, after a question the old "Yes, No" and zeros. An item's menu never
    // names a command twice, and Yes or No only stand alone together.
    bool BagMenuReal(const std::vector<u8> &commands);

    // --- Items with a follow-up ---

    enum class BagItemKind : u8
    {
        Other,      // the plain flows: a Pokémon (Potion), a message (Escape Rope, Exp. Share), nothing
        PpOne,      // Ether, Max Ether, PP Up, PP Max: a Pokémon, then one of its moves (the PP screen)
        PpAll,      // Elixir, Max Elixir: a Pokémon
        Repel,      // Repel, Super Repel, Max Repel: a message, a question while one still works
        Stone,      // evolution stones: a Pokémon, then the evolution scene
        RareCandy,  // a Pokémon, its new level, maybe a new move and an evolution
        Tm,         // TM01-TM100: a Pokémon, then the move-forget scene (WazaOshie)
    };
    BagItemKind BagItemKindOf(u16 item);
    const char *BagItemKindName(BagItemKind kind);
    // The game's "Which Pokémon...?" for this item.
    const char *BagPickQuestion(u16 item);

    // During a Use the game can show a screen the plugin doesn't read (the
    // PP screen of an Ether, a level-up's stats). The native Bag then steps
    // aside: the panel takes over until the game is back in its list.
    static const u32 BagAsideFrames = 180;  // Busy this long during a Use
    enum class BagFollow : u8 { Native, Aside };
    // `busyFrames`: how long the game has been Busy without a break;
    // `usingItem`: a Use or Give is under way; `aside`: stepped aside already.
    BagFollow BagFollowGame(BagMode mode, u32 busyFrames, bool usingItem, bool aside);

    // What a choice in the menu did, read before and after, for the footer.
    // The Pokémon fields only when one was picked.
    struct BagResult
    {
        u8  command = 0;
        BagItemKind kind = BagItemKind::Other;
        std::string item;                   // the item's name
        int countBefore = 0, countAfter = 0;
        bool picked = false;
        std::string mon;                    // nickname, after
        int hpBefore = 0, hpAfter = 0, maxHp = 0;
        int levelBefore = 0, levelAfter = 0;
        u16 speciesBefore = 0, speciesAfter = 0;
        std::string speciesName;            // after, when it changed
        int ppBefore = 0, ppAfter = 0;      // sum over its moves
        std::vector<std::string> learned;   // moves it knows now and didn't before
        std::string heldBefore, heldAfter;  // names, "" if none
        bool holdsItem = false;             // it now holds the item
    };
    std::string BagResultText(const BagResult &r);

    // --- Driver ---

    // One thing to do on the bottom screen; each is a small ActionDef.
    enum class BagStep : u8
    {
        None,
        TapTab,     // arg: tab
        TapRow,     // arg: row in the game's window, 1..7
        PressUp,
        PressDown,
        TapMenu,    // arg: position from the bottom of the menu, 1 = last entry
        TapParty,   // arg: party slot 0..5
        TapYes,
        TapNo,
        PressA,
        PressB,
        TapBack,    // the Bag's back button; waits until the Bag scene is gone
    };

    struct BagCmd
    {
        BagStep step = BagStep::None;
        int arg = 0;
        bool operator==(const BagCmd &o) const { return step == o.step && arg == o.arg; }
    };

    // The action for a command (named "bag-..."); definitions live as long as
    // the program. nullptr for None or an argument out of range.
    const ActionDef *BagAction(const BagCmd &cmd);

    enum class BagGoal : u8
    {
        None,
        Tab,        // switch the game to a pocket
        Open,       // open the item menu of one item
        Choose,     // tap one entry of the open menu
        Pick,       // choose a party slot
        Answer,     // Yes / No
        Advance,    // A through messages until the Bag waits for input again
        Cancel,     // back to the list from a menu or the party pick
        Close,      // leave the Bag (back button)
        Follow,     // quietly scroll the game's list so a row is on its screen (A opens at once)
    };

    const char *BagGoalName(BagGoal goal);

    // Carries out one goal with closed-loop taps and presses: after each
    // command it waits for the game to settle, looks again, and decides the
    // next one. Fails (and logs why) if the game doesn't get there in time.
    class BagDriver
    {
    public:
        // `loading`: turned on while the pocket before is still loading. The game drops a tap then: its list first (or
        // EmptyTabFrames without one, an empty pocket).
        void Tab(int tab, bool loading = false);
        static const u32 EmptyTabFrames = 45, ReturnFrames = 12;
        void Open(int index, u16 id);
        void Choose(int entry, int command = -1, u16 item = 0);
        bool ChoiceChanged(void) const { return m_choiceChanged; }
        void Pick(int slot, u16 item = 0);      // item: what the question is about, 0 not known
        void Answer(bool yes, u16 item = 0);
        void Advance(void);
        // Back to the list. `once`: one press of the game's B and nothing after it, whatever came of it (Bag.cpp: a B the
        // player pressed while the item menu was opening, sent once the menu is read).
        void Cancel(bool once = false);
        void Close(void);
        void Stop(void) { m_goal = BagGoal::None; }
        // Stars Deluxe: Open is still walking the game's cursor to its row, row by row (that row not
        // tapped yet; a far one took 25 s in a pocket of 100 TMs). B or Back then stops it (StopWalk):
        // nothing opens, and the press under way, if any, is the last one.
        bool Walking(void) const { return m_goal == BagGoal::Open && !m_tapped; }
        // Ends a walking Open now (true, logged); false and nothing changes when it isn't walking.
        bool StopWalk(std::vector<std::string> &log);
        // Stars Deluxe: Open has tapped its row and waits for the item menu (the last ~10 frames of a walk, or all of a
        // near one). A B then is not the walk's (Walking): Bag.cpp keeps it for the menu.
        bool Opening(void) const { return m_goal == BagGoal::Open && m_tapped; }

        // Once per frame. `actionRunning`: the action layer is busy (running
        // our last command, or anything else). Returns the command to start
        // now (None: nothing this frame). If the command can't be started,
        // call Refused.
        BagCmd Update(const BagGame &game, bool actionRunning, std::vector<std::string> &log);
        void Refused(const std::string &why, std::vector<std::string> &log);

        bool Busy(void) const { return m_goal != BagGoal::None && m_goal != BagGoal::Follow; }
        bool Following(void) const { return m_goal == BagGoal::Follow; }
        void Follow(int index, u16 id);
        BagGoal Goal(void) const { return m_goal; }
        // "" while running or after success; why the last goal failed.
        const std::string &Failure(void) const { return m_failure; }
        // The last Tab failed because the game took its taps and stayed where it was: it has no such pocket.
        bool NoSuchTab(void) const { return m_noTab; }
        // Bumped every time a goal ends (either way).
        u32 Finished(void) const { return m_finished; }
        std::string Status(void) const;

        // Frames the game must look the same before the driver acts on it,
        // after an action and in general; how long a goal may take; how
        // many commands it may send.
        static const u32 SettleFrames = 6;
        static const u32 MessageSettleFrames = 12;
        static const u32 Timeout = 600;
        static const u32 MaxCommands = 64;

    private:
        void Begin(BagGoal goal);
        void Done(std::vector<std::string> &log);
        void Fail(const std::string &why, std::vector<std::string> &log);
        bool AsksOther(const BagGame &g);
        BagCmd Send(BagStep step, int arg = 0);
        BagCmd Walk(const BagGame &g);

        BagGoal m_goal = BagGoal::None;
        int m_arg = 0;              // tab, index, entry, slot, yes
        int m_wantedCommand = -1;   // Choose: identity of the action the player actually picked
        bool m_choiceChanged = false;
        u16 m_askedItem = 0;        // Pick, Answer: the item the question was about as the player answered
        u16 m_id = 0;               // Open: the item
        u32 m_frames = 0;           // frames on this goal
        u32 m_stable = 0;           // frames the game has looked the same
        u32 m_signature = 0;
        bool m_sent = false;        // a command was sent and the action layer hasn't finished it
        u32 m_commands = 0;         // commands sent for this goal
        bool m_left = false;        // Choose / Pick / Answer: the game has left that question since our tap
        bool m_tapped = false;      // Open: its row was tapped (no longer Walking)
        int m_wrapFrom = -1;        // Open / Follow: the last press went over the end of the list from this row
        bool m_noWrap = false;      // and the game's cursor stayed there: no going round
        u32 m_startSignature = 0;   // Choose / Answer: the menu when the goal began
        std::string m_failure;
        bool m_noTab = false;
        bool m_loading = false;     // Tab: the pocket before may still be loading
        u32 m_finished = 0;
    };

    // --- Stars Deluxe: the item menu read with no entries ---

    // The game's item menu up with no entries (BagGame mode Menu, commands empty) is the game's own screen: selling at a shop,
    // its how-many counter is on the touch screen, and the panel takes over. The item menu reads so for some frames too: while
    // it comes up, on its way out (and its stale rows, BagMenuReal), right after an entry was chosen. A B pressed while it came
    // up and the game's B closing it made that run longer than Frames, and the panel showed for ~4 frames (6-9 times in 21 on
    // the device). So when the menu opens or closes by our doing, it waits GraceFrames more; the Bag stays drawn meanwhile.
    // Bag.cpp: Update once a frame.
    class BagEmptyMenu
    {
    public:
        static const u32 Frames = 8;            // empty this long: the game's own screen
        static const u32 GraceFrames = 8;       // this much longer while the item menu opens or closes by our doing
        static const u32 ChooseFrames = 45;     // right after an entry was chosen (the driver's Choose), or Yes / No answered: after a
                                                // No to "switch the two items?" the empty menu stood long enough to show the panel
        // `empty`: the item menu is up with no entries; `goal`: the driver's now; `lateB`: a B waits to close the menu once it
        // is read (Bag.cpp). True once the empty menu has lasted long enough to be another screen.
        bool Update(bool empty, BagGoal goal, bool lateB);
        u32 Count(void) const { return m_frames; }

    private:
        u32 m_frames = 0;
        bool m_ours = false;    // an Open or Cancel of ours, or a kept B, at some frame of this run
        bool m_answered = false;    // our Yes or No, the same
    };

    // --- Stars Deluxe: a pocket change, from the press until the game has listed the new pocket ---

    // The game's list is empty for about 0.4 s after its tab turns (it builds the new one). BagTurn says
    // what the HD Bag shows meanwhile. Bag.cpp: Begin at each pocket change (SwitchTab), Predict when
    // the new pocket's rows are known (Screens/BagRead.hpp BagPocketRows), Update once a frame with
    // the game's read; Rows / Cursor / Top while Active. A Left / Right meanwhile begins the next turn at
    // once: the game goes straight to the last pocket asked for, the ones between are only shown.
    class BagTurn
    {
    public:
        // The game's list must look the same this long to be taken as in.
        static const u32 SettleFrames = 3;
        // The game on the new pocket with no list of that pocket this long: take what it has (an
        // empty pocket, when the rows weren't predicted).
        static const u32 EmptyFrames = 45;
        // The game never got there (the pocket change failed): show what the game has.
        static const u32 GiveUpFrames = 150;

        enum class Event : u8 { None, In, Lost };

        // To tab `to`, whose list lies in MyItem pocket `pocket` (BagTabPocket; -1 for the Free
        // Space), from the rows `shown` now (those of tab `shownTab`) with `cursor` / `top` (kept until
        // the new rows are known). Again while Active: the old turn is replaced.
        void Begin(int to, int pocket, const std::vector<BagItem> &shown, int shownTab, int cursor, int top, u32 frame);
        // The new pocket's rows, known to come out as the game's list will: shown at once. `cursor`:
        // where the game had its cursor in that pocket (-1 unknown: the first row); `rows`: rows on
        // screen, for the first one shown.
        void Predict(const std::vector<BagItem> &items, int cursor, int rows);
        // Once a frame with the game's read. `tabGoal`: the driver is still on its Tab goal. In: the
        // game's list for the new pocket is in, the turn is over (FollowGame takes it from here). Lost:
        // the game isn't getting there (the Bag gone, the driver failed or stopped, too long).
        Event Update(const BagGame &g, bool tabGoal, u32 frame);
        void Reset(void);

        bool Active(void) const { return m_active; }
        int  Target(void) const { return m_to; }
        bool Predicted(void) const { return m_predicted; }
        const std::vector<BagItem> &Rows(void) const { return m_rows; }
        // The tab Rows are of: Target once predicted, else the one the old rows came from. What they
        // show (amounts or not, their colour, the item card's line) goes by it, not by the game's tab.
        int  RowsTab(void) const { return m_rowsTab; }
        int  Cursor(void) const { return m_cursor; }
        int  Top(void) const { return m_top; }

    private:
        bool m_active = false;
        int  m_to = -1, m_pocket = -1, m_rowsTab = -1;
        bool m_predicted = false;
        std::vector<BagItem> m_rows, m_old;     // shown; the rows the turn began with
        int  m_cursor = 0, m_top = 0;
        u32  m_begin = 0;
        u32  m_onSince = 0;                     // the first frame the game's tab was m_to; 0 not yet
        bool m_on = false;
        u32  m_stable = 0, m_lastSize = 0;
        int  m_lastPocket = -2;
    };

    // --- What the native Bag shows ---

    struct BagMon
    {
        std::string name;
        int level = 0;
        int hp = 0, maxHp = 0;
        u32 status = 0;         // status condition (PartyStatusName: 1 PAR ... 5 PSN), 0 none
        u8  pokerus = 0;        // PK7 0x2B (Theme::DrawPokerusMark)
        std::string held;       // held item's name, empty if none
        bool egg = false;
        u16 icon = 0;           // the game's icon (UI/IconService), 0 none
        bool iconReady = false;
        // Picking for an item that needs no HP (an evolution stone...): the game's word for
        // whether it works ("Able!", "Unable!"); shown instead of the HP bar. Empty otherwise.
        std::string able;
        // Picking for an item that changes the level (a Rare Candy): the level in the HP
        // bar's place. Elsewhere the row has no room for it beside the name.
        bool showLevel = false;
        // For Alola Edge and Honeycomb (BagStyled.hpp) only: its types (0xFF: none) and gender (0 / 1, 2 none).
        u8 types[2] = { 0, 0xFF };
        u8 gender = 2;
    };

    // The game's pocket icons and item descriptions, read once from the
    // RomFS (docs/BAG.md "Pocket icons"). Missing parts draw the fallback.
    struct BagAssets
    {
        UI::Image pockets[BagTabCount][2];  // [tab][0 selected, 1 not]
        // The description message file in the RomFS image (it is 190 KB, so
        // each description is read when it is needed, BagReadDescription).
        uint64_t descriptionsAt = 0;
        u32 descriptionsSize = 0;
        // The item icons (a/0/6/1, 769 LZ11 BFLIMs): where each entry is, read when shown.
        std::vector<uint64_t> iconAt;
        std::vector<u32> iconSize;

        const UI::Image *Pocket(int tab, bool selected) const;
        int PocketCount(void) const;        // icons loaded, of BagTabCount * 2
    };
    // The Bag layout archive, and the message file with item descriptions
    // (in a/0/3/<lang>, line = item ID).
    static const char *const BagLayoutGarc = "a/0/6/5";
    static const u32 BagDescriptionFile = 39;
    static const char *const ItemIconGarcPath = "a/0/6/1";
    // The game's item -> icon table (u32 entries from item 1; the icon in the low half; 768 is
    // the "?" icon of unused items), found in code.bin at 0x5BE8C0 (v1.2).
    static const u32 ItemIconTable = 0x005BE8C0;
    static const u16 ItemIconCount = 769;
    // Reads files out of an LZ11-compressed layout archive (ALYT / SARC) at
    // `at` (`size` bytes) without unpacking all of it: the stream is read in
    // 4 KB chunks and decoded through a 4 KB window, and only the archive's
    // header and the wanted files are kept (the Bag layout is 290 KB
    // unpacked; this needs ~60 KB). files[i] gets names[i], empty if absent.
    bool Lz11ArchiveFiles(const RomfsRead &read, uint64_t at, u32 size, const std::vector<std::string> &names,
                          std::vector<std::vector<u8>> &files, std::string &error);
    // Reads the pocket icons and finds the description file through `read`
    // (the running game's RomFS, language `lang` 0-9); each part that fails
    // is logged and left empty.
    void LoadBagAssets(const RomfsRead &read, u32 lang, BagAssets &out, std::vector<std::string> &log);
    // One line of the message file at `fileAt` (`fileSize` bytes), read and
    // decrypted on its own, as UTF-8 with control tags removed.
    bool ReadMessageLine(const RomfsRead &read, uint64_t fileAt, u32 fileSize, u32 line, std::string &out,
                         std::string &error);
    // An item's description: its message line with the line breaks made
    // spaces. "" if it can't be read.
    std::string BagReadDescription(const RomfsRead &read, const BagAssets &assets, u16 item);
    // A description as one line for a card that wraps it: line breaks and runs of spaces become one space.
    std::string BagJoinLines(const std::string &line);

    // Stars Deluxe: a Rare Candy's level-up, drawn as an HD card over the Bag while the game shows
    // its message and stats (the game keeps the buttons meanwhile).
    struct BagLevelCard
    {
        bool on = false;
        std::string name, line1, line2;
        u8 levelBefore = 0, levelAfter = 0;
        u16 before[6] = {}, after[6] = {};
        std::vector<std::string> choices;
        int cursor = -1;
        // A presses taken since the card came up: the game's level-up takes three (its message,
        // the gains, the totals), so the prompt says "Next" until the last one.
        int presses = 0;
        bool operator==(const BagLevelCard &o) const
        {
            return on == o.on && presses == o.presses && name == o.name && line1 == o.line1 && line2 == o.line2
                   && levelBefore == o.levelBefore
                   && levelAfter == o.levelAfter && std::equal(before, before + 6, o.before)
                   && std::equal(after, after + 6, o.after) && choices == o.choices && cursor == o.cursor;
        }
    };

    // For Alola Edge and Honeycomb: the sell flow the game shows in its Bag at a shop's counter.
    struct BagSellCard
    {
        bool on = false;
        std::string question, amount, total;    // "How many...?": the amount and what it brings, digits only
        std::string line1, line2;               // else the price question or the receipt
        std::vector<std::string> choices;
        int cursor = -1;
        bool operator==(const BagSellCard &o) const
        {
            return on == o.on && question == o.question && amount == o.amount && total == o.total && line1 == o.line1
                   && line2 == o.line2 && choices == o.choices && cursor == o.cursor;
        }
    };
    // What the menu or the party is asked about (the Current look has menuTitle and pickQuestion).
    enum class BagAsk : u8 { None, Do, YesNo, Switch, Use, Give, Teach };

    struct BagView
    {
        BagMode mode = BagMode::None;
        // Stars Deluxe: the pocket the rows are of (BagShowPocket): their amounts, colour and the item
        // card go by it. While a pocket loads that isn't always the game's tab.
        int tab = -1;
        int tabs = BagTabCount - 1; // pockets the game shows (BagGame::tabs)
        int wantTab = -1;           // the pocket being switched to (-1 none): the heading and the pocket icons
        // On the way to another pocket with rows that aren't its own (the old ones, `tab`): they leave and
        // nothing of them is shown under the new heading (all looks).
        bool turning = false;
        std::vector<std::string> names;     // item names, as BagGame::items
        std::vector<BagItem> items;
        int cursor = 0, top = 0;    // native list cursor and first row shown
        std::vector<u8> commands;   // Menu entries
        int menuCursor = 0;
        std::string menuTitle;      // the question over the menu
        std::string pickQuestion;   // Pick: "Which Pokémon do you want to teach it to?"
        std::string description;    // the cursor's item; "" if not loaded
        const BagAssets *assets = nullptr;  // pocket icons, or nullptr
        std::vector<BagMon> party;
        int partyCursor = -1;       // Pick
        std::string status;         // footer: what is happening, or the last result
        bool busy = false;          // the driver is working: dim the input hints
        // Stars Deluxe: the driver has walked the game's cursor towards the chosen row for over 0.5 s (BagDriver::Walking):
        // the row pulses, and this is its dim half (the cursor's mark off in the Current look, its gold fainter in the others).
        bool walkPulse = false;
        BagLevelCard card;          // on: drawn over everything else
        // Alola Edge and Honeycomb only (BagStyled.hpp); all of it stays as it is here in the Current look.
        PartyLook look = PartyLook::Current;
        BagAsk ask = BagAsk::None;
        bool working = false;       // an item's use is running in the game
        std::string say;            // the last result or message, in the player's language
        bool sayOk = false;
        BagSellCard sell;
        bool extra = false;         // the open pocket is empty and has its rare extra (BagExtra)
        u32 drawn = 0;              // font, names and motion: another value draws it again
    };

    // Stars Deluxe: what the HD Bag shows of a pocket (Bag.cpp Publish), so that the heading, the pocket
    // icons, the rows, their amounts and the item card are of one pocket on every frame. Sets v.tab,
    // wantTab, items, cursor, top and turning. While `turn` is Active: its rows, cursor and top, `tab` the
    // pocket they are of (BagTurn::RowsTab), `wantTab` the one turned to, `turning` while those differ.
    // Else the game's list with our `cursor` / `top`, its tab; `turning` while the game's tab isn't the
    // one its list was last taken on (`listedTab`, Bag.cpp s_prevTab; -1 none yet).
    void BagShowPocket(const BagTurn &turn, const BagGame &g, int cursor, int top, int listedTab, BagView &v);

    // Screen area the Bag draws in (the whole top screen) and its corner radius.
    static constexpr UI::Rect BagArea = { 0, 0, 400, 240 };
    static constexpr int BagRadius = 0;
    void DrawBag(UI::Canvas &canvas, const BagView &view);
    // The move a TM item teaches (0: not a TM, or the table isn't read).
    u16 BagTmMove(u16 item);
}
