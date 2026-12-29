#include "BoxData.hpp"
#include "Lang.hpp"

#include <cstdio>

namespace OneScreen
{
    BoxCursorKind BoxCursorKindOf(u32 cursor)
    {
        if (cursor < BoxSlots)
            return BoxCursorKind::Slot;
        if (cursor < BoxCursorParty + BoxPartySlots)
            return BoxCursorKind::Party;
        if (cursor == BoxCursorName)
            return BoxCursorKind::Name;
        if (cursor == BoxCursorBoxList)
            return BoxCursorKind::BoxList;
        return BoxCursorKind::Other;
    }

    // Lands on `target` with one move the game makes the same way from anywhere: a step along
    // a box row or along a party row (30-31, 32-33, 34-35), or down from the last box slot
    // onto the Box List button, or up from the first row's middle onto the box name.
    static BoxNavMove StepOnto(u32 target)
    {
        BoxNavMove m;
        m.remap = true;
        m.target = target;
        if (target == BoxCursorBoxList)
        {
            m.from = BoxSlots - 1;
            m.dir = BoxNavDown;
        }
        else if (target == BoxCursorName)
        {
            m.from = 2;
            m.dir = BoxNavUp;
        }
        else if (target >= BoxCursorParty)
        {
            const bool right = (target - BoxCursorParty) % 2 == 1;
            m.from = right ? target - 1 : target + 1;
            m.dir = right ? BoxNavRight : BoxNavLeft;
        }
        else
        {
            const bool first = target % BoxColumns == 0;
            m.from = first ? target + 1 : target - 1;
            m.dir = first ? BoxNavLeft : BoxNavRight;
        }
        return m;
    }

    BoxNavMove BoxNavFor(u32 cursor, u32 dir)
    {
        const u32 last = BoxColumns - 1;
        switch (BoxCursorKindOf(cursor))
        {
        case BoxCursorKind::Slot:
        {
            const u32 row = cursor / BoxColumns, col = cursor % BoxColumns;
            if (dir == BoxNavDown && row == BoxRows - 1)
                return StepOnto(BoxCursorParty + col);
            if (dir == BoxNavLeft && col == 0)
                return StepOnto(cursor + last);         // round to the row's end
            if (dir == BoxNavRight && col == last)
                return StepOnto(cursor - last);
            break;
        }
        case BoxCursorKind::Party:
        {
            const u32 i = cursor - BoxCursorParty;
            if (dir == BoxNavLeft)
                return StepOnto(BoxCursorParty + (i + BoxPartySlots - 1) % BoxPartySlots);
            if (dir == BoxNavRight)
                return StepOnto(BoxCursorParty + (i + 1) % BoxPartySlots);
            if (dir == BoxNavUp)
                return StepOnto((BoxRows - 1) * BoxColumns + i);   // the box slot above it
            if (dir == BoxNavDown)
                return StepOnto(BoxCursorBoxList);
            break;
        }
        case BoxCursorKind::BoxList:
            if (dir == BoxNavUp)                        // the pill sits under the last party slot
                return StepOnto(BoxCursorParty + BoxPartySlots - 1);
            break;
        default:
            break;
        }
        return BoxNavMove();
    }

    BoxNavMove BoxNavForStyled(u32 cursor, u32 dir, u32 column, u32 back)
    {
        const u32 last = BoxColumns - 1;
        BoxNavMove none, turn;
        none.none = true;
        switch (BoxCursorKindOf(cursor))
        {
        case BoxCursorKind::Slot:
        {
            const u32 row = cursor / BoxColumns, col = cursor % BoxColumns;
            if ((dir == BoxNavLeft && col == 0) || (dir == BoxNavRight && col == last))
                return StepOnto(BoxCursorParty + row);
            if (dir == BoxNavUp && row == 0)
                return StepOnto(BoxCursorName);
            if (dir == BoxNavDown && row == BoxRows - 1)
                return StepOnto(BoxCursorBoxList);
            return BoxNavMove();
        }
        case BoxCursorKind::Party:
        {
            const u32 i = cursor - BoxCursorParty, row = i < BoxRows ? i : BoxRows - 1;
            if (dir == BoxNavLeft)
                return StepOnto(row * BoxColumns + last);
            if (dir == BoxNavRight)
                return StepOnto(row * BoxColumns);
            if (dir == BoxNavUp)
                return StepOnto(i == 0 ? BoxCursorName : cursor - 1);
            return StepOnto(i == BoxPartySlots - 1 ? BoxCursorBoxList : cursor + 1);
        }
        case BoxCursorKind::Name:
            if (dir == BoxNavLeft || dir == BoxNavRight)
            {
                turn.turn = dir == BoxNavRight ? 1 : -1;
                return turn;
            }
            return dir == BoxNavDown ? StepOnto(column < BoxColumns ? column : 0) : none;
        case BoxCursorKind::BoxList:
            if (dir == BoxNavUp)
                return StepOnto(back < BoxCursorParty + BoxPartySlots ? back : BoxCursorParty + BoxPartySlots - 1);
            return none;
        default:
            return BoxNavMove();
        }
    }

    u32 BoxMarkStep(int from, int to)
    {
        if (from == to || from < 0 || from > 7 || to < 0 || to > 7)
            return 0;
        const auto row = [](int i) { return i < 6 ? i / 2 : i - 3; };
        if (row(from) != row(to))
            return row(to) > row(from) ? BoxNavDown : BoxNavUp;
        return to > from ? BoxNavRight : BoxNavLeft;
    }

    BoxNavMove BoxNavTo(u32 target)
    {
        return StepOnto(target);
    }

    u32 BoxNavPick(u32 dirs)
    {
        for (u32 dir : { (u32)BoxNavUp, (u32)BoxNavDown, (u32)BoxNavLeft, (u32)BoxNavRight })
            if (dirs & dir)
                return dir;
        return 0;
    }

    u32 BoxNavStickDir(int x, int y)
    {
        const int dead = 40;
        const int ax = x < 0 ? -x : x, ay = y < 0 ? -y : y;
        if (ax <= dead && ay <= dead)
            return 0;
        if (ay >= ax)
            return y > 0 ? BoxNavUp : BoxNavDown;
        return x > 0 ? BoxNavRight : BoxNavLeft;
    }

    u32 BoxNavCaptured(u32 cursor)
    {
        u32 keys = 0;
        for (u32 dir : { (u32)BoxNavUp, (u32)BoxNavDown, (u32)BoxNavLeft, (u32)BoxNavRight })
            if (BoxNavFor(cursor, dir).remap)
                keys |= dir;
        return keys;
    }

    BoxMode BoxModeFromListener(u32 offset)
    {
        switch (offset)
        {
        case BoxCroIdle:     return BoxMode::Idle;
        case BoxCroModal:
        case BoxCroMessage:  return BoxMode::Modal;
        case BoxCroCarrying: return BoxMode::Carrying;
        default:             return BoxMode::Unknown;
        }
    }

    const char *BoxModeName(BoxMode mode)
    {
        static const char *const names[] = {"unknown", "idle", "modal", "carrying"};
        return (u32)mode < 4 ? names[(u32)mode] : "?";
    }

    std::string BoxNameText(const u16 *units, u32 tray)
    {
        char utf8[3 * BoxNameUnits + 1];
        Utf16ToUtf8(units, BoxNameUnits, utf8, sizeof(utf8));
        if (utf8[0] != '\0')
            return utf8;
        char fallback[16];
        std::snprintf(fallback, sizeof(fallback), "Box %u", (unsigned)(tray + 1));
        return fallback;
    }

    std::string BoxMonLabel(const Pk7 &mon)
    {
        if (mon.form == Pk7Form::Invalid || mon.species == 0)
            return "";
        if (mon.isEgg)      // the player's language's word, as the party, the Bag and the styled PC have it
            return TR("mon.egg", "Egg", "Name shown for an Egg. Max 10");
        char utf8[3 * 13 + 1];
        Utf16ToUtf8(mon.nickname, 13, utf8, sizeof(utf8));
        return utf8;
    }

    u8 BoxWallpaperOf(u8 stored)
    {
        return stored < BoxWallpapers ? stored : BoxNoWallpaper;
    }

    bool BoxNameIsExtra(const std::string &name)
    {
        // The names, as FNV-1a hashes of their UTF-8 (lower case, no spaces around): one word in several languages.
        static const u32 names[] = { 0x97E29B7Du, 0x6E6F9109u, 0x646F814Bu, 0x5988749Au, 0x57A2095Au, 0xC8B54632u, 0x40E4956Bu, 0x85F3FAADu, 0xBA743ED5u };
        std::string low;
        for (char c : name) low += c >= 'A' && c <= 'Z' ? (char)(c - 'A' + 'a') : c;
        while (!low.empty() && low.back() == ' ') low.pop_back();
        low.erase(0, low.find_first_not_of(' ') == std::string::npos ? low.size() : low.find_first_not_of(' '));
        u32 h = 0x811C9DC5u;
        for (char c : low) h = (h ^ (u8)c) * 0x01000193u;
        for (u32 n : names) if (h == n) return true;
        return false;
    }

    u32 BoxUnlockedCount(u8 stored)
    {
        return stored == 0 ? 1 : stored > BoxCount ? BoxCount : stored;
    }
    int BoxOneOfThree(const u8 flags[3])
    {
        int on = -1;
        for (int i = 0; i < 3; i++)
        {
            if (flags[i] > 1) return -1;
            if (flags[i] == 1)
            {
                if (on >= 0) return -1;
                on = i;
            }
        }
        return on;
    }
}
