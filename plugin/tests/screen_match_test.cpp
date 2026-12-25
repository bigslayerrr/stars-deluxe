// The Festival Plaza and Poke Pelago screen checks on scaled and filtered
// screens. Synthetic screens are drawn at the game's 1x layout, rendered the way an emulator does
// at a higher internal resolution (2x, 3x), optionally with a linear texture filter on the
// game's UI, and handed back at 1x by a box or bilinear downscale; plus RGB565 framebuffers and
// a darker GPU. The exact checks (tolerant_checks = off) are the older ones; the tolerant ones
// must recognise every variant and never take the Battle / Trade views or the captured
// non-matching screens for Quit / Isle / Ask. Build and run: make -C tests.

#include "PartyListProbe.hpp"
#include "ScreenMatch.hpp"
#include "Screens/FestivalPlaza.hpp"
#include "Screens/Pelago.hpp"
#include "festival_plaza_samples.hpp"
#include "party_list_samples.hpp"
#include "pelago_samples.hpp"
#include "scaled_screens.hpp"

#include <cmath>
#include <cstdio>
#include <string>
#include <vector>

using namespace OneScreen;
using namespace Scaled;

static int s_failures = 0;
#define CHECK(c) do { if (!(c)) { std::printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #c); s_failures++; } } while (0)

// --- Festival Plaza ---------------------------------------------------------------------------

static const Sample Bg = { 241, 241, 224 };     // the Plaza's paper
static const Sample Salmon = { 255, 169, 144 };

// The quit view (and Battle / Trade): the sample points sit on shape edges, as measured.
static std::vector<Rect> FestivalQuitish(bool quit)
{
    std::vector<Rect> r;
    r.push_back({ 0, 0, 9, 239, Salmon });                           // the left strip
    r.push_back({ 4, 0, 5, quit ? 60 : 20, { 78, 64, 32 } });        // the message border (2 px)
    r.push_back({ 40, 108, 280, 118, { 51, 167, 255 } });            // the Quit pill: (40,113), (280,113) on its ends
    r.push_back({ 40, 119, 280, 129, { 113, 187, 253 } });           // its lower band: (40,124), (280,124) on its ends
    r.push_back({ 98, 198, 108, 208, { 255, 144, 93 } });
    r.push_back({ 140, 198, 150, 208, { 255, 236, 227 } });
    r.push_back({ 182, 198, 192, 208, { 255, 238, 230 } });
    return r;
}

static std::vector<Rect> FestivalHub()
{
    // The five circles (squares here), sample points in their interiors.
    std::vector<Rect> r;
    const Sample c[5] = { { 229, 55, 14 }, { 47, 212, 229 }, { 255, 238, 68 }, { 238, 136, 255 }, { 136, 221, 0 } };
    const auto &p = FestivalPlazaSamplePoints();
    for (int i = 0; i < 5; i++) r.push_back({ p[i].x - 8, p[i].y - 8, p[i].x + 8, p[i].y + 8, c[i] });
    return r;
}

static void TestFestivalCaptures()
{
    using namespace FestivalCaptures;
    const auto &pts = FestivalPlazaSamplePoints();
    for (const Sample *cap : { hub, walk, quit, battle, trade, link, list, prof2 })
    {
        Match::PointSamples ps{ pts.data(), cap, FestivalSampleCount };
        const Match::Source src = Match::FromPoints(ps);
        CHECK(DecodeFestivalPlazaAt(src, false) == DecodeFestivalPlaza(cap));
        CHECK(DecodeFestivalPlazaAt(src, true) == DecodeFestivalPlaza(cap));   // tolerant: same verdict on every capture
    }
}

static void TestFestivalScaled(int &oldMisses)
{
    for (const Variant &v : Variants())
    {
        const Screen1x quit = Make(320, 240, Bg, FestivalQuitish(true), v);
        const Screen1x battle = Make(320, 240, Bg, FestivalQuitish(false), v);
        const Screen1x hub = Make(320, 240, Bg, FestivalHub(), v);
        const FestivalView q = DecodeFestivalPlazaAt(quit.src, true);
        CHECK(q == FestivalView::Quit);
        CHECK(DecodeFestivalPlazaAt(battle.src, true) == FestivalView::Other);   // never Battle / Trade as Quit
        CHECK(DecodeFestivalPlazaAt(hub.src, true) == FestivalView::Hub);
        const bool oldQuit = DecodeFestivalPlazaAt(quit.src, false) == FestivalView::Quit;
        const bool oldHub = DecodeFestivalPlazaAt(hub.src, false) == FestivalView::Hub;
        CHECK(DecodeFestivalPlazaAt(battle.src, false) == FestivalView::Other);
        if (!oldQuit) oldMisses++;
        std::printf("  festival %-34s quit: exact %-4s tolerant %-4s | hub: exact %-4s tolerant ok\n", v.Name().c_str(),
                    oldQuit ? "ok" : "MISS", q == FestivalView::Quit ? "ok" : "MISS", oldHub ? "ok" : "MISS");
        if (v.n == 1 && !v.filter && !v.rgb565) CHECK(oldQuit && oldHub);   // at 1x the exact check works (it was measured there)
    }
}

// --- Poke Pelago ------------------------------------------------------------------------------

static const Sample Grass = { 48, 148, 92 };
static const Sample Beige = { 247, 231, 198 };

static std::vector<Rect> PelagoIsle(bool dimmed)
{
    // Each arrow: a block holding (16,117) one px above its lower edge, a band holding (16,120),
    // and a thin stroke whose top edge is (20,113); mirrored about x = 159.5.
    const Sample a = dimmed ? Sample{ 35, 52, 65 } : Sample{ 136, 204, 255 };
    const Sample b = dimmed ? Sample{ 43, 56, 65 } : Sample{ 170, 221, 255 };
    const Sample c = dimmed ? Sample{ 26, 48, 65 } : Sample{ 102, 187, 255 };
    std::vector<Rect> r;
    for (int side = 0; side < 2; side++)
    {
        const auto X = [side](int x0, int x1) { return side ? std::pair<int, int>(319 - x1, 319 - x0) : std::pair<int, int>(x0, x1); };
        auto p = X(13, 18); r.push_back({ p.first, 114, p.second, 118, a });
        p = X(13, 18);      r.push_back({ p.first, 119, p.second, 121, b });
        p = X(19, 21);      r.push_back({ p.first, 113, p.second, 116, c });
    }
    return r;
}

static std::vector<Rect> PelagoAsk()
{
    std::vector<Rect> r;
    for (int y : { 90, 150 }) r.push_back({ 30, y - 6, 290, y + 6, { 220, 255, 255 } });   // Yes / No pills
    return r;
}

static std::vector<Rect> PelagoTopMessage()
{
    std::vector<Rect> r;
    r.push_back({ 30, 166, 160, 182, { 5, 78, 254 } });       // the nameplate (interior points)
    r.push_back({ 40, 196, 200, 214, { 207, 249, 240 } });    // message, left edge at x 40
    r.push_back({ 201, 196, 360, 214, { 196, 255, 255 } });   // right edge at x 360
    return r;
}

static void TestPelagoCaptures()
{
    using namespace PelagoCaptures;
    const auto &pts = PelagoSamplePoints();
    for (const OneScreen::Sample *cap : { IsleBottom, AfterNoBottom, AskBottom, XMenuBottom, Isle1Bottom, Isle2Bottom, Isle3Bottom,
                                          Isle4Bottom, Isle5Bottom, LeftBottom, AfterYesBottom })
    {
        Match::PointSamples ps{ pts.data(), cap, PelagoBottomSampleCount };
        const Match::Source src = Match::FromPoints(ps);
        CHECK(PelagoBottomFlagsAt(src, false) == PelagoBottomFlags(cap));
        CHECK(PelagoBottomFlagsAt(src, true) == PelagoBottomFlags(cap));
    }
    const auto &tp = PelagoMessagePoints();
    for (const OneScreen::Sample *cap : { IsleTop, AfterNoTop, AskTop, XMenuTop, AfterYesTop })
    {
        Match::PointSamples ps{ tp.data(), cap, 4 };
        const Match::Source src = Match::FromPoints(ps);
        CHECK(PelagoMessageAt(src, 1.0f, false) == PelagoMessage(cap));
        CHECK(PelagoMessageAt(src, 1.0f, true) == PelagoMessage(cap));
    }
}

static void TestPelagoScaled(int &oldMisses)
{
    for (const Variant &v : Variants())
    {
        const Screen1x isle = Make(320, 240, Grass, PelagoIsle(false), v);
        const Screen1x clear = Make(320, 240, { 20, 40, 30 }, PelagoIsle(true), v);
        const Screen1x ask = Make(320, 240, Beige, PelagoAsk(), v);
        const Screen1x msg = Make(400, 240, { 90, 120, 60 }, PelagoTopMessage(), v);
        const Screen1x field = Make(320, 240, Grass, {}, v);
        CHECK(PelagoBottomFlagsAt(isle.src, true) == WorldPelagoIsle);
        CHECK(PelagoBottomFlagsAt(clear.src, true) == WorldPelagoClear);
        CHECK(PelagoBottomFlagsAt(ask.src, true) == WorldPelagoAsk);
        CHECK(PelagoMessageAt(msg.src, 1.0f, true));
        CHECK(PelagoBottomFlagsAt(field.src, true) == 0 && !PelagoMessageAt(field.src, 1.0f, true));
        const bool oldIsle = PelagoBottomFlagsAt(isle.src, false) == WorldPelagoIsle;
        const bool oldClear = PelagoBottomFlagsAt(clear.src, false) == WorldPelagoClear;
        const bool oldAsk = PelagoBottomFlagsAt(ask.src, false) == WorldPelagoAsk;
        const bool oldMsg = PelagoMessageAt(msg.src, 1.0f, false);
        oldMisses += !oldIsle + !oldClear + !oldAsk + !oldMsg;
        std::printf("  pelago   %-34s exact: isle %-4s clear %-4s ask %-4s message %-4s | tolerant: all ok\n", v.Name().c_str(),
                    oldIsle ? "ok" : "MISS", oldClear ? "ok" : "MISS", oldAsk ? "ok" : "MISS", oldMsg ? "ok" : "MISS");
    }
    // Widescreen: the top-screen message squeezed about x = 200 still reads.
    std::vector<Rect> wide;
    for (Rect r : PelagoTopMessage())
    {
        const auto X = [](int x) { return (int)std::lround(200.0 + (x - 200) / (16.0 / 9.0 / (5.0 / 3.0))); };
        r.x0 = X(r.x0); r.x1 = X(r.x1);
        wide.push_back(r);
    }
    const Screen1x w = Make(400, 240, { 90, 120, 60 }, wide, { 2, true, Down::Bilinear, false, 1.f });
    CHECK(PelagoMessageAt(w.src, (float)(16.0 / 9.0 / (5.0 / 3.0)), true));
}

static void TestPrimitives()
{
    const u8 rgb[] = { 10, 10, 10, 200, 100, 50, 10, 10, 10 };
    const Match::Image img{ 3, 1, rgb };
    const Match::Source src = Match::FromImage(img);
    CHECK(!Match::NearAt(src, 0, 0, { 200, 100, 50 }, 20, 0));
    CHECK(Match::NearAt(src, 0, 0, { 200, 100, 50 }, 20, 1));
    CHECK(Match::NearAt(src, 1, 0, { 215, 85, 65 }, 20, 0) && !Match::NearAt(src, 1, 0, { 225, 100, 50 }, 20, 0));
    CHECK(!Match::NearAt(src, 5, 0, { 10, 10, 10 }, 20, 1));   // off the image: nothing
    const Sample none = Match::At(src, -1, 0);
    CHECK(none.r == 0 && none.g == 0 && none.b == 0);
}

// The Party's plain list: the HD Party takes buttons only while it is seen.
static void TestPartyList()
{
    using namespace PartyCaptures;
    static const SamplePoint points[6] = { { 5, 226 }, { 20, 232 }, { 30, 215 }, { 150, 220 }, { 240, 220 }, { 300, 222 } };
    const auto list = [](const Sample *pixels, bool tolerant) {
        const Match::Windows w = { points, pixels, 6, 1 };
        return PartyListAt(Match::FromWindows(w), tolerant);
    };
    CHECK(list(ListPlain, false) && list(ListPlain, true));
    CHECK(!list(ListAnime4x, false) && !list(ListAnime2x, false));      // the defect: no button did anything
    CHECK(list(ListAnime4x, true) && list(ListAnime2x, true));
    for (const Sample *other : { MovePlain, MoveAnime4x, PlaceAnime4x, MoveAnime2x, SlotPlain, SlotAnime4x, SlotAnime2x })
        CHECK(!list(other, false) && !list(other, true));
}

int main(void)
{
    TestPartyList();
    TestPrimitives();
    TestFestivalCaptures();
    TestPelagoCaptures();
    int festivalMisses = 0, pelagoMisses = 0;
    TestFestivalScaled(festivalMisses);
    TestPelagoScaled(pelagoMisses);
    // The point of the job: the exact 1x checks do miss scaled / filtered screens.
    CHECK(festivalMisses > 0);
    CHECK(pelagoMisses > 0);
    std::printf("screen_match_test: exact checks missed %d Plaza quit and %d Pelago views of %d variants; tolerant: none\n",
                festivalMisses, pelagoMisses, (int)Variants().size());
    std::printf("screen_match_test: %s (%d failures)\n", s_failures ? "FAILED" : "passed", s_failures);
    return s_failures ? 1 : 0;
}
