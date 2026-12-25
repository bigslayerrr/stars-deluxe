// "Stop skipping" on the cover over a skipped cut-scene, by tap. Screens/SkipHint.cpp runs whole.
#include <cstring>

#include "taps_host.hpp"

#include "CutsceneSkip.hpp"
#include "Screens/Dialogue.hpp"

#include "../Sources/Screens/SkipHint.cpp"

static bool s_skips = false;
static int s_style = 0;                         // the cover: 0 Edge's stripes, 1 Honeycomb's cells
namespace OneScreen
{
    CutsceneSkipView CutsceneSkipHint(void) { CutsceneSkipView v; v.show = s_skips; v.style = s_style; v.engaged = v.skipping = s_skips; v.stopAgeMs = ~0u; v.lines = 12; v.scenes = 1; return v; }
    bool CutsceneSkipCoverWanted(void) { return s_skips; }
    bool ShopUp(void) { return false; }
    bool NoticeShowing(void) { return false; }
    bool XMenuShownNow(void) { return false; }
}
using namespace OneScreen;

static int s_stops = 0;
static void Frame(void) { s_stubMs += 17; s_stops += SkipStopTapped(); SkipHintOnScreen(CTRPluginFramework::Screen()); }
static void Play(int n) { for (int i = 0; i < n; i++) Frame(); }
static bool Chip(void) { for (const TapSheet &half : s_tapSheet) for (const auto &h : half.hints) if (h.button == Btn::B) { To(h.r); return true; } return false; }

// The cover's halves as the host gets them: the one list each that was recorded for its layer.
static const UI::Record::Slot *CoverSlot(int i)
{
    const UI::Rect &a = s_cover[i].Area();
    const UI::Record::Slot *found = nullptr;
    int n = 0;
    for (const UI::Record::Slot &s : UI::Record::BlockForTest().slot)
        if (s.used > 0 && s.x == a.x && s.y == a.y && s.w == a.w && s.h == a.h) { found = &s; n++; }
    return n == 1 ? found : nullptr;
}
// Every filled path in a list: its points (screen px) and its alpha.
template <class F> static void Paths(const UI::Record::Slot &s, F f)
{
    for (uint32_t at = 0; at + 4 <= s.used;)
    {
        const uint32_t size = (uint32_t)s.data[at + 1] * 4;
        if (size < 4 || at + size > s.used) break;
        if (s.data[at] == UI::Record::OpPath)
        {
            int16_t n; uint32_t c;
            std::memcpy(&n, s.data + at + 2, 2); std::memcpy(&c, s.data + at + 4, 4);
            float xy[2 * 250] = {};
            for (int i = 0; i < n && i < 250; i++)
            {
                int16_t x, y;
                std::memcpy(&x, s.data + at + 8 + 4 * i, 2); std::memcpy(&y, s.data + at + 10 + 4 * i, 2);
                xy[2 * i] = x / 8.f; xy[2 * i + 1] = y / 8.f;
            }
            f(xy, std::min<int>(n, 250), (u8)(c >> 24));
        }
        at += size;
    }
}
// (x, y) inside the list's area and under one of its solid fills.
static bool Solid(const UI::Record::Slot &s, float x, float y)
{
    if (y < s.y || y > s.y + s.h) return false;
    bool in = false;
    Paths(s, [&](const float *xy, int n, u8 a) {
        if (a != 255 || in) return;
        bool odd = false;
        for (int i = 0, j = n - 1; i < n; j = i++)
        {
            const float xi = xy[2 * i], yi = xy[2 * i + 1], xj = xy[2 * j], yj = xy[2 * j + 1];
            if ((yi > y) != (yj > y) && x < xi + (xj - xi) * (y - yi) / (yj - yi)) odd = !odd;
        }
        in = odd;
    });
    return in;
}

int main()
{
    // The hint's look follows the UI Style (Honeycomb's own, else Edge's); a typed "skip tune style" overrides it.
    CHECK(CutsceneSkipLook(true, -1) == 1 && CutsceneSkipLook(false, -1) == 0);
    CHECK(CutsceneSkipLook(true, 0) == 0 && CutsceneSkipLook(false, 1) == 1);
    UI::Record::Init();
    HostFlags(Touching);
    s_stubBusy = false;
    s_stubMs = 100000;
    for (int motion = 0; motion < 3; motion++)
        for (int look = 0; look < 3; look++)
        {
            Look(look, motion);
            s_skips = false; Play(120);
            CHECK(!Chip() && s_hiddenBy == 0);
            s_skips = true; Play(120);
            CHECK(Chip() && s_hiddenBy == 1u << 25);
            s_stops = 0;
            s_finger = true; Play(40); s_finger = false; Play(30);
            CHECK(s_stops == 1 && s_pressed.empty());       // the game gets no B
            s_fx = 200.f; s_fy = 60.f; s_finger = true; Play(3); s_finger = false; Play(30);
            CHECK(s_stops == 1);
            HostFlags(UI::Record::HostDraws | UI::Record::HostSlices); Chip(); s_finger = true; Play(3); s_finger = false; Play(3);
            CHECK(s_stops == 1 && s_hiddenBy == 0); HostFlags(Touching);
            s_skips = false; Play(120);
            CHECK(!Chip() && s_hiddenBy == 0);
        }
    // The cover reaches both sides of the picture, whatever its shape, before and after its way in; nothing of
    // the game shows between its bands.
    s_where = "sides";
    for (const float aspect : { 5.f / 3.f, 16.f / 10.f, 16.f / 9.f, 2.f, 21.f / 9.f })
    {
        UI::Design::SetPictureAspect(aspect);
        const float left = UI::Design::Sx(UI::Design::PictureLeft()), right = UI::Design::Sx(UI::Design::PictureRight());
        CHECK(CoverLeft() < left && CoverRight() > right);
        for (int h = 0; h < 2; h++)
        {
            const float y0 = (float)CoverHalf[h].y, y1 = (float)CoverHalf[h].Bottom();
            const Poly all = CoveredBand(Wipe{ -1e4f, 1e4f, 1.f }, y0, y1);
            float lo = 1e9f, hi = -1e9f;
            for (int i = 0; i < all.n; i++) { lo = std::min(lo, all.xy[2 * i]); hi = std::max(hi, all.xy[2 * i]); }
            CHECK(all.n == 4 && lo < left && hi > right);
        }
        for (const Leave leave : { Leave::Wipe, Leave::Back })
        {
            CHECK(CoveredBand(WipeAt(0.f, true, leave, false), 0, 240).n == 0);        // in: nothing yet
            CHECK(CoveredBand(WipeAt(1.f, false, leave, false), 0, 240).n == 0);       // out: all of it gone
            for (const Wipe &w : { WipeAt(1.f, true, leave, false), WipeAt(0.f, false, leave, false) })
            {
                const Poly p = CoveredBand(w, 0, 240);
                float lo[2] = { 1e9f, 1e9f }, hi[2] = { -1e9f, -1e9f };                // at the top, at the bottom
                for (int i = 0; i < p.n; i++) { const int b = p.xy[2 * i + 1] > 120; lo[b] = std::min(lo[b], p.xy[2 * i]); hi[b] = std::max(hi[b], p.xy[2 * i]); }
                CHECK(p.n == 4 && lo[0] < left && lo[1] < left && hi[0] > right && hi[1] > right);
            }
        }
        for (int look = 0; look < 3; look++)
        {
            Look(look, 0);
            s_style = look == 2;
            HostFlags(Touching);
            s_skips = true; Play(120);
            CHECK(Chip());
            CHECK(UI::Record::Status().find("OVERFLOW") == std::string::npos);
            s_skips = false; Play(120);
        }
    }
    s_style = 0;
    UI::Design::SetPictureAspect(16.f / 9.f);
    // Where the halves meet. Fully up, the upper half's solid fills run on to row 121 under the lower half: where they only
    // touched at 120, the host's smooth edges let a thin line of the game through. Fading, each half keeps to its own rows,
    // so no row is drawn twice and looks darker.
    for (const float aspect : { 5.f / 3.f, 16.f / 10.f, 16.f / 9.f, 2.f, 21.f / 9.f })
    {
        UI::Design::SetPictureAspect(aspect);
        const float left = UI::Design::Sx(UI::Design::PictureLeft()), right = UI::Design::Sx(UI::Design::PictureRight());
        for (int look = 0; look < 3; look++)
            for (int motion = 0; motion < 2; motion++)
            {
                Look(look, motion);
                s_style = look == 2;
                s_where = "seam up, aspect " + std::to_string(aspect) + ", " + s_where;
                HostFlags(Touching);
                s_skips = false; Play(120);
                s_skips = true; Play(120);
                CHECK(s_anim.state == Cover::Up);
                const UI::Record::Slot *top = CoverSlot(0), *low = CoverSlot(1);
                CHECK(top != nullptr && low != nullptr);
                if (top != nullptr && low != nullptr)
                {
                    bool topOk = true, lowOk = true;
                    for (float x = left; x <= right; x += 0.25f)
                    {
                        for (const float y : { 119.5f, 120.125f, 120.5f, 120.875f }) topOk = topOk && Solid(*top, x, y);
                        for (const float y : { 120.125f, 120.5f, 121.5f }) lowOk = lowOk && Solid(*low, x, y);
                    }
                    CHECK(top->y + top->h >= 121);
                    CHECK(topOk);
                    CHECK(lowOk);
                }
                // Reduced motion fades it in and out.
                if (motion == 0) { s_skips = false; Play(120); continue; }
                s_where = "seam fading, aspect " + std::to_string(aspect) + ", look " + std::to_string(look);
                s_skips = false; Play(120);
                int fading = 0;
                for (int f = 0; f < 80; f++)
                {
                    s_skips = f < 40;
                    Frame();
                    if (!s_anim.fade || (s_anim.state != Cover::In && s_anim.state != Cover::Out)) continue;
                    // The cover's alpha as the code has it: at 1 (a fade out's first frame) it is drawn solid, as up.
                    const bool in = s_anim.state == Cover::In;
                    const float p = Prog(osGetTime(), s_anim.start, in ? InMs() : OutMs());
                    if ((in ? InOutCubic(p) : 1 - InOutCubic(p)) >= 1.f) continue;
                    const UI::Record::Slot *t = CoverSlot(0), *l = CoverSlot(1);
                    if (t == nullptr || l == nullptr) continue;
                    float bottom = -1e9f, topRow = 1e9f;
                    int paths = 0, opaque = 0;
                    Paths(*t, [&](const float *xy, int n, u8 a) { paths++; opaque += (a == 255); for (int i = 0; i < n; i++) bottom = std::max(bottom, xy[2 * i + 1]); });
                    Paths(*l, [&](const float *xy, int n, u8 a) { paths++; opaque += (a == 255); for (int i = 0; i < n; i++) topRow = std::min(topRow, xy[2 * i + 1]); });
                    if (paths == 0) continue;
                    fading++;
                    CHECK(opaque == 0);
                    CHECK(bottom <= 120.f && topRow >= 120.f);
                }
                CHECK(fading >= 6);
                s_skips = false; Play(120);
            }
    }
    s_style = 0;
    UI::Design::SetPictureAspect(16.f / 9.f);
    // Words: the player's font in Edge and Honeycomb, the labels as before in Current and on an older host.
    s_where = "words";
    HostFlags(Touching);
    Look(0, 0); CHECK(!HdWords());
    Look(1, 0); CHECK(HdWords());
    Look(2, 0); CHECK(HdWords());
    HostFlags(UI::Record::HostDraws); CHECK(!HdWords());
    std::printf("skip_cover_taps_test: %d checks, %d failed\n", s_checks, s_failures);
    return s_failures != 0;
}
