// 60 FPS Field falls back to 30 when the game can't make 60 pictures a second (Includes/Fps60Pace.hpp).
#include "../Includes/Fps60Pace.hpp"
#include <cstdio>

using OneScreen::Fps60Pace;
static int s_checks = 0, s_failed = 0;
static void Check(bool ok, const char *what)
{
    s_checks++;
    if (!ok) { s_failed++; std::printf("FAILED: %s\n", what); }
}

// Runs `seconds` at `rate` pictures a second; the second at which it gave up, or -1.
static int Run(Fps60Pace &p, uint64_t &ms, uint32_t &n, int rate, int seconds, bool hostSlow = false)
{
    const uint64_t start = ms;
    const uint32_t first = n;
    for (int i = 1; i <= rate * seconds; i++)
    {
        ms = start + (uint64_t)i * 1000 / rate;
        n = first + i;
        if (p.TooSlow(ms, n, hostSlow)) return (int)((ms - start) / 1000);
    }
    return -1;
}

int main()
{
    uint64_t ms = 5000; uint32_t n = 100;
    { Fps60Pace p; Check(Run(p, ms, n, 60, 600) == -1, "60 stays"); Check(p.slowRun == 0, "no slow second at 60"); }
    { Fps60Pace p; Check(Run(p, ms, n, 57, 600) == -1, "57 stays"); }
    { Fps60Pace p; const int at = Run(p, ms, n, 50, 60); Check(at >= 23 && at <= 26, "hanging at 50 gives up after four and twenty seconds"); Check(!p.hostWasSlow, "the console is what's slow there"); }
    { Fps60Pace p; const int at = Run(p, ms, n, 60, 60, true); Check(at >= 23 && at <= 26, "60 in the console's time, but the app is too slow"); Check(p.hostWasSlow, "and that's why"); }
    { Fps60Pace p; bool never = true; for (int i = 0; i < 100; i++) { never &= Run(p, ms, n, 60, 4, true) == -1; never &= Run(p, ms, n, 60, 3) == -1; } Check(never, "four slow seconds in seven don't count"); }
    { Fps60Pace p; bool never = true; for (int i = 0; i < 100; i++) { never &= Run(p, ms, n, 60, 4, true) == -1; never &= Run(p, ms, n, 60, 30) == -1; ms += 9000; } Check(never, "a slow start after every door doesn't count"); }
    { Fps60Pace p; int total = 0, at = -1; for (int i = 0; i < 20 && at < 0; i++) { at = Run(p, ms, n, 60, 9, true); if (at < 0) total += 9; ms += 9000; } Check(at >= 0 && total >= 27 && total <= 45, "always slow, with menus in between: it adds up"); }
    { Fps60Pace p; const int at = Run(p, ms, n, 30, 60); Check(at >= 10 && at <= 11, "30 gives up after ten seconds: four to settle, six slow"); Check(p.lastRate >= 29 && p.lastRate <= 31, "the rate it saw"); }
    { Fps60Pace p; bool never = true; for (int i = 0; i < 50; i++) { never &= Run(p, ms, n, 30, 5) == -1; never &= Run(p, ms, n, 60, 3) == -1; } Check(never, "short dips don't count"); }
    { Fps60Pace p; bool never = true; for (int i = 0; i < 50; i++) { never &= Run(p, ms, n, 60, 2) == -1; ms += 8000; } Check(never, "menus and doors in between don't count"); }
    { Fps60Pace p; bool never = Run(p, ms, n, 12, 2) == -1 && Run(p, ms, n, 29, 3) == -1 && Run(p, ms, n, 37, 4) == -1; Check(never && Run(p, ms, n, 60, 120) == -1, "a phone that takes nine seconds to reach 60 keeps it"); }
    { Fps60Pace p; bool never = true; for (int i = 0; i < 50; i++) { never &= Run(p, ms, n, 60, 6) == -1; ms += 5000; never &= Run(p, ms, n, 30, 5) == -1; } Check(never, "slow only after a break"); }
    { Fps60Pace p; Run(p, ms, n, 60, 60); const int at = Run(p, ms, n, 30, 60); Check(at >= 6 && at <= 7, "slow later on: six seconds"); }
    { Fps60Pace p; Run(p, ms, n, 30, 60); p.Reset(); Check(p.slowRun == 0 && !p.started, "reset"); Check(Run(p, ms, n, 60, 60) == -1, "and 60 again"); }
    { Fps60Pace p; ms = 9000; p.TooSlow(ms, n); Check(!p.TooSlow(100, n) && p.from == 100, "the clock going back starts over"); }
    { Fps60Pace p; uint64_t t = 0; uint32_t w = 0xFFFFFFE0u; Check(Run(p, t, w, 60, 20) == -1, "the count wrapping round"); }
    std::printf("fps60_pace_test: %d checks, %d failures\n", s_checks, s_failed);
    return s_failed ? 1 : 0;
}
