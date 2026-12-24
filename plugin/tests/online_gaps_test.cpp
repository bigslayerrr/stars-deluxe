// The online screens' gaps against the mockups.
//   - the partner's rank text and the link-battle series score (Screens/OnlineBattle.hpp)
//   - the trade-confirm handshake bar (Screens/OnlineTrade.hpp)
//   - the entrance timing and Menu Motion bytes (UI/Entrance.hpp)
//   - menu_motion = off in the settings file (Settings.cpp), and Off = no motion at all: the
//     page byte that makes the host show a layer at once, no fade (follow-up)
#include "Screens/OnlineBattle.hpp"
#include "Screens/OnlineTrade.hpp"
#include "Screens/OnlinePlaza.hpp"
#include "UI/Entrance.hpp"
#include "UI/StyleD.hpp"
#include "Settings.hpp"
#include <cmath>
#include <cstdio>
#include <string>
#include <vector>
using namespace OneScreen;
static int failures = 0, checks = 0;
#define CHECK(c) do { checks++; if (!(c)) { std::printf("FAIL %d: %s\n", __LINE__, #c); ++failures; } } while (0)
static bool Near(float a, float b, float e = 0.01f) { return std::fabs(a - b) <= e; }

static void Rank()
{
    CHECK(ParsePlazaRank("22") == "22");
    CHECK(ParsePlazaRank("Rank 22") == "22");
    CHECK(ParsePlazaRank("Rang 7 ") == "7");
    CHECK(ParsePlazaRank("100") == "100");
    CHECK(ParsePlazaRank("") == "");
    CHECK(ParsePlazaRank("Rank") == "");
    CHECK(ParsePlazaRank("0") == "");          // no rank 0: a placeholder, not a rank
    CHECK(ParsePlazaRank("1234") == "");       // too long to be a Plaza rank
}

static void Series()
{
    CHECK(JudgeLinkBattle(2, 0) == LinkResult::Won);
    CHECK(JudgeLinkBattle(0, 3) == LinkResult::Lost);
    CHECK(JudgeLinkBattle(0, 0) == LinkResult::Unknown);      // a draw (both fainted): not judged
    CHECK(JudgeLinkBattle(2, 1) == LinkResult::Unknown);      // time-out, forfeit, disconnect
    CHECK(JudgeLinkBattle(-1, 0) == LinkResult::Unknown);     // never read

    LinkSeries s;
    s.Reset("Kai");
    CHECK(!s.Known());
    s.Add(LinkResult::Won);
    s.Add(LinkResult::Lost);
    s.Add(LinkResult::Won);
    s.Add(LinkResult::Won);
    CHECK(s.Known() && s.wins == 3 && s.losses == 1);
    CHECK(s.Score() == "3\xE2\x80\x93" "1" && s.Lead() > 0);  // "you won 3–1" (en dash)
    s.Add(LinkResult::Lost);
    CHECK(s.last == LinkResult::Lost);
    // Always this player's side: losing the last battle doesn't flip the score.
    CHECK(s.Score() == "3\xE2\x80\x93" "2" && s.Lead() > 0);  // still "you won 3–2"
    s.Add(LinkResult::Lost);
    CHECK(s.Score() == "3\xE2\x80\x93" "3" && s.Lead() == 0); // "tied 3–3"
    s.Add(LinkResult::Lost);
    CHECK(s.Known() && s.Score() == "3\xE2\x80\x93" "4" && s.Lead() < 0);   // "you lost 3–4", never "Kai won 4–3"
    s.Add(LinkResult::Won);
    CHECK(s.last == LinkResult::Won && s.Score() == "4\xE2\x80\x93" "4" && s.Lead() == 0);   // won the last, still level
    s.Reset("Kai");
    s.Add(LinkResult::Lost);
    CHECK(s.Known() && s.Score() == "0\xE2\x80\x93" "1" && s.Lead() < 0);   // "you lost 0–1"
    s.Add(LinkResult::Unknown);
    CHECK(!s.Known());                                         // one unjudged battle: no score at all
    s.Reset("Mika");
    CHECK(!s.Known() && s.wins == 0 && s.losses == 0 && s.partner == "Mika");
}

static void Handshakes()
{
    CHECK(Near(HandshakeProgress(Handshake::Sent, 0), 0.15f));                 // §4: starts at 15 %
    CHECK(HandshakeProgress(Handshake::Sent, 60000) < 0.60f);                 // never past the partner's step
    CHECK(Near(HandshakeProgress(Handshake::Confirmed, 0), 0.60f));
    CHECK(HandshakeProgress(Handshake::Confirmed, 60000) < 0.90f);
    CHECK(Near(HandshakeProgress(Handshake::Starting, 0), 1.f));
    CHECK(HandshakeStep(Handshake::Sent, 0) == 2 && HandshakeStep(Handshake::Sent, 1) == 1 && HandshakeStep(Handshake::Sent, 2) == 0);
    CHECK(HandshakeStep(Handshake::Confirmed, 1) == 2 && HandshakeStep(Handshake::Confirmed, 2) == 1);
    CHECK(HandshakeStep(Handshake::Starting, 2) == 2);
    // Monotonic over a whole handshake, whatever the phase order the game gives.
    float shown = 0.f, before = 0.f;
    const Handshake order[] = { Handshake::Sent, Handshake::Confirmed, Handshake::Sent, Handshake::Starting };
    bool rising = true;
    for (Handshake ph : order)
        for (u32 ms = 0; ms <= 8000; ms += 250)
        {
            shown = HandshakeBar(ph, ms, shown);
            rising = rising && shown >= before && shown <= 1.f;
            before = shown;
        }
    CHECK(rising && Near(shown, 1.f));
    CHECK(HandshakeBar(Handshake::None, 1000, 0.5f) == 0.f);                    // left the screen: reset
}

static void Entrances()
{
    namespace E = UI::Entrance;
    const uint8_t b = E::Pack(E::From::Right, 120);
    CHECK(E::FromOf(b) == E::From::Right && E::DelayOf(b) == 120);
    CHECK(E::EndOf(b) == 50 + 120 + 420);
    CHECK(E::DelayOf(E::Pack(E::From::Below, 9999)) == E::MaxSteps * E::StepMs);   // clamped
    CHECK(E::DelayOf(E::Pack(E::From::Left, 35)) == 40);                           // rounded to 20 ms
    // Before its start: at the full offset and invisible; at its end: in place and opaque.
    E::Frame f = E::At(b, 0);
    CHECK(Near(f.dx, 140.f) && Near(f.alpha, 0.f) && Near(f.dy, 0.f));
    f = E::At(b, E::EndOf(b));
    CHECK(Near(f.dx, 0.f) && Near(f.alpha, 1.f));
    // Opaque by two-thirds of the move (opacity = min(1, 1.5 p)), outCubic.
    const uint32_t start = 50 + 120;
    f = E::At(b, start + 210);                     // t = .5: p = 1 - .125 = .875
    CHECK(Near(f.dx, 140.f * 0.125f, 0.05f) && Near(f.alpha, 1.f));
    f = E::At(b, start + 42);                      // t = .1: p = .271
    CHECK(Near(f.alpha, 1.5f * 0.271f, 0.01f));
    CHECK(Near(E::At(E::Pack(E::From::Left, 0), 50).dx, -140.f));
    CHECK(Near(E::At(E::Pack(E::From::Below, 0), 50).dy, 60.f));
    CHECK(Near(E::At(E::Pack(E::From::Above, 0), 50).dy, -60.f));
    // Menu Motion: only Full sends groups; the page byte says how the screen comes in.
    CHECK(E::GroupByte(E::Motion::Full, E::From::Left, 100) == E::Pack(E::From::Left, 100));
    CHECK(E::GroupByte(E::Motion::Reduced, E::From::Left, 100) == -1);
    CHECK(E::GroupByte(E::Motion::Off, E::From::Left, 100) == -1);
    CHECK(E::PageByte(E::Motion::Full) == E::PageEnter && E::PageByte(E::Motion::Reduced) == E::PageFade
          && E::PageByte(E::Motion::Off) == E::PageInstant);
    // Old hosts read 0 as "no byte": a packed group is never 0 (From::Legacy is not sent).
    CHECK(E::Pack(E::From::Right, 0) != 0);
}

// Chips() (StyleD::LayoutChips / FittedPromptRow) is left out: its 04 / 05
// screens draw their own chips (OnlineBattle.cpp, UI/Design), so StyleD's row isn't used there.

static void MenuMotion()
{
    std::vector<std::string> warnings;
    Settings s = ParseSettings("menu_motion = off\n", warnings);
    CHECK(warnings.empty() && s.menuMotion == 2 && s.reducedMotion);
    warnings.clear();
    s = ParseSettings("menu_motion = reduced\n", warnings);
    CHECK(warnings.empty() && s.menuMotion == 1 && s.reducedMotion);
    warnings.clear();
    s = ParseSettings("menu_motion = full\n", warnings);
    CHECK(warnings.empty() && s.menuMotion == 0 && !s.reducedMotion);
    warnings.clear();
    s = ParseSettings("menu_motion = sideways\n", warnings);
    CHECK(!warnings.empty() && s.menuMotion == 0);
    // The file written when the ini is missing still parses clean.
    warnings.clear();                              // ParseSettings appends
    s = ParseSettings(DefaultSettingsText(), warnings);
    CHECK(warnings.empty() && s.menuMotion == 0);

    // Off = no motion at all: what the settings value becomes, and what a
    // screen sends. Only Off makes a layer come and go at once (PageInstant): the online screens
    // through their page tag, the X menu's card through LayerPageByte. Reduced keeps the fade.
    namespace E = UI::Entrance;
    CHECK(E::MotionOf(0) == E::Motion::Full && E::MotionOf(1) == E::Motion::Reduced && E::MotionOf(2) == E::Motion::Off);
    CHECK(E::MotionOf(7) == E::Motion::Full);                         // out of range: Full, as Options shows it
    CHECK(E::LayerPageByte(E::Motion::Off) == E::PageInstant);
    CHECK(E::LayerPageByte(E::Motion::Reduced) == -1);                // no page tag: the host's plain fade stays
    CHECK(E::LayerPageByte(E::Motion::Full) == -1);                   // no page tag: the card zooms, as before
    for (u8 m : { (u8)0, (u8)1, (u8)2 })
    {
        Settings t;
        t.menuMotion = m;
        t.reducedMotion = m != 0;
        SetSettings(t);
        const E::Motion now = UI::StyleD::CurrentMotion();
        CHECK(now == E::MotionOf(m));
        // No fade only under Off, on both kinds of layer; the groups' entrances only under Full.
        CHECK((E::PageByte(now) == E::PageInstant) == (m == 2));
        CHECK((E::LayerPageByte(now) == E::PageInstant) == (m == 2));
        CHECK((E::GroupByte(now, E::From::Right, 0) >= 0) == (m == 0));
    }
    SetSettings(Settings{});
}

int main()
{
    Rank();
    Series();
    Handshakes();
    Entrances();
    MenuMotion();
    std::printf("online_gaps_test: %d checks, %d failures\n", checks, failures);
    return failures ? 1 : 0;
}
