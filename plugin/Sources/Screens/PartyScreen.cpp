#include "Screens/PartyScreen.hpp"
#include "Lang.hpp"
#include "Screens/BattleScreen.hpp"
#include "Cursor.hpp"
#include "UI/IconService.hpp"
#include "UI/Record.hpp"

#include <algorithm>
#include <map>
#include <new>

#include <CTRPluginFramework.hpp>

#include "Actions.hpp"
#include "AutoPanel.hpp"
#include "Buttons.hpp"
#include "Framebuffer.hpp"
#include "Panel.hpp"
#include "Party.hpp"
#include "Scene.hpp"
#include "Screens/Bag.hpp"
#include "Screens/ListDrag.hpp"
#include "SpeciesData.hpp"
#include "Screens/PartyMenu.hpp"
#include "Screens/PromptTaps.hpp"
#include "Screens/PartyStyled.hpp"
#include "Screens/Pokedex.hpp"
#include "Screens/SummaryStyled.hpp"
#include "Screens/PressLead.hpp"
#include "Settings.hpp"
#include "UI/Theme.hpp"
#include "UI/Device.hpp"
#include "UI/Assets.hpp"
#include "UI/Design.hpp"
#include "UI/GameAssets.hpp"
#include "UI/Layer.hpp"
#include "UI/ScreenBuffer.hpp"
#include "UI/StyleD.hpp"

namespace OneScreen
{
    using namespace CTRPluginFramework;

    static_assert(PartyKey::A == (u32)Key::A && PartyKey::Y == (u32)Key::Y && PartyKey::Down == (u32)Key::DPadDown,
                  "PartyKey bits are HID bits");

    // Held direction: first repeat after RepeatDelay frames, then every RepeatEvery.
    static const u32 RepeatDelay = 15, RepeatEvery = 5;
    // After the X menu opens the Party screen, hold the panel off this long
    // at most while the scene changes.
    static const u32 ExpectFrames = 240;
    // Party data is re-read this often while shown (and after every action).
    static const u32 ReadEvery = 10;
    // Following a Use / Give: give up (and step aside for the panel) after
    // this long without progress in the Bag, or in another scene
    // (an evolution plays there).
    static const u32 FollowStuckFrames = 900, FollowOtherFrames = 3600;
    // The summary's party balls (bottom screen, x 0-35): the current one has a
    // green ring. Centres 16 + 32 * position; screenshots p23-summary,
    // p23-sum-down, p23-s0 (docs/PARTY-UI.md).
    static const s32 RingX = 5, RingY0 = 16, RingPitch = 32, RingHalf = 10, RingHits = 8;

    enum class Stage : u8
    {
        Idle,
        Summary,    // party-summary running
        Swap,       // party-swap running
        Take,       // party-take running
        BagOpen,    // party-restore / party-held-bag running (to the Bag)
        BagSeek,    // in the Bag: bringing the item into reach
        BagRow,     // party-bag-row running (opens the item menu)
        BagMenu,    // waiting for the item menu, then Use / Give
        Follow,     // following the game after Use / Give
        FollowAct,  // an action started while following runs
        Asking,     // the native Ask page waits for the player
        BagBack,    // party-bag-back running (giving up)
    };

    // --- Shared with the OSD callback (game thread) ---
    static Mutex s_viewLock;
    static PartyView s_drawParty;           // under s_viewLock
    static SummaryView s_drawSummary;
    static volatile bool s_drawIsSummary = false;
    static volatile bool s_showLayer = false;
    static volatile u32 s_viewVersion = 0;
    static volatile bool s_ringWanted = false;
    static volatile int s_ringPos = -1;
    static volatile u32 s_ringCount = 0;
    // The layer draws into the native screens' shared buffer (W7-M,
    // UI/ScreenBuffer.hpp), borrowed while the layer shows and given back
    // when it doesn't; nothing is allocated for it here.
    static const char *const Owner = "party";

    // --- Plugin thread ---
    static bool s_enabled = true;
    static PartyMenuState s_menu;
    static Stage s_stage = Stage::Idle;
    static PartyAction s_action;
    static std::string s_busy, s_note;
    static bool s_shown = false;
    static bool s_forcedOff = false, s_yield = false;
    static u32 s_captureKeys = 0;       // keys we asked to capture, 0 = none
    static u32 s_ourRequest = 0;        // InputCaptureRequest() right after we did
    static u32 s_frames = 0, s_expectUntil = 0, s_readAt = 0;
    static u32 s_repeatKey = 0, s_repeatAt = 0;
    static std::string s_prevScene, s_lastScene;     // last frame's, and the last non-empty one
    static bool s_fromParty = false;    // the summary was opened from the Party screen

    static PartyState s_party;
    static u8 s_order[6] = {0, 1, 2, 3, 4, 5};     // screen position -> party slot (from the Party screen)
    static std::vector<PartyMonView> s_mons;        // screen order
    static std::string s_listKey;
    static int s_lastCursorLogged = -1;
    static PartyPage s_lastPageLogged = PartyPage::List;

    static bool s_summaryHidden = false;
    static bool s_summaryJudge = false;
    static bool s_summaryEgg = false;     // the summary shows an egg: X (Judge) does nothing
    static int s_summaryPos = -1;           // the Pokémon the summary shows (screen position)
    // A summary the game opened from elsewhere (the Battle Tree's pick screen, ...): drawn from the
    // Pokémon the Status scene holds (StatusShownParam), not from the party.
    static bool s_foreign = false;
    static int s_ringSeen = -1;             // latest ring reading and how many in a row
    static u32 s_ringSeenCount = 0, s_ringLastCount = 0;
    static const u32 RingStable = 3;
    static std::string s_summaryLogged;
    // Alola Edge / Honeycomb: the page L/R chose and the Moves page's cursor, from Info and the first
    // move on every time a summary opens.
    static u8 s_summaryPage = 0, s_summaryMove = 0;
    static bool s_wasStatus = false, s_summaryOpening = false;

    // A Use / Give / Take in progress.
    struct ItemJob
    {
        enum Kind : u8 { Use, Give, Take } kind = Use;
        int pos = -1;
        PartyPocket pocket = PartyPocket::Medicine;
        int index = -1;
        PartyBagItem item;
        u32 listCount = 0;
        PartyMonView before;            // the Pokémon when it started
        std::vector<PartyBagItem> pocketBefore;
        int steps = 0;
        int tabTries = 0;
        u32 seekWait = 0, menuWait = 0;
        // Following the game.
        PartyGame game = PartyGame::Gap;
        u32 signature = 0, stable = 0, sinceProgress = 0;
        int actions = 0;
        // The Ask page: what it answers.
        enum AskKind : u8 { AskNone, AskYesNo, AskMenu, AskTeach, AskPp } ask = AskNone;
        int menuEntries = 0;            // AskMenu: entries of the game's menu
        bool asked = false;             // a question of the game's was shown
        bool declined = false;          // and answered with Cancel: no word about an effect
        u16 teachMove = 0;
        std::string learned;            // "Torracat learned Work Up" style, from the teaching screen
    };
    static ItemJob s_job;
    static PartyAskView s_ask;
    static int s_askCancel = -1;
    static std::vector<PartyMonView> s_swapBefore;      // the list when a swap started
    static std::vector<PartyBagItem> s_items[(int)PartyPocket::Count];

    static std::map<u16, std::string> s_speciesNames, s_itemNames, s_moveNames, s_abilityNames, s_natureNames;

    // --- OSD callback ---

    static std::vector<UI::Theme::PromptHit> s_partyPrompts;   // under s_viewLock
    static std::vector<UI::Theme::RowHit> s_partyRows;         // the same: the item list's rows, a question's answers
    static UI::Layer s_layer;
    static u32 s_drawnVersion = ~0u;
    static const char *s_lookWhy = "";      // why the list is drawn in the Current look (party-ui status)
    // The styled list's motion (Screens/PartyStyled.hpp), osGetTime; 0: not running. The entrance
    // starts at the first drawing that has Pokemon in it, so the loading gap doesn't eat it.
    static volatile bool s_enterWanted = false;
    static u64 s_enterMs = 0;               // OSD callback only
    static u64 s_cursorMs = 0, s_closeMs = 0;   // under s_viewLock
    static int s_cursorFrom = -1;
    static u64 s_menuMs = 0, s_menuCloseMs = 0;     // the A menu opened / closed; under s_viewLock
    static int s_menuRow = -1, s_menuPick = 0;
    static u64 s_cardMs = 0, s_cardCloseMs = 0;     // the item card came / went (Give / Use item); under s_viewLock
    static PartyItemCard s_cardWas;                 // what it showed when it went; the same
    static bool s_styledMoving = false;     // OSD callback only: the last drawing wasn't at rest
    static const u64 CloseGiveUpMs = 1200;  // the summary's B didn't close it after all (the Party's: PartyCloseGivesUp)
    static volatile bool s_partyLeft = false;   // the game's Party has gone: the loading gap after it (PartyCloseGivesUp)

    // The styled summary's motion (Screens/SummaryStyled.hpp), the same way; all under s_viewLock.
    static u64 s_sumEnterMs = 0, s_sumPageMs = 0, s_sumMoveMs = 0, s_sumMonMs = 0, s_sumCloseMs = 0;
    static int s_sumPageFrom = -1, s_sumMoveFrom = -1;

    static float Since(u64 ms, u64 now) { return ms != 0 && now >= ms ? (float)(now - ms) / 1000.f : 100.f; }
    static PartyClock StyledClock(u64 now)
    {
        PartyClock c;
        c.rest = MenuRestNow();
        c.still = UI::StyleD::CurrentMotion() != UI::Entrance::Motion::Full;
        c.shown = Since(s_enterMs, now);
        c.cursor = Pressed(Since(s_cursorMs, now));
        c.from = s_cursorFrom;
        c.menu = Pressed(Since(s_menuMs, now));
        c.menuClose = s_menuCloseMs != 0 ? Since(s_menuCloseMs, now) : -1.f;
        c.menuRow = s_menuRow;
        c.menuPick = s_menuPick;
        c.card = Pressed(Since(s_cardMs, now));
        c.cardClose = s_cardCloseMs != 0 ? Since(s_cardCloseMs, now) : -1.f;
        c.cardWas = s_cardWas;
        if (s_closeMs != 0 && now >= s_closeMs && PartyCloseGivesUp(now - s_closeMs, s_partyLeft)) s_closeMs = 0;
        c.close = s_closeMs != 0 ? Since(s_closeMs, now) : -1.f;
        return c;
    }

    static SummaryClock StyledSummaryClock(u64 now)
    {
        SummaryClock c;
        c.still = UI::StyleD::CurrentMotion() != UI::Entrance::Motion::Full;
        c.shown = Since(s_sumEnterMs, now);
        c.page = Since(s_sumPageMs, now);
        c.fromPage = s_sumPageFrom;
        c.move = Since(s_sumMoveMs, now);
        c.fromMove = s_sumMoveFrom;
        c.mon = Since(s_sumMonMs, now);
        if (s_sumCloseMs != 0 && now - s_sumCloseMs >= CloseGiveUpMs) s_sumCloseMs = 0;
        c.close = s_sumCloseMs != 0 ? Since(s_sumCloseMs, now) : -1.f;
        return c;
    }

    static void ScanRing(const Screen &screen)
    {
        const FbLayout fb = GetLayout(screen);
        int found = -1;
        for (int pos = 0; pos < 6 && found != -2; pos++)
        {
            const s32 cy = RingY0 + RingPitch * pos;
            int hits = 0;
            for (s32 y = cy - RingHalf; y <= cy + RingHalf; y++)
            {
                if (y < 0 || y >= 240)
                    continue;
                u8 r, g, b;
                DecodePixel(fb.origin + RingX * fb.stepX + y * fb.stepY, fb.format, r, g, b);
                hits += r < 0xA0 && g > 0xD0;
            }
            if (hits >= RingHits)
                found = found == -1 ? pos : -2;
        }
        s_ringPos = found >= 0 ? found : -1;
        s_ringCount = s_ringCount + 1;
    }

    static bool PartyOnScreen(const Screen &screen)
    {
        if (!screen.IsTop)
        {
            if (s_ringWanted)
                ScanRing(screen);
            return false;
        }
        if (!s_showLayer)
        {
            s_layer.Hide();
            UI::ScreenBuffer::GiveBack(Owner);
            return false;
        }
        bool fresh = false;
        u8 *pixels = UI::ScreenBuffer::Borrow(Owner, fresh);
        if (pixels == nullptr)
        {
            s_layer.Hide();
            return false;       // another screen holds it: next frame
        }

        UiInitFont();
        const UI::Surface fb = SurfaceFromScreen(screen);
        bool redraw = s_viewVersion != s_drawnVersion;
        // Stars Deluxe: the list is a dock while the host draws; the summary stays full.
        PartySetDock(UI::Record::HostActive());
        const bool styled = (s_drawIsSummary ? s_drawSummary.look : s_drawParty.look) != PartyLook::Current;
        const UI::Rect area = styled ? PartyStyledArea : s_drawIsSummary ? SummaryArea : PartyListArea();
        redraw = redraw || (styled && (s_styledMoving || (s_drawIsSummary ? s_sumCloseMs : s_closeMs) != 0));
        redraw = redraw || (styled && !s_drawIsSummary && RestMoving(MenuRestNow(), UI::StyleD::CurrentMotion() != UI::Entrance::Motion::Full));     // it comes by itself
        static UI::Rect s_area = {};
        if (fresh || !s_layer.Matches(fb) || area.x != s_area.x || area.w != s_area.w || area.y != s_area.y || area.h != s_area.h)
        {
            // fresh: another screen drew in the buffer meanwhile.
            if (!s_layer.SetupHiRes(fb, area, styled ? 0 : PartyRadius, UI::MenuSlot, pixels, UI::ScreenBuffer::Bytes))
                return false;
            s_area = area;
            redraw = true;
        }
        if (redraw && s_viewLock.TryLock() == 0)
        {
            UI::Canvas canvas = s_layer.Begin();
            std::vector<UI::Theme::PromptHit> hits;
            UI::Theme::CapturePrompts(&hits);
            std::vector<UI::Theme::RowHit> rows;
            UI::Theme::CaptureRows(&rows);
            if (s_drawIsSummary && s_drawSummary.look != PartyLook::Current)
            {
                const SummaryClock clock = StyledSummaryClock(osGetTime());
                DrawSummaryStyled(canvas, s_drawSummary, clock);
                s_styledMoving = SummaryStyledMoving(s_drawSummary.look, clock, s_drawSummary.model);
            }
            else if (s_drawIsSummary)
                DrawSummary(canvas, s_drawSummary);
            else if (s_drawParty.look != PartyLook::Current)
            {
                const u64 now = osGetTime();
                if (s_enterWanted && !s_drawParty.mons.empty())
                {
                    s_enterWanted = false;
                    s_enterMs = now;
                }
                const PartyClock clock = StyledClock(now);
                DrawPartyStyled(canvas, s_drawParty, clock);
                s_styledMoving = PartyStyledMoving(s_drawParty.look, clock);
            }
            else
            {
                DrawParty(canvas, s_drawParty);
                if (!s_drawParty.mons.empty()) s_enterWanted = false;   // it came up in the Current look: no entrance later
            }
            UI::Theme::CapturePrompts(nullptr);
            UI::Theme::CaptureRows(nullptr);
            s_partyPrompts = hits;
            s_partyRows = rows;
            s_drawnVersion = s_viewVersion;
            s_viewLock.Unlock();
        }
        return s_layer.Present(fb);
    }

    void StartPartyScreen(void)
    {
        OSD::Run(PartyOnScreen);
    }

    // --- Names (cached: decoding a message line is not free) ---

    static const std::string &Cached(std::map<u16, std::string> &cache, u16 id, std::string (*read)(u16))
    {
        auto it = cache.find(id);
        if (it == cache.end() || it->second.empty())
            it = cache.insert_or_assign(id, read(id)).first;
        return it->second;
    }

    static std::string ReadSpecies(u16 id) { return SpeciesName(id); }
    static std::string ReadItem(u16 id)    { return ItemName(id); }

    // A name from the summary's word loader; the loader is only looked up
    // (a walk over the CRO headers) when the name isn't cached yet.
    static std::string LoaderName(std::map<u16, std::string> &cache, u32 sceneManager, u32 &loader, u32 dat, u16 id)
    {
        auto it = cache.find(id);
        if (it != cache.end())
            return it->second;
        if (loader == 0)
            loader = SummaryWordLoader(sceneManager);
        const std::string name = LoaderText(loader, dat, id);
        if (!name.empty())
            cache[id] = name;
        return name;
    }

    // A move's name outside the summary: seen there before, or the game's
    // own text (the shared assets, once loaded), else its number.
    static std::string MoveNameOf(u16 move)
    {
        auto it = s_moveNames.find(move);
        if (it != s_moveNames.end() && !it->second.empty())
            return it->second;
        return UI::AssetMoveName(move, Utils::Format("Move %u", move));
    }

    // --- Party data ---

    static PartyMonView MonView(const Pk7 &mon)
    {
        PartyMonView v;
        if (mon.form == Pk7Form::Invalid)
            return v;
        v.valid = mon.calcValid;
        v.egg = mon.isEgg;
        v.hatchCycles = mon.isEgg ? mon.friendship : (u8)0;
        v.shiny = mon.shiny;
        v.hiddenAbility = mon.hiddenAbility;
        for (int i = 0; i < 6; i++)
        {
            v.ivs[i] = mon.ivs[i];
            v.evs[i] = mon.evs[i];
            v.hyperTrained[i] = mon.hyperTrained[i];
        }
        char nick[3 * 13 + 1];
        Utf16ToUtf8(mon.nickname, 13, nick, sizeof(nick));
        v.name = nick;
        v.species = Cached(s_speciesNames, mon.species, ReadSpecies);
        if (v.name.empty())
            v.name = v.species;
        v.level = mon.level;
        v.gender = mon.gender;
        v.icon = UI::Icons::Index(mon.species, mon.altForm, mon.gender < 2 ? mon.gender : 0, mon.isEgg);
        v.hp = mon.hp;
        v.maxHp = mon.maxHp;
        if (!mon.isEgg)
        {
            SpeciesTypes(mon.species, mon.altForm, v.types);
            ExpProgress(SpeciesGrowth(mon.species, mon.altForm), mon.level, mon.exp, v.expToNext, v.expFrac);
            // The summary reads its own from the game's loader; the list's card has the game's text.
            v.ability = UI::AssetAbilityName(mon.ability);
        }
        v.status = mon.status;
        v.pokerus = mon.pokerus;
        ApplyMarksTest(v.status, v.pokerus);
        v.itemId = mon.heldItem;
        if (mon.heldItem != 0)
        {
            v.item = Cached(s_itemNames, mon.heldItem, ReadItem);
            if (v.item.empty())
                v.item = Utils::Format("Item %u", mon.heldItem);
        }
        for (int i = 0; i < 4; i++)
        {
            v.moves[i] = mon.moves[i];
            v.pp[i] = mon.pp[i];
            v.ppUps[i] = mon.ppUps[i];
        }
        return v;
    }

    static const char *MonText(const PartyMonView &m, std::string &out)
    {
        if (!m.valid)
            out = "?";
        else if (m.egg)
            out = "Egg";
        else
        {
            const char *status = PartyStatusName(m.status);
            out = Utils::Format("%s L%u %u/%u %s %s", m.name.c_str(), m.level, m.hp, m.maxHp,
                                status[0] ? status : "-", m.item.empty() ? "-" : m.item.c_str());
        }
        return out.c_str();
    }

    static void ReadPocketItems(void)
    {
        const BagState bag = ReadBag();
        static const Pocket pockets[(int)PartyPocket::Count] = { Pocket::Medicine, Pocket::Items, Pocket::TMs,
                                                                  Pocket::Berries };
        // Each pocket copied at once (2 system calls) rather than one call a slot (662 for the four,
        // every ReadEvery frames). Static: plugin thread only, and 1.7 KB is much for its stack.
        static u32 s_words[BagPocketMaxSlots];
        for (int p = 0; p < (int)PartyPocket::Count; p++)
        {
            std::vector<PartyBagItem> &list = s_items[p];
            list.clear();
            if (!bag.valid)
                continue;
            const u32 cap = bag.capacity[(int)pockets[p]];
            const bool copied = CopyBagPocket(bag, pockets[p], s_words);
            for (u32 i = 0; i < cap; i++)
            {
                const BagSlot slot = copied ? DecodeBagSlot(s_words[i]) : ReadBagSlot(bag, pockets[p], i);
                // The Bag lists the non-zero slots in array order.
                if (slot.item == 0 || slot.count == 0)
                    continue;
                PartyBagItem item;
                item.id = slot.item;
                item.count = slot.count;
                item.name = Cached(s_itemNames, slot.item, ReadItem);
                if (item.name.empty())
                    item.name = Utils::Format("Item %u", slot.item);
                list.push_back(item);
            }
        }
    }

    // Reads the party; on the Party screen also its order and cursor.
    static void ReadPartyNow(u32 sceneManager, std::vector<std::string> &log)
    {
        s_readAt = s_frames;
        s_party = ReadParty(sceneManager);
        if (!s_party.valid)
        {
            s_mons.clear();
            return;
        }
        if (s_party.partyScreen)
            for (int i = 0; i < 6; i++)
                s_order[i] = s_party.order[i];
        s_mons.clear();
        for (int pos = 0; pos < s_party.count; pos++)
        {
            const int slot = s_order[pos] < s_party.count ? s_order[pos] : pos;
            s_mons.push_back(MonView(s_party.slots[slot].mon));
        }
        std::string key, text;
        for (const PartyMonView &m : s_mons)
            key += std::string(key.empty() ? "" : ", ") + MonText(m, text);
        if (key != s_listKey)
        {
            s_listKey = key;
            log.push_back(Utils::Format("party-ui: party %u: ", s_party.count) + key);
        }
        // The cursor is from the last time: with fewer Pokemon now it stood on none, and A took one unseen.
        if (!s_mons.empty() && s_menu.Cursor() >= (int)s_mons.size())
            s_menu.SetCursor(s_menu.Cursor(), (int)s_mons.size());
        ReadPocketItems();
    }

    static int Count(void)
    {
        return (int)s_mons.size();
    }

    static std::string NameAt(int pos)
    {
        if (pos < 0 || pos >= Count())
            return "?";
        // An Egg from elsewhere can carry its Pokemon's name.
        return s_mons[pos].egg ? std::string(TR("mon.egg", "Egg", "Name shown for an Egg. Max 10")) : s_mons[pos].name;
    }

    std::vector<PartyMonView> PartyScreenMons(u32 sceneManager)
    {
        const PartyState party = ReadParty(sceneManager);
        std::vector<PartyMonView> mons;
        for (int slot = 0; party.valid && slot < party.count; slot++)
            mons.push_back(MonView(party.slots[slot].mon));
        return mons;
    }

    // --- Panel ---

    // While the native screen is (about to be) up the panel is held off; a
    // panel turned on meanwhile is the player's doing (L+R): step aside.
    // AutoPanel drops the override on a scene change and sets that scene's
    // mode (Party: full) in the same frame, so a change then is not the player.
    static void HoldPanel(bool hold, bool sceneChanged, std::vector<std::string> &log)
    {
        if (hold && s_forcedOff && !sceneChanged && GetPanelMode() != PanelMode::Off)
        {
            s_yield = true;
            hold = false;
            log.push_back("party-ui: panel turned on by hand, native screen hidden until the Party screen closes");
        }
        if (hold)
        {
            if (GetPanelMode() != PanelMode::Off)
            {
                SetPanelMode(PanelMode::Off);
                log.push_back("party-ui: native screen up -> " + PanelStatus());
            }
            AutoPanelManualOverride();
            s_forcedOff = true;
        }
        else if (s_forcedOff)
        {
            s_forcedOff = false;
            AutoPanelSetEnabled(AutoPanelEnabled());
        }
    }

    // --- Input ---

    // Our capture request. While an action runs the action layer owns it
    // (and gives ours back afterwards). Ending only ends a request that is
    // still ours, so the X menu's (taken as the Party screen closes) stays.
    static void SetCapture(u32 keys)
    {
        if (ActionRunning())
            return;
        if (keys == 0)
        {
            if (s_ourRequest != 0 && InputCaptureRequest() == s_ourRequest)
                InputCaptureEnd();
            s_captureKeys = s_ourRequest = 0;
            return;
        }
        if (keys == s_captureKeys && InputCaptureRequest() == s_ourRequest)
            return;
        InputCaptureBegin(keys, (keys & (u32)Key::CPad) != 0, false);
        s_captureKeys = keys;
        s_ourRequest = InputCaptureRequest();
    }

    // Pressed keys with the circle pad folded into the D-pad, one direction
    // at most, with key repeat for a held direction.
    static u32 PressedKeys(void)
    {
        const u32 held = CaptureRealHeld();
        u32 pressed = CaptureRealPressed();
        static const u32 pad[4][2] =
        {
            { (u32)Key::DPadUp, (u32)Key::CPadUp }, { (u32)Key::DPadDown, (u32)Key::CPadDown },
            { (u32)Key::DPadLeft, (u32)Key::CPadLeft }, { (u32)Key::DPadRight, (u32)Key::CPadRight },
        };
        u32 dir = 0, heldDir = 0;
        for (const auto &d : pad)
        {
            if (pressed & (d[0] | d[1]))
                dir = d[0];
            if (held & (d[0] | d[1]))
                heldDir |= d[0];
        }
        pressed &= ~(u32)(Key::DPadUp | Key::DPadDown | Key::DPadLeft | Key::DPadRight | Key::CPad);
        if (dir != 0)
        {
            s_repeatKey = dir;
            s_repeatAt = s_frames + RepeatDelay;
        }
        else if (s_repeatKey != 0 && (heldDir & s_repeatKey) && s_frames >= s_repeatAt)
        {
            dir = s_repeatKey;
            s_repeatAt = s_frames + RepeatEvery;
        }
        else if (!(heldDir & s_repeatKey))
            s_repeatKey = 0;
        return pressed | dir;
    }

    static bool Start(Stage stage, u32 sceneManager, const std::string &busy, std::vector<std::string> &log)
    {
        if (!ActionStart(s_action.def, sceneManager, log))
        {
            // Mid-way through the game's Bag: leave the rest to the player.
            if (s_stage >= Stage::BagSeek && stage != Stage::BagBack)
            {
                log.push_back("party-ui: can't go on natively; the native screen steps aside (L+R panel)");
                s_yield = true;
            }
            s_note = TR("party.note.cant", "Couldn't do that now", "Party note. Max 40");
            s_stage = Stage::Idle;
            s_busy.clear();
            return false;
        }
        s_stage = stage;
        s_busy = busy;
        return true;
    }

    // Starts a Use or Give of item `index` of `pocket` on position `pos`.
    static void StartItem(ItemJob::Kind kind, int pos, PartyPocket pocket, int index, u32 sceneManager,
                          std::vector<std::string> &log)
    {
        const std::vector<PartyBagItem> &items = s_items[(int)pocket];
        if (index < 0 || index >= (int)items.size() || pos < 0 || pos >= Count())
            return;
        s_job = ItemJob();
        s_job.kind = kind;
        s_job.pos = pos;
        s_job.pocket = pocket;
        s_job.index = index;
        s_job.item = items[index];
        s_job.listCount = items.size();
        s_job.before = s_mons[pos];
        s_job.pocketBefore = items;
        const bool give = kind == ItemJob::Give;
        log.push_back(Utils::Format("party-ui: %s %s (%s %d of %u) %s %d (%s)", give ? "give" : "use",
                                    s_job.item.name.c_str(), PartyPocketName(pocket), index + 1, s_job.listCount,
                                    give ? "to" : "on", pos + 1, s_job.before.name.c_str()));
        if (!give && PartyUseViaRestore(pocket))
            MakePartyRestoreAction(s_action, pos, pocket);
        else
            MakePartyHeldBagAction(s_action, pos, pocket);
        Start(Stage::BagOpen, sceneManager, Lang::Fill(give ? TR("party.busy.giving", "Giving {item}...", "Party footer while the game does it; {item} an item. Max 34")
                         : TR("party.busy.using", "Using {item}...", "Party footer while the game does it; {item} an item. Max 34"), { { "item", s_job.item.name } }), log);
    }

    static void RunCommand(const PartyCommand &cmd, u32 sceneManager, std::vector<std::string> &log);

    // B on the list closes the game's own Party screen: the styled list leaves with it.
    static bool s_tappedB = false;
    static void NoteClose(void)
    {
        const bool b = s_tappedB || (CaptureRealPressed() & (u32)Key::B) != 0;
        s_tappedB = false;
        if (!b || s_drawParty.look == PartyLook::Current || s_drawIsSummary) return;
        s_viewLock.Lock();
        s_closeMs = osGetTime();
        s_viewLock.Unlock();
    }

    // Taps on the HD Party (phones, Mac; host flag 8): a card opens that Pokemon's options and
    // an option is chosen, as A on them; touch is hidden from the game meanwhile (its own party
    // screen is under ours) and the host's tap block lifted.
    // The footer's button prompts as last drawn ("A Choose", "Y Move", "B Close", the summary's
    // "X Judge"...): a tap on one presses its button (touch-only players had no B to leave).
    static u32 s_promptKey = 0;
    static std::string s_promptLog;
    static bool s_takesTaps = false;
    static int s_tappedRow = -1;            // the same tap, on a row of the items or a question's answer
    static int s_tapX = -1, s_tapY = -1;    // a tap that began this frame and hit no prompt, in the layer's px
    bool PartyScreenTakesTaps(void) { return s_takesTaps; }
    static ListDrag s_drag;
    static int s_dragRows = 0;              // rows a finger has dragged the item list this frame
    // `where`: 0 the list and its pages, 1 the summary, 2 the game asks for a Pokémon.
    static int TappedTarget(bool &isCard, u32 where = 0)
    {
        static bool s_was = false;
        u32 tx = 0, ty = 0;
        const bool touching = CaptureRealTouch(tx, ty);
        bool began = touching && !s_was;
        s_was = touching;
        // The second tap of a double tap is not for what the first one opened: "Use item", twice, was the item under it too.
        static TapGuard s_guard;
        static u32 s_guardMs = 0;
        const u32 now = (u32)osGetTime();
        if (!s_takesTaps || now - s_guardMs > 250) s_guard.Forget();        // away in between
        s_guardMs = now;
        const bool settled = s_guard.Settled(TapGuard::Of(s_menu.Page() == PartyPage::Ask ? s_ask.title : std::string(), (u32)s_menu.Page() + 8 * where), now);
        static bool s_down = false, s_inTime = false;      // when the finger landed, not when it is lifted
        if (touching && !s_down) s_inTime = settled;
        s_down = touching;
        s_tapX = s_tapY = s_tappedRow = -1;
        s_dragRows = 0;
        float fx, fy;
        TouchToLayer(tx, ty, fx, fy);
        // The item list: a tap comes when the finger is lifted, and a drag scrolls (ListDrag.hpp).
        const bool items = s_menu.Page() == PartyPage::Items, styled = s_drawParty.look != PartyLook::Current;
        const ListDrag::Touch t = s_drag.Step(items && s_takesTaps && !InputModalBlocks(), touching, fx, fy,
                                              (u32)s_menu.Pocket() | (u32)s_items[(int)s_menu.Pocket()].size() << 8, (u32)s_menu.ItemCursor());
        if (items)
        {
            if (t.began)
            {
                UI::Theme::Button button;
                s_viewLock.Lock();
                if (!UI::Theme::HitPrompt(s_partyPrompts, (s32)fx, (s32)fy, button)) s_drag.Rows(styled ? PartyStyledItemPitch : PartyItemPitch());
                s_viewLock.Unlock();
            }
            s_dragRows = t.rows;
            began = t.tap && t.sure;
            fx = t.x; fy = t.y;
        }
        // s_inTime: from when the finger landed, so it still holds for the item list's tap, which comes when it is lifted.
        if (!began || !s_inTime || !s_takesTaps)
            return -1;
        const int x = (int)fx, y = (int)fy;
        {
            UI::Theme::Button button;
            s_viewLock.Lock();
            const bool onPrompt = UI::Theme::HitPrompt(s_partyPrompts, x, y, button);
            s_promptLog = Utils::Format("party-ui: tap at %d,%d;", x, y);
            for (const UI::Theme::PromptHit &h : s_partyPrompts)
                s_promptLog += Utils::Format(" [%d %d %d %d b%d]", (int)h.r.x, (int)h.r.y, (int)h.r.w, (int)h.r.h, (int)h.button);
            s_viewLock.Unlock();
            if (onPrompt)
            {
                using UI::Theme::Button;
                s_promptKey = button == Button::A ? PartyKey::A : button == Button::B ? PartyKey::B
                            : button == Button::X ? PartyKey::X : button == Button::Y ? PartyKey::Y
                            : button == Button::L ? PartyKey::L : button == Button::R ? PartyKey::R : 0u;
                s_tappedB = button == Button::B;
                return -1;
            }
        }
        s_tapX = x;
        s_tapY = y;
        if (s_menu.Page() == PartyPage::List || s_menu.Page() == PartyPage::Swap)
        {
            isCard = true;
            for (int i = 0; i < Count(); i++)
            {
                const UI::Rect r = s_drawParty.look != PartyLook::Current ? PartyStyledRowRect(s_drawParty.look, i) : PartyCardRect(i);
                if (x >= r.x && x < r.Right() && y >= r.y && y < r.Bottom())
                    return i;
            }
            return -1;
        }
        isCard = false;
        if (s_menu.Page() == PartyPage::Items || s_menu.Page() == PartyPage::Ask)
        {
            s_viewLock.Lock();
            if (s_drawParty.page == s_menu.Page()) s_tappedRow = UI::Theme::HitRow(s_partyRows, x, y);
            s_viewLock.Unlock();
        }
        if (s_menu.Page() != PartyPage::Menu) return -1;
        return s_drawParty.look != PartyLook::Current ? PartyStyledOptionAt(s_drawParty, x, y) : PartyOptionAt(x, y);
    }

    static void HandleInput(u32 sceneManager, std::vector<std::string> &log)
    {
        bool isCard = false;
        const int tapped = TappedTarget(isCard);
        const u32 promptKey = s_promptKey;
        u32 keys = PressedKeys();
        {
            // The items ("Restore", "Give") and the game's questions: the A that opened them, pressed twice, used the first item.
            static KeyGuard s_keyGuard;
            const PartyPage page = s_menu.Page();
            const u32 question = TapGuard::Of(page == PartyPage::Ask ? s_ask.title : std::string(), (u32)page);
            const bool settled = s_keyGuard.Settled(question, ((keys | CaptureRealHeld()) & PartyKey::A) != 0, (u32)osGetTime());
            if (!settled && (page == PartyPage::Items || page == PartyPage::Ask)) keys &= ~(u32)PartyKey::A;
        }
        keys |= promptKey;
        s_promptKey = 0;
        const PartyPage pageBefore = s_menu.Page();
        if (keys != 0 || tapped >= 0 || s_tapX >= 0) s_note.clear();
        if (!s_promptLog.empty()) { log.push_back(s_promptLog); s_promptLog.clear(); }
        if (s_dragRows != 0)
        {
            PartyMenuInput list;
            list.items = &s_items[(int)s_menu.Pocket()];
            const bool styled = s_drawParty.look != PartyLook::Current;
            if (!s_menu.DragItems(s_dragRows, list, styled ? PartyStyledItemRows : PartyItemRows, styled ? PartyStyledItemsBefore : PartyItemsBefore))
                s_drag.AtEnd();
        }
        const int row = s_tappedRow;
        if (keys == 0 && tapped < 0 && row < 0)
            return;
        PartyMenuInput in;
        in.count = Count();
        in.items = &s_items[(int)s_menu.Pocket()];
        in.holding = s_menu.Cursor() < Count() && s_mons[s_menu.Cursor()].itemId != 0;
        in.egg = s_menu.Cursor() < Count() && s_mons[s_menu.Cursor()].egg;
        in.choices = (int)s_ask.choices.size();
        in.cancelChoice = s_askCancel;
        if (tapped >= 0 && isCard)
        {
            in.holding = tapped < Count() && s_mons[tapped].itemId != 0;
            in.egg = tapped < Count() && s_mons[tapped].egg;
        }
        if (tapped >= 0)
            log.push_back(Utils::Format("party-ui: tap on %s %d", isCard ? "card" : "option", tapped + 1));
        // The item list: after a drag, the row it left picked wants a tap of its own first (TapItem).
        const PartyCommand cmd = row >= 0 ? (pageBefore == PartyPage::Items ? s_menu.TapItem(row, in) : s_menu.TapRow(row, in)) : tapped >= 0 ? (isCard ? s_menu.TapCard(tapped, in) : s_menu.TapOption(tapped, in))
                                             : s_menu.Press(keys, in);
        // A tapped prompt our menu doesn't act on (B on the list: the game itself closes the Party):
        // as the real button, to the game.
        if (promptKey != 0 && cmd.kind == PartyCommand::None && s_menu.Page() == pageBefore && pageBefore == PartyPage::List)
            ButtonsPress(promptKey, 3);
        if (s_menu.Cursor() != s_lastCursorLogged)
        {
            s_lastCursorLogged = s_menu.Cursor();
            log.push_back(Utils::Format("party-ui: cursor %d (%s)", s_menu.Cursor() + 1, NameAt(s_menu.Cursor()).c_str()));
        }
        if (s_menu.Page() != s_lastPageLogged || (keys & (PartyKey::Up | PartyKey::Down | PartyKey::L | PartyKey::R
                                                          | PartyKey::Left | PartyKey::Right)))
        {
            static const char *const pages[] = { "list", "menu", "swap", "items", "ask" };
            std::string line = std::string("party-ui: page ") + pages[(int)s_menu.Page()];
            if (s_menu.Page() == PartyPage::Menu)
            {
                const std::vector<PartyMenuItem> entries = PartyMenuEntries(in.holding, Count(), in.egg);
                const int i = s_menu.MenuCursor() < (int)entries.size() ? s_menu.MenuCursor() : (int)entries.size() - 1;
                line += std::string(", ") + PartyMenuLabel(entries[i]);
            }
            else if (s_menu.Page() == PartyPage::Items)
            {
                const std::vector<PartyBagItem> &items = s_items[(int)s_menu.Pocket()];
                line += std::string(s_menu.Giving() ? " (give), " : ", ") + PartyPocketName(s_menu.Pocket());
                line += items.empty() ? std::string(" (empty)")
                        : Utils::Format(" %d of %u: %s x%u", s_menu.ItemCursor() + 1, items.size(),
                                        items[s_menu.ItemCursor()].name.c_str(), items[s_menu.ItemCursor()].count);
            }
            else if (s_menu.Page() == PartyPage::Ask && s_menu.AskCursor() < (int)s_ask.choices.size())
                line += ", " + s_ask.choices[s_menu.AskCursor()].label;
            if (s_menu.Page() != s_lastPageLogged || s_menu.Page() != PartyPage::List)
                log.push_back(line);
            s_lastPageLogged = s_menu.Page();
        }
        if (cmd.kind != PartyCommand::None)
            RunCommand(cmd, sceneManager, log);
    }

    // --- Results ---

    static u16 CountOf(const std::vector<PartyBagItem> &list, u16 id)
    {
        for (const PartyBagItem &i : list)
            if (i.id == id)
                return i.count;
        return 0;
    }

    static std::string MovesText(const PartyMonView &m)
    {
        std::string s;
        for (int i = 0; i < 4; i++)
            if (m.moves[i] != 0)
                s += (s.empty() ? "" : ", ") + MoveNameOf(m.moves[i]);
        return s.empty() ? std::string("-") : s;
    }

    static bool SameMoves(const PartyMonView &a, const PartyMonView &b)
    {
        for (int i = 0; i < 4; i++)
            if (a.moves[i] != b.moves[i])
                return false;
        return true;
    }

    // After a Use / Give / Take: what changed, for the log and the footer.
    static void FinishItem(u32 sceneManager, bool ok, std::vector<std::string> &log)
    {
        ReadPartyNow(sceneManager, log);
        s_busy.clear();
        const ItemJob &j = s_job;
        const PartyMonView after = j.pos < Count() ? s_mons[j.pos] : PartyMonView();
        const PartyMonView &b = j.before;
        const char *fail = ok ? "" : " (did not get back to the list)";
        if (j.kind == ItemJob::Take)
        {
            const u16 countBefore = CountOf(j.pocketBefore, b.itemId);
            u16 countAfter = 0;
            for (int p = 0; p < (int)PartyPocket::Count; p++)
                countAfter = countAfter ? countAfter : CountOf(s_items[p], b.itemId);
            const bool took = after.itemId == 0 && b.itemId != 0;
            log.push_back(Utils::Format("party-ui: %s %s from %s: held %s -> %s, %s x%u -> x%u%s",
                                        took ? "took" : "take FAILED:", b.item.c_str(), b.name.c_str(), b.item.c_str(),
                                        after.item.empty() ? "-" : after.item.c_str(), b.item.c_str(), countBefore,
                                        countAfter, fail));
            s_note = took ? Lang::Fill(TR("party.note.received", "Received the {item} from {name}", "Party note: the held item is back in the Bag; {item} an item, {name} a Pokémon. Max 44"), { { "item", b.item }, { "name", b.name } })
                          : std::string(TR("party.note.take_failed", "Couldn't take the item", "Party note. Max 40"));
            return;
        }
        const u16 countAfter = CountOf(s_items[(int)j.pocket], j.item.id);
        if (j.kind == ItemJob::Give)
        {
            const bool gave = after.itemId == j.item.id && countAfter != j.item.count;
            log.push_back(Utils::Format("party-ui: %s %s to %s: held %s -> %s, %s x%u -> x%u%s",
                                        gave ? "gave" : ok ? "kept:" : "give FAILED:", j.item.name.c_str(),
                                        b.name.c_str(), b.item.empty() ? "-" : b.item.c_str(),
                                        after.item.empty() ? "-" : after.item.c_str(), j.item.name.c_str(),
                                        j.item.count, countAfter, fail));
            s_note = gave ? Lang::Fill(TR("party.note.holding", "{name} is now holding the {item}", "Party note; {name} a Pokémon, {item} an item. Max 44"), { { "name", after.name }, { "item", j.item.name } })
                     : ok ? Lang::Fill(TR("party.note.kept", "{name} kept its item", "Party note; {name} a Pokémon. Max 40"), { { "name", b.name } })
                          : std::string(TR("party.note.wrong", "Something went wrong (see the log)", "Party note. Max 44"));
            return;
        }
        // A TM stays in the Bag: a changed move set counts as used too.
        const bool changed = countAfter != j.item.count || !SameMoves(after, b) || after.level != b.level
                             || after.hp != b.hp || after.status != b.status || after.species != b.species;
        std::string line = Utils::Format("party-ui: %s %s on %s: hp %u/%u -> %u/%u, status %lX -> %lX, %s x%u -> x%u",
                                         changed ? "used" : ok ? "no effect:" : "FAILED", j.item.name.c_str(),
                                         b.name.c_str(), b.hp, b.maxHp, after.hp, after.maxHp, b.status, after.status,
                                         j.item.name.c_str(), j.item.count, countAfter);
        if (after.level != b.level)
            line += Utils::Format(", level %u -> %u", b.level, after.level);
        if (after.species != b.species)
            line += ", species " + b.species + " -> " + after.species;
        if (!SameMoves(after, b))
            line += ", moves " + MovesText(b) + " -> " + MovesText(after);
        log.push_back(line + fail);
        std::string learned = j.learned;
        if (learned.empty() && j.teachMove != 0 && ok)      // the HD page asked: what became of it
        {
            const std::string move = MoveNameOf(j.teachMove);
            learned = Lang::Fill(TR("learn.not_learned", "{name} did not learn {move}", "Move learning, result; {name} a Pokémon, {move} a move. Max 44"), { { "name", b.name }, { "move", move } });
            for (int i = 0; i < 4; i++)
                if (after.moves[i] == j.teachMove && b.moves[i] != j.teachMove)
                    learned = Lang::Fill(TR("party.note.learned_one", "{name} learned {move}", "Party note; {name} a Pokémon, {move} a move. Max 40"), { { "name", b.name }, { "move", move } });    // short: the dock is 180 px
        }
        s_note = !learned.empty() ? learned : changed ? Lang::Fill(TR("party.note.used", "{item} used on {name}", "Party note; {item} an item, {name} a Pokémon. Max 44"), { { "item", j.item.name }, { "name", b.name } })
                 : ok ? std::string(TR("party.note.no_effect", "It won't have any effect", "Party note: the item does nothing. Max 40"))
                      : std::string(TR("party.note.wrong", "Something went wrong (see the log)", "Party note. Max 44"));
        if (s_job.declined && !changed) s_note.clear();
    }

    static void BackOut(u32 sceneManager, const std::string &why, std::vector<std::string> &log)
    {
        log.push_back(std::string("party-ui: ") + (s_job.kind == ItemJob::Give ? "give" : "use") + " FAILED: " + why
                      + "; back to the Party screen");
        s_note = Lang::Fill(s_job.kind == ItemJob::Give ? TR("party.note.give_failed", "Couldn't give {item}", "Party note; {item} an item. Max 40")
                                                        : TR("party.note.use_failed", "Couldn't use {item}", "Party note; {item} an item. Max 40"), { { "item", s_job.item.name } });
        MakePartyBagBackAction(s_action);
        Start(Stage::BagBack, sceneManager, TR("party.busy.back", "Going back...", "Party footer while the game's Bag closes. Max 28"), log);
    }

    static void Seek(u32 sceneManager, std::vector<std::string> &log)
    {
        // The Bag opens on the pocket it showed last; the tab tap is
        // sometimes not seen while it slides in: tap again.
        const BagGame game = ReadBagGame(sceneManager);
        if (game.Valid() && game.tab >= 0 && std::string(BagTabAt(game.tab).button) != PartyPocketButton(s_job.pocket))
        {
            if (++s_job.tabTries > 3)
            {
                BackOut(sceneManager, std::string("the Bag stays on ") + BagTabAt(game.tab).name, log);
                return;
            }
            log.push_back(std::string("party-ui: the Bag shows ") + BagTabAt(game.tab).name + ", tapping "
                          + PartyPocketName(s_job.pocket) + " again");
            MakePartyBagTabAction(s_action, s_job.pocket);
            Start(Stage::BagSeek, sceneManager, s_busy, log);
            return;
        }
        // Where the item is in the pocket as the Bag lists it (the native
        // Bag's reader: the Held Item bag's list object at scene +0x88 kept
        // counting 9 in a 10-item pocket, so P2-3's ReadBagList isn't used).
        // Found by ID: a taken item goes to the end of its pocket.
        if (!game.Valid() || game.mode != BagMode::List)
        {
            if (++s_job.seekWait > 90)
                BackOut(sceneManager, "the Bag's list doesn't read", log);
            return;
        }
        int target = -1;
        for (int i = 0; i < (int)game.items.size() && target < 0; i++)
            if (game.items[i].id == s_job.item.id)
                target = i;
        if (target < 0)
        {
            if (++s_job.seekWait <= 60)
                return;     // the pocket may still be changing
            BackOut(sceneManager, Utils::Format("%s isn't in the Bag's %s list (%u items)", s_job.item.name.c_str(),
                                                PartyPocketName(s_job.pocket), game.items.size()), log);
            return;
        }
        // The list scrolls smoothly; wait for it to settle on a row.
        if (game.scroll < 0)
            return;
        const int count = (int)game.items.size();
        const PartyBagPlan plan = PlanPartyBag(target, game.scroll, game.visible, count);
        if (plan.row >= 0)
        {
            log.push_back(Utils::Format("party-ui: bag item %d of %d, scroll %d row %d, tapping row %d", target + 1,
                                        count, game.scroll, game.cursorRow + 1, plan.row + 1));
            MakePartyBagRowAction(s_action, plan.row);
            Start(Stage::BagRow, sceneManager, s_busy, log);
        }
        else if (plan.dir != 0 && ++s_job.steps <= 2 * count)
        {
            MakePartyBagStepAction(s_action, plan.dir < 0);
            Start(Stage::BagSeek, sceneManager, s_busy, log);
        }
        else
            BackOut(sceneManager, "the item didn't come into view", log);
    }

    // The item menu is up for our item: tap Use / Give.
    static void ChooseInMenu(u32 sceneManager, std::vector<std::string> &log)
    {
        const BagGame g = ReadBagGame(sceneManager);
        if (g.mode != BagMode::Menu || g.item != s_job.item.id)
        {
            if (++s_job.menuWait > 90)
                BackOut(sceneManager, Utils::Format("the item menu for %s didn't open", s_job.item.name.c_str()), log);
            return;
        }
        std::string entries;
        for (u8 c : g.commands)
            entries += Utils::Format(" %02X", c);
        const bool give = s_job.kind == ItemJob::Give;
        const int at = PartyItemMenuEntry(g.commands, give);
        if (at < 1 || at > 5)
        {
            BackOut(sceneManager, Utils::Format("%s can't be %s here (menu%s)", s_job.item.name.c_str(),
                                                give ? "given" : "used", entries.c_str()), log);
            s_note = give ? Lang::Fill(TR("party.note.cant_hold", "{item} can't be held", "Party note; {item} an item. Max 40"), { { "item", s_job.item.name } })
                          : Lang::Fill(TR("party.note.cant_use", "{item} can't be used on {name}", "Party note; {item} an item, {name} a Pokémon. Max 44"), { { "item", s_job.item.name }, { "name", s_job.before.name } });
            return;
        }
        log.push_back(Utils::Format("party-ui: item menu%s, %s is %d from the bottom", entries.c_str(),
                                    give ? "Give" : "Use", at));
        MakePartyBagMenuAction(s_action, at);
        s_job.game = PartyGame::Gap;
        s_job.stable = s_job.sinceProgress = 0;
        Start(Stage::FollowAct, sceneManager, s_busy, log);
    }

    // --- Following the game after Use / Give ---

    // The PP items that ask which move (Ether, Max Ether, PP Up, PP Max, Leppa Berry).
    static bool AsksForMove(u16 item)
    {
        return item == 38 || item == 39 || item == 51 || item == 53 || item == 154;
    }

    static PartyGame ReadGame(u32 sceneManager, const std::string &scene, u32 &signature, BagGame &bag,
                              TeachScreenState &teach)
    {
        signature = 0;
        if (scene.empty())
            return PartyGame::Gap;
        if (scene == SceneParty)
            return (ActionProbeFlags() & WorldPartyList) ? PartyGame::PartyList : PartyGame::PartyOther;
        if (scene == SceneTeach)
        {
            teach = ReadTeachScreen(sceneManager);
            signature = teach.newMove;
            return !teach.valid ? PartyGame::Other : teach.confirm ? PartyGame::TeachPage : PartyGame::Teach;
        }
        if (scene != SceneBag)
            return PartyGame::Other;
        bag = ReadBagGame(sceneManager);
        signature = bag.Signature();
        switch (bag.mode)
        {
        case BagMode::List:    return bag.over && s_job.kind == ItemJob::Use && AsksForMove(s_job.item.id) ? PartyGame::BagMoves : PartyGame::BagList;
        case BagMode::Menu:    return bag.YesNo() ? PartyGame::BagYesNo : PartyGame::BagMenu;
        case BagMode::Message: return PartyGame::BagMessage;
        default:               return PartyGame::BagBusy;
        }
    }

    static void ShowAsk(const BagGame &bag, const TeachScreenState &teach, PartyGame game, std::vector<std::string> &log)
    {
        ItemJob &j = s_job;
        j.asked = true;
        s_ask = PartyAskView();
        s_askCancel = -1;
        const PartyMonView &mon = j.pos < Count() ? s_mons[j.pos] : j.before;
        if (game == PartyGame::Teach)
        {
            j.ask = ItemJob::AskTeach;
            j.teachMove = teach.newMove;
            const std::string move = MoveNameOf(teach.newMove);
            s_ask.title = Lang::Fill(TR("party.ask.forget", "{name} wants to learn {move}.\nForget which move?", "Question over the list of moves, two lines (keep the line break); {name} a Pokémon, {move} a move. Max 44 per line"), { { "name", mon.name }, { "move", move } });
            s_ask.moves = true;
            for (int i = 0; i < 4; i++)
            {
                PartyChoice c;
                c.move = mon.moves[i];
                c.pp = mon.pp[i];
                c.label = mon.moves[i] ? MoveNameOf(mon.moves[i]) : std::string("-");
                s_ask.choices.push_back(c);
            }
            PartyChoice skip;
            skip.label = Lang::Fill(TR("learn.skip", "Don't learn {move}", "Move learning, the last entry; {move} a move. Max 34"), { { "move", move } });
            s_ask.choices.push_back(skip);
            log.push_back(Utils::Format("party-ui: teach screen: %s wants %s (%u, param %u); knows ", mon.name.c_str(),
                                        move.c_str(), teach.newMove, teach.pokeId) + MovesText(mon));
        }
        else if (game == PartyGame::BagYesNo)
        {
            j.ask = ItemJob::AskYesNo;
            s_ask.title = j.kind == ItemJob::Give && !j.before.item.empty()
                          ? Lang::Fill(TR("party.ask.switch", "{name} is already holding {old}.\nSwitch it for the {item}?", "Question, two lines (keep the line break); {name} a Pokémon, {old} and {item} items. Max 44 per line"), { { "name", mon.name }, { "old", j.before.item }, { "item", j.item.name } })
                          : Lang::Fill(TR("party.ask.game", "The game asks about the {item}:\nYes or No? (L+R shows it)", "Question, two lines (keep the line break); {item} an item; L+R are the buttons. Max 44 per line"), { { "item", j.item.name } });
            s_ask.choices = { PartyChoice{ "Yes" }, PartyChoice{ "No" } };
            s_askCancel = 1;
            log.push_back("party-ui: ask yes/no: " + j.item.name + (j.before.item.empty() ? "" : ", held " + j.before.item));
        }
        else if (game == PartyGame::BagMoves)
        {
            j.ask = ItemJob::AskPp;
            s_ask.title = TR("party.ask.pp", "Restore PP of which move?", "Question over the list of moves. Max 40");
            s_ask.moves = true;
            for (int i = 0; i < 4 && mon.moves[i] != 0; i++)
            {
                PartyChoice c;
                c.move = mon.moves[i];
                c.pp = mon.pp[i];
                c.label = MoveNameOf(mon.moves[i]);
                s_ask.choices.push_back(c);
            }
            s_ask.choices.push_back(PartyChoice{ "Cancel" });
            s_askCancel = (int)s_ask.choices.size() - 1;
            log.push_back("party-ui: ask which move: " + j.item.name);
        }
        else
        {
            // A menu we didn't open: which move (PP items), or something new.
            j.ask = ItemJob::AskMenu;
            const int n = (int)bag.commands.size();
            j.menuEntries = n;
            int moves = 0;
            for (int i = 0; i < 4; i++)
                moves += mon.moves[i] != 0;
            std::string entries;
            for (u8 c : bag.commands)
                entries += Utils::Format(" %02X", c);
            if (AsksForMove(j.item.id) && n == moves + 1)
            {
                s_ask.title = TR("party.ask.pp", "Restore PP of which move?", "Question over the list of moves. Max 40");
                s_ask.moves = true;
                for (int i = 0; i < moves; i++)
                {
                    PartyChoice c;
                    c.move = mon.moves[i];
                    c.pp = mon.pp[i];
                    c.label = MoveNameOf(mon.moves[i]);
                    s_ask.choices.push_back(c);
                }
                s_ask.choices.push_back(PartyChoice{ "Cancel" });
            }
            else
            {
                s_ask.title = Lang::Fill(TR("party.ask.game_menu", "The game asks about the {item}\n(L+R shows the bottom screen)", "Heading over a menu of the game, two lines (keep the line break); {item} an item; L+R are the buttons. Max 44 per line"), { { "item", j.item.name } });
                for (int i = 0; i < n; i++)
                    s_ask.choices.push_back(PartyChoice{ bag.commands[i] == 0x11 ? std::string("Cancel")
                                                         : Lang::Fill(TR("party.option", "Option {n}", "A choice in a menu of the game that we can't read; {n} a number. Max 16"), { { "n", std::to_string(i + 1) } }) });
            }
            if (n > 0 && bag.commands[n - 1] == 0x11)
                s_askCancel = n - 1;
            log.push_back(Utils::Format("party-ui: ask menu (%d entries:%s): ", n, entries.c_str()) + j.item.name + (s_ask.moves ? ", which move" : ""));
        }
        s_menu.Ask(0);
        s_stage = Stage::Asking;
        s_busy.clear();
    }

    static void Answer(int choice, u32 sceneManager, std::vector<std::string> &log)
    {
        ItemJob &j = s_job;
        if (choice < 0 || choice >= (int)s_ask.choices.size())
            return;
        log.push_back(Utils::Format("party-ui: answer %d (%s)", choice + 1, s_ask.choices[choice].label.c_str()));
        const PartyMonView &mon = j.pos < Count() ? s_mons[j.pos] : j.before;
        switch (j.ask)
        {
        case ItemJob::AskTeach:
            if (choice < 4 && mon.moves[choice] == 0)
            {
                s_menu.Ask(choice);     // an empty slot: nothing to forget
                return;
            }
            j.learned = choice < 4 ? Lang::Fill(TR("party.note.learned", "{name} forgot {old} and learned {move}", "Party note; {name} a Pokémon, {old} and {move} moves. Max 60"), { { "name", mon.name }, { "old", MoveNameOf(mon.moves[choice]) }, { "move", MoveNameOf(j.teachMove) } })
                                   : Lang::Fill(TR("learn.not_learned", "{name} did not learn {move}", "Move learning, result; {name} a Pokémon, {move} a move. Max 44"), { { "name", mon.name }, { "move", MoveNameOf(j.teachMove) } });
            MakePartyTeachAction(s_action, choice);
            break;
        case ItemJob::AskYesNo:
            MakePartyYesNoAction(s_action, choice == 0);
            break;
        case ItemJob::AskPp:
            MakePartyPpAction(s_action, choice == s_askCancel ? -1 : choice);
            j.declined = choice == s_askCancel;
            break;
        default:
            MakePartyBagMenuAction(s_action, j.menuEntries - choice);
            break;
        }
        j.ask = ItemJob::AskNone;
        j.stable = j.sinceProgress = 0;
        Start(Stage::FollowAct, sceneManager, TR("party.busy.telling", "Telling the game...", "While the game takes the player's answer. Max 34"), log);
    }

    static void Follow(u32 sceneManager, const std::string &scene, std::vector<std::string> &log)
    {
        ItemJob &j = s_job;
        u32 signature = 0;
        BagGame bag;
        TeachScreenState teach;
        const PartyGame game = ReadGame(sceneManager, scene, signature, bag, teach);
        if (game != j.game || signature != j.signature)
        {
            j.game = game;
            j.signature = signature;
            j.stable = 0;
            j.sinceProgress = 0;
        }
        j.stable++;
        j.sinceProgress++;

        if (s_stage == Stage::Asking)
        {
            // The game moved on by itself (or the player used the panel).
            if (j.stable == 1)
            {
                s_menu.EndAsk();
                s_stage = Stage::Follow;
                log.push_back("party-ui: the game moved on; ask closed");
            }
            return;
        }

        const bool learnPage = BattleScreenEnabled();
        if (learnPage && (game == PartyGame::Teach || game == PartyGame::TeachPage))
        {
            j.sinceProgress = 0;        // the player may take as long as they like there
            if (teach.valid && teach.newMove != 0)
                j.teachMove = teach.newMove;
        }
        if (scene == SceneField && j.stable >= 10)      // an Escape Rope: out of the Party and the Bag for good
        {
            s_stage = Stage::Idle;
            s_busy.clear();
            return;
        }
        PartyFollowDo next = PartyFollow(game, j.stable, learnPage);
        // Ether, PP Up...: the game's "which move?" list may still be on its way.
        if (next == PartyFollowDo::LeaveBag && j.kind == ItemJob::Use && AsksForMove(j.item.id) && !j.asked && j.stable < 60)
            next = PartyFollowDo::Wait;
        switch (next)
        {
        case PartyFollowDo::Done:
            s_stage = Stage::Idle;
            FinishItem(sceneManager, true, log);
            return;
        case PartyFollowDo::Advance:
            MakePartyMessageAction(s_action, game == PartyGame::BagMessage);
            break;
        case PartyFollowDo::LeaveBag:
            MakePartyBagBackAction(s_action);
            break;
        case PartyFollowDo::Ask:
        case PartyFollowDo::Teach:
            if (game == PartyGame::BagMenu && (bag.commands.empty() || bag.commands.size() > 5))
                break;      // nothing the plugin can tap; waits, then steps aside
            ShowAsk(bag, teach, game, log);
            return;
        default:
            break;
        }
        if (next == PartyFollowDo::Advance || next == PartyFollowDo::LeaveBag)
        {
            if (++j.actions > 40)
            {
                log.push_back("party-ui: follow FAILED: too many steps; the panel (L+R) can finish it");
                s_stage = Stage::Idle;
                s_yield = true;
                s_busy.clear();
                return;
            }
            j.stable = 0;
            Start(Stage::FollowAct, sceneManager, s_busy, log);
            return;
        }
        const u32 limit = game == PartyGame::Other || game == PartyGame::Gap ? FollowOtherFrames : FollowStuckFrames;
        if (j.sinceProgress > limit)
        {
            static const char *const names[] = { "gap", "party list", "party", "bag list", "bag menu", "bag yes/no",
                                                 "bag message", "bag busy", "teach", "teach page", "other", "bag moves" };
            log.push_back(std::string("party-ui: follow FAILED: stuck on ") + names[(int)game] + " (scene "
                          + (scene.empty() ? "(none)" : scene) + "); the native screen steps aside (L+R panel)");
            s_stage = Stage::Idle;
            s_yield = true;
            s_busy.clear();
            s_note = TR("party.note.finish_below", "Finish on the bottom screen (L+R)", "Party note; L+R are the buttons. Max 44");
        }
    }

    static void RunCommand(const PartyCommand &cmd, u32 sceneManager, std::vector<std::string> &log)
    {
        s_note.clear();
        switch (cmd.kind)
        {
        case PartyCommand::Summary:
            log.push_back(Utils::Format("party-ui: summary %d (%s)", cmd.pos + 1, NameAt(cmd.pos).c_str()));
            MakePartySummaryAction(s_action, cmd.pos, cmd.pos >= 0 && cmd.pos < Count() && s_mons[cmd.pos].egg);
            s_summaryPos = cmd.pos;
            Start(Stage::Summary, sceneManager, Lang::Fill(TR("party.busy.summary", "Summary: {name}...", "Party footer while the Summary opens; {name} a Pokémon. Max 28"), { { "name", NameAt(cmd.pos) } }), log);   // short: the dock is 180 px
            break;

        case PartyCommand::Swap:
            log.push_back(Utils::Format("party-ui: swap %d (%s) and %d (%s)", cmd.pos + 1, NameAt(cmd.pos).c_str(),
                                        cmd.other + 1, NameAt(cmd.other).c_str()));
            MakePartySwapAction(s_action, cmd.pos, cmd.other, s_party.screenCursor);
            s_job.pos = cmd.pos;
            s_job.index = cmd.other;
            s_swapBefore = s_mons;
            Start(Stage::Swap, sceneManager, Lang::Fill(TR("party.busy.moving", "Moving {name}...", "Party footer while the game does it; {name} a Pokémon. Max 28"), { { "name", NameAt(cmd.pos) } }), log);
            break;

        case PartyCommand::UseItem:
        case PartyCommand::GiveItem:
            StartItem(cmd.kind == PartyCommand::GiveItem ? ItemJob::Give : ItemJob::Use, cmd.pos, cmd.pocket, cmd.item,
                      sceneManager, log);
            break;

        case PartyCommand::TakeItem:
            if (cmd.pos < 0 || cmd.pos >= Count() || s_mons[cmd.pos].itemId == 0)
                break;
            s_job = ItemJob();
            s_job.kind = ItemJob::Take;
            s_job.pos = cmd.pos;
            s_job.before = s_mons[cmd.pos];
            for (int p = 0; p < (int)PartyPocket::Count; p++)
                if (CountOf(s_items[p], s_job.before.itemId) != 0)
                    s_job.pocketBefore = s_items[p];
            log.push_back(Utils::Format("party-ui: take %s from %d (%s)", s_job.before.item.c_str(), cmd.pos + 1,
                                        s_job.before.name.c_str()));
            MakePartyTakeAction(s_action, cmd.pos);
            Start(Stage::Take, sceneManager, Lang::Fill(TR("party.busy.taking", "Taking {item}...", "Party footer while the game does it; {item} an item. Max 34"), { { "item", s_job.before.item } }), log);
            break;

        case PartyCommand::Answer:
            Answer(cmd.choice, sceneManager, log);
            break;

        default:
            break;
        }
    }

    // --- Stages after an action ---

    static void AfterAction(u32 sceneManager, std::vector<std::string> &log)
    {
        const std::string scene = SceneModule(sceneManager);
        const bool onList = scene == SceneParty && (ActionProbeFlags() & WorldPartyList);
        const Stage stage = s_stage;
        s_stage = Stage::Idle;
        switch (stage)
        {
        case Stage::Summary:
            s_busy.clear();
            if (scene != SceneStatus)
            {
                s_note = TR("party.note.no_summary", "The summary didn't open", "Party note. Max 40");
                log.push_back("party-ui: summary FAILED (scene " + scene + ")");
            }
            break;

        case Stage::Swap:
        {
            s_busy.clear();
            const std::vector<PartyMonView> &before = s_swapBefore;
            ReadPartyNow(sceneManager, log);
            const int a = s_job.pos, b = s_job.index;
            const bool swapped = onList && a < Count() && b < Count() && a < (int)before.size()
                                 && b < (int)before.size() && s_mons[a].name == before[b].name
                                 && s_mons[b].name == before[a].name;
            std::string order;
            for (int i = 0; i < s_party.count; i++)
                order += Utils::Format(" %u", s_order[i] + 1);
            log.push_back(Utils::Format("party-ui: swap %s, screen order%s", swapped ? "ok" : "FAILED", order.c_str()));
            s_note = swapped ? Lang::Fill(TR("party.note.moved", "Moved {name}", "Party note: it has its new place; {name} a Pokémon. Max 34"), { { "name", NameAt(b) } })
                             : std::string(TR("party.note.not_moved", "The move didn't work", "Party note: moving a Pokémon to another place failed. Max 40"));
            s_menu.SetCursor(b, Count());
            break;
        }

        case Stage::Take:
            FinishItem(sceneManager, onList, log);
            break;

        case Stage::BagOpen:
            if (scene != SceneBag)
            {
                s_busy.clear();
                s_note = TR("party.note.no_bag", "Couldn't open the Bag", "Party note. Max 40");
                log.push_back("party-ui: item FAILED: the Bag didn't open (scene " + scene + ")");
                break;
            }
            s_stage = Stage::BagSeek;
            break;

        case Stage::BagSeek:
            s_stage = Stage::BagSeek;   // keep going (Seek runs every frame)
            break;

        case Stage::BagRow:
            s_job.menuWait = 0;
            s_stage = Stage::BagMenu;
            break;

        case Stage::FollowAct:
            s_stage = Stage::Follow;
            break;

        case Stage::BagBack:
            s_busy.clear();
            break;

        default:
            break;
        }
    }

    // --- The after-catch swap picker ---
    // "Please select a Pokemon to swap from your party.": with a full party, "Add to your party"
    // opens the game's PokeList app in its pick mode (scene vtable 0x648394), which still showed
    // as the old 3DS screen (owner, 7 Dec). The HD list covers it: the D-pad moves the HD cursor,
    // A or a tap on a card picks; the game's own cursor is walked there (a key at a time, the
    // capture lifted for it) and A pressed. B goes to the game, which goes back to its question.
    static const char *const ScenePick = "main:00648394";
    static bool s_inPick = false;
    static bool s_pickFromDex = false;   // opened from the Pokedex after a catch: "Swap"; else "Choose"
    static bool s_pickArmed = false;
    static u32 s_pickStepAt = 0, s_pickOpenUntil = 0, s_pickSteps = 0, s_pickOpenKey = 0;
    static u32 s_pickPending = 0, s_pickPressAt = 0;
    // A key dropped from the capture stays hidden until the game sees it up (MaskPadSamples), so
    // it is let through a couple of frames before it is pressed.
    static void PickPress(u32 key, u32 keys, u32 wait)
    {
        s_pickOpenKey = key;
        SetCapture(keys & ~key);
        s_pickPending = key;
        s_pickPressAt = s_frames + 2;
        s_pickOpenUntil = s_frames + 9;
        s_pickStepAt = s_frames + wait;
    }

    static void PickInput(u32 sceneManager, std::vector<std::string> &log)
    {
        const int count = Count();
        s_takesTaps = UI::Record::HostTapsOnPicture();
        CursorHideTouch(16, s_takesTaps);
        const u32 keys = (u32)Key::DPadUp | (u32)Key::DPadDown | (u32)Key::DPadLeft | (u32)Key::DPadRight
                         | (u32)Key::CPad | (u32)Key::A;
        // Only the key being passed on is let through (an A pressed while the cursor walks must
        // not reach the game on the wrong Pokemon).
        SetCapture(s_frames < s_pickOpenUntil ? keys & ~s_pickOpenKey : keys);
        bool isCard = false;
        const int tapped = TappedTarget(isCard, 2);
        u32 pressed = PressedKeys() | s_promptKey;
        if (s_frames < s_pickOpenUntil)
            pressed &= ~s_pickOpenKey;              // our own walk key, read back
        s_promptKey = 0;
        if (!s_promptLog.empty()) { log.push_back(s_promptLog); s_promptLog.clear(); }
        if (pressed & PartyKey::B)
            ButtonsPress((u32)Key::B, 3);           // a tapped "B Back": the game goes back
        int cursor = s_menu.Cursor();
        if (!s_pickArmed && count > 0)
        {
            if (tapped >= 0 && isCard && tapped < count)
            {
                cursor = tapped;
                s_pickArmed = true;
                log.push_back(Utils::Format("party-ui: pick tap on card %d", tapped + 1));
            }
            else
            {
                const int dx = (pressed & PartyKey::Right) ? 1 : (pressed & PartyKey::Left) ? -1 : 0;
                const int dy = (pressed & PartyKey::Down) ? 1 : (pressed & PartyKey::Up) ? -1 : 0;
                if (dx != 0 || dy != 0)
                    cursor = PartyDocked() ? PartyListMove(cursor, dx, dy, count) : PartyMove(cursor, dx, dy, count);
                if (pressed & PartyKey::A)
                    s_pickArmed = true;
            }
        }
        if (cursor != s_menu.Cursor())
        {
            s_menu.SetCursor(cursor, count);
            s_pickSteps = 0;
            log.push_back(Utils::Format("party-ui: pick cursor %d (%s)", s_menu.Cursor() + 1, NameAt(s_menu.Cursor()).c_str()));
        }
        if (s_pickPending != 0 && s_frames >= s_pickPressAt)
        {
            ButtonsPress(s_pickPending, 3);
            s_pickPending = 0;
        }
        if (ActionRunning() || s_frames < s_pickStepAt)
            return;
        const int game = PartyGameCursor(sceneManager);
        const int want = s_menu.Cursor();
        if (game < 0)
            return;
        // A key still held from the player stays hidden from the game while held: our press of
        // the same key would merge with it and never be seen. Wait for it to come up.
        const u32 realHeld = CaptureRealHeld();
        if (game != want && s_pickSteps < 24 && !(realHeld & ((u32)Key::DPadUp | (u32)Key::DPadDown | (u32)Key::DPadLeft | (u32)Key::DPadRight | (u32)Key::CPad)))
        {
            // The game's grid: two columns, screen position = row * 2 + column.
            // Beside the last of 3 or 5 there is no place, and the game's cursor stays: a row up first.
            const u32 key = (game % 2) != (want % 2) && (game ^ 1) >= count ? (u32)Key::DPadUp
                            : (game % 2) != (want % 2) ? (want % 2 > game % 2 ? (u32)Key::DPadRight : (u32)Key::DPadLeft)
                            : (want > game ? (u32)Key::DPadDown : (u32)Key::DPadUp);
            PickPress(key, keys, 11);
            s_pickSteps++;
        }
        else if (game == want && s_pickArmed && !(realHeld & (u32)Key::A))
        {
            PickPress((u32)Key::A, keys, 30);
            s_pickArmed = false;
            log.push_back(Utils::Format("party-ui: pick %d (%s)", want + 1, NameAt(want).c_str()));
        }
        else if (game != want && s_pickArmed)
        {
            s_pickArmed = false;
            log.push_back(Utils::Format("party-ui: pick FAILED: the game's cursor stays on %d, not %d", game + 1, want + 1));
        }
    }

    // --- Views ---

    static void PublishParty(void)
    {
        PartyView view;
        view.battlePrompts = s_inPick ? (s_pickFromDex ? 3 : 4) : 0;
        view.mons = s_mons;
        {
            u16 wanted[6] = {};
            bool ready[6] = {};
            for (size_t i = 0; i < view.mons.size() && i < 6; i++) wanted[i] = view.mons[i].icon;
            std::vector<std::string> ignored;
            UI::Icons::LoadAndCheck(wanted, ready, 6, ignored);
            for (size_t i = 0; i < view.mons.size() && i < 6; i++) view.mons[i].iconReady = ready[i];
        }
        view.page = s_menu.Page();
        view.cursor = s_menu.Cursor();
        view.menuCursor = s_menu.MenuCursor();
        view.swapFrom = s_menu.SwapFrom();
        view.pocket = s_menu.Pocket();
        view.giving = s_menu.Giving();
        view.itemCursor = s_menu.ItemCursor();
        if (view.page == PartyPage::Items)
            view.items = s_items[(int)view.pocket];
        if (view.page == PartyPage::Ask)
        {
            view.ask = s_ask;
            view.askCursor = s_menu.AskCursor();
        }
        view.busy = s_busy;
        view.note = s_note;
        // Alola Edge / Honeycomb.
        view.look = PartyLookFor(view, GetSettings().uiStyle, UI::Record::HostActive() && UI::Record::HostDrawsSlices(), &s_lookWhy);
        // The item card (Give / Use item): the cursor's item as the Bag knows it. Its assets load the first
        // time anything asks (Bag.cpp, in a Task), its icons one a frame: the cursor's first, then the rows in
        // sight; until they are in the card shows the rest, and the key below redraws it when they come.
        if (view.look != PartyLook::Current && view.page == PartyPage::Items && view.itemCursor >= 0 && view.itemCursor < (int)view.items.size())
        {
            const int n = (int)view.items.size();
            const int first = std::max(0, std::min(view.itemCursor - PartyStyledItemsBefore, n - PartyStyledItemRows));
            const u16 id = view.items[view.itemCursor].id;
            u16 ids[1 + PartyStyledItemRows] = {};
            int count = 0;
            ids[count++] = id;
            for (int i = first; i < n && i < first + PartyStyledItemRows; i++)
            {
                ids[count++] = view.items[i].id;
                // Use item: each TM row in sight names its move (the card's is itemFacts.move below).
                if (!view.giving && view.pocket == PartyPocket::TMs)
                    view.items[i].move = BagTmMove(view.items[i].id);
            }
            BagWantIcons(ids, count);
            view.itemFacts.id = id;
            view.itemFacts.icon = BagItemIcon(id);
            view.itemFacts.text = BagItemDescription(id);
            view.itemFacts.move = view.giving ? 0 : BagTmMove(id);
        }
        static std::string last;
        std::string key = PartyViewKey(view);
        if (view.look != PartyLook::Current)
            // What else the styled drawing reads: the font, the game's text and move table, the motion.
            key += Utils::Format("/f%u/a%d/m%d", (unsigned)UI::Design::FontEpoch(), UI::GetGameAssets() != nullptr ? 1 : 0, (int)UI::StyleD::CurrentMotion());
        if (key == last && !s_drawIsSummary)
            return;
        last = key;
        s_viewLock.Lock();
        // The cursor's own motion, only from one styled drawing to the next.
        if (view.look == PartyLook::Current || s_drawParty.look != view.look || s_drawIsSummary)
        {
            s_cursorFrom = -1;
            s_cursorMs = 0;
        }
        else if (s_drawParty.cursor != view.cursor)
        {
            s_cursorFrom = s_drawParty.cursor;
            s_cursorMs = osGetTime();
        }
        // The A menu coming in and leaving, the same way.
        const bool wasMenu = s_drawParty.page == PartyPage::Menu, isMenu = view.page == PartyPage::Menu;
        if (view.look == PartyLook::Current || s_drawParty.look != view.look || s_drawIsSummary)
            s_menuMs = s_menuCloseMs = 0;
        else if (isMenu && !wasMenu)
        {
            s_menuMs = osGetTime();
            s_menuCloseMs = 0;
        }
        else if (wasMenu && !isMenu)
        {
            s_menuCloseMs = osGetTime();
            s_menuRow = s_drawParty.cursor;
            s_menuPick = s_drawParty.menuCursor;
        }
        // The item card the same way: it comes with a list that has items, and leaves as it was.
        const PartyItemCard cardBefore = PartyItemCardOf(s_drawParty), cardNow = PartyItemCardOf(view);
        if (view.look == PartyLook::Current || s_drawParty.look != view.look || s_drawIsSummary)
            s_cardMs = s_cardCloseMs = 0;
        else if (cardNow.on && !cardBefore.on)
        {
            s_cardMs = osGetTime();
            s_cardCloseMs = 0;
        }
        else if (cardBefore.on && !cardNow.on)
        {
            s_cardCloseMs = osGetTime();
            s_cardWas = cardBefore;
        }
        s_drawParty = view;
        s_drawIsSummary = false;
        s_viewVersion = s_viewVersion + 1;
        s_viewLock.Unlock();
    }

    // What only the styled summary shows. Everything comes from the Pokemon itself, the game's own
    // text and tables; what can't be read stays empty and its row is left out or shows a dash.
    static void FillStyledSummary(SummaryView &view, const Pk7 &pk)
    {
        view.page = s_summaryPage;
        view.moveCursor = s_summaryMove;
        if (!s_foreign)
            for (int i = 0; i < (int)s_mons.size() && i < 6; i++)
                view.balls[i] = !s_mons[i].valid || s_mons[i].egg ? 0 : s_mons[i].hp == 0 ? 2 : s_mons[i].status != 0 ? 1 : 0;
        if (!view.mon.valid || view.mon.egg)
            return;
        view.dexNo = PokedexNumberOf(pk.species, view.alolaNo);
        char text[64];
        Utf16ToUtf8(pk.otName, 13, text, sizeof(text));
        view.trainer = text;
        int digits = 5;
        const u32 id = TrainerIdShown(pk, digits);
        view.trainerId = Utils::Format(digits == 6 ? "%06lu" : "%05lu", id);
        if (!NatureStats(pk.nature, view.natureUp, view.natureDown))
            view.natureUp = view.natureDown = -1;
        const UI::GameAssets *assets = UI::GetGameAssets();
        // Places have a name here only for Sun, Moon, Ultra Sun and Ultra Moon; 30000 on are events.
        if (assets != nullptr && pk.version >= 30 && pk.version <= 33 && pk.metPlace < 30000 && pk.metPlace < assets->placeNames.size())
            view.place = assets->placeNames[pk.metPlace];
        view.metLevel = pk.metLevel;
        view.hatched = pk.eggPlace != 0;
        view.exp = pk.exp;
        for (int i = 0; i < 6; i++)
        {
            view.stats[i] = pk.stats[i];
            view.markings[i] = (u8)(pk.markings >> (2 * i) & 3);
        }
        if (!SpeciesBase(pk.species, pk.altForm, view.base))
            for (u8 &b : view.base) b = 0;
        if (assets != nullptr && pk.ability < assets->abilityTexts.size())
            view.abilityText = assets->abilityTexts[pk.ability];
        static const u8 Block[6] = { 0, 1, 2, 4, 5, 3 };    // display order -> the text file's
        const int trait = CharacteristicOf(pk), line = Block[trait / 5] * 5 + trait % 5;
        if (assets != nullptr && line < (int)assets->characteristics.size())
            view.characteristic = assets->characteristics[line];
        // The balls' item IDs: 1-16 as the ball's own number, then 492-499, the Sport and the Beast Ball.
        const u16 ball = pk.ball == 0 || pk.ball > 26 ? 0 : pk.ball <= 16 ? pk.ball : pk.ball <= 24 ? 475 + pk.ball : pk.ball == 25 ? 576 : 851;
        if (ball != 0)
            view.ball = Cached(s_itemNames, ball, ReadItem);
    }

    // The one switch between the game's 3D model and the icon in the new looks' disc or gem. False: the icon.
    // True once the game's page has its model inside SummaryModelArea (SummaryStyled.hpp) and nothing else
    // there; it may also answer per Pokemon.
    static bool SummaryModelInPlace(const SummaryView &)
    {
        return false;
    }

    static void PublishSummary(u32 sceneManager, std::vector<std::string> &log)
    {
        // Follow the game's ring once it reads the same RingStable times; it
        // is not seen while the game slides to the next Pokémon.
        if (s_ringCount != s_ringLastCount)
        {
            s_ringLastCount = s_ringCount;
            const int ring = s_ringPos;
            s_ringSeenCount = ring == s_ringSeen ? s_ringSeenCount + 1 : 1;
            s_ringSeen = ring;
            if (ring >= 0 && ring < Count() && s_ringSeenCount >= RingStable)
                s_summaryPos = ring;
        }
        SummaryView view;
        view.count = Count();
        view.pos = s_summaryPos;
        view.hidden = s_summaryHidden;
        view.judge = s_summaryJudge;
        view.look = SummaryLookFor(GetSettings().uiStyle, UI::Record::HostActive() && UI::Record::HostDrawsSlices());
        s_summaryEgg = false;
        Pk7 foreign;
        if (s_foreign)
        {
            const u32 param = StatusShownParam(sceneManager);
            foreign = param ? ReadPokemonParam(param) : Pk7();
            view.count = 1;
            view.pos = foreign.species != 0 ? 0 : -1;
        }
        if (view.pos >= 0 && view.pos < view.count)
        {
            view.mon = s_foreign ? MonView(foreign) : s_mons[view.pos];
            s_summaryEgg = view.mon.valid && view.mon.egg;
            u32 loader = 0;
            const int slot = s_foreign ? 0 : (s_order[view.pos] < s_party.count ? s_order[view.pos] : view.pos);
            const Pk7 &pk = s_foreign ? foreign : s_party.slots[slot].mon;
            for (int i = 0; i < 4; i++)
                if (view.mon.moves[i] != 0)
                    view.mon.moveNames[i] = LoaderName(s_moveNames, sceneManager, loader, SummaryMoveDat, view.mon.moves[i]);
            view.mon.ability = LoaderName(s_abilityNames, sceneManager, loader, SummaryAbilityDat, pk.ability);
            view.mon.nature = LoaderName(s_natureNames, sceneManager, loader, SummaryNatureDat, pk.nature);
            if (view.look != PartyLook::Current)
            {
                FillStyledSummary(view, pk);
                view.model = SummaryModelInPlace(view);
            }

            std::string text;
            std::string line = Utils::Format("party-ui: summary %d of %d: ", view.pos + 1, view.count)
                               + MonText(view.mon, text) + ", ability " + (view.mon.ability.empty() ? "?" : view.mon.ability)
                               + ", nature " + (view.mon.nature.empty() ? "?" : view.mon.nature) + ", moves";
            for (int i = 0; i < 4; i++)
                if (view.mon.moves[i] != 0)
                    line += Utils::Format(" %s %u,", view.mon.moveNames[i].empty()
                                          ? Utils::Format("#%u", view.mon.moves[i]).c_str()
                                          : view.mon.moveNames[i].c_str(), view.mon.pp[i]);
            line.pop_back();
            if (line != s_summaryLogged)
            {
                s_summaryLogged = line;
                log.push_back(line);
            }
        }
        {
            const u16 wanted[1] = { view.mon.icon };
            bool ready[1] = {};
            std::vector<std::string> ignored;
            UI::Icons::LoadAndCheck(wanted, ready, 1, ignored);
            view.mon.iconReady = ready[0];
        }
        static std::string last;
        std::string key = SummaryViewKey(view) + (view.mon.iconReady ? "i" : "");
        if (view.look != PartyLook::Current)
            key += Utils::Format("/f%u/a%d/m%d", (unsigned)UI::Design::FontEpoch(), UI::GetGameAssets() != nullptr ? 1 : 0, (int)UI::StyleD::CurrentMotion());
        if (key == last && s_drawIsSummary && !s_summaryOpening)
            return;
        last = key;
        s_viewLock.Lock();
        // Its motion: in when it opens, then from one styled drawing to the next.
        const SummaryView &old = s_drawSummary;
        const u64 now = osGetTime();
        if (s_summaryOpening || !s_drawIsSummary || old.look != view.look)
        {
            s_sumPageMs = s_sumMoveMs = s_sumMonMs = s_sumCloseMs = 0;
            s_sumPageFrom = s_sumMoveFrom = -1;
            s_sumEnterMs = s_summaryOpening ? now : 0;
            s_summaryOpening = false;
        }
        else if (view.look != PartyLook::Current)
        {
            const bool other = old.pos != view.pos || old.mon.valid != view.mon.valid || old.mon.egg != view.mon.egg || old.mon.species != view.mon.species
                            || old.mon.name != view.mon.name;
            if (other)
            {
                s_sumMonMs = now;
                s_sumPageFrom = s_sumMoveFrom = -1;
            }
            else if (old.page != view.page)
            {
                s_sumPageMs = now;
                s_sumPageFrom = old.page;
                s_sumMoveFrom = -1;
            }
            else if (old.moveCursor != view.moveCursor)
            {
                s_sumMoveMs = now;
                s_sumMoveFrom = old.moveCursor;
            }
        }
        s_drawSummary = view;
        s_drawIsSummary = true;
        s_viewVersion = s_viewVersion + 1;
        s_viewLock.Unlock();
    }

    // The styled summary's own keys and taps.
    static void StyledSummaryInput(bool tabs, bool choosing, u32 tappedKey, std::vector<std::string> &log)
    {
        const u32 real = CaptureRealPressed(), held = CaptureRealHeld();
        // B goes to the game, which closes its summary: ours leaves with it.
        if ((real & (u32)Key::B) || s_tappedB)
        {
            s_viewLock.Lock();
            s_sumCloseMs = osGetTime();
            s_viewLock.Unlock();
        }
        s_tappedB = false;
        if (!tabs)
            return;
        const u8 pageBefore = s_summaryPage, moveBefore = s_summaryMove;
        // L + R together is another key (the panel): no page turns.
        const bool both = (held & (u32)Key::L) && (held & (u32)Key::R);
        const bool left = ((real & (u32)Key::L) && !both) || (tappedKey & PartyKey::L), right = ((real & (u32)Key::R) && !both) || (tappedKey & PartyKey::R);
        const int tab = s_tapX >= 0 ? SummaryTabAt(s_drawSummary, s_tapX, s_tapY) : -1;
        if (tab >= 0) s_summaryPage = (u8)tab;
        else if (left != right) s_summaryPage = (u8)((s_summaryPage + (right ? 1 : SummaryPages - 1)) % SummaryPages);
        s_summaryMove = (u8)std::max(0, SummaryMoveAt(s_drawSummary, s_summaryMove));
        if (choosing && s_summaryPage == pageBefore)
        {
            const u32 back = (u32)Key::DPadLeft | (u32)Key::CPadLeft, on = (u32)Key::DPadRight | (u32)Key::CPadRight;
            const int move = s_tapX >= 0 ? SummaryMoveUnder(s_drawSummary, s_tapX, s_tapY) : -1;
            if (move >= 0) s_summaryMove = (u8)move;
            else if (real & (back | on)) s_summaryMove = (u8)std::max(0, SummaryMoveStep(s_drawSummary, s_summaryMove, real & on ? 1 : -1));
            // The circle pad is held back whole: its Up/Down (another Pokemon) go on to the game.
            if (real & (u32)Key::CPadUp) ButtonsPress((u32)Key::DPadUp, 3);
            if (real & (u32)Key::CPadDown) ButtonsPress((u32)Key::DPadDown, 3);
        }
        static const char *const pages[SummaryPages] = { "info", "stats", "moves" };
        if (s_summaryPage != pageBefore)
            log.push_back(std::string("party-ui: summary page ") + pages[s_summaryPage]);
        else if (s_summaryMove != moveBefore)
            log.push_back(Utils::Format("party-ui: summary move %d", s_summaryMove + 1));
    }

    // --- Per frame ---

    void PartyScreenExpect(void)
    {
        s_expectUntil = s_frames + ExpectFrames;
    }

    bool PartyScreenUsingBag(void)
    {
        return s_stage >= Stage::BagOpen;
    }

    void PartyScreenUpdate(u32 sceneManager, const std::string &scene, std::vector<std::string> &log)
    {
        s_frames++;
        const bool inParty = scene == SceneParty;
        const bool inPick = s_enabled && scene == ScenePick && UI::Record::HostActive();
        if (inPick != s_inPick)
        {
            s_inPick = inPick;
            s_pickFromDex = inPick && s_lastScene == "Zukan";
            s_pickArmed = false;
            s_pickSteps = 0;
            log.push_back(!inPick ? "party-ui: picker closed"
                          : s_pickFromDex ? "party-ui: swap picker (after a catch)" : "party-ui: picker (from " + s_lastScene + ")");
        }
        if (!scene.empty() && scene != s_lastScene)
        {
            // The summary counts as ours only when it came from the Party screen.
            if (scene == SceneStatus)
            {
                s_fromParty = s_lastScene == SceneParty;
                s_foreign = !s_fromParty;
            }
            else
            {
                s_foreign = false;
                if (scene != SceneParty && scene != SceneBag)
                    s_fromParty = false;
            }
            if (scene != SceneParty && scene != SceneStatus && scene != SceneBag)
                s_expectUntil = 0;
            // Back from the summary, the game's cursor is on the Pokémon it showed last.
            if (scene == SceneParty && s_lastScene == SceneStatus && s_summaryPos >= 0)
                s_menu.SetCursor(s_summaryPos, Count());
            s_lastScene = scene;
        }
        if (inParty)
            s_expectUntil = 0;
        const bool inStatus = scene == SceneStatus && (s_fromParty || (s_foreign && StatusShownParam(sceneManager) != 0));
        // Each summary opens on its first page. The Party page cleared these, but a summary opened
        // from the PC or the Battle Tree never comes back through it.
        static bool s_statusWas = false;
        if (inStatus && !s_statusWas)
            s_summaryHidden = s_summaryJudge = false;
        s_statusWas = inStatus;
        const bool ours = s_stage != Stage::Idle;
        const bool following = s_stage >= Stage::Follow && s_stage <= Stage::Asking;
        const bool inBag = scene == SceneBag && ours;
        const bool inTeach = scene == SceneTeach && following;
        // Another scene while following a Use (an evolution): keep the panel
        // off but let the game's own top screen show.
        const bool elsewhere = following && !scene.empty() && !inParty && !inBag && !inTeach;
        // The loading gap between our scenes (Party <-> Status / Bag / teaching).
        const bool gap = scene.empty() && (s_lastScene == SceneParty || (s_lastScene == SceneStatus && s_fromParty)
                                           || ((s_lastScene == SceneBag || following) && ours));
        // Closing in Festival Plaza, the gap back to the field outlasts B's 1.2 s: the list came back for a moment.
        s_partyLeft = scene.empty() && s_lastScene == SceneParty;
        const bool expecting = s_frames < s_expectUntil;
        const bool here = inParty || inPick || inStatus || inBag || inTeach || elsewhere || gap;
        if (!here && !expecting)
            s_yield = false;

        // On the summary's game page the game's bottom screen is the content (its move list and
        // the move order): not held off, and shown large by AutoPanel (PartySummaryGamePage).
        const bool gamePage = inStatus && s_summaryHidden;
        static PartyWaits s_waits;
        s_waits.Step(inParty && s_enabled && !s_yield && s_stage == Stage::Idle && !ActionRunning() && !(ActionProbeFlags() & WorldPartyList));
        static bool s_wasAside = false;
        if (s_waits.Aside() != s_wasAside)
        {
            s_wasAside = s_waits.Aside();
            log.push_back(s_wasAside ? "party-ui: the game's own menu is open, our page steps aside" : "party-ui: the game's list is back, and so is our page");
        }
        HoldPanel(s_enabled && !s_yield && !gamePage && !s_waits.Aside() && (here || expecting), scene != s_prevScene, log);

        // Opened from the X menu: the HD Party is up as a cover from the game's loading gap on, so
        // the game's own Party screen (green waves) never shows before it (alpha.2 clip, 29 Nov).
        const bool cover = expecting && scene.empty();
        const bool shown = s_enabled && !s_yield && (here || cover);
        if (shown && !s_shown)
        {
            UI::RequestAssets();    // the game's font, icons and move table for the drawing
            s_menu.Reset(6);
            s_note.clear();
            s_enterWanted = true;
            s_closeMs = 0;
            s_repeatKey = 0;
            s_lastCursorLogged = -1;
            s_lastPageLogged = PartyPage::List;
            s_listKey.clear();
            ReadPartyNow(sceneManager, log);
            if (s_party.screenCursor >= 0)
                s_menu.SetCursor(s_party.screenCursor, Count());
            log.push_back(Utils::Format("party-ui: shown (%s, cursor %d)", scene.empty() ? "(none)" : scene.c_str(),
                                        s_menu.Cursor() + 1));
            log.push_back(UI::ScreenBuffer::HeapLog("party shown"));
        }
        else if (!shown && s_shown)
        {
            log.push_back("party-ui: hidden");
            log.push_back(UI::ScreenBuffer::HeapLog("party hidden"));
            if (s_stage != Stage::Idle && !ActionRunning())
                s_stage = Stage::Idle;
            s_menu.EndAsk();
            s_busy.clear();
        }
        s_shown = shown;

        if (!shown)
        {
            s_wasStatus = false;
            s_showLayer = false;
            s_ringWanted = false;
            s_takesTaps = false;
            CursorHideTouch(16, false);
            SetCapture(0);
            // Hidden (L + R) while an action still ran: the job ends with it. Kept, the Party thought it owned the Bag for good.
            if (s_stage != Stage::Idle && !ActionRunning())
                s_stage = Stage::Idle;
            s_prevScene = scene;
            return;
        }

        if (s_frames - s_readAt >= ReadEvery)
            ReadPartyNow(sceneManager, log);

        // Stages: one step whenever no action runs.
        if (!ActionRunning())
        {
            if (s_stage == Stage::BagSeek && scene == SceneBag)
                Seek(sceneManager, log);
            else if (s_stage == Stage::BagMenu && scene == SceneBag)
                ChooseInMenu(sceneManager, log);
            else if (s_stage == Stage::Follow || s_stage == Stage::Asking)
                Follow(sceneManager, scene, log);
            else if (s_stage != Stage::Idle && s_stage != Stage::BagSeek && s_stage != Stage::BagMenu)
                AfterAction(sceneManager, log);
            else if ((s_stage == Stage::BagSeek || s_stage == Stage::BagMenu) && !scene.empty())
            {
                s_stage = Stage::Idle;
                s_busy.clear();
                log.push_back("party-ui: item FAILED: left the Bag (scene " + scene + ")");
            }
        }

        // Input.
        if (inStatus && !s_wasStatus)
        {
            s_summaryPage = s_summaryMove = 0;
            s_summaryOpening = true;
        }
        s_wasStatus = inStatus;
        if (inStatus)
        {
            s_ringWanted = true;
            // Styled: L/R turn our pages and, on the Moves page, Left/Right choose the move. On the
            // game's own page they are the game's again, as Up/Down always are.
            const bool styled = s_drawIsSummary && s_drawSummary.look != PartyLook::Current && !s_summaryHidden;
            const bool tabs = styled && s_drawSummary.mon.valid && !s_drawSummary.mon.egg;
            const bool choosing = tabs && s_summaryPage == SummaryMoves;
            SetCapture((u32)Key::Y | (u32)Key::X | (styled ? (u32)Key::L | (u32)Key::R : 0u)
                       | (choosing ? (u32)Key::DPadLeft | (u32)Key::DPadRight | (u32)Key::CPad : 0u));
            // Taps on the summary's prompts (X Judge, Y Game, B Back): touch-only players had no
            // way back. X and Y as below; B to the game, which closes the summary.
            s_takesTaps = !s_summaryHidden && UI::Record::HostTapsOnPicture();
            CursorHideTouch(16, s_takesTaps);
            u32 tappedKey = 0;
            {
                bool isCard = false;
                TappedTarget(isCard, 1);
                tappedKey = s_promptKey;
                s_promptKey = 0;
                if (!s_promptLog.empty()) { log.push_back(s_promptLog); s_promptLog.clear(); }
                if (tappedKey & (PartyKey::B | PartyKey::A))
                    ButtonsPress(tappedKey & (PartyKey::B | PartyKey::A), 3);
            }
            if (styled && !ActionRunning())
                StyledSummaryInput(tabs, choosing, tappedKey, log);
            if (!ActionRunning() && !styled && !s_summaryEgg && ((CaptureRealPressed() & Key::X) || (tappedKey & PartyKey::X)))
            {
                s_summaryJudge = !s_summaryJudge;
                s_summaryHidden = false;
                log.push_back(std::string("party-ui: summary page ") + (s_summaryJudge ? "judge" : "details"));
            }
            if (!ActionRunning() && ((CaptureRealPressed() & Key::Y) || (tappedKey & PartyKey::Y)))
            {
                s_summaryHidden = !s_summaryHidden;
                log.push_back(std::string("party-ui: summary ") + (s_summaryHidden ? "hidden (game page)" : "shown"));
            }
            // A goes on to the game: on the moves page it starts "change the order of moves",
            // which the HD summary covered (alpha.1 tester on Mac: "it pops open a screen I can not
            // see"). Step aside to the game's own page, as Y does; Y brings the summary back.
            // The game's page then stays up until the summary closes: it shows the new move order
            // (the game writes it to the party only on leaving, so the HD summary would show the
            // old order). The next B goes back to the HD Party with the order updated.
            if (!ActionRunning() && !s_summaryHidden && ((CaptureRealPressed() & Key::A) || (styled && (tappedKey & PartyKey::A))))
            {
                s_summaryHidden = true;
                log.push_back("party-ui: summary hidden (A: the game's page, e.g. move order)");
            }
            PublishSummary(sceneManager, log);
            s_showLayer = !s_summaryHidden;
        }
        else if (inPick)
        {
            s_ringWanted = false;
            PickInput(sceneManager, log);
            NoteClose();
            PublishParty();
            s_showLayer = true;
        }
        else
        {
            s_ringWanted = false;
            s_summaryHidden = false;
            s_summaryJudge = false;
            s_summaryLogged.clear();
            const bool owning = !ActionRunning()
                                && ((inParty && s_stage == Stage::Idle && (ActionProbeFlags() & WorldPartyList))
                                    || s_stage == Stage::Asking);
            // Every page: a player without buttons was stuck in the item list and in the game's questions.
            s_takesTaps = owning && UI::Record::HostTapsOnPicture();
            CursorHideTouch(16, ((inParty && !s_waits.Aside()) || s_stage == Stage::Asking) && UI::Record::HostTapsOnPicture());
            {
                // A result ("Moved Pikachu") stands where the button hints are: it goes after four seconds or
                // with the next press, or nobody without buttons could close the list.
                static std::string s_noteWas;
                static u64 s_noteMs = 0;
                const u64 now = osGetTime();
                if (s_note != s_noteWas) { s_noteWas = s_note; s_noteMs = now; }
                else if (!s_note.empty() && owning && now - s_noteMs > 4000) s_note.clear();
            }
            if (owning)
            {
                SetCapture(s_menu.Keys() | (u32)Key::CPad);
                const PartyPage before = s_menu.Page();
                HandleInput(sceneManager, log);
                if (before == PartyPage::List && s_menu.Page() == PartyPage::List) NoteClose();
                s_tappedB = false;
                SetCapture(s_menu.Keys() | (u32)Key::CPad);
            }
            else if (s_waits.Keeps())
                SetCapture(s_menu.Keys() | (u32)Key::CPad);
            else if (!ActionRunning() && (s_stage == Stage::Idle || elsewhere))
                SetCapture(0);
            // Following the game in its Bag: the move-learning page (BattleScreen.cpp) took the capture and let it go, and an
            // evolution let it go too. An A meant for the messages then opened the item in the hidden Bag again.
            else if (!ActionRunning() && inBag)
                SetCapture(s_menu.Keys() | (u32)Key::CPad);
            PublishParty();
            s_showLayer = !elsewhere && !s_waits.Aside();
        }
        s_prevScene = scene;
    }

    bool PartyScreenCommand(const std::string &args, std::vector<std::string> &log)
    {
        if (args == "on" || args == "off")
        {
            s_enabled = args == "on";
            log.push_back(PartyScreenStatus());
        }
        else if (args == "status")
            log.push_back(PartyScreenStatus());
        else
            return false;
        return true;
    }

    bool PartySummaryGamePage(void) { return s_summaryHidden; }

    std::string PartyScreenStatus(void)
    {
        static const char *const stages[] = { "idle", "summary", "swap", "take", "bag-open", "bag-seek", "bag-row",
                                              "bag-menu", "follow", "follow-act", "asking", "bag-back" };
        static const char *const pages[] = { "list", "menu", "swap", "items", "ask" };
        return Utils::Format("party-ui: %s, %s, page %s, cursor %d, stage %s%s%s; buffer %s, ", s_enabled ? "on" : "off",
                             s_shown ? "shown" : "hidden", pages[(int)s_menu.Page()], s_menu.Cursor() + 1,
                             stages[(int)s_stage], s_yield ? ", panel on by hand" : "",
                             s_captureKeys ? ", input captured" : "",
                             UI::ScreenBuffer::Holder() == Owner ? "held" : "not held") + UI::ScreenBuffer::HeapStatus()
               + (s_lookWhy[0] != 0 ? std::string("; Current look: ") + s_lookWhy : std::string());
    }
}
