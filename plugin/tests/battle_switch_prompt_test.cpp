// Host tests for the switch prompt (BUILD-SPEC �1 / �2; Screens/BattleSwitchPrompt.hpp): it stays off unless
// switch_prompt is on; it comes up only for "Will you switch your Pokémon?"; A / B / taps answer
// the game's question with its own buttons; the message splits into its two lines with names in
// yellow; and the layout holds every language's longest texts and long names in both looks (D, E)
// and both of the plugin's fonts (the system font, and a game font: a synthetic wide one).
// Build and run: make -C tests.

#include "hires_screen_smoke.hpp"
#include "Screens/BattleMenu.hpp"
#include "Screens/BattleSwitchPrompt.hpp"

#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

#include "ActionQueue.hpp"
#include "Settings.hpp"
#include "UI/GameAssets.hpp"
#include "UI/Theme.hpp"
#include "UI/Record.hpp"

using namespace OneScreen;
using namespace OneScreen::Screens;
namespace SD = OneScreen::UI::StyleD;

static int s_failures = 0;
static const char *s_previewDir = nullptr;

#define CHECK(cond) \
    do { if (!(cond)) { std::printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); s_failures++; } } while (0)

static const char *const GameText =
    "Pok\xC3\xA9mon Trainer Hau is about to send in Pikipek. Will you switch your Pok\xC3\xA9mon?";

// --- A synthetic game font (FFNT) with wide glyphs: every printable code point the strings below
// use, each 7 px of 8 (a worst case for width; the real game font is narrower) ---

static void Put16(std::vector<u8> &b, size_t at, u32 v) { if (b.size() < at + 2) b.resize(at + 2); b[at] = (u8)v; b[at + 1] = (u8)(v >> 8); }
static void Put32(std::vector<u8> &b, size_t at, u32 v) { Put16(b, at, v & 0xFFFF); Put16(b, at + 2, v >> 16); }
static void PutStr(std::vector<u8> &b, size_t at, const char *s) { for (size_t i = 0; s[i]; i++) { if (b.size() <= at + i) b.resize(at + i + 1); b[at + i] = (u8)s[i]; } }

// One scan CMAP: code points 0x20..0x7E and the Latin-1 letters, glyph = order in the list.
static std::vector<u16> FontCodes(void)
{
    std::vector<u16> codes;
    for (u16 c = 0x20; c <= 0x7E; c++) codes.push_back(c);
    for (u16 c = 0xC0; c <= 0xFF; c++) codes.push_back(c);
    codes.push_back(0xBF);   // ¿
    codes.push_back(0xA1);   // ¡
    return codes;
}

static std::vector<u8> MakeWideFont(void)
{
    const std::vector<u16> codes = FontCodes();
    const u8 cellW = 8, cellH = 10;
    const u16 cols = 16, rows = (u16)((codes.size() + 15) / 16);
    const u32 glyphs = (u32)cols * rows;
    std::vector<u8> b(0x80, 0);
    const u32 sheetW = ((cellW + 1) * cols + 7) / 8 * 8, sheetH = (1 + rows * (cellH + 1) + 7) / 8 * 8;
    const u32 sheetSize = sheetW * sheetH / 2;
    PutStr(b, 0, "FFNT"); Put16(b, 4, 0xFEFF); Put16(b, 6, 0x14); Put32(b, 8, 0x04000000); Put16(b, 0x10, 4);
    PutStr(b, 0x14, "FINF"); Put32(b, 0x18, 0x20);
    b[0x1C] = 1; b[0x1D] = cellH; b[0x1E] = cellW; b[0x1F] = (u8)(cellH - 1);
    Put16(b, 0x20, cellH + 2); Put16(b, 0x22, 0);
    b[0x24] = 0; b[0x25] = cellW; b[0x26] = (u8)(cellW + 1); b[0x27] = 1;
    PutStr(b, 0x34, "TGLP"); Put32(b, 0x38, 0x20); Put32(b, 0x28, 0x3C);
    b[0x3C] = cellW; b[0x3D] = cellH; b[0x3E] = 1; b[0x3F] = cellW;
    Put32(b, 0x40, sheetSize); Put16(b, 0x44, (u32)(cellH - 1)); Put16(b, 0x46, 0 /* A4? set below */);
    Put16(b, 0x48, cols); Put16(b, 0x4A, rows); Put16(b, 0x4C, sheetW); Put16(b, 0x4E, sheetH); Put32(b, 0x50, 0x80);
    Put16(b, 0x46, UI::SheetFormatA4);
    // Every glyph a solid block (its look doesn't matter here, only its advance).
    b.resize(0x80 + sheetSize, 0xFF);
    const size_t cwdh = b.size();
    PutStr(b, cwdh, "CWDH"); Put32(b, cwdh + 4, 0x10 + glyphs * 3); Put16(b, cwdh + 8, 0); Put16(b, cwdh + 10, glyphs - 1);
    Put32(b, cwdh + 12, 0);
    b.resize(cwdh + 16);
    for (u32 g = 0; g < glyphs; g++) { b.push_back(0); b.push_back(6); b.push_back(7); }
    b.resize((b.size() + 3) / 4 * 4);
    Put32(b, 0x2C, (u32)cwdh + 8);
    const size_t scan = b.size();
    PutStr(b, scan, "CMAP"); Put32(b, scan + 4, 0x18 + (u32)codes.size() * 4);
    Put16(b, scan + 8, 0); Put16(b, scan + 10, 0xFFFF); Put16(b, scan + 12, 2); Put32(b, scan + 16, 0);
    Put16(b, scan + 20, (u32)codes.size());
    for (size_t k = 0; k < codes.size(); k++) { Put16(b, scan + 22 + k * 4, codes[k]); Put16(b, scan + 24 + k * 4, (u32)k); }
    b.resize(scan + 0x18 + codes.size() * 4);
    Put32(b, 0x30, (u32)scan + 8);
    Put32(b, 0x0C, (u32)b.size());
    return b;
}

// --- Routing: off by default, only the switch question, answers with the game's buttons ---

struct Game
{
    BattleSnapshot snap;
    u32 busy = 0;
    int answer = -1;
    std::vector<std::string> taps;
    Game()
    {
        snap.inBattle = true;
        snap.activeName = "Torracat";
        snap.partyCount = 2;
        snap.party[0].name = "Torracat"; snap.party[0].hp = 40; snap.party[0].maxHp = 51;
        snap.party[1].name = "Zorua"; snap.party[1].hp = 30; snap.party[1].maxHp = 37;
        snap.foeNames = { "Pikipek", "Rockruff" };
    }
    void Frame(BattleMenu &menu, u32 pressed = 0)
    {
        snap.actionRunning = busy > 0;
        const BattleMenuOutput out = menu.Update(snap, pressed);
        if (busy > 0) busy--;
        if (out.tap == nullptr) return;
        CHECK(FindLayoutButton(out.tap) != nullptr);
        taps.push_back(out.tap);
        busy = 18;
        if (snap.menu == GameMenu::Question)
        {
            answer = std::strcmp(out.tap, "battle_ask.first") == 0 ? 0 : std::strcmp(out.tap, "battle_ask.second") == 0 ? 1 : -1;
            snap.menu = answer == 0 ? GameMenu::Pokemon : GameMenu::None;
        }
    }
    void Run(BattleMenu &menu, u32 n) { for (u32 i = 0; i < n; i++) Frame(menu); }
    // A turn's command menu, then the game asks.
    void Ask(BattleMenu &menu, const std::string &text, u16 question = 0x50)
    {
        snap.menu = GameMenu::Command;
        Run(menu, BattleMenu::CommandSettleFrames);
        snap.menu = GameMenu::None;
        Run(menu, 20);
        snap.menu = GameMenu::Question;
        snap.question = question;   // 0x50: a stand-in (the real ID is still to be probed)
        snap.promptText = text;
        Frame(menu);
    }
};

// Screen points on the two plates (BUILD-SPEC: 470 x 112 at x 1450, y 700 / 836, 1080p).
static const s32 PlateTapX = (s32)((1450 + 235) / 4.8f);
static const s32 PlateTapY[2] = { (s32)((700 + 56) / 4.5f), (s32)((836 + 56) / 4.5f) };

static void TestRouting(void)
{
    // Default settings: off, the game's own screen as before.
    CHECK(!Settings{}.switchPrompt && Settings{}.uiStyle == UiStyle::AlolaEdge);   // d: testers' default (19 Dec)
    {
        Game g;
        BattleMenu menu;
        g.Ask(menu, GameText);
        CHECK(menu.Page() == BattlePage::Game);
    }
    // On, but nothing draws it (no host overlay: the 3DS's own screens): the game's screen too.
    {
        Game g;
        g.snap.switchPromptOn = true;
        BattleMenu menu;
        g.Ask(menu, GameText);
        CHECK(menu.Page() == BattlePage::Game);
    }
    UI::Record::BlockForTest().hostFlags = UI::Record::HostDraws;
    // On: the switch question only.
    {
        Game g;
        g.snap.switchPromptOn = true;
        BattleMenu menu;
        g.Ask(menu, GameText);
        CHECK(menu.Page() == BattlePage::SwitchPrompt && menu.Visible());
        CHECK(menu.Status(g.snap).find("switch, cursor 0 (Switch)") != std::string::npos);
        CHECK(menu.Status(g.snap).find("message 0x50") != std::string::npos);
        // The text flickers off for a frame: the page stays (no re-entry, cursor kept).
        g.Frame(menu, BattleKeys::Down);
        CHECK(menu.Cursor() == 1);
        g.snap.promptText.clear();
        g.Frame(menu);
        CHECK(menu.Page() == BattlePage::SwitchPrompt && menu.Cursor() == 1);
        // A on Keep Battling: the game's second button.
        g.Frame(menu, BattleKeys::A);
        g.Run(menu, 60);
        CHECK(g.answer == 1 && g.taps.size() == 1 && g.taps[0] == "battle_ask.second");
    }
    {
        Game g;
        g.snap.switchPromptOn = true;
        BattleMenu menu;
        g.Ask(menu, GameText);
        g.Frame(menu, BattleKeys::A);   // Switch Pokémon (the first)
        g.Run(menu, 60);
        CHECK(g.answer == 0 && g.taps[0] == "battle_ask.first");
        // The list that follows still lets B back out (it came from the question).
        CHECK(menu.Page() == BattlePage::Party && !menu.Forced());
    }
    {
        Game g;
        g.snap.switchPromptOn = true;
        BattleMenu menu;
        g.Ask(menu, GameText);
        g.Frame(menu, BattleKeys::B);   // B: Keep Battling at once
        g.Run(menu, 60);
        CHECK(g.answer == 1);
    }
    // Never the questions the menu already knows, nor one whose text isn't the switch question.
    {
        Game g;
        g.snap.switchPromptOn = true;
        BattleMenu menu;
        g.Ask(menu, GameText, QuestionNextPokemon);
        CHECK(menu.Page() == BattlePage::Question);
        CHECK(!IsSwitchQuestion(QuestionForgetMove, GameText));
        CHECK(!IsSwitchQuestion(0x50, "Would you like to give Pikipek a nickname?"));
        CHECK(!IsSwitchQuestion(0x50, ""));
        CHECK(IsSwitchQuestion(0x50, GameText));
        // The question in the game's other languages (our wording, not the game's).
        for (const char *t : { "¡Tilo va a sacar a Litten! ¿Quieres cambiar de Pokémon?", "Tali setzt gleich Flamiau ein. Möchtest du dein Pokémon wechseln?",
                               "Hau sta per mandare in campo Litten. Vuoi cambiare Pokémon?", "Tili va envoyer Flamiaou. Voulez-vous changer de Pokémon ?",
                               "ハウは ニャビーを くりだそうとしている。ポケモンを いれかえますか？", "하우가 냐오불을 내보내려 한다. 포켓몬을 교체하시겠습니까?",
                               "哈乌打算派出火斑喵。要替换宝可梦吗？" })
        {
            CHECK(IsSwitchQuestion(0x50, t));
            CHECK(!IsSwitchQuestion(QuestionForgetMove, t));
            const SwitchPromptText two = BuildSwitchPromptText(t, {});
            CHECK(!PlainLine(two, 0).empty() && !PlainLine(two, 1).empty());
        }
        for (const char *t : { "¿Quieres ponerle un mote a Picotín?", "Möchtest du Peppeck einen Spitznamen geben?", "¿Quieres que olvide un movimiento para cambiarlo?",
                               "Vuoi cambiare mossa?", "Hau cambia Pokémon. Vuoi continuare?", "Voulez-vous changer le surnom ?", "Du hast dein Pokémon gewechselt!" })
            CHECK(!IsSwitchQuestion(0x50, t));
    }
    // Taps (phones, Mac): Keep Battling presses B; Switch moves the cursor there and presses A.
    {
        Game g;
        g.snap.switchPromptOn = true;
        BattleMenu menu;
        g.Ask(menu, GameText);
        g.Frame(menu, BattleKeys::Down);
        CHECK(menu.TapSwitchPrompt(PlateTapX, PlateTapY[1], g.snap) == BattleKeys::B);
        CHECK(menu.TapSwitchPrompt(PlateTapX, PlateTapY[0], g.snap) == BattleKeys::A && menu.Cursor() == 0);
        CHECK(menu.TapSwitchPrompt(10, 10, g.snap) == 0);
    }
    UI::Record::BlockForTest().hostFlags = 0;
}

// --- Text: two lines, names marked ---

static std::string Marked(const std::vector<SD::Run> &runs)
{
    std::string out;
    for (const SD::Run &r : runs) out += r.name ? "[" + r.text + "]" : r.text;
    return out;
}

static void TestText(void)
{
    const SwitchPromptText t = BuildSwitchPromptText(GameText, { "Pikipek" });
    CHECK(t.fromGame);
    CHECK(Marked(t.lines[0]) == "[Pok\xC3\xA9mon Trainer Hau] is about to send in [Pikipek].");
    CHECK(Marked(t.lines[1]) == "Will you switch your Pok\xC3\xA9mon?");
    // Whole words only, longest first: "Pikipek" is not marked inside "Pikipeks", and "Mime" not
    // inside "Mr. Mime" once that is marked.
    const SwitchPromptText u = BuildSwitchPromptText("Ace Trainer Mia is about to send in Mr. Mime. Will you switch your Pok\xC3\xA9mon?",
                                                     { "Mime", "Mr. Mime" });
    CHECK(Marked(u.lines[0]) == "[Ace Trainer Mia] is about to send in [Mr. Mime].");
    const SwitchPromptText v = BuildSwitchPromptText("Pikipeks? Will you switch your Pok\xC3\xA9mon?", { "Pikipek" });
    CHECK(Marked(v.lines[0]) == "Pikipeks?");
    // Another language: split after the first sentence, names marked, no trainer guess.
    const SwitchPromptText es = BuildSwitchPromptText("Hau va a sacar a Pikipek. \xC2\xBFQuieres cambiar de Pok\xC3\xA9mon?",
                                                      { "Pikipek" });
    CHECK(Marked(es.lines[0]) == "Hau va a sacar a [Pikipek].");
    CHECK(Marked(es.lines[1]) == "\xC2\xBFQuieres cambiar de Pok\xC3\xA9mon?");
    // Nothing read: our own two lines.
    const SwitchPromptText none = BuildSwitchPromptText("", {});
    CHECK(!none.fromGame && !PlainLine(none, 0).empty() && PlainLine(none, 1) == "Will you switch your Pok\xC3\xA9mon?");
}

// --- Layout: every language's longest texts, long names, both looks, both fonts ---

// The texts as shipped in plugin/lang (en, es, pt-BR, de, it; French stays with its translator).
struct LangTexts { const char *code, *sending, *question, *sw, *keep, *choose; };
static const LangTexts Langs[] = {
    { "en", "Your opponent is about to send in another Pok\xC3\xA9mon.", "Will you switch your Pok\xC3\xA9mon?",
      "Switch Pok\xC3\xA9mon", "Keep Battling", "Choose" },
    { "es", "Tu rival va a sacar otro Pok\xC3\xA9mon.", "\xC2\xBFQuieres cambiar de Pok\xC3\xA9mon?",
      "Cambiar Pok\xC3\xA9mon", "Seguir luchando", "Elegir" },
    { "pt-BR", "Seu oponente vai mandar outro Pok\xC3\xA9mon.", "Quer trocar de Pok\xC3\xA9mon?",
      "Trocar Pok\xC3\xA9mon", "Seguir lutando", "Escolher" },
    { "de", "Dein Gegner schickt gleich ein anderes Pok\xC3\xA9mon.", "M\xC3\xB6" "chtest du dein Pok\xC3\xA9mon wechseln?",
      "Pok\xC3\xA9mon wechseln", "Weiterk\xC3\xA4mpfen", "W\xC3\xA4hlen" },
    { "it", "L'avversario sta per mandare un altro Pok\xC3\xA9mon.", "Vuoi cambiare Pok\xC3\xA9mon?",
      "Cambia Pok\xC3\xA9mon", "Resta in campo", "Scegli" },
};

// The game's own message at its longest: the longest English trainer class, a 12-letter name, the
// longest species name (12), and a 12-character nickname in the player's own lines.
static const char *const LongGame =
    "Aether Foundation Employee WWWWWWWWWWWW is about to send in Crabominable. Will you switch your Pok\xC3\xA9mon?";

static bool InArea(const UI::Rect &r, const UI::Rect &area)
{
    return r.x >= area.x && r.y >= area.y && r.Right() <= area.Right() && r.Bottom() <= area.Bottom();
}

static void CheckLayout(const SwitchPromptText &text, SD::Look look, const SwitchPromptLabels &labels, const char *what)
{
    const SwitchPromptLayout l = LayoutSwitchPrompt(text, look, labels);
    const bool ok = l.linesFit && l.labelsFit && l.chipsFit && l.flag.size >= SwitchPromptMinSize;
    if (!ok)
        std::printf("  layout %s (%s, %s font): lines %d (S %.1f, W %.0f), labels %d (S %.1f %.1f), chips %d\n", what,
                    look == SD::Look::E ? "E" : "D", UI::Theme::UsingGameFont() ? "game" : "system", l.linesFit,
                    l.flag.size, l.flag.W, l.labelsFit, l.plates.size[0], l.plates.size[1], l.chipsFit);
    CHECK(ok);
    const UI::Rect screen = { 0, 0, 400, 240 };
    CHECK(InArea(l.flagBox, screen) && InArea(l.area, screen));
    // The flag (top left) and the plates (bottom right) never meet; the plates keep right of the
    // player's HP plate (to x 520 / 4.8 = 108 at the bottom left).
    CHECK(l.flagBox.Bottom() <= l.area.y || l.flagBox.Right() <= l.area.x);
    CHECK(l.area.x >= 214);
}

static void TestLayouts(void)
{
    static UI::GameAssets assets;
    const std::vector<u8> file = MakeWideFont();
    std::string error;
    const bool loaded = assets.font.Load([&file](u32 at, void *dst, u32 n) {
        if ((size_t)at + n > file.size()) return false;
        std::memcpy(dst, &file[at], n);
        return true;
    }, (u32)file.size(), error);
    CHECK(loaded);
    if (!loaded) std::printf("  wide font: %s\n", error.c_str());

    for (int font = 0; font < 2; font++)
    {
        UI::PublishGameAssets(font == 1 && loaded ? &assets : nullptr);
        CHECK(UI::Theme::UsingGameFont() == (font == 1 && loaded));
        for (SD::Look look : { SD::Look::D, SD::Look::E })
            for (const LangTexts &lang : Langs)
            {
                SwitchPromptLabels labels;
                labels.plate[0] = lang.sw; labels.plate[1] = lang.keep; labels.choose = lang.choose;
                SwitchPromptText ours;
                ours.lines[0] = { SD::Run{ lang.sending, false } };
                ours.lines[1] = { SD::Run{ lang.question, false } };
                CheckLayout(ours, look, labels, lang.code);
                CheckLayout(BuildSwitchPromptText(GameText, { "Pikipek" }), look, labels, "game text");
                CheckLayout(BuildSwitchPromptText(LongGame, { "Crabominable" }), look, labels, "longest game text");
            }
        // The longest game text needs the second row, and still keeps the names marked.
        const SwitchPromptLayout l = LayoutSwitchPrompt(BuildSwitchPromptText(LongGame, { "Crabominable" }), SD::Look::D,
                                                        SwitchPromptTr());
        bool marked = false;
        for (int r = 0; r < 2; r++)
            for (const SD::Run &run : l.flag.text[r]) marked = marked || (run.name && run.text == "Crabominable");
        CHECK(marked && l.flag.lines == 2);
    }
    UI::PublishGameAssets(nullptr);
}

// --- Drawing: inside the page only, in both looks, cursor moves the gold frame, hi-res path ---

static void WritePreview(const std::vector<u8> &bgr, const std::string &path)
{
    FILE *f = std::fopen(path.c_str(), "wb");
    if (f == nullptr) return;
    std::fprintf(f, "P6\n%d %d\n255\n", UI::ScreenW, UI::ScreenH);
    for (size_t i = 0; i + 2 < bgr.size(); i += 3)
    {
        const u8 rgb[3] = { bgr[i + 2], bgr[i + 1], bgr[i] };
        std::fwrite(rgb, 1, 3, f);
    }
    std::fclose(f);
}

static void TestDrawing(void)
{
    UI::Record::BlockForTest().hostFlags = UI::Record::HostDraws;
    Game g;
    g.snap.switchPromptOn = true;
    BattleMenu menu;
    g.Ask(menu, GameText);
    CHECK(menu.Page() == BattlePage::SwitchPrompt);
    const UI::Rect area = menu.Area();
    CHECK(area.w > 0 && menu.Radius() == 0);
    for (UiStyle style : { UiStyle::AlolaEdge, UiStyle::Honeycomb, UiStyle::Current })
        for (u8 cursor = 0; cursor < 2; cursor++)
        {
            BattleSnapshot snap = g.snap;
            snap.uiStyle = style;
            std::vector<u8> pixels(UI::ScreenW * UI::ScreenH * 3, 0);
            UI::Surface surface{ pixels.data(), 3, UI::ScreenW * 3, UI::PixelFormat::BGR8, UI::ScreenW, UI::ScreenH };
            UI::Canvas canvas(surface);
            if (cursor == 1) g.Frame(menu, BattleKeys::Down);
            menu.Draw(canvas, snap);
            // Nothing outside the page; something inside it.
            bool outside = false, inside = false;
            for (s32 y = 0; y < UI::ScreenH; y++)
                for (s32 x = 0; x < UI::ScreenW; x++)
                {
                    const u8 *p = &pixels[(y * UI::ScreenW + x) * 3];
                    const bool ink = p[0] || p[1] || p[2];
                    if (ink && (y < area.y || y >= area.Bottom())) outside = true;
                    if (ink) inside = true;
                }
            CHECK(!outside && inside);
            if (s_previewDir)
                WritePreview(pixels, std::string(s_previewDir) + "/battle-switch-" + UiStyleName(style) + (cursor ? "-keep" : "")
                                         + ".ppm");
            if (cursor == 1) g.Frame(menu, BattleKeys::Up);
        }
    // A 4x preview (the host draws at display resolution; this is the closest the CPU canvas gets).
    if (s_previewDir)
        for (UiStyle style : { UiStyle::AlolaEdge, UiStyle::Honeycomb })
        {
            const float scale = 4.f;
            const s32 w = (s32)(UI::ScreenW * scale), h = (s32)(UI::ScreenH * scale);
            std::vector<u8> pixels((size_t)w * h * 3, 0);
            UI::Surface surface{ pixels.data(), 3, w * 3, UI::PixelFormat::BGR8, w, h };
            UI::Canvas canvas(surface, 0, 0, scale);
            BattleSnapshot snap = g.snap;
            snap.uiStyle = style;
            menu.Draw(canvas, snap);
            FILE *f = std::fopen((std::string(s_previewDir) + "/battle-switch-" + UiStyleName(style) + "-4x.ppm").c_str(), "wb");
            if (f != nullptr)
            {
                std::fprintf(f, "P6\n%d %d\n255\n", (int)w, (int)h);
                for (size_t i = 0; i + 2 < pixels.size(); i += 3)
                {
                    const u8 rgb[3] = { pixels[i + 2], pixels[i + 1], pixels[i] };
                    std::fwrite(rgb, 1, 3, f);
                }
                std::fclose(f);
            }
        }
    // The draw key changes with the look and the cursor (the page is redrawn).
    BattleSnapshot e = g.snap;
    e.uiStyle = UiStyle::Honeycomb;
    const std::string k0 = menu.DrawKey(g.snap);
    CHECK(menu.DrawKey(e) != k0);
    g.Frame(menu, BattleKeys::Down);
    CHECK(menu.DrawKey(g.snap) != k0);
    // (The hi-res staging path is the plugin's own; with the host drawing it records instead.)
    UI::Record::BlockForTest().hostFlags = 0;
    CHECK(HiResScreenSmoke::Run(menu.Area(), menu.Radius(), [&](UI::Canvas &hi) { menu.Draw(hi, g.snap); }));
    UI::Record::BlockForTest().hostFlags = UI::Record::HostDraws;
    // The flag layer: its own area at the top left, drawn inside it only, in both looks.
    for (UiStyle style : { UiStyle::AlolaEdge, UiStyle::Honeycomb })
    {
        BattleSnapshot snap = g.snap;
        snap.uiStyle = style;
        const UI::Rect flag = menu.FlagArea(snap);
        CHECK(flag.w > 0 && flag.x == 0 && flag.y >= 0 && flag.Bottom() <= menu.Area().y);
        CHECK(!menu.FlagKey(snap).empty());
        std::vector<u8> pixels(UI::ScreenW * UI::ScreenH * 3, 0);
        UI::Surface surface{ pixels.data(), 3, UI::ScreenW * 3, UI::PixelFormat::BGR8, UI::ScreenW, UI::ScreenH };
        UI::Canvas canvas(surface);
        menu.DrawFlag(canvas, snap);
        bool outside = false, inside = false;
        for (s32 y = 0; y < UI::ScreenH; y++)
            for (s32 x = 0; x < UI::ScreenW; x++)
            {
                const u8 *p = &pixels[(y * UI::ScreenW + x) * 3];
                const bool ink = p[0] || p[1] || p[2];
                if (ink && (y < flag.y || y >= flag.Bottom() || x >= flag.Right()))
                {
                    if (!outside) std::printf("  flag ink at %d,%d outside %d,%d %dx%d\n", (int)x, (int)y, (int)flag.x, (int)flag.y, (int)flag.w, (int)flag.h);
                    outside = true;
                }
                if (ink) inside = true;
            }
        CHECK(!outside && inside);
        if (s_previewDir)
            WritePreview(pixels, std::string(s_previewDir) + "/battle-switch-flag-" + UiStyleName(style) + ".ppm");
    }
    UI::Record::BlockForTest().hostFlags = 0;
}

// --- Settings: ui_style and switch_prompt parse, and the default file keeps them off ---

static void TestSettings(void)
{
    std::vector<std::string> warnings;
    Settings s = ParseSettings("[battle]\nui_style = honeycomb\nswitch_prompt = on\n", warnings);
    CHECK(warnings.empty() && s.uiStyle == UiStyle::Honeycomb && s.switchPrompt);
    s = ParseSettings("[battle]\nui_style = Alola_Edge\n", warnings);
    CHECK(warnings.empty() && s.uiStyle == UiStyle::AlolaEdge && !s.switchPrompt);
    s = ParseSettings("[battle]\nui_style = e\n", warnings);
    CHECK(s.uiStyle == UiStyle::Honeycomb);
    s = ParseSettings("[battle]\nui_style = f\nswitch_prompt = maybe\n", warnings);
    CHECK(warnings.size() == 2 && s.uiStyle == UiStyle::AlolaEdge && !s.switchPrompt);
    warnings.clear();
    s = ParseSettings(DefaultSettingsText(), warnings);
    CHECK(warnings.empty() && !s.switchPrompt && s.uiStyle == UiStyle::AlolaEdge);
    CHECK(DescribeSettings(s).find("ui_style alola_edge, switch_prompt off") != std::string::npos);
    CHECK(SwitchPromptLook(UiStyle::Current) == SD::Look::D && SwitchPromptLook(UiStyle::Honeycomb) == SD::Look::E);
}

int main(int argc, char **argv)
{
    if (argc > 1)
        s_previewDir = argv[1];
    TestSettings();
    TestRouting();
    TestText();
    TestLayouts();
    TestDrawing();
    if (s_failures != 0)
    {
        std::printf("battle_switch_prompt_test: %d failure(s)\n", s_failures);
        return 1;
    }
    std::printf("battle_switch_prompt_test: ok (routing, text, layout x 2 looks x 2 fonts x 5 languages, drawing)\n");
    return 0;
}
