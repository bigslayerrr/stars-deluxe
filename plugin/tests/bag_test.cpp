// Host tests for the native Bag's pure part (Sources/Screens/BagList.cpp):
// tabs and actions, the list cursor, which menu entries are native, items
// with a follow-up and the result lines, the pocket icons and descriptions
// read from a made-up RomFS, and the driver against a small fake of the
// game's Bag. Build and run: make -C tests. With a path argument, also
// writes a preview of the Bag there as a PPM image.

#include "hires_screen_smoke.hpp"
#include "Screens/BagList.hpp"
#include "Screens/BagRead.hpp"

#include <cstdio>
#include <cstring>
#include <map>

using namespace OneScreen;

static int s_failures = 0;

#define CHECK(cond) \
    do { if (!(cond)) { std::printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); s_failures++; } } while (0)

// --- Byte builders: message files, layout archives, LZ11 ---

static void Put16(std::vector<u8> &b, size_t at, u32 v)
{
    if (b.size() < at + 2)
        b.resize(at + 2);
    b[at] = (u8)v;
    b[at + 1] = (u8)(v >> 8);
}

static void Put32(std::vector<u8> &b, size_t at, u32 v)
{
    Put16(b, at, v & 0xFFFF);
    Put16(b, at + 2, v >> 16);
}

// A message file (docs/RE2-text.md) with ASCII lines, encrypted as the game's.
static std::vector<u8> MakeMessageFile(const std::vector<std::string> &lines)
{
    std::vector<u8> b;
    Put16(b, 0, 1);
    Put16(b, 2, (u32)lines.size());
    const u32 section = 0x10;
    Put32(b, 0x0C, section);
    u32 text = 4 + (u32)lines.size() * 8;
    for (size_t l = 0; l < lines.size(); l++)
    {
        const u32 length = (u32)lines[l].size() + 1;   // with the terminating 0
        Put32(b, section + 4 + l * 8, text);
        Put16(b, section + 4 + l * 8 + 4, length);
        u16 key = (u16)(0x2983 * (l + 3));
        for (u32 i = 0; i < length; i++)
        {
            const u16 c = i < lines[l].size() ? (u16)(u8)lines[l][i] : 0;
            Put16(b, section + text + i * 2, c ^ key);
            key = (u16)((key << 3) | (key >> 13));
        }
        text += length * 2;
    }
    Put32(b, section, text);
    return b;
}

// An ALYT stand-in (16 bytes) and a SARC with these files, each `gap`
// bytes after the last (filled with a pattern that repeats every 4096).
static std::vector<u8> MakeArchive(const std::vector<std::string> &names, const std::vector<std::vector<u8>> &data, u32 gap)
{
    std::vector<u8> b(16, 0);
    std::memcpy(&b[0], "ALYT", 4);
    const size_t s = 16, sfat = 0x14, sfnt = sfat + 0x0C + names.size() * 16;
    b.resize(s + sfnt + 8);
    std::memcpy(&b[s], "SARC", 4);
    Put16(b, s + 4, 0x14);
    Put16(b, s + 6, 0xFEFF);
    std::memcpy(&b[s + sfat], "SFAT", 4);
    Put16(b, s + sfat + 4, 0x0C);
    Put16(b, s + sfat + 6, (u32)names.size());
    std::memcpy(&b[s + sfnt], "SFNT", 4);
    Put16(b, s + sfnt + 4, 8);
    size_t nameAt = 0;
    for (size_t i = 0; i < names.size(); i++)
    {
        b.resize(s + sfnt + 8 + nameAt + (names[i].size() + 4) / 4 * 4, 0);
        std::memcpy(&b[s + sfnt + 8 + nameAt], names[i].c_str(), names[i].size());
        Put32(b, s + sfat + 0x0C + i * 16 + 4, 0x01000000 | (u32)(nameAt / 4));
        nameAt += (names[i].size() + 4) / 4 * 4;
    }
    const u32 dataAt = (u32)((b.size() - s + 0xFF) / 0x100 * 0x100);
    Put32(b, s + 0x0C, dataAt);
    b.resize(s + dataAt, 0);
    u32 off = 0;
    for (size_t i = 0; i < names.size(); i++)
    {
        for (u32 k = 0; k < gap; k++)
            b.push_back((u8)((off + k) % 4096 % 253));
        off += gap;
        Put32(b, s + sfat + 0x0C + i * 16 + 8, off);
        Put32(b, s + sfat + 0x0C + i * 16 + 12, off + (u32)data[i].size());
        b.insert(b.end(), data[i].begin(), data[i].end());
        off += (u32)data[i].size();
    }
    Put32(b, s + 8, (u32)(b.size() - s));
    return b;
}

// LZ11 with copies 1 back (runs) and 4096 back (the gap pattern), else
// literals.
static std::vector<u8> Lz11Compress(const std::vector<u8> &in)
{
    std::vector<u8> out = { 0x11, (u8)in.size(), (u8)(in.size() >> 8), (u8)(in.size() >> 16) };
    size_t i = 0;
    while (i < in.size())
    {
        const size_t flagsAt = out.size();
        out.push_back(0);
        for (int bit = 0; bit < 8 && i < in.size(); bit++)
        {
            size_t best = 0, disp = 0;
            for (size_t d : { (size_t)1, (size_t)4096 })
            {
                size_t n = 0;
                while (i >= d && i + n < in.size() && n < 16 && in[i + n] == in[i + n - d])
                    n++;
                if (n >= 3 && n > best)
                {
                    best = n;
                    disp = d;
                }
            }
            if (best == 0)
            {
                out.push_back(in[i++]);
                continue;
            }
            out[flagsAt] |= (u8)(0x80 >> bit);
            out.push_back((u8)(((best - 1) << 4) | ((disp - 1) >> 8)));
            out.push_back((u8)((disp - 1) & 0xFF));
            i += best;
        }
    }
    return out;
}

static void TestTables(void)
{
    CHECK(BagTabFind("medicine") == 1);
    CHECK(BagTabFind("rotom_powers") == 0);
    CHECK(BagTabFind("free_space") == 6);
    CHECK(BagTabFind("z_crystals") == BagTabZCrystals && BagTabZCrystals == BagTabCount - 1);
    CHECK(BagTabFind("nope") == -1);
    // The game's menu at a shop's counter, after a question answered with No: the old answers and zeros.
    CHECK(!BagMenuReal({}) && !BagMenuReal({ 0x12, 0x13, 0, 0, 0, 0, 0, 0 }) && !BagMenuReal({ 0x12 }) && !BagMenuReal({ 0, 0 }));
    CHECK(BagMenuReal({ 0x12, 0x13 }) && BagMenuReal({ 0x00, 0x03, 0x04, 0x11 }) && BagMenuReal({ 0x02, 0x04, 0x11 }));
    for (int i = 0; i < BagTabCount; i++)
    {
        const LayoutButton *b = FindLayoutButton(BagTabAt(i).button);
        CHECK(b != nullptr && b->verified == LayoutVerified::Tap);
        // Tabs sit left to right in the game's tab order.
        if (i > 0)
            CHECK(b != nullptr && b->tapX > FindLayoutButton(BagTabAt(i - 1).button)->tapX);
    }

    // Every command has an action; all of them may run except the menu
    // position that was never tapped (5: no 5-entry menu seen).
    BagCmd cmd;
    std::vector<BagCmd> all;
    for (int i = 0; i < BagTabCount; i++) all.push_back(BagCmd{ BagStep::TapTab, i });
    for (int r = 1; r <= 7; r++) all.push_back(BagCmd{ BagStep::TapRow, r });
    for (int p = 1; p <= 5; p++) all.push_back(BagCmd{ BagStep::TapMenu, p });
    for (int s = 0; s < 6; s++) all.push_back(BagCmd{ BagStep::TapParty, s });
    for (BagStep s : { BagStep::PressUp, BagStep::PressDown, BagStep::TapYes, BagStep::TapNo, BagStep::PressA,
                       BagStep::PressB, BagStep::TapBack })
        all.push_back(BagCmd{ s, 0 });
    for (const BagCmd &c : all)
    {
        const ActionDef *def = BagAction(c);
        CHECK(def != nullptr);
        if (def == nullptr)
            continue;
        CHECK(std::strncmp(def->name, "bag-", 4) == 0);
        CHECK(def->summary != nullptr);
        CHECK(def->needs.scene != nullptr && std::string(def->needs.scene) == SceneBag);
        const std::string bad = CheckAction(*def);
        const bool untapped = c.step == BagStep::TapMenu && c.arg == 5;
        if (bad.empty() == untapped)
            std::printf("    %s: '%s'\n", def->name, bad.c_str());
        CHECK(bad.empty() != untapped);
    }
    CHECK(BagAction(BagCmd{ BagStep::TapRow, 0 }) == nullptr);
    CHECK(BagAction(BagCmd{ BagStep::TapRow, 8 }) == nullptr);
    CHECK(BagAction(BagCmd{ BagStep::TapParty, 6 }) == nullptr);
    CHECK(BagAction(BagCmd{ BagStep::TapTab, BagTabCount }) == nullptr);
    CHECK(BagAction(cmd) == nullptr);

    CHECK(std::string(BagCommandLabel(BagCommand::Give)) == "Give");
    CHECK(std::string(BagCommandLabel(0x07)) == "Option 0x07");
    CHECK(std::string(BagCommandLabel(BagCommand::ReturnToPocket)) == "Return to Pocket");
    CHECK(std::string(BagCommandLabel(BagCommand::Off)) == "Off");

    // Every entry of every menu seen runs natively (positions 1-4); a fifth
    // entry from the bottom was never tapped.
    const std::vector<u8> potion = { BagCommand::Use, BagCommand::Give, BagCommand::FreeSpace, BagCommand::Cancel };
    for (int i = 0; i < 4; i++)
        CHECK(BagEntryEnabled(potion, i));
    CHECK(!BagEntryEnabled(potion, 4) && !BagEntryEnabled(potion, -1));
    const std::vector<u8> expShare = { BagCommand::Off, BagCommand::FreeSpace, BagCommand::Cancel };
    const std::vector<u8> freeSpace = { BagCommand::Give, BagCommand::ReturnToPocket, BagCommand::Cancel };
    for (int i = 0; i < 3; i++)
        CHECK(BagEntryEnabled(expShare, i) && BagEntryEnabled(freeSpace, i));
    const std::vector<u8> five = { 0x07, BagCommand::Use, BagCommand::Give, BagCommand::FreeSpace, BagCommand::Cancel };
    CHECK(!BagEntryEnabled(five, 0) && BagEntryEnabled(five, 1));
    const std::vector<u8> yesNo = { BagCommand::Yes, BagCommand::No };
    CHECK(BagEntryEnabled(yesNo, 0) && BagEntryEnabled(yesNo, 1));

    // Pocket icons: the selected icon and its "2" variant, all different.
    for (int i = 0; i < BagTabCount; i++)
    {
        CHECK(std::strncmp(BagTabAt(i).icon, "Bag_Icon_", 9) == 0);
        for (int j = 0; j < i; j++)
            CHECK(std::strcmp(BagTabAt(i).icon, BagTabAt(j).icon) != 0);
    }
    CHECK(std::string(BagTabAt(BagTabFind("rotom_powers")).icon) == "Bag_Icon_06f");
    CHECK(std::string(BagTabAt(BagTabFind("medicine")).icon) == "Bag_Icon_01b");
}

static void TestItems(void)
{
    // Kinds of the items with a follow-up.
    CHECK(BagItemKindOf(17) == BagItemKind::Other);           // Potion
    CHECK(BagItemKindOf(78) == BagItemKind::Other);           // Escape Rope
    CHECK(BagItemKindOf(38) == BagItemKind::PpOne);           // Ether
    CHECK(BagItemKindOf(53) == BagItemKind::PpOne);           // PP Max
    CHECK(BagItemKindOf(40) == BagItemKind::PpAll);           // Elixir
    CHECK(BagItemKindOf(79) == BagItemKind::Repel && BagItemKindOf(76) == BagItemKind::Repel);
    CHECK(BagItemKindOf(50) == BagItemKind::RareCandy);
    CHECK(BagItemKindOf(82) == BagItemKind::Stone && BagItemKindOf(849) == BagItemKind::Stone);
    CHECK(BagItemKindOf(328) == BagItemKind::Tm && BagItemKindOf(419) == BagItemKind::Tm);    // TM01, TM92
    CHECK(BagItemKindOf(420) == BagItemKind::Other);          // HM01
    CHECK(BagItemKindOf(618) == BagItemKind::Tm && BagItemKindOf(694) == BagItemKind::Tm);    // TM93, TM100
    CHECK(BagItemKindOf(695) == BagItemKind::Other);
    CHECK(std::string(BagItemKindName(BagItemKind::Tm)) == "tm");
    CHECK(std::string(BagPickQuestion(328)) == "Which Pokémon do you want to teach it to?");
    CHECK(std::string(BagPickQuestion(17)) == "Which Pokémon do you want to use this item on?");

    // Stepping aside: only during a Use, only after the game was busy long
    // enough (an HP bar filling is shorter), and back once it waits in its
    // list or party pick.
    CHECK(BagFollowGame(BagMode::Busy, BagAsideFrames, true, false) == BagFollow::Aside);
    CHECK(BagFollowGame(BagMode::Busy, BagAsideFrames - 1, true, false) == BagFollow::Native);
    CHECK(BagFollowGame(BagMode::Busy, 10000, false, false) == BagFollow::Native);
    CHECK(BagFollowGame(BagMode::Message, 10000, true, false) == BagFollow::Native);
    CHECK(BagFollowGame(BagMode::Busy, 0, true, true) == BagFollow::Aside);
    CHECK(BagFollowGame(BagMode::Message, 0, true, true) == BagFollow::Aside);
    CHECK(BagFollowGame(BagMode::List, 0, true, true) == BagFollow::Native);
    CHECK(BagFollowGame(BagMode::Pick, 0, true, true) == BagFollow::Native);

    // Result lines.
    BagResult r;
    r.command = BagCommand::Use;
    r.item = "Potion";
    r.countBefore = 9;
    r.countAfter = 8;
    r.picked = true;
    r.mon = "Pichu";
    r.hpBefore = 7;
    r.hpAfter = 27;
    r.maxHp = 27;
    r.levelBefore = r.levelAfter = 12;
    CHECK(BagResultText(r) == "Pichu recovered 20 HP (27/27)!");
    r.hpAfter = 7;
    r.countAfter = 9;
    CHECK(BagResultText(r) == "Potion had no effect on Pichu");
    // Ether: PP back.
    r.item = "Ether";
    r.kind = BagItemKind::PpOne;
    r.countAfter = 8;
    r.ppBefore = 40;
    r.ppAfter = 50;
    CHECK(BagResultText(r) == "Pichu's PP was restored!");
    // Rare Candy: a level and a move.
    r = BagResult();
    r.command = BagCommand::Use;
    r.kind = BagItemKind::RareCandy;
    r.item = "Rare Candy";
    r.countBefore = 1;
    r.picked = true;
    r.mon = "Pichu";
    r.levelBefore = 12;
    r.levelAfter = 13;
    r.hpBefore = 27;
    r.hpAfter = 29;
    r.maxHp = 29;
    r.learned = { "Sweet Kiss" };
    CHECK(BagResultText(r) == "Pichu grew to Lv. 13, learned Sweet Kiss!");
    // Stone: an evolution.
    r.kind = BagItemKind::Stone;
    r.item = "Thunder Stone";
    r.levelAfter = 12;
    r.speciesBefore = 25;
    r.speciesAfter = 26;
    r.speciesName = "Raichu";
    CHECK(BagResultText(r) == "Pichu evolved into Raichu");
    // TM: learned, or not.
    r = BagResult();
    r.command = BagCommand::Use;
    r.kind = BagItemKind::Tm;
    r.item = "TM01";
    r.countBefore = r.countAfter = 1;
    r.picked = true;
    r.mon = "Torracat";
    r.hpBefore = r.hpAfter = r.maxHp = 51;
    r.levelBefore = r.levelAfter = 17;
    CHECK(BagResultText(r) == "Torracat did not learn the move");
    r.learned = { "Work Up" };
    CHECK(BagResultText(r) == "Torracat learned Work Up!");
    // Repel / Escape Rope: no Pokémon.
    r = BagResult();
    r.command = BagCommand::Use;
    r.kind = BagItemKind::Repel;
    r.item = "Repel";
    r.countBefore = 2;
    r.countAfter = 1;
    CHECK(BagResultText(r) == "Used Repel");
    r.countAfter = 2;
    CHECK(BagResultText(r) == "Repel wasn't used");
    // Key Items and Free Space.
    r.item = "Exp. Share";
    r.command = BagCommand::Off;
    CHECK(BagResultText(r) == "Exp. Share turned off");
    r.command = BagCommand::On;
    CHECK(BagResultText(r) == "Exp. Share turned on");
    r.item = "Quick Claw";
    r.command = BagCommand::FreeSpace;
    CHECK(BagResultText(r) == "Quick Claw moved to the Free Space");
    r.command = BagCommand::ReturnToPocket;
    CHECK(BagResultText(r) == "Quick Claw returned to its pocket");
    // Give.
    r = BagResult();
    r.command = BagCommand::Give;
    r.item = "Escape Rope";
    r.picked = true;
    r.mon = "Pichu";
    r.heldBefore = "Quick Claw";
    r.heldAfter = "Escape Rope";
    r.holdsItem = true;
    CHECK(BagResultText(r) == "Pichu now holds Escape Rope (Quick Claw back in the Bag)");
    r.holdsItem = false;
    r.heldAfter = "Quick Claw";
    CHECK(BagResultText(r) == "Pichu still holds Quick Claw");
    r.command = BagCommand::Cancel;
    CHECK(BagResultText(r).empty());

    // Descriptions: one line of the message file, read on its own; line
    // breaks become spaces.
    const std::vector<std::string> texts = { "", "Catches\nanything.", "  Two\n\nlines  " };
    const std::vector<u8> msg = MakeMessageFile(texts);
    const std::vector<u8> image = std::vector<u8>(100, 0xEE);   // the file sits at 100 in the "RomFS"
    std::vector<u8> romfs = image;
    romfs.insert(romfs.end(), msg.begin(), msg.end());
    int reads = 0;
    const RomfsRead read = [&romfs, &reads](uint64_t offset, void *dst, u32 size) {
        reads++;
        if (offset + size > romfs.size())
            return false;
        std::memcpy(dst, &romfs[offset], size);
        return true;
    };
    std::string line, error;
    CHECK(ReadMessageLine(read, 100, (u32)msg.size(), 1, line, error) && line == "Catches\nanything.");
    CHECK(!ReadMessageLine(read, 100, (u32)msg.size(), 3, line, error) && !error.empty());
    CHECK(!ReadMessageLine(read, 100, 8, 1, line, error));
    BagAssets assets;
    CHECK(assets.Pocket(0, true) == nullptr && assets.PocketCount() == 0);
    CHECK(BagReadDescription(read, assets, 1).empty());     // no file found
    assets.descriptionsAt = 100;
    assets.descriptionsSize = (u32)msg.size();
    reads = 0;
    CHECK(BagReadDescription(read, assets, 1) == "Catches anything.");
    CHECK(reads <= 3);                                      // header, line entry, text: not the whole file
    CHECK(BagReadDescription(read, assets, 2) == "Two lines");
    // Our own Link Cable text keeps the game box's line breaks; the card gets it as one line and wraps it itself.
    CHECK(BagJoinLines("A cable that links game systems. Pok\xC3\xA9mon that\nevolve when traded evolve when it is used on\nthem.")
          == "A cable that links game systems. Pok\xC3\xA9mon that evolve when traded evolve when it is used on them.");
    CHECK(BagJoinLines(" a\n\n b  c\r\n") == "a b c");
    CHECK(BagReadDescription(read, assets, 0).empty() && BagReadDescription(read, assets, 60000).empty());
    assets.pockets[1][0].w = assets.pockets[1][0].h = 2;
    assets.pockets[1][0].rgba.assign(16, 255);
    CHECK(assets.Pocket(1, true) == &assets.pockets[1][0] && assets.Pocket(1, false) == nullptr);
    CHECK(assets.Pocket(BagTabCount, true) == nullptr && assets.PocketCount() == 1);

    // Loading from a RomFS that isn't there: every part fails and says so.
    std::vector<std::string> log;
    BagAssets none;
    LoadBagAssets([](uint64_t, void *, u32) { return false; }, 2, none, log);
    CHECK(log.size() == 3 && none.PocketCount() == 0 && none.descriptionsSize == 0 && none.iconAt.empty());
    for (const std::string &l : log)
        CHECK(l.find("not loaded") != std::string::npos);
}

static void TestArchive(void)
{
    // A layout archive bigger than the decoder's window, with the wanted
    // files far apart, compressed with literals and copies (1 back, 4096
    // back): the streamed read finds exactly those files.
    const std::vector<std::string> names = { "timg/Bag_Icon_01b.bflim", "timg/Bag_Icon_06f2.bflim", "timg/other.bflim" };
    std::vector<std::vector<u8>> contents(3);
    for (int f = 0; f < 3; f++)
        for (int i = 0; i < 1000 + f * 300; i++)
            contents[f].push_back((u8)(i * 7 + f * 31));
    const std::vector<u8> alyt = MakeArchive(names, contents, 9000);
    const std::vector<u8> lz = Lz11Compress(alyt);
    CHECK(lz.size() < alyt.size());
    std::vector<u8> romfs(64, 0);
    romfs.insert(romfs.end(), lz.begin(), lz.end());
    const RomfsRead read = [&romfs](uint64_t offset, void *dst, u32 size) {
        if (offset + size > romfs.size())
            return false;
        std::memcpy(dst, &romfs[offset], size);
        return true;
    };
    std::vector<std::vector<u8>> files;
    std::string error;
    const std::vector<std::string> wanted = { names[1], "timg/missing.bflim", names[0] };
    CHECK(Lz11ArchiveFiles(read, 64, (u32)lz.size(), wanted, files, error));
    CHECK(files.size() == 3 && files[0] == contents[1] && files[1].empty() && files[2] == contents[0]);
    // A cut stream, a stream that isn't LZ11, data that isn't an archive.
    CHECK(!Lz11ArchiveFiles(read, 64, (u32)lz.size() / 2, wanted, files, error) && !error.empty());
    CHECK(!Lz11ArchiveFiles(read, 0, 64, wanted, files, error));
    std::vector<u8> plain(20000, 'z');
    const std::vector<u8> lzPlain = Lz11Compress(plain);
    const RomfsRead readPlain = [&lzPlain](uint64_t offset, void *dst, u32 size) {
        if (offset + size > lzPlain.size())
            return false;
        std::memcpy(dst, &lzPlain[offset], size);
        return true;
    };
    CHECK(!Lz11ArchiveFiles(readPlain, 0, (u32)lzPlain.size(), wanted, files, error));
    CHECK(error == "not a layout archive");
}

static void TestCursor(void)
{
    CHECK(BagMoveCursor(0, -1, 9) == 8);
    CHECK(BagMoveCursor(8, 1, 9) == 0);
    CHECK(BagMoveCursor(3, 1, 9) == 4);
    CHECK(BagMoveCursor(5, 1, 0) == 0);
    CHECK(BagListTop(0, 3, 5) == 0);        // short list: never scrolls
    CHECK(BagListTop(0, 4, 9) == 0);        // 5 rows: 0..4 fit
    CHECK(BagListTop(0, 5, 9) == 1);
    CHECK(BagListTop(1, 0, 9) == 0);        // wrapped to the top
    CHECK(BagListTop(0, 8, 20) == 4);
    CHECK(BagListTop(10, 12, 20) == 10);    // still visible: stays
    CHECK(BagListTop(10, 19, 20) == 15);    // never past the end
    CHECK(BagListTop(0, 3, 8, 8) == 0 && BagListTop(0, 8, 9, 8) == 1);  // other row counts
}

// --- A fake of the game's field Bag ---

struct FakeBag
{
    BagGame g;
    std::vector<std::vector<BagItem>> pockets;
    std::vector<int> cursorOf, scrollOf;    // per pocket, as the game remembers
    int busy = 0;                           // frames of Busy before the next state shows
    BagMode after = BagMode::List;
    std::vector<int> queue;                 // states after each A in a message: modes
    u16 held[6] = {};
    int lastPicked = -1;
    u8 pending = 0;                         // Use or Give chosen in the menu
    bool ignoreTaps = false;
    bool closed = false;
    int away = 0;                           // frames the game spends on another screen (a TM's move list)
    BagGame saved;                          // the Bag while it is away
    int commands = 0;
    std::vector<BagCmd> log;
    // A pocket change as the game does it (trailer recordings): the tab is the new one at once, the
    // list empty for `loadFrames` while it builds the new one, in its list mode (scroll 0: it looks
    // settled) or, with `loadBusy`, as Busy. 0: the new list at once.
    int loadFrames = 0;
    bool loadBusy = false;
    int loading = 0;
    bool wrap = true;                       // the cursor goes round at the ends (the game's does); false: it stays

    FakeBag()
    {
        pockets.resize(BagTabCount);
        cursorOf.assign(BagTabCount, 0);
        scrollOf.assign(BagTabCount, 0);
        for (int i = 0; i < 12; i++)
            pockets[1].push_back(BagItem{ (u16)(17 + i), (u16)(i + 1), false });
        pockets[2].push_back(BagItem{ 217, 1, false });     // Quick Claw
        pockets[2].push_back(BagItem{ 78, 3, false });      // Escape Rope
        pockets[3].push_back(BagItem{ 328, 1, false });     // TM01
        held[3] = 217;
        Show(1);
        g.mode = BagMode::List;
    }

    void Show(int tab)
    {
        g.tab = tab;
        g.items = pockets[tab];
        // As ReadBagGame finds it from the slot pointers (BagListPocket).
        g.listPocket = g.items.empty() ? -1 : BagTabPocket(tab);
        g.visible = (int)g.items.size() < 7 ? (int)g.items.size() : 7;
        g.cursorRow = cursorOf[tab];
        g.scroll = scrollOf[tab];
    }

    void Save(void)
    {
        cursorOf[g.tab] = g.cursorRow;
        scrollOf[g.tab] = g.scroll;
    }

    void Move(int delta)
    {
        const int n = (int)g.items.size();
        if (!wrap && (g.Index() + delta < 0 || g.Index() + delta >= n))
            return;
        int index = (g.Index() + delta + n) % n;
        // The game keeps the cursor on row 3 while it can scroll.
        int scroll = index - 3;
        if (scroll < 0) scroll = 0;
        if (scroll > n - g.visible) scroll = n - g.visible;
        g.scroll = scroll;
        g.cursorRow = index - scroll;
        Save();
    }

    void Then(BagMode mode, int frames = 3)
    {
        busy = frames;
        after = mode;
        g.mode = BagMode::Busy;
    }

    void OpenMenu(void)
    {
        const BagItem &it = g.items[g.Index()];
        g.item = it.id;
        g.commands.clear();
        if (g.tab == 1 || g.tab == 3 || it.id == 78)
            g.commands.push_back(BagCommand::Use);
        if (g.tab != 3)
            g.commands.push_back(BagCommand::Give);
        g.commands.push_back(BagCommand::FreeSpace);
        g.commands.push_back(BagCommand::Cancel);
        Then(BagMode::Menu);
    }

    void Apply(const BagCmd &c)
    {
        log.push_back(c);
        commands++;
        if (ignoreTaps)
            return;
        switch (c.step)
        {
        case BagStep::TapTab:
            if (g.mode == BagMode::List && loadFrames > 0)
            {
                g.tab = c.arg;
                g.items.clear();
                g.listPocket = -1;
                g.visible = g.cursorRow = 0;
                g.scroll = loadBusy ? -1 : 0;
                g.mode = loadBusy ? BagMode::Busy : BagMode::List;
                loading = loadFrames;
            }
            else if (g.mode == BagMode::List)
            {
                Show(c.arg);
                g.scroll = -1;  // slides in
                Then(BagMode::List);
            }
            break;
        case BagStep::TapRow:
            if (g.mode == BagMode::List && c.arg <= g.visible)
            {
                g.cursorRow = c.arg - 1;
                Save();
                OpenMenu();
            }
            break;
        case BagStep::PressUp:
        case BagStep::PressDown:
            if (g.mode == BagMode::List)
                Move(c.step == BagStep::PressUp ? -1 : 1);
            break;
        case BagStep::TapMenu:
        {
            if (g.mode != BagMode::Menu)
                break;
            const int entry = (int)g.commands.size() - c.arg;
            const u8 cmd = g.commands[entry];
            g.commands.clear();
            if (cmd == BagCommand::Cancel)
                Then(BagMode::List);
            else if (cmd == BagCommand::FreeSpace)
            {
                // Out of its pocket into the Free Space; a message, then the list.
                const BagItem it = g.items[g.Index()];
                pockets[g.tab].erase(pockets[g.tab].begin() + g.Index());
                pockets[6].push_back(it);
                Show(g.tab);
                if (g.Index() >= (int)g.items.size())
                    g.cursorRow = g.scroll = 0;
                queue = { (int)BagMode::List };
                Then(BagMode::Message);
            }
            else if (cmd == BagCommand::Use || cmd == BagCommand::Give)
            {
                g.partyCursor = 0;
                pending = cmd;
                Then(BagMode::Pick);
            }
            break;
        }
        case BagStep::TapParty:
            if (g.mode != BagMode::Pick)
                break;
            if (g.partyCursor != c.arg)
            {
                g.partyCursor = c.arg;
                break;
            }
            {
                const bool give = pending == BagCommand::Give;
                lastPicked = c.arg;
                // Use: message, then back to the pick. Give: message, then
                // the list; over a held item a question first.
                queue.clear();
                if (BagItemKindOf(g.item) == BagItemKind::Tm)
                    // "You booted up the TM." ... then the move-forget
                    // screen, and back with "did not learn".
                    queue = { (int)BagMode::Message, -1, (int)BagMode::List };
                else if (give && held[c.arg] != 0)
                    queue = { (int)BagMode::Menu };     // Yes / No after the message
                else
                    queue = { (int)(give ? BagMode::List : BagMode::Pick) };
                if (give && held[c.arg] == 0)
                    held[c.arg] = g.item;
                Then(BagMode::Message);
            }
            break;
        case BagStep::PressA:
            if (g.mode == BagMode::Message && !queue.empty())
            {
                const int nextValue = queue.front();
                const BagMode next = (BagMode)nextValue;
                queue.erase(queue.begin());
                if (nextValue < 0)
                {
                    saved = g;
                    saved.mode = BagMode::Message;
                    g = BagGame();
                    away = 60;
                }
                else if (next == BagMode::Menu)
                {
                    g.commands = { BagCommand::Yes, BagCommand::No };
                    Then(BagMode::Menu);
                }
                else
                    Then(next);
            }
            break;
        case BagStep::TapYes:
        case BagStep::TapNo:
            if (g.YesNo())
            {
                if (c.step == BagStep::TapYes)
                    held[lastPicked] = g.item;
                g.commands.clear();
                queue = { (int)BagMode::List };
                Then(BagMode::Message);
            }
            break;
        case BagStep::PressB:
            if (g.mode == BagMode::Menu || g.mode == BagMode::Pick)
            {
                g.commands.clear();
                Then(BagMode::List);
            }
            break;
        case BagStep::TapBack:
            if (g.mode == BagMode::List)
                closed = true;
            break;
        case BagStep::None:
            break;
        }
    }

    // One frame of the game.
    void Frame(void)
    {
        if (closed)
        {
            g = BagGame();
            return;
        }
        if (away > 0)
        {
            if (--away == 0)
                g = saved;
            return;
        }
        if (loading > 0 && --loading == 0)
        {
            Show(g.tab);
            g.mode = BagMode::List;
        }
        if (busy > 0 && --busy == 0)
        {
            g.mode = after;
            if (g.scroll < 0)
                g.scroll = scrollOf[g.tab];
        }
    }
};

static void PrintLog(const std::vector<std::string> &log)
{
    for (const std::string &l : log)
        std::printf("    %s\n", l.c_str());
}

// Runs the driver until it is idle; each command takes `actionFrames`
// frames in the action layer. Returns true if it ended without failure; the
// driver's log is printed if that isn't what the test `expects`.
static bool Run(BagDriver &d, FakeBag &f, bool expects = true, u32 maxFrames = 2000, int actionFrames = 8)
{
    std::vector<std::string> log;
    int running = 0;
    for (u32 i = 0; i < maxFrames && d.Busy(); i++)
    {
        f.Frame();
        const BagCmd cmd = d.Update(f.g, running > 0, log);
        if (running > 0)
            running--;
        if (cmd.step != BagStep::None)
        {
            CHECK(BagAction(cmd) != nullptr);
            f.Apply(cmd);
            running = actionFrames;
        }
    }
    const bool ok = !d.Busy() && d.Failure().empty();
    if (ok != expects)
        PrintLog(log);
    return ok;
}

static int Count(const FakeBag &f, BagStep step)
{
    int n = 0;
    for (const BagCmd &c : f.log)
        n += c.step == step;
    return n;
}

static void TestDriver(void)
{
    // Pocket switch: one tab tap, done once the list has settled.
    {
        FakeBag f;
        BagDriver d;
        d.Tab(2);
        CHECK(Run(d, f));
        CHECK(f.g.tab == 2 && f.commands == 1 && f.log[0] == (BagCmd{ BagStep::TapTab, 2 }));
        const u32 finished = d.Finished();
        d.Tab(2);   // already there: nothing to do
        CHECK(Run(d, f));
        CHECK(f.commands == 1 && d.Finished() == finished + 1);
    }
    // Open an item in the window: one row tap.
    {
        FakeBag f;
        BagDriver d;
        d.Open(4, f.g.items[4].id);
        CHECK(Run(d, f));
        CHECK(f.g.mode == BagMode::Menu && f.g.item == 21);
        CHECK(f.commands == 1 && f.log[0] == (BagCmd{ BagStep::TapRow, 5 }));
    }
    // Below the window: down until it is in, then the row (in a pocket of 30: the short way is straight on).
    {
        FakeBag f;
        for (int i = 12; i < 30; i++)
            f.pockets[1].push_back(BagItem{ (u16)(17 + i), 1, false });
        f.Show(1);
        BagDriver d;
        d.Open(10, f.g.items[10].id);
        CHECK(Run(d, f));
        CHECK(f.g.mode == BagMode::Menu && f.g.item == 27);
        CHECK(Count(f, BagStep::PressDown) > 0 && Count(f, BagStep::PressUp) == 0);
        CHECK(f.log.back().step == BagStep::TapRow);
        // Then back up to the first item: presses up.
        BagDriver d2;
        f.Apply(BagCmd{ BagStep::PressB, 0 });
        for (int i = 0; i < 5; i++) f.Frame();
        f.log.clear();
        d2.Open(0, 17);
        CHECK(Run(d2, f));
        CHECK(f.g.item == 17 && Count(f, BagStep::PressUp) > 0 && Count(f, BagStep::PressDown) == 0);
    }
    // Stars Deluxe: the game's list goes round, so the short way: from the first row the last of 30 is one Up, and back one
    // Down (on the device the last of 100 TMs took 99 Downs, 25 s). In a list that doesn't go round, straight on after the
    // one press that went nowhere.
    {
        FakeBag f;
        for (int i = 12; i < 30; i++)
            f.pockets[1].push_back(BagItem{ (u16)(17 + i), 1, false });
        f.Show(1);
        BagDriver d;
        d.Open(29, 46);
        CHECK(Run(d, f));
        CHECK(f.g.item == 46 && Count(f, BagStep::PressUp) == 1 && Count(f, BagStep::PressDown) == 0);
        const auto back = [&f] {
            f.Apply(BagCmd{ BagStep::PressB, 0 });
            for (int i = 0; i < 5; i++) f.Frame();
            f.log.clear();
        };
        back();
        d.Open(0, 17);
        CHECK(Run(d, f));
        CHECK(f.g.item == 17 && Count(f, BagStep::PressDown) == 1 && Count(f, BagStep::PressUp) == 0);
        back();
        f.wrap = false;
        d.Open(29, 46);
        CHECK(Run(d, f));
        CHECK(f.g.item == 46 && Count(f, BagStep::PressUp) == 1 && Count(f, BagStep::PressDown) > 20);
    }
    // The list changed under the native cursor: refuse, don't open another item.
    {
        FakeBag f;
        BagDriver d;
        d.Open(2, 999);
        CHECK(!Run(d, f, false));
        CHECK(f.commands == 0 && d.Failure().find("isn't where it was") != std::string::npos);
    }
    // Use: menu entry 0 of 4 is position 4; the pick taps twice (cursor, then
    // choose) for slot 4, once for the slot under the cursor; messages: A.
    {
        FakeBag f;
        BagDriver d;
        d.Open(0, 17);
        CHECK(Run(d, f));
        d.Choose(0);
        CHECK(Run(d, f));
        CHECK(f.log.back() == (BagCmd{ BagStep::TapMenu, 4 }));
        CHECK(f.g.mode == BagMode::Pick);
        d.Pick(3);
        CHECK(Run(d, f));
        CHECK(Count(f, BagStep::TapParty) == 2 && f.lastPicked == 3);
        CHECK(f.g.mode == BagMode::Message);
        d.Advance();
        CHECK(Run(d, f));
        CHECK(f.g.mode == BagMode::Pick && Count(f, BagStep::PressA) == 1);
        // Slot under the cursor (still 3): one tap.
        d.Pick(3);
        CHECK(Run(d, f));
        CHECK(Count(f, BagStep::TapParty) == 3);
        d.Advance();
        CHECK(Run(d, f));
        d.Cancel();     // B back to the list
        CHECK(Run(d, f));
        CHECK(f.g.mode == BagMode::List && f.log.back().step == BagStep::PressB);
    }
    // Give over a held item: message, Yes / No, message, list.
    {
        FakeBag f;
        BagDriver d;
        d.Tab(2);
        CHECK(Run(d, f));
        d.Open(1, 78);
        CHECK(Run(d, f));
        CHECK(f.g.commands.size() == 4);
        d.Choose(1);    // Give: 3rd from the bottom
        CHECK(Run(d, f));
        CHECK(f.log.back() == (BagCmd{ BagStep::TapMenu, 3 }));
        d.Pick(3);      // holds Quick Claw
        CHECK(Run(d, f));
        d.Advance();
        CHECK(Run(d, f));
        CHECK(f.g.YesNo());
        d.Answer(true);
        CHECK(Run(d, f));
        CHECK(f.log.back().step == BagStep::TapYes && f.held[3] == 78);
        d.Advance();
        CHECK(Run(d, f));
        CHECK(f.g.mode == BagMode::List);
    }
    // The pick, or the Yes / No, is about another item by the time the answer gets there: nothing is tapped, and it says so.
    for (bool same : { true, false })
    {
        FakeBag f;
        BagDriver d;
        d.Open(0, 17);
        CHECK(Run(d, f));
        d.Choose(0);
        CHECK(Run(d, f));
        CHECK(f.g.mode == BagMode::Pick && f.g.item == 17);
        d.Pick(3, same ? 17 : 18);
        CHECK(Run(d, f));
        CHECK(Count(f, BagStep::TapParty) == (same ? 2 : 0) && d.ChoiceChanged() == !same);
        CHECK(f.g.mode == (same ? BagMode::Message : BagMode::Pick));
    }
    for (bool same : { true, false })
    {
        FakeBag f;
        BagDriver d;
        d.Tab(2);
        CHECK(Run(d, f));
        d.Open(1, 78);
        CHECK(Run(d, f));
        d.Choose(1);
        CHECK(Run(d, f));
        d.Pick(3, 78);
        CHECK(Run(d, f));
        d.Advance();
        CHECK(Run(d, f));
        CHECK(f.g.YesNo() && f.g.item == 78);
        d.Answer(true, same ? 78 : 79);
        CHECK(Run(d, f));
        CHECK(Count(f, BagStep::TapYes) == (same ? 1 : 0) && d.ChoiceChanged() == !same && (f.held[3] == 78) == same);
    }
    // Cancel from the item menu taps its last entry (Cancel); Close taps back.
    {
        FakeBag f;
        BagDriver d;
        d.Open(1, 18);
        CHECK(Run(d, f));
        d.Cancel();
        CHECK(Run(d, f));
        CHECK(f.log.back() == (BagCmd{ BagStep::TapMenu, 1 }) && f.g.mode == BagMode::List);
        d.Close();
        CHECK(Run(d, f));
        CHECK(f.closed && f.log.back().step == BagStep::TapBack);
    }
    // Stars Deluxe: Cancel once (a B kept while the item menu came up, Bag.cpp): one press of the game's B, never the menu's
    // Cancel entry, and nothing after it, also when the game doesn't go back to the list.
    {
        FakeBag f;
        BagDriver d;
        d.Open(1, 18);
        CHECK(Run(d, f));
        f.log.clear();
        d.Cancel(true);
        CHECK(Run(d, f));
        CHECK(f.log.size() == 1 && f.log[0].step == BagStep::PressB && f.g.mode == BagMode::List);
        d.Open(1, 18);
        CHECK(Run(d, f));
        f.ignoreTaps = true;
        f.log.clear();
        d.Cancel(true);
        CHECK(Run(d, f));
        CHECK(f.log.size() == 1 && f.log[0].step == BagStep::PressB && d.Failure().empty());
        f.ignoreTaps = false;
        // Not in an item menu (the list, a Yes / No): nothing at all.
        f.Apply(BagCmd{ BagStep::PressB, 0 });
        for (int i = 0; i < 5; i++) f.Frame();
        f.log.clear();
        d.Cancel(true);
        CHECK(Run(d, f));
        CHECK(f.log.empty());
    }
    // A game that ignores the taps: a few tries, then a failure, no endless tapping.
    {
        FakeBag f;
        f.ignoreTaps = true;
        BagDriver d;
        d.Tab(3);
        CHECK(!Run(d, f, false));
        CHECK(f.commands == 3 && !d.Failure().empty());
        d.Open(0, 17);
        f.commands = 0;
        CHECK(!Run(d, f, false, 5000));
        CHECK(f.commands > 0 && f.commands <= (int)BagDriver::MaxCommands);
    }
    // Not where the goal starts (pick asked for in the list): fails at once.
    {
        FakeBag f;
        BagDriver d;
        d.Pick(2);
        CHECK(!Run(d, f, false));
        CHECK(f.commands == 0);
    }
    // The Bag closes under a goal: fails.
    {
        FakeBag f;
        BagDriver d;
        d.Open(0, 17);
        f.closed = true;
        CHECK(!Run(d, f, false));
        CHECK(d.Failure().find("gone") != std::string::npos);
    }
    // A TM: Use, pick, messages, then the game leaves the Bag for its
    // move-forget screen. The goal that was running then is done, not
    // failed; back in the Bag, the message and the list follow.
    {
        FakeBag f;
        BagDriver d;
        d.Tab(3);
        CHECK(Run(d, f));
        d.Open(0, 328);
        CHECK(Run(d, f));
        CHECK(f.g.commands.size() == 3 && f.g.commands[0] == BagCommand::Use);
        d.Choose(0);
        CHECK(Run(d, f));
        CHECK(f.log.back() == (BagCmd{ BagStep::TapMenu, 3 }) && f.g.mode == BagMode::Pick);
        d.Pick(0);
        CHECK(Run(d, f));
        d.Advance();
        CHECK(Run(d, f));
        CHECK(!f.g.Valid() && f.away > 0 && d.Failure().empty());
        while (f.away > 0)
            f.Frame();
        CHECK(f.g.mode == BagMode::Message);
        d.Advance();
        CHECK(Run(d, f));
        CHECK(f.g.mode == BagMode::List && f.g.items.size() == 1);   // a TM isn't used up
    }
    // The Bag gone before any command of a goal is still a failure.
    {
        FakeBag f;
        BagDriver d;
        d.Advance();
        f.closed = true;
        CHECK(!Run(d, f, false));
        CHECK(d.Failure().find("gone") != std::string::npos);
    }
    // Move to Free Space: 2nd from the bottom, a message, the list.
    {
        FakeBag f;
        BagDriver d;
        d.Tab(2);
        CHECK(Run(d, f));
        d.Open(0, 217);
        CHECK(Run(d, f));
        CHECK(f.g.commands.size() == 3);
        d.Choose(1);
        CHECK(Run(d, f));
        CHECK(f.log.back() == (BagCmd{ BagStep::TapMenu, 2 }));
        d.Advance();
        CHECK(Run(d, f));
        CHECK(f.g.mode == BagMode::List && f.g.items.size() == 1 && f.pockets[6].size() == 1);
    }
    // Settling: the driver doesn't act on a screen that keeps changing.
    {
        BagGame g;
        g.mode = BagMode::List;
        g.tab = 1;
        g.scroll = 0;
        g.items.push_back(BagItem{ 17, 1, false });
        g.visible = 1;
        BagDriver d;
        d.Tab(2);
        std::vector<std::string> log;
        for (u32 i = 0; i < 50; i++)
        {
            g.cursorRow = (int)(i & 1);
            CHECK(d.Update(g, false, log).step == BagStep::None);
        }
        CHECK(d.Busy());
        // While an action runs, nothing either.
        g.cursorRow = 0;
        for (u32 i = 0; i < 50; i++)
            CHECK(d.Update(g, true, log).step == BagStep::None);
        BagCmd cmd;
        for (u32 i = 0; i < 20 && cmd.step == BagStep::None; i++)
            cmd = d.Update(g, false, log);
        CHECK(cmd == (BagCmd{ BagStep::TapTab, 2 }));
    }
}

// Stars Deluxe: the item menu read with no entries (BagEmptyMenu). The game's own screen (the shop's counter) after Frames; while
// the menu comes up or closes by our doing (Open, Cancel, a kept B) GraceFrames later; right after a choice ChooseFrames.
static void TestEmptyMenu(void)
{
    const u32 F = BagEmptyMenu::Frames, G = BagEmptyMenu::GraceFrames;
    CHECK(F + G <= 20);     // a handful of frames: a real other screen still hands over soon
    // Nothing of ours: Frames.
    {
        BagEmptyMenu e;
        for (u32 i = 1; i < F; i++) CHECK(!e.Update(true, BagGoal::None, false));
        CHECK(e.Update(true, BagGoal::None, false));
    }
    // 1-4 frames empty, with entries between: never, whatever the goal.
    for (BagGoal goal : { BagGoal::None, BagGoal::Open, BagGoal::Cancel, BagGoal::Follow })
        for (u32 run = 1; run <= 4; run++)
        {
            BagEmptyMenu e;
            bool handed = false;
            for (int k = 0; k < 20; k++)
            {
                for (u32 i = 0; i < run; i++) handed = handed || e.Update(true, goal, false);
                handed = handed || e.Update(false, goal, false);
            }
            CHECK(!handed && e.Count() == 0);
        }
    // Opening (Open, then idle once it is done on the empty menu), closing (Cancel), a kept B: Frames + GraceFrames, not before.
    for (int how = 0; how < 3; how++)
    {
        BagEmptyMenu e;
        bool early = false;
        for (u32 i = 1; i < F + G; i++)
        {
            const BagGoal goal = how == 0 ? (i <= 3 ? BagGoal::Open : BagGoal::None) : how == 1 ? BagGoal::Cancel : BagGoal::None;
            early = early || e.Update(true, goal, how == 2 && i <= 2);
        }
        CHECK(!early);
        CHECK(e.Update(true, BagGoal::None, false));
        // A new run starts without the grace.
        CHECK(!e.Update(false, BagGoal::None, false));
        for (u32 i = 1; i < F; i++) CHECK(!e.Update(true, BagGoal::None, false));
        CHECK(e.Update(true, BagGoal::None, false));
    }
    // Right after a choice: ChooseFrames.
    {
        BagEmptyMenu e;
        for (u32 i = 1; i < BagEmptyMenu::ChooseFrames; i++) CHECK(!e.Update(true, BagGoal::Choose, false));
        CHECK(e.Update(true, BagGoal::Choose, false));
    }
    // After Yes / No: ChooseFrames too, also once the answer is done and the menu still stands empty.
    {
        BagEmptyMenu e;
        for (u32 i = 1; i < BagEmptyMenu::ChooseFrames; i++) CHECK(!e.Update(true, i <= 5 ? BagGoal::Answer : BagGoal::None, false));
        CHECK(e.Update(true, BagGoal::None, false));
        CHECK(!e.Update(false, BagGoal::None, false));
        for (u32 i = 1; i < F; i++) CHECK(!e.Update(true, BagGoal::None, false));
        CHECK(e.Update(true, BagGoal::None, false));
    }
}

static void TestSignature(void)
{
    BagGame a;
    a.mode = BagMode::Menu;
    a.commands = { BagCommand::Use, BagCommand::Cancel };
    BagGame b = a;
    CHECK(a.Signature() == b.Signature());
    b.commands = { BagCommand::Yes, BagCommand::No };
    CHECK(a.Signature() != b.Signature());
    CHECK(b.YesNo() && !a.YesNo());
    b = a;
    b.partyCursor = 2;
    CHECK(a.Signature() != b.Signature());
    BagGame c;
    c.scroll = 3;
    c.cursorRow = 2;
    CHECK(c.Index() == 5);
    c.scroll = -1;
    CHECK(c.Index() == -1);
}

// --- The pocket read (Screens/BagRead.hpp): the copies against one read per word ---

// A fake of the game's memory in 4 KB pages, as the system call sees it: an address can be read if
// its page is mapped. Counts the system calls each way would make (a read: 1; a copy: 2 checks).
namespace FakeMemory
{
    static std::map<u32, std::vector<u8>> s_pages;
    static u32 s_calls = 0;

    static void Clear(void) { s_pages.clear(); s_calls = 0; }
    static void Map(u32 from, u32 size)
    {
        for (u32 page = from & ~0xFFFu; page < from + size; page += 0x1000)
            s_pages[page].resize(0x1000, 0);
    }
    static bool Mapped(u32 address) { return s_pages.count(address & ~0xFFFu) != 0; }
    static u8 &Byte(u32 address) { return s_pages[address & ~0xFFFu][address & 0xFFF]; }
    static void Put(u32 address, u32 v)
    {
        for (u32 i = 0; i < 4; i++)
            Byte(address + i) = (u8)(v >> (8 * i));
    }
    // Process::Read32: one check of the address, 0 if it can't be read.
    static u32 Read32(u32 address)
    {
        s_calls++;
        if (!Mapped(address) || !Mapped(address + 3))
            return 0;
        u32 v = 0;
        for (u32 i = 0; i < 4; i++)
            v |= (u32)Byte(address + i) << (8 * i);
        return v;
    }
    // Bag.cpp CopyGame: both ends checked, then one copy.
    static bool Copy(u32 address, void *out, u32 size)
    {
        if (size == 0 || size > 0x1000 || address == 0)
            return false;
        s_calls += 2;
        if (!Mapped(address) || !Mapped(address + size - 1))
            return false;
        for (u32 i = 0; i < size; i++)
            static_cast<u8 *>(out)[i] = Byte(address + i);
        return true;
    }
}

struct PocketRead
{
    bool z = false;
    std::vector<BagItem> items;
    u32 calls = 0;
};

static PocketRead ReadPocketWith(bool copies, u32 myItem, u32 slots, u32 count, bool checkZ)
{
    static BagPocketCopy copy;
    std::memset(&copy, 0xA5, sizeof(copy));    // nothing left over from the last read can pass
    BagMemory mem;
    mem.read32 = FakeMemory::Read32;
    mem.copy = copies ? FakeMemory::Copy : nullptr;
    PocketRead r;
    FakeMemory::s_calls = 0;
    ReadBagPocket(myItem, slots, count, checkZ, mem, copy, r.z, r.items);
    r.calls = FakeMemory::s_calls;
    return r;
}

static bool SameItems(const std::vector<BagItem> &a, const std::vector<BagItem> &b)
{
    if (a.size() != b.size())
        return false;
    for (size_t i = 0; i < a.size(); i++)
        if (a[i].id != b[i].id || a[i].count != b[i].count || a[i].isNew != b[i].isNew)
            return false;
    return true;
}

// Both ways on the same memory: the same result. Returns the copy way's read.
static PocketRead CheckBothWays(const char *what, u32 myItem, u32 slots, u32 count, bool checkZ)
{
    const PocketRead old = ReadPocketWith(false, myItem, slots, count, checkZ);
    const PocketRead now = ReadPocketWith(true, myItem, slots, count, checkZ);
    if (old.z != now.z || !SameItems(old.items, now.items))
        std::printf("pocket read '%s': copies %u items z %d, word by word %u items z %d\n", what,
                    (unsigned)now.items.size(), now.z, (unsigned)old.items.size(), old.z);
    CHECK(old.z == now.z);
    CHECK(SameItems(old.items, now.items));
    return now;
}

static void TestPocketRead(void)
{
    // MyItem as the game has it: the vtable, then item slots; the Items pocket's slots from +0x0F4
    // (Medicine's 60 before it), the Z-Crystals pocket at +0xD74. The frame's pointer array elsewhere.
    const u32 myItem = 0x33001208, array = 0x30400000;
    const u32 itemsPocket = myItem + 4 + 60 * 4;
    FakeMemory::Clear();
    FakeMemory::Map(myItem, BagMyItemSize + 0x40);
    FakeMemory::Map(array, BagMaxItems * 4);
    FakeMemory::Put(myItem, 0x64F3C4);
    auto slotWord = [](u32 item, u32 count, bool isNew) { return item | count << 10 | (isNew ? 1u << 30 : 0); };

    // A full pocket: 430 items (the most the frame can list), a few NEW; the Z-Crystals pocket empty.
    for (u32 i = 0; i < BagMaxItems; i++)
    {
        FakeMemory::Put(itemsPocket + i * 4, slotWord(1 + (i * 7) % 900, 1 + i % 999, i % 13 == 0));
        FakeMemory::Put(array + i * 4, itemsPocket + i * 4);
    }
    {
        const PocketRead old = ReadPocketWith(false, myItem, array, BagMaxItems, true);
        const PocketRead now = CheckBothWays("full", myItem, array, BagMaxItems, true);
        CHECK(now.items.size() == BagMaxItems && !now.z);
        CHECK(now.items[13].isNew && !now.items[14].isNew && now.items[429].id == 1 + (429 * 7) % 900);
        CHECK(old.calls == BagZPocketSlots + 2 * BagMaxItems);     // 895 system calls
        CHECK(now.calls == 4);                                       // two copies
    }
    // Fewer listed than the array holds, and the list ends at the first pointer outside MyItem.
    CheckBothWays("short", myItem, array, 100, true);
    FakeMemory::Put(array + 50 * 4, myItem + BagMyItemSize);
    CHECK(CheckBothWays("ends at a pointer outside", myItem, array, 100, true).items.size() == 50);
    FakeMemory::Put(array + 50 * 4, myItem);    // the vtable: before the item area
    CHECK(CheckBothWays("ends at the vtable", myItem, array, 100, true).items.size() == 50);
    // A pointer to MyItem's last 3 bytes passes the check: its word runs past the copy and is read.
    FakeMemory::Put(array + 50 * 4, myItem + BagMyItemSize - 1);
    FakeMemory::Put(myItem + BagMyItemSize - 4, 0x11223344);
    FakeMemory::Put(myItem + BagMyItemSize, 0x55667788);
    CHECK(CheckBothWays("pointer at the end", myItem, array, 100, true).items.size() == 100);
    FakeMemory::Put(array + 50 * 4, itemsPocket + 50 * 4);

    // An empty pocket: no entries, or no array.
    {
        const PocketRead now = CheckBothWays("empty", myItem, array, 0, true);
        CHECK(now.items.empty() && !now.z);
        CHECK(ReadPocketWith(false, myItem, array, 0, true).calls == BagZPocketSlots);
        CHECK(now.calls == 2);
        CHECK(CheckBothWays("no array", myItem, 0, 5, true).items.empty());
        // The Z-Crystals pocket open and empty: nothing is read at all.
        CHECK(CheckBothWays("empty, Z pocket open", myItem, array, 0, false).calls == 0);
    }

    // The Z-Crystals pocket: something in its 11th slot shows the tab; open, the list points into it.
    FakeMemory::Put(myItem + BagZPocketAt + 10 * 4, slotWord(807, 1, true));
    CHECK(CheckBothWays("Z pocket holds one", myItem, array, 100, true).z);
    FakeMemory::Put(myItem + BagZPocketAt + 34 * 4, slotWord(835, 1, false));
    FakeMemory::Put(myItem + BagZPocketAt + 10 * 4, 0);
    CHECK(CheckBothWays("Z pocket's last slot", myItem, array, 100, true).z);
    for (u32 i = 0; i < BagZPocketSlots; i++)
    {
        FakeMemory::Put(myItem + BagZPocketAt + i * 4, slotWord(776 + i, 1, i == 3));
        FakeMemory::Put(array + i * 4, myItem + BagZPocketAt + i * 4);
    }
    {
        const PocketRead now = CheckBothWays("Z pocket open", myItem, array, BagZPocketSlots, false);
        CHECK(!now.z && now.items.size() == BagZPocketSlots && now.items[3].isNew && now.items[34].id == 810);
    }

    // Invalid addresses: the copies fail and each part falls back to one read per word, as before.
    // A MyItem whose second page isn't there: only its vtable and first 63 slots can be read, so
    // the Items pocket's first 3 slots; the rest and the Z-Crystals pocket read as 0.
    {
        const u32 broken = 0x34000F00, brokenItems = broken + 4 + 60 * 4;
        FakeMemory::Map(broken, 0x100);
        FakeMemory::Put(broken, 0x64F3C4);
        const u32 brokenArray = 0x34400000;
        FakeMemory::Map(brokenArray, BagMaxItems * 4);
        for (u32 i = 0; i < BagMaxItems; i++)
        {
            if (i < 3)
                FakeMemory::Put(brokenItems + i * 4, slotWord(17 + i, 5, false));
            FakeMemory::Put(brokenArray + i * 4, brokenItems + i * 4);
        }
        const PocketRead now = CheckBothWays("MyItem's end unmapped", broken, brokenArray, BagMaxItems, true);
        CHECK(now.items.size() == BagMaxItems && !now.z);
        CHECK(now.items[2].id == 19 && now.items[2].count == 5);
        CHECK(now.items[3].id == 0 && now.items[429].id == 0);  // 0, as Process::Read32 leaves it
        // The failed copy (2), then word by word in MyItem (35 + 430), and the array copied (2).
        CHECK(now.calls == 2 + BagZPocketSlots + BagMaxItems + 2);
    }
    // MyItem nowhere at all.
    CHECK(CheckBothWays("MyItem unmapped", 0x3F000008, array, BagMaxItems, true).items.empty());
    // The pointer array unmapped, or running into a page that isn't there.
    CHECK(CheckBothWays("array unmapped", myItem, 0x3E000000, 100, true).items.empty());
    {
        const u32 tail = 0x3D000000 - 40 * 4;     // 40 pointers before an unmapped page
        FakeMemory::Map(tail, 40 * 4);
        for (u32 i = 0; i < 40; i++)
            FakeMemory::Put(tail + i * 4, itemsPocket + i * 4);
        CHECK(CheckBothWays("array runs off its page", myItem, tail, 100, true).items.size() == 40);
    }
    // MyItem at the very top of the address space: no copy past 4 GB.
    CHECK(CheckBothWays("MyItem at the top", 0xFFFFF800, array, 10, true).items.empty());
    FakeMemory::Clear();
}

// --- Stars Deluxe: the next pocket's rows from MyItem (Screens/BagRead.hpp) ---

// BagState as Party.cpp's ReadBag fills it: the pocket table's pointers (docs/OFFSETS.md) and capacities.
static BagState PocketTable(u32 myItem)
{
    static const u32 at[(int)Pocket::Count] = { 0xB78, 0x004, 0x9C8, 0xC68, 0x6B0, 0xD74, 0xE00 };
    static const u16 slots[(int)Pocket::Count] = { 60, 427, 108, 67, 198, 35, 11 };
    BagState bag;
    bag.valid = true;
    bag.myItem = myItem;
    for (int p = 0; p < (int)Pocket::Count; p++)
    {
        bag.pocket[p] = myItem + at[p];
        bag.capacity[p] = slots[p];
    }
    return bag;
}

static void TestPocketRows(void)
{
    // Tabs to pockets: Rotom Powers first, the Free Space a view over the others, Z-Crystals last.
    CHECK(BagTabPocket(0) == (int)Pocket::RotomPowers && BagTabPocket(1) == (int)Pocket::Medicine);
    CHECK(BagTabPocket(2) == (int)Pocket::Items && BagTabPocket(3) == (int)Pocket::TMs);
    CHECK(BagTabPocket(4) == (int)Pocket::Berries && BagTabPocket(5) == (int)Pocket::KeyItems);
    CHECK(BagTabPocket(6) == -1 && BagTabPocket(7) == (int)Pocket::ZCrystals);
    CHECK(BagTabPocket(-1) == -1 && BagTabPocket(8) == -1);

    const u32 myItem = 0x33011930, array = 0x30400000;
    const BagState bag = PocketTable(myItem);
    // The pockets, onto the same MyItem and onto another one (only the offsets count).
    const BagPockets pockets = BagPocketsFor(bag, myItem);
    CHECK(pockets.valid && pockets.first[(int)Pocket::Medicine] == myItem + 0xB78 && pockets.slots[(int)Pocket::Items] == 427);
    const BagPockets moved = BagPocketsFor(bag, 0x34000008);
    CHECK(moved.valid && moved.first[(int)Pocket::RotomPowers] == 0x34000008 + 0xE00);
    CHECK(!BagPocketsFor(BagState(), myItem).valid);
    CHECK(!BagPocketsFor(bag, 0).valid);
    {
        BagState out = bag;
        out.capacity[(int)Pocket::RotomPowers] = 12;    // past the pocket table
        CHECK(!BagPocketsFor(out, myItem).valid);
        out = bag;
        out.pocket[(int)Pocket::Items] = myItem;        // the vtable
        CHECK(!BagPocketsFor(out, myItem).valid);
    }

    FakeMemory::Clear();
    FakeMemory::Map(myItem, BagMyItemSize + 0x40);
    FakeMemory::Map(array, BagMaxItems * 4);
    FakeMemory::Put(myItem, 0x64F3C4);
    auto slotWord = [](u32 item, u32 count, bool isNew, u32 freeSpace = 0) { return item | count << 10 | freeSpace << 20 | (isNew ? 1u << 30 : 0); };
    const u32 medicine = pockets.first[(int)Pocket::Medicine], items = pockets.first[(int)Pocket::Items];
    // Medicine: Potion x9, an empty slot, Antidote used up (count 0, kept in place), Burn Heal x3 NEW,
    // Fresh Water x1 in the last slot.
    FakeMemory::Put(medicine + 0 * 4, slotWord(17, 9, false));
    FakeMemory::Put(medicine + 2 * 4, slotWord(18, 0, false));
    FakeMemory::Put(medicine + 3 * 4, slotWord(19, 3, true));
    FakeMemory::Put(medicine + 59 * 4, slotWord(30, 1, false));
    FakeMemory::Put(items + 0 * 4, slotWord(4, 37, false));
    FakeMemory::Put(items + 1 * 4, slotWord(78, 3, false));
    BagMemory mem;
    mem.read32 = FakeMemory::Read32;
    mem.copy = FakeMemory::Copy;
    static u32 scratch[BagMaxItems];
    std::vector<BagItem> rows;
    CHECK(BagPocketRows(1, pockets, mem, scratch, rows));
    CHECK(rows.size() == 3 && rows[0].id == 17 && rows[0].count == 9 && rows[1].id == 19 && rows[1].isNew && rows[2].id == 30);
    CHECK(BagPocketRows(2, pockets, mem, scratch, rows) && rows.size() == 2 && rows[1].id == 78);
    CHECK(BagPocketRows(0, pockets, mem, scratch, rows) && rows.empty());     // Rotom Powers: nothing
    // The game's list as ReadBagGame reads it, for the same pocket: the same items, and it lies in
    // the Medicine pocket.
    {
        FakeMemory::Put(array + 0, medicine);
        FakeMemory::Put(array + 4, medicine + 3 * 4);
        FakeMemory::Put(array + 8, medicine + 59 * 4);
        static BagPocketCopy copy;
        bool z = false;
        std::vector<BagItem> game;
        u32 lowest = 1, highest = 1;
        ReadBagPocket(myItem, array, 3, true, mem, copy, z, game, &lowest, &highest);
        CHECK(lowest == medicine && highest == medicine + 59 * 4);
        CHECK(BagListPocket(lowest, highest, game.size(), pockets) == (int)Pocket::Medicine);
        CHECK(BagPocketRows(1, pockets, mem, scratch, rows) && BagSameRowItems(rows, game));
        // Out of order, it isn't the same.
        FakeMemory::Put(array + 0, medicine + 3 * 4);
        FakeMemory::Put(array + 4, medicine);
        game.clear();
        ReadBagPocket(myItem, array, 3, true, mem, copy, z, game, &lowest, &highest);
        CHECK(!BagSameRowItems(rows, game));
        // Slots from two pockets (the Free Space): none; nothing listed: none, and 0 / 0.
        FakeMemory::Put(array + 8, items + 4);
        game.clear();
        ReadBagPocket(myItem, array, 3, true, mem, copy, z, game, &lowest, &highest);
        CHECK(BagListPocket(lowest, highest, game.size(), pockets) == -1);
        game.clear();
        ReadBagPocket(myItem, array, 0, true, mem, copy, z, game, &lowest, &highest);
        CHECK(lowest == 0 && highest == 0 && BagListPocket(lowest, highest, game.size(), pockets) == -1);
        CHECK(BagListPocket(medicine, medicine, 1, BagPockets()) == -1);
    }
    // Not known, so not predicted (and `rows` left as it was): the Free Space tab; a pocket with a slot
    // in the Free Space; pockets not read; no copy; MyItem not there.
    rows.assign(1, BagItem{ 999, 1, false });
    CHECK(!BagPocketRows(6, pockets, mem, scratch, rows));
    FakeMemory::Put(medicine + 10 * 4, slotWord(22, 5, false, 1));
    CHECK(!BagPocketRows(1, pockets, mem, scratch, rows));
    CHECK(BagPocketRows(2, pockets, mem, scratch, rows) && rows.size() == 2);  // the other pockets still are
    rows.assign(1, BagItem{ 999, 1, false });
    CHECK(!BagPocketRows(2, BagPockets(), mem, scratch, rows));
    BagMemory words;
    words.read32 = FakeMemory::Read32;
    CHECK(!BagPocketRows(2, pockets, words, scratch, rows));
    CHECK(!BagPocketRows(2, moved, mem, scratch, rows));
    CHECK(rows.size() == 1 && rows[0].id == 999);
    FakeMemory::Clear();
}

// --- Stars Deluxe: a pocket change (BagTurn) against the fake Bag ---

static bool SameIds(const std::vector<BagItem> &a, const std::vector<BagItem> &b)
{
    return BagSameRowItems(a, b);
}

// The pocket-change part of Bag.cpp, frame by frame in its order: the turn's Update with the game's
// read, the driver, then input (SwitchTab: driver.Tab and BagTurn::Begin, Predict where the rows are
// known; HandleInput: a Left / Right while the pocket loads turns to the next one at once).
struct TurnRig
{
    FakeBag f;
    BagDriver d;
    BagTurn turn;
    u32 frame = 1000;
    int running = 0;
    int wantTab = -1;
    bool predict = false;               // the new pocket's rows are known (a pocket that matched before)
    std::vector<int> switched;          // tabs SwitchTab turned to
    std::vector<std::string> log;
    BagTurn::Event last = BagTurn::Event::None;
    bool sawEmpty = false;              // a frame with the game on the new pocket and its list still empty
    int mixed = 0;                      // frames whose view (BagShowPocket) wasn't of one pocket

    // What Bag.cpp's Publish shows this frame (BagShowPocket): rows drawn under a pocket's name are that
    // pocket's, and go by it (v.tab); rows of another pocket are only ever marked as leaving.
    void CheckShown(void)
    {
        BagView v;
        BagShowPocket(turn, f.g, 0, 0, -1, v);
        const int heading = v.wantTab >= 0 ? v.wantTab : v.tab;
        bool ok = v.turning ? turn.Active() && v.wantTab == turn.Target() && v.tab != v.wantTab : heading == v.tab;
        if (!v.turning && heading >= 0)
            for (const BagItem &i : v.items)
            {
                bool in = false;
                for (const BagItem &p : f.pockets[heading]) in = in || p.id == i.id;
                ok = ok && in;
            }
        mixed += !ok;
    }

    TurnRig(int loadFrames, bool loadBusy = false)
    {
        f.loadFrames = loadFrames;
        f.loadBusy = loadBusy;
    }

    void Switch(int delta)
    {
        const int from = wantTab >= 0 ? wantTab : f.g.tab, tabs = f.g.tabs;
        const int to = ((from + delta) % tabs + tabs) % tabs;
        wantTab = to;
        d.Tab(to, turn.Active() || d.Goal() == BagGoal::Tab);
        if (turn.Active())
            turn.Begin(to, BagTabPocket(to), turn.Rows(), turn.RowsTab(), turn.Cursor(), turn.Top(), frame);
        else
            turn.Begin(to, BagTabPocket(to), f.g.items, f.g.tab, 0, 0, frame);
        if (predict)
            turn.Predict(f.pockets[to], -1, BagListRows);
        switched.push_back(to);
    }

    const std::vector<BagItem> &Shown(void) const { return turn.Active() ? turn.Rows() : f.g.items; }

    // One frame; `press`: a Left (-1) / Right (1) this frame.
    void Step(int press = 0)
    {
        frame++;
        f.Frame();
        last = turn.Update(f.g, d.Goal() == BagGoal::Tab, frame);
        const bool wasBusy = d.Busy();
        const BagCmd cmd = d.Update(f.g, running > 0, log);
        if (running > 0)
            running--;
        if (cmd.step != BagStep::None)
        {
            f.Apply(cmd);
            running = 8;
        }
        if (wasBusy && !d.Busy())
            wantTab = -1;
        sawEmpty = sawEmpty || (turn.Active() && f.g.tab == turn.Target() && f.g.items.empty());
        CheckShown();
        if (press != 0 && (turn.Active() || d.Goal() == BagGoal::Tab || !d.Busy()))
            Switch(press);
    }
};

static void TestTurn(void)
{
    // The bare turn: its rows until the game's list for the new pocket is in.
    {
        BagTurn t;
        CHECK(!t.Active() && t.Update(BagGame(), false, 0) == BagTurn::Event::None);
        std::vector<BagItem> old = { BagItem{ 17, 9, false }, BagItem{ 18, 2, false } };
        t.Begin(2, (int)Pocket::Items, old, 1, 1, 0, 100);
        CHECK(t.Active() && t.Target() == 2 && !t.Predicted() && SameIds(t.Rows(), old) && t.Cursor() == 1);
        CHECK(t.RowsTab() == 1);    // the old rows are still the Medicine's
        BagGame g;
        g.mode = BagMode::List;
        g.tab = 2;
        g.scroll = 0;
        // Empty: not in, however long it stays the same, until EmptyFrames on the new pocket.
        u32 f = 101;
        for (; f < 101 + BagTurn::EmptyFrames; f++)
            CHECK(t.Update(g, false, f) == BagTurn::Event::None);
        CHECK(t.Update(g, false, f) == BagTurn::Event::In && !t.Active());
        // A list of that pocket: in once it has looked the same for SettleFrames.
        t.Begin(2, (int)Pocket::Items, old, 1, 0, 0, 200);
        g.items = { BagItem{ 4, 37, false } };
        g.listPocket = (int)Pocket::Items;
        CHECK(t.Update(g, true, 201) == BagTurn::Event::None);
        g.items.push_back(BagItem{ 78, 3, false });     // still coming in
        CHECK(t.Update(g, true, 202) == BagTurn::Event::None);
        CHECK(t.Update(g, true, 203) == BagTurn::Event::None);
        CHECK(t.Update(g, true, 204) == BagTurn::Event::In);
        // A list from another pocket (the old one, still there): only after EmptyFrames.
        t.Begin(2, (int)Pocket::Items, old, 1, 0, 0, 300);
        g.listPocket = (int)Pocket::Medicine;
        for (f = 301; f < 301 + BagTurn::EmptyFrames; f++)
            CHECK(t.Update(g, true, f) == BagTurn::Event::None);
        CHECK(t.Update(g, true, f) == BagTurn::Event::In);
        // Not a settled list: the game Busy, or its window still scrolling.
        t.Begin(2, (int)Pocket::Items, old, 1, 0, 0, 400);
        g.listPocket = (int)Pocket::Items;
        g.mode = BagMode::Busy;
        for (f = 401; f < 410; f++) CHECK(t.Update(g, true, f) == BagTurn::Event::None);
        g.mode = BagMode::List;
        g.scroll = -1;
        for (; f < 420; f++) CHECK(t.Update(g, true, f) == BagTurn::Event::None);
        g.scroll = 0;
        CHECK(t.Update(g, true, f++) == BagTurn::Event::None && t.Update(g, true, f++) == BagTurn::Event::None);
        CHECK(t.Update(g, true, f++) == BagTurn::Event::In);
        // The Free Space (no pocket of its own): a list other than the one we came from.
        t.Begin(6, -1, old, 1, 0, 0, 500);
        g.tab = 6;
        g.items = old;
        g.listPocket = (int)Pocket::Medicine;
        for (f = 501; f < 510; f++) CHECK(t.Update(g, true, f) == BagTurn::Event::None);
        g.items = { BagItem{ 217, 1, false } };
        g.listPocket = (int)Pocket::Items;
        CHECK(t.Update(g, true, f++) == BagTurn::Event::None && t.Update(g, true, f++) == BagTurn::Event::None);
        CHECK(t.Update(g, true, f++) == BagTurn::Event::In);
        // Predicted: the new rows and the pocket's own cursor at once, the first row if unknown or past the end.
        t.Begin(1, (int)Pocket::Medicine, old, 2, 1, 0, 600);
        CHECK(t.RowsTab() == 2);
        std::vector<BagItem> med(12);
        for (int i = 0; i < 12; i++) med[i] = BagItem{ (u16)(17 + i), 1, false };
        t.Predict(med, 9, BagListRows);
        CHECK(t.Predicted() && SameIds(t.Rows(), med) && t.Cursor() == 9 && t.Top() == 5 && t.RowsTab() == 1);
        t.Predict(med, 12, BagListRows);
        CHECK(t.Cursor() == 0 && t.Top() == 0);
        t.Predict(med, -1, BagListRows);
        CHECK(t.Cursor() == 0);
        // Lost: the Bag gone; the driver gave up with the game elsewhere; too long.
        g.tab = 2;
        CHECK(t.Update(g, true, 601) == BagTurn::Event::None);
        CHECK(t.Update(g, false, 602) == BagTurn::Event::Lost && !t.Active());
        t.Begin(1, (int)Pocket::Medicine, old, 2, 0, 0, 700);
        CHECK(t.Update(BagGame(), true, 701) == BagTurn::Event::Lost);
        t.Begin(1, (int)Pocket::Medicine, old, 2, 0, 0, 800);
        CHECK(t.Update(g, true, 800 + BagTurn::GiveUpFrames) == BagTurn::Event::None);
        CHECK(t.Update(g, true, 801 + BagTurn::GiveUpFrames) == BagTurn::Event::Lost);
        // Begun while one runs: from the rows it showed.
        t.Begin(1, (int)Pocket::Medicine, old, 2, 0, 0, 900);
        t.Predict(med, 0, BagListRows);
        t.Begin(2, (int)Pocket::Items, t.Rows(), t.RowsTab(), t.Cursor(), t.Top(), 901);
        CHECK(t.Target() == 2 && !t.Predicted() && SameIds(t.Rows(), med) && t.RowsTab() == 1);
        t.Reset();
        CHECK(!t.Active() && t.Rows().empty());
    }

    // The fake Bag's pocket change with the game's ~0.4 s load: the game on the new pocket with an empty
    // list in its list mode (the driver's goal ends meanwhile), or Busy. The old rows show all along,
    // never an empty list, and the new ones once the game has them.
    for (int busy = 0; busy < 2; busy++)
    {
        TurnRig r(24, busy != 0);
        const std::vector<BagItem> old = r.f.g.items, next = r.f.pockets[2];
        r.Switch(1);
        bool sawOld = false;
        for (int i = 0; i < 400 && (r.turn.Active() || r.d.Busy()); i++)
        {
            r.Step();
            CHECK(!r.Shown().empty());
            if (r.turn.Active() && r.f.g.tab == 2 && r.f.g.items.empty())
                sawOld = sawOld || SameIds(r.Shown(), old);
        }
        CHECK(r.sawEmpty && sawOld);
        CHECK(!r.turn.Active() && !r.d.Busy() && r.d.Failure().empty() && r.f.g.tab == 2 && SameIds(r.Shown(), next));
        CHECK(r.f.commands == 1);   // one tab tap
        CHECK(r.mixed == 0);
    }
    // Predicted (the pocket listed as in MyItem before): the new rows from the first frame on, the same
    // as the game's once in.
    {
        TurnRig r(24);
        r.predict = true;
        const std::vector<BagItem> next = r.f.pockets[2];
        r.Switch(1);
        CHECK(r.turn.Predicted() && SameIds(r.Shown(), next));
        for (int i = 0; i < 400 && (r.turn.Active() || r.d.Busy()); i++)
        {
            r.Step();
            CHECK(SameIds(r.Shown(), next));
        }
        CHECK(r.sawEmpty && r.f.g.tab == 2 && SameIds(r.f.g.items, next));
        CHECK(r.mixed == 0);
    }
    // To an empty pocket (Berries), not predicted: the old rows until the game has stayed empty
    // EmptyFrames on it; predicted (nothing in MyItem): empty at once.
    {
        TurnRig r(24);
        r.f.Show(3);    // TMs, one TM
        r.f.g.mode = BagMode::List;
        r.Switch(1);
        int oldFrames = 0;
        while (r.turn.Active() && oldFrames < 400)
        {
            r.Step();
            oldFrames += r.Shown().size() == 1;
        }
        CHECK(r.f.g.tab == 4 && r.f.g.items.empty() && r.Shown().empty());
        CHECK(oldFrames >= (int)BagTurn::EmptyFrames);
        TurnRig p(24);
        p.predict = true;
        p.f.Show(3);
        p.f.g.mode = BagMode::List;
        p.Switch(1);
        CHECK(p.turn.Active() && p.Shown().empty());
    }
    // The game never takes the tap: the driver gives up, the turn is lost, the game's rows show.
    {
        TurnRig r(24);
        r.f.ignoreTaps = true;
        r.Switch(1);
        bool lost = false;
        for (int i = 0; i < 1000 && (r.turn.Active() || r.d.Busy()); i++)
        {
            r.Step();
            lost = lost || r.last == BagTurn::Event::Lost;
        }
        CHECK(lost && !r.turn.Active() && r.f.g.tab == 1 && SameIds(r.Shown(), r.f.pockets[1]));
    }
}

// What the HD Bag shows of a pocket (BagShowPocket, Bag.cpp Publish): the rows' own pocket, not the game's
// tab, which turns some time after the press (frame by frame on the device: Berries' rows said "TMs" on the
// card and showed no amounts; Key Items showed "x1").
static void TestShowPocket(void)
{
    BagTurn t;
    BagGame g;
    g.mode = BagMode::List;
    g.tab = 3;
    g.scroll = 0;
    g.items = { BagItem{ 328, 1, false } };     // TM01
    BagView v;
    BagShowPocket(t, g, 0, 0, 3, v);
    CHECK(v.tab == 3 && v.wantTab == -1 && !v.turning && SameIds(v.items, g.items));
    // Not predicted: the TMs' rows stay the TMs' (amounts, colour, card), marked as leaving under Berries,
    // also once the game's tab has turned with its list not in yet.
    t.Begin(4, (int)Pocket::Berries, g.items, g.tab, 0, 0, 10);
    BagShowPocket(t, g, 0, 0, 3, v);
    CHECK(v.tab == 3 && v.wantTab == 4 && v.turning && SameIds(v.items, g.items));
    g.tab = 4;
    g.items.clear();
    BagShowPocket(t, g, 0, 0, 3, v);
    CHECK(v.tab == 3 && v.wantTab == 4 && v.turning && v.items.size() == 1);
    // Predicted: the Berries' rows go by the Berries, while the game's tab is still the TMs'.
    const std::vector<BagItem> berries = { BagItem{ 155, 14, false }, BagItem{ 158, 3, false } };
    g.tab = 3;
    g.items = { BagItem{ 328, 1, false } };
    t.Begin(4, (int)Pocket::Berries, g.items, g.tab, 0, 0, 20);
    t.Predict(berries, 1, BagListRows);
    BagShowPocket(t, g, 0, 0, 3, v);
    CHECK(v.tab == 4 && v.wantTab == 4 && !v.turning && SameIds(v.items, berries) && v.cursor == 1);
    // On from there to the Key Items, not predicted: the Berries' rows, as the Berries'.
    t.Begin(5, (int)Pocket::KeyItems, t.Rows(), t.RowsTab(), t.Cursor(), t.Top(), 21);
    BagShowPocket(t, g, 0, 0, 3, v);
    CHECK(v.tab == 4 && v.wantTab == 5 && v.turning && SameIds(v.items, berries));
    // Over: the game's list, cursor and tab.
    t.Reset();
    g.tab = 4;
    g.items = berries;
    BagShowPocket(t, g, 1, 0, 4, v);
    CHECK(v.tab == 4 && v.wantTab == -1 && !v.turning && v.cursor == 1 && SameIds(v.items, berries));
    // No turn, the game's tab ahead of the one its list was taken on (a pocket change given up): leaving.
    BagShowPocket(t, g, 0, 0, 3, v);
    CHECK(v.turning);
    BagShowPocket(t, g, 0, 0, -1, v);
    CHECK(!v.turning);
}

// Left / Right pressed while a pocket loads: each shows its pocket at once, and the game goes straight to the
// last one. Before, one press was held and the rest were lost (4K Windows tester: three or four presses a pocket).
static void TestQuickTurns(void)
{
    // Against the fake Bag with the game's load (list mode or Busy): the game's list still empty, three presses.
    for (int busy = 0; busy < 2; busy++)
    {
        TurnRig r(24, busy != 0);
        r.predict = true;
        r.Switch(1);
        for (int i = 0; i < 100 && !(r.f.g.tab == 2 && r.f.g.items.empty()); i++)
            r.Step();
        CHECK(r.f.g.tab == 2 && r.f.g.items.empty() && r.turn.Active());
        for (int to = 3; to <= 5; to++)
        {
            r.Step(1);
            CHECK(r.turn.Active() && r.turn.Target() == to && SameIds(r.Shown(), r.f.pockets[to]));
            r.Step();
        }
        CHECK(r.f.commands == 1);                   // no tap while the game's list is empty
        for (int i = 0; i < 600 && (r.turn.Active() || r.d.Busy()); i++)
            r.Step();
        CHECK(r.switched.size() == 4 && r.mixed == 0);
        CHECK(r.f.g.tab == 5 && SameIds(r.Shown(), r.f.pockets[5]) && r.f.commands == 2 && r.d.Failure().empty());
    }
    // There and back before the game has turned: it ends where it was, whatever the first tap still does.
    for (int gap = 0; gap < 30; gap++)
    {
        TurnRig r(24);
        r.predict = true;
        const int start = r.f.g.tab;
        r.Switch(1);
        for (int i = 0; i < gap; i++) r.Step();
        r.Step(-1);
        for (int i = 0; i < 600 && (r.turn.Active() || r.d.Busy()); i++)
            r.Step();
        CHECK(r.f.g.tab == start && SameIds(r.Shown(), r.f.pockets[start]) && r.d.Failure().empty());
    }
    // An empty pocket on the way (no list to wait for): on after EmptyTabFrames.
    {
        TurnRig r(24);
        r.f.pockets[2].clear();
        r.Switch(1);
        for (int i = 0; i < 100 && r.f.g.tab != 2; i++)
            r.Step();
        r.Step(1);
        for (int i = 0; i < 600 && (r.turn.Active() || r.d.Busy()); i++)
            r.Step();
        CHECK(r.f.g.tab == 3 && SameIds(r.Shown(), r.f.pockets[3]) && r.d.Failure().empty());
    }
}

static UI::Color At(const UI::Canvas &canvas, int x, int y)
{
    UI::Color c = {};
    canvas.GetPixel(x, y, c);
    return c;
}

static void TestDraw(const char *preview)
{
    const int bpp = 4;
    std::vector<u8> pixels(UI::ScreenW * UI::ScreenH * bpp, 0);
    const UI::Surface surface = { pixels.data(), bpp, UI::ScreenW * bpp, UI::PixelFormat::RGBA8,
                                  UI::ScreenW, UI::ScreenH };
    UI::Canvas canvas(surface);

    BagView view;
    view.mode = BagMode::Menu;
    view.tab = 1;
    const char *names[] = { "Potion", "Paralyze Heal", "Awakening", "Antidote", "Burn Heal", "Ice Heal",
                            "Revive", "Super Potion", "Fresh Water" };
    for (int i = 0; i < 9; i++)
    {
        view.names.push_back(names[i]);
        view.items.push_back(BagItem{ (u16)(17 + i), (u16)(9 - i), i == 4 });
    }
    view.cursor = 8;
    view.top = 1;
    view.commands = { BagCommand::Use, BagCommand::Give, BagCommand::FreeSpace, BagCommand::Cancel };
    view.menuTitle = "Fresh Water";
    const char *mons[] = { "Torracat", "Zorua", "Pikipek", "Pichu", "Ledyba", "Buneary" };
    for (int i = 0; i < 6; i++)
    {
        BagMon m;
        m.name = mons[i];
        m.level = 12 + i;
        m.maxHp = 30 + i;
        m.hp = i == 3 ? 7 : m.maxHp;
        m.held = i == 3 ? "Quick Claw" : "";
        view.party.push_back(m);
    }

    view.description = "A spray-type medicine for treating wounds. It can be used to restore 20 HP to an injured Pokémon.";
    // Synthetic pocket icons: a coloured square per pocket, lighter when not selected.
    BagAssets assets;
    for (int t = 0; t < BagTabCount; t++)
        for (int s = 0; s < 2; s++)
        {
            UI::Image &image = assets.pockets[t][s];
            image.w = image.h = 20;
            image.rgba.resize(20 * 20 * 4);
            for (int p = 0; p < 20 * 20; p++)
            {
                image.rgba[p * 4 + 0] = (u8)(40 * t);
                image.rgba[p * 4 + 1] = s ? 220 : 120;
                image.rgba[p * 4 + 2] = 200;
                image.rgba[p * 4 + 3] = 255;
            }
        }

    // Every mode draws the whole area (the Bag covers the top screen), with
    // and without the game's icons.
    for (const BagAssets *a : { (const BagAssets *)nullptr, (const BagAssets *)&assets })
        for (BagMode mode : { BagMode::List, BagMode::Pick, BagMode::Message, BagMode::Busy, BagMode::Menu })
        {
            canvas.FillRect(UI::Rect{ 0, 0, UI::ScreenW, UI::ScreenH }, UI::Rgb(10, 200, 10));
            view.mode = mode;
            view.assets = a;
            view.partyCursor = mode == BagMode::Pick ? 3 : -1;
            view.pickQuestion = mode == BagMode::Pick ? BagPickQuestion(17) : "";
            DrawBag(canvas, view);
            CHECK(HiResScreenSmoke::Run(BagArea, BagRadius, [&](UI::Canvas &hi) { DrawBag(hi, view); }));
            for (int y = 0; y < UI::ScreenH; y += 7)
                for (int x = 0; x < UI::ScreenW; x += 7)
                {
                    const UI::Color c = At(canvas, x, y);
                    if (c.r == 10 && c.g == 200 && c.b == 10)
                    {
                        std::printf("    mode %d: %d,%d not drawn\n", (int)mode, x, y);
                        s_failures++;
                        y = UI::ScreenH;
                        break;
                    }
                }
        }
    // The open pocket's game icon is drawn (the selected variant).
    view.mode = BagMode::List;
    DrawBag(canvas, view);
    bool icon = false;
    for (int y = 200; y < UI::ScreenH && !icon; y++)
        for (int x = 0; x < UI::ScreenW && !icon; x++)
        {
            const UI::Color c = At(canvas, x, y);
            icon = c.r == 40 && c.g == 120 && c.b == 200;
        }
    CHECK(icon);
    // Empty pocket, and nothing at all.
    BagView empty;
    empty.mode = BagMode::List;
    empty.tab = 6;
    DrawBag(canvas, empty);
    DrawBag(canvas, BagView());
    // The preview: the menu over the list, the game's icons.
    view.mode = BagMode::Menu;
    view.menuTitle = "What do you want to do with the Fresh Water?";
    view.cursor = 8;
    DrawBag(canvas, view);

    if (preview != nullptr)
    {
        FILE *f = std::fopen(preview, "wb");
        if (f == nullptr)
        {
            std::printf("can't write %s\n", preview);
            s_failures++;
            return;
        }
        std::fprintf(f, "P6\n%d %d\n255\n", UI::ScreenW, UI::ScreenH);
        for (int y = 0; y < UI::ScreenH; y++)
            for (int x = 0; x < UI::ScreenW; x++)
            {
                const UI::Color c = At(canvas, x, y);
                const u8 rgb[3] = { c.r, c.g, c.b };
                std::fwrite(rgb, 1, 3, f);
            }
        std::fclose(f);
        std::printf("bag_test: preview written to %s\n", preview);
    }
}

int main(int argc, char **argv)
{
    TestTables();
    TestItems();
    TestArchive();
    TestCursor();
    TestDriver();
    TestEmptyMenu();
    TestSignature();
    TestPocketRead();
    TestPocketRows();
    TestTurn();
    TestShowPocket();
    TestQuickTurns();
    TestDraw(argc > 1 ? argv[1] : nullptr);
    if (s_failures != 0)
    {
        std::printf("bag_test: %d failure(s)\n", s_failures);
        return 1;
    }
    std::printf("bag_test: all passed\n");
    return 0;
}
