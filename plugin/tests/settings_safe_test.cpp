// A setting is saved while the power goes. LoadSettings and SaveSetting are cut from main.cpp and run on an SD
// card of the test's own, which stops after any number of steps (each open, move, removal and each byte written is one). After that the
// game starts again: the player's settings are the ones from before or the new ones, never the defaults and never half of them.
#include <cstdio>
#include <cstdlib>
#include <map>
#include <string>
#include <vector>

#include "Settings.hpp"
#include "LinkGuard.hpp"
#include "SettingsFile.hpp"
#include "SettingsMenu.hpp"

struct PowerOff {};
static std::map<std::string, std::string> s_card;
static long s_steps = -1;               // until the power goes; -1: it stays
static bool s_held = false;             // something else holds the settings file: it can't be removed or replaced
static bool s_unread = false;           // the settings file can't be read for the moment
static bool s_full = false;             // the card takes no more
static const char *const Ini = "/usum-onescreen.ini";
static void Step(void) { if (s_steps == 0) throw PowerOff(); if (s_steps > 0) s_steps--; }

namespace CTRPluginFramework
{
    using u32 = uint32_t;
    class File
    {
        std::string *m_text = nullptr;
        size_t m_at = 0;
    public:
        enum { READ = 1, WRITE = 2, CREATE = 4, APPEND = 8, TRUNCATE = 16, SYNC = 32, SUCCESS = 0 };
        static int Open(File &out, const std::string &path, int mode)
        {
            Step();
            const auto it = s_card.find(path);
            if (it == s_card.end() && !(mode & CREATE)) return -1;
            if (path == Ini && s_unread && (mode & READ)) return -1;
            std::string &text = s_card[path];
            if (mode & TRUNCATE) text.clear();
            out.m_text = &text;
            out.m_at = 0;
            return SUCCESS;
        }
        uint64_t GetSize(void) const { return m_text->size(); }
        int Read(void *to, size_t n) { if (m_at + n > m_text->size()) return -1; m_text->copy((char *)to, n, m_at); m_at += n; return SUCCESS; }
        int Write(const void *from, size_t n)
        {
            if (s_full) return -1;
            for (size_t i = 0; i < n; i++) { Step(); m_text->push_back(((const char *)from)[i]); }
            return SUCCESS;
        }
        int WriteLine(const std::string &line) { const std::string l = line + "\n"; return Write(l.data(), l.size()); }
        void Close(void) { m_text = nullptr; }
        static int Exists(const std::string &path) { return s_card.count(path) ? 1 : 0; }
        static int Remove(const std::string &path) { Step(); if (path == Ini && s_held) return -1; return s_card.erase(path) ? (int)SUCCESS : -1; }
        static int Rename(const std::string &from, const std::string &to)
        {
            Step();
            if (!s_card.count(from) || s_card.count(to)) return -1;
            s_card[to] = s_card[from];
            s_card.erase(from);
            return SUCCESS;
        }
    };
    namespace Utils { template <class... T> std::string Format(const char *f, T...) { return f; } }
}
using namespace CTRPluginFramework;

#include "build/settings_safe_head.inc"
static constexpr const char *SettingsPath = "/usum-onescreen.ini";
static std::string s_loaded;
static void WriteLog(const std::string &, bool) {}
#ifndef TR
#define TR(key, english, note) (english)
#endif
using u64 = uint64_t;
static u64 s_ms = 100000;
static u64 osGetTime(void) { return s_ms; }
static bool s_starsMenu = false, s_setup = false, s_noticeUp = false;
static std::vector<std::string> s_notices;
namespace OneScreen
{
    enum class NoticeKind { Busy, Done, Problem };
    static void ShowNotice(const std::string &text, NoticeKind = NoticeKind::Done, unsigned = 120) { s_notices.push_back(text); }
    static bool StarsMenuShowing(void) { return s_starsMenu; }
    static bool SetupScreenUp(void) { return s_setup; }
    static bool NoticeShowing(void) { return s_noticeUp; }
}
static void RefreshMenuNames(void) {}
#include "build/settings_safe.inc"
static void FileTile(void)
{
    namespace SM = OneScreen::SettingsMenu;
    switch (SM::Quick::File)
    {
#include "build/settings_safe_tile.inc"
    default: break;
    }
}

using namespace OneScreen;
static int s_failures = 0, s_checks = 0;
static std::string s_where;
#define CHECK(c) do { s_checks++; if (!(c)) { if (s_failures < 12) std::printf("FAIL %d: %s (%s)\n", __LINE__, #c, s_where.c_str()); s_failures++; } } while (0)

static Settings Start(void)
{
    s_steps = -1;
    s_settingsInUse = false;
    LoadSettings();
    std::vector<std::string> warnings;
    const Settings s = ParseSettings(s_loaded, warnings);
    CHECK(warnings.empty());
    return s;
}
// A player's card: everything they have chosen, and a comment of their own.
static std::map<std::string, std::string> Card(void)
{
    s_card.clear();
    s_steps = -1;
    LoadSettings();
    std::string text;
    CHECK(SaveSetting("display", "setup_shown", "on", text) && SaveSetting("display", "ultra_space", "moon", text));
    CHECK(SaveSetting("display", "language", "de", text) && SaveSetting("speed", "instant_text", "on", text));
    s_card[Ini] = "; mine\n" + s_card[Ini];
    return s_card;
}
static bool Theirs(const Settings &s) { return s.setupShown && std::string(s.language) == "de" && s.ultraSpace == 2; }

int main()
{
    const std::map<std::string, std::string> card = Card();
    CHECK(Theirs(Start()));
    for (int held = 0; held < 2; held++)
    {
        // The power goes at every step of one save, then again at every hundredth step of the start after it.
        int before = 0, after = 0;
        long steps = 0;
        for (bool whole = false; !whole; steps++)
        {
            s_card = card;
            s_held = held != 0;
            s_steps = steps;
            s_where = std::string(held ? "held, " : "") + "power off after step " + std::to_string(steps);
            std::string text;
            try { SaveSetting("speed", "instant_text", "off", text); whole = true; } catch (const PowerOff &) {}
            const std::map<std::string, std::string> left = s_card;
            s_held = false;
            const Settings s = Start();
            CHECK(Theirs(s) && s_loaded.compare(0, 7, "; mine\n") == 0);
            (s.instantText ? before : after)++;
            CHECK(!whole || !s.instantText);
            CHECK(Start().instantText == s.instantText);            // and it stays that way
            CHECK(SaveSetting("speed", "instant_text", "on", text) && Start().instantText && Theirs(Start()));
            if (steps % 100 == 0)
                for (long again = 0; again < 400; again += 7)
                {
                    s_card = left;
                    s_steps = again;
                    s_settingsInUse = false;
                    try { LoadSettings(); } catch (const PowerOff &) {}
                    CHECK(Theirs(Start()));
                }
        }
        CHECK(before > 0 && after > 0);
    }

    // Saved again and again: one text, one mark, nothing beside it.
    s_where = "again and again";
    s_card = card;
    std::string text;
    for (int i = 0; i < 6; i++) CHECK(SaveSetting("speed", "instant_text", i % 2 ? "on" : "off", text));
    CHECK(s_card.size() == card.size() && s_card[Ini].size() == card.at(Ini).size());

    // The card is full: the old settings stay.
    s_where = "full";
    s_card = card;
    s_full = true;
    CHECK(!SaveSetting("speed", "instant_text", "off", text));
    s_full = false;
    CHECK(Theirs(Start()) && s_card[Ini] == card.at(Ini));

    // It can't be read for the moment: nothing is written over it.
    s_where = "can't be read";
    s_card = card;
    s_unread = true;
    LoadSettings();
    CHECK(!SaveSetting("speed", "instant_text", "off", text));
    s_unread = false;
    CHECK(s_card[Ini] == card.at(Ini));

    // Left empty by an older build: a fresh file.
    s_where = "empty";
    s_card = { { Ini, "" } };
    Start();
    CHECK(s_card[Ini].size() > 1000);

    // What the player reads. A setting that couldn't be written is said once, however often it is changed; written ones say nothing.
    static const char *const unsaved = "Couldn't save your settings. Is the storage full?";
    using Notices = std::vector<std::string>;
    const auto frames = [](int n) { for (int i = 0; i < n; i++) { s_ms += 17; UnsavedNotice(); } };
    s_where = "notices";
    s_card = card;
    s_unsaved = false;          // the checks above left it set
    frames(100);
    for (int i = 0; i < 6; i++) { CHECK(SaveSetting("speed", "instant_text", i % 2 ? "on" : "off", text)); frames(5); }
    CHECK(s_notices.empty());
    for (int fault = 0; fault < 2; fault++)
    {
        s_where = fault ? "notices, can't be read" : "notices, full";
        (fault ? s_unread : s_full) = true;
        s_notices.clear(); s_ms += 60000;
        for (int i = 0; i < 40; i++) { CHECK(!SaveSetting("speed", "instant_text", i % 2 ? "on" : "off", text)); frames(20); }
        CHECK(s_notices == Notices{ unsaved });
        s_ms += 60000; frames(100);
        CHECK(s_notices.size() == 1);                                       // nothing by itself later
        CHECK(!SaveSetting("speed", "instant_text", "off", text)); frames(100);
        CHECK(s_notices == (Notices{ unsaved, unsaved }));                  // changed again a minute later
        // Under the Stars menu, the setup or "Saving..." nobody would see it: after them.
        for (bool *over : { &s_starsMenu, &s_setup, &s_noticeUp })
        {
            s_notices.clear(); s_ms += 60000;
            *over = true;
            for (int i = 0; i < 3; i++) { CHECK(!SaveSetting("speed", "instant_text", "off", text)); frames(300); }
            CHECK(s_notices.empty());
            *over = false; frames(300);
            CHECK(s_notices == Notices{ unsaved });
        }
        s_full = s_unread = false;
        s_notices.clear(); s_ms += 60000;
        CHECK(SaveSetting("speed", "instant_text", "on", text)); frames(100);
        CHECK(s_notices.empty());
    }
    // The Quick tab's tile: "read again" only when the settings in use are the file's.
    s_where = "read again";
    s_notices.clear(); FileTile();
    CHECK(s_notices == Notices{ "Settings read again" });
    s_notices.clear(); s_unread = true; FileTile(); s_unread = false;
    CHECK(s_notices == Notices{ "Couldn't read the settings" });
    s_notices.clear(); FileTile();                                          // unread once only
    CHECK(s_notices == Notices{ "Settings read again" });
    s_notices.clear(); s_card.clear(); FileTile();                          // no file: a new one
    CHECK(s_notices == Notices{ "Settings read again" } && s_card[Ini].size() > 1000);
    s_notices.clear(); s_card.clear(); s_full = true; FileTile(); s_full = false;
    CHECK(s_notices == Notices{ "Couldn't read the settings" });

    // Read again while the file can't be read: nothing the player has goes away. The defaults only at a start.
    s_where = "kept";
    s_card = card;
    CHECK(Theirs(Start()));
    const std::string mine = s_loaded;
    for (int i = 0; i < 3; i++)
    {
        s_loaded = "in use";
        s_unread = true; FileTile();
        CHECK(s_loaded == "in use" && !LoadSettings() && s_loaded == "in use" && s_card[Ini] == card.at(Ini));
        s_unread = false; FileTile();                                       // and read once it can be
        CHECK(s_loaded == mine);
    }
    s_unread = true; s_settingsInUse = false; s_loaded = "x";
    CHECK(!LoadSettings() && s_loaded.empty());                             // a start: the defaults, as before
    s_loaded = "changed since";
    CHECK(!LoadSettings() && s_loaded == "changed since");                  // and what is changed after that stays too
    s_unread = false;
    CHECK(LoadSettings() && s_loaded == mine);

    std::printf("settings_safe_test: %d checks, %d failed\n", s_checks, s_failures);
    return s_failures ? 1 : 0;
}
