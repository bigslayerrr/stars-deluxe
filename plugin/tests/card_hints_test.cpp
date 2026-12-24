// Host test: a double tap on the move card's "Close" doesn't leave the move page.
// The real menu and drawing, the hints taken from each frame's drawing as BattleScreen.cpp does.
#define main move_info_main
#include "move_info_styled_test.cpp"
#undef main

int main(int argc, char **argv)
{
    const std::string dir = argc > 1 ? argv[1] : "../lang";
    for (const LangSet &l : Langs) LoadTable(dir, l.code);
    MakeIcons();
    const std::vector<u8> file = MakeFont();
    std::string error;
    s_font.Load([&file](u32 at, void *dst, u32 n) { if ((size_t)at + n > file.size()) return false; std::memcpy(dst, &file[at], n); return true; }, (u32)file.size(), error);
    UI::PublishGameAssets(&s_assets);
    UI::Design::SetGameFontSource(FontSource);
    UI::Record::BlockForTest().hostFlags = UI::Record::HostDraws | UI::Record::HostSlices;
    UseSet(Langs[0]);
    int bad = 0, n = 0;
    const auto check = [&](bool ok, const std::string &what) { n++; if (!ok) { bad++; if (bad <= 20) std::printf("FAIL %s\n", what.c_str()); } };
    for (int honey = 0; honey < 2; honey++)
        for (int royal = 0; royal < 2; royal++)
            for (int wait = 3; wait <= 40; wait++)
            {
                const std::string what = std::string(honey ? "Honeycomb" : "Edge") + (royal ? " Royal" : "") + ", second tap after " + std::to_string(wait) + " frames";
                BattleMenu menu;
                BattleSnapshot s = Snap(Langs[0], false);
                s.uiStyle = StyleOf(honey);
                if (royal) s.kind = BattleKind::Royal;
                s.nowMs = 1000;
                std::vector<UI::Theme::PromptHit> hits;
                std::string sent;
                const auto frame = [&](u32 keys, bool draw) {
                    s.nowMs += 16;
                    const auto o = menu.Update(s, keys);
                    if (o.action) sent = o.action;
                    if (draw) { Ops([&](UI::Canvas &c) { UI::Record::Lift(c.RecordSlot(), -menu.Lift()); menu.Draw(c, s); }); hits = s_hits; }
                };
                for (int i = 0; i < 200 && menu.ViewPage() != BattlePage::Moves; i++) frame(0, false);
                for (int i = 0; i < 60; i++) frame(0, i == 59);
                const auto at = [&](UI::Theme::Button b, UI::Rect &r) { for (const auto &h : hits) if (h.button == b) { r = h.r; return true; } return false; };
                UI::Rect close{}, info{}, back{};
                check(at(UI::Theme::Button::L, info) && at(UI::Theme::Button::B, back), what + ": the page's own hints take taps");
                frame(BattleKeys::L, false);
                for (int i = 0; i < 40; i++) frame(0, i == 39);
                check(menu.DescriptionOpen() && at(UI::Theme::Button::L, close), what + ": Close takes taps");
                const auto tap = [&]() -> u32 {
                    UI::Theme::Button b;
                    if (!UI::Theme::HitPrompt(hits, close.x + close.w / 2, close.y + close.h / 2, b)) return 0;
                    return b == UI::Theme::Button::B ? BattleKeys::B : b == UI::Theme::Button::L ? BattleKeys::L : b == UI::Theme::Button::A ? BattleKeys::A : 0u;
                };
                frame(tap(), true);
                check(!menu.DescriptionOpen(), what + ": Close closes the card");
                for (int i = 1; i < wait; i++) frame(0, true);
                if (wait <= 14) check(tap() == 0, what + ": hits nothing");        // 0.22 s, as long as the card slides
                if (wait <= 14) frame(tap(), true);
                for (int i = 0; i < 40; i++) frame(0, i == 39);
                if (wait <= 14) check(sent.empty() && !menu.DescriptionOpen(), what + ": the page and the card stay as they are");
                check(at(UI::Theme::Button::L, info) && at(UI::Theme::Button::B, back), what + ": then the hints take taps again");
            }
    std::printf("card_hints_test: %d checks, %d failed\n", n, bad);
    return bad ? 1 : 0;
}
