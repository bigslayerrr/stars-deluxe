// Host test for the menu texts: the shipped Lang.cpp, reading this repo's own
// lang/ files through the stand-in for libctrpf's File (stubs/).
//   P3     switching languages back and forth keeps one table per language, and old texts stay readable
//   TEXTS  every key of en.json is in es, pt-BR, de and it; the labels that were squeezed fit
#include "Lang.hpp"
#include "UI/Design.hpp"
#include "UI/Theme.hpp"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#ifdef __APPLE__
#include <malloc/malloc.h>
#define malloc_usable_size malloc_size
#else
#include <malloc.h>
#endif
#include <new>
#include <string>
#include <vector>

using namespace OneScreen;
namespace Dz = OneScreen::UI::Design;

static int s_checks = 0, s_fail = 0;
#define CHECK(c) do { s_checks++; if (!(c)) { s_fail++; std::printf("FAIL %s:%d: %s [%s]\n", __FILE__, __LINE__, #c, s_what.c_str()); } } while (0)
static std::string s_what;

static long s_live = 0;   // bytes handed out and not given back
void *operator new(std::size_t n) { void *p = std::malloc(n); if (p == nullptr) std::abort(); s_live += (long)malloc_usable_size(p); return p; }
void *operator new(std::size_t n, const std::nothrow_t &) noexcept { return operator new(n); }
void operator delete(void *p) noexcept { if (p != nullptr) s_live -= (long)malloc_usable_size(p); std::free(p); }
void operator delete(void *p, std::size_t) noexcept { operator delete(p); }

static void Use(const char *code) { Lang::SetOverride(code); Lang::Update(); }
// English texts reworded after they were translated, which the other languages would leave out (showing the English)
// until they are translated anew: none now, every translation matches the English again.
static bool Stale(const std::string &) { return false; }

// New English texts that wait for their translations: English shows until then. Take a key out once it is translated.
static bool Waiting(const std::string &k) { return k == "online.flow.no_guests"; }

static void P3(void)
{
    static const char *const all[] = { "es", "de", "it", "pt-BR", "fr", "en" };
    std::vector<const char *> first;
    for (const char *l : all) { Use(l); first.push_back(Lang::Get("settings.yes", "Yes")); }
    const std::vector<std::string> said(first.begin(), first.end());
    const long once = s_live;
    for (int round = 0; round < 20; round++)
        for (size_t i = 0; i < 6; i++)
        {
            Use(all[i]);
            s_what = all[i];
            CHECK(Lang::Code() == all[i]);
            CHECK(said[i] == Lang::Get("settings.yes", "Yes"));
        }
    s_what = "bytes kept after 120 more switches: " + std::to_string(s_live - once);
    std::printf("  one table per language: %ld KB, 120 more switches: +%ld KB\n", once / 1024, (s_live - once) / 1024);
    CHECK(s_live - once < 4096);
    for (size_t i = 0; i < 6; i++) { s_what = all[i]; CHECK(said[i] == first[i]); }   // what a screen still holds
}

static void Texts(void)
{
    // en.json's keys, read by the same reader: every one has an answer of its own.
    FILE *f = std::fopen("../lang/en.json", "rb");
    std::string json;
    for (int ch; f != nullptr && (ch = std::fgetc(f)) != EOF;) json += (char)ch;
    if (f != nullptr) std::fclose(f);
    std::vector<std::string> keys;
    for (size_t at = json.find("\n  \""); at != std::string::npos; at = json.find("\n  \"", at + 1))
        keys.push_back(json.substr(at + 4, json.find('"', at + 4) - at - 4));
    s_what = "keys";
    CHECK(keys.size() > 600);
    static const char *const none = "\x01";
    for (const char *l : { "es", "pt-BR", "de", "it" })
    {
        Use(l);
        for (const std::string &k : keys) { s_what = std::string(l) + " " + k; CHECK(Stale(k) || Waiting(k) || std::strcmp(Lang::Get(k.c_str(), none), none) != 0); }
        // The Stars menu card's strip label: 140 px at 19 / 1 (CardStrip; InfoRow widens by itself). 8 % more is squeezed unseen.
        Dz::Style crumb = Dz::Label(19.f, 1.f);
        for (const char *k : { "settings.default", "settings.kept_in" })
        {
            const std::string t = Lang::Get(k, "");
            s_what = std::string(l) + " " + k + " " + t + ": " + std::to_string(Dz::TextWidth(t, crumb));
            CHECK(Dz::TextWidth(t, crumb) <= 140.f * 1.08f);
        }
        // The trade bar's label with the longest name the game takes (12 letters): 310 px at 22 / 1.5.
        std::string t = UI::Theme::Upper(Lang::Fill(Lang::Get("online.tsend.sending", ""), { { "name", "Crabominable" } }));
        s_what = std::string(l) + " " + t + ": " + std::to_string(Dz::TextWidth(t, Dz::Label(22.f, 1.5f)));
        CHECK(Dz::TextWidth(t, Dz::Label(22.f, 1.5f)) <= 310.f * 1.08f);
    }
    // Words a new player can't know or that are wrong: Screen Shape is there on a PC with a wide
    // screen too, and "(panel)" is no button.
    for (const char *l : { "es", "pt-BR", "de", "it" })
    {
        Use(l);
        const std::string shape = Lang::Get("settings.help.screen_shape", ""), here = Lang::Get("xmenu.not_here", "");
        s_what = std::string(l) + ": " + shape + " / " + here;
        CHECK(shape.find("Android") == std::string::npos);
        CHECK(here.find("(L+R)") != std::string::npos);
        // One name for the Bag, in battle too (pt-BR had BOLSA there).
        CHECK(UI::Theme::Upper(Lang::Get("bag.title", "")) == Lang::Get("battle.cmd.bag", "x"));
    }
    // The look before Alola Edge: Classic, the word the Battle Layout has. The style's help card names it too.
    for (const char *l : { "es", "pt-BR", "de", "it" })
    {
        if (Stale("settings.screens.style")) break;
        Use(l);
        const std::string name = Lang::Get("settings.value.current", ""), help = Lang::Get("settings.screens.style", "");
        s_what = std::string(l) + " " + name + ": " + help;
        CHECK(name == Lang::Get("settings.value.classic", "") && help.find(". " + name + " ") != std::string::npos);
    }
}

int main(int argc, char **argv)
{
    bool p3 = argc < 2, texts = argc < 2;
    for (int i = 1; i < argc; i++) { p3 |= !std::strcmp(argv[i], "P3"); texts |= !std::strcmp(argv[i], "TEXTS"); }
    int bad = 0;
    if (p3) { P3(); std::printf("lang_table_test P3: %d checks, %d failed\n", s_checks, s_fail); bad += s_fail; }
    s_checks = s_fail = 0;
    if (texts) { Texts(); std::printf("lang_table_test TEXTS: %d checks, %d failed\n", s_checks, s_fail); bad += s_fail; }
    return bad != 0 ? 1 : 0;
}
