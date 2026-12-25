#pragma once

#include <cstdint>
#include <string>
#include <utility>
#include <vector>

// Plain C++ only (no libctru / CTRPF), so tests/ can build this on the PC.

namespace OneScreen
{
    // Key bits as the game and CTRPF see them (CTRPluginFramework::Key).
    namespace KeyBits
    {
        const uint32_t A = 1u << 0, B = 1u << 1, Select = 1u << 2, Start = 1u << 3;
        const uint32_t DRight = 1u << 4, DLeft = 1u << 5, DUp = 1u << 6, DDown = 1u << 7;
        const uint32_t R = 1u << 8, L = 1u << 9, X = 1u << 10, Y = 1u << 11;
        const uint32_t ZL = 1u << 14, ZR = 1u << 15;
        const uint32_t CStickRight = 1u << 24, CStickLeft = 1u << 25, CStickUp = 1u << 26, CStickDown = 1u << 27;
        const uint32_t CPadRight = 1u << 28, CPadLeft = 1u << 29, CPadUp = 1u << 30, CPadDown = 1u << 31;
    }

    // Same order as PanelMode, so the two convert with a cast.
    enum class SceneMode : uint8_t { Off, Panel, Full };

    enum class GlyphFamily : uint8_t { ThreeDS, Xbox, PlayStation, Nintendo };
    bool ParseGlyphFamily(const std::string &value, GlyphFamily &out);
    const char *GlyphFamilyName(GlyphFamily family);

    enum class CursorSource : uint8_t { CStick, DPad, CirclePad };
    // World: not a setting; a world's own wash while the player is there (SetWorldTint).
    // Edge: not a setting either; only the field's edge fade ([field] npc_fade, SetEdgeFade).
    enum class ScreenFilter : uint8_t { Off, Warm, Cool, Vignette, World, Edge };
    bool ParseScreenFilter(const std::string &value, ScreenFilter &out);
    const char *ScreenFilterName(ScreenFilter filter);
    ScreenFilter GetScreenFilter(void); // atomic snapshot for the render hook (World while a world tint is set)
    // Stars Deluxe: a full-screen source-over wash, 0xAABBGGRR, in place of the chosen filter
    // while it is set (0: none).
    void SetWorldTint(uint32_t colour);
    // [field] npc_fade: darken the outer `bandPx` columns of each side of the top screen,
    // strongest at the edge (`fade` 1..100; 0 or a band under 2 px: none). Drawn after the chosen
    // filter's quads (none with vignette, which already darkens the edges). From the plugin thread.
    void SetEdgeFade(float bandPx, int fade);
    // Constant TEV colour (R in low byte), and unsqueezed 400x240 rectangles.
    struct FilterQuad { int x, y, w, h; uint32_t colour; };
    uint32_t ScreenFilterQuadCount(ScreenFilter filter);
    FilterQuad ScreenFilterQuad(ScreenFilter filter, uint32_t index);
    enum class SidePanelMode : uint8_t { Off, Battle, Field, Both };
    bool ParseSidePanelMode(const std::string &value, SidePanelMode &out);
    const char *SidePanelModeName(SidePanelMode mode);

    enum class Pillarbox : uint8_t { Tint, Pattern, Off, Blur };
    enum class PanelSize : uint8_t { Half, TwoThirds };
    enum class PanelCorner : uint8_t { BottomRight, BottomLeft, TopRight, TopLeft };
    // Native battle menu look ([battle] layout): Classic is the original
    // column of pills; Bar and Rail are the horizontal layouts (docs/BATTLE-UI.md).
    enum class BattleLayout : uint8_t { Classic, Bar, Rail };
    // The party bar under the player's plate in an HD battle: always, only while choosing a
    // command (it already steps aside during attacks), or never.
    enum class PartyBarMode : uint8_t { Always, Menu, Off };
    const char *PartyBarName(PartyBarMode mode);
    // The battle HUD's size (plates, party bar, command and move menus, toasts): small draws
    // them at 80 %, each toward its own screen corner.
    // Extra Small: owner, 4 Dec.
    enum class BattleSize : uint8_t { Medium, Small, ExtraSmall, Minimal };
    const char *BattleSizeName(BattleSize size);   // "medium", "small", "extra_small", "minimal"
    // Stars Deluxe: the X menu's size (owner, 4 Dec: like Battle Size).
    enum class MenuSize : uint8_t { Medium, Small, Minimal };
    const char *MenuSizeName(MenuSize size);       // "medium", "small", "minimal"

    // Battle/UI Style ([battle] ui_style): the look of the redesigned screens. Current keeps today's
    // look; AlolaEdge is style D, Honeycomb style E (UI/StyleD.hpp). Only the screens built from the
    // D/E mockups read it (the switch prompt).
    enum class UiStyle : uint8_t { Current, AlolaEdge, Honeycomb };
    const char *UiStyleName(UiStyle style);   // "current", "alola_edge", "honeycomb"

    enum class BattleSpeed : uint8_t { Normal, Fast, Instant };
    bool ParseBattleSpeed(const std::string &value, BattleSpeed &out);
    const char *BattleSpeedName(BattleSpeed speed);
    const char *BattleSpeedTitle(BattleSpeed speed);

    struct Settings
    {
        bool         setupShown = false;                // the first-time setup was there (Play or Skip): it never comes by itself again
        uint32_t     panelKey = KeyBits::L | KeyBits::R;   // cycles off / panel / full
        uint32_t     touchKey = KeyBits::ZL;            // cursor touches while held
        uint32_t     mapKey = KeyBits::ZR;              // opens / closes the native map (Screens/Map.hpp)
        uint32_t     pcKey = 0;                         // opens the PC boxes in the field (PcAnywhere.hpp); 0 = none
        uint32_t     photoKey = 0;                      // freeze / hide plugin UI; 0 = none
        uint32_t     saveKey = KeyBits::R | KeyBits::Y; // Stars Deluxe: quick save with a top-screen notice (0 = none)
        GlyphFamily glyphs = GlyphFamily::ThreeDS;
        CursorSource cursorSource = CursorSource::CStick;
        uint32_t     cursorSpeed = 6;                   // pixels per frame once the stick has been held a while
        PanelSize    panelSize = PanelSize::Half;
        PanelCorner  panelCorner = PanelCorner::BottomRight;
        bool         autoPanel = true;                 // Stars Deluxe: scenes with no native screen show the (HD) panel
        ScreenFilter filter = ScreenFilter::Off;
        Pillarbox    pillarbox = Pillarbox::Tint;
        SidePanelMode sidePanels = SidePanelMode::Off;
        float        fieldFov = 1.0f;                  // overworld fovy multiplier, 0.8..1.5
        // [field] (FieldNpcRules.hpp): pop-in at the edges of the widened field view.
        float        npcRadius = 0.0f;                 // npc_radius: 0 off (default), 1.0..1.25 (on = 1.10)
        int          npcFade = 0;                      // npc_fade: 0 off (default), 1..100 (on = 60)
        bool         edgeBlur = true;                  // edge_blur = off: skip the game's screen-edge blur (experimental, opt-in)
        bool         fps60PlayerSteady = false;        // fps60_player = steady: the player's limbs at 30 Hz too (no 60 fps glitches)
        bool         fps60 = true;                     // Stars Deluxe: 60 fps while free-roaming (needs the
                                                       // emulator's CPU clock at 200%, the app's default)
        bool         outlines = false;                 // Stars Deluxe: the game's black model edge lines (off: removed)
        float        aspect = 16.0f / 9.0f;            // Stars Deluxe: 16:9 by default (0: original camera)
        BattleLayout battleLayout = BattleLayout::Bar;   // Stars Deluxe: compact command strip
        PartyBarMode partyBar = PartyBarMode::Menu;      // Stars Deluxe: only while choosing a command
        BattleSize   battleSize = BattleSize::Small;   // Medium until 17 Dec (MigrateOldBattleSizeDefault)
        MenuSize     menuSize = MenuSize::Medium;
        bool         crystalOnix = true;            // shiny Onix as crystal (the emulator's built-in recolour), owner, 5 Dec
        bool         whiteGengar = true;            // shiny Gengar in white after hex (6hex) (built-in recolour), owner, 6 Dec
        bool         blueDragonite = true;          // shiny Dragonite in baby blue (built-in recolour), owner, 6 Dec
        bool         lavenderSlowpoke = true;       // shiny Slowpoke in lavender after hex (built-in recolour), owner, 6 Dec
        bool         purpleGarchomp = true;         // shiny Garchomp in purple after hex (built-in recolour), owner, 6 Dec
        uint8_t      rotomStyle = 0;                // Rotom pop-up: 0 the game's own Rotom Dex art, 1 vector, 2 pixel (owner, 5 Dec)
        bool         reducedMotion = false;         // menu_motion = reduced or off: screens open with a plain fade, no zoom (owner, 13 Dec)
        uint8_t      menuMotion = 0;                // menu_motion: 0 full, 1 reduced, 2 off (the screens' entrances, UI/Entrance.hpp; off: no fade either); reducedMotion = menuMotion != 0
        bool         tolerantChecks = true;         // [display] tolerant_checks: the Plaza / Pelago / Ride Pager / Mega-Z-Burst screen checks accept scaled, filtered screens and use game state where it exists (Z list, held item, learned Pager flag); off = the exact 1x pixels, as before
        bool         gameFont = false;              // ui_font = nunito/original: HD screens in the game's own font (owner 17 Dec; default Nunito)
        bool         follower = false;              // follower = on/off: the party's lead follows you (owner 17 Dec: off by default until followers are signed off)
        bool         followerSafety = true;         // follower_safety: undo stale follower flags, Festival Plaza back-off
        bool         followerBall = false;          // follower_ball: into its ball before a lead change, out of it on every appearance
        bool         followerSkipFainted = false;   // follower_fainted = walk/skip: skip a fainted lead
        uint8_t      cutsceneSkip = 0;              // cutscene_skip: 0 hold Y, 1 press Y (accessibility), 2 off (owner, 13 Dec)
        char         language[12] = {};             // our menus' language: "" follows the game (Lang.hpp)
        bool         quickReset = true;             // soft reset straight back to Continue (TitleScreen)
        unsigned     shinyOdds = 4096;              // shiny odds per roll: 1 in this (ShinyOdds.hpp)
        uint8_t      ultraSpace = 0;                // Ultra Space legendaries / UBs: 0 mixed, 1 Ultra Sun only, 2 Ultra Moon only (Encounters)
        bool         wildExtras = false;            // a sprinkle of Pokémon Ultra Sun has no wild slot for, and every region's starters (WildExtras)
        bool         instantText = false;
        // The redesigned Options / Stars menu. ui_style: 0 current, 1 D (Alola Edge),
        // 2 E (Hau'oli Honeycomb); screens without a current look of their own (the new menus) draw D for
        // "current". ui_font is gameFont above (one key, one field).
        // The menus' ui_style and [battle] ui_style are one key and this one field
        // (same 0 / 1 / 2 values); the Options row and the battle screens both read it.
        UiStyle      uiStyle = UiStyle::AlolaEdge;      // ui_style: d (alola_edge, the default), honeycomb (e) or current
        bool         opponentParty = false;          // opponent_party: the other Trainer's party in battle (off)
        bool         switchPrompt = false;              // switch_prompt: the HD "Will you switch your Pokemon?" (off until tested on a device)
        // [battle] fast_input (the HD battle menu taps the game's menu as soon as it
        // is input-ready; default off for A/B on a device) and the menu objects' input-ready bytes,
        // "OFFSET=VALUE" or "OFFSET&MASK=VALUE" (Screens/BattleFastInput.hpp; empty: not known yet,
        // the old still-frame wait decides).
        bool         fastInput = false;
        std::string  fastReadyCommand, fastReadyMoves;
        BattleSpeed  battleMessages = BattleSpeed::Normal;
        BattleSpeed  battleBars = BattleSpeed::Normal;
        // [perf] (PerfGate.hpp): skip framebuffer reads nothing uses. On: each read makes the
        // emulator fetch that screen from the GPU and wait for it, every frame, walking included.
        bool         probeGate = true;              // probe_gate = on: bottom-screen probes only where used
        bool         blackGate = true;              // black_check = gated: battle fade check only with a battle layer up
        bool         battleGate = true;             // battle_gate = on: in battle, both only when they can matter

        // Mode per scene ID (SceneModule() names). Later entries win.
        // "FieldRo.xmenu" is the X menu overlay inside FieldRo; "default" is
        // any scene not listed.
        std::vector<std::pair<std::string, SceneMode>> scenes = {
            { "TitleMenu",     SceneMode::Off },
            { "FieldRo",       SceneMode::Off },
            { "FieldRo.xmenu", SceneMode::Panel },
            { "Zukan",         SceneMode::Panel },
            { "Battle",        SceneMode::Panel },
            { "main:00647FCC", SceneMode::Full },     // Party
            { "main:006488C8", SceneMode::Panel },    // Bag
            { "Status",        SceneMode::Panel },    // Pokémon summary
            { "Box",           SceneMode::Full },     // PC boxes
            { "TownMap",       SceneMode::Full },
            { "TrainerPass",   SceneMode::Panel },
            { "Config",        SceneMode::Full },     // Options
            { "Kawaigari",     SceneMode::Full },     // Pokémon Refresh
            { "WazaOshie",     SceneMode::Full },     // teaching a move outside battle (TM)
            { "Evolution",     SceneMode::Off },      // nothing on its touch screen (B still cancels)
            { "LunaSolDive",   SceneMode::Off },      // Ultra Warp Ride: the ride is on the top screen
            { "LangSelect",    SceneMode::Off },      // first boot: the language list is on the top screen
            { "HeroSelect",    SceneMode::Off },      // new game: the looks and Yes/No are on the top screen
            { "BattleVideoPlayer", SceneMode::Panel },
            // Top-screen moments with nothing to do on the touch screen: no window over them.
            { "EggHatching",   SceneMode::Off },
            { "DendouDemo",    SceneMode::Off },      // Hall of Fame
            { "EndRoll",       SceneMode::Off },      // credits
            { "Staffroll",     SceneMode::Off },
            // Played on the top screen with controls on the touch screen: those in the corner.
            { "MantainSurf",   SceneMode::Panel },    // Mantine Surf
            { "Finder",        SceneMode::Panel },    // Poké Finder
            { "FinderStudioCapture", SceneMode::Panel },  // Photo Club camera
            { "MyAlbum",       SceneMode::Panel },    // Photo Album: the photo is on the top screen; a large window hid most of it
            { "BattleRoyalResult", SceneMode::Off },  // the standings are on the top screen; its touch screen is only water
            { "GameOver",      SceneMode::Off },      // blacking out: a black screen; as "default" its panel stayed over the Pokémon Center
            { "default",       SceneMode::Full },
        };
    };

    // Tolerant INI parse: `;` / `#` comments, any whitespace, case-insensitive
    // names, unknown keys and bad values skipped. Anything skipped is added to
    // `warnings` as "line N: ...". Missing keys keep their defaults.
    Settings ParseSettings(const std::string &text, std::vector<std::string> &warnings);

    // Shared by [display] field_fov and the live command.
    // Finite 0.8..1.5 inclusive; invalid input leaves out unchanged.
    bool ParseFieldFov(const std::string &value, float &out);

    // Shared by [display] aspect and the live command. 0/off, positive finite
    // floats, 16:9 and 21:9; invalid input leaves out unchanged.
    bool ParseAspect(const std::string &value, float &out);

    // The commented file written when /usum-onescreen.ini is missing. Parses
    // back to Settings{} with no warnings.
    std::string DefaultSettingsText(void);

    // Mode for `scene`; `xmenuOpen` selects FieldRo.xmenu inside FieldRo.
    SceneMode ModeForScene(const Settings &settings, const std::string &scene, bool xmenuOpen);
    // True if the [scenes] list names this scene (not just the "default" fallback).
    bool SceneListed(const Settings &settings, const std::string &scene);

    // Up, down, left, right key bits for the cursor source.
    void CursorKeys(CursorSource source, uint32_t &up, uint32_t &down, uint32_t &left, uint32_t &right);

    // "ZR", "L+R"; "none" for 0.
    std::string KeysToString(uint32_t keys);
    const char *SceneModeName(SceneMode mode);

    // Short multi-line summary for the plugin menu and the log.
    std::string DescribeSettings(const Settings &settings);

    // The settings in use. Set once at boot (and on reload from the menu).
    const Settings &GetSettings(void);
    void SetSettings(const Settings &settings);
}
