// The task that loads the look's pictures can't be made, or can't start: the plain look at once, and one line in the log.
// The lines are cut out of UI/Assets.cpp (cut.py).
#include <atomic>
#include <cstdint>
#include <cstdio>
#include <new>
#include <string>
#include <vector>

static int s_failures = 0, s_checks = 0;
#define CHECK(c) do { s_checks++; if (!(c)) { s_failures++; std::printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #c); } } while (0)

enum class AssetsState : int { NotStarted, Loading, Ready, Failed };
static std::atomic<int> s_state((int)AssetsState::NotStarted);
static AssetsState AssetsStatus(void) { return (AssetsState)s_state.load(); }
static int s_start = 0, s_starts = 0;       // what Start answers: 0 it runs
struct Task
{
    Task(void (*)(void *), void *, int) {}
    int Start(void) { s_starts++; return s_start; }
};
static void LoadTask(void *) {}
static Task *s_task = nullptr;
static bool s_taskStartFailed = false, s_logged = false;
static std::vector<std::string> s_taskLog;
static void UpdateResidentFont(const std::string &, std::vector<std::string> &) {}
static std::string AssetsSummary(void) { return "assets: ready"; }
#include "build/assets_start.inc"

int main()
{
    for (const int start : { 0, -1, (int)0xD8600402 })
    {
        s_state = (int)AssetsState::NotStarted;
        s_task = nullptr; s_start = start; s_starts = 0;
        s_taskStartFailed = s_logged = false;
        std::vector<std::string> log;
        AssetsUpdate("Nowhere", log);
        CHECK(log.empty() && s_starts == 0);
        for (int i = 0; i < 200; i++) AssetsUpdate("FieldRo", log);
        CHECK(s_starts == 1);               // tried once, not again and again
        CHECK(AssetsStatus() == (start == 0 ? AssetsState::Loading : AssetsState::Failed));
        CHECK(log.size() == (start == 0 ? 1u : 2u));
        if (start != 0) CHECK(log.back() == "assets: load task could not start, fallback look");
        else
        {
            s_state = (int)AssetsState::Ready;      // as the task leaves it
            for (int i = 0; i < 5; i++) AssetsUpdate("FieldRo", log);
            CHECK(log.size() == 2 && log.back() == "assets: ready");
        }
        delete s_task;
    }
    std::printf("assets_start_test: %d checks, %d failed\n", s_checks, s_failures);
    return s_failures != 0;
}
