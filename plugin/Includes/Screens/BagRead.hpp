#pragma once

// The native Bag's pocket read (Screens/Bag.cpp ReadBagGame, every frame while the Bag is open):
// the open pocket's items and whether the Z-Crystals pocket holds anything, decoded from MyItem and
// the Bag frame's slot pointers. Each Process::Read32 is a system call (~3.3 us, Widescreen.cpp), and
// a full pocket was ~900 of them a frame; here MyItem and the pointer array are each copied once,
// with one check of the range, and decoded from the copies. If a copy can't be made, that part is
// read word by word as before, so the result is the same either way. Pure C++ (no CTRPF), so
// tests/bag_test.cpp runs it against a fake memory.

#include <cstring>
#include <vector>

#include "Party.hpp"
#include "PartyData.hpp"
#include "Screens/BagList.hpp"

namespace OneScreen
{
    // MyItem (Savedata::MyItem, docs/BAG.md): its size up to the pocket table, the Z-Crystals pocket
    // in it (35 slots, after the 4-byte header and the 60 + 427 + 108 + 67 + 198 slots of the pockets
    // before it as Party.cpp's PocketCapacity has them: 0xD70 bytes), and the most entries the frame's pocket
    // list can have.
    static const u32 BagMyItemSize = 0xE2C, BagZPocketAt = 4 + 0xD70, BagZPocketSlots = 35, BagMaxItems = 430;
    // After the Z-Crystals only the 11 Rotom Power slots are left before the pocket table.
    static_assert(BagZPocketAt + (BagZPocketSlots + 11) * 4 == BagMyItemSize, "Z-Crystals pocket offset");

    // How game memory is read. `read32`: one checked read, 0 if the address can't be read (as
    // Process::Read32 leaves it). `copy`: `size` bytes (1 .. 0x1000) with one check of the range;
    // false, and nothing copied, if it can't be read. Without `copy` every word is a read32.
    struct BagMemory
    {
        u32 (*read32)(u32 address) = nullptr;
        bool (*copy)(u32 address, void *out, u32 size) = nullptr;
    };

    // Room for the copies (static in Bag.cpp: 5.3 KB is too much for the plugin thread's stack).
    struct BagPocketCopy
    {
        u8 myItem[BagMyItemSize];
        u32 slots[BagMaxItems];
    };

    // `myItem`: MyItem's address (its vtable checked). `slots`, `count` (0 .. BagMaxItems): the
    // frame's pointers to the open pocket's MyItem slots; the list ends at the first pointer outside
    // MyItem's item area (+4 .. +BagMyItemSize). `checkZ`: also look whether the Z-Crystals pocket
    // holds anything (into `zCrystals`; left false otherwise). Items are appended to `items`.
    // `lowest`, `highest` (if given): the lowest and highest slot address listed (both 0 for none),
    // for BagListPocket.
    inline void ReadBagPocket(u32 myItem, u32 slots, u32 count, bool checkZ, const BagMemory &mem,
                              BagPocketCopy &copy, bool &zCrystals, std::vector<BagItem> &items,
                              u32 *lowest = nullptr, u32 *highest = nullptr)
    {
        if (lowest != nullptr) *lowest = 0;
        if (highest != nullptr) *highest = 0;
        zCrystals = false;
        const bool listed = slots != 0 && count != 0;
        // MyItem in one copy (if anything is read from it). The end must not wrap past 4 GB.
        const bool haveItem = mem.copy != nullptr && (checkZ || listed) && myItem <= 0xFFFFFFFFu - (BagMyItemSize - 1)
                              && mem.copy(myItem, copy.myItem, BagMyItemSize);
        auto word = [&](u32 address) -> u32
        {
            // A word wholly inside the copy comes from it; any other (the last 3 bytes of MyItem
            // only, for a pointer that passed the check below) is read as before.
            if (haveItem && address >= myItem && address - myItem <= BagMyItemSize - 4)
            {
                u32 v;
                std::memcpy(&v, copy.myItem + (address - myItem), 4);
                return v;
            }
            return mem.read32(address);
        };

        if (checkZ)
            for (u32 i = 0; i < BagZPocketSlots; i++)
                if (DecodeBagSlot(word(myItem + BagZPocketAt + i * 4)).item != 0)
                {
                    zCrystals = true;
                    break;
                }

        items.reserve(items.size() + count);
        if (!listed)
            return;
        // The pointer array in one copy (count <= 430: 1720 bytes at most).
        const u32 bytes = count * 4;
        const bool haveSlots = mem.copy != nullptr && count <= BagMaxItems && slots <= 0xFFFFFFFFu - (bytes - 1)
                               && mem.copy(slots, copy.slots, bytes);
        for (u32 i = 0; i < count; i++)
        {
            const u32 slot = haveSlots ? copy.slots[i] : mem.read32(slots + i * 4);
            if (slot < myItem + 4 || slot >= myItem + BagMyItemSize)
                break;
            const BagSlot s = DecodeBagSlot(word(slot));
            BagItem item;
            item.id = s.item;
            item.count = s.count;
            item.isNew = s.isNew;
            items.push_back(item);
            if (lowest != nullptr && (i == 0 || slot < *lowest)) *lowest = slot;
            if (highest != nullptr && (i == 0 || slot > *highest)) *highest = slot;
        }
    }

    // --- Stars Deluxe: the next pocket's rows before the game has listed them ---
    // On a pocket change the game's list (frame +0x24 / +0x28) is empty for about 0.4 s while the game
    // builds the new one (trailer recordings). The pockets themselves are in MyItem all along.

    // The MyItem pocket (Pocket order, Party.hpp) behind a tab of the game's (BagTabAt): -1 for the
    // Free Space, which is a view over the other pockets.
    inline int BagTabPocket(int tab)
    {
        static const int pockets[BagTabCount] = {
            (int)Pocket::RotomPowers, (int)Pocket::Medicine, (int)Pocket::Items, (int)Pocket::TMs,
            (int)Pocket::Berries, (int)Pocket::KeyItems, -1, (int)Pocket::ZCrystals,
        };
        return tab >= 0 && tab < BagTabCount ? pockets[tab] : -1;
    }

    // Where each pocket's slots are in the MyItem the Bag reads: Party.cpp's ReadBag() (its pocket
    // table and capacities), moved onto that MyItem (the same object in every read so far; the
    // offsets are what count). Not valid if ReadBag wasn't, or a pocket would leave the item area.
    struct BagPockets
    {
        bool valid = false;
        u32 first[(int)Pocket::Count] = {};     // first slot's address
        u16 slots[(int)Pocket::Count] = {};
    };

    inline BagPockets BagPocketsFor(const BagState &bag, u32 myItem)
    {
        BagPockets out;
        if (!bag.valid || myItem == 0)
            return out;
        for (int p = 0; p < (int)Pocket::Count; p++)
        {
            const u32 offset = bag.pocket[p] - bag.myItem, n = bag.capacity[p];
            if (bag.pocket[p] < bag.myItem || offset < 4 || n == 0 || n > BagMaxItems || offset + n * 4 > BagMyItemSize
                || myItem > 0xFFFFFFFFu - BagMyItemSize)
                return BagPockets();
            out.first[p] = myItem + offset;
            out.slots[p] = (u16)n;
        }
        out.valid = true;
        return out;
    }

    // The pocket whose slots hold the whole list read (ReadBagPocket's `lowest` / `highest`, `count`
    // items): -1 for none listed, or slots from more than one pocket (the Free Space).
    inline int BagListPocket(u32 lowest, u32 highest, size_t count, const BagPockets &pockets)
    {
        if (count == 0 || !pockets.valid)
            return -1;
        for (int p = 0; p < (int)Pocket::Count; p++)
            if (lowest >= pockets.first[p] && highest < pockets.first[p] + pockets.slots[p] * 4u)
                return p;
        return -1;
    }

    // The rows the game lists for pocket tab `tab`, from MyItem: its slots in array order, without
    // the empty ones (item 0) and the used-up ones (count 0), as docs/RE3-party-bag.md saw the Bag
    // list them (and the battle Bag its Poke Balls). False, and `out` untouched, where that isn't
    // known to hold: the Free Space tab, a pocket with any slot in the Free Space (whether the game
    // still lists those in their own pocket was never seen), pockets not read, a copy that fails
    // (no word-by-word fallback here: the caller shows the old rows instead). `scratch`: room for
    // BagMaxItems words. Bag.cpp shows these only for a pocket whose game list has come out the
    // same before (BagRowsCheck), or when they are none at all.
    inline bool BagPocketRows(int tab, const BagPockets &pockets, const BagMemory &mem, u32 *scratch,
                              std::vector<BagItem> &out)
    {
        const int p = BagTabPocket(tab);
        if (p < 0 || !pockets.valid || mem.copy == nullptr)
            return false;
        const u32 n = pockets.slots[p];
        if (n == 0 || n > BagMaxItems || !mem.copy(pockets.first[p], scratch, n * 4))
            return false;
        std::vector<BagItem> rows;
        for (u32 i = 0; i < n; i++)
        {
            const BagSlot s = DecodeBagSlot(scratch[i]);
            if (s.item == 0)
                continue;
            if (s.freeSpace != 0)
                return false;
            if (s.count == 0)
                continue;
            BagItem item;
            item.id = s.item;
            item.count = s.count;
            item.isNew = s.isNew;
            rows.push_back(item);
        }
        out.swap(rows);
        return true;
    }

    // Whether the game's own list came out as BagPocketRows says: the same items in the same
    // order (counts and NEW are read from the same slots either way, and may change in between).
    inline bool BagSameRowItems(const std::vector<BagItem> &a, const std::vector<BagItem> &b)
    {
        if (a.size() != b.size())
            return false;
        for (size_t i = 0; i < a.size(); i++)
            if (a[i].id != b[i].id)
                return false;
        return true;
    }
}
