// The app adds a line to /usum-cmd.txt while the plugin takes the lines before it. PollCommands is cut from main.cpp and runs on an SD card
// of the test's own; the app's line comes in at every step of it in turn. Every line has to arrive, once and in order.
#include <cstdint>
#include <cstdio>
#include <algorithm>
#include <map>
#include <string>
#include <vector>

using u32 = uint32_t;
using u64 = uint64_t;
static std::map<std::string, std::string> s_card;
static std::vector<std::string> s_ran;
static bool s_noMove = false;           // the card refuses every rename
static int s_appAt = -1;                // the app writes before this step; -1: not again
static void Step(void) { if (s_appAt >= 0 && s_appAt-- == 0) s_card["/usum-cmd.txt"] += "aspect 2.3333\n"; }

struct File
{
    enum { READ = 1, SUCCESS = 0 };
    std::string *text = nullptr;
    static int Open(File &out, const std::string &path, int) { Step(); if (!s_card.count(path)) return -1; out.text = &s_card[path]; return SUCCESS; }
    u64 GetSize(void) const { return text->size(); }
    int Read(void *to, size_t n) { Step(); text->copy((char *)to, n); return SUCCESS; }
    void Close(void) { Step(); }
    static int Exists(const std::string &path) { Step(); return s_card.count(path) ? 1 : 0; }
    static int Remove(const std::string &path) { Step(); return s_card.erase(path) ? (int)SUCCESS : -1; }
    static int Rename(const std::string &from, const std::string &to)
    {
        Step();
        if (s_noMove || !s_card.count(from) || s_card.count(to)) return -1;
        s_card[to] = s_card[from];
        s_card.erase(from);
        return SUCCESS;
    }
};
namespace OneScreen
{
    namespace UI { namespace Record { bool HostWatchesCommandFile(void) { return true; } bool HostCommandFileWaiting(void) { return s_card.count("/usum-cmd.txt") != 0; } } }
    namespace LinkGuard { bool AllowCommandPoll(bool, bool, u32) { return true; } }
    std::string AutoPanelStatus(void) { return ""; }
    std::string PanelStatus(void) { return ""; }
    std::string CursorStatus(void) { return ""; }
    std::string ButtonsStatus(void) { return ""; }
}
static bool LinkLive(void) { return false; }
static u64 svcGetSystemTick(void) { return 0; }
static u32 s_polls = 0, s_logPasses = 0, s_harnessUntil = 0;
static u64 s_pollTicks = 0;
static void WriteLog(const std::string &, bool) {}
static void FlushLog(void) {}
static void RunCommand(const std::string &line) { s_ran.push_back(line); }
#include "build/command_file.inc"

int main(void)
{
    int checks = 0, failed = 0;
    for (int stale = 0; stale < 2; stale++)
        for (int at = 0; at < 12; at++)
        {
            s_card.clear();
            s_ran.clear();
            s_card["/usum-cmd.txt"] = "aspect 2.1111\n";
            if (stale) s_card["/usum-cmd.now.txt"] = "old\n";       // the app was closed while the plugin read
            s_appAt = at;
            for (int i = 0; i < 6; i++) PollCommands();
            while (s_appAt >= 0) Step();                            // it wrote after all of that
            for (int i = 0; i < 6; i++) PollCommands();
            checks++;
            if (s_ran != std::vector<std::string>{ "aspect 2.1111", "aspect 2.3333" }) { failed++; printf("FAIL: the app wrote at step %d, %zu of 2 lines ran\n", at, s_ran.size()); }
        }
    // Where a file can't be moved the commands still come through.
    s_card.clear();
    s_ran.clear();
    s_noMove = true;
    s_card["/usum-cmd.txt"] = "aspect 2.1111\n";
    for (int i = 0; i < 6; i++) PollCommands();
    checks++;
    if (s_ran != std::vector<std::string>{ "aspect 2.1111" }) { failed++; printf("FAIL: no rename, %zu of 1 lines ran\n", s_ran.size()); }
    printf("command_file_test: %d checks, %d failed\n", checks, failed);
    return failed != 0;
}
