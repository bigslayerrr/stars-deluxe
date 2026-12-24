// Host test, in Alola Edge and Honeycomb:
//   AGAIN  the same line a second time is typed again
//   ROTOM  Rotom beside the text box is whole on every shape of picture, and clear of the name
// DrawStyledTalk and DrawRotomBeside are cut out of Dialogue.cpp (cut.py); TalkStyled.cpp is linked.
#include "Screens/TalkStyled.hpp"
#include "Settings.hpp"
#include "UI/Design.hpp"
#include "UI/GameAssets.hpp"
#include "UI/Record.hpp"
#include "UI/Theme.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

static int s_checks = 0, s_fail = 0;
static void Check(bool ok, const std::string &what)
{
    s_checks++;
    if (ok) return;
    if (++s_fail <= 20) std::printf("FAIL %s\n", what.c_str());
}

static uint64_t s_now = 100000;
static float s_rotomX = -1000.f, s_rotomW = 0.f;

namespace OneScreen
{
    using UI::s32; using UI::u8;
    static uint64_t osGetTime(void) { return s_now; }
    struct Lines { std::string line1, line2, name; bool choosing = false; };
    static bool IsRotom(const std::string &name) { return name == "Rotom Dex"; }
    static void SpeakerTag(const std::string &, UI::Color &tag, UI::Color &ink) { tag = UI::Rgb(200, 60, 50); ink = UI::Rgb(255, 255, 255); }
    static const int RotomPixelW = 52, RotomPixelH = 52;
    static int s_rotomStyle = 6;
    static int s_rotomLift = 0;
    static bool s_rotomBlink = false;
    static void DrawRotomPixelArt(UI::Canvas &, s32 x, s32, s32, bool) { s_rotomX = (float)x; s_rotomW = 52.f; }
    static void DrawRotomDexV5(UI::Canvas &, float x, float, float, bool) { s_rotomX = x; s_rotomW = 52.f; }
#include "build/rotom_beside.inc"
#include "build/styled_talk.inc"
}
using namespace OneScreen;

struct Op { int op = 0; float x = 0, w = 0; std::string s; };
static std::vector<Op> Draw(const Lines &l, bool fresh)
{
    using namespace OneScreen::UI;
    std::vector<Op> out;
    Record::Init();
    static std::vector<u8> pixels(400 * 240 * 3, 0);
    static int owner = 0;
    const int slot = Record::Begin(&owner, Rect{ 0, 0, 400, 240 }, 0);
    Canvas canvas(Surface{ pixels.data(), 3, 400 * 3, PixelFormat::BGR8, 400, 240 });
    canvas.SetRecord(slot);
    DrawStyledTalk(&canvas, l, fresh);
    const Record::Slot &rs = Record::BlockForTest().slot[slot];
    const auto fx = [](const u8 *p) { return (float)(int16_t)(p[0] | p[1] << 8) / 8.f; };
    for (u32 at = 0; at + 4 <= rs.used;)
    {
        const u8 *d = rs.data + at;
        const u32 size = (u32)d[1] * 4;
        if (size < 4 || at + size > rs.used) break;
        Op o;
        o.op = d[0];
        if (o.op == Record::OpText || o.op == Record::OpText2 || o.op == Record::OpSlice || o.op == Record::OpImage)
        {
            o.x = fx(d + 4);
            o.w = fx(d + 8);
            if (o.op != Record::OpImage) o.s.assign((const char *)d + (o.op == Record::OpText2 ? 24 : 20), d[3]);
            if (o.op == Record::OpImage) { s_rotomX = o.x; s_rotomW = o.w; }
            out.push_back(o);
        }
        at += size;
    }
    Record::Hide(&owner);
    return out;
}
static size_t Letters(const std::vector<Op> &ops)
{
    size_t n = 0;
    for (const Op &o : ops) if (o.op == UI::Record::OpText || o.op == UI::Record::OpText2) n += o.s.size();
    return n;
}
static bool Arrow(const std::vector<Op> &ops) { for (const Op &o : ops) if (o.s.find("talk_next") != std::string::npos) return true; return false; }
static void Look(bool honey) { Settings s = GetSettings(); s.uiStyle = honey ? UiStyle::Honeycomb : UiStyle::AlolaEdge; s.menuMotion = 0; s.reducedMotion = false; SetSettings(s); }

static void Again(void)
{
    UI::Design::SetPictureAspect(16.f / 9.f);
    for (int honey = 0; honey < 2; honey++)
        for (int two = 0; two < 2; two++)
            for (int away : { 400, 2000, 60000 })
            {
                Look(honey);
                Lines l;
                l.line1 = "Alola! Nice weather we're having, isn't it?";
                if (two) l.line2 = "The ferry leaves at noon.";
                const size_t all = l.line1.size() + l.line2.size();
                for (int time = 0; time < 2; time++)
                {
                    const std::string what = std::string(honey ? "Honeycomb" : "Edge") + (two ? ", two lines" : ", one line") + ", away " + std::to_string(away) + " ms, time "
                                             + std::to_string(time + 1);
                    s_now += (uint64_t)away;
                    const std::vector<Op> first = Draw(l, true);
                    Check(Letters(first) == 0 && !Arrow(first), what + ": it starts with nothing typed, and no arrow");
                    size_t last = 0;
                    bool grows = true, half = false;
                    for (int f = 0; f < 200; f++)
                    {
                        s_now += 16;
                        const std::vector<Op> ops = Draw(l, true);
                        const size_t n = Letters(ops);
                        grows = grows && n >= last;
                        half = half || (n > 0 && n < all);
                        Check(Arrow(ops) == (n == all), what + ": the arrow comes with the last letter");
                        last = n;
                    }
                    Check(grows && half && last == all, what + ": letter by letter, then whole");
                }
            }
}

static void Rotom(void)
{
    static UI::GameAssets assets;
    assets.rotomArt.w = 70; assets.rotomArt.h = 54;
    assets.rotomArt.rgba.assign(70 * 54 * 4, 255);
    UI::PublishGameAssets(&assets);
    const struct { const char *name; float aspect; bool wide; } shapes[] = { { "16:9", 16.f / 9.f, true }, { "21:9", 21.f / 9.f, true }, { "16:10", 1.6f, false }, { "5:3", 0.f, false } };
    for (int honey = 0; honey < 2; honey++)
        for (int style = 5; style <= 7; style++)
        {
            float gap = 0.f, at = 0.f;
            for (const auto &shape : shapes)
            {
                Look(honey);
                s_rotomStyle = style;
                UI::Design::SetPictureAspect(shape.aspect);
                s_now += 5000;
                Lines l;
                l.line1 = "Zzt! Let's go to the next town!";
                l.name = "Rotom Dex";
                Draw(l, true);
                for (int i = 0; i < 30; i++) { s_now += 100; Draw(l, true); }
                s_rotomX = -1000.f;
                const std::vector<Op> ops = Draw(l, true);
                const float side = UI::Design::Sx(UI::Design::PictureLeft());
                float tag = 1000.f;
                for (const Op &o : ops) if (o.s.find("talk_tag") != std::string::npos) tag = std::min(tag, o.x);
                const std::string what = std::string(honey ? "Honeycomb" : "Edge") + ", style " + std::to_string(style) + ", " + shape.name;
                Check(s_rotomX > -900.f && tag < 900.f, what + ": Rotom and the name are drawn");
                Check(s_rotomX >= side - 0.01f, what + ": Rotom starts at " + std::to_string(s_rotomX) + ", the picture at " + std::to_string(side));
                const float g = tag - (s_rotomX + s_rotomW);
                if (shape.wide && &shape == &shapes[0]) { gap = g; at = s_rotomX; }
                Check(g >= gap - 0.2f, what + ": as far from the name as on 16:9");
                if (shape.wide) Check(std::fabs(s_rotomX - at) < 0.01f, what + ": where it was");
            }
        }
    UI::Design::SetPictureAspect(16.f / 9.f);
}

int main(int argc, char **argv)
{
    UI::Record::BlockForTest().hostFlags = UI::Record::HostDraws | UI::Record::HostSlices;
    const struct { const char *name; void (*run)(void); } parts[] = { { "AGAIN", Again }, { "ROTOM", Rotom } };
    for (const auto &p : parts)
    {
        if (argc > 1 && std::strcmp(argv[1], p.name) != 0) continue;
        const int c = s_checks, f = s_fail;
        p.run();
        std::printf("%-5s %d checks, %d failed\n", p.name, s_checks - c, s_fail - f);
    }
    std::printf("talk_again_test: %d checks, %d failed\n", s_checks, s_fail);
    return s_fail ? 1 : 0;
}
