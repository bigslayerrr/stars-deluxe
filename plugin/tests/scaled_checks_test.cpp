// The rest of the pixel audit on scaled and filtered screens. The Ride Pager's
// usable rows, the move screen's Mega / Z / Ultra Burst button and Z rows, and the sub-screens'
// windowed samples (SubScreens.cpp) go through the same pipeline as screen_match_test (2x / 3x
// internal resolution, linear filter, box / bilinear read-back, RGB565, a darker GPU). The exact
// checks (tolerant_checks = off) are the older ones; the tolerant / game-state ones must get every
// variant right and never see a button that is not there. Build and run: make -C tests.

#include "BattlePowerProbe.hpp"
#include "ScreenMatch.hpp"
#include "Screens/FestivalPlaza.hpp"
#include "Screens/Pelago.hpp"
#include "Screens/RidePager.hpp"
#include "scaled_screens.hpp"

#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

using namespace OneScreen;
using namespace Scaled;

static int s_failures = 0;
#define CHECK(c) do { if (!(c)) { std::printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #c); s_failures++; } } while (0)

static const char *Ok(bool b) { return b ? "ok" : "MISS"; }

// --- Ride Pager -------------------------------------------------------------------------------
// Each row: the plus box at x 44, the button at x 290, the name's strokes (1 px, black on usable
// rows, grey on unusable ones) through some of the 16 name points. The cursor row's button pulses
// cyan whether or not the row is usable.

static const Sample PagerBg = { 236, 242, 246 };

static std::vector<Rect> Pager(unsigned count, unsigned cursor, unsigned usable)
{
    std::vector<Rect> r;
    for (unsigned row = 0; row < count; row++)
    {
        const int y = 30 * (int)row;
        const bool u = (usable >> row) & 1;
        r.push_back({ 36, y + 8, 52, y + 22, { 210, 210, 210 } });   // the plus box (empty)
        const Sample button = row == cursor ? Sample{ 150, 225, 230 } : u ? Sample{ 210, 245, 250 } : Sample{ 108, 165, 212 };
        r.push_back({ 266, y + 6, 314, y + 24, button });
        const Sample ink = u ? Sample{ 24, 24, 28 } : Sample{ 150, 156, 164 };
        for (int k = 0; k < 8; k += 2)
            r.push_back({ 112 + 6 * k, y + 11, 112 + 6 * k, y + 18, ink });   // a 1 px stroke
    }
    return r;
}

static RidePagerState PagerState(unsigned count, unsigned cursor)
{
    RidePagerState s;
    s.object = 0x30000000;
    s.count = count;
    s.cursor = cursor;
    for (unsigned i = 0; i < count; i++) s.ids[i] = (u8)i;
    return s;
}

static void TestRidePagerScaled(int &oldMisses, int &cases)
{
    struct Case { unsigned count, cursor, usable; };
    const Case cases_[] = { { 5, 2, 0x0D }, { 5, 1, 0x0D }, { 7, 0, 0x55 }, { 4, 3, 0x07 }, { 6, 4, 0x2F } };
    for (const Variant &v : Variants())
    {
        int miss = 0, tolWrong = 0;
        for (const Case &c : cases_)
        {
            const Screen1x scr = Make(320, 240, PagerBg, Pager(c.count, c.cursor, c.usable), v);
            const RidePagerState st = PagerState(c.count, c.cursor);
            const RidePagerReading tol = RidePagerRead(st, scr.src, true);
            const RidePagerReading old = RidePagerRead(st, scr.src, false);
            CHECK(tol.valid);
            CHECK(tol.usable == c.usable);
            tolWrong += !(tol.valid && tol.usable == c.usable);
            CHECK(tol.known == (((1u << c.count) - 1) & ~(1u << c.cursor)));
            const bool oldRight = old.valid && old.usable == c.usable;
            miss += !oldRight;
            if (v.n == 1 && !v.filter && !v.rgb565 && v.gain == 1.f) CHECK(oldRight);   // the exact check at 1x
            cases++;
        }
        oldMisses += miss;
        std::printf("  pager    %-34s exact: %d of 5 lists wrong | tolerant: %d of 5 wrong\n", v.Name().c_str(), miss, tolWrong);
    }
    // A dialog over the list, or no list: never valid.
    RidePagerState dlg = PagerState(5, 0);
    dlg.dialog = true;
    const Screen1x scr = Make(320, 240, PagerBg, Pager(5, 0, 0x1F), Variants()[0]);
    CHECK(!RidePagerRead(dlg, scr.src, true).valid);
    const Screen1x blank = Make(320, 240, PagerBg, {}, Variants()[0]);
    CHECK(!RidePagerRead(PagerState(5, 0), blank.src, true).valid);
}

static void TestRideLearner()
{
    // The flag is a byte per row at +0x30 (non-zero = usable); everything else is noise that
    // changes between readings. Readings come from rows off the cursor only (known).
    unsigned seed = 12345;
    const auto rnd = [&seed]() { seed = seed * 1103515245u + 12345u; return (u8)(seed >> 16); };
    RideUsableLearner learner;
    learner.Reset();
    const unsigned masks[] = { 0x0D, 0x1B, 0x16, 0x0D };
    for (unsigned i = 0; i < 4; i++)
    {
        RidePagerState st = PagerState(5, i % 5);
        st.rawValid = true;
        for (u32 o = 0; o < RidePagerState::RawBytes; o++) st.raw[o] = rnd();
        for (unsigned r = 0; r < 5; r++) st.raw[0x30 + r] = ((masks[i] >> r) & 1) ? (u8)(1 + rnd() % 3) : 0;
        st.raw[0x4C] = (u8)st.cursor;
        const unsigned known = 0x1F & ~(1u << st.cursor);
        CHECK(!learner.Learned() || i >= 3);   // not before the third mixed reading
        learner.Observe(st, masks[i] & known, known);
    }
    CHECK(learner.Learned());
    // A later reading that disagrees with the learned layout drops it (back to the pixels).
    {
        RidePagerState bad = PagerState(5, 0);
        bad.rawValid = true;
        for (unsigned r = 0; r < 5; r++) bad.raw[0x30 + r] = 1;   // memory: all usable
        RideUsableLearner copy = learner;
        copy.Observe(bad, 0x02, 0x1E);                              // pixels: row 1 only
        CHECK(!copy.Learned() && copy.Predict(bad) == 0);
    }
    RidePagerState next = PagerState(5, 0);
    next.rawValid = true;
    for (u32 o = 0; o < RidePagerState::RawBytes; o++) next.raw[o] = rnd();
    for (unsigned r = 0; r < 5; r++) next.raw[0x30 + r] = r == 0 || r == 4 ? 2 : 0;
    CHECK(learner.Predict(next) == 0x11);   // the cursor row too: the game state needs no pixels
    CHECK(learner.Describe().find("list+0x30 byte per row, non-zero") != std::string::npos);

    // All-usable readings alone never learn (nothing tells the layouts apart).
    RideUsableLearner flat;
    for (unsigned i = 0; i < 6; i++)
    {
        RidePagerState st = PagerState(5, 0);
        st.rawValid = true;
        for (unsigned r = 0; r < 5; r++) st.raw[0x30 + r] = 1;
        flat.Observe(st, 0x1E, 0x1E);
    }
    CHECK(!flat.Learned());
    CHECK(flat.Predict(PagerState(5, 0)) == 0);
}

// --- Mega / Z / Ultra Burst ---------------------------------------------------------------------

static const Sample BattleBg = { 30, 50, 80 };

static std::vector<Rect> MegaButton()
{
    // The white plate, the dark Mega symbol just right of / below each measured point (the
    // points sit on the plate's edge next to the symbol).
    std::vector<Rect> r;
    r.push_back({ 0, 28, 66, 82, { 255, 255, 250 } });
    for (int i = 0; i < 8; i++)
    {
        const auto &p = BattlePowerPoints[0][i];
        r.push_back({ p.x + 1, p.y - 2, p.x + 3, p.y + 2, { 70, 40, 100 } });
    }
    return r;
}

static std::vector<Rect> MegaDecoy()
{
    // A white panel over the first four points only (a message box, a menu): never Mega.
    return { { 0, 30, 50, 55, { 255, 255, 255 } } };
}

static std::vector<Rect> ZButton()
{
    std::vector<Rect> r;
    r.push_back({ 5, 30, 70, 150, { 228, 203, 45 } });             // the gold plate; (5,52) on its edge
    r.push_back({ 47, 38, 47, 46, { 114, 90, 0 } });                // a 1 px dark line through (47,43)
    r.push_back({ 47, 103, 62, 139, { 237, 229, 163 } });           // the cream Z: its points on the edges
    return r;
}

static std::vector<Rect> ZRows(unsigned gold)
{
    std::vector<Rect> r;
    for (int row = 0; row < 4; row++)
    {
        const int y = 41 + 50 * row;   // the bar ends on the sample row (y 53 / 103 / ...)
        const Sample c = (gold >> row) & 1 ? Sample{ 240, 190, 60 } : Sample{ 80, 140, 220 };
        r.push_back({ 200, y, 316, y + 12, c });
    }
    return r;
}

static std::vector<Rect> BurstButton()
{
    std::vector<Rect> r;
    r.push_back({ 8, 16, 96, 116, { 6, 6, 6 } });   // the black diamond (a box here)
    for (int i = 0; i < 6; i++)
    {
        const auto &p = BattleBurstPoints[i];
        r.push_back({ p.x - 4, p.y - 1, p.x + 4, p.y, { 251, 251, 250 } });   // a 2 px outline; the point on its lower edge
    }
    for (int i = 6; i < 12; i++)
    {
        const auto &p = BattleBurstPoints[i];
        r.push_back({ p.x + 1, p.y - 1, p.x + 2, p.y + 1, { 120, 120, 130 } });   // lettering / shading beside the point
    }
    return r;
}

static BattlePowerHint NoHint() { return BattlePowerHint{}; }

static void TestPowerScaled(int &oldMisses, int &cases)
{
    const BattlePowerHint mega = MakePowerHint(6, 660, false, 0, 4);          // Charizard, Charizardite X
    const BattlePowerHint burst = MakePowerHint(800, UltranecroziumZ, false, 0, 4);
    const BattlePowerHint zList = MakePowerHint(26, 0, true, 0x05, 4);        // listed Z-Moves in slots 0 and 2
    for (const Variant &v : Variants())
    {
        const Screen1x m = Make(320, 240, BattleBg, MegaButton(), v);
        const Screen1x z = Make(320, 240, BattleBg, ZButton(), v);
        const Screen1x b = Make(320, 240, BattleBg, BurstButton(), v);
        const Screen1x rows = Make(320, 240, BattleBg, ZRows(0x05), v);
        const Screen1x plain = Make(320, 240, BattleBg, {}, v);
        const Screen1x decoy = Make(320, 240, BattleBg, MegaDecoy(), v);

        // Exact (off): as before.
        const bool oldMega = ReadBattlePower(m.src, NoHint(), false, BattlePower::None, false).power == BattlePower::Mega;
        const bool oldZ = ReadBattlePower(z.src, NoHint(), false, BattlePower::None, false).power == BattlePower::Z;
        const bool oldBurst = ReadBattlePower(b.src, NoHint(), false, BattlePower::None, true).power == BattlePower::Burst;
        const bool oldRows = ReadBattlePower(rows.src, NoHint(), false, BattlePower::None, false).zRows == 0x05;

        // Tolerant, without any game-state hint (the item read failed): still right.
        const bool tMega = ReadBattlePower(m.src, NoHint(), true, BattlePower::None, false).power == BattlePower::Mega;
        const bool tZ = ReadBattlePower(z.src, NoHint(), true, BattlePower::None, false).power == BattlePower::Z;
        const bool tBurst = ReadBattlePower(b.src, NoHint(), true, BattlePower::None, true).power == BattlePower::Burst;
        const bool tRows = ReadBattlePower(rows.src, NoHint(), true, BattlePower::None, false).zRows == 0x05;
        CHECK(tMega && tZ && tBurst && tRows);
        // With the hints.
        CHECK(ReadBattlePower(m.src, mega, true, BattlePower::None, false).power == BattlePower::Mega);
        CHECK(ReadBattlePower(b.src, burst, true, BattlePower::None, true).power == BattlePower::Burst);
        const BattlePowerRead zr = ReadBattlePower(z.src, zList, true, BattlePower::None, false);
        CHECK(zr.power == BattlePower::Z && zr.zRows == 0x05 && zr.zRowsFromState);
        // Z rows from the game's list even where no gold is drawn at all.
        CHECK(ReadBattlePower(plain.src, zList, true, BattlePower::None, false).zRows == 0x05);

        // Never a button that is not there, hint or not.
        for (const Screen1x *s : { &plain, &decoy, &rows })
            for (const BattlePowerHint &h : { NoHint(), mega, burst })
            {
                CHECK(ReadBattlePower(s->src, h, true, BattlePower::None, true).power == BattlePower::None);
                CHECK(ReadBattlePower(s->src, h, false, BattlePower::None, true).power == BattlePower::None);
            }
        CHECK(ReadBattlePower(z.src, mega, true, BattlePower::None, true).power == BattlePower::Z);       // Z is not Mega
        CHECK(ReadBattlePower(m.src, burst, true, BattlePower::None, true).power == BattlePower::Mega);   // nor Burst
        CHECK(ReadBattlePower(b.src, mega, true, BattlePower::None, false).power != BattlePower::Mega);
        // The Burst diamond for a non-Necrozma (no hint, no species): only the clear shape.
        CHECK(ReadBattlePower(plain.src, NoHint(), true, BattlePower::None, false).power == BattlePower::None);

        const int miss = !oldMega + !oldZ + !oldBurst + !oldRows;
        oldMisses += miss;
        cases += 4;
        if (v.n == 1 && !v.filter && !v.rgb565 && v.gain == 1.f) CHECK(miss == 0);
        std::printf("  power    %-34s exact: mega %-4s z %-4s burst %-4s z rows %-4s | tolerant: mega %-4s z %-4s burst %-4s z rows %s\n",
                    v.Name().c_str(), Ok(oldMega), Ok(oldZ), Ok(oldBurst), Ok(oldRows), Ok(tMega), Ok(tZ), Ok(tBurst), Ok(tRows));
    }
}

static void TestPowerHint()
{
    CHECK(IsMegaStone(656) && IsMegaStone(685) && IsMegaStone(752) && IsMegaStone(764) && IsMegaStone(770));
    CHECK(!IsMegaStone(0) && !IsMegaStone(765) && !IsMegaStone(766) && !IsMegaStone(686) && !IsMegaStone(UltranecroziumZ));
    const BattlePowerHint h = MakePowerHint(800, UltranecroziumZ, true, 0xFF, 3);
    CHECK(h.burstReady && !h.megaStone && h.zListed && h.zMask == 0x07);   // only the moves there are
    CHECK(!MakePowerHint(800, 0, true, 0, 4).burstReady);                    // the item read failed: no hint
    CHECK(MakePowerHint(6, 660, false, 0x0F, 4).zMask == 0);                 // not listed: no mask
}

// The captured 1x frames give the same answer tolerant as exact (a PointSamples source: only the
// probe points have pixels, so the windows see nothing more).
static void TestPowerCaptures()
{
    std::vector<SamplePoint> pts;
    for (int k = 0; k < 2; k++) for (int i = 0; i < 8; i++) pts.push_back({ (s16)BattlePowerPoints[k][i].x, (s16)BattlePowerPoints[k][i].y });
    std::vector<Sample> px(16);
    const auto run = [&](bool tolerant, BattlePower prev) {
        Match::PointSamples ps{ pts.data(), px.data(), (u32)pts.size() };
        return ReadBattlePower(Match::FromPoints(ps), NoHint(), tolerant, prev, false).power;
    };
    // mega-en-bottom.png and zm-en-bottom.png's points (battle_menu_test.cpp).
    const Sample megaEn[8] = { {255,255,235},{255,253,251},{249,249,255},{255,255,255},{255,255,255},{255,255,255},{255,255,255},{255,255,255} };
    const Sample zEn[8] = { {234,209,52},{229,204,47},{114,90,0},{221,196,31},{237,229,163},{237,229,163},{237,229,163},{237,229,163} };
    const Sample zShine[8] = { {234,209,52},{240,214,47},{205,181,85},{255,255,107},{255,255,221},{255,255,230},{255,252,176},{243,233,165} };
    const Sample zmMega[8] = { {255,255,90},{252,244,62},{255,255,142},{255,255,115},{255,255,103},{255,255,132},{255,255,56},{255,255,100} };
    for (int i = 0; i < 8; i++) { px[i] = megaEn[i]; px[8 + i] = { 0, 0, 0 }; }
    CHECK(run(false, BattlePower::None) == BattlePower::Mega && run(true, BattlePower::None) == BattlePower::Mega);
    for (int i = 0; i < 8; i++) { px[i] = zmMega[i]; px[8 + i] = zEn[i]; }
    CHECK(run(false, BattlePower::None) == BattlePower::Z && run(true, BattlePower::None) == BattlePower::Z);
    for (int i = 0; i < 8; i++) px[8 + i] = zShine[i];
    CHECK(run(false, BattlePower::Z) == BattlePower::Z && run(true, BattlePower::Z) == BattlePower::Z);
}

// --- SubScreens: windows around the sample points ---------------------------------------------
// The OSD reads a (2r+1)^2 window per point (SubScreens.cpp SampleBottom) and the screen decodes
// from it: the same verdict as reading the whole framebuffer.

static std::vector<Sample> Windows(const Screen1x &scr, const std::vector<SamplePoint> &pts, int r)
{
    std::vector<Sample> out;
    for (const SamplePoint &p : pts)
        for (int dy = -r; dy <= r; dy++)
            for (int dx = -r; dx <= r; dx++)
                out.push_back(Match::At(scr.src, p.x + dx, p.y + dy));
    return out;
}

static std::vector<Rect> Quit()
{
    std::vector<Rect> r;
    r.push_back({ 0, 0, 9, 239, { 255, 169, 144 } });
    r.push_back({ 4, 0, 5, 60, { 78, 64, 32 } });
    r.push_back({ 40, 108, 280, 118, { 51, 167, 255 } });
    r.push_back({ 40, 119, 280, 129, { 113, 187, 253 } });
    r.push_back({ 98, 198, 108, 208, { 255, 144, 93 } });
    r.push_back({ 140, 198, 150, 208, { 255, 236, 227 } });
    r.push_back({ 182, 198, 192, 208, { 255, 238, 230 } });
    return r;
}

static std::vector<Rect> PelagoBackArrow()
{
    // Mohn's menu: the back arrow, its three points on the arrow's edges.
    std::vector<Rect> r;
    const auto &pts = PelagoScreenPoints();
    const Sample c[3] = { { 148, 206, 255 }, { 99, 186, 255 }, { 74, 182, 255 } };
    for (int i = 0; i < 3; i++)
    {
        const SamplePoint p = pts[PelagoBottomSampleCount + i];
        r.push_back({ p.x - 3, p.y, p.x, p.y + 3, c[i] });
    }
    return r;
}

static void TestSubScreenWindows(int &oldMisses)
{
    for (const Variant &v : Variants())
    {
        const Screen1x quit = Make(320, 240, { 241, 241, 224 }, Quit(), v);
        const auto &fp = FestivalPlazaSamplePoints();
        const std::vector<Sample> wq = Windows(quit, fp, Match::MaxWindowRadius);
        const Match::Windows w{ fp.data(), wq.data(), (u32)fp.size(), Match::MaxWindowRadius };
        const Match::Source ws = Match::FromWindows(w);
        CHECK(DecodeFestivalPlazaAt(ws, true) == DecodeFestivalPlazaAt(quit.src, true));
        CHECK(DecodeFestivalPlazaAt(ws, true) == FestivalView::Quit);
        CHECK(DecodeFestivalPlazaAt(ws, false) == DecodeFestivalPlazaAt(quit.src, false));   // radius 0 reads the same

        const Screen1x menu = Make(320, 240, { 247, 231, 198 }, PelagoBackArrow(), v);
        const auto &pp = PelagoScreenPoints();
        const std::vector<Sample> wm = Windows(menu, pp, Match::MaxWindowRadius);
        const Match::Windows w2{ pp.data(), wm.data(), (u32)pp.size(), Match::MaxWindowRadius };
        const Match::Source ms = Match::FromWindows(w2);
        const bool tMenu = PelagoScreenViewAt(ms, true) == PelagoView::Menu;
        const bool tQuit = DecodeFestivalPlazaAt(ws, true) == FestivalView::Quit;
        CHECK(tMenu);
        const bool oldMenu = PelagoScreenViewAt(ms, false) == PelagoView::Menu;
        const bool oldQuit = DecodeFestivalPlazaAt(ws, false) == FestivalView::Quit;
        oldMisses += !oldMenu + !oldQuit;
        std::printf("  windows  %-34s exact: plaza quit %-4s pelago menu %-4s | tolerant (from windows): plaza quit %-4s pelago menu %s\n",
                    v.Name().c_str(), Ok(oldQuit), Ok(oldMenu), Ok(tQuit), Ok(tMenu));
        const Screen1x blank = Make(320, 240, { 247, 231, 198 }, {}, v);
        const std::vector<Sample> wb = Windows(blank, pp, Match::MaxWindowRadius);
        const Match::Windows w3{ pp.data(), wb.data(), (u32)pp.size(), Match::MaxWindowRadius };
        CHECK(PelagoScreenViewAt(Match::FromWindows(w3), true) == PelagoView::Other);
    }
    // A point outside every window reads nothing.
    const SamplePoint one[1] = { { 10, 10 } };
    const Sample px[9] = {};
    const Match::Windows w{ one, px, 1, 1 };
    Sample s;
    const Match::Source src = Match::FromWindows(w);
    CHECK(src.read(src.ctx, 11, 11, s) && !src.read(src.ctx, 12, 10, s));
}

int main(void)
{
    TestPowerHint();
    TestPowerCaptures();
    TestRideLearner();
    int pagerMisses = 0, pagerCases = 0, powerMisses = 0, powerCases = 0, windowMisses = 0;
    TestRidePagerScaled(pagerMisses, pagerCases);
    TestPowerScaled(powerMisses, powerCases);
    TestSubScreenWindows(windowMisses);
    CHECK(pagerMisses > 0 && powerMisses > 0 && windowMisses > 0);   // the exact checks do miss scaled screens
    const int n = (int)Variants().size();
    std::printf("scaled_checks_test: %d variants. Exact (tolerant_checks = off) got %d of %d Ride Pager lists wrong, missed %d of %d"
                " power checks and %d of %d sub-screen views; tolerant / game state: %s\n",
                n, pagerMisses, pagerCases, powerMisses, powerCases, windowMisses, 2 * n, s_failures ? "see FAIL lines" : "none");
    std::printf("scaled_checks_test: %s (%d failures)\n", s_failures ? "FAILED" : "passed", s_failures);
    return s_failures ? 1 : 0;
}
