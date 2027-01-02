// Online D screens (Screens/OnlinePlaza.cpp on UI/Design): the message reader, the invite parser,
// the prompt hits, and each screen recorded as the HD host's list, with its slices and text runs
// pinned to the mockups' 1080p positions (the design files' BUILD-SPEC.md §5).
#include "Screens/OnlinePlaza.hpp"
#include "UI/Design.hpp"
#include "UI/Record.hpp"
#include "UI/Theme.hpp"
#include "tag_check.hpp"
#include <cmath>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>
using namespace OneScreen;
namespace Dz = OneScreen::UI::Design;
static int failures = 0;
#define CHECK(c) do { if (!(c)) { std::printf("FAIL %d: %s\n", __LINE__, #c); ++failures; } } while (0)

static void Messages()
{
    // The device dumps (17 Dec).
    OnlineMessage m = ClassifyOnlineMessage("Ending communication...", "The battle will end", "communication.", "");
    CHECK(m.wait == WaitKind::PartnerStopped && m.error == ErrorKind::None);
    m = ClassifyOnlineMessage("Ending communication...", "", "", "");
    CHECK(m.wait == WaitKind::Ending);
    m = ClassifyOnlineMessage("", "", "", "Kai is deciding the battle rules. Please wait.");
    CHECK(m.wait == WaitKind::PartnerDeciding && m.name == "Kai");
    m = ClassifyOnlineMessage("Sending the rules... Please stand by.", "", "", "");
    CHECK(m.wait == WaitKind::SendingRules);
    m = ClassifyOnlineMessage("Communicating. Please wait.", "Decide myself.", "", "");   // 03c, a stale question beside it
    CHECK(m.wait == WaitKind::Communicating);
    m = ClassifyOnlineMessage("Requesting a Link Trade... Please wait.", "", "", "");          // 03a
    CHECK(m.wait == WaitKind::Requesting && m.mode == OnlineMode::Trade);
    m = ClassifyOnlineMessage("Accepting... Please wait.", "", "", "");                         // 03b
    CHECK(m.wait == WaitKind::Connecting);
    m = ClassifyOnlineMessage("Ending communication...", "Decide myself.", "", "");          // old question text: not the partner
    CHECK(m.wait == WaitKind::Ending);
    m = ClassifyOnlineMessage("", "The connection has been", "interrupted.", "");
    CHECK(m.error == ErrorKind::Lost);
    m = ClassifyOnlineMessage("Mika turned down the request.", "", "", "");
    CHECK(m.error == ErrorKind::Declined && m.name == "Mika");
    // The other helper's questions and the layout's placeholders are not ours.
    m = ClassifyOnlineMessage("Would you like to keep playing?", "", "", "");
    CHECK(m.wait == WaitKind::None && m.error == ErrorKind::None);
    m = ClassifyOnlineMessage("", "", "", "I'm waiting for my friend to show up!");
    CHECK(m.wait == WaitKind::None);
    m = ClassifyOnlineMessage("\xEF\xBC\x91\xEF\xBC\x92", "", "", "");
    CHECK(m.wait == WaitKind::None && m.error == ErrorKind::None);

    // "Connecting. Please stand by..." (GTS and Wonder Trade on the way to the Internet, device 25 Dec) reads as a wait, with no
    // name in it. With nobody known no step is ticked as connected; with a partner every wait is as it was.
    m = ClassifyOnlineMessage("Connecting. Please stand by...", "", "", "");
    CHECK(m.wait == WaitKind::Waiting && m.name.empty());
    CHECK(OnlineInternetScene("Connection"));
    for (const char *s : { "FieldRo", "JoinFestaPlayerListSelect", "NBR", "RegulationSelect", "TeamSelect", "Box", "P2PTrade", "Battle", "" })
        CHECK(!OnlineInternetScene(s));
    for (WaitKind k : { WaitKind::Communicating, WaitKind::SendingRules, WaitKind::PartnerDeciding, WaitKind::Waiting })
    {
        WaitView v;
        v.on = true; v.kind = k; v.mode = OnlineMode::Trade;
        const OnlineSteps nobody = OnlineWaitSteps(v);
        CHECK(!nobody.steps.empty() && nobody.steps[0].state == OnlineStep::Busy);
        for (const OnlineStep &s : nobody.steps) CHECK(s.state != OnlineStep::Done && s.text.find("Connected") == std::string::npos);
        v.partner = "Kai";
        const OnlineSteps kai = OnlineWaitSteps(v);
        CHECK(kai.steps.size() == nobody.steps.size() + 1 && kai.steps[0].state == OnlineStep::Done && kai.steps[0].text == "Connected to Kai");
    }
    {
        WaitView v;
        v.on = true; v.kind = WaitKind::Waiting; v.mode = OnlineMode::Battle; v.partner = "Kai"; v.rules = "Single Battle";
        const OnlineSteps s = OnlineWaitSteps(v);
        CHECK(s.title == "Waiting for Kai" && s.sub == "Single Battle" && s.steps.size() == 2 && s.steps[1].state == OnlineStep::Busy
              && s.steps[1].text == "Waiting for Kai");
        v.kind = WaitKind::Communicating; v.mode = OnlineMode::Trade; v.rules.clear();
        const OnlineSteps c = OnlineWaitSteps(v);
        CHECK(c.title == "Communicating with Kai" && c.steps.size() == 2 && c.steps[1].text == "Exchanging data");
        // Who stopped or what was sent says nothing about being connected: as before without a name.
        v.partner.clear();
        v.kind = WaitKind::Requesting;
        CHECK(OnlineWaitSteps(v).steps.size() == 3 && OnlineWaitSteps(v).steps[0].state == OnlineStep::Done);
        v.kind = WaitKind::PartnerStopped;
        CHECK(OnlineWaitSteps(v).steps.size() == 3);
    }

    std::string name; OnlineMode mode;
    CHECK(ParseInvite("Connor is inviting you to a Link Battle!", name, mode) && name == "Connor" && mode == OnlineMode::Battle);
    CHECK(ParseInvite("Kai is inviting you to a Link Trade!", name, mode) && name == "Kai" && mode == OnlineMode::Trade);
    CHECK(!ParseInvite("Press the Y Button to join.", name, mode));
    CHECK(!ParseInvite("Kai is inviting you!", name, mode));      // no mode: the game's own screen stays

    // The connection pill follows the hub's banner; once it was online, a banner that says otherwise or none for a while is
    // Offline (the room's server gone, device 23 Dec: the old "Online · Local wireless" stayed).
    PlazaLink link = PlazaConnectionPill("Connected to local wireless communication", PlazaLink(), 0);
    CHECK(link.pill == "Online \xC2\xB7 Local wireless" && !link.offline);
    CHECK(PlazaConnectionPill("Connected to the Internet", link, 0).pill == "Online \xC2\xB7 Internet");
    CHECK(PlazaConnectionPill("", link, PlazaBannerGone - 1).pill == link.pill);                    // a menu over the hub
    const PlazaLink gone = PlazaConnectionPill("", link, PlazaBannerGone);
    CHECK(gone.pill == "Offline" && gone.offline);
    CHECK(PlazaConnectionPill("", gone, PlazaBannerGone + 600).pill == "Offline");
    CHECK(PlazaConnectionPill("Connected to local wireless communication", gone, 0).pill == link.pill);   // back
    for (const char *off : { "Not connected to local wireless communication", "Disconnected from local wireless communication",
                             "Communication with local wireless has ended", "The connection was lost" })
        CHECK(PlazaConnectionPill(off, link, 0).offline && PlazaConnectionPill(off, link, 0).pill == "Offline");
    CHECK(PlazaConnectionPill("", PlazaLink(), PlazaBannerGone * 10).pill.empty());     // never read: no pill, no claim
    CHECK(PlazaConnectionPill("Verbunden", link, 0).pill == link.pill);                // wording it doesn't know: no change
}

// --- A recorded list, read back in design px ---
struct Item
{
    uint8_t op = 0;
    std::string name;            // asset id or text
    float x = 0, y = 0, w = 0, h = 0;   // asset rect / text left (or box left) and baseline
    uint32_t colour = 0;
    uint8_t flags = 0, weight = 0, rim = 0, drop = 0, spacing = 0;
    float size = 0;
};
struct List { std::vector<Item> items; bool wide = false, overflow = false; uint32_t bytes = 0; };

static int16_t S16(const uint8_t *p) { int16_t v; std::memcpy(&v, p, 2); return v; }
static uint32_t U32(const uint8_t *p) { uint32_t v; std::memcpy(&v, p, 4); return v; }
static float DX(int16_t v) { return (v / 8.f + Dz::Left) * Dz::Scale; }   // screen 1/8 px -> design px
static float DL(int16_t v) { return v / 8.f * Dz::Scale; }

template<class Draw>
static List Recorded(Draw draw)
{
    using namespace OneScreen::UI;
    List list;
    Record::Block &block = Record::BlockForTest();
    Record::Init();
    static std::vector<uint8_t> pixels(400 * 240 * 3, 0);
    const Surface surface{ pixels.data(), 3, 400 * 3, PixelFormat::BGR8, 400, 240 };
    static int owner = 0;
    const int slot = Record::Begin(&owner, Rect{ 0, 0, 400, 120 }, 0);   // a SplitLayer half
    CHECK(slot >= 0);
    if (slot < 0) return list;
    Canvas canvas(surface);
    canvas.SetRecord(slot);
    Dz::Begin(canvas);
    draw(canvas);
    const Record::Slot &s = block.slot[slot];
    list.overflow = (s.flags & Record::SlotOverflow) != 0;
    list.bytes = s.used;
    for (uint32_t at = 0; at + 4 <= s.used;)
    {
        const uint8_t *p = s.data + at;
        const uint32_t size = (uint32_t)p[1] * 4;
        if (size < 4 || at + size > s.used) break;
        Item it;
        it.op = p[0];
        if (it.op == Record::OpWide) list.wide = list.wide || at == 0;
        else if (it.op == Record::OpAsset)
        {
            it.name.assign((const char *)p + 20, p[3]);
            it.x = DX(S16(p + 4)); it.y = DL(S16(p + 6)); it.w = DL(S16(p + 8)); it.h = DL(S16(p + 10));
            it.colour = U32(p + 12);
        }
        else if (it.op == Record::OpText2)
        {
            it.name.assign((const char *)p + 24, p[3]);
            it.flags = p[2];
            it.x = DX(S16(p + 4)); it.y = DL(S16(p + 6)); it.w = DL(S16(p + 8)); it.size = DL(S16(p + 10));
            it.colour = U32(p + 12);
            it.weight = p[20]; it.rim = p[21]; it.drop = p[22]; it.spacing = p[23];
        }
        else if (it.op == Record::OpFillRect || it.op == Record::OpStrokeRect || it.op == Record::OpLine)
        {
            // A rect (x y w h, its radius / thickness in size and rim) or a line (x0 y0 x1 y1, width).
            const bool line = it.op == Record::OpLine;
            it.x = DX(S16(p + 4)); it.y = DL(S16(p + 6));
            it.w = line ? DX(S16(p + 8)) : DL(S16(p + 8)); it.h = DL(S16(p + 10));
            it.colour = U32(p + 12);
            it.size = DL(S16(p + 2));
            if (it.op == Record::OpStrokeRect) it.spacing = (uint8_t)std::lround(DL(S16(p + 16)) * 10.f);
        }
        list.items.push_back(it);
        at += size;
    }
    Record::Hide(&owner);
    CHECK(TagCheck::Duplicates(draw).empty());
    return list;
}

// The last (topmost) element of that kind and name: a card's over the dimmed Plaza's.
static const Item *Find(const List &l, uint8_t op, const std::string &name)
{
    for (auto it = l.items.rbegin(); it != l.items.rend(); ++it)
        if (it->op == op && it->name == name) return &*it;
    return nullptr;
}
static int Count(const List &l, uint8_t op, const std::string &prefix)
{
    int n = 0;
    for (const Item &it : l.items) n += it.op == op && it.name.compare(0, prefix.size(), prefix) == 0;
    return n;
}
static bool Near(float a, float b) { return std::fabs(a - b) <= 1.f; }   // the list's 1/8 px = 0.56 design px

// A slice whose shape's top-left is at (x, y): its PNG at (x + ox, y + oy), 1:1 (BUILD-SPEC §1).
static bool SliceAt(const List &l, const char *id, float x, float y, uint8_t alpha = 255)
{
    const Item *it = Find(l, OneScreen::UI::Record::OpAsset, id);
    const Dz::Slice *s = Dz::FindSlice(id);
    if (!it || !s) { std::printf("  missing slice %s\n", id); return false; }
    const bool ok = Near(it->x, x + s->ox) && Near(it->y, y + s->oy) && Near(it->w, (float)s->pngW) && Near(it->h, (float)s->pngH)
                 && (it->colour >> 24) == alpha;
    if (!ok) std::printf("  %s at %.1f, %.1f (%.1f x %.1f, alpha %u)\n", id, it->x, it->y, it->w, it->h, (unsigned)(it->colour >> 24));
    return ok;
}
// A left-aligned run: left x, baseline from a "top" (0.829 S) or "mid" (0.329 S) anchor (§2).
static bool TextAt(const List &l, const char *text, float x, float baseline, float size, bool italic, uint8_t rim, uint8_t drop)
{
    const Item *it = Find(l, OneScreen::UI::Record::OpText2, text);
    if (!it) { std::printf("  missing text '%s'\n", text); return false; }
    const bool ok = Near(it->x, x) && Near(it->y, baseline) && Near(it->size, size) && ((it->flags & 1) != 0) == italic
                 && (it->flags & 0x10) != 0 && it->rim == rim && it->drop == drop && it->weight >= 80;
    if (!ok) std::printf("  '%s' at %.1f, %.1f size %.1f flags %02x rim %u drop %u\n", text, it->x, it->y, it->size, it->flags, it->rim, it->drop);
    return ok;
}

static void Dump(const char *dir, const char *file, const List &l)
{
    if (!dir) return;
    FILE *f = std::fopen((std::string(dir) + "/" + file).c_str(), "w");
    CHECK(f); if (!f) return;
    for (const Item &it : l.items)
    {
        if (it.op == OneScreen::UI::Record::OpAsset)
            std::fprintf(f, "asset %s %.2f %.2f %.2f %.2f %u\n", it.name.c_str(), it.x, it.y, it.w, it.h, (unsigned)(it.colour >> 24));
        else if (it.op == OneScreen::UI::Record::OpText2)
            std::fprintf(f, "text %.2f %.2f %.2f %.2f %08x %u %u %u %u %u|%s\n", it.x, it.y, it.w, it.size, it.colour, it.flags,
                         it.weight * 10, it.rim, it.drop, it.spacing, it.name.c_str());
        else if (it.op == OneScreen::UI::Record::OpFillRect)
            std::fprintf(f, "fill %.2f %.2f %.2f %.2f %08x %.2f\n", it.x, it.y, it.w, it.h, it.colour, it.size);
        else if (it.op == OneScreen::UI::Record::OpStrokeRect)
            std::fprintf(f, "stroke %.2f %.2f %.2f %.2f %08x %.2f %.1f\n", it.x, it.y, it.w, it.h, it.colour, it.size, it.spacing / 10.f);
        else if (it.op == OneScreen::UI::Record::OpLine)
            std::fprintf(f, "line %.2f %.2f %.2f %.2f %08x %.2f\n", it.x, it.y, it.w, it.h, it.colour, it.size);
        else
            std::fprintf(f, "op %u\n", (unsigned)it.op);
    }
    std::fclose(f);
}

template<class Draw>
static std::vector<UI::Theme::PromptHit> Hits(Draw draw)
{
    std::vector<UI::Theme::PromptHit> hits;
    std::vector<UI::u8> px((size_t)400 * 240 * 3);
    UI::Surface s{ px.data(), 3, 400 * 3, UI::PixelFormat::BGR8, 400, 240 };
    UI::Canvas c(s);   // not recording: nothing is drawn, the hits still are
    UI::Theme::CapturePrompts(&hits);
    draw(c);
    UI::Theme::CapturePrompts(nullptr);
    for (const auto &h : hits) CHECK(h.r.x >= 0 && h.r.Right() <= 400 && h.r.y >= 0 && h.r.Bottom() <= 240 && !h.r.Empty());
    return hits;
}
// The button a tap at design (x, y) presses.
static bool Taps(const std::vector<UI::Theme::PromptHit> &hits, float x, float y, UI::Theme::Button b)
{
    UI::Theme::Button out;
    return UI::Theme::HitPrompt(hits, (UI::s32)Dz::Sx(x), (UI::s32)Dz::Sy(y), out) && out == b;
}

int main(int argc, char **argv)
{
    using UI::Record::OpAsset;
    using UI::Record::OpText2;
    using B = UI::Theme::Button;
    Messages();
    const char *dir = argc > 1 ? argv[1] : nullptr;
    const PlazaView plaza = SamplePlaza();

    // --- A long guest name is not squeezed, and touches neither its rank nor its pill ---
    for (const std::vector<const char *> &names : { std::vector<const char *>{ "Kai", "Mika", "Ravi" }, { "Kai", "Maximiliane", "Ravi" },
                                                    { "Crabominable", "WWWWWWWWWWWW", "Ana" }, { "Crabominable", "Maximiliane", "Kai", "Mika", "Ravi", "Ana", "Tomas", "Leo" } })
    {
        PlazaView p = plaza;
        p.guests.clear();
        const GuestState st[4] = { GuestState::Offline, GuestState::Battling, GuestState::InPlaza, GuestState::Trading };
        for (size_t i = 0; i < names.size(); i++) p.guests.push_back({ names[i], i % 2 ? "9" : "100", st[i % 4] });
        const List l = Recorded([&](UI::Canvas &c) { DrawPlaza(c, p); });
        CHECK(!l.overflow);
        Dz::Style s = Dz::Sub(19.f), big = Dz::Title(28.f);
        const auto find = [&](const std::string &t, size_t nth) -> const Item * {
            for (const Item &it : l.items) if (it.op == OpText2 && it.name == t && nth-- == 0) return &it;
            return nullptr;
        };
        size_t seen[2] = { 0, 0 };
        for (size_t i = 0; i < names.size(); i++)
        {
            const Item *n = find(names[i], 0), *r = find(i % 2 ? "Rank 9" : "Rank 100", seen[i % 2]++);
            CHECK(n != nullptr && r != nullptr);
            if (n == nullptr || r == nullptr) continue;
            // Its own style, read back from the list.
            big.size = n->size; big.weight = n->weight * 10; big.spacing = n->spacing / 10.f;
            s.size = r->size; s.weight = r->weight * 10; s.spacing = r->spacing / 10.f;
            const float need = Dz::TextWidth(names[i], big);
            // Twelve W's is more than the row has: squeezed, but still clear of the rank.
            if (std::strcmp(names[i], "WWWWWWWWWWWW") != 0) CHECK(n->w <= 0.f || n->w >= need - 0.5f);
            CHECK(n->x + std::min(need, n->w > 0 ? n->w : need) <= r->x - 3.f);
            CHECK(r->w <= 0.f || r->w >= Dz::TextWidth(r->name, s) - 0.5f);
        }
        // Short names: where the approved picture has the rank.
        if (names.size() == 3 && std::strcmp(names[1], "Mika") == 0) CHECK(std::fabs(find("Rank 9", 0)->x - 1468.f) < 0.5f);
    }

    // --- 01 plaza ---
    {
        const List l = Recorded([&](UI::Canvas &c) { DrawPlaza(c, plaza); });
        Dump(dir, "online-01-plaza.list", l);
        CHECK(l.wide && !l.overflow && l.bytes < 12000);
        CHECK(SliceAt(l, "header_navy_520x72", 48, 48));
        CHECK(SliceAt(l, "dock_plaza_700x984", 1220, 48));
        CHECK(SliceAt(l, "option_battle_604x150_sel", 1268, 132));
        CHECK(SliceAt(l, "option_trade_604x150", 1268, 304));
        CHECK(SliceAt(l, "button_key_46", 1268 + 501, 132 + 52));
        CHECK(SliceAt(l, "button_key_46_Y", 1268 + 501, 304 + 52));
        CHECK(SliceAt(l, "avatar_ff4a5a_46", 1268 + 14, 542 + 12));
        CHECK(SliceAt(l, "avatar_6e7890_46", 1268 + 14, 542 + 4 * 84 + 12));
        CHECK(Count(l, OpAsset, "avatar_") == 5);
        CHECK(SliceAt(l, "button_L_32", 48 + 8, 986 + 7));
        CHECK(SliceAt(l, "button_select", 198 + 1, 986));   // its PNG (the face) 8 px in, 7 down
        CHECK(TextAt(l, "Festival Plaza", 94, 84 + 0.329f * 34, 34, false, 22, 20));
        CHECK(TextAt(l, "Online · Internet", 48 + 40, 144 + 23 + 0.329f * 22, 22, false, 0, 0));
        CHECK(TextAt(l, "PLAY ONLINE", 1268, 92 + 1.011f * 20, 20, false, 0, 0));   // .hd: line-height normal
        CHECK(TextAt(l, "Link Battle", 1268 + 141, 132 + 44 + 0.829f * 44, 44, true, 30, 40));
        CHECK(TextAt(l, "Single or Double, with a guest", 1268 + 143, 132 + 98 + 0.829f * 22, 22, false, 22, 20));
        CHECK(TextAt(l, "Link Trade", 1268 + 141, 304 + 44 + 0.829f * 44, 44, true, 30, 40));
        CHECK(TextAt(l, "GUESTS IN YOUR PLAZA · 4 ONLINE", 1268, 502 + 1.011f * 20, 20, false, 0, 0));
        CHECK(TextAt(l, "Kai", 1348, 542 + 35 + 0.329f * 28, 28, false, 22, 20));
        CHECK(TextAt(l, "Rank 22", 1468, 542 + 37 + 0.329f * 19, 19, false, 22, 20));
        CHECK(TextAt(l, "Tomas", 1348, 542 + 4 * 84 + 35 + 0.329f * 28, 28, false, 22, 20));
        CHECK(TextAt(l, "Party", 48 + 50, 986 + 23 + 0.329f * 22, 22, false, 0, 0));
        CHECK(TextAt(l, "Leave the Plaza", 198 + 80, 986 + 23 + 0.329f * 22, 22, false, 0, 0));
        const Item *k = Find(l, OpText2, "K");   // the avatar letter, centred on the disc
        CHECK(k && Near(k->size, 22.08f) && (k->flags & 0x30) == 0 && k->rim == 0);
        const Item *pill = Find(l, OpText2, "In your Plaza");   // its pill ends at x 1856
        CHECK(pill && Near(pill->x + Dz::TextWidth("In your Plaza", Dz::Status()) + 16.f, 1856.f));
        // Nothing dimmed: the Plaza itself at full opacity.
        for (const Item &it : l.items) if (it.op == OpAsset) CHECK((it.colour >> 24) == 255);

        const auto hits = Hits([&](UI::Canvas &c) { DrawPlaza(c, plaza); });
        CHECK(hits.size() == 4);
        CHECK(Taps(hits, 1570, 207, B::X) && Taps(hits, 1570, 379, B::Y));
        CHECK(Taps(hits, 100, 1009, B::L) && Taps(hits, 300, 1009, B::Select));

        // Behind an invite of the game's: the same page with nothing on it that names a key or takes a tap; its options pale.
        PlazaView held = plaza; held.held = true;
        const List h = Recorded([&](UI::Canvas &c) { DrawPlaza(c, held); });
        Dump(dir, "online-01-plaza-held.list", h);
        CHECK(Hits([&](UI::Canvas &c) { DrawPlaza(c, held); }).empty());
        CHECK(Count(l, OpAsset, "button_") == 4 && Count(h, OpAsset, "button_") == 0 && Count(h, OpAsset, "option_battle_604x150_sel") == 0);
        CHECK(Count(h, OpText2, "Party") == 0 && Count(h, OpText2, "Leave the Plaza") == 0);
        CHECK(SliceAt(h, "option_battle_604x150", 1268, 132, 140) && SliceAt(h, "option_trade_604x150", 1268, 304, 140));
        for (const Item &it : h.items) if (it.op == OpAsset) CHECK(((it.colour >> 24) < 160) == (it.name.compare(0, 7, "option_") == 0));
        CHECK(TextAt(h, "Festival Plaza", 94, 84 + 0.329f * 34, 34, false, 22, 20) && Count(h, OpText2, "Online") == 1);
        CHECK(TextAt(h, "Kai", 1348, 542 + 35 + 0.329f * 28, 28, false, 22, 20) && Count(h, OpAsset, "avatar_") == Count(l, OpAsset, "avatar_"));
        CHECK(PlazaKey(held) != PlazaKey(plaza));

        PlazaView bare; bare.on = true;
        const List e = Recorded([&](UI::Canvas &c) { DrawPlaza(c, bare); });
        Dump(dir, "online-01-plaza-empty.list", e);
        CHECK(Count(e, OpAsset, "avatar_") == 0 && Count(e, OpText2, "GUESTS") == 0 && Count(e, OpText2, "Online") == 0);
        CHECK(SliceAt(e, "dock_plaza_700x984", 1220, 48));
    }

    // --- 02 invite, over the Plaza at .30 ---
    {
        const InviteView v = SampleInvite(5);
        const List l = Recorded([&](UI::Canvas &c) { DrawInvite(c, v, &plaza); });
        Dump(dir, "online-02-invite.list", l);
        CHECK(l.wide && !l.overflow);
        CHECK(SliceAt(l, "dock_plaza_700x984", 1220, 48, 77) && SliceAt(l, "header_navy_520x72", 48, 48, 77));
        CHECK(Count(l, OpText2, "Party") == 0 && Count(l, OpText2, "Online") == 0);   // the dim is header + dock only
        CHECK(SliceAt(l, "card_invite_1060x300", 104, 188));
        CHECK(SliceAt(l, "avatar_ff4a5a_120", 104 + 44, 188 + 60));
        CHECK(SliceAt(l, "ring_base_150", 104 + 870, 188 + 56));
        CHECK(TextAt(l, "Kai is inviting you to", 104 + 196, 188 + 74 + 0.829f * 26, 26, false, 22, 20));
        CHECK(TextAt(l, "Link Trade", 104 + 194, 188 + 110 + 0.829f * 64, 64, true, 30, 40));
        CHECK(TextAt(l, "Rank 22 · Akala Island", 104 + 196, 188 + 196 + 0.829f * 22, 22, false, 22, 20));
        CHECK(SliceAt(l, "button_Y_32", 144 + 8, 516 + 7) && SliceAt(l, "button_B_32", 294 + 8, 516 + 7));
        const float block = 1124.f - UI::Design::ChipWidth("button_X_32", "Block list");
        CHECK(SliceAt(l, "button_X_32", block + 8, 516 + 7));
        const Item *n = Find(l, OpText2, "5");
        CHECK(n && Near(n->size, 50) && Near(n->y, 188 + 56 + 64 + 0.329f * 50) && (n->flags & 0x30) == 0);
        const auto hits = Hits([&](UI::Canvas &c) { DrawInvite(c, v, &plaza); });
        CHECK(hits.size() == 3 && Taps(hits, 190, 539, B::Y) && Taps(hits, 360, 539, B::B) && Taps(hits, 1050, 539, B::X));
        const List plain = Recorded([&](UI::Canvas &c) { DrawInvite(c, v); });
        CHECK(Count(plain, OpAsset, "dock_") == 0);
    }

    // --- 03 wait (dim Plaza, shade, the steps card) ---
    {
        const WaitView v = SampleWait(WaitKind::SendingRules, 0.6f);
        const List l = Recorded([&](UI::Canvas &c) { DrawWait(c, v, &plaza); });
        Dump(dir, "online-03-wait.list", l);
        CHECK(l.wide && !l.overflow);
        CHECK(SliceAt(l, "dock_plaza_700x984", 1220, 48, 77));
        CHECK(SliceAt(l, "card_steps3_920x426", 500, 297));
        CHECK(SliceAt(l, "tick_done_40", 548, 297 + 168) && SliceAt(l, "tick_busy_40", 548, 297 + 168 + 76)
              && SliceAt(l, "tick_todo_40", 548, 297 + 168 + 152));
        CHECK(TextAt(l, "Sending the rules to Kai", 548, 297 + 50 + 0.829f * 40, 40, true, 30, 40));
        CHECK(TextAt(l, "Single Battle · Normal Rules", 550, 297 + 108 + 0.829f * 22, 22, false, 22, 20));
        CHECK(TextAt(l, "Connected to Kai", 610, 297 + 188 + 0.329f * 28, 28, false, 22, 20));
        CHECK(TextAt(l, "Sending the rules", 610, 297 + 264 + 0.329f * 28, 28, false, 22, 20));
        const Item *todo = Find(l, OpText2, "Kai accepts the rules");
        CHECK(todo && (todo->colour & 0xFFFFFF) == (0x9Fu | (0xB8u << 8) | (0xD8u << 16)));
        bool shade = false, track = false;
        for (const Item &it : l.items)
            if (it.op == UI::Record::OpFillRect)
            {
                shade = shade || (Near(it.x, 0) && Near(it.w, 1920) && Near(it.h, 1080) && (it.colour >> 24) == 140);
                track = track || (Near(it.x, 1072) && Near(it.y, 297 + 76 + 182) && Near(it.w, 300) && Near(it.h, 12));
            }
        CHECK(shade && track);
        const float cancel = 960.f - UI::Design::ChipWidth("button_B_32", "Cancel") / 2.f;
        CHECK(SliceAt(l, "button_B_32", cancel + 8, 749 + 7));
        const auto hits = Hits([&](UI::Canvas &c) { DrawWait(c, v, &plaza); });
        CHECK(hits.size() == 1 && Taps(hits, 960, 772, B::B));
        for (WaitKind k : { WaitKind::Requesting, WaitKind::Connecting, WaitKind::Communicating, WaitKind::PartnerDeciding, WaitKind::Waiting })
        {
            const List o = Recorded([&](UI::Canvas &c) { DrawWait(c, SampleWait(k, 0.3f), &plaza); });
            CHECK(SliceAt(o, "card_steps3_920x426", 500, 297) && Count(o, OpAsset, "tick_busy_40") == 1 && !o.overflow);
        }
    }

    // --- 17 ending (shade over the battle, its header, the note) ---
    {
        const WaitView v = SampleWait(WaitKind::PartnerStopped, 0.6f);
        const List l = Recorded([&](UI::Canvas &c) { DrawWait(c, v, &plaza); });
        Dump(dir, "online-17-ending.list", l);
        CHECK(Count(l, OpAsset, "dock_") == 0);   // never the Plaza behind
        CHECK(SliceAt(l, "header_red_520x72", 48, 48) && SliceAt(l, "card_steps3_920x426", 500, 297));
        CHECK(TextAt(l, "Link Battle", 94, 84 + 0.329f * 34, 34, false, 22, 20));
        CHECK(TextAt(l, "with Kai", 612, 84 + 0.329f * 22, 22, false, 0, 0));
        CHECK(TextAt(l, "Kai stopped playing", 548, 297 + 50 + 0.829f * 40, 40, true, 30, 40));
        CHECK(TextAt(l, "Kai chose to stop", 610, 297 + 188 + 0.329f * 28, 28, false, 22, 20));
        const char *note = "No button needed: this closes by itself.";
        const float nw = Dz::TextWidth(note, Dz::Sub(20.f)) + 32.f;
        CHECK(TextAt(l, note, 960 - nw / 2 + 16, 749 + 19 + 0.329f * 20, 20, false, 22, 20));
        CHECK(Hits([&](UI::Canvas &c) { DrawWait(c, v); }).empty());
        const List own = Recorded([&](UI::Canvas &c) { DrawWait(c, SampleWait(WaitKind::Ending, 0.3f)); });
        Dump(dir, "online-17-ending-own.list", own);
        CHECK(Count(own, OpAsset, "tick_") == 2 && SliceAt(own, "tick_busy_40", 548, 297 + 168));
    }

    // --- 12 error ---
    {
        const ErrorView v = SampleError();
        const List l = Recorded([&](UI::Canvas &c) { DrawError(c, v, &plaza); });
        Dump(dir, "online-12-error.list", l);
        CHECK(l.wide && !l.overflow);
        CHECK(SliceAt(l, "dock_plaza_700x984", 1220, 48, 77));
        CHECK(SliceAt(l, "card_error_960x470", 480, 265) && SliceAt(l, "iconbase_dark_110", 528, 313));
        CHECK(SliceAt(l, "tick_done_40", 480 + 48 + 24, 265 + 200 + 22));
        CHECK(SliceAt(l, "error_btn_470x84_sel", 480, 761) && SliceAt(l, "error_btn_470x84", 970, 761));
        CHECK(SliceAt(l, "button_A_32", 480 + 35, 761 + 26) && SliceAt(l, "button_B_32", 970 + 35, 761 + 26));
        CHECK(TextAt(l, "The connection was lost", 670, 265 + 74 + 0.829f * 42, 42, true, 30, 40));
        CHECK(TextAt(l, "Kai's game stopped responding.", 672, 265 + 128 + 0.829f * 24, 24, false, 22, 20));
        CHECK(TextAt(l, "Your Pokémon are safe. Nothing was traded.", 604, 265 + 242 + 0.329f * 26, 26, false, 0, 0));
        CHECK(TextAt(l, "Try again to call Kai back into your Plaza, or go back and pick someone else.", 530, 265 + 306 + 1.004f * 23,
                     23, false, 0, 0));
        CHECK(TextAt(l, "Try again", 564, 761 + 42 + 0.329f * 32, 32, true, 0, 0));
        CHECK(TextAt(l, "Back to the Plaza", 1054, 761 + 42 + 0.329f * 32, 32, true, 22, 20));
        const auto hits = Hits([&](UI::Canvas &c) { DrawError(c, v, &plaza); });
        CHECK(hits.size() == 2 && Taps(hits, 700, 803, B::A) && Taps(hits, 1200, 803, B::B));

        ErrorView plain = v; plain.askRetry = false; plain.safe = false; plain.partner.clear(); plain.mode = OnlineMode::Battle;
        const List p = Recorded([&](UI::Canvas &c) { DrawError(c, plain); });
        Dump(dir, "online-12-error-plain.list", p);
        CHECK(Count(p, OpAsset, "error_btn_470x84") == 1 && SliceAt(p, "error_btn_470x84_sel", 725, 761));
        CHECK(Count(p, OpAsset, "tick_") == 0 && TextAt(p, "You'll go back to your Plaza.", 530, 265 + 200 + 1.004f * 23, 23, false, 0, 0));
        // A trade link lost where Pokemon may have moved: check the boxes (gate 18 Dec).
        ErrorView traded = plain; traded.mode = OnlineMode::Trade;
        const List t = Recorded([&](UI::Canvas &c) { DrawError(c, traded); });
        CHECK(TextAt(t, "Check your boxes to see whether the trade went through.", 530, 265 + 200 + 1.004f * 23, 23, false, 0, 0));
    }

    // Plain canvases draw nothing (the host draws these screens).
    {
        std::vector<UI::u8> px((size_t)400 * 240 * 3, 0x55);
        UI::Surface s{ px.data(), 3, 400 * 3, UI::PixelFormat::BGR8, 400, 240 };
        UI::Canvas c(s);
        DrawPlaza(c, plaza); DrawInvite(c, SampleInvite(5), &plaza); DrawWait(c, SampleWait(WaitKind::SendingRules, 0.5f), &plaza);
        DrawError(c, SampleError(), &plaza);
        bool untouched = true;
        for (UI::u8 b : px) untouched = untouched && b == 0x55;
        CHECK(untouched);
    }
    const UI::Rect dock = OnlinePlazaDockArea();
    CHECK(dock.x == 257 && dock.Right() == 400 && dock.y == 0 && dock.h == 240);

    std::string out;
    CHECK(OnlinePlazaCommand("preview wait", out)); CHECK(OnlinePlazaCommand("preview off", out));
    CHECK(!OnlinePlazaCommand("preview nonsense", out)); CHECK(!OnlinePlazaCommand("hello", out));
    std::printf("online_plaza_test: %s (%d failures)\n", failures ? "FAILED" : "passed", failures);
    return failures ? 1 : 0;
}
