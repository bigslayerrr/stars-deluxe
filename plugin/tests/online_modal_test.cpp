// No online modal lets the game's own screen read through, and none answers a
// tap meant for what's under it.
//
// Every online screen is drawn over the game's own layout (NBR, the trade box, the pick screen,
// the Plaza). Each modal (a card that asks, waits or warns over a screen) is recorded as the host
// gets it, and checked:
//   - the game reads through at no more than 1 - ModalCover (14%): the product of (1 - alpha) of
//     every full-picture fill, the only thing that covers the game (our screens draw no backdrop
//     of their own; their cards and plates are not full-picture);
//   - every tap area registered is the modal's own: inside something drawn after its last
//     full-picture shade.
// Built twice: as is (every case must pass), and with SD_COVER_MODALS=0 (the code before this
// job), where the cases that bled must fail: `online_modal_test --old` checks that this test sees
// the bleed it was written for.
//
//   online_modal_test [--old]

#include <cmath>
#include <cstdio>
#include <cstring>
#include <functional>
#include <string>
#include <vector>

#include "PartyData.hpp"

namespace OneScreen
{
    bool FestivalPlazaDetected(u32, const std::string &) { return false; }
}

#include "online_battle_host.hpp"
#include "../Sources/Screens/OnlineBattle.cpp"

#include "Screens/OnlinePlaza.hpp"
#include "Screens/OnlineTrade.hpp"
#include "Box.hpp"
#include "Party.hpp"
#include "UI/Assets.hpp"

namespace OneScreen
{
    PartyState ReadParty(u32) { return PartyState(); }
    BattleState ReadBattle(u32) { return BattleState(); }   // the link series reads it (CountLeft)
    std::string SpeciesName(u16) { return std::string(); }
    bool PaneWatchText(unsigned, unsigned, std::string &, float *) { return false; }
    void SetPaneWatch(unsigned, const PaneKey *, unsigned) {}
    bool RegulationSelectRead(RegulationView &) { return false; }
    bool PickScreenRead(PickView &) { return false; }
    bool FieldChoices(std::vector<std::string> &, int &) { return false; }
    bool ButtonChoices(std::vector<std::string> &, int &) { return false; }
    bool TeamSelectQuestion(std::string &, std::string &) { return false; }
    UI::Surface SurfaceFromScreen(const CTRPluginFramework::Screen &) { return UI::Surface(); }
    namespace UI
    {
        void RequestAssets(void) {}
        MoveInfo AssetMove(u16) { return MoveInfo(); }
        std::string AssetMoveName(u16, const std::string &fallback) { return fallback; }
        std::string AssetAbilityName(u16, const std::string &fallback) { return fallback; }
        std::string AssetTypeName(u8, const std::string &fallback) { return fallback; }
    }
    // OnlineTrade.cpp's game reads (3DS): never called by the draw code tested here.
    std::string ItemName(u16) { return std::string(); }
    std::string MsgLine(u32, u32, u32, u32) { return std::string(); }
    BoxStorage ReadBoxStorage(void) { return BoxStorage(); }
    BoxView ReadBoxView(u32) { return BoxView(); }
    std::string BoxName(const BoxStorage &, u32) { return std::string(); }
    Pk7 ReadBoxMon(const BoxStorage &, u32, u32) { return Pk7(); }
    Pk7 ReadParam(u32) { return Pk7(); }
    bool BoxDetailsShown(void) { return false; }
}

using namespace OneScreen;

namespace
{
    int s_checks = 0, s_failures = 0;
    bool s_old = false;
    std::vector<std::string> s_bled;     // cases that failed (for --old)

    struct Item { int op; float l, t, r, b; u8 alpha; };
    std::vector<Item> s_items;
    std::vector<T::PromptHit> s_hits;
    int s_owner;

    float Fx(const u8 *p) { int16_t v; std::memcpy(&v, p, 2); return v / 8.f; }
    float DesignX(float sx) { return (sx + UI::Design::Left) * UI::Design::Scale; }
    float DesignY(float sy) { return sy * UI::Design::Scale; }

    template <typename F>
    void Record(F draw)
    {
        UI::Record::Init();
        const int slot = UI::Record::Begin(&s_owner, UI::Rect{ 0, 0, 400, 120 }, 0);
        std::vector<u8> pixels(400 * 240 * 4, 0);
        UI::Canvas canvas(UI::Surface{ pixels.data(), 4, 400 * 4, UI::PixelFormat::RGBA8, 400, 240 });
        canvas.SetRecord(slot);
        UI::Design::Begin(canvas);
        s_hits.clear();
        T::CapturePrompts(&s_hits);
        draw(canvas);
        T::CapturePrompts(nullptr);
        const UI::Record::Slot &s = UI::Record::BlockForTest().slot[slot];
        s_items.clear();
        for (int i = 0; i < s.used && s.data[i + 1] != 0; i += s.data[i + 1] * 4)
        {
            const u8 *p = s.data + i;
            Item it{ p[0], 0, 0, 0, 0, 255 };
            if (it.op == UI::Record::OpAsset || it.op == UI::Record::OpFillRect)
            {
                it.l = DesignX(Fx(p + 4)); it.t = DesignY(Fx(p + 6));
                it.r = it.l + Fx(p + 8) * UI::Design::Scale; it.b = it.t + Fx(p + 10) * UI::Design::Scale;
                it.alpha = p[15];        // the colour's alpha (RGBA, packed r g b a)
            }
            else if (it.op == UI::Record::OpText2)
            {
                it.l = DesignX(Fx(p + 4)); it.t = DesignY(Fx(p + 6)) - Fx(p + 10) * UI::Design::Scale;
                it.r = it.l + Fx(p + 8) * UI::Design::Scale; it.b = DesignY(Fx(p + 6)) + 8.f;
            }
            else
                continue;
            s_items.push_back(it);
        }
    }

    bool FullPicture(const Item &o)
    {
        return o.op == UI::Record::OpFillRect && o.l <= 0.5f && o.t <= 0.5f && o.r >= 1919.5f && o.b >= 1079.5f;
    }

    // One modal: how much of the game reads through, and whether every tap is the modal's own.
    void Modal(const std::string &name, const std::function<void(UI::Canvas &)> &draw, bool needsTaps)
    {
        Record(draw);
        double through = 1.0;
        size_t top = 0;
        for (size_t i = 0; i < s_items.size(); i++)
            if (FullPicture(s_items[i])) { through *= 1.0 - s_items[i].alpha / 255.0; top = i + 1; }
        bool ok = true;
        std::string why;
        if (top == 0) { ok = false; why += " no shade at all;"; }
        if (through > 1.0 - UI::Design::ModalCover + 0.005)
        {
            ok = false;
            char b[64]; std::snprintf(b, sizeof b, " %.0f%% of the game reads through;", through * 100.0);
            why += b;
        }
        for (const T::PromptHit &h : s_hits)
        {
            const float cx = DesignX(h.r.x + h.r.w / 2.f), cy = DesignY(h.r.y + h.r.h / 2.f);
            bool own = false;
            for (size_t i = top; i < s_items.size() && !own; i++)
                own = s_items[i].op != UI::Record::OpFillRect || !FullPicture(s_items[i])
                    ? (cx >= s_items[i].l - 2.f && cx <= s_items[i].r + 2.f && cy >= s_items[i].t - 2.f && cy <= s_items[i].b + 2.f) : false;
            if (!own) { ok = false; char b[96]; std::snprintf(b, sizeof b, " a tap at (%.0f, %.0f) is under the modal;", cx, cy); why += b; }
        }
        if (needsTaps && s_hits.empty()) { ok = false; why += " the modal's own prompts aren't tappable;"; }
        s_checks++;
        if (!ok)
        {
            s_bled.push_back(name);
            if (!s_old) { s_failures++; std::printf("FAIL %s:%s\n", name.c_str(), why.c_str()); }
        }
    }

    OnlineMon Mon(const char *name, int level)
    {
        OnlineMon m;
        m.name = name; m.level = level; m.gender = 0; m.type = 10;
        return m;
    }
    OnlineMonCard Card(const char *name)
    {
        OnlineMonCard c;
        c.mon = Mon(name, 50);
        c.species = 25; c.types[0] = 12; c.nature = "Jolly"; c.ability = "Static"; c.item = "None"; c.ot = "Ash";
        c.moves[0] = "Thunderbolt"; c.moveTypes[0] = 12;
        return c;
    }
}

int main(int argc, char **argv)
{
    s_old = argc > 1 && !std::strcmp(argv[1], "--old");
    const PlazaView plaza = SamplePlaza();
    const std::vector<std::string> yesNo = { "Yes", "No" };

    // 07b: the game's question over the trade box.
    TradeBoxView box;
    box.boxName = "Box 1"; box.cursor = 3; box.partner = "Kai";
    for (u32 i = 0; i < BoxSlots; i++) box.slotType[i] = i % 3 ? (u8)(i % 18) : 0xFF;
    box.party[0] = Mon("Pikachu", 50);
    box.haveCard = true; box.card = Card("Pikachu");
    box.choices = { "Offer for trade", "Summary", "Cancel" }; box.choice = 0;
    Modal("07b trade box question", [&](UI::Canvas &c) { DrawOnlineTradeBox(c, box); }, false);

    // 09: the trade confirm, over 08 (as live) and alone.
    TradeOfferView offer;
    offer.mine = Card("Pikachu"); offer.theirs = Card("Eevee"); offer.partner = "Kai"; offer.partnerReady = true;
    TradeConfirmView confirm;
    confirm.mine = "Pikachu"; confirm.theirs = "Eevee"; confirm.partner = "Kai";
    Modal("09 trade confirm over 08", [&](UI::Canvas &c) { DrawOnlineTradeConfirm(c, confirm, &offer); }, false);
    Modal("09 trade confirm alone", [&](UI::Canvas &c) { DrawOnlineTradeConfirm(c, confirm, nullptr); }, false);

    // 04 / 05: ChoiceModal over our own screens.
    OnlineRulesView rules;
    rules.partner = "Kai"; rules.choices = { "Confirm", "Info", "Back" }; rules.choice = 0;
    Modal("04 rules question", [&](UI::Canvas &c) { DrawOnlineRules(c, rules); }, true);
    OnlineTeamView team;
    team.partner = "Kai"; team.v.count = 6;
    for (int i = 0; i < 6; i++) team.mons[i] = Mon("Pikachu", 50);
    team.ask1 = "You'll battle with your Team 1."; team.ask2 = "Is it OK?"; team.choices = yesNo; team.choice = 0;
    Modal("05 team question", [&](UI::Canvas &c) { DrawOnlineTeam(c, team); }, true);

    // 14 / 16: keep playing, and the cancel card over it.
    OnlineAgainView again;
    again.options[0] = "Play with the same rules"; again.options[1] = "Play with different rules"; again.partner = "Kai";
    Modal("14 keep playing", [&](UI::Canvas &c) { DrawOnlineAgain(c, again); }, true);
    again.cancelQuestion = "Stop playing?"; again.cancelChoices = yesNo; again.cancelCursor = 0;
    Modal("16 cancel over 14", [&](UI::Canvas &c) { DrawOnlineAgain(c, again); }, false);

    // 03 / 17: the steps card, over the Plaza and alone; 12: the error card.
    const WaitKind kinds[] = { WaitKind::Requesting, WaitKind::Connecting, WaitKind::Communicating, WaitKind::SendingRules,
                               WaitKind::PartnerDeciding, WaitKind::Waiting, WaitKind::PartnerStopped, WaitKind::Ending };
    for (WaitKind k : kinds)
    {
        const WaitView w = SampleWait(k, 0.4f);
        const std::string n = "03/17 steps " + std::to_string((int)k);
        Modal(n + " over the Plaza", [&](UI::Canvas &c) { DrawWait(c, w, &plaza); }, false);
        Modal(n + " alone", [&](UI::Canvas &c) { DrawWait(c, w); }, false);
    }
    ErrorView error = SampleError();
    Modal("12 error over the Plaza", [&](UI::Canvas &c) { DrawError(c, error, &plaza); }, true);
    Modal("12 error alone", [&](UI::Canvas &c) { DrawError(c, error); }, true);
    error.askRetry = true;
    Modal("12 error, try again", [&](UI::Canvas &c) { DrawError(c, error, &plaza); }, true);

    // The game's own prompts as our card (OnlineFlow): a question, a list, a notice.
    OnlineNativeCardView q;
    q.title = "You'll battle with your Team 1. Is it OK?"; q.choices = yesNo; q.cursor = 0;
    Modal("native question", [&](UI::Canvas &c) { DrawOnlineNativeCard(c, q); }, true);
    OnlineNativeCardView list;
    list.title = "What would you like to do?"; list.choices = { "Link Battle", "Link Trade", "Battle Spot", "Cancel" }; list.cursor = 1;
    Modal("native list", [&](UI::Canvas &c) { DrawOnlineNativeCard(c, list); }, true);
    OnlineNativeCardView notice;
    notice.body = "Communication with the other player was interrupted."; notice.okChip = true;
    Modal("native notice", [&](UI::Canvas &c) { DrawOnlineNativeCard(c, notice); }, true);

    if (s_old)
    {
        // The code before this job: the cases the owner saw bleed must fail here.
        // 14, 16 and 12 alone were already fully covered in this tree before (the
        // 18 Dec gate's Shade(1)), so only 09 is expected to bleed in the old build here.
        const char *const expected[] = { "09 trade confirm over 08", "09 trade confirm alone" };
        for (const char *e : expected)
        {
            bool seen = false;
            for (const std::string &b : s_bled) seen |= b == e;
            s_checks++;
            if (!seen) { s_failures++; std::printf("FAIL --old: \"%s\" should bleed without SD_COVER_MODALS\n", e); }
        }
        std::printf("online_modal_test --old (SD_COVER_MODALS=0): %zu of %d modals bleed:", s_bled.size(), s_checks - 5);
        for (const std::string &b : s_bled) std::printf(" [%s]", b.c_str());
        std::printf("\n");
    }
    std::printf("online_modal_test%s: %d checks, %d failed\n", s_old ? " --old" : "", s_checks, s_failures);
    return s_failures ? 1 : 0;
}
