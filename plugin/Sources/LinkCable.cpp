#include "LinkCable.hpp"

#include <3ds.h>
#include <CTRPluginFramework.hpp>
#include <cstring>

#include "Buttons.hpp"
#include "Cursor.hpp"
#include "Lang.hpp"
#include "LinkCableIcon.hpp"
#include "Panel.hpp"
#include "Scene.hpp"
#include "Screens/GameMessageStyled.hpp"
#include "Screens/LinkTimes.hpp"
#include "Screens/PlazaStyled.hpp"
#include "Screens/PromptTaps.hpp"
#include "Screens/SubScreens.hpp"
#include "UI/Device.hpp"
#include "UI/Layer.hpp"
#include "UI/Record.hpp"
#include "UI/SplitLayer.hpp"
#include "UI/Theme.hpp"

// Stars Deluxe: the Link Cable (owner, 11 Dec). Ultra Sun
// v1.2 addresses, found in the code (see the notes at each one). The game does all the work:
// its Bag, its "use on a Pokémon" check, its evolution scene. The plugin only answers "which
// evolution?" for the cable, keeps the cable in the Bag afterwards, and gives the unused item
// slot its data, text, pocket, icon and a place in the Poké Mart.

namespace OneScreen
{
    using namespace CTRPluginFramework;
    namespace T = UI::Theme;

    namespace
    {
        const u16 Link = LinkCableItem;

        // --- Item data ---
        // Each item's 36-byte record is read from the item GARC when the game needs it, by two
        // loaders that end with the item ID stored at +0x24 of the record object:
        //   0x377970(obj, id, ...) (one caller, the item manager) and 0x377A0C(obj, id, ...).
        // The cable's record is the Fire Stone's (82): field use 06, "evolves a Pokémon" 08,
        // with its own price (stored / 10: 200 = 2,000).
        const u32 LoadA = 0x377970, LoadB = 0x377A0C;
        const u8 Record[36] = { 0xC8, 0x00, 0x00, 0x00, 0x00, 0x00, 0x1E, 0x00, 0x1F, 0x00, 0x06, 0x00,
                                0x01, 0x02, 0x00, 0x47, 0x00, 0x08, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
                                0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00 };
        // The Bag pocket of every item, 4 bits each (even IDs in the high half), from
        // 0x377BA8 (param 11): a table at *(0x671080). The cable takes the Fire Stone's.
        const u32 PocketTable = 0x671080;
        const u16 FireStone = 82;

        // --- Text ---
        // u16 GetString(MsgData*, line, StrBuf*) (docs/RE2-text.md). The item files (39
        // descriptions, 40 names, 41 plurals, 42 names with a plural tag) have 960 lines. MsgData
        // +0x0C dat ID (0 for one made from memory), +0x14 header (+2 line count). StrBuf +0x04
        // buffer, +0x08 capacity, +0x0A length. Slot 120's lines are "???" (42: "???" and its
        // tag) and "-\n-\n-" (the description).
        const u32 GetString = 0x35F5D4;
        const u32 LangByte = 0x671A10;   // the game's language, 2 = English

        // --- Evolution ---
        // ItemEvolution(manager, mon, ctx, item, u32* outIndex) 0x4ADAE8: the species `mon`
        // becomes with `item`, or its own species. Every "use on a Pokémon" check goes through
        // it (the Bag's ABLE / NOT ABLE and the use itself). The entry index it writes picks the
        // form (Alolan Graveler's entry gives Alolan Golem, Pumpkaboo's keeps its size).
        const u32 ItemEvolution = 0x4ADAE8;
        typedef u32 (*MonFn)(u32);
        const MonFn MonSpecies = (MonFn)0x4B11E8;
        const MonFn MonForm = (MonFn)0x4AFB14;
        const MonFn MonHeld = (MonFn)0x4B09FC;
        // The evolution table of (species, form), then per entry index (the game's own calls).
        const auto EvoLoad = (void (*)(u32, u32))0x31E56C;
        const auto EvoCount = (u32 (*)(void))0x31E834;
        const MonFn EvoMethod = (MonFn)0x31EAE8;
        const MonFn EvoArg = (MonFn)0x31E174;
        const MonFn EvoSpecies = (MonFn)0x31E0B4;
        // Trade methods: 5 trade, 6 trade holding an item (arg), 7 trade for a species
        // (Karrablast / Shelmet). 28 is Inkay's level-up (main.cpp lets it evolve at 30 normally;
        // the cable evolves it at any level).
        const u16 Kadabra = 64, Clamperl = 366, Huntail = 367, Gorebyss = 368;
        const u16 DeepSeaTooth = 226, DeepSeaScale = 227;

        // --- Kept, not used up ---
        // MyItem::Sub(myItem, item, count) 0x459FB4 takes an item out of the Bag. The use step
        // below arms a one-shot "keep" for the cable just before the game evolves the Pokémon;
        // selling or tossing the cable takes it out as normal.
        const u32 BagSub = 0x459FB4;
        // The party list's item step (vtable 0x647F34): state +8; 4 = "evolve with the item":
        // it asks ItemEvolution and starts the evolution scene in the same call. The use data at
        // *(this+0xA0): +0x4C item, +0x54 party slot; party = *(*(arg+0x24)+0xC).
        const u32 UseStep = 0x2DE66C;
        // gfl2::ro::RoManager::StartModule (static.crs export): a CRO is linked and about to run.
        const u32 StartModule = 0x34DED8;
        // Item icon numbers, u32 per item at (item - 1) * 4.
        const u32 ItemIconTable = 0x5BE8C0, UnknownIcon = 0x300, CableIcon = 0x12F;
        const auto PartyMember = (u32 (*)(u32, u32))0x32784C;

        Hook s_loadA, s_loadB, s_text, s_evo, s_sub, s_step, s_start;
        bool s_ready = false;
        volatile u64 s_keepUntil = 0;
        constexpr u64 KeepWindowMs = 15 * 60 * 1000;
        volatile u32 s_records = 0, s_texts = 0, s_evolves = 0, s_kept = 0, s_steps = 0;
        volatile u32 s_lastSpecies = 0, s_lastTarget = 0;

        // Clamperl without a Deep Sea Tooth or Scale: the player picks.
        volatile bool s_askWanted = false;   // game thread: the use step waits for a choice
        volatile u32 s_choice = 0;           // plugin thread: Huntail, Gorebyss or ChoiceBack, 0 = none yet
        constexpr u32 ChoiceBack = 1;        // B: Clamperl stays as it is
        volatile u64 s_askSeen = 0;          // the use step's last wait (ms)
        int s_cursor = 0;
        bool s_asking = false;

        u64 NowMs(void) { return osGetTime(); }

        // --- Item data ---

        void FixRecord(u32 obj, u32 id)
        {
            if ((id & 0xFFFF) != Link || obj == 0)
                return;
            std::memcpy((void *)obj, Record, sizeof(Record));
            s_records++;
        }

        u32 LoadAHook(u32 obj, u32 id, u32 a, u32 b)
        {
            const u32 r = HookContext::GetCurrent().OriginalFunction<u32>(obj, id, a, b);
            FixRecord(obj, id);
            return r;
        }

        u32 LoadBHook(u32 obj, u32 id, u32 a, u32 b)
        {
            const u32 r = HookContext::GetCurrent().OriginalFunction<u32>(obj, id, a, b);
            FixRecord(obj, id);
            return r;
        }

        // --- Text ---

        size_t ToUtf16(const std::string &s, u16 *out, size_t cap)
        {
            size_t n = 0;
            for (size_t i = 0; i < s.size() && n + 1 < cap;)
            {
                const u8 c = (u8)s[i];
                u32 cp = c;
                int extra = 0;
                if (c >= 0xF0) { cp = c & 0x07; extra = 3; }
                else if (c >= 0xE0) { cp = c & 0x0F; extra = 2; }
                else if (c >= 0xC0) { cp = c & 0x1F; extra = 1; }
                i++;
                for (int k = 0; k < extra && i < s.size(); k++, i++)
                    cp = (cp << 6) | ((u8)s[i] & 0x3F);
                out[n++] = cp > 0xFFFF ? 0xFFFD : (u16)cp;
            }
            return n;
        }

        void SetStrBuf(u32 buf, const u16 *text, size_t n)
        {
            u16 *dst = *(u16 **)(buf + 4);
            const u16 cap = *(u16 *)(buf + 8);
            if (dst == nullptr || cap == 0)
                return;
            if (n >= cap)
                n = cap - 1;
            std::memcpy(dst, text, n * 2);
            dst[n] = 0;
            *(u16 *)(buf + 0x0A) = (u16)n;
        }

        bool IsQuestionMarks(const u16 *s)
        {
            for (int i = 0; i < 3; i++)
                if (s[i] != '?' && s[i] != 0xFF1F)
                    return false;
            return true;
        }

        u32 TextHook(u32 msg, u32 line, u32 buf)
        {
            const u32 extra = HookContext::GetCurrent().OriginalFunction<u32>(msg, line, buf);
            if (line != Link || msg == 0 || buf == 0)
                return extra;
            const u32 header = *(u32 *)(msg + 0x14);
            const u16 *now = *(u16 **)(buf + 4);
            if (header == 0 || *(u16 *)(header + 2) != 960 || now == nullptr || *(u16 *)(buf + 8) < 8)
                return extra;
            const u16 dat = *(u16 *)(msg + 0x0C);
            u16 text[200];
            size_t n = 0;
            if (now[0] == '-')
                n = ToUtf16(LinkCableDescription(), text, 200);
            else if (IsQuestionMarks(now))
            {
                if (now[3] == 0x0010)
                {
                    // The WordSet name: the name, then the slot's plural tag. In English the tag
                    // and "s" as the Fire Stone has them ("2 Link Cables").
                    n = ToUtf16(LinkCableName(), text, 160);
                    if (*(volatile u8 *)LangByte == 2)
                    {
                        const u16 tag[6] = { 0x0010, 3, 0x1101, 0x00FE, 0x0100, 's' };
                        for (u16 t : tag) text[n++] = t;
                    }
                    else
                        for (int i = 3; i < 3 + 2 + now[4] && i < 40 && n < 199; i++)
                            text[n++] = now[i];
                }
                else if (dat == 41)
                    n = ToUtf16(TR("linkcable.plural", "Link Cables", "Item name, plural (\"2 Link Cables\"). Max 16"), text, 200);
                else
                    n = ToUtf16(LinkCableName(), text, 200);
            }
            else
                return extra;
            SetStrBuf(buf, text, n);
            s_texts++;
            return extra;
        }

        // --- Evolution ---

        u32 EvoHook(u32 manager, u32 mon, u32 ctx, u32 item, u32 *outIndex)
        {
            if ((item & 0xFFFF) != Link)
                return HookContext::GetCurrent().OriginalFunction<u32>(manager, mon, ctx, item, outIndex);
            const u32 species = MonSpecies(mon) & 0xFFFF;
            const u32 form = MonForm(mon) & 0xFF;
            const u32 held = MonHeld(mon) & 0xFFFF;
            // The game's own check first: an Everstone holds it back (a trade evolves Kadabra
            // anyway). The situation's +4 byte is only read for method 42, not for item use
            // (method 8), so it is no gate here.
            (void)ctx;
            const u32 vtable = *(u32 *)manager;
            const u32 everstone = ((u32 (*)(u32, u32)) * (u32 *)(vtable + 8))(manager, held);
            if (everstone != 0 && species != Kadabra)
                return species;
            EvoLoad(species, form);
            const u32 count = EvoCount();
            int first = -1, byHeld = -1, byChoice = -1;
            for (u32 i = 0; i < count; i++)
            {
                const u32 method = EvoMethod(i & 0xFF) & 0xFF;
                if (method != 5 && method != 6 && method != 7 && method != 28)
                    continue;
                if (first < 0) first = (int)i;
                if (method == 6 && (EvoArg(i & 0xFF) & 0xFFFF) == held && held != 0) byHeld = (int)i;
                if (s_choice != 0 && (EvoSpecies(i & 0xFF) & 0xFFFF) == s_choice) byChoice = (int)i;
            }
            const int pick = byHeld >= 0 ? byHeld : byChoice >= 0 ? byChoice : first;
            if (pick < 0)
                return species;
            if (outIndex != nullptr)
                *outIndex = (u32)pick;
            s_evolves++;
            s_lastSpecies = species;
            s_lastTarget = EvoSpecies((u32)pick & 0xFF) & 0xFFFF;
            return s_lastTarget;
        }

        // --- Kept, not used up ---

        u32 SubHook(u32 bag, u32 item, u32 count)
        {
            // Armed once per real use (the use step below). The Bag only takes the item when it
            // comes back after the evolution scene and any move prompt, which can take minutes,
            // so the window is long; one Sub of a single cable disarms it, so tossing or
            // selling it afterwards still works.
            if ((item & 0xFFFF) == Link && (count & 0xFFFF) == 1 && s_keepUntil != 0 && NowMs() < s_keepUntil)
            {
                s_keepUntil = 0;
                s_kept++;
                return 1;
            }
            return HookContext::GetCurrent().OriginalFunction<u32>(bag, item, count);
        }

        bool ClamperlNeedsChoice(u32 arg, u32 use)
        {
            const u32 holder = *(u32 *)(arg + 0x24);
            const u32 party = holder ? *(u32 *)(holder + 0x0C) : 0;
            const u32 mon = party ? PartyMember(party, *(u16 *)(use + 0x54)) : 0;
            if (mon == 0 || (MonSpecies(mon) & 0xFFFF) != Clamperl)
                return false;
            const u32 held = MonHeld(mon) & 0xFFFF;
            return held != DeepSeaTooth && held != DeepSeaScale;
        }

        // Back from the question: the step opens the Bag again as at its start (state 0), with the use data as they were then.
        // +0x3A says what the Bag comes back from; 2, an evolution (an earlier one leaves it there), and the Bag takes the
        // item (Bag.cro +0x1306C). +0x4C to +0x57 is the last choice: item, its row, how it ended, party slot.
        void BackToBag(u8 *step, u8 *use)
        {
            use[0x3A] = 0;
            std::memset(use + 0x4C, 0, 12);
            std::memset(step + 8, 0, 4);
        }

        volatile bool s_backedOut = false;      // for the Bag's message: LinkCableBackedOut

        u32 StepHook(u32 self, u32 arg)
        {
            const u32 state = *(u32 *)(self + 8);
            const u32 use = *(u32 *)(self + 0xA0);
            const bool cable = state == 4 && use != 0 && *(u16 *)(use + 0x4C) == Link;
            if (cable)
            {
                s_steps++;
                if (s_choice == ChoiceBack)
                {
                    s_choice = 0;
                    s_askWanted = false;
                    if (ClamperlNeedsChoice(arg, use))
                    {
                        BackToBag((u8 *)self, (u8 *)use);
                        s_backedOut = true;
                        return 0;
                    }
                }
                if (s_choice == 0 && ClamperlNeedsChoice(arg, use))
                {
                    // Wait here (the game keeps running) until the player picks.
                    s_askSeen = NowMs();
                    s_askWanted = true;
                    return 0;
                }
                s_askWanted = false;
                s_keepUntil = NowMs() + KeepWindowMs;
            }
            const u32 r = HookContext::GetCurrent().OriginalFunction<u32>(self, arg);
            if (cable)
                s_choice = 0;
            return r;
        }

        bool Install(Hook &hook, u32 address, u32 callback, const char *name, std::string &report)
        {
            hook.InitializeForMitm(address, callback);
            const HookResult r = hook.Enable();
            if (r != HookResult::Success)
            {
                report += Utils::Format(" %s:fail %d", name, (int)r);
                return false;
            }
            return true;
        }

        // --- Bag pocket ---

        bool s_pocketDone = false;

        void PatchPocket(std::string &log)
        {
            u32 table = 0;
            if (s_pocketDone || !Process::Read32(PocketTable, table) || table == 0)
                return;
            u8 fire = 0, slot = 0;
            if (!Process::Read8(table + FireStone / 2, fire) || !Process::Read8(table + Link / 2, slot))
                return;
            const u8 pocket = (FireStone & 1) ? (fire & 0x0F) : (fire >> 4);
            const u8 want = (Link & 1) ? (u8)((slot & 0xF0) | pocket) : (u8)((slot & 0x0F) | (pocket << 4));
            if (want != slot)
                Process::Write8(table + Link / 2, want);
            s_pocketDone = true;
            log = Utils::Format("link cable: pocket %u (table %08lX)", pocket, (unsigned long)table);
        }

        // --- Poké Mart ---
        // Shop.cro: the Poké Mart counter's 8 lists (one per number of trials passed) are u16
        // item lists in its read-only data, reached through a pointer table in its data segment
        // (file +0x9A1C..+0x9A38 = data segment +0x08..+0x24); their lengths are bytes at
        // read-only data +0x2DD (9, 12, 14, 16, 18, 20, 21, 22). Each list is copied into the
        // plugin's memory with the cable at the end, its pointer moved there, its length + 1.
        const int MartLists = 8;
        const u32 MartListAt[MartLists] = { 0xBC, 0xCE, 0xE6, 0x102, 0x122, 0x146, 0x16E, 0x198 };
        const u8 MartCount[MartLists] = { 9, 12, 14, 16, 18, 20, 21, 22 };
        const u32 MartCounts = 0x2DD, MartPointers = 0x08;
        u16 s_martLists[MartLists][24];
        u32 s_martModule = 0;
        u32 s_martTick = 0;
        std::string s_martState = "not seen yet";

        u32 Word(u32 a) { u32 v = 0; Process::Read32(a, v); return v; }

        // A loaded CRO's segments: table at header +0xC8 (count +0xCC), entries of
        // {offset, size, type}; the loader makes offsets absolute (a small one is relative).
        bool Segment(u32 module, u32 type, u32 &at, u32 &size)
        {
            const u32 table = Word(module + 0xC8), count = Word(module + 0xCC);
            if (table == 0 || count == 0 || count > 8)
                return false;
            const u32 base = table < 0x100000 ? module + table : table;
            for (u32 i = 0; i < count; i++)
                if (Word(base + i * 12 + 8) == type)
                {
                    at = Word(base + i * 12);
                    size = Word(base + i * 12 + 4);
                    if (at < 0x100000) at += module;
                    return size != 0;
                }
            return false;
        }

        u32 FindModule(u32 start, const char *name)
        {
            for (int dir = 0; dir < 2; dir++)
            {
                u32 m = start;
                for (int i = 0; i < 48 && m != 0; i++)
                {
                    if (CroModuleName(m) == name)
                        return m;
                    const u32 next = Word(m + (dir == 0 ? 0x88 : 0x8C));
                    if (next == start)
                        break;
                    m = next;
                }
            }
            return 0;
        }

        // Result of the last Mart patch attempt, turned into text on the plugin thread.
        enum MartResult : int { MartNone, MartDone, MartNoSegments, MartListDiffers, MartFirstDiffers, MartWriteFailed };
        volatile int s_martResult = MartNone, s_martSeen = MartNone, s_martBadList = -1;
        volatile u32 s_martBadPointer = 0, s_martBadCount = 0, s_martData = 0, s_martStarts = 0;

        // Adds the cable to the 8 counter lists of one loaded Shop.cro. No allocations: the
        // StartModule hook runs it on the game thread.
        void PatchMartModule(u32 shop)
        {
            u32 ro = 0, roSize = 0, data = 0, dataSize = 0;
            if (!Segment(shop, 1, ro, roSize) || !Segment(shop, 2, data, dataSize) || roSize < 0x2E8 || dataSize < 0x28)
            {
                s_martResult = MartNoSegments;
                return;
            }
            if (Word(data + MartPointers) == (u32)&s_martLists[0][0])
                return;   // done for this load
            if (s_martData == data && s_martResult != MartDone)
                return;   // checked this load and left it alone
            s_martModule = shop;
            s_martData = data;
            for (int k = 0; k < MartLists; k++)
            {
                u8 count = 0;
                Process::Read8(ro + MartCounts + k, count);
                if (Word(data + MartPointers + k * 4) != ro + MartListAt[k] || count != MartCount[k])
                {
                    s_martBadList = k;
                    s_martBadPointer = Word(data + MartPointers + k * 4);
                    s_martBadCount = count;
                    s_martResult = MartListDiffers;
                    return;
                }
            }
            u16 first = 0;
            Process::Read16(ro + MartListAt[0], first);
            if (first != 4)   // Poké Ball
            {
                s_martResult = MartFirstDiffers;
                return;
            }
            for (int k = 0; k < MartLists; k++)
            {
                for (int i = 0; i < MartCount[k]; i++)
                    Process::Read16(ro + MartListAt[k] + i * 2, s_martLists[k][i]);
                s_martLists[k][MartCount[k]] = Link;
            }
            // The lists first: once a pointer is ours, the original count reads a prefix of our
            // copy, which is safe. Raising a count while its pointer is still the original would
            // make the game read one entry past the end of the original list.
            bool ok = true;
            for (int k = 0; ok && k < MartLists; k++)
                ok &= Process::Write32(data + MartPointers + k * 4, (u32)&s_martLists[k][0]);
            // The lengths: three aligned words cover +0x2DD..+0x2E4.
            const u32 w0 = (ro + MartCounts) & ~3u;
            u8 bytes[12];
            for (int i = 0; i < 3; i++)
            {
                const u32 v = Word(w0 + i * 4);
                std::memcpy(bytes + i * 4, &v, 4);
            }
            for (int k = 0; k < MartLists; k++)
                bytes[(ro + MartCounts - w0) + k] = MartCount[k] + 1;
            for (int i = 0; ok && i < 3; i++)
            {
                u32 v;
                std::memcpy(&v, bytes + i * 4, 4);
                ok &= Process::Patch(w0 + i * 4, v);
            }
            s_martResult = ok ? MartDone : MartWriteFailed;
        }

        // A CRO header whose name is "Shop" (name pointer at +0x84), read without allocating.
        bool IsShopModule(u32 module)
        {
            const u32 name = module ? Word(module + 0x84) : 0;
            if (name == 0)
                return false;
            char c[5] = {};
            for (int i = 0; i < 5; i++)
                Process::Read8(name + i, *(u8 *)&c[i]);
            return c[0] == 'S' && c[1] == 'h' && c[2] == 'o' && c[3] == 'p' && c[4] == 0;
        }

        // gfl2::ro::RoManager::StartModule(this, nn::ro::Module*, bool): a CRO is linked and about to
        // run. The counter builds its list as soon as the Shop starts, before the plugin thread's
        // next look, so Shop.cro is patched here.
        u32 StartModuleHook(u32 self, u32 module, u32 flag)
        {
            const u32 r = HookContext::GetCurrent().OriginalFunction<u32>(self, module, flag);
            s_martStarts++;
            if (IsShopModule(module))
                PatchMartModule(module);
            return r;
        }

        // Plugin thread, every 20 frames: the fallback (and the log line).
        void PatchMart(u32 sceneManager, std::string &log)
        {
            if (++s_martTick % 20 != 0)
                return;
            if (s_martResult != s_martSeen)
            {
                s_martSeen = s_martResult;
                switch ((int)s_martResult)
                {
                    case MartDone: s_martState = Utils::Format("cable added to the 8 counter lists (Shop.cro %08lX)", (unsigned long)s_martModule); break;
                    case MartNoSegments: s_martState = "Shop.cro segments not found, left alone"; break;
                    case MartListDiffers: s_martState = Utils::Format("list %d differs (%08lX, %lu), left alone", (int)s_martBadList, (unsigned long)s_martBadPointer, (unsigned long)s_martBadCount); break;
                    case MartFirstDiffers: s_martState = "first list differs, left alone"; break;
                    case MartWriteFailed: s_martState = "a write failed (may be partial)"; break;
                    default: break;
                }
                log = "link cable: Mart " + s_martState;
            }
            const u32 manager = Word(sceneManager), scene = manager ? Word(manager) : 0;
            const u32 vtable = scene ? Word(scene) : 0;
            const u32 here = vtable ? CroModuleOf(vtable) : 0;
            const u32 shop = here ? FindModule(here, "Shop") : 0;
            if (shop != 0)
                PatchMartModule(shop);
        }

        // --- The Clamperl choice ---

        UI::Layer s_layer;
        constexpr UI::Rect Card = { 100, 70, 200, 100 };
        // Alola Edge / Honeycomb: the styled questions' window (Screens/GameMessageStyled.cpp). It takes taps where they land on
        // the picture.
        Mutex s_styleLock;
        UI::SplitLayer s_styled;
        LinkTimes s_times;                          // these three under s_styleLock
        std::vector<UI::Rect> s_plates;
        std::vector<T::PromptHit> s_hits;
        volatile bool s_takesTaps = false;
        constexpr u32 TouchOwner = 1u << 22;        // CursorHideTouch (the link trade box has 1 << 21)

        // Every frame. What a finger lifted from: answer 0 or 1, 2 for the A hint, 3 for B, else -1.
        int AskTaps(bool up)
        {
            static TapGuard s_guard;
            static bool s_touchWas = false;
            static int s_down = -1;
            s_styleLock.Lock();
            LinkTimes::Shown shown;
            shown.page = up ? 1 : 0;
            shown.window = up;
            shown.choice = up ? s_cursor : -1;
            s_times.See(shown, (u32)osGetTime());
            if (!up) { s_plates.clear(); s_hits.clear(); }
            const std::vector<UI::Rect> plates = s_plates;
            const std::vector<T::PromptHit> hits = s_hits;
            s_styleLock.Unlock();
            const bool takes = !plates.empty() && Screens::PlazaIsStyled() && GetPanelMode() == PanelMode::Off && UI::Record::HostTapsOnPicture();
            if (takes || s_takesTaps) CursorHideTouch(TouchOwner, takes);
            s_takesTaps = takes;
            u32 tx = 0, ty = 0;
            const bool touching = CaptureRealTouch(tx, ty), began = touching && !s_touchWas, ended = !touching && s_touchWas;
            s_touchWas = touching;
            if (!takes) { s_guard.Forget(); s_down = -1; return -1; }
            if (s_guard.Settled(1, (u32)osGetTime()) && began)
            {
                float x = 0.f, y = 0.f;
                TouchToLayer(tx, ty, x, y);
                T::Button b;
                s_down = !T::HitPrompt(hits, (s32)x, (s32)y, b) ? -1 : b == T::Button::B ? 3 : 2;
                for (int i = 0; i < (int)plates.size(); i++)
                    if (x >= plates[i].x && x < plates[i].Right() && y >= plates[i].y && y < plates[i].Bottom()) s_down = i;
            }
            const int out = ended ? s_down : -1;
            if (ended) s_down = -1;
            return out;
        }
        void HideCard(void)
        {
            s_layer.Hide();
            s_styled.Hide();
            AskTaps(false);
        }

        const u32 KeyLeft = KEY_DLEFT | KEY_CPAD_LEFT, KeyRight = KEY_DRIGHT | KEY_CPAD_RIGHT;

        void AskFrame(std::string &log)
        {
            const u32 aKeys = KeysOfA(GameLIsA());
            const bool want = s_askWanted && s_choice == 0 && NowMs() - s_askSeen < 1000;
            if (want && !s_asking)
            {
                s_asking = true;
                s_cursor = 0;
                InputCaptureBegin(aKeys | KEY_B | KEY_X | KEY_Y | KEY_DUP | KEY_DDOWN | KeyLeft | KeyRight | KEY_START | KEY_SELECT,
                                  true, true);
                log = "link cable: Clamperl choice up";
            }
            else if (!want && s_asking)
            {
                s_asking = false;
                HideCard();
                InputCaptureEnd();
                return;
            }
            if (!s_asking)
                return;
            u32 pressed = CaptureRealPressed();
            // Not the A that used the cable, pressed again: it evolved Clamperl into Huntail before the question was drawn.
            static KeyGuard s_keyGuard;
            const bool settled = s_keyGuard.Settled(1, ((pressed | CaptureRealHeld()) & aKeys) != 0, (u32)osGetTime());
            pressed = settled && (pressed & aKeys) ? pressed | KEY_A : pressed & ~(u32)KEY_A;
            const int tapped = AskTaps(true);
            if (tapped >= 0) pressed = tapped == 3 ? KEY_B : KEY_A;
            if (tapped == 0 || tapped == 1) s_cursor = tapped;
            if (pressed & (KeyLeft | KEY_DUP)) s_cursor = 0;
            if (pressed & (KeyRight | KEY_DDOWN)) s_cursor = 1;
            if (pressed & (KEY_A | KEY_B))
            {
                const bool back = (pressed & KEY_B) != 0;
                s_choice = back ? ChoiceBack : s_cursor == 0 ? Huntail : Gorebyss;
                s_askWanted = false;
                s_asking = false;
                HideCard();
                InputCaptureEnd();
                log = Utils::Format("link cable: Clamperl -> %s", back ? "itself (B)" : s_cursor == 0 ? "Huntail" : "Gorebyss");
            }
        }
    }

    bool LinkCableBackedOut(void)
    {
        const bool was = s_backedOut;
        s_backedOut = false;
        return was;
    }

    std::string LinkCableName(void)
    {
        return TR("linkcable.name", "Link Cable", "Item name. Max 16");
    }

    std::string LinkCableDescription(void)
    {
        return TR("linkcable.description",
                  "A cable that links game systems. Pokémon that\nevolve when traded evolve when it is used on\nthem. It never wears out.",
                  "Item description in the Bag and the Poké Mart. Three lines, about 48 characters each, split with \\n");
    }

    const UI::Image &LinkCableImage(void)
    {
        static UI::Image s_image;
        if (s_image.Empty())
        {
            s_image.w = LinkCableIconW;
            s_image.h = LinkCableIconH;
            s_image.rgba.assign(LinkCableIcon, LinkCableIcon + sizeof(LinkCableIcon));
        }
        return s_image;
    }

    bool StartLinkCable(std::string &report)
    {
        const u32 expect[][2] = { { LoadA, 0xE92D4070 }, { LoadB, 0xE92D4FF0 }, { GetString, 0xE92D4FF8 },
                                  { ItemEvolution, 0xE92D5FFF }, { BagSub, 0xE92D40F8 }, { UseStep, 0xE92D4FF0 },
                                  { StartModule, 0xE92D41F0 } };
        for (const auto &e : expect)
        {
            u32 w = 0;
            if (!Process::Read32(e[0], w) || w != e[1])
            {
                report = Utils::Format("link cable: off (%08lX reads %08lX)", (unsigned long)e[0], (unsigned long)w);
                return false;
            }
        }
        report = "link cable:";
        bool ok = Install(s_loadA, LoadA, (u32)LoadAHook, "loadA", report);
        ok &= Install(s_loadB, LoadB, (u32)LoadBHook, "loadB", report);
        ok &= Install(s_text, GetString, (u32)TextHook, "text", report);
        ok &= Install(s_evo, ItemEvolution, (u32)EvoHook, "evo", report);
        ok &= Install(s_sub, BagSub, (u32)SubHook, "sub", report);
        ok &= Install(s_step, UseStep, (u32)StepHook, "step", report);
        ok &= Install(s_start, StartModule, (u32)StartModuleHook, "start", report);
        // The game's own screens (the Mart, the native Bag, battle) take item icons from a table
        // of icon numbers; item 120 has the "?" icon (0x300). It borrows the Electirizer's (a gadget
        // with a plug cord); the plugin's HD screens draw the cable's own icon.
        u32 icon = 0;
        const u32 iconAt = ItemIconTable + (Link - 1) * 4;
        if (Process::Read32(iconAt, icon) && icon == UnknownIcon)
            Process::Patch(iconAt, CableIcon);
        s_ready = ok;
        report += Utils::Format(" item %u, hooks %s", Link, ok ? "in" : "PARTLY in");
        return ok;
    }

    bool LinkCableTakesTaps(void) { return s_takesTaps; }
    bool LinkCableAsking(void) { return s_asking; }

    std::string LinkCableFrame(unsigned sceneManager)
    {
        std::string log;
        if (!s_ready)
            return log;
        // "Keep the next cable" is armed when one is used. A soft reset in the evolution left it
        // armed for the rest of its 15 minutes, and the next cable sold or tossed stayed in the Bag.
        if (s_keepUntil != 0 && SceneModule(sceneManager) == "TitleMenu")
            s_keepUntil = 0;
        PatchPocket(log);
        if (log.empty())
            PatchMart(sceneManager, log);
        if (log.empty())
            AskFrame(log);
        else
        {
            std::string more;
            AskFrame(more);
            if (!more.empty()) log += "\n" + more;
        }
        return log;
    }

    bool LinkCableOnScreen(const Screen &screen)
    {
        if (!screen.IsTop || !s_asking)
            return false;
        const std::string title = TR("linkcable.clamperl", "What will Clamperl become?", "Clamperl choice card title. Max 32");
        const std::string a = TR("linkcable.huntail", "Huntail", "Pokémon name on the choice button");
        const std::string b = TR("linkcable.gorebyss", "Gorebyss", "Pokémon name on the choice button");
        if (!UI::Record::HostActive())
        {
            screen.DrawRect(Card.x, Card.y, Card.w, Card.h, Color(14, 27, 46));
            screen.DrawSysfont(title, Card.x + 10, Card.y + 12, Color::White);
            screen.DrawSysfont((s_cursor == 0 ? "> " : "  ") + a, Card.x + 14, Card.y + 50, s_cursor == 0 ? Color::Yellow : Color::White);
            screen.DrawSysfont((s_cursor == 1 ? "> " : "  ") + b, Card.x + 104, Card.y + 50, s_cursor == 1 ? Color::Yellow : Color::White);
            return true;
        }
        const UI::Surface fb = SurfaceFromScreen(screen);
        if (Screens::PlazaIsStyled())
        {
            s_layer.Hide();
            if (s_styleLock.TryLock()) return false;        // CTRPF: false when it got the lock
            static int s_drawn = -1;                        // the cursor as drawn
            const Screens::LinkClock clock = s_times.Clock((u32)osGetTime());
            const bool again = s_times.Again(true, clock);
            std::vector<UI::Rect> plates;
            std::vector<T::PromptHit> hits;
            bool drew = false;
            const int cursor = s_cursor;
            s_styled.wide = true;
            s_styled.Present(fb, again || cursor != s_drawn || s_plates.empty(), 2, [&](UI::Canvas &canvas, int half) {
                // Both halves lay out the whole of it: its taps are taken down once.
                T::CapturePrompts(half == 0 ? &hits : nullptr);
                Screens::DrawCableQuestionStyled(canvas, { title, { a, b }, cursor }, Screens::PlazaIsHoney(), clock, half == 0 ? &plates : nullptr);
                T::CapturePrompts(nullptr);
                if (half == 0) drew = true;
            });
            if (drew) { s_plates = plates; s_hits = hits; s_drawn = cursor; }
            s_styleLock.Unlock();
            return false;
        }
        s_styled.Hide();
        if (!s_layer.Matches(fb))
            s_layer.Setup(fb, Card, 14, nullptr, 0);
        UI::Canvas canvas = s_layer.Begin();
        if (canvas.Recording())
        {
            canvas.Shadow(Card, 14);
            canvas.FillRoundRect(Card, 14, T::SurfaceFill);
            canvas.StrokeRoundRect(Card, 14, T::SurfaceEdge, 1);
            T::TextStyle head;
            head.color = T::WindowText;
            head.align = UI::Align::Center;
            T::DrawText(canvas, title, UI::Rect{ Card.x + 8, Card.y + 14, Card.w - 16, 20 }, head);
            for (int i = 0; i < 2; i++)
            {
                const UI::Rect r = { Card.x + 14 + i * 90, Card.y + 52, 82, 30 };
                const bool on = s_cursor == i;
                canvas.FillRoundRect(r, 15, on ? T::SunGold : T::CardFill);
                T::TextStyle label;
                label.color = UI::Rgb(0x0E, 0x1B, 0x2E);
                label.align = UI::Align::Center;
                T::DrawText(canvas, i == 0 ? a : b, UI::Rect{ r.x, r.y + 6, r.w, 20 }, label);
            }
        }
        s_layer.SetLevel(2);
        s_layer.Present(fb);
        return false;
    }

    // Test only ("linkcable give"): one cable into the Bag the way the ItemAdd script command
    // does it: MyItem = *(*(*(*(0x6713DC) + 0x1C) + 0x24) + 4) + 8, Add 0x459EA8(myItem, item, count, 1).
    std::string LinkCableGive(void)
    {
        const u32 g = Word(0x6713DC), a = g ? Word(g + 0x1C) : 0, b = a ? Word(a + 0x24) : 0, c = b ? Word(b + 4) : 0;
        if (c == 0)
            return "link cable give: no game data yet";
        const u32 r = ((u32 (*)(u32, u32, u32, u32))0x459EA8)(c + 8, Link, 1, 1);
        return Utils::Format("link cable give: MyItem %08lX, add -> %lu", (unsigned long)(c + 8), (unsigned long)r);
    }

    std::string LinkCableStatus(void)
    {
        return Utils::Format("link cable: %s, records %lu, texts %lu, evolves %lu (last %lu -> %lu), use steps %lu, kept %lu, "
                             "pocket %s, Mart %s (modules started %lu)%s",
                             s_ready ? "on" : "off", (unsigned long)s_records, (unsigned long)s_texts, (unsigned long)s_evolves,
                             (unsigned long)s_lastSpecies, (unsigned long)s_lastTarget, (unsigned long)s_steps,
                             (unsigned long)s_kept, s_pocketDone ? "set" : "not yet", s_martState.c_str(), (unsigned long)s_martStarts,
                             s_asking ? ", Clamperl choice up" : "");
    }
}
