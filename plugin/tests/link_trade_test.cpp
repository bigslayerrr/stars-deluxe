// Host test: the online layer's decisions under a fake partner, with a
// disconnect injected at every step of a link trade and a link battle.
//
// The game runs the link itself (docs/NETWORKING.md): the plugin only reads its screens and draws
// cards. So what is checked here is what the plugin decides from what it reads:
//   - the trade card (LinkTrade::PickTrade): never a "confirming" card for a trade nobody agreed to,
//     never a stale pair of offers after a cancel, a decline or a cut link;
//   - the error card's "Nothing was traded" (LinkGuard::SafeToClaim): never once a trade scene was
//     up, whichever step the link was cut at;
//   - the series score (LinkSeries): a battle cut off counts as unknown, never as a win or a loss;
//   - the plugin's own work during a link (LinkGuard): no SD writes, no pause, no cutscene skip.
#include "LinkTrade.hpp"
#include "LinkGuard.hpp"
#include "Screens/OnlineBattle.hpp"

#include <cstdio>
#include <string>
#include <vector>

using namespace OneScreen;
using LinkTrade::TradeIn;
using LinkTrade::TradeScreen;
using LinkTrade::TradeState;

static int s_fail = 0, s_checks = 0;
#define CHECK(c) do { s_checks++; if (!(c)) { s_fail++; std::printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #c); } } while (0)

// --- The fake partner: a link trade as the game shows it, frame by frame ------------------------
// Each step is what the trade layout reads (TradeIn) and the scene, held for some frames.
struct Frame { std::string scene; TradeIn in; uint32_t frames; const char *step; };

static TradeIn In(bool boxScene, bool offerList, bool asked, bool list, bool notice, bool boxActive, bool evolving, bool demo,
                  int choice = 0)
{
    TradeIn i;
    i.choice = offerList ? choice : -1;
    i.boxScene = boxScene; i.offerList = offerList; i.asked = asked; i.list = list; i.notice = notice;
    i.boxActive = boxActive; i.evolving = evolving; i.demo = demo;
    return i;
}

// A whole trade with a trade evolution: box, both offer, "Trade", communicating, the demo, the
// evolution, the Pokédex entry, back in the box, the field.
static std::vector<Frame> Trade(bool evolves)
{
    std::vector<Frame> f;
    f.push_back({ "FieldRo", TradeIn(), 60, "plaza" });
    f.push_back({ "Box", In(true, false, true, false, false, true, false, false), 90, "box pick" });            // "Choose a Pokémon"
    f.push_back({ "Box", In(true, true, true, true, false, true, false, false), 60, "offer" });                 // 08
    f.push_back({ "Box", In(true, false, false, false, false, true, false, false), 3, "trade picked" });       // the list closes
    f.push_back({ "Box", In(true, false, true, false, false, true, false, false), 240, "communicating" });     // 09
    f.push_back({ "P2PTrade", In(false, false, false, false, false, false, false, true), 600, "trade demo" });  // 10
    if (evolves)
    {
        f.push_back({ "Evolution", In(false, false, false, false, false, false, true, false), 400, "evolution" });   // 11
        f.push_back({ "Zukan", TradeIn(), 200, "dex entry" });
    }
    f.push_back({ "Box", In(true, false, true, false, false, true, false, false), 90, "back in the box" });
    f.push_back({ "FieldRo", TradeIn(), 60, "plaza again" });
    return f;
}

// What the plugin sees when the link is cut: the game's notice ("The connection was interrupted"),
// then the Plaza field.
static void Cut(std::vector<Frame> &f, const std::string &scene)
{
    f.push_back({ scene, In(scene == "Box", false, false, false, true, scene == "Box", false, false), 120, "cut: notice" });
    f.push_back({ "FieldRo", TradeIn(), 60, "cut: plaza" });
}

struct Run
{
    std::vector<TradeScreen> shown;
    std::vector<std::string> steps;
    bool confirmWithoutOffer = false;   // a 09 card not preceded by 08 in the same answer
    bool safeClaimAfterTrade = false;   // "Nothing was traded" once a trade scene was up
};

// Drives PickTrade and the Plaza's error-card claim the way OnlineTrade.cpp and OnlinePlaza.cpp do.
static Run Play(const std::vector<Frame> &frames, bool fix)
{
    Run r;
    TradeState st;
    std::string lastScene;
    uint32_t tick = 0, tradeSceneAt = 0;
    bool unknownScene = false;
    TradeScreen prev = TradeScreen::None;
    uint32_t offerTick = 0, noticeTick = 0;
    int offerChoice = -1;
    bool confirmOk = false;
    for (const Frame &fr : frames)
        for (uint32_t i = 0; i < fr.frames; i++)
        {
            tick++;
            if (fr.scene != lastScene)
            {
                if (fr.scene == "FieldRo") LinkTrade::TradeLeft(st);
                if (fr.scene != "FieldRo" && fr.scene != "Battle") unknownScene = true;
                lastScene = fr.scene;
            }
            if (LinkGuard::IsTradeScene(fr.scene)) tradeSceneAt = tick;
            const TradeScreen s = LinkTrade::PickTrade(fr.in, st, fix);
            // A 09 card is the answer "Trade" to an 08 only straight after it (the list closing is
            // a few frames), with no notice in between, or as the same answer going on.
            if (s == TradeScreen::Offer) { offerTick = tick; offerChoice = fr.in.choice; }
            if (fr.in.notice) noticeTick = tick;
            if (s == TradeScreen::Confirm)
            {
                const bool ok = (prev == TradeScreen::Confirm && confirmOk)
                             || (offerTick != 0 && tick - offerTick <= 10 && noticeTick < offerTick && offerChoice == 0);
                if (!ok) r.confirmWithoutOffer = true;
                confirmOk = ok;
            }
            if (fr.in.notice && LinkGuard::SafeToClaim(false, unknownScene, tradeSceneAt, tick) && tradeSceneAt != 0)
                r.safeClaimAfterTrade = true;
            if (s != prev) { r.shown.push_back(s); r.steps.push_back(fr.step); }
            prev = s;
        }
    return r;
}

static bool Has(const Run &r, TradeScreen s)
{
    for (TradeScreen x : r.shown)
        if (x == s) return true;
    return false;
}

// --- Their card on 08 -----------------------------------------------------------
// The partner's Pokémon as the game holds it, and the card built from it the way OnlineTrade.cpp does:
// StartOver keeps the name only, a look-up fills the rest in.
struct Mon { const char *name; uint32_t pid; const char *nature; };
struct Card { std::string name, nature; uint32_t pid = 0; };

struct Offers
{
    TradeState st;
    Card card;
    bool fix;
    int lookUps = 0;
    explicit Offers(bool f) : fix(f) {}

    // One frame: 08 up or not, the name on screen, the Pokémon in the game's work.
    void Frame(bool offer, const char *onScreen, const Mon *held)
    {
        const LinkTrade::TheirCard step = LinkTrade::TheirCardStep(st.theirs, offer, card.name == onScreen,
                                                                   !card.nature.empty(), fix);
        if (step == LinkTrade::TheirCard::StartOver)
        {
            card = Card();
            card.name = onScreen;
        }
        if (step == LinkTrade::TheirCard::Keep) return;
        lookUps++;
        if (held != nullptr && card.name == held->name && (card.nature.empty() || card.pid != held->pid))
        {
            card.nature = held->nature;
            card.pid = held->pid;
        }
    }
    void Hold(int frames, bool offer, const char *onScreen, const Mon *held)
    {
        for (int i = 0; i < frames; i++) Frame(offer, onScreen, held);
    }
};

static void TheirCardTests()
{
    const Mon first = { "Pikachu", 0x1111, "Timid" }, second = { "Pikachu", 0x2222, "Brave" }, other = { "Eevee", 0x3333, "Calm" };
    for (bool fix : { false, true })
    {
        // Offers a Pikachu, takes it back, offers another one.
        Offers a(fix);
        a.Hold(60, true, "Pikachu", &first);
        CHECK(a.card.nature == "Timid");
        a.Hold(100, false, "", nullptr);
        a.Frame(true, "Pikachu", &second);
        CHECK((a.card.nature == "Brave") == fix);    // the bug: still the first one's
        a.Hold(60, true, "Pikachu", &second);
        CHECK((a.card.nature == "Brave") == fix);

        // Two trades in a row, the box between them; then the Plaza in between (TradeLeft).
        Offers b(fix);
        b.Hold(60, true, "Pikachu", &first);
        LinkTrade::TradeLeft(b.st);
        b.Frame(true, "Pikachu", &second);
        CHECK((b.card.nature == "Brave") == fix);

        // The name is on screen before the game has swapped its own copy: right a moment later.
        Offers c(fix);
        c.Hold(60, true, "Pikachu", &first);
        c.Hold(30, false, "", nullptr);
        c.Hold(5, true, "Pikachu", &first);
        c.Hold(16, true, "Pikachu", &second);
        CHECK((c.card.nature == "Brave") == fix);

        // Not readable at first: name only, never the last one's details; filled in when it is.
        Offers d(fix);
        d.Hold(60, true, "Pikachu", &first);
        d.Hold(30, false, "", nullptr);
        d.Frame(true, "Pikachu", nullptr);
        CHECK(d.card.nature.empty() == fix);
        d.Hold(2, true, "Pikachu", &second);
        CHECK((d.card.nature == "Brave") == fix);

        // Another species always was right, and through 09 / 10 the card stays (08 is down there).
        Offers e(fix);
        e.Hold(60, true, "Pikachu", &first);
        e.Hold(30, false, "", nullptr);
        e.Hold(2, true, "Eevee", &other);
        CHECK(e.card.nature == "Calm");
        e.Hold(900, false, "", nullptr);
        CHECK(e.card.name == "Eevee" && e.card.nature == "Calm");

        // The cost: four look-ups a second while the offer is up, none before.
        Offers f(fix);
        f.Hold(601, true, "Pikachu", &first);
        CHECK(f.lookUps == (fix ? 41 : 1));
    }
}

int main()
{
    TheirCardTests();

    // --- A clean trade shows every card in order --------------------------------------------------
    for (bool evolves : { false, true })
    {
        const Run r = Play(Trade(evolves), true);
        CHECK(Has(r, TradeScreen::Box) && Has(r, TradeScreen::Offer) && Has(r, TradeScreen::Confirm) && Has(r, TradeScreen::Send));
        CHECK(Has(r, TradeScreen::Evolve) == evolves);
        CHECK(!r.confirmWithoutOffer);
        // The fix changes nothing on a clean trade.
        const Run old = Play(Trade(evolves), false);
        CHECK(old.shown == r.shown);
    }

    // --- The stale pair: offer, cancel, back in the box with the game's prompt ---------------------
    {
        std::vector<Frame> f;
        f.push_back({ "FieldRo", TradeIn(), 60, "plaza" });
        f.push_back({ "Box", In(true, true, true, true, false, true, false, false), 50, "offer" });
        f.push_back({ "Box", In(true, true, true, true, false, true, false, false, 3), 10, "cursor on Cancel" });
        f.push_back({ "Box", In(true, false, false, false, false, true, false, false), 2, "cancel picked" });
        f.push_back({ "Box", In(true, false, true, false, false, true, false, false), 200, "box prompt again at once" });
        const Run old = Play(f, false), now = Play(f, true);
        CHECK(old.confirmWithoutOffer);    // the bug: "confirming" for a trade that was cancelled
        CHECK(!now.confirmWithoutOffer);
        CHECK(!Has(now, TradeScreen::Confirm));
    }
    // The partner declines / cancels: a notice, then the box again.
    {
        std::vector<Frame> f;
        f.push_back({ "Box", In(true, true, true, true, false, true, false, false), 60, "offer" });
        f.push_back({ "Box", In(true, false, false, false, false, true, false, false), 3, "trade picked" });
        f.push_back({ "Box", In(true, false, true, false, false, true, false, false), 100, "communicating" });
        f.push_back({ "Box", In(true, false, false, false, true, true, false, false), 90, "partner cancelled (notice)" });
        f.push_back({ "Box", In(true, false, true, false, false, true, false, false), 200, "box prompt again" });
        const Run old = Play(f, false), now = Play(f, true);
        CHECK(old.confirmWithoutOffer);
        CHECK(!now.confirmWithoutOffer);
        // The real answer still shows its card.
        CHECK(Has(now, TradeScreen::Confirm));
    }

    // --- A disconnect injected at every step of a trade --------------------------------------------
    for (bool evolves : { false, true })
    {
        const std::vector<Frame> whole = Trade(evolves);
        for (size_t cutAt = 1; cutAt + 1 < whole.size(); cutAt++)
        {
            std::vector<Frame> f(whole.begin(), whole.begin() + (long)cutAt + 1);
            f.back().frames /= 2;   // cut halfway through that step
            Cut(f, f.back().scene);
            // Then a whole new trade with someone else.
            const std::vector<Frame> next = Trade(false);
            f.insert(f.end(), next.begin(), next.end());
            const Run r = Play(f, true);
            CHECK(!r.confirmWithoutOffer);
            // Never "Nothing was traded" once the trade box or the trade scene was up.
            CHECK(!r.safeClaimAfterTrade);
            // The second trade starts clean: its first card after the cut is the box or the Plaza.
            size_t i = 0;
            while (i < r.steps.size() && r.steps[i].compare(0, 4, "cut:") != 0) i++;
            for (; i < r.steps.size() && r.steps[i].compare(0, 4, "cut:") == 0; i++)
                CHECK(r.shown[i] == TradeScreen::None || r.shown[i] == TradeScreen::Box);
        }
    }

    // --- The error card's claim, step by step -------------------------------------------------------
    {
        // Cut while still in the Plaza (the invite, "Communicating"): nothing could have moved.
        CHECK(LinkGuard::SafeToClaim(false, false, 0, 500));
        // Cut in a battle: a battle never moves Pokémon.
        CHECK(LinkGuard::SafeToClaim(true, false, 0, 500));
        // Cut in the trade box, the demo, the evolution, the dex entry: never claimed, in a battle
        // mode left over from an earlier link too, for a minute after.
        for (const char *scene : { "Box", "P2PTrade", "Evolution", "Zukan" })
        {
            CHECK(LinkGuard::IsTradeScene(scene));
            CHECK(!LinkGuard::SafeToClaim(true, false, 100, 100));
            CHECK(!LinkGuard::SafeToClaim(true, true, 100, 100 + LinkGuard::TradeHoldPasses));
        }
        CHECK(!LinkGuard::IsTradeScene("Battle") && !LinkGuard::IsTradeScene("FieldRo") && !LinkGuard::IsTradeScene("NBR"));
    }

#ifdef SD_HAVE_LINK_SERIES   // LinkSeries / JudgeLinkBattle come with the series job (not in this tree yet)
    // --- A link battle cut at each step: the series never guesses -----------------------------------
    {
        // rules, team pick, VS intro, mid-battle, last turn: the last reading before the scene ended.
        struct Cut { int mine, theirs; const char *step; };
        const Cut cuts[] = { { -1, -1, "before the battle" }, { 3, 3, "mid-battle" }, { 1, 1, "last Pokémon each" },
                             { 2, -1, "partner side unread" } };
        for (const Cut &c : cuts)
        {
            LinkSeries s;
            s.Reset("Kai");
            s.Add(LinkResult::Won);
            s.Add(JudgeLinkBattle(c.mine, c.theirs));
            CHECK(JudgeLinkBattle(c.mine, c.theirs) == LinkResult::Unknown);
            CHECK(!s.Known());   // no score shown, never a wrong one
        }
        // A real finish still counts, both ways, and a rematch with someone else starts over.
        LinkSeries s;
        s.Reset("Kai");
        s.Add(JudgeLinkBattle(2, 0)); s.Add(JudgeLinkBattle(0, 1)); s.Add(JudgeLinkBattle(1, 0));
        CHECK(s.Known() && s.wins == 2 && s.losses == 1 && s.Score() == "2\xE2\x80\x93" "1");
        s.Reset("Ana");
        CHECK(!s.Known() && s.wins == 0 && s.losses == 0 && s.partner == "Ana");
    }

#endif

    // --- What the plugin itself may do during a link ------------------------------------------------
    CHECK(!LinkGuard::AllowSdWrite(true) && LinkGuard::AllowSdWrite(false));
    CHECK(!LinkGuard::AllowLogFlush(true));
    CHECK(!LinkGuard::AllowPause(true) && LinkGuard::AllowPause(false));
    CHECK(!LinkGuard::AllowCutsceneSkip(true) && LinkGuard::AllowCutsceneSkip(false));
    // The command file during a link without a host watcher: every 5 s, never every frame.
    {
        uint32_t polls = 0;
        for (uint32_t f = 1; f <= 600; f++) polls += LinkGuard::AllowCommandPoll(true, false, f) ? 1 : 0;
        CHECK(polls == 2);
    }

    std::printf("link_trade_test: %d checks, %d failed\n", s_checks, s_fail);
    return s_fail ? 1 : 0;
}
