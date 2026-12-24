// The notice when photo mode doesn't start is plain words in the player's language; the reason goes to the log.
// The lines run as they ship (cut.py). (The quick save's notices are another branch's.)
#include "Lang.hpp"

#include <cstdio>
#include <string>
#include <vector>

using namespace OneScreen;

enum class NoticeKind { Done, Problem, Busy };
static std::string s_notice;
static void ShowNotice(const std::string &text, NoticeKind, int = 0) { s_notice = text; }

#include "build/refusal_notice_photo_log.inc"
// The two refusals of photo mode: before the pause, and after it (`primed`, `acquired`, or the world moved on).
struct PhotoSafety { const char *why; };
static const char *PhotoRefusal(const PhotoSafety &s) { return s.why; }
static void InputCaptureBegin(unsigned, bool, bool) {}
namespace OSD { static bool LightweightMode; }
namespace Process { static void Play(void) {} }
static const unsigned CaptureStickBits = 1, CaptureTouchBit = 2;
static bool Photo(const char *why, bool primed, int acquired, const PhotoSafety &pausedSafety)
{
    bool s_requested = true;
    const unsigned capture = 0;
    const bool lightweight = false;
    s_notice.clear();
#include "build/refusal_notice_photo.inc"
    (void)s_requested;
    return false;           // not refused: photo mode starts
}

int main()
{
    int checks = 0, failed = 0;
    for (const char *l : { "en", "de", "es", "it", "pt-BR", "fr" })
    {
        Lang::SetOverride(l);
        Lang::Update();
        std::vector<std::string> shown;
        // Photo mode: each refusal once in the log, with its reason (PhotoRefusal's words, or the two after the pause).
        const struct { const char *why; bool primed; int acquired; const char *after, *logged; } photo[] = {
            { "a plugin action is running", true, 0, "", "a plugin action is running" }, { "", false, 0, "", "the buttons were not read" },
            { "", true, -1, "", "no picture from the game" }, { "", true, 0, "saving in progress", "saving in progress" } };
        for (const auto &p : photo)
        {
            const bool refused = Photo(p.why, p.primed, p.acquired, PhotoSafety{ p.after });
            const std::string line = PhotoModeTakeLog();
            shown.push_back(s_notice);
            checks++;
            if (!refused || line != std::string("photo: refused (") + p.logged + ")" || !PhotoModeTakeLog().empty()) { failed++; std::printf("FAIL %s: photo log, %s\n", l, p.logged); }
        }
        checks++;
        if (Photo("", true, 0, PhotoSafety{ "" }) || !PhotoModeTakeLog().empty()) { failed++; std::printf("FAIL %s: photo mode doesn't start\n", l); }
        for (const std::string &t : shown)
        {
            checks++;
            // "refus": refused, and the French refusé of the old line.
            const bool inside = t.find("scene") != std::string::npos || t.find("plugin") != std::string::npos || t.find("refus") != std::string::npos;
            std::printf("%s %s: %s\n", inside || t.empty() ? "FAIL" : "  ok", l, t.c_str());
            if (inside || t.empty()) failed++;
        }
    }
    std::printf("refusal_notice_test: %d checks, %d failed\n", checks, failed);
    return failed ? 1 : 0;
}
