# Host tests for the pure parts of the plugin. Needs a PC C++17 compiler:
#   make -C tests            (MSYS2 / WSL / Linux g++)
#   make -C tests CXX=clang++
# MSVC: cl /std:c++17 /EHsc /I ..\Includes settings_test.cpp ..\Sources\Settings.cpp ..\Sources\SettingsFile.cpp
# sigscan_test.py needs Python 3.9+ (Windows: PYTHON="py -3"); pass
# CODE_BIN=<Ultra Sun v1.2 code.bin> to also run the real and shifted-copy checks.
CXX      ?= g++
CXXFLAGS := -std=c++17 -Wall -Wextra -Werror -I ../Includes
ifeq ($(OS),Windows_NT)
CXXFLAGS += -D_CRT_SECURE_NO_WARNINGS
endif
# Leaves out what a test doesn't use: Apple's linker has its own word for it.
ifeq ($(shell uname -s 2>/dev/null),Darwin)
UNUSED_OUT := -Wl,-dead_strip
else
UNUSED_OUT := -Wl,--gc-sections
endif
OUT      := build
PYTHON   ?= python3
CODE_BIN ?=

TESTS    := $(OUT)/record_test $(OUT)/photo_mode_test $(OUT)/quick_save_test $(OUT)/image_test $(OUT)/hires_test $(OUT)/band_column_test $(OUT)/layer_runs_test $(OUT)/pillarbox_test $(OUT)/input_capture_test $(OUT)/settings_test $(OUT)/settings_file_test $(OUT)/ui_host_test $(OUT)/party_data_test $(OUT)/action_queue_test $(OUT)/xmenu_test $(OUT)/battle_menu_test $(OUT)/battle_fast_input_test $(OUT)/keyboard_test $(OUT)/pokedex_test $(OUT)/native_screens_test $(OUT)/bag_test $(OUT)/map_test $(OUT)/party_menu_test $(OUT)/boxes_test $(OUT)/field_settle_test $(OUT)/answer_tap_test $(OUT)/follower_rules_test $(OUT)/catch_scenes_test $(OUT)/pc_anywhere_test $(OUT)/move_learn_test $(OUT)/rotom_prompt_test $(OUT)/theme_test $(OUT)/screen_buffer_test $(OUT)/poke_icons_test $(OUT)/festival_plaza_test $(OUT)/screen_match_test $(OUT)/scaled_checks_test $(OUT)/pelago_test $(OUT)/side_panels_test $(OUT)/battle_widescreen_test $(OUT)/field_fov_test $(OUT)/zmove_text_test
TESTS += $(OUT)/online_plaza_test $(OUT)/online_screens_test $(OUT)/online_battle_draw_test $(OUT)/online_flow_test
TESTS += $(OUT)/learner_pick_test
TESTS += $(OUT)/settings_view_test
TESTS += $(OUT)/online_gaps_test
TESTS += $(OUT)/battle_switch_prompt_test
TESTS += $(OUT)/battle_switch_prompt_test $(OUT)/battle_hud_test
TESTS += $(OUT)/cutscene_rules_test

.DEFAULT_GOAL := all

TESTS += $(OUT)/party_styled_test
TESTS += $(OUT)/summary_styled_test $(OUT)/bag_styled_test $(OUT)/boxes_styled_test $(OUT)/dex_styled_test $(OUT)/battle_panel_styled_test $(OUT)/move_learn_styled_test $(OUT)/move_info_styled_test $(OUT)/battle_next_styled_test $(OUT)/level_up_styled_test $(OUT)/caught_styled_test $(OUT)/strip_styled_test $(OUT)/notice_styled_test $(OUT)/game_helper_styled_test $(OUT)/choice_styled_test $(OUT)/talk_styled_test $(OUT)/layer_boxes_test
TESTS += $(OUT)/ride_pager_test $(OUT)/ride_styled_test
TESTS += $(OUT)/fps60_pace_test
$(OUT)/fps60_pace_test: fps60_pace_test.cpp ../Includes/Fps60Pace.hpp
	@mkdir -p $(OUT)
	$(CXX) $(CXXFLAGS) fps60_pace_test.cpp -o $@


TESTS += $(OUT)/perf_gate_test
TESTS += $(OUT)/shadow_gate_test
$(OUT)/shadow_gate_walk.inc: cut.py ../Sources/UI/GpuQuad.cpp
	@mkdir -p $(OUT)
	$(PYTHON) -I cut.py ../Sources/UI/GpuQuad.cpp "^    static constexpr u32 RegCount" "^    static void ProcessListHook" > $@
$(OUT)/shadow_gate_test: shadow_gate_test.cpp $(OUT)/shadow_gate_walk.inc ../Includes/UI/ShadowGate.hpp
	$(CXX) $(CXXFLAGS) shadow_gate_test.cpp -o $@

$(OUT)/perf_gate_test: perf_gate_test.cpp ../Sources/PerfGate.cpp ../Includes/PerfGate.hpp $(SETTINGS_SRCS) $(SETTINGS_HDRS)
	@mkdir -p $(OUT)
	$(CXX) $(CXXFLAGS) perf_gate_test.cpp ../Sources/PerfGate.cpp $(SETTINGS_SRCS) -o $@
perf_gate_run: $(OUT)/perf_gate_test
	./$(OUT)/perf_gate_test

# A probe the gate skips leaves no stale result: the shipped Actions.cpp, the game stubbed (actions_host).
PROBE_STALE_SRCS := ../Sources/PerfGate.cpp ../Sources/ScreenMatch.cpp ../Sources/BattlePowerProbe.cpp ../Sources/ActionQueue.cpp
TESTS += $(OUT)/probe_stale_test
run: probe_stale_run
probe_stale_run: $(OUT)/probe_stale_test
	./$(OUT)/probe_stale_test
$(OUT)/probe_stale_test: probe_stale_test.cpp actions_host/CTRPluginFramework.hpp stubs/3ds.h ../Sources/Actions.cpp $(PROBE_STALE_SRCS) $(wildcard ../Includes/*.hpp ../Includes/Screens/*.hpp ../Includes/UI/*.hpp)
	@mkdir -p $(OUT)
	$(CXX) $(CXXFLAGS) -I actions_host -I stubs probe_stale_test.cpp $(PROBE_STALE_SRCS) -o $@
RIDE_PAGER_PREVIEW := $(OUT)/ride-pager-preview.ppm
TESTS += $(OUT)/blur_test $(OUT)/filter_test
TESTS += $(OUT)/title_styled_test

$(OUT)/filter_test: filter_test.cpp ../Sources/Settings.cpp ../Sources/SettingsFile.cpp ../Includes/Settings.hpp ../Includes/SettingsFile.hpp
	@mkdir -p $(OUT)
	$(CXX) $(CXXFLAGS) filter_test.cpp $(SETTINGS_SRCS) -o $@

$(OUT)/blur_test: blur_test.cpp ../Includes/UI/ColumnMapping.hpp ../Includes/UI/QuadLayout.hpp ../Includes/UI/Raster.hpp ../Includes/Settings.hpp
	@mkdir -p $(OUT)
	$(CXX) $(CXXFLAGS) blur_test.cpp -o $@
TESTS += $(OUT)/panel_command_test

$(OUT)/panel_host.hpp: panel_command_test.py panel_host_stubs.hpp ../Sources/Panel.cpp ../Includes/Framebuffer.hpp
	$(PYTHON) -I panel_command_test.py --generate $@

$(OUT)/panel_command_test: panel_command_test.cpp $(OUT)/panel_host.hpp $(wildcard ../Includes/UI/*.hpp) ../Includes/Settings.hpp
	$(CXX) $(CXXFLAGS) -Wno-unused-function panel_command_test.cpp -o $@

$(OUT)/hires_test: hires_test.cpp ../Sources/UI/Raster.cpp ../Sources/UI/Record.cpp ../Sources/UI/Text.cpp ../Sources/UI/Font.cpp ../Sources/UI/Layer.cpp $(wildcard ../Includes/UI/*.hpp)
	@mkdir -p $(OUT)
	$(CXX) $(CXXFLAGS) hires_test.cpp ../Sources/UI/Raster.cpp ../Sources/UI/Record.cpp ../Sources/UI/Text.cpp ../Sources/UI/Font.cpp ../Sources/UI/Layer.cpp $(SETTINGS_SRCS) -o $@

$(OUT)/record_test: record_test.cpp ../Sources/UI/Raster.cpp ../Sources/UI/Record.cpp $(wildcard ../Includes/UI/*.hpp)
	@mkdir -p $(OUT)
	$(CXX) $(CXXFLAGS) record_test.cpp ../Sources/UI/Raster.cpp ../Sources/UI/Record.cpp -o $@

$(OUT)/image_test: image_test.cpp ../Sources/UI/Raster.cpp ../Sources/UI/Record.cpp $(wildcard ../Includes/UI/*.hpp)
	@mkdir -p $(OUT)
	$(CXX) $(CXXFLAGS) image_test.cpp ../Sources/UI/Raster.cpp ../Sources/UI/Record.cpp -o $@

all: run

$(OUT)/band_column_test: band_column_test.cpp ../Sources/UI/Layer.cpp ../Sources/UI/Raster.cpp ../Sources/UI/Record.cpp $(wildcard ../Includes/UI/*.hpp) ../Includes/Settings.hpp
	@mkdir -p $(OUT)
	$(CXX) $(CXXFLAGS) band_column_test.cpp ../Sources/UI/Layer.cpp ../Sources/UI/Raster.cpp ../Sources/UI/Record.cpp $(SETTINGS_SRCS) -o $@

$(OUT)/layer_runs_test: layer_runs_test.cpp ../Includes/UI/LayerRuns.hpp
	@mkdir -p $(OUT)
	$(CXX) $(CXXFLAGS) layer_runs_test.cpp -o $@

$(OUT)/input_capture_test: input_capture_test.cpp ../Sources/InputCapture.cpp ../Includes/InputCapture.hpp
	@mkdir -p $(OUT)
	$(CXX) $(CXXFLAGS) input_capture_test.cpp ../Sources/InputCapture.cpp -o $@

$(OUT)/answer_tap_test: answer_tap_test.cpp ../Includes/Screens/AnswerTap.hpp
	@mkdir -p $(OUT)
	$(CXX) $(CXXFLAGS) answer_tap_test.cpp -o $@

$(OUT)/cutscene_rules_test: cutscene_rules_test.cpp ../Includes/CutsceneRules.hpp
	@mkdir -p $(OUT)
	$(CXX) $(CXXFLAGS) cutscene_rules_test.cpp -o $@
run: cutscene_rules_run
cutscene_rules_run: $(OUT)/cutscene_rules_test
	./$(OUT)/cutscene_rules_test

$(OUT)/follower_rules_test: follower_rules_test.cpp ../Includes/FollowerRules.hpp
	@mkdir -p $(OUT)
	$(CXX) $(CXXFLAGS) follower_rules_test.cpp -o $@

$(OUT)/field_settle_test: field_settle_test.cpp ../Includes/FieldSettle.hpp
	@mkdir -p $(OUT)
	$(CXX) $(CXXFLAGS) field_settle_test.cpp -o $@

TESTS += $(OUT)/wild_extras_test
$(OUT)/wild_extras_test: wild_extras_test.cpp ../Includes/WildExtras.hpp ../Sources/WildExtras.cpp
	@mkdir -p $(OUT)
	$(CXX) $(CXXFLAGS) wild_extras_test.cpp ../Sources/WildExtras.cpp -o $@


TESTS += $(OUT)/panel_wait_test
$(OUT)/panel_wait_test: panel_wait_test.cpp ../Includes/PanelWait.hpp
	@mkdir -p $(OUT)
	$(CXX) $(CXXFLAGS) panel_wait_test.cpp -o $@

$(OUT)/catch_scenes_test: catch_scenes_test.cpp ../Includes/CatchScenes.hpp
	@mkdir -p $(OUT)
	$(CXX) $(CXXFLAGS) catch_scenes_test.cpp -o $@


SETTINGS_SRCS := ../Sources/Settings.cpp ../Sources/SettingsFile.cpp
SETTINGS_HDRS := ../Includes/Settings.hpp ../Includes/SettingsFile.hpp

$(OUT)/photo_mode_test: photo_mode_test.cpp ../Sources/PhotoMode.cpp ../Includes/PhotoMode.hpp ../Includes/LinkGuard.hpp ../Sources/InputCapture.cpp ../Includes/InputCapture.hpp ../Includes/PcAnywhereRules.hpp $(SETTINGS_SRCS) $(SETTINGS_HDRS)
	@mkdir -p $(OUT)
	$(CXX) $(CXXFLAGS) photo_mode_test.cpp ../Sources/PhotoMode.cpp ../Sources/InputCapture.cpp $(SETTINGS_SRCS) -o $@


$(OUT)/hires_test $(OUT)/band_column_test: $(SETTINGS_SRCS) $(SETTINGS_HDRS)

$(OUT)/quick_save_test: quick_save_test.cpp ../Sources/QuickSaveFlow.cpp ../Includes/QuickSaveRules.hpp ../Includes/PcAnywhereRules.hpp ../Sources/ActionQueue.cpp ../Includes/ActionQueue.hpp $(SETTINGS_SRCS) $(SETTINGS_HDRS)
	@mkdir -p $(OUT)
	$(CXX) $(CXXFLAGS) quick_save_test.cpp ../Sources/QuickSaveFlow.cpp ../Sources/ActionQueue.cpp $(SETTINGS_SRCS) -o $@

# What a player reads when photo mode doesn't start: no English reason from the log.
TESTS += $(OUT)/refusal_notice_test
run: refusal_notice_run
refusal_notice_run: $(OUT)/refusal_notice_test
	./$(OUT)/refusal_notice_test
$(OUT)/refusal_notice_photo.inc: cut.py ../Sources/PhotoMode.cpp
	@mkdir -p $(OUT)
	$(PYTHON) -I cut.py ../Sources/PhotoMode.cpp "^    static std::string s_log;" "^    static PhotoSafety Safety" > $(OUT)/refusal_notice_photo_log.inc
	$(PYTHON) -I cut.py ../Sources/PhotoMode.cpp "^        if .[*]why." "^        const u32 capture" > $(OUT)/refusal_notice_photo_paused.inc
	$(PYTHON) -I cut.py ../Sources/PhotoMode.cpp "^        if .!primed" "^        PhotoEnter" >> $(OUT)/refusal_notice_photo_paused.inc
	mv $(OUT)/refusal_notice_photo_paused.inc $@
$(OUT)/refusal_notice_test: refusal_notice_test.cpp $(OUT)/refusal_notice_photo.inc ../Sources/Lang.cpp stubs/CTRPluginFramework.hpp $(SETTINGS_SRCS) $(SETTINGS_HDRS) $(wildcard ../lang/*.json)
	@mkdir -p $(OUT)
	$(CXX) $(CXXFLAGS) -I stubs refusal_notice_test.cpp ../Sources/Lang.cpp $(SETTINGS_SRCS) -o $@

$(OUT)/pc_anywhere_test: pc_anywhere_test.cpp ../Includes/PcAnywhereRules.hpp $(SETTINGS_SRCS) $(SETTINGS_HDRS)
	@mkdir -p $(OUT)
	$(CXX) $(CXXFLAGS) pc_anywhere_test.cpp $(SETTINGS_SRCS) -o $@

$(OUT)/zmove_text_test: zmove_text_test.cpp ../Includes/Screens/ZMoveText.hpp
	@mkdir -p $(OUT)
	$(CXX) $(CXXFLAGS) zmove_text_test.cpp -o $@

$(OUT)/field_fov_test: field_fov_test.cpp ../Includes/Widescreen.hpp ../Includes/PcAnywhereRules.hpp $(SETTINGS_SRCS) $(SETTINGS_HDRS)
	@mkdir -p $(OUT)
	$(CXX) $(CXXFLAGS) field_fov_test.cpp $(SETTINGS_SRCS) -o $@
# MSVC: cl /nologo /std:c++17 /EHsc /W4 /WX /I ../Includes field_fov_test.cpp ../Sources/Settings.cpp ../Sources/SettingsFile.cpp /Fe:build/field_fov_test.exe /Fo:build/
# field pop-in, [field] npc_radius / npc_fade (FieldNpcRules.hpp): settings, the
# view math, the camera-aspect mirror, the edge fade, and a walk-through sim of the heap guard.
TESTS += $(OUT)/field_npc_test
$(OUT)/field_npc_test: field_npc_test.cpp ../Includes/FieldNpcRules.hpp ../Includes/Widescreen.hpp ../Includes/PcAnywhereRules.hpp $(SETTINGS_SRCS) $(SETTINGS_HDRS)
	@mkdir -p $(OUT)
	$(CXX) $(CXXFLAGS) field_npc_test.cpp $(SETTINGS_SRCS) -o $@

# The redesigned Options / Stars menu model.
TESTS += $(OUT)/win_shape_test
$(OUT)/win_shape_test: win_shape_test.cpp ../Sources/SettingsMenu.cpp ../Sources/UI/Raster.cpp ../Sources/UI/Record.cpp ../Includes/SettingsMenu.hpp $(SETTINGS_SRCS) $(SETTINGS_HDRS) $(wildcard ../Includes/UI/*.hpp)
	@mkdir -p $(OUT)
	$(CXX) $(CXXFLAGS) win_shape_test.cpp ../Sources/SettingsMenu.cpp ../Sources/UI/Raster.cpp ../Sources/UI/Record.cpp $(SETTINGS_SRCS) -o $@
TESTS += $(OUT)/settings_menu_test
$(OUT)/settings_menu_test: settings_menu_test.cpp ../Sources/SettingsMenu.cpp ../Includes/SettingsMenu.hpp $(SETTINGS_SRCS) $(SETTINGS_HDRS)
	@mkdir -p $(OUT)
	$(CXX) $(CXXFLAGS) settings_menu_test.cpp ../Sources/SettingsMenu.cpp $(SETTINGS_SRCS) -o $@

$(OUT)/settings_test: settings_test.cpp $(SETTINGS_SRCS) $(SETTINGS_HDRS) ../Includes/FastTextPatches.hpp
	@mkdir -p $(OUT)
	$(CXX) $(CXXFLAGS) settings_test.cpp $(SETTINGS_SRCS) -o $@

TESTS += $(OUT)/command_file_test
run: command_file_run
command_file_run: $(OUT)/command_file_test
	./$(OUT)/command_file_test
$(OUT)/command_file.inc: ../Sources/main.cpp cut.py
	@mkdir -p $(OUT)
	$(PYTHON) cut.py $< 'static const char .CommandPath' '^$$' > $@
	$(PYTHON) cut.py $< 'static void PollCommands' '^    }' >> $@
	echo '    }' >> $@
$(OUT)/command_file_test: command_file_test.cpp $(OUT)/command_file.inc
	$(CXX) $(CXXFLAGS) command_file_test.cpp -o $@
.PHONY: command_file_run

TESTS += $(OUT)/settings_safe_test
run: settings_safe_run
settings_safe_run: $(OUT)/settings_safe_test
	./$(OUT)/settings_safe_test
$(OUT)/settings_safe.inc: ../Sources/main.cpp cut.py
	@mkdir -p $(OUT)
	grep '^#include "SafeFile.hpp"' $< > $(OUT)/settings_safe_head.inc || true
	awk '/^    static bool s_settingsInUse/ { a = 1 } a && /^        std::vector<std::string> warnings;/ { print "        s_loaded = text;"; print "        return fromFile;"; print "    }"; exit } a { print }' $< > $@
	$(PYTHON) -I cut.py $< "^    static bool s_unsaved" "^    // Menu entry and .battlelayout NAME" >> $@
	$(PYTHON) -I cut.py $< "^        case SM::Quick::File" "^        default: break;" > $(OUT)/settings_safe_tile.inc
$(OUT)/settings_safe_test: settings_safe_test.cpp $(OUT)/settings_safe.inc $(wildcard ../Includes/SafeFile.hpp) $(SETTINGS_SRCS) $(SETTINGS_HDRS)
	@mkdir -p $(OUT)
	$(CXX) $(CXXFLAGS) -I safe_stub settings_safe_test.cpp $(SETTINGS_SRCS) -o $@
$(OUT)/settings_file_test: settings_file_test.cpp $(SETTINGS_SRCS) $(SETTINGS_HDRS)
	@mkdir -p $(OUT)
	$(CXX) $(CXXFLAGS) settings_file_test.cpp $(SETTINGS_SRCS) -o $@

$(OUT)/action_queue_test: action_queue_test.cpp ../Sources/ActionQueue.cpp ../Includes/ActionQueue.hpp ../Includes/Layouts.hpp
	@mkdir -p $(OUT)
	$(CXX) $(CXXFLAGS) action_queue_test.cpp ../Sources/ActionQueue.cpp -o $@

$(OUT)/party_data_test: party_data_test.cpp ../Sources/PartyData.cpp ../Includes/PartyData.hpp
	@mkdir -p $(OUT)
	$(CXX) $(CXXFLAGS) party_data_test.cpp ../Sources/PartyData.cpp -o $@

UI_SRCS  := $(SETTINGS_SRCS) $(addprefix ../Sources/UI/,Raster.cpp Record.cpp Text.cpp Font.cpp Layer.cpp Icons.cpp Glyphs.cpp Demo.cpp) icon_service_stub.cpp lang_stub.cpp
UI_HDRS  := $(wildcard ../Includes/UI/*.hpp) ../Includes/Settings.hpp
PREVIEW  := ../analysis/private/ui-demo.png
XMENU_PREVIEW := ../analysis/private/xmenu-preview.ppm
KEYBOARD_PREVIEW := ../analysis/private/keyboard-preview.ppm
DEX_PREVIEW := ../analysis/private/pokedex-preview
BAG_PREVIEW := ../analysis/private/bag-preview.ppm

$(OUT)/xmenu_test: xmenu_test.cpp ../Sources/Screens/XMenuGrid.cpp ../Includes/Screens/XMenuGrid.hpp                    ../Sources/ActionQueue.cpp ../Includes/ActionQueue.hpp ../Includes/Layouts.hpp $(UI_SRCS) $(UI_HDRS)
	@mkdir -p $(OUT)
	$(CXX) $(CXXFLAGS) xmenu_test.cpp ../Sources/Screens/XMenuGrid.cpp ../Sources/ActionQueue.cpp $(THEME_SRCS) $(UI_SRCS) -o $@

$(OUT)/keyboard_test: keyboard_test.cpp ../Sources/Screens/KeyboardGrid.cpp ../Includes/Screens/KeyboardGrid.hpp                     ../Sources/ActionQueue.cpp ../Includes/ActionQueue.hpp ../Includes/Layouts.hpp $(UI_SRCS) $(UI_HDRS)
	@mkdir -p $(OUT)
	$(CXX) $(CXXFLAGS) keyboard_test.cpp ../Sources/Screens/KeyboardGrid.cpp ../Sources/ActionQueue.cpp $(THEME_SRCS) $(UI_SRCS) -o $@

$(OUT)/pokedex_test: pokedex_test.cpp ../Sources/Screens/PokedexList.cpp ../Includes/Screens/PokedexList.hpp $(UI_SRCS) $(UI_HDRS)
	@mkdir -p $(OUT)
	$(CXX) $(CXXFLAGS) pokedex_test.cpp ../Sources/Screens/PokedexList.cpp $(THEME_SRCS) $(UI_SRCS) -o $@

SCREEN_SRCS := $(addprefix ../Sources/Screens/,NativeScreen.cpp Options.cpp TrainerPassport.cpp PassportStyled.cpp BattleVideo.cpp VideoStyled.cpp)
SCREEN_HDRS := $(addprefix ../Includes/Screens/,NativeScreen.hpp Options.hpp TrainerPassport.hpp PassportStyled.hpp BattleVideo.hpp VideoStyled.hpp MenuParts.hpp)
SCREEN_PREVIEWS := ../analysis/private

BAG_SRCS := $(addprefix ../Sources/UI/,GameAssets.cpp Theme.cpp) ../Sources/RomfsText.cpp ../Sources/PartyData.cpp

$(OUT)/bag_test: bag_test.cpp ../Sources/Screens/BagList.cpp ../Sources/Screens/PartyMenu.cpp ../Includes/Screens/BagList.hpp ../Includes/Screens/BagRead.hpp ../Includes/Party.hpp stubs/3ds/types.h $(BAG_SRCS)                   ../Sources/ActionQueue.cpp ../Includes/ActionQueue.hpp ../Includes/Layouts.hpp $(UI_SRCS) $(UI_HDRS)
	@mkdir -p $(OUT)
	$(CXX) $(CXXFLAGS) -I stubs bag_test.cpp ../Sources/Screens/BagList.cpp ../Sources/ActionQueue.cpp ../Sources/Screens/PartyMenu.cpp $(BAG_SRCS) $(UI_SRCS) -o $@
MAP_PREVIEW := ../analysis/private/map-preview.ppm
PLACE_GARC  ?= ../analysis/private/romfs-base/a/0/3/2

# PLACE_GARC: the user's own English text GARC (a/0/3/2), for the real
# place-name check; skipped if missing (CI).
TESTS += $(OUT)/map_styled_test

MAP_SRCS := ../Sources/Screens/MapView.cpp ../Sources/UI/GameAssets.cpp ../Sources/UI/Theme.cpp ../Sources/RomfsText.cpp ../Sources/PartyData.cpp

$(OUT)/map_test: map_test.cpp $(MAP_SRCS) ../Includes/Screens/MapView.hpp ../Includes/Where.hpp ../Includes/RomfsText.hpp ../Includes/PartyData.hpp $(UI_SRCS) $(UI_HDRS)
	@mkdir -p $(OUT)
	$(CXX) $(CXXFLAGS) map_test.cpp $(MAP_SRCS) $(UI_SRCS) -o $@

PARTY_PREVIEW := ../analysis/private/party-preview.ppm ../analysis/private/summary-preview.ppm

PARTY_THEME := ../Sources/UI/GameAssets.cpp ../Sources/UI/Theme.cpp ../Sources/RomfsText.cpp ../Sources/PartyData.cpp
$(OUT)/party_menu_test: party_menu_test.cpp ../Sources/Screens/PartyMenu.cpp ../Includes/Screens/PartyMenu.hpp                         ../Sources/ActionQueue.cpp ../Includes/ActionQueue.hpp ../Includes/Layouts.hpp $(PARTY_THEME) $(UI_SRCS) $(UI_HDRS)
	@mkdir -p $(OUT)
	$(CXX) $(CXXFLAGS) party_menu_test.cpp ../Sources/Screens/PartyMenu.cpp ../Sources/ActionQueue.cpp $(PARTY_THEME) $(UI_SRCS) -o $@

BOXES_PREVIEW := ../analysis/private/boxes-preview.ppm

BOXES_SRCS := ../Sources/BoxData.cpp ../Sources/PartyData.cpp ../Sources/Screens/BoxesGrid.cpp ../Sources/ActionQueue.cpp $(addprefix ../Sources/UI/,GameAssets.cpp Theme.cpp PokeIcons.cpp) ../Sources/RomfsText.cpp
BOXES_HDRS := ../Includes/UI/PokeIcons.hpp ../Includes/BoxData.hpp ../Includes/PartyData.hpp ../Includes/Screens/BoxesGrid.hpp ../Includes/ActionQueue.hpp ../Includes/Layouts.hpp

ICONS_SRCS := $(addprefix ../Sources/UI/,PokeIcons.cpp GameAssets.cpp) ../Sources/RomfsText.cpp ../Sources/PartyData.cpp

$(OUT)/poke_icons_test: poke_icons_test.cpp $(ICONS_SRCS) $(UI_SRCS) $(UI_HDRS)
	@mkdir -p $(OUT)
	$(CXX) $(CXXFLAGS) poke_icons_test.cpp $(ICONS_SRCS) $(UI_SRCS) -o $@

$(OUT)/boxes_test: boxes_test.cpp $(BOXES_SRCS) $(BOXES_HDRS) $(UI_SRCS) $(UI_HDRS)
	@mkdir -p $(OUT)
	$(CXX) $(CXXFLAGS) boxes_test.cpp $(BOXES_SRCS) $(UI_SRCS) -o $@

LEARN_PREVIEW := ../analysis/private/move-learn-preview.ppm
MOVE_GARC     ?= ../analysis/private/romfs-base/a/0/1/1

# MOVE_GARC: the user's own move data GARC (a/0/1/1), for the real move
# check; skipped if missing (CI).
LEARN_SRCS := ../Sources/Screens/MoveLearnMenu.cpp ../Sources/Screens/MoveLearnStyled.cpp ../Sources/Screens/BattleMenu.cpp ../Sources/Screens/BattlePanelStyled.cpp ../Sources/Screens/MoveInfoStyled.cpp ../Sources/UI/PlateKit.cpp ../Sources/Screens/BattleFastInput.cpp ../Sources/Screens/BattleSwitchPrompt.cpp ../Sources/Screens/BattleHud.cpp ../Sources/UI/Slices.cpp ../Sources/UI/StyleD.cpp ../Sources/UI/Design.cpp ../Sources/Screens/PartyMenu.cpp ../Sources/MoveData.cpp ../Sources/RomfsText.cpp ../Sources/PartyData.cpp ../Sources/ActionQueue.cpp ../Sources/UI/GameAssets.cpp ../Sources/UI/Theme.cpp
LEARN_HDRS := ../Includes/Screens/MoveLearnMenu.hpp ../Includes/Screens/BattleMenu.hpp ../Includes/MoveData.hpp ../Includes/RomfsText.hpp ../Includes/ActionQueue.hpp ../Includes/Layouts.hpp

$(OUT)/learner_pick_test: learner_pick_test.cpp ../Sources/MoveData.cpp ../Sources/RomfsText.cpp ../Includes/MoveData.hpp ../Includes/RomfsText.hpp
	@mkdir -p $(OUT)
	$(CXX) $(CXXFLAGS) learner_pick_test.cpp ../Sources/MoveData.cpp ../Sources/RomfsText.cpp ../Sources/PartyData.cpp -o $@

$(OUT)/move_learn_test: $(OUT)/learn_rescue.inc move_learn_test.cpp $(LEARN_SRCS) $(LEARN_HDRS) $(UI_SRCS) $(UI_HDRS)
	@mkdir -p $(OUT)
	$(CXX) $(CXXFLAGS) move_learn_test.cpp $(LEARN_SRCS) $(UI_SRCS) -o $@

ROTOM_PREVIEW := ../analysis/private/rotom-preview.ppm
ROTOM_SRCS := ../Sources/Screens/RotomPromptView.cpp ../Sources/UI/GameAssets.cpp ../Sources/UI/Theme.cpp ../Sources/RomfsText.cpp ../Sources/PartyData.cpp

# Rotom as Dialogue.cpp draws it (beside the box, on the plate), and its motion.
TESTS += $(OUT)/rotom_styled_test $(OUT)/rotom_field_test
$(OUT)/rotom_art.inc: cut.py ../Sources/Screens/Dialogue.cpp
	@mkdir -p $(OUT)
	$(PYTHON) -I cut.py ../Sources/Screens/Dialogue.cpp "^    static volatile int s_rotomStyle" "^    static const UI::PokeIcon &RotomPixel.void" > $@.tmp && mv $@.tmp $@

$(OUT)/rotom_styled_test: rotom_styled_test.cpp $(OUT)/rotom_art.inc ../Includes/UI/RotomArt.inc ../Includes/Screens/RotomStyled.hpp ../Sources/Screens/RotomStyled.cpp ../Includes/Screens/RotomPromptView.hpp ../Sources/Screens/RotomPromptView.cpp ../Includes/Screens/TalkStyled.hpp ../Sources/Screens/TalkStyled.cpp ../Includes/Screens/ChoiceStyled.hpp ../Sources/Screens/ChoiceStyled.cpp ../Includes/Screens/MenuParts.hpp ../Includes/UI/SliceTable.inc $(PSTY_SRCS) $(UI_HDRS) $(wildcard ../lang/*.json)
	@mkdir -p $(OUT)
	$(CXX) $(CXXFLAGS) -I $(OUT) -I stubs rotom_styled_test.cpp ../Sources/Screens/RotomStyled.cpp ../Sources/Screens/RotomPromptView.cpp ../Sources/Screens/TalkStyled.cpp ../Sources/Screens/ChoiceStyled.cpp $(PSTY_SRCS) -o $@

# The real RotomPrompt.cpp against rotom_host/'s framework and a small piece of made-up memory.
# glibc deprecates mallinfo (ScreenBuffer.cpp; newlib on the 3DS has no mallinfo2).
$(OUT)/rotom_field_test: rotom_field_test.cpp rotom_host/CTRPluginFramework.hpp $(OUT)/rotom_art.inc ../Includes/UI/RotomArt.inc ../Sources/Screens/RotomPrompt.cpp ../Includes/Screens/RotomStyled.hpp ../Sources/Screens/RotomStyled.cpp ../Includes/Screens/RotomPromptView.hpp ../Sources/Screens/RotomPromptView.cpp ../Includes/Screens/TalkStyled.hpp ../Sources/Screens/TalkStyled.cpp ../Includes/Screens/ChoiceStyled.hpp ../Sources/Screens/ChoiceStyled.cpp ../Sources/UI/ScreenBuffer.cpp $(PSTY_SRCS) $(UI_HDRS)
	@mkdir -p $(OUT)
	$(CXX) $(CXXFLAGS) -Wno-format -Wno-deprecated-declarations -I rotom_host -I $(OUT) -I stubs rotom_field_test.cpp ../Sources/Screens/RotomPrompt.cpp ../Sources/Screens/RotomStyled.cpp ../Sources/Screens/RotomPromptView.cpp ../Sources/Screens/TalkStyled.cpp ../Sources/Screens/ChoiceStyled.cpp ../Sources/UI/ScreenBuffer.cpp $(PSTY_SRCS) -o $@

$(OUT)/rotom_prompt_test: rotom_prompt_test.cpp $(ROTOM_SRCS) ../Includes/Screens/RotomPromptView.hpp ../Includes/RomfsText.hpp ../Includes/PartyData.hpp $(UI_SRCS) $(UI_HDRS)
	@mkdir -p $(OUT)
	$(CXX) $(CXXFLAGS) rotom_prompt_test.cpp $(ROTOM_SRCS) $(UI_SRCS) -o $@

# The USUM theme and the game asset decoders, all on synthetic data.
THEME_SRCS := $(addprefix ../Sources/UI/,GameAssets.cpp Theme.cpp ThemeDemo.cpp) ../Sources/RomfsText.cpp ../Sources/PartyData.cpp
THEME_PREVIEW := ../analysis/private

$(OUT)/theme_test: theme_test.cpp $(THEME_SRCS) ../Includes/RomfsText.hpp ../Includes/PartyData.hpp $(UI_SRCS) $(UI_HDRS)
	@mkdir -p $(OUT)
	$(CXX) $(CXXFLAGS) theme_test.cpp $(THEME_SRCS) $(UI_SRCS) -o $@

$(OUT)/pillarbox_test: pillarbox_test.cpp ../Includes/Screens/XMenuGrid.hpp ../Sources/Screens/XMenuGrid.cpp ../Sources/ActionQueue.cpp $(THEME_SRCS) $(UI_SRCS) $(UI_HDRS)
	@mkdir -p $(OUT)
	$(CXX) $(CXXFLAGS) pillarbox_test.cpp ../Sources/Screens/XMenuGrid.cpp ../Sources/ActionQueue.cpp $(THEME_SRCS) $(UI_SRCS) -o $@

$(OUT)/ui_host_test: ui_host_test.cpp $(UI_SRCS) $(UI_HDRS)
	@mkdir -p $(OUT)
	$(CXX) $(CXXFLAGS) ui_host_test.cpp $(UI_SRCS) -o $@

BATTLE_SRCS := $(addprefix ../Sources/Screens/,BattleMenu.cpp BattleFastInput.cpp BattleMenuDraw.cpp BattleSwitchPrompt.cpp BattleHud.cpp BattleWire.cpp BattlePanelStyled.cpp MoveInfoStyled.cpp GameHelperStyled.cpp PartyMenu.cpp XMenuGrid.cpp) ../Sources/UI/PlateKit.cpp ../Sources/UI/Slices.cpp ../Sources/UI/StyleD.cpp ../Sources/UI/Design.cpp ../Sources/ActionQueue.cpp $(THEME_SRCS)
BATTLE_PREVIEW := ../analysis/private

$(OUT)/battle_menu_test: battle_menu_test.cpp $(BATTLE_SRCS) ../Includes/Screens/BattleMenu.hpp ../Includes/BattleRules.hpp ../Includes/Screens/PartyMenu.hpp ../Includes/Layouts.hpp $(UI_SRCS) $(UI_HDRS)
	@mkdir -p $(OUT)
	$(CXX) $(CXXFLAGS) battle_menu_test.cpp $(BATTLE_SRCS) $(UI_SRCS) -o $@

# The battle menu's input fast-path ([battle] fast_input).
$(OUT)/battle_fast_input_test: battle_fast_input_test.cpp $(BATTLE_SRCS) ../Includes/Screens/BattleMenu.hpp ../Includes/Screens/BattleFastInput.hpp $(UI_SRCS) $(UI_HDRS)
	@mkdir -p $(OUT)
	$(CXX) $(CXXFLAGS) battle_fast_input_test.cpp $(BATTLE_SRCS) $(UI_SRCS) -o $@

# The switch prompt (Screens/BattleSwitchPrompt.hpp): routing, text, layout and drawing in both
# looks (D, E), both fonts (system fallback, a game font), every language's longest strings.
$(OUT)/battle_switch_prompt_test: battle_switch_prompt_test.cpp $(BATTLE_SRCS) ../Includes/Screens/BattleSwitchPrompt.hpp ../Includes/Screens/BattleMenu.hpp $(UI_SRCS) $(UI_HDRS)
	@mkdir -p $(OUT)
	$(CXX) $(CXXFLAGS) battle_switch_prompt_test.cpp $(BATTLE_SRCS) $(UI_SRCS) -o $@
$(OUT)/battle_hud_test: battle_hud_test.cpp $(BATTLE_SRCS) ../Includes/Screens/BattleHud.hpp ../Includes/Screens/BattleWire.hpp ../Includes/UI/Slices.hpp ../Includes/UI/SliceTable.inc ../Includes/Screens/BattleMenu.hpp $(UI_SRCS) $(UI_HDRS)
	@mkdir -p $(OUT)
	$(CXX) $(CXXFLAGS) battle_hud_test.cpp $(BATTLE_SRCS) $(UI_SRCS) -o $@

# The Party's main list in Alola Edge and Honeycomb.
PSTY_SRCS := ../Sources/Screens/PartyStyled.cpp ../Sources/UI/PokeIcons.cpp $(BATTLE_SRCS) $(filter-out icon_service_stub.cpp lang_stub.cpp,$(UI_SRCS))

$(OUT)/native_screens_test: native_screens_test.cpp $(SCREEN_SRCS) $(SCREEN_HDRS) $(BATTLE_SRCS) ../Includes/ActionQueue.hpp ../Includes/Layouts.hpp $(UI_SRCS) $(UI_HDRS)
	@mkdir -p $(OUT)
	$(CXX) $(CXXFLAGS) native_screens_test.cpp $(SCREEN_SRCS) $(BATTLE_SRCS) $(UI_SRCS) -o $@

# Battle Video in Alola Edge and Honeycomb.
TESTS += $(OUT)/video_styled_test
$(OUT)/video_styled_test: video_styled_test.cpp picture_widths.hpp ../Includes/Screens/VideoStyled.hpp ../Sources/Screens/VideoStyled.cpp ../Sources/Screens/BattleVideo.cpp ../Includes/Screens/BattleVideo.hpp ../Sources/Screens/NativeScreen.cpp ../Includes/Screens/MenuParts.hpp ../Includes/UI/PlateKit.hpp ../Includes/UI/SliceTable.inc $(PSTY_SRCS) $(UI_HDRS) $(wildcard ../lang/*.json)
	@mkdir -p $(OUT)
	$(CXX) $(CXXFLAGS) video_styled_test.cpp ../Sources/Screens/VideoStyled.cpp ../Sources/Screens/BattleVideo.cpp ../Sources/Screens/NativeScreen.cpp $(PSTY_SRCS) -o $@

# The game's message window's drawing.
CARD_STYLED := ../Sources/Screens/GameMessageStyled.cpp
CARD_KIT := ../Includes/Screens/MenuParts.hpp ../Includes/UI/PlateKit.hpp ../Includes/UI/SliceTable.inc
# The online pages' drawing (OnlinePlaza.cpp and OnlineFlow.cpp call it).
CARD_STYLED := ../Sources/Screens/OnlineCallsStyled.cpp ../Sources/Screens/OnlineBattleStyled.cpp ../Sources/Screens/OnlineTradeStyled.cpp $(CARD_STYLED)
CARD_KIT := online_styled_kit.hpp ../Includes/Screens/OnlinePageParts.hpp ../Includes/Screens/OnlineParts.hpp $(CARD_KIT)
TESTS += $(OUT)/plaza_styled_test
PLAZA_STYLED := ../Sources/Screens/PlazaStyled.cpp $(CARD_STYLED) ../Sources/Screens/PelagoStyled.cpp
PLAZA_SRCS := $(PLAZA_STYLED)
PLAZA_HDRS := ../Includes/Screens/PlazaStyled.hpp ../Includes/Screens/PelagoStyled.hpp
PLAZA_SRCS += ../Sources/Screens/OnlinePlaza.cpp
PLAZA_HDRS += ../Includes/Screens/OnlinePlaza.hpp
PLAZA_SRCS += $(addprefix ../Sources/Screens/,FestivalPlaza.cpp Pelago.cpp NativeScreen.cpp) ../Sources/ScreenMatch.cpp
PLAZA_HDRS += ../Includes/Screens/FestivalPlaza.hpp ../Includes/Screens/Pelago.hpp
$(OUT)/plaza_styled_test: plaza_styled_test.cpp festival_plaza_samples.hpp pelago_samples.hpp $(PLAZA_HDRS) ../Includes/Screens/MenuParts.hpp ../Includes/UI/PlateKit.hpp ../Includes/UI/SliceTable.inc $(PLAZA_SRCS) $(PSTY_SRCS) $(UI_HDRS) $(wildcard ../lang/*.json)
	@mkdir -p $(OUT)
	$(CXX) $(CXXFLAGS) plaza_styled_test.cpp $(sort $(PLAZA_SRCS) $(PSTY_SRCS)) -o $@

TESTS += $(OUT)/online_calls_styled_test
$(OUT)/online_calls_styled_test: online_calls_styled_test.cpp ../Includes/Screens/OnlineCallsStyled.hpp $(CARD_KIT) $(PLAZA_SRCS) $(PSTY_SRCS) $(UI_HDRS) $(wildcard ../lang/*.json)
	@mkdir -p $(OUT)
	$(CXX) $(CXXFLAGS) online_calls_styled_test.cpp $(sort $(PLAZA_SRCS) $(PSTY_SRCS)) -o $@

TESTS += $(OUT)/online_battle_styled_test
$(OUT)/online_battle_styled_test: online_battle_styled_test.cpp ../Includes/Screens/OnlineBattleStyled.hpp ../Includes/Screens/OnlineBattle.hpp ../Includes/Screens/TreeParts.hpp ../Includes/Screens/TreeStyled.hpp $(CARD_KIT) $(PLAZA_SRCS) $(PSTY_SRCS) $(UI_HDRS) $(wildcard ../lang/*.json)
	@mkdir -p $(OUT)
	$(CXX) $(CXXFLAGS) online_battle_styled_test.cpp $(sort $(PLAZA_SRCS) $(PSTY_SRCS)) -o $@

# The game's own messages, questions and lists (OnlineFlow.cpp) and the Link Cable's question, on online_styled_kit.hpp.
TESTS += $(OUT)/game_message_styled_test
$(OUT)/game_message_styled_test: game_message_styled_test.cpp online_notice_samples.hpp ../Includes/Screens/GameMessageStyled.hpp ../Includes/Screens/CardKit.hpp ../Includes/Screens/OnlineBattleStyled.hpp ../Includes/Screens/OnlineBattle.hpp ../Includes/Screens/OnlineFlow.hpp ../Sources/Screens/OnlineFlow.cpp ../Includes/Screens/TreeParts.hpp $(CARD_KIT) $(PLAZA_SRCS) $(PSTY_SRCS) $(UI_HDRS) $(wildcard ../lang/*.json)
	@mkdir -p $(OUT)
	$(CXX) $(CXXFLAGS) game_message_styled_test.cpp ../Sources/Screens/OnlineFlow.cpp $(sort $(PLAZA_SRCS) $(PSTY_SRCS)) -o $@

TESTS += $(OUT)/online_trade_styled_test
$(OUT)/online_trade_styled_test: online_trade_styled_test.cpp ../Includes/Screens/OnlineTradeStyled.hpp ../Includes/Screens/OnlineBattleStyled.hpp ../Includes/Screens/OnlineTrade.hpp ../Includes/Screens/TreeParts.hpp ../Includes/Screens/TreeStyled.hpp $(CARD_KIT) $(PLAZA_SRCS) $(PSTY_SRCS) $(UI_HDRS) $(wildcard ../lang/*.json)
	@mkdir -p $(OUT)
	$(CXX) $(CXXFLAGS) online_trade_styled_test.cpp $(sort $(PLAZA_SRCS) $(PSTY_SRCS)) -o $@

# The Trainer Passport in Alola Edge and Honeycomb.
TESTS += $(OUT)/passport_styled_test
$(OUT)/passport_styled_test: passport_styled_test.cpp picture_widths.hpp ../Includes/Screens/PassportStyled.hpp ../Sources/Screens/PassportStyled.cpp ../Sources/Screens/TrainerPassport.cpp ../Includes/Screens/TrainerPassport.hpp ../Sources/Screens/NativeScreen.cpp ../Includes/Screens/MenuParts.hpp ../Includes/UI/PlateKit.hpp ../Includes/UI/SliceTable.inc $(PSTY_SRCS) $(UI_HDRS) $(wildcard ../lang/*.json)
	@mkdir -p $(OUT)
	$(CXX) $(CXXFLAGS) passport_styled_test.cpp ../Sources/Screens/PassportStyled.cpp ../Sources/Screens/TrainerPassport.cpp ../Sources/Screens/NativeScreen.cpp $(PSTY_SRCS) -o $@

$(OUT)/party_styled_test: party_styled_test.cpp picture_widths.hpp ../Includes/Screens/TmText.hpp ../Includes/Screens/PartyStyled.hpp ../Includes/Screens/PartyParts.hpp ../Includes/UI/PlateKit.hpp ../Includes/UI/SliceTable.inc $(PSTY_SRCS) $(UI_HDRS) $(wildcard ../lang/*.json)
	@mkdir -p $(OUT)
	$(CXX) $(CXXFLAGS) party_styled_test.cpp $(PSTY_SRCS) -o $@

SSTY_SRCS := ../Sources/Screens/SummaryStyled.cpp $(PSTY_SRCS)
$(OUT)/summary_styled_test: summary_styled_test.cpp picture_widths.hpp ../Includes/Screens/SummaryStyled.hpp ../Includes/Screens/PartyParts.hpp ../Includes/UI/PlateKit.hpp ../Includes/UI/SliceTable.inc $(SSTY_SRCS) $(UI_HDRS) $(wildcard ../lang/*.json)
	@mkdir -p $(OUT)
	$(CXX) $(CXXFLAGS) summary_styled_test.cpp $(SSTY_SRCS) -o $@

BSTY_SRCS := ../Sources/Screens/BagStyled.cpp ../Sources/Screens/BagList.cpp ../Sources/ActionQueue.cpp $(PSTY_SRCS)
$(OUT)/bag_styled_test: bag_styled_test.cpp picture_widths.hpp ../Includes/Screens/TmText.hpp ../Includes/Screens/BagStyled.hpp ../Includes/Screens/MenuParts.hpp ../Includes/Screens/BagList.hpp ../Includes/Screens/PartyParts.hpp ../Includes/UI/PlateKit.hpp ../Includes/UI/SliceTable.inc $(BSTY_SRCS) ../Sources/RomfsText.cpp ../Sources/PartyData.cpp $(UI_HDRS) $(wildcard ../lang/*.json)
	@mkdir -p $(OUT)
	$(CXX) $(CXXFLAGS) bag_styled_test.cpp $(sort $(BSTY_SRCS) ../Sources/RomfsText.cpp ../Sources/PartyData.cpp) -o $@

TESTS += $(OUT)/response_test
$(OUT)/response_test: response_test.cpp ../Includes/Screens/PressLead.hpp ../Sources/Screens/BattleScreen.cpp $(BSTY_SRCS) ../Sources/RomfsText.cpp ../Sources/PartyData.cpp $(UI_HDRS) $(wildcard ../Includes/Screens/*Styled.hpp)
	@mkdir -p $(OUT)
	$(CXX) $(CXXFLAGS) response_test.cpp lang_stub.cpp icon_service_stub.cpp $(sort $(BSTY_SRCS) ../Sources/RomfsText.cpp ../Sources/PartyData.cpp) -o $@

# Not a test: prints what a screen costs the host in each look.
$(OUT)/look_cost: look_cost.cpp ../Includes/Screens/PressLead.hpp $(BSTY_SRCS) ../Sources/RomfsText.cpp ../Sources/PartyData.cpp $(UI_HDRS) $(wildcard ../Includes/Screens/*Styled.hpp)
	@mkdir -p $(OUT)
	$(CXX) $(CXXFLAGS) look_cost.cpp lang_stub.cpp icon_service_stub.cpp $(sort $(BSTY_SRCS) ../Sources/RomfsText.cpp ../Sources/PartyData.cpp) -o $@

PCSTY_SRCS := ../Sources/Screens/BoxesStyled.cpp ../Sources/Screens/BoxesGrid.cpp ../Sources/BoxData.cpp ../Sources/ActionQueue.cpp $(PSTY_SRCS)
$(OUT)/boxes_styled_test: boxes_styled_test.cpp picture_widths.hpp ../Includes/Screens/BoxesStyled.hpp ../Includes/Screens/BoxesGrid.hpp ../Includes/Screens/MenuParts.hpp ../Includes/BoxData.hpp ../Includes/UI/PlateKit.hpp ../Includes/UI/SliceTable.inc $(PCSTY_SRCS) ../Sources/PartyData.cpp $(UI_HDRS) $(wildcard ../lang/*.json)
	@mkdir -p $(OUT)
	$(CXX) $(CXXFLAGS) boxes_styled_test.cpp $(sort $(PCSTY_SRCS) ../Sources/PartyData.cpp) -o $@

DSTY_SRCS := ../Sources/Screens/DexStyled.cpp ../Sources/Screens/PokedexList.cpp $(PSTY_SRCS)
$(OUT)/dex_styled_test: dex_styled_test.cpp picture_widths.hpp ../Includes/Screens/DexStyled.hpp ../Includes/Screens/PokedexList.hpp ../Includes/Screens/MenuParts.hpp ../Includes/UI/PlateKit.hpp ../Includes/UI/SliceTable.inc $(DSTY_SRCS) ../Sources/PartyData.cpp $(UI_HDRS) $(wildcard ../lang/*.json)
	@mkdir -p $(OUT)
	$(CXX) $(CXXFLAGS) dex_styled_test.cpp $(sort $(DSTY_SRCS) ../Sources/PartyData.cpp) -o $@

$(OUT)/battle_panel_styled_test: battle_panel_styled_test.cpp ../Includes/Screens/BattlePanelStyled.hpp ../Includes/Screens/BattlePanelParts.hpp ../Includes/Screens/MenuParts.hpp ../Includes/UI/PlateKit.hpp ../Includes/UI/SliceTable.inc $(PSTY_SRCS) $(UI_HDRS) $(wildcard ../lang/*.json)
	@mkdir -p $(OUT)
	$(CXX) $(CXXFLAGS) battle_panel_styled_test.cpp $(PSTY_SRCS) -o $@

$(OUT)/move_info_styled_test: move_info_styled_test.cpp ../Includes/Screens/MoveInfoStyled.hpp ../Includes/Screens/MenuParts.hpp ../Includes/UI/PlateKit.hpp ../Includes/UI/SliceTable.inc $(PSTY_SRCS) $(UI_HDRS) $(wildcard ../lang/*.json)
	@mkdir -p $(OUT)
	$(CXX) $(CXXFLAGS) move_info_styled_test.cpp $(PSTY_SRCS) -o $@

$(OUT)/battle_next_styled_test: battle_next_styled_test.cpp ../Includes/Screens/BattleHud.hpp ../Includes/Screens/BattleMenu.hpp ../Includes/Screens/MenuParts.hpp ../Includes/UI/PlateKit.hpp ../Includes/UI/SliceTable.inc $(PSTY_SRCS) $(UI_HDRS) $(wildcard ../lang/*.json)
	@mkdir -p $(OUT)
	$(CXX) $(CXXFLAGS) battle_next_styled_test.cpp $(PSTY_SRCS) -o $@

$(OUT)/level_up_styled_test: level_up_styled_test.cpp ../Includes/Screens/LevelUpStyled.hpp ../Sources/Screens/LevelUpStyled.cpp ../Includes/Screens/MenuParts.hpp ../Includes/UI/PlateKit.hpp ../Includes/UI/SliceTable.inc $(PSTY_SRCS) $(UI_HDRS) $(wildcard ../lang/*.json)
	@mkdir -p $(OUT)
	$(CXX) $(CXXFLAGS) level_up_styled_test.cpp ../Sources/Screens/LevelUpStyled.cpp $(PSTY_SRCS) -o $@

$(OUT)/map_styled_test: map_styled_test.cpp ../Includes/Screens/MapStyled.hpp ../Sources/Screens/MapStyled.cpp ../Includes/Screens/MapView.hpp ../Sources/Screens/MapView.cpp ../Includes/InputCapture.hpp ../Includes/Screens/BattlePanelParts.hpp ../Includes/Screens/MenuParts.hpp ../Includes/UI/PlateKit.hpp ../Includes/UI/SliceTable.inc $(PSTY_SRCS) $(UI_HDRS) $(wildcard ../lang/*.json)
	@mkdir -p $(OUT)
	$(CXX) $(CXXFLAGS) map_styled_test.cpp ../Sources/Screens/MapStyled.cpp ../Sources/Screens/MapView.cpp $(PSTY_SRCS) -o $@

$(OUT)/caught_styled_test: caught_styled_test.cpp ../Includes/Screens/CaughtStyled.hpp ../Sources/Screens/CaughtStyled.cpp ../Includes/Screens/MenuParts.hpp ../Includes/UI/PlateKit.hpp ../Includes/UI/SliceTable.inc $(PSTY_SRCS) $(UI_HDRS) $(wildcard ../lang/*.json)
	@mkdir -p $(OUT)
	$(CXX) $(CXXFLAGS) caught_styled_test.cpp ../Sources/Screens/CaughtStyled.cpp $(PSTY_SRCS) -o $@

# The Battle Tree and Battle Royal in Alola Edge and Honeycomb.
TREE_SRCS := ../Sources/Screens/TreeStyled.cpp ../Sources/Screens/TeamSelect.cpp $(PSTY_SRCS)
TESTS += $(OUT)/tree_styled_test
$(OUT)/tree_styled_test: tree_styled_test.cpp ../Includes/Screens/TreeStyled.hpp ../Includes/Screens/TreeParts.hpp ../Includes/Screens/TeamSelect.hpp ../Includes/Widescreen.hpp ../Includes/Screens/MenuParts.hpp ../Includes/UI/PlateKit.hpp ../Includes/UI/SliceTable.inc $(TREE_SRCS) $(UI_HDRS) $(wildcard ../lang/*.json)
	@mkdir -p $(OUT)
	$(CXX) $(CXXFLAGS) -I stubs tree_styled_test.cpp $(TREE_SRCS) -o $@

$(OUT)/strip_styled_test: strip_styled_test.cpp ../Includes/Screens/StripStyled.hpp ../Sources/Screens/StripStyled.cpp ../Includes/Screens/MenuParts.hpp ../Includes/UI/PlateKit.hpp ../Includes/UI/SliceTable.inc $(PSTY_SRCS) $(UI_HDRS) $(wildcard ../lang/*.json)
	@mkdir -p $(OUT)
	$(CXX) $(CXXFLAGS) strip_styled_test.cpp ../Sources/Screens/StripStyled.cpp $(PSTY_SRCS) -o $@

$(OUT)/notice_styled_test: notice_styled_test.cpp ../Includes/Screens/NoticeStyled.hpp ../Sources/Screens/NoticeStyled.cpp ../Includes/Screens/MenuParts.hpp ../Includes/UI/PlateKit.hpp ../Includes/UI/SliceTable.inc $(PSTY_SRCS) $(UI_HDRS) $(wildcard ../lang/*.json)
	@mkdir -p $(OUT)
	$(CXX) $(CXXFLAGS) notice_styled_test.cpp ../Sources/Screens/NoticeStyled.cpp $(PSTY_SRCS) -o $@

LBOX_SRCS := ../Sources/Screens/MapView.cpp $(addprefix ../Sources/Screens/,StripStyled.cpp CaughtStyled.cpp LevelUpStyled.cpp ChoiceStyled.cpp TalkStyled.cpp MoveLearnMenu.cpp MoveLearnStyled.cpp MapStyled.cpp) $(filter-out ../Sources/UI/PokeIcons.cpp,$(PSTY_SRCS)) icon_service_stub.cpp lang_stub.cpp
# The clothing shops in Alola Edge and Honeycomb.
TESTS += $(OUT)/portrait_photo_test
$(OUT)/portrait_photo_test: portrait_photo_test.cpp ../Includes/PhotoPanes.hpp ../Includes/SidePanels.hpp ../Includes/Screens/PortraitPhotoStyled.hpp ../Sources/Screens/PortraitPhotoStyled.cpp ../Includes/Screens/MenuParts.hpp ../Includes/UI/PlateKit.hpp ../Includes/UI/SliceTable.inc $(PSTY_SRCS) $(UI_HDRS) $(wildcard ../lang/*.json)
	@mkdir -p $(OUT)
	$(CXX) $(CXXFLAGS) portrait_photo_test.cpp ../Sources/Screens/PortraitPhotoStyled.cpp $(PSTY_SRCS) -o $@

TESTS += $(OUT)/clothes_styled_test
$(OUT)/clothes_styled_test: clothes_styled_test.cpp ../Includes/Screens/ClothesStyled.hpp ../Sources/Screens/ClothesStyled.cpp ../Includes/Widescreen.hpp ../Includes/Screens/BattlePanelParts.hpp ../Includes/Screens/MenuParts.hpp ../Includes/UI/PlateKit.hpp ../Includes/UI/SliceTable.inc $(PSTY_SRCS) $(UI_HDRS) $(wildcard ../lang/*.json)
	@mkdir -p $(OUT)
	$(CXX) $(CXXFLAGS) clothes_styled_test.cpp ../Sources/Screens/ClothesStyled.cpp $(PSTY_SRCS) -o $@

$(OUT)/layer_boxes_test: layer_boxes_test.cpp $(LBOX_SRCS) $(UI_HDRS) $(wildcard ../Includes/Screens/*Styled.hpp)
	@mkdir -p $(OUT)
	$(CXX) $(CXXFLAGS) layer_boxes_test.cpp $(LBOX_SRCS) -o $@

$(OUT)/ride_pager_test: ride_pager_test.cpp ../Sources/Screens/RidePager.cpp ../Sources/Screens/RideStyled.cpp ../Includes/Screens/RidePager.hpp ../Includes/Screens/RideStyled.hpp ../Sources/Screens/NativeScreen.cpp ../Includes/Layouts.hpp $(BATTLE_SRCS) $(UI_SRCS) $(UI_HDRS)
	@mkdir -p $(OUT)
	$(CXX) $(CXXFLAGS) ride_pager_test.cpp ../Sources/Screens/RidePager.cpp ../Sources/Screens/RideStyled.cpp ../Sources/ScreenMatch.cpp ../Sources/Screens/NativeScreen.cpp $(BATTLE_SRCS) $(UI_SRCS) -o $@

$(OUT)/ride_styled_test: ride_styled_test.cpp ../Includes/Screens/RidePager.hpp ../Includes/Screens/RideStyled.hpp ../Sources/Screens/RidePager.cpp ../Sources/Screens/RideStyled.cpp ../Includes/Screens/BattlePanelParts.hpp ../Includes/Screens/MenuParts.hpp ../Includes/UI/PlateKit.hpp ../Includes/UI/SliceTable.inc $(PSTY_SRCS) $(UI_HDRS) $(wildcard ../lang/*.json)
	@mkdir -p $(OUT)
	$(CXX) $(CXXFLAGS) ride_styled_test.cpp ../Sources/Screens/RidePager.cpp ../Sources/Screens/RideStyled.cpp ../Sources/ScreenMatch.cpp ../Sources/Screens/NativeScreen.cpp $(PSTY_SRCS) -o $@

$(OUT)/choice_styled_test: choice_styled_test.cpp ../Includes/Screens/ChoiceStyled.hpp ../Sources/Screens/ChoiceStyled.cpp ../Includes/Screens/MenuParts.hpp ../Includes/UI/PlateKit.hpp ../Includes/UI/SliceTable.inc $(PSTY_SRCS) $(UI_HDRS) $(wildcard ../lang/*.json)
	@mkdir -p $(OUT)
	$(CXX) $(CXXFLAGS) choice_styled_test.cpp ../Sources/Screens/ChoiceStyled.cpp $(PSTY_SRCS) -o $@

TESTS += $(OUT)/shop_styled_test $(OUT)/shop_money_test
$(OUT)/shop_styled_test: shop_styled_test.cpp ../Includes/Screens/ShopStyled.hpp ../Sources/Screens/ShopStyled.cpp ../Includes/Screens/ChoiceStyled.hpp ../Sources/Screens/ChoiceStyled.cpp ../Includes/Screens/TalkStyled.hpp ../Sources/Screens/TalkStyled.cpp ../Includes/Screens/MenuParts.hpp ../Includes/UI/PlateKit.hpp ../Includes/UI/SliceTable.inc $(PSTY_SRCS) $(UI_HDRS) $(wildcard ../lang/*.json)
	@mkdir -p $(OUT)
	$(CXX) $(CXXFLAGS) shop_styled_test.cpp ../Sources/Screens/ShopStyled.cpp ../Sources/Screens/ChoiceStyled.cpp ../Sources/Screens/TalkStyled.cpp $(PSTY_SRCS) -o $@

# The real FieldChoice.cpp and ShopScreen.cpp against shop_host/'s framework: `u32` addresses, so some casts warn.
# glibc deprecates mallinfo (ScreenBuffer.cpp; newlib on the 3DS has no mallinfo2).
$(OUT)/shop_money_test: shop_money_test.cpp shop_host/CTRPluginFramework.hpp ../Sources/Screens/FieldChoice.cpp ../Sources/Screens/ShopScreen.cpp ../Includes/Screens/ShopStyled.hpp ../Sources/Screens/ShopStyled.cpp ../Includes/Screens/ChoiceStyled.hpp ../Sources/Screens/ChoiceStyled.cpp ../Includes/Screens/Dialogue.hpp ../Includes/Widescreen.hpp ../Sources/UI/ScreenBuffer.cpp $(PSTY_SRCS) $(UI_HDRS)
	@mkdir -p $(OUT)
	$(CXX) $(CXXFLAGS) -Wno-format -Wno-deprecated-declarations -I shop_host -I stubs shop_money_test.cpp ../Sources/Screens/FieldChoice.cpp ../Sources/Screens/ShopScreen.cpp ../Sources/Screens/ShopStyled.cpp ../Sources/Screens/ChoiceStyled.cpp ../Sources/UI/ScreenBuffer.cpp $(PSTY_SRCS) -o $@

# The first-time setup in the three looks. Nothing opens it in the game yet.
TESTS += $(OUT)/setup_styled_test
SETUP_SRCS := $(addprefix ../Sources/Screens/,SetupStyled.cpp FirstSetup.cpp StripStyled.cpp) ../Sources/SettingsMenu.cpp
$(OUT)/setup_styled_test: setup_styled_test.cpp ../Includes/Screens/SetupStyled.hpp ../Includes/Screens/FirstSetup.hpp ../Includes/Screens/StripStyled.hpp ../Includes/SettingsMenu.hpp $(SETUP_SRCS) ../Includes/Screens/MenuParts.hpp ../Includes/UI/PlateKit.hpp ../Includes/UI/SliceTable.inc $(PSTY_SRCS) $(UI_HDRS) $(wildcard ../lang/*.json)
	@mkdir -p $(OUT)
	$(CXX) $(CXXFLAGS) setup_styled_test.cpp $(SETUP_SRCS) $(PSTY_SRCS) -o $@

TESTS += $(OUT)/setup_screen_test
run: setup_screen_run
setup_screen_run: $(OUT)/setup_screen_test
	./$(OUT)/setup_screen_test
$(OUT)/title_sky.inc: ../Sources/Screens/TitleScreen.cpp
	@mkdir -p $(OUT)
	awk '/^    bool TitleScreenOnScreen/ { on = 1 } on && /static bool drawnLeaving/ { copy = 1 } copy { print; if (/s_layer.Present/) exit }' $< > $@
$(OUT)/setup_screen_test: setup_screen_test.cpp $(OUT)/title_sky.inc stubs/3ds.h stubs/CTRPluginFramework.hpp ../Sources/Screens/SetupScreen.cpp ../Includes/Screens/SetupScreen.hpp ../Includes/Screens/SetupStart.hpp ../Includes/Screens/SetupStyled.hpp ../Includes/Screens/FirstSetup.hpp $(SETUP_SRCS) $(PSTY_SRCS) lang_stub.cpp icon_service_stub.cpp $(UI_HDRS)
	@mkdir -p $(OUT)
	$(CXX) $(CXXFLAGS) -I stubs setup_screen_test.cpp $(SETUP_SRCS) $(PSTY_SRCS) lang_stub.cpp icon_service_stub.cpp -o $@

# The name keyboard in Alola Edge and Honeycomb.
TESTS += $(OUT)/keyboard_styled_test
$(OUT)/keyboard_styled_test: keyboard_styled_test.cpp picture_widths.hpp ../Includes/Screens/KeyboardStyled.hpp ../Sources/Screens/KeyboardStyled.cpp ../Sources/Screens/KeyboardGrid.cpp ../Includes/Screens/KeyboardGrid.hpp ../Includes/Screens/MenuParts.hpp ../Includes/UI/PlateKit.hpp ../Includes/UI/SliceTable.inc $(PSTY_SRCS) $(UI_HDRS) $(wildcard ../lang/*.json)
	@mkdir -p $(OUT)
	$(CXX) $(CXXFLAGS) keyboard_styled_test.cpp ../Sources/Screens/KeyboardStyled.cpp ../Sources/Screens/KeyboardGrid.cpp $(PSTY_SRCS) -o $@

$(OUT)/title_styled_test: title_styled_test.cpp ../Includes/Screens/TitleStyled.hpp ../Sources/Screens/TitleStyled.cpp ../Includes/Screens/MenuParts.hpp ../Includes/UI/PlateKit.hpp ../Includes/UI/SliceTable.inc $(PSTY_SRCS) $(UI_HDRS) $(wildcard ../lang/*.json)
	@mkdir -p $(OUT)
	$(CXX) $(CXXFLAGS) title_styled_test.cpp ../Sources/Screens/TitleStyled.cpp $(PSTY_SRCS) -o $@

$(OUT)/talk_styled_test: talk_styled_test.cpp ../Includes/Screens/TalkStyled.hpp ../Sources/Screens/TalkStyled.cpp ../Includes/Screens/ChoiceStyled.hpp ../Sources/Screens/ChoiceStyled.cpp ../Includes/Screens/MenuParts.hpp ../Includes/UI/PlateKit.hpp ../Includes/UI/SliceTable.inc $(PSTY_SRCS) $(UI_HDRS) $(wildcard ../lang/*.json)
	@mkdir -p $(OUT)
	$(CXX) $(CXXFLAGS) talk_styled_test.cpp ../Sources/Screens/TalkStyled.cpp ../Sources/Screens/ChoiceStyled.cpp $(PSTY_SRCS) -o $@

$(OUT)/game_helper_styled_test: game_helper_styled_test.cpp ../Includes/Screens/GameHelperStyled.hpp ../Includes/Screens/MenuParts.hpp ../Includes/UI/PlateKit.hpp ../Includes/UI/SliceTable.inc $(PSTY_SRCS) $(UI_HDRS) $(wildcard ../lang/*.json)
	@mkdir -p $(OUT)
	$(CXX) $(CXXFLAGS) game_helper_styled_test.cpp $(PSTY_SRCS) -o $@

$(OUT)/move_learn_styled_test: move_learn_styled_test.cpp ../Sources/Screens/MoveLearnMenu.cpp ../Sources/Screens/MoveLearnStyled.cpp ../Includes/Screens/MoveLearnStyled.hpp ../Includes/Screens/BattlePanelParts.hpp ../Includes/Screens/MenuParts.hpp ../Includes/UI/PlateKit.hpp ../Includes/UI/SliceTable.inc $(PSTY_SRCS) $(UI_HDRS) $(wildcard ../lang/*.json)
	@mkdir -p $(OUT)
	$(CXX) $(CXXFLAGS) move_learn_styled_test.cpp ../Sources/Screens/MoveLearnMenu.cpp ../Sources/Screens/MoveLearnStyled.cpp $(PSTY_SRCS) -o $@

# glibc deprecates mallinfo (newlib on the 3DS has no mallinfo2).
$(OUT)/screen_buffer_test: screen_buffer_test.cpp ../Sources/UI/ScreenBuffer.cpp $(UI_SRCS) $(UI_HDRS)
	@mkdir -p $(OUT)
	$(CXX) $(CXXFLAGS) -Wno-deprecated-declarations screen_buffer_test.cpp ../Sources/UI/ScreenBuffer.cpp $(UI_SRCS) -o $@

$(OUT)/pelago_test: pelago_test.cpp pelago_samples.hpp ../Sources/Screens/Pelago.cpp ../Includes/Screens/Pelago.hpp ../Sources/Screens/NativeScreen.cpp ../Sources/ActionQueue.cpp ../Includes/Layouts.hpp $(THEME_SRCS) $(UI_SRCS) $(UI_HDRS) $(PLAZA_STYLED) $(BATTLE_SRCS)
	@mkdir -p $(OUT)
	$(CXX) $(CXXFLAGS) pelago_test.cpp $(sort ../Sources/Screens/Pelago.cpp ../Sources/ScreenMatch.cpp ../Sources/Screens/NativeScreen.cpp ../Sources/ActionQueue.cpp $(THEME_SRCS) $(UI_SRCS) ../Sources/Screens/PelagoStyled.cpp $(BATTLE_SRCS)) -o $@

$(OUT)/online_screens_test: online_screens_test.cpp ../Includes/Screens/OnlineBattle.hpp ../Includes/Screens/OnlineTrade.hpp ../Sources/UI/Design.cpp $(THEME_SRCS) $(UI_SRCS) $(UI_HDRS)
	@mkdir -p $(OUT)
	$(CXX) $(CXXFLAGS) online_screens_test.cpp ../Sources/UI/Design.cpp $(THEME_SRCS) $(UI_SRCS) -o $@


DLOOK_SRCS := ../Sources/UI/StyleD.cpp ../Sources/UI/Design.cpp
DLOOK_HDRS := ../Includes/UI/StyleD.hpp ../Includes/UI/Design.hpp ../Includes/UI/SlicesD.inc ../Includes/UI/NunitoMetrics.inc
# The species and nature tables (game memory; stubs/ on the PC): for the screens that show a Pokemon's types or level.
SPECIES_SRCS := ../Sources/SpeciesData.cpp
DLOOK_SRCS := ../Sources/Screens/OnlinePlaza.cpp $(DLOOK_SRCS)
DLOOK_HDRS := ../Includes/Screens/OnlinePlaza.hpp $(DLOOK_HDRS)

# Options with the tabbed menu, as shipped (SD_SETTINGS_MENU=1).
TESTS += $(OUT)/options_menu_test
run: options_menu_run
options_menu_run: $(OUT)/options_menu_test
	./$(OUT)/options_menu_test
OPTMENU_SRCS := $(SCREEN_SRCS) ../Sources/Screens/SettingsMenuView.cpp ../Sources/SettingsMenu.cpp
$(OUT)/subscreen_key.inc: cut.py ../Sources/Screens/SubScreens.cpp
	@mkdir -p $(OUT)
	$(PYTHON) -I cut.py ../Sources/Screens/SubScreens.cpp "^        u32 key = NextKey" "^        if .key == 0" 4 > $@.tmp && mv $@.tmp $@
$(OUT)/subscreen_taps.inc: cut.py ../Sources/Screens/SubScreens.cpp
	@mkdir -p $(OUT)
	$(PYTHON) -I cut.py ../Sources/Screens/SubScreens.cpp "^        // Taps: hidden from the game while" "^        // Input: the screen's keys while" > $@.tmp && mv $@.tmp $@
$(OUT)/subscreen_leave.inc: cut.py ../Sources/Screens/SubScreens.cpp
	@mkdir -p $(OUT)
	$(PYTHON) -I cut.py ../Sources/Screens/SubScreens.cpp "^    static void Leave" "^    // Where|^    void |^    static |^    std::|^    //" > $@.tmp && mv $@.tmp $@
$(OUT)/options_menu_test: options_menu_test.cpp $(OUT)/subscreen_key.inc $(OUT)/subscreen_taps.inc $(OUT)/subscreen_leave.inc $(OPTMENU_SRCS) $(SCREEN_HDRS) ../Includes/SettingsMenu.hpp ../Includes/Screens/SettingsMenuView.hpp $(BATTLE_SRCS) $(UI_SRCS) $(UI_HDRS)
	@mkdir -p $(OUT)
	$(CXX) $(CXXFLAGS) -DSD_SETTINGS_MENU=1 options_menu_test.cpp $(OPTMENU_SRCS) $(BATTLE_SRCS) $(UI_SRCS) -o $@

# The Stars menu itself. "S1" (the capture handed back on closing) is a fix on the host side.
TESTS += $(OUT)/stars_menu_test
run: stars_menu_run
stars_menu_run: $(OUT)/stars_menu_test
	./$(OUT)/stars_menu_test S2
	./$(OUT)/stars_menu_test P2
	./$(OUT)/stars_menu_test RESET
	./$(OUT)/stars_menu_test DRAG
	./$(OUT)/stars_menu_test GONE
	./$(OUT)/stars_menu_test SELECT
	./$(OUT)/stars_menu_test LINK
STARS_SRCS := ../Sources/Screens/StarsMenu.cpp ../Sources/Screens/SettingsMenuView.cpp ../Sources/SettingsMenu.cpp ../Sources/UI/StyleD.cpp ../Sources/UI/Design.cpp
$(OUT)/stars_menu_test: stars_menu_test.cpp $(OUT)/capture_buttons.inc $(OUT)/capture_real.inc $(OUT)/battle_pressed.inc $(OUT)/menu_opening.inc ../Includes/LinkGuard.hpp stubs/3ds.h stubs/CTRPluginFramework.hpp $(STARS_SRCS) ../Includes/Screens/StarsMenu.hpp ../Includes/SettingsMenu.hpp ../Includes/Screens/SettingsMenuView.hpp $(THEME_SRCS) $(UI_SRCS) $(UI_HDRS)
	@mkdir -p $(OUT)
	$(CXX) $(CXXFLAGS) -DSD_SETTINGS_MENU=1 -I stubs stars_menu_test.cpp $(STARS_SRCS) $(THEME_SRCS) $(UI_SRCS) -o $@

# Quick Reset Now over a page of ours that keeps L, R and Start from the game.
TESTS += $(OUT)/quick_reset_tile_test
run: quick_reset_tile_run
quick_reset_tile_run: $(OUT)/quick_reset_tile_test
	./$(OUT)/quick_reset_tile_test
$(OUT)/quick_reset_tile.inc: cut.py ../Sources/main.cpp
	@mkdir -p $(OUT)
	$(PYTHON) -I cut.py ../Sources/main.cpp "^    static bool ResetRefused" "^    static void WriteQuickResetNote" > $(OUT)/quick_reset_refused.inc
	$(PYTHON) -I cut.py ../Sources/main.cpp "^            if .ResetRefused" "^        case SM::Quick::Bottom" > $@.tmp && mv $@.tmp $@
$(OUT)/quick_reset_tile_test: quick_reset_tile_test.cpp $(OUT)/quick_reset_tile.inc ../Sources/ActionQueue.cpp ../Includes/ActionQueue.hpp ../Sources/InputCapture.cpp ../Includes/InputCapture.hpp $(SETTINGS_SRCS) $(SETTINGS_HDRS)
	@mkdir -p $(OUT)
	$(CXX) $(CXXFLAGS) quick_reset_tile_test.cpp ../Sources/ActionQueue.cpp ../Sources/InputCapture.cpp $(SETTINGS_SRCS) -o $@

# Pokemon Refresh's keys (main.cpp's block) with the cursor they move (Cursor.cpp).
TESTS += $(OUT)/refresh_beans_test
run: refresh_beans_run
refresh_beans_run: $(OUT)/refresh_beans_test
	./$(OUT)/refresh_beans_test
$(OUT)/refresh_beans.inc: cut.py ../Sources/main.cpp ../Sources/Cursor.cpp ../Sources/Actions.cpp
	@mkdir -p $(OUT)
	$(PYTHON) -I cut.py ../Sources/Cursor.cpp "^    static volatile s32 s_x = " "^    // What the game.s reader last returned" > $(OUT)/refresh_cursor.inc
	$(PYTHON) -I cut.py ../Sources/Cursor.cpp "^    static const TouchArea .volatile s_limit" "^" >> $(OUT)/refresh_cursor.inc
	$(PYTHON) -I cut.py ../Sources/Cursor.cpp "^    static bool IsTouching" "^    // Replaces the reader" >> $(OUT)/refresh_cursor.inc
	$(PYTHON) -I cut.py ../Sources/Cursor.cpp "^    static s32 Clamp" "^    void CursorSetTouching" >> $(OUT)/refresh_cursor.inc
	$(PYTHON) -I cut.py ../Sources/Cursor.cpp "^    void CursorTap" "^    // The owners that held the touch" >> $(OUT)/refresh_cursor.inc
	$(PYTHON) -I cut.py ../Sources/Actions.cpp "^    static Mutex s_refreshLock" "^    static void SampleRefresh" > $(OUT)/refresh_ticket.inc
	$(PYTHON) -I cut.py ../Sources/main.cpp "^        // Stars Deluxe: Pok.*mon Refresh is touch only" "^        for .const std::string &line : battleLog" > $@.tmp && mv $@.tmp $@
$(OUT)/refresh_beans_test: refresh_beans_test.cpp $(OUT)/refresh_beans.inc ../Includes/InputCapture.hpp ../Includes/RefreshPace.hpp ../Includes/PerfGate.hpp $(SETTINGS_SRCS) $(SETTINGS_HDRS)
	@mkdir -p $(OUT)
	$(CXX) $(CXXFLAGS) refresh_beans_test.cpp $(SETTINGS_SRCS) -o $@
# main.cpp's OnMenuOpening (Select), its closing brace added.
$(OUT)/menu_opening.inc: cut.py ../Sources/main.cpp
	@mkdir -p $(OUT)
	$(PYTHON) -I cut.py ../Sources/main.cpp "^    static bool OnMenuOpening" "^    }" > $@.tmp && echo "    }" >> $@.tmp && mv $@.tmp $@

$(OUT)/capture_buttons.inc: cut.py ../Sources/Buttons.cpp
	@mkdir -p $(OUT)
	$(PYTHON) -I cut.py ../Sources/Buttons.cpp "^    InputModalScope::InputModalScope" "^    u32 CaptureRealHeld" > $@.tmp && mv $@.tmp $@

$(OUT)/capture_real.inc: cut.py ../Sources/Buttons.cpp ../Sources/Cursor.cpp
	@mkdir -p $(OUT)
	$(PYTHON) -I cut.py ../Sources/Buttons.cpp "^    u32 CaptureRealPressed" "^    void CaptureRealStick" > $@.tmp
	$(PYTHON) -I cut.py ../Sources/Cursor.cpp "^    static u32 s_fingerX" "^    void CursorActionTouch" >> $@.tmp && mv $@.tmp $@
# The battle menu's notes in the languages players read (the real Lang.cpp and lang/).
TESTS += $(OUT)/battle_note_lang_test
run: battle_note_lang_run
battle_note_lang_run: $(OUT)/battle_note_lang_test
	./$(OUT)/battle_note_lang_test
$(OUT)/battle_note_lang_test: battle_note_lang_test.cpp $(BATTLE_SRCS) ../Sources/Lang.cpp ../Includes/Screens/BattleMenu.hpp stubs/CTRPluginFramework.hpp $(UI_SRCS) $(UI_HDRS) $(wildcard ../lang/*.json)
	@mkdir -p $(OUT)
	$(CXX) $(CXXFLAGS) -I stubs battle_note_lang_test.cpp ../Sources/Lang.cpp $(BATTLE_SRCS) $(filter-out lang_stub.cpp,$(UI_SRCS)) -o $@

$(OUT)/battle_pressed.inc: cut.py ../Sources/Screens/BattleScreen.cpp
	@mkdir -p $(OUT)
	$(PYTHON) -I cut.py ../Sources/Screens/BattleScreen.cpp "^        const bool touching = " "^        const bool began" > $(OUT)/battle_touching.inc
	$(PYTHON) -I cut.py ../Sources/Screens/BattleScreen.cpp "^        const u32 pressed = inBattle" "^" > $@.tmp && mv $@.tmp $@

# More layers than the host has slots. A fix on the host side: run it once that is in.
$(OUT)/battle_layers.inc: cut.py ../Sources/Screens/BattleScreen.cpp
	@mkdir -p $(OUT)
	$(PYTHON) -I cut.py ../Sources/Screens/BattleScreen.cpp "^        PresentPlates\(SurfaceFromScreen" "^        if \(fresh" > $@.tmp && mv $@.tmp $@
TESTS += $(OUT)/layer_slots_test
$(OUT)/layer_slots_test: layer_slots_test.cpp $(OUT)/battle_layers.inc $(UI_SRCS) $(UI_HDRS)
	@mkdir -p $(OUT)
	$(CXX) $(CXXFLAGS) layer_slots_test.cpp $(UI_SRCS) -o $@
run: layer_slots_run
layer_slots_run: $(OUT)/layer_slots_test
	./$(OUT)/layer_slots_test

# The D / E plates' marks. A fix on the host side: run it once that is in.
$(OUT)/battle_wire.inc: cut.py ../Sources/Screens/BattleScreen.cpp
	@mkdir -p $(OUT)
	$(PYTHON) -I cut.py ../Sources/Screens/BattleScreen.cpp "^    struct Plate$$" "^    // Stars Deluxe: the player.s party under" > $(OUT)/battle_plate.inc
	$(PYTHON) -I cut.py ../Sources/Screens/BattleScreen.cpp "^                const Plate &p = shown\[i\];" "^            }" > $@.tmp && mv $@.tmp $@
TESTS += $(OUT)/plate_marks_test
$(OUT)/plate_marks_test: plate_marks_test.cpp $(OUT)/battle_wire.inc $(BATTLE_SRCS) ../Includes/Screens/BattleHud.hpp ../Includes/Screens/BattleWire.hpp $(UI_SRCS) $(UI_HDRS)
	@mkdir -p $(OUT)
	$(CXX) $(CXXFLAGS) plate_marks_test.cpp $(BATTLE_SRCS) $(UI_SRCS) -o $@
run: plate_marks_run
plate_marks_run: $(OUT)/plate_marks_test
	./$(OUT)/plate_marks_test

# One key capture, two online screens.
TESTS += $(OUT)/capture_owner_test
run: capture_owner_run
capture_owner_run: $(OUT)/capture_owner_test
	./$(OUT)/capture_owner_test
$(OUT)/capture_flow.inc: cut.py ../Sources/Screens/OnlineFlow.cpp
	@mkdir -p $(OUT)
	$(PYTHON) -I cut.py ../Sources/Screens/OnlineFlow.cpp "^    static void Capture" "^    static void Tap" > $@.tmp && mv $@.tmp $@
$(OUT)/capture_plaza.inc: cut.py ../Sources/Screens/OnlinePlaza.cpp
	@mkdir -p $(OUT)
	$(PYTHON) -I cut.py ../Sources/Screens/OnlinePlaza.cpp "^        if .lostUp != s_lostCapturing" "^        if .lostUp &&" > $@.tmp && mv $@.tmp $@
$(OUT)/capture_owner_test: capture_owner_test.cpp $(OUT)/capture_buttons.inc $(OUT)/capture_flow.inc $(OUT)/capture_plaza.inc stubs/3ds.h ../Includes/InputCapture.hpp ../Includes/Buttons.hpp
	@mkdir -p $(OUT)
	$(CXX) $(CXXFLAGS) -I stubs capture_owner_test.cpp -o $@

# Second batch: the second bug hunt's items.
TESTS += $(OUT)/second_hunt_test
run: second_hunt_run
second_hunt_run: $(OUT)/second_hunt_test
	./$(OUT)/second_hunt_test
$(OUT)/keyboard_input.inc: cut.py ../Sources/Screens/Keyboard.cpp
	@mkdir -p $(OUT)
	$(PYTHON) -I cut.py ../Sources/Screens/Keyboard.cpp "^        // Input: ours while the keyboard shows" "^        if .shown.$$" 2 > $@.tmp && mv $@.tmp $@
$(OUT)/tree_team.inc: cut.py ../Sources/Screens/BattleTree.cpp
	@mkdir -p $(OUT)
	$(PYTHON) -I cut.py ../Sources/Screens/BattleTree.cpp "^    static std::string BoxTeamName" "^    // The pick screen: which" > $@.tmp && mv $@.tmp $@
$(OUT)/tree_ring.inc: cut.py ../Sources/Screens/BattleTree.cpp
	@mkdir -p $(OUT)
	$(PYTHON) -I cut.py ../Sources/Screens/BattleTree.cpp "^    static std::vector<TeamSlot> ReadRing" "^    // The game.s own number of the card" > $@.tmp && mv $@.tmp $@
$(OUT)/tree_read.inc: cut.py ../Sources/Screens/BattleTree.cpp
	@mkdir -p $(OUT)
	$(PYTHON) -I cut.py ../Sources/Screens/BattleTree.cpp "^            now.qr = index >= 0" "^            now.count = s_count" | sed '1s/^/#if 1\n/' > $@.tmp && mv $@.tmp $@
$(OUT)/tree_pick.inc: cut.py ../Sources/Screens/BattleTree.cpp
	@mkdir -p $(OUT)
	$(PYTHON) -I cut.py ../Sources/Screens/BattleTree.cpp "^            u16 wanted.6. = ..;$$" "^            std::vector<std::string> ignored" > $@.tmp && mv $@.tmp $@
$(OUT)/cable_ask.inc: cut.py ../Sources/LinkCable.cpp
	@mkdir -p $(OUT)
	$(PYTHON) -I cut.py ../Sources/LinkCable.cpp "^        void AskFrame" "^    std::string LinkCableName" > $@.tmp && mv $@.tmp $@
$(OUT)/cable_frame.inc: cut.py ../Sources/LinkCable.cpp
	@mkdir -p $(OUT)
	$(PYTHON) -I cut.py ../Sources/LinkCable.cpp "^    bool LinkCableAsking|^    std::string LinkCableFrame" "^        PatchPocket" > $@.tmp && mv $@.tmp $@
$(OUT)/bag_input.inc: cut.py ../Sources/Screens/Bag.cpp
	@mkdir -p $(OUT)
	$(PYTHON) -I cut.py ../Sources/Screens/Bag.cpp "^        // The Link Cable's Clamperl|^        // Input: ours while the Bag shows" "^        if .shown && s_game" > $@.tmp && mv $@.tmp $@
$(OUT)/bag_name.inc: cut.py ../Sources/Screens/Bag.cpp
	@mkdir -p $(OUT)
	$(PYTHON) -I cut.py ../Sources/Screens/Bag.cpp "^    static const std::string &Name" "^    static std::string NameOr" > $@.tmp && mv $@.tmp $@
$(OUT)/summary_open.inc: cut.py ../Sources/Screens/PartyScreen.cpp
	@mkdir -p $(OUT)
	$(PYTHON) -I cut.py ../Sources/Screens/PartyScreen.cpp "^        const bool inStatus = " "^        const bool ours = " > $@.tmp && mv $@.tmp $@
$(OUT)/asks_move.inc: cut.py ../Sources/Screens/PartyScreen.cpp
	@mkdir -p $(OUT)
	$(PYTHON) -I cut.py ../Sources/Screens/PartyScreen.cpp "^    static bool AsksForMove" "^    static PartyGame ReadGame" > $@.tmp && mv $@.tmp $@
$(OUT)/boxes_nav.inc: cut.py ../Sources/Screens/Boxes.cpp
	@mkdir -p $(OUT)
	$(PYTHON) -I cut.py ../Sources/Screens/Boxes.cpp "^    static void NavCapture" "^    // A direction: one D-pad" > $@.tmp && mv $@.tmp $@
$(OUT)/boxes_scene.inc: cut.py ../Sources/Screens/Boxes.cpp
	@mkdir -p $(OUT)
	$(PYTHON) -I cut.py ../Sources/Screens/Boxes.cpp "^        if .!inBox.$$" "^        s_sampleBottom = inBox" > $@.tmp && mv $@.tmp $@
SECOND_INCS := $(addprefix $(OUT)/,keyboard_input.inc tree_team.inc tree_ring.inc tree_read.inc tree_pick.inc cable_ask.inc cable_frame.inc bag_input.inc bag_name.inc summary_open.inc asks_move.inc boxes_nav.inc boxes_scene.inc)
# What ShopScreen.cpp draws with in Alola Edge and Honeycomb.
SHOP_LOOK := ../Sources/Screens/ShopStyled.cpp ../Sources/Screens/ChoiceStyled.cpp $(addprefix ../Sources/UI/,PlateKit.cpp Design.cpp Slices.cpp StyleD.cpp)
$(OUT)/second_hunt_test: second_hunt_test.cpp ../Includes/Screens/PromptTaps.hpp $(OUT)/capture_buttons.inc $(SECOND_INCS) stubs/3ds.h stubs/CTRPluginFramework.hpp ../Sources/Screens/ShopScreen.cpp ../Includes/Screens/ShopStyled.hpp $(SHOP_LOOK) ../Sources/Screens/PartyMenu.cpp ../Sources/Screens/TeamSelect.cpp ../Sources/ActionQueue.cpp $(THEME_SRCS) $(UI_SRCS) $(UI_HDRS)
	@mkdir -p $(OUT)
	$(CXX) $(CXXFLAGS) -I stubs second_hunt_test.cpp $(SHOP_LOOK) ../Sources/Screens/PartyMenu.cpp ../Sources/Screens/TeamSelect.cpp ../Sources/ActionQueue.cpp $(THEME_SRCS) $(UI_SRCS) -o $@

# 7 and 11: the lines under test are cut from the sources.
TESTS += $(OUT)/list_taps_test $(OUT)/level_up_who_test
run: battle_report_run
battle_report_run: $(OUT)/list_taps_test $(OUT)/level_up_who_test
	./$(OUT)/list_taps_test
	./$(OUT)/level_up_who_test
$(OUT)/talk_taps.inc: cut.py ../Sources/Screens/Dialogue.cpp
	@mkdir -p $(OUT)
	$(PYTHON) -I cut.py ../Sources/Screens/Dialogue.cpp "^        // A choice list is waiting" "^        // The PC's question under" > $(OUT)/talk_choosing.inc
	$(PYTHON) -I cut.py ../Sources/Screens/Dialogue.cpp "^    static bool s_takesTaps = false" "^    void DialogueUpdate" > $@.tmp && mv $@.tmp $@
LISTTAP_SRCS := $(addprefix ../Sources/Screens/,ChoiceStyled.cpp TalkStyled.cpp) $(PSTY_SRCS) lang_stub.cpp icon_service_stub.cpp
$(OUT)/list_taps_test: list_taps_test.cpp $(OUT)/talk_taps.inc stubs/3ds.h stubs/CTRPluginFramework.hpp ../Sources/Screens/FieldChoice.cpp $(LISTTAP_SRCS) $(UI_HDRS)
	@mkdir -p $(OUT)
	$(CXX) $(CXXFLAGS) -I stubs list_taps_test.cpp $(LISTTAP_SRCS) -o $@
$(OUT)/level_card.inc: cut.py ../Sources/Screens/BattleScreen.cpp
	@mkdir -p $(OUT)
	$(PYTHON) -I cut.py ../Sources/Screens/BattleScreen.cpp "^            // The level-up panel: the game's own" "^            s_levelCardUp = want.valid" > $(OUT)/level_fill.inc
	$(PYTHON) -I cut.py ../Sources/Screens/BattleScreen.cpp "^        if \(!UI::Record::HostActive\(\)\)$$" "^        if \(!s_drawLock.TryLock\(\)\)$$" > $(OUT)/battle_host_off.inc
	$(PYTHON) -I cut.py ../Sources/Screens/BattleScreen.cpp "^    static bool AnyBattleLayerWanted" "^    bool BattleScreenOnScreen" > $(OUT)/battle_wanted.inc
	$(PYTHON) -I cut.py ../Sources/Screens/BattleScreen.cpp "^    struct LevelCard" "^    static LevelCard s_drawLevel" > $@.tmp && mv $@.tmp $@
$(OUT)/level_up_who_test: level_up_who_test.cpp $(OUT)/level_card.inc $(wildcard ../Includes/Screens/LevelUpWho.hpp) stubs/3ds.h stubs/CTRPluginFramework.hpp $(UI_SRCS) $(UI_HDRS)
	@mkdir -p $(OUT)
	$(CXX) $(CXXFLAGS) -I stubs level_up_who_test.cpp $(UI_SRCS) -o $@

TESTS += $(OUT)/battle_taps_test
run: battle_taps_run
battle_taps_run: $(OUT)/battle_taps_test
	./$(OUT)/battle_taps_test
$(OUT)/battle_taps55.inc: cut.py ../Sources/Screens/BattleScreen.cpp
	@mkdir -p $(OUT)
	$(PYTHON) -I cut.py ../Sources/Screens/BattleScreen.cpp "^    static constexpr float SmallBattleScale" "^    static constexpr u16 HpTag" > $@.tmp && mv $@.tmp $@
# PLATES: the real touch to layer mapping (Cursor.cpp) and the squeeze it reads (Widescreen.cpp).
$(OUT)/touch_to_layer.inc: cut.py ../Sources/Cursor.cpp
	@mkdir -p $(OUT)
	$(PYTHON) -I cut.py ../Sources/Cursor.cpp "^    void TouchToLayer" "^    static u32 s_fingerX" > $@.tmp && mv $@.tmp $@
$(OUT)/widescreen_squeeze.inc: cut.py ../Sources/Widescreen.cpp
	@mkdir -p $(OUT)
	$(PYTHON) -I cut.py ../Sources/Widescreen.cpp "^    float WidescreenSqueeze" "^    void SetGamePaneScaleX" > $@.tmp && mv $@.tmp $@
$(OUT)/battle_taps_test: battle_taps_test.cpp $(OUT)/battle_taps55.inc $(OUT)/touch_to_layer.inc $(OUT)/widescreen_squeeze.inc stubs/CTRPluginFramework.hpp $(BATTLE_SRCS) ../Includes/Screens/BattleMenu.hpp $(UI_SRCS) $(UI_HDRS)
	@mkdir -p $(OUT)
	$(CXX) $(CXXFLAGS) -I stubs battle_taps_test.cpp $(BATTLE_SRCS) $(UI_SRCS) -o $@

TESTS += $(OUT)/button_mode_test
run: button_mode_run
button_mode_run: $(OUT)/button_mode_test
	./$(OUT)/button_mode_test
LEARNKEY_SRCS := $(sort $(LEARN_SRCS) $(BATTLE_SRCS) $(UI_SRCS))
$(OUT)/learn_keys.inc: cut.py ../Sources/Screens/MoveLearn.cpp
	@mkdir -p $(OUT)
	$(PYTHON) -I cut.py ../Sources/Screens/MoveLearn.cpp "^        frame.capture = " "^$$" > $(OUT)/learn_capture.inc
	$(PYTHON) -I cut.py ../Sources/Screens/MoveLearn.cpp "^        u32 learnKeys = " "^        const std::string status" > $@.tmp && mv $@.tmp $@
$(OUT)/button_mode_test: button_mode_test.cpp $(OUT)/learn_keys.inc ../Includes/Screens/PromptTaps.hpp $(LEARNKEY_SRCS) $(UI_HDRS)
	@mkdir -p $(OUT)
	$(CXX) $(CXXFLAGS) button_mode_test.cpp $(LEARNKEY_SRCS) -o $@

TESTS += $(OUT)/last_item_test $(OUT)/card_hints_test $(OUT)/talk_again_test
run: battle_rest_run
battle_rest_run: $(OUT)/last_item_test $(OUT)/card_hints_test $(OUT)/talk_again_test
	./$(OUT)/last_item_test
	./$(OUT)/card_hints_test ../lang
	./$(OUT)/talk_again_test
$(OUT)/last_item_test: last_item_test.cpp battle_menu_test.cpp $(BATTLE_SRCS) ../Includes/Screens/BattleMenu.hpp $(UI_SRCS) $(UI_HDRS)
	@mkdir -p $(OUT)
	$(CXX) $(CXXFLAGS) -Wno-unused-function last_item_test.cpp $(BATTLE_SRCS) $(UI_SRCS) -o $@
$(OUT)/card_hints_test: card_hints_test.cpp move_info_styled_test.cpp $(PSTY_SRCS) $(UI_HDRS) $(wildcard ../lang/*.json)
	@mkdir -p $(OUT)
	$(CXX) $(CXXFLAGS) -Wno-unused-function card_hints_test.cpp $(PSTY_SRCS) -o $@
$(OUT)/styled_talk.inc: cut.py ../Sources/Screens/Dialogue.cpp
	@mkdir -p $(OUT)
	$(PYTHON) -I cut.py ../Sources/Screens/Dialogue.cpp "^    static int RotomDrawStyle" "^    static const UI::ImageView &RotomPixelPicture" > $(OUT)/rotom_beside.inc
	$(PYTHON) -I cut.py ../Sources/Screens/Dialogue.cpp "^    static bool DrawStyledTalk" "^    bool DialogueNow" > $@.tmp && mv $@.tmp $@
$(OUT)/talk_again_test: talk_again_test.cpp $(OUT)/styled_talk.inc ../Sources/Screens/TalkStyled.cpp ../Includes/Screens/TalkStyled.hpp $(LISTTAP_SRCS) $(UI_HDRS)
	@mkdir -p $(OUT)
	$(CXX) $(CXXFLAGS) talk_again_test.cpp $(LISTTAP_SRCS) -o $@

# Our lists under a finger.
TESTS += $(OUT)/list_drag_test
run: list_drag_run
list_drag_run: $(OUT)/list_drag_test
	./$(OUT)/list_drag_test
DRAG_INCS := $(OUT)/dex_taps.inc $(OUT)/bag_taps.inc $(OUT)/party_taps.inc $(OUT)/battle_taps55.inc
$(OUT)/dex_taps.inc: cut.py ../Sources/Screens/Pokedex.cpp
	@mkdir -p $(OUT)
	$(PYTHON) -I cut.py ../Sources/Screens/Pokedex.cpp "^        .. Taps .phones, Mac; testers found" "^        if .show.$$" > $@.tmp && mv $@.tmp $@
$(OUT)/bag_taps.inc: cut.py ../Sources/Screens/Bag.cpp
	@mkdir -p $(OUT)
	$(PYTHON) -I cut.py ../Sources/Screens/Bag.cpp "^    static u32 RepeatDir" "^    // Follow what the game shows" > $@.tmp && mv $@.tmp $@
$(OUT)/party_taps.inc: cut.py ../Sources/Screens/PartyScreen.cpp
	@mkdir -p $(OUT)
	$(PYTHON) -I cut.py ../Sources/Screens/PartyScreen.cpp "^    static u32 s_promptKey" "^        if .s_menu.Cursor.. != s_lastCursorLogged" > $@.tmp && mv $@.tmp $@
$(OUT)/battle_bag_keys.inc: cut.py ../Sources/Screens/BattleScreen.cpp
	@mkdir -p $(OUT)
	$(PYTHON) -I cut.py ../Sources/Screens/BattleScreen.cpp "^        // One A in the Bag's list uses" "^        const Screens::BattleMenuOutput out = s_menu.Update" > $@.tmp && mv $@.tmp $@
DRAG_SRCS := $(sort $(BATTLE_SRCS) $(PSTY_SRCS) $(BSTY_SRCS) $(DSTY_SRCS) ../Sources/RomfsText.cpp ../Sources/PartyData.cpp $(UI_SRCS))
$(OUT)/list_drag_test: list_drag_test.cpp $(DRAG_INCS) $(wildcard ../Includes/Screens/ListDrag.hpp) stubs/3ds.h stubs/CTRPluginFramework.hpp ../Sources/Screens/ShopScreen.cpp ../Sources/Screens/ShopStyled.cpp ../Sources/Screens/ChoiceStyled.cpp $(DRAG_SRCS) $(UI_HDRS)
	@mkdir -p $(OUT)
	$(CXX) $(CXXFLAGS) -I stubs list_drag_test.cpp ../Sources/Screens/ShopStyled.cpp ../Sources/Screens/ChoiceStyled.cpp $(DRAG_SRCS) -o $@

# A double tap in the Bag, the Party and the battle.
TESTS += $(OUT)/items_double_tap_test
run: items_double_tap_run
items_double_tap_run: $(OUT)/items_double_tap_test
	./$(OUT)/items_double_tap_test
$(OUT)/items_double_tap_test: items_double_tap_test.cpp $(OUT)/battle_bag_keys.inc $(OUT)/bag_taps.inc $(OUT)/party_taps.inc $(OUT)/battle_taps55.inc stubs/3ds.h stubs/CTRPluginFramework.hpp ../Includes/Screens/PromptTaps.hpp $(DRAG_SRCS) $(UI_HDRS)
	@mkdir -p $(OUT)
	$(CXX) $(CXXFLAGS) -I stubs items_double_tap_test.cpp $(DRAG_SRCS) -o $@

# The keys while the Party's Use item goes on in the game's hidden Bag.
TESTS += $(OUT)/party_follow_keys_test
run: party_follow_keys_run
party_follow_keys_run: $(OUT)/party_follow_keys_test
	./$(OUT)/party_follow_keys_test
$(OUT)/party_capture.inc: cut.py ../Sources/Screens/PartyScreen.cpp
	@mkdir -p $(OUT)
	$(PYTHON) -I cut.py ../Sources/Screens/PartyScreen.cpp "^            const bool owning = .ActionRunning" "^            PublishParty" > $(OUT)/party_owning.inc
	$(PYTHON) -I cut.py ../Sources/Screens/PartyScreen.cpp "^    static void SetCapture" "^    // Pressed keys with the circle pad" > $@.tmp && mv $@.tmp $@
$(OUT)/party_follow_keys_test: party_follow_keys_test.cpp $(OUT)/party_capture.inc
	@mkdir -p $(OUT)
	$(CXX) $(CXXFLAGS) party_follow_keys_test.cpp -o $@

# Every question that loses something for good (release, forget a move, sell, toss, trade, reset), against a double tap: the parts
# no test above checked. Which test checks which: loss_double_tap_test.cpp's loss_guard table.
TESTS += $(OUT)/loss_double_tap_test
run: loss_double_tap_run
loss_double_tap_run: $(OUT)/loss_double_tap_test
	./$(OUT)/loss_double_tap_test
$(OUT)/learn_rescue.inc: cut.py ../Sources/Screens/MoveLearn.cpp
	@mkdir -p $(OUT)
	$(PYTHON) -I cut.py ../Sources/Screens/MoveLearn.cpp "^            static u32 s_confirmFrames" "^        if .s_acting && !running" > $@.tmp && mv $@.tmp $@
$(OUT)/learn_taps.inc: cut.py ../Sources/Screens/MoveLearn.cpp
	@mkdir -p $(OUT)
	$(PYTHON) -I cut.py ../Sources/Screens/MoveLearn.cpp "^        .. Taps .phones, Mac; host flag 8.: the list and the question" "^        Screens::LearnOutput out = s_menu.Update" > $@.tmp && mv $@.tmp $@
LOSS_SRCS := $(sort $(DRAG_SRCS) $(PCSTY_SRCS) ../Sources/Screens/MoveLearnMenu.cpp ../Sources/Screens/MoveLearnStyled.cpp)
$(OUT)/loss_double_tap_test: loss_double_tap_test.cpp $(OUT)/bag_taps.inc $(OUT)/pc_card_taps.inc $(OUT)/learn_taps.inc stubs/3ds.h stubs/CTRPluginFramework.hpp ../Includes/Screens/PromptTaps.hpp $(LOSS_SRCS) $(UI_HDRS)
	@mkdir -p $(OUT)
	$(CXX) $(CXXFLAGS) -I stubs loss_double_tap_test.cpp $(LOSS_SRCS) -o $@
# Its TRADE part: loss_double_tap_trade_test.cpp, Screens/OnlineTrade.cpp whole as in online_trade_hook_test (TRADEHOOK_SRCS).
TESTS += $(OUT)/loss_double_tap_trade_test
run: loss_double_tap_trade_run
loss_double_tap_run: loss_double_tap_trade_run
loss_double_tap_trade_run: $(OUT)/loss_double_tap_trade_test
	./$(OUT)/loss_double_tap_trade_test
LOSS_TRADE_SRCS := $(sort ../Sources/Screens/OnlineBattle.cpp $(SPECIES_SRCS) $(DLOOK_SRCS) $(THEME_SRCS) $(UI_SRCS) ../Sources/Screens/PlazaStyled.cpp $(CARD_STYLED) $(BATTLE_SRCS))
$(OUT)/loss_double_tap_trade_test: loss_double_tap_trade_test.cpp online_battle_host.hpp tap_host.hpp online_host_keys.hpp stubs/CTRPluginFramework.hpp stubs/3ds/types.h ../Sources/Screens/OnlineTrade.cpp ../Includes/Screens/OnlineTrade.hpp ../Includes/Screens/LinkTimes.hpp ../Includes/Screens/PromptTaps.hpp ../Includes/Screens/AnswerTap.hpp $(LOSS_TRADE_SRCS) $(DLOOK_HDRS) $(UI_HDRS)
	@mkdir -p $(OUT)
	$(CXX) $(CXXFLAGS) -I stubs -include online_host_keys.hpp loss_double_tap_trade_test.cpp $(LOSS_TRADE_SRCS) -o $@

# The PC's cursor when the game doesn't take a press.
TESTS += $(OUT)/boxes_nav_test
run: boxes_nav_run
boxes_nav_run: $(OUT)/boxes_nav_test
	./$(OUT)/boxes_nav_test
$(OUT)/boxes_nav_input.inc: cut.py ../Sources/Screens/Boxes.cpp
	@mkdir -p $(OUT)
	$(PYTHON) -I cut.py ../Sources/Screens/Boxes.cpp "^    static u32 NavKeys" "^    // Taps on the HD box" > $@.tmp
	$(PYTHON) -I cut.py ../Sources/Screens/Boxes.cpp "^    // The keys a tap stands for" "^    // The game's list, question" >> $@.tmp && mv $@.tmp $@
$(OUT)/boxes_keys.inc: cut.py ../Sources/Screens/Boxes.cpp
	@mkdir -p $(OUT)
	$(PYTHON) -I cut.py ../Sources/Screens/Boxes.cpp "^        // On the Details page the boxes" "^    void BoxesUpdate" > $@.tmp && mv $@.tmp $@
$(OUT)/boxes_nav_test: boxes_nav_test.cpp $(OUT)/boxes_nav_input.inc $(OUT)/boxes_keys.inc ../Sources/BoxData.cpp ../Includes/BoxData.hpp ../Sources/PartyData.cpp ../Includes/PartyData.hpp lang_stub.cpp
	@mkdir -p $(OUT)
	$(CXX) $(CXXFLAGS) boxes_nav_test.cpp ../Sources/BoxData.cpp ../Sources/PartyData.cpp lang_stub.cpp -o $@

# What the plugin writes into the game's memory by itself.
TESTS += $(OUT)/save_writes_test
run: save_writes_run
save_writes_run: $(OUT)/save_writes_test
	./$(OUT)/save_writes_test
$(OUT)/xmenu_misc.inc: cut.py ../Sources/Screens/XMenu.cpp
	@mkdir -p $(OUT)
	$(PYTHON) -I cut.py ../Sources/Screens/XMenu.cpp "^    static bool Readable" "^    static XMenuGameLayout ReadLayout" > $@.tmp
	$(PYTHON) -I cut.py ../Sources/Screens/XMenu.cpp "^    static u32 MiscBlock" "^    // The place's name" >> $@.tmp && mv $@.tmp $@
$(OUT)/xmenu_refresh.inc: cut.py ../Sources/Screens/XMenu.cpp
	@mkdir -p $(OUT)
	$(PYTHON) -I cut.py ../Sources/Screens/XMenu.cpp "^        if .std::string.EntryName.index.. == .pokemon_refresh" "^        s_cursor.Chosen" > $@.tmp && mv $@.tmp $@
$(OUT)/save_writes_test: save_writes_test.cpp $(OUT)/xmenu_misc.inc $(OUT)/xmenu_refresh.inc
	@mkdir -p $(OUT)
	$(CXX) $(CXXFLAGS) save_writes_test.cpp -o $@

# The shipped Lang.cpp on the shipped lang/ files.
TESTS += $(OUT)/lang_table_test
run: lang_table_run
lang_table_run: $(OUT)/lang_table_test
	./$(OUT)/lang_table_test
$(OUT)/lang_table_test: lang_table_test.cpp ../Sources/Lang.cpp stubs/CTRPluginFramework.hpp ../Sources/UI/StyleD.cpp ../Sources/UI/Design.cpp $(THEME_SRCS) $(UI_SRCS) $(UI_HDRS)
	@mkdir -p $(OUT)
	$(CXX) $(CXXFLAGS) -I stubs lang_table_test.cpp ../Sources/Lang.cpp ../Sources/UI/StyleD.cpp ../Sources/UI/Design.cpp $(THEME_SRCS) $(filter-out lang_stub.cpp,$(UI_SRCS)) -o $@

# The D / E battle pages, one part per finding. B1, B2 and B3 are fixes
# on the host side: run ./build/battle_styled_test B1 B2 B3 once they are in.
TESTS += $(OUT)/battle_styled_test
run: battle_styled_run
battle_styled_run: $(OUT)/battle_styled_test
	./$(OUT)/battle_styled_test
	$(PYTHON) -I battle_size_check.py
$(OUT)/battle_tap.inc: cut.py ../Sources/Screens/BattleScreen.cpp
	@mkdir -p $(OUT)
	$(PYTHON) -I cut.py ../Sources/Screens/BattleScreen.cpp "^    static constexpr float SmallBattleScale" "^    static constexpr u16 HpTag" > $@.tmp && mv $@.tmp $@
$(OUT)/battle_styled_test: battle_styled_test.cpp $(OUT)/battle_tap.inc stubs/CTRPluginFramework.hpp $(BATTLE_SRCS) ../Includes/Screens/BattleHud.hpp ../Includes/Screens/BattleMenu.hpp $(UI_SRCS) $(UI_HDRS)
	@mkdir -p $(OUT)
	$(CXX) $(CXXFLAGS) -I stubs battle_styled_test.cpp $(filter-out icon_service_stub.cpp lang_stub.cpp,$(BATTLE_SRCS) $(UI_SRCS)) -o $@

# The Plaza / Pelago screen checks on scaled and filtered screens.
$(OUT)/screen_match_test: screen_match_test.cpp party_list_samples.hpp ../Includes/PartyListProbe.hpp festival_plaza_samples.hpp pelago_samples.hpp ../Sources/ScreenMatch.cpp ../Includes/ScreenMatch.hpp ../Sources/Screens/FestivalPlaza.cpp ../Sources/Screens/Pelago.cpp ../Sources/Screens/NativeScreen.cpp ../Sources/ActionQueue.cpp $(DLOOK_SRCS) $(THEME_SRCS) $(UI_SRCS) $(UI_HDRS) $(PLAZA_STYLED) $(BATTLE_SRCS)
	@mkdir -p $(OUT)
	$(CXX) $(CXXFLAGS) screen_match_test.cpp $(sort ../Sources/ScreenMatch.cpp ../Sources/Screens/FestivalPlaza.cpp ../Sources/Screens/Pelago.cpp ../Sources/Screens/NativeScreen.cpp ../Sources/ActionQueue.cpp $(DLOOK_SRCS) $(THEME_SRCS) $(UI_SRCS) $(PLAZA_STYLED) $(BATTLE_SRCS)) -o $@

$(OUT)/scaled_checks_test: scaled_checks_test.cpp scaled_screens.hpp ../Sources/ScreenMatch.cpp ../Includes/ScreenMatch.hpp ../Sources/BattlePowerProbe.cpp ../Includes/BattlePowerProbe.hpp ../Includes/BattleRules.hpp ../Sources/Screens/FestivalPlaza.cpp ../Sources/Screens/Pelago.cpp ../Sources/Screens/RidePager.cpp ../Sources/Screens/RideStyled.cpp ../Sources/Screens/NativeScreen.cpp ../Sources/ActionQueue.cpp $(DLOOK_SRCS) $(THEME_SRCS) $(UI_SRCS) $(UI_HDRS) $(PLAZA_STYLED) $(BATTLE_SRCS)
	@mkdir -p $(OUT)
	$(CXX) $(CXXFLAGS) scaled_checks_test.cpp $(sort ../Sources/ScreenMatch.cpp ../Sources/BattlePowerProbe.cpp ../Sources/Screens/FestivalPlaza.cpp ../Sources/Screens/Pelago.cpp ../Sources/Screens/RidePager.cpp ../Sources/Screens/RideStyled.cpp ../Sources/Screens/NativeScreen.cpp ../Sources/ActionQueue.cpp $(DLOOK_SRCS) $(THEME_SRCS) $(UI_SRCS) $(PLAZA_STYLED) $(BATTLE_SRCS)) -o $@

$(OUT)/festival_plaza_test: festival_plaza_test.cpp festival_plaza_samples.hpp ../Sources/Screens/FestivalPlaza.cpp ../Includes/Screens/FestivalPlaza.hpp ../Sources/Screens/NativeScreen.cpp ../Sources/ActionQueue.cpp ../Includes/Layouts.hpp $(DLOOK_SRCS) $(DLOOK_HDRS) $(THEME_SRCS) $(UI_SRCS) $(UI_HDRS) $(PLAZA_STYLED) $(BATTLE_SRCS)
	@mkdir -p $(OUT)
	$(CXX) $(CXXFLAGS) festival_plaza_test.cpp $(sort ../Sources/Screens/FestivalPlaza.cpp ../Sources/ScreenMatch.cpp ../Sources/Screens/NativeScreen.cpp ../Sources/ActionQueue.cpp $(DLOOK_SRCS) $(THEME_SRCS) $(UI_SRCS) $(PLAZA_STYLED) $(BATTLE_SRCS)) -o $@

$(OUT)/settings_view_test: settings_view_test.cpp hires_screen_smoke.hpp ../Sources/Screens/SettingsMenuView.cpp ../Includes/Screens/SettingsMenuView.hpp ../Sources/SettingsMenu.cpp ../Includes/SettingsMenu.hpp $(DLOOK_SRCS) $(DLOOK_HDRS) $(THEME_SRCS) $(UI_SRCS) $(UI_HDRS) ../Sources/Screens/PlazaStyled.cpp $(CARD_STYLED) $(BATTLE_SRCS)
	@mkdir -p $(OUT)
	$(CXX) $(CXXFLAGS) settings_view_test.cpp $(sort ../Sources/Screens/SettingsMenuView.cpp ../Sources/SettingsMenu.cpp $(DLOOK_SRCS) $(THEME_SRCS) $(UI_SRCS) ../Sources/Screens/PlazaStyled.cpp $(CARD_STYLED) $(BATTLE_SRCS)) -o $@

$(OUT)/online_plaza_test: online_plaza_test.cpp tag_check.hpp $(DLOOK_SRCS) $(DLOOK_HDRS) $(THEME_SRCS) $(UI_SRCS) $(UI_HDRS) ../Sources/Screens/PlazaStyled.cpp $(CARD_STYLED) $(BATTLE_SRCS)
	@mkdir -p $(OUT)
	$(CXX) $(CXXFLAGS) online_plaza_test.cpp $(sort $(DLOOK_SRCS) $(THEME_SRCS) $(UI_SRCS) ../Sources/Screens/PlazaStyled.cpp $(CARD_STYLED) $(BATTLE_SRCS)) -o $@

# The link battle screens' drawing: OnlineBattle.cpp whole, libctrpf stood in by stubs/.
$(OUT)/online_flow_test: online_flow_test.cpp ../Sources/Screens/OnlineFlow.cpp ../Includes/Screens/OnlineFlow.hpp ../Includes/Screens/OnlinePlaza.hpp ../Includes/Screens/OnlineBattle.hpp lang_stub.cpp
	@mkdir -p $(OUT)
	$(CXX) $(CXXFLAGS) online_flow_test.cpp ../Sources/Screens/OnlineFlow.cpp lang_stub.cpp -o $@

TESTS += $(OUT)/online_battle_hook_test
$(OUT)/online_battle_hook_test: online_battle_hook_test.cpp online_battle_host.hpp tap_host.hpp stubs/CTRPluginFramework.hpp stubs/3ds/types.h ../Sources/Screens/OnlineBattle.cpp ../Includes/Screens/OnlineBattle.hpp $(SPECIES_SRCS) ../Includes/SpeciesData.hpp ../Includes/Screens/PromptTaps.hpp ../Includes/UI/SplitLayer.hpp $(DLOOK_SRCS) $(DLOOK_HDRS) $(THEME_SRCS) $(UI_SRCS) $(UI_HDRS) ../Sources/Screens/PlazaStyled.cpp $(CARD_STYLED) $(BATTLE_SRCS)
	@mkdir -p $(OUT)
	$(CXX) $(CXXFLAGS) -I stubs online_battle_hook_test.cpp $(sort $(SPECIES_SRCS) $(DLOOK_SRCS) $(THEME_SRCS) $(UI_SRCS) ../Sources/Screens/PlazaStyled.cpp $(CARD_STYLED) $(BATTLE_SRCS)) -o $@


# The Link Cable's question (LinkCable.cpp, cut out as it stands) in the three looks, libctrpf stood in by stubs/.
CABLE_SRCS := $(sort $(THEME_SRCS) $(UI_SRCS) ../Sources/UI/StyleD.cpp ../Sources/UI/Design.cpp ../Sources/Screens/GameMessageStyled.cpp ../Sources/Screens/PlazaStyled.cpp $(BATTLE_SRCS))
CABLE_HOST := tap_host.hpp
CABLE_HOST += online_battle_host.hpp online_host_keys.hpp
TESTS += $(OUT)/cable_question_test
$(OUT)/cable_question.inc: cut.py ../Sources/LinkCable.cpp
	@mkdir -p $(OUT)
	$(PYTHON) -I cut.py ../Sources/LinkCable.cpp "^        UI::Layer s_layer;" "^    std::string LinkCableName" > $@.tmp && mv $@.tmp $@
$(OUT)/cable_back.inc: cut.py ../Sources/LinkCable.cpp
	@mkdir -p $(OUT)
	$(PYTHON) -I cut.py ../Sources/LinkCable.cpp "^        void BackToBag" "^        u32 StepHook" > $@.tmp && mv $@.tmp $@
$(OUT)/cable_question_draw.inc: cut.py ../Sources/LinkCable.cpp
	@mkdir -p $(OUT)
	$(PYTHON) -I cut.py ../Sources/LinkCable.cpp "^    bool LinkCableTakesTaps" "^    std::string LinkCableFrame" > $@.tmp
	$(PYTHON) -I cut.py ../Sources/LinkCable.cpp "^    bool LinkCableOnScreen" "^    // Test only" >> $@.tmp && mv $@.tmp $@
$(OUT)/cable_question_test: cable_question_test.cpp $(OUT)/cable_question.inc $(OUT)/cable_back.inc $(OUT)/cable_question_draw.inc $(CABLE_HOST) stubs/CTRPluginFramework.hpp ../Includes/Screens/LinkTimes.hpp ../Includes/Screens/CardKit.hpp ../Includes/Screens/PromptTaps.hpp $(CABLE_SRCS) $(DLOOK_HDRS) $(UI_HDRS)
	@mkdir -p $(OUT)
	$(CXX) $(CXXFLAGS) -I stubs cable_question_test.cpp $(CABLE_SRCS) -o $@

FLOWHOOK_SRCS := $(sort $(CABLE_SRCS) ../Sources/Screens/OnlineBattleStyled.cpp)
TESTS += $(OUT)/online_flow_hook_test
$(OUT)/online_flow_hook_test: online_flow_hook_test.cpp stubs/CTRPluginFramework.hpp stubs/3ds.h stubs/3ds/types.h ../Sources/Screens/OnlineFlow.cpp ../Includes/Screens/OnlineFlow.hpp ../Includes/Screens/LinkTimes.hpp ../Includes/Screens/PromptTaps.hpp $(FLOWHOOK_SRCS) $(DLOOK_HDRS) $(UI_HDRS)
	@mkdir -p $(OUT)
	$(CXX) $(CXXFLAGS) -I stubs online_flow_hook_test.cpp $(FLOWHOOK_SRCS) -o $@

# The guest list as the game lays it out, read by OnlinePlaza.cpp's own 3DS part (its texts' 32-bit addresses through the test).
GUESTPAGE_SRCS := $(sort $(FLOWHOOK_SRCS) $(CARD_STYLED) ../Sources/Screens/OnlineFlow.cpp ../Sources/Screens/PlazaStyled.cpp)
TESTS += $(OUT)/plaza_guest_page_test
$(OUT)/plaza_guest_page_test: plaza_guest_page_test.cpp online_notice_samples.hpp stubs/CTRPluginFramework.hpp stubs/3ds.h stubs/3ds/types.h ../Sources/Screens/OnlinePlaza.cpp $(GUESTPAGE_SRCS) $(DLOOK_HDRS) $(UI_HDRS)
	@mkdir -p $(OUT)
	LC_ALL=C sed -e 's/(const void \*)text/AtText(text)/g' -e 's/reinterpret_cast<const u16 \*>(text)/((const u16 *)AtText(text))/g' ../Sources/Screens/OnlinePlaza.cpp > $(OUT)/online_plaza_reader.inc
	$(CXX) $(CXXFLAGS) -I stubs plaza_guest_page_test.cpp $(GUESTPAGE_SRCS) -o $@

TESTS += $(OUT)/online_trade_hook_test
TRADEHOOK_SRCS := $(sort ../Sources/Screens/OnlineBattle.cpp $(SPECIES_SRCS) $(DLOOK_SRCS) $(THEME_SRCS) $(UI_SRCS) ../Sources/Screens/PlazaStyled.cpp $(CARD_STYLED) $(BATTLE_SRCS))
$(OUT)/online_trade_hook_test: online_trade_hook_test.cpp online_battle_host.hpp tap_host.hpp online_host_keys.hpp stubs/CTRPluginFramework.hpp stubs/3ds/types.h ../Sources/Screens/OnlineTrade.cpp ../Includes/Screens/OnlineTrade.hpp ../Includes/Screens/LinkTimes.hpp ../Includes/Screens/PromptTaps.hpp ../Includes/Screens/AnswerTap.hpp $(TRADEHOOK_SRCS) $(DLOOK_HDRS) $(UI_HDRS)
	@mkdir -p $(OUT)
	$(CXX) $(CXXFLAGS) -I stubs -include online_host_keys.hpp online_trade_hook_test.cpp $(TRADEHOOK_SRCS) -o $@

$(OUT)/online_battle_draw_test: online_battle_draw_test.cpp online_notice_samples.hpp online_battle_host.hpp tap_host.hpp stubs/CTRPluginFramework.hpp stubs/3ds/types.h ../Sources/Screens/OnlineBattle.cpp ../Includes/Screens/OnlineBattle.hpp $(SPECIES_SRCS) ../Includes/SpeciesData.hpp $(DLOOK_SRCS) $(DLOOK_HDRS) $(THEME_SRCS) $(UI_SRCS) $(UI_HDRS) ../Sources/Screens/PlazaStyled.cpp $(CARD_STYLED) $(BATTLE_SRCS)
	@mkdir -p $(OUT)
	$(CXX) $(CXXFLAGS) -I stubs online_battle_draw_test.cpp $(sort $(SPECIES_SRCS) $(DLOOK_SRCS) $(THEME_SRCS) $(UI_SRCS) ../Sources/Screens/PlazaStyled.cpp $(CARD_STYLED) $(BATTLE_SRCS)) -o $@

TESTS += $(OUT)/link_trade_test
$(OUT)/link_trade_test: link_trade_test.cpp ../Includes/LinkTrade.hpp ../Includes/LinkGuard.hpp ../Includes/Screens/OnlineBattle.hpp
	@mkdir -p $(OUT)
	$(CXX) $(CXXFLAGS) link_trade_test.cpp -o $@

# Rank / series, handshake bar, entrance timing, chip rows, menu_motion = off.
$(OUT)/online_gaps_test: online_gaps_test.cpp ../Includes/Screens/OnlineBattle.hpp ../Includes/Screens/OnlineTrade.hpp ../Includes/UI/Entrance.hpp $(DLOOK_SRCS) $(DLOOK_HDRS) $(THEME_SRCS) $(UI_SRCS) $(UI_HDRS) ../Sources/Screens/PlazaStyled.cpp $(CARD_STYLED) $(BATTLE_SRCS)
	@mkdir -p $(OUT)
	$(CXX) $(CXXFLAGS) online_gaps_test.cpp $(sort $(DLOOK_SRCS) $(THEME_SRCS) $(UI_SRCS) ../Sources/Screens/PlazaStyled.cpp $(CARD_STYLED) $(BATTLE_SRCS)) -o $@

# The link guard's decisions and the Festival Plaza watch they take without the Plaza's session.
TESTS += $(OUT)/link_guard_test
$(OUT)/link_guard_test: link_guard_test.cpp ../Includes/LinkGuard.hpp
	@mkdir -p $(OUT)
	$(CXX) $(CXXFLAGS) link_guard_test.cpp -o $@

$(OUT)/battle_widescreen_test: battle_widescreen_test.cpp ../Includes/BattleWidescreen.hpp ../Includes/ReadablePages.hpp ../Includes/PaneHideMemo.hpp
	@mkdir -p $(OUT)
	$(CXX) $(CXXFLAGS) battle_widescreen_test.cpp -o $@
# MSVC equivalent (Developer Command Prompt, from tests/):
# cl /nologo /std:c++17 /EHsc /W4 /WX /I ../Includes battle_widescreen_test.cpp /Fe:build/battle_widescreen_test.exe /Fo:build/battle_widescreen_test.obj

SIDE_PANEL_SRCS := ../Sources/SidePanelsView.cpp ../Sources/UI/Raster.cpp ../Sources/UI/Record.cpp ../Sources/UI/Text.cpp ../Sources/UI/Font.cpp $(SETTINGS_SRCS)
$(OUT)/side_panels_test: side_panels_test.cpp $(SIDE_PANEL_SRCS) ../Includes/SidePanels.hpp ../Includes/BattleWidescreen.hpp $(UI_HDRS) $(SETTINGS_HDRS)
	@mkdir -p $(OUT)
	$(CXX) $(CXXFLAGS) side_panels_test.cpp $(SIDE_PANEL_SRCS) -o $@

run: $(TESTS)
	./$(OUT)/perf_gate_test
	./$(OUT)/shadow_gate_test
	./$(OUT)/fps60_pace_test
	./$(OUT)/ride_pager_test $(RIDE_PAGER_PREVIEW)
	./$(OUT)/ride_styled_test ../lang ../art/ui
	./$(OUT)/photo_mode_test
	./$(OUT)/link_guard_test
	./$(OUT)/link_trade_test
	./$(OUT)/festival_plaza_test $(OUT)
	./$(OUT)/screen_match_test
	./$(OUT)/scaled_checks_test
	./$(OUT)/online_plaza_test $(OUT)
	./$(OUT)/settings_view_test $(OUT)
	./$(OUT)/filter_test
	$(PYTHON) -I filter_command_test.py
	@mkdir -p previews
	./$(OUT)/side_panels_test previews
	./$(OUT)/field_fov_test
	./$(OUT)/field_npc_test
	./$(OUT)/zmove_text_test
	./$(OUT)/pelago_test $(OUT)
	./$(OUT)/blur_test
	$(PYTHON) -I blur_command_test.py
	./$(OUT)/battle_widescreen_test
	$(PYTHON) -I panel_command_test.py
	$(PYTHON) -I check_calls_test.py
	$(PYTHON) -I ../tools/check_calls.py
	./$(OUT)/panel_command_test
	./$(OUT)/image_test
	./$(OUT)/hires_test
	./$(OUT)/band_column_test
	./$(OUT)/layer_runs_test
	./$(OUT)/input_capture_test
	./$(OUT)/settings_test
	./$(OUT)/settings_menu_test
	./$(OUT)/settings_file_test
	./$(OUT)/field_settle_test
	./$(OUT)/answer_tap_test
	./$(OUT)/follower_rules_test
	./$(OUT)/panel_wait_test
	./$(OUT)/wild_extras_test
	./$(OUT)/catch_scenes_test
	./$(OUT)/quick_save_test
	./$(OUT)/record_test
	./$(OUT)/pc_anywhere_test
	./$(OUT)/party_data_test
	./$(OUT)/online_screens_test
	./$(OUT)/online_battle_draw_test
	./$(OUT)/online_battle_hook_test
	./$(OUT)/cable_question_test
	./$(OUT)/online_flow_hook_test
	./$(OUT)/plaza_guest_page_test
	./$(OUT)/online_trade_hook_test
	./$(OUT)/online_flow_test
	./$(OUT)/online_modal_test
	./$(OUT)/online_modal_old_test --old
	./$(OUT)/online_box_icons_test
	./$(OUT)/online_box_icons_old_test --old
	./$(OUT)/team_select_test ../lang
	./$(OUT)/xmenu_styled_test ../lang
	./$(OUT)/team_select_old_test --old
	./$(OUT)/learner_pick_test
	./$(OUT)/online_gaps_test
	./$(OUT)/action_queue_test
	@mkdir -p $(BATTLE_PREVIEW)
	./$(OUT)/battle_menu_test $(BATTLE_PREVIEW)
	./$(OUT)/battle_fast_input_test
	./$(OUT)/battle_switch_prompt_test $(BATTLE_PREVIEW)
	./$(OUT)/battle_hud_test
	./$(OUT)/video_styled_test ../lang ../art/ui
	./$(OUT)/plaza_styled_test ../lang ../art/ui
	./$(OUT)/online_calls_styled_test ../lang ../art/ui
	./$(OUT)/online_battle_styled_test ../lang ../art/ui
	./$(OUT)/game_message_styled_test ../lang ../art/ui
	./$(OUT)/online_trade_styled_test ../lang ../art/ui
	./$(OUT)/party_styled_test ../lang ../art/ui
	./$(OUT)/summary_styled_test ../lang ../art/ui
	./$(OUT)/response_test
	./$(OUT)/bag_styled_test ../lang ../art/ui
	./$(OUT)/boxes_styled_test ../lang ../art/ui
	./$(OUT)/dex_styled_test ../lang ../art/ui
	./$(OUT)/battle_panel_styled_test ../lang ../art/ui
	./$(OUT)/move_learn_styled_test ../lang ../art/ui
	./$(OUT)/move_info_styled_test ../lang ../art/ui
	./$(OUT)/battle_next_styled_test ../lang ../art/ui
	./$(OUT)/level_up_styled_test ../lang ../art/ui
	./$(OUT)/caught_styled_test ../lang ../art/ui
	./$(OUT)/game_helper_styled_test ../lang ../art/ui
	./$(OUT)/choice_styled_test ../lang ../art/ui
	./$(OUT)/tree_styled_test ../lang ../art/ui
	./$(OUT)/win_shape_test
	./$(OUT)/layer_boxes_test
	./$(OUT)/clothes_styled_test ../lang ../art/ui
	./$(OUT)/portrait_photo_test ../lang ../art/ui
	./$(OUT)/talk_styled_test ../lang ../art/ui
	./$(OUT)/title_styled_test ../lang ../art/ui
	./$(OUT)/setup_styled_test ../lang ../art/ui
	./$(OUT)/setup_screen_test
	./$(OUT)/shop_styled_test ../lang ../art/ui
	./$(OUT)/shop_money_test
	./$(OUT)/strip_styled_test ../lang ../art/ui
	./$(OUT)/notice_styled_test ../lang ../art/ui
	./$(OUT)/screen_buffer_test
	$(PYTHON) -I ../tools/gen_layouts.py --check
	@mkdir -p $(dir $(PREVIEW))
	./$(OUT)/ui_host_test $(PREVIEW)
	./$(OUT)/pillarbox_test ../analysis/private
	./$(OUT)/keyboard_styled_test ../lang ../art/ui
	./$(OUT)/xmenu_test $(XMENU_PREVIEW)
	./$(OUT)/keyboard_test $(KEYBOARD_PREVIEW)
	./$(OUT)/pokedex_test $(DEX_PREVIEW)
	./$(OUT)/native_screens_test $(SCREEN_PREVIEWS)
	./$(OUT)/passport_styled_test ../lang ../art/ui
	./$(OUT)/bag_test $(BAG_PREVIEW)
	./$(OUT)/map_styled_test ../lang ../art/ui
	./$(OUT)/map_test $(MAP_PREVIEW) $(PLACE_GARC)
	./$(OUT)/party_menu_test $(PARTY_PREVIEW)
	./$(OUT)/poke_icons_test
	./$(OUT)/boxes_test $(BOXES_PREVIEW)
	./$(OUT)/move_learn_test $(LEARN_PREVIEW) $(MOVE_GARC)
	./$(OUT)/rotom_styled_test ../lang ../art/ui
	./$(OUT)/rotom_field_test
	./$(OUT)/rotom_prompt_test $(ROTOM_PREVIEW) $(PLACE_GARC)
	./$(OUT)/theme_test $(THEME_PREVIEW)
	$(PYTHON) -I sigscan_test.py $(CODE_BIN)

clean:
	rm -rf $(OUT)

.PHONY: all run clean

# no online modal lets the game read through or answers a tap under it
# (OnlineBattle.cpp whole, OnlineTrade.cpp, OnlinePlaza.cpp). Also built with SD_COVER_MODALS=0,
# where the cases that bled must still fail (--old: the test sees the bleed it was written for).
TESTS += $(OUT)/online_modal_test $(OUT)/online_modal_old_test
run: $(OUT)/online_modal_test $(OUT)/online_modal_old_test
MODAL_SRCS := $(sort ../Sources/Screens/OnlineTrade.cpp $(SPECIES_SRCS) ../Sources/Screens/OnlineFlow.cpp $(DLOOK_SRCS) $(THEME_SRCS) $(UI_SRCS) ../Sources/Screens/PlazaStyled.cpp $(CARD_STYLED) $(BATTLE_SRCS))
MODAL_DEPS := online_modal_test.cpp online_battle_host.hpp tap_host.hpp stubs/CTRPluginFramework.hpp stubs/3ds/types.h ../Sources/Screens/OnlineBattle.cpp ../Includes/Screens/OnlineBattle.hpp ../Includes/Screens/OnlineTrade.hpp $(MODAL_SRCS) $(DLOOK_HDRS) $(UI_HDRS)
$(OUT)/online_modal_test: $(MODAL_DEPS)
	@mkdir -p $(OUT)
	$(CXX) $(CXXFLAGS) -I stubs -include online_host_keys.hpp online_modal_test.cpp $(MODAL_SRCS) -o $@
$(OUT)/online_modal_old_test: $(MODAL_DEPS)
	@mkdir -p $(OUT)
	$(CXX) $(CXXFLAGS) -DSD_COVER_MODALS=0 -I stubs -include online_host_keys.hpp online_modal_test.cpp $(MODAL_SRCS) -o $@

# The online trade box's icons (OnlineTrade.cpp with a faked icon service and
# the real PokeIconCache), and the old code (SD_ONLINE_BOX_ICONS=0) still showing only dots.
TESTS += $(OUT)/online_box_icons_test $(OUT)/online_box_icons_old_test
run: $(OUT)/online_box_icons_test $(OUT)/online_box_icons_old_test
BOXICON_SRCS := $(sort ../Sources/Screens/OnlineTrade.cpp $(SPECIES_SRCS) ../Sources/Screens/OnlineFlow.cpp ../Sources/UI/PokeIcons.cpp $(DLOOK_SRCS) $(THEME_SRCS) $(filter-out icon_service_stub.cpp,$(UI_SRCS)) ../Sources/Screens/PlazaStyled.cpp $(CARD_STYLED) $(filter-out icon_service_stub.cpp,$(BATTLE_SRCS)))
BOXICON_DEPS := online_box_icons_test.cpp online_battle_host.hpp tap_host.hpp stubs/CTRPluginFramework.hpp ../Sources/Screens/OnlineBattle.cpp ../Includes/Screens/OnlineTrade.hpp ../Includes/UI/IconService.hpp ../Includes/UI/PokeIcons.hpp $(BOXICON_SRCS) $(DLOOK_HDRS) $(UI_HDRS)
$(OUT)/online_box_icons_test: $(BOXICON_DEPS)
	@mkdir -p $(OUT)
	$(CXX) $(CXXFLAGS) -I stubs -include online_host_keys.hpp online_box_icons_test.cpp $(BOXICON_SRCS) -o $@
$(OUT)/online_box_icons_old_test: $(BOXICON_DEPS)
	@mkdir -p $(OUT)
	$(CXX) $(CXXFLAGS) -DSD_ONLINE_BOX_ICONS=0 -I stubs -include online_host_keys.hpp online_box_icons_test.cpp $(BOXICON_SRCS) -o $@

# The team select carousel (Screens/TeamSelect.cpp) at 400 / 320 x 240 in en and
# plugin/lang's es / pt-BR / de / it, and the old card (SD_TEAM_CAROUSEL=0) running off 320.
TESTS += $(OUT)/team_select_test $(OUT)/team_select_old_test
run: $(OUT)/team_select_test $(OUT)/team_select_old_test
TSEL_SRCS := ../Sources/Screens/TeamSelect.cpp ../Sources/UI/PokeIcons.cpp ../Sources/UI/Design.cpp ../Sources/UI/StyleD.cpp $(THEME_SRCS) $(filter-out icon_service_stub.cpp lang_stub.cpp,$(UI_SRCS))
TSEL_DEPS := team_select_test.cpp ../Includes/Screens/TeamSelect.hpp $(TSEL_SRCS) $(UI_HDRS) $(wildcard ../lang/*.json)
$(OUT)/team_select_test: $(TSEL_DEPS)
	@mkdir -p $(OUT)
	$(CXX) $(CXXFLAGS) -I stubs team_select_test.cpp $(TSEL_SRCS) -o $@
$(OUT)/team_select_old_test: $(TSEL_DEPS)
	@mkdir -p $(OUT)
	$(CXX) $(CXXFLAGS) -DSD_TEAM_CAROUSEL=0 -I stubs team_select_test.cpp $(TSEL_SRCS) -o $@

# "Choose a Pokémon": the player's A never gets to the game by itself, and the pick arrives with every size of party.
TESTS += $(OUT)/party_pick_test
run: party_pick_run
party_pick_run: $(OUT)/party_pick_test
	./$(OUT)/party_pick_test
$(OUT)/party_pick.inc: cut.py ../Sources/Screens/PartyScreen.cpp
	@mkdir -p $(OUT)
	$(PYTHON) -I cut.py ../Sources/Screens/PartyScreen.cpp "^    static const char .const ScenePick" "^    // --- Views ---" > $@.tmp && mv $@.tmp $@
$(OUT)/party_pick_test: party_pick_test.cpp $(OUT)/party_pick.inc ../Includes/Screens/PromptTaps.hpp
	@mkdir -p $(OUT)
	$(CXX) $(CXXFLAGS) party_pick_test.cpp -o $@

# Battle Tree, team select: accents, and the party's name in other languages, against the QR card.
TESTS += $(OUT)/tree_team_names_test
run: tree_team_names_run
tree_team_names_run: $(OUT)/tree_team_names_test
	./$(OUT)/tree_team_names_test
$(OUT)/tree_team_names.inc: cut.py ../Sources/Screens/BattleTree.cpp ../Sources/Screens/TeamSelect.cpp
	@mkdir -p $(OUT)
	$(PYTHON) -I cut.py ../Sources/Screens/TeamSelect.cpp "^    int TeamRingStep" "^$$" > $(OUT)/tree_team_find.inc
	$(PYTHON) -I cut.py ../Sources/Screens/BattleTree.cpp "^    static std::vector<TeamSlot> ReadRing" "^    // The slide" > $(OUT)/tree_team_ring.inc
	$(PYTHON) -I cut.py ../Sources/Screens/BattleTree.cpp "^            if .!s_ringRead" "^            if .index >= 0 && s_ringIndex" > $(OUT)/tree_team_step.inc
	$(PYTHON) -I cut.py ../Sources/Screens/BattleTree.cpp "^    // A Battle Box team's name|^    // The six of the team" "^    // The chosen team's six" > $@.tmp && mv $@.tmp $@
$(OUT)/tree_team_names_test: tree_team_names_test.cpp $(OUT)/tree_team_names.inc ../Sources/PartyData.cpp ../Includes/Screens/TeamSelect.hpp
	@mkdir -p $(OUT)
	$(CXX) $(CXXFLAGS) -I stubs tree_team_names_test.cpp ../Sources/PartyData.cpp -o $@

# The look's pictures: their loading task can't start (UI/Assets.cpp).
TESTS += $(OUT)/assets_start_test
run: assets_start_run
assets_start_run: $(OUT)/assets_start_test
	./$(OUT)/assets_start_test
$(OUT)/assets_start.inc: cut.py ../Sources/UI/Assets.cpp
	@mkdir -p $(OUT)
	$(PYTHON) -I cut.py ../Sources/UI/Assets.cpp "^    void RequestAssets" "^    std::string AssetsSummary" > $@.tmp && mv $@.tmp $@
$(OUT)/assets_start_test: assets_start_test.cpp $(OUT)/assets_start.inc
	@mkdir -p $(OUT)
	$(CXX) $(CXXFLAGS) assets_start_test.cpp -o $@



# No text names a button by its letter: the bar under it may show another sign.
run: button_words_run
button_words_run: button_words_test.py
	$(PYTHON) -I button_words_test.py

# The battle Bag: a lift counts only for the item the finger was put down on.
TESTS += $(OUT)/battle_bag_lift_test
run: battle_bag_lift_run
battle_bag_lift_run: $(OUT)/battle_bag_lift_test
	./$(OUT)/battle_bag_lift_test
$(OUT)/battle_bag_lift.inc: cut.py ../Sources/Screens/BattleScreen.cpp
	@mkdir -p $(OUT)
	$(PYTHON) -I cut.py ../Sources/Screens/BattleScreen.cpp "^        // Same count/cursor/pocket" "^        // On the Bag's list by" > $@.tmp && mv $@.tmp $@
$(OUT)/battle_bag_lift_test: battle_bag_lift_test.cpp $(OUT)/battle_bag_lift.inc
	@mkdir -p $(OUT)
	$(CXX) $(CXXFLAGS) battle_bag_lift_test.cpp -o $@

# The X menu in Alola Edge and Honeycomb (Screens/XMenuStyled.cpp), 21 Dec.
TESTS += $(OUT)/xmenu_styled_test
run: $(OUT)/xmenu_styled_test
XSTY_SRCS := ../Sources/Screens/XMenuStyled.cpp ../Sources/Screens/XMenuGrid.cpp ../Sources/ActionQueue.cpp ../Sources/UI/Slices.cpp ../Sources/UI/Design.cpp $(THEME_SRCS) $(filter-out lang_stub.cpp,$(UI_SRCS))
$(OUT)/xmenu_styled_test: xmenu_styled_test.cpp ../Includes/Screens/XMenuStyled.hpp ../Includes/Screens/XMenuGrid.hpp ../Includes/UI/SliceTable.inc $(XSTY_SRCS) $(UI_HDRS) $(wildcard ../lang/*.json)
	@mkdir -p $(OUT)
	$(CXX) $(CXXFLAGS) -I stubs xmenu_styled_test.cpp $(XSTY_SRCS) -o $@

# Items 35-39: no English text left in the Current look, and everything fits.
TESTS += $(OUT)/english_text_test
run: english_text_run
english_text_run: $(OUT)/english_text_test
	./$(OUT)/english_text_test
CUTS := $(PYTHON) -I cut.py ../Sources/Screens/
$(OUT)/en_details.inc: cut.py ../Sources/Screens/BoxDetails.cpp
	@mkdir -p $(OUT)
	($(CUTS)BoxDetails.cpp "constexpr UI::Rect InfoArea" "^$$"; $(CUTS)BoxDetails.cpp "^    static int Number" "^    static void Show.UI::Layer") > $@.tmp && mv $@.tmp $@
$(OUT)/en_search.inc: cut.py ../Sources/Screens/DexSearch.cpp
	@mkdir -p $(OUT)
	($(CUTS)DexSearch.cpp "^    struct Search" "^    static Search s_now"; $(CUTS)DexSearch.cpp "constexpr UI::Rect Area" "$$"; $(CUTS)DexSearch.cpp "^    static std::string SearchTitle|^    static void DrawPicker" "^    bool DexSearchOnScreen") > $@.tmp && mv $@.tmp $@
$(OUT)/en_entry.inc: cut.py ../Sources/Screens/DexEntry.cpp
	@mkdir -p $(OUT)
	($(CUTS)DexEntry.cpp "^    struct Entry" "$$"; $(CUTS)DexEntry.cpp "constexpr UI::Rect Area" "$$"; $(CUTS)DexEntry.cpp "^    static void Draw.UI::Canvas" "^    bool DexEntryOnScreen") > $@.tmp && mv $@.tmp $@
$(OUT)/en_marks.inc: cut.py ../Sources/Screens/PcMarking.cpp
	@mkdir -p $(OUT)
	($(CUTS)PcMarking.cpp "^    struct Marks" "^    static Marks s_now"; $(CUTS)PcMarking.cpp "constexpr UI::Rect Area" "$$"; $(CUTS)PcMarking.cpp "^    static constexpr s32 CellW" "^    int PcMarkingHitTest"; $(CUTS)PcMarking.cpp "^    static void DrawMark" "^    bool PcMarkingOnScreen") > $@.tmp && mv $@.tmp $@
$(OUT)/en_shop.inc: cut.py ../Sources/Screens/ShopScreen.cpp
	@mkdir -p $(OUT)
	($(CUTS)ShopScreen.cpp "^    struct Shop" "^    static Shop s_now"; $(CUTS)ShopScreen.cpp "constexpr UI::Rect ListArea" "$$"; $(CUTS)ShopScreen.cpp "constexpr s32 RowPitch" "$$"; $(CUTS)ShopScreen.cpp "^    static std::string Digits" "^    bool ShopUp"; $(CUTS)ShopScreen.cpp "^    static void Coin" "^    static void DrawMoney"; $(CUTS)ShopScreen.cpp "^    struct Sell" "^    static Sell s_sellNow"; $(CUTS)ShopScreen.cpp "constexpr UI::Rect SellArea" "^    // What a tap at"; $(CUTS)ShopScreen.cpp "^    static void DrawSell.UI::Canvas &canvas, const Sell &s.$$" "^    bool SellOnScreen") > $@.tmp && mv $@.tmp $@
ENGLISH_INCS := $(addprefix $(OUT)/,en_details.inc en_search.inc en_entry.inc en_marks.inc en_shop.inc)
ENGLISH_SRCS := $(addprefix ../Sources/Screens/,BagList.cpp BoxesGrid.cpp KeyboardGrid.cpp MoveLearnMenu.cpp MoveLearnStyled.cpp PokedexList.cpp RidePager.cpp RideStyled.cpp NativeScreen.cpp) ../Sources/BoxData.cpp ../Sources/MoveData.cpp ../Sources/ScreenMatch.cpp ../Sources/UI/PokeIcons.cpp ../Sources/Lang.cpp $(BATTLE_SRCS) $(filter-out lang_stub.cpp,$(UI_SRCS))
$(OUT)/english_text_test: english_text_test.cpp $(ENGLISH_INCS) $(ENGLISH_SRCS) stubs/CTRPluginFramework.hpp $(UI_HDRS) $(wildcard ../lang/*.json)
	@mkdir -p $(OUT)
	$(CXX) $(CXXFLAGS) -I stubs english_text_test.cpp $(ENGLISH_SRCS) -o $@

# What our screens do with a tap on what they drew (Screens/DrawnTaps.hpp).
TAPS_SRCS := $(sort $(THEME_SRCS) $(PSTY_SRCS) $(UI_SRCS)) lang_stub.cpp icon_service_stub.cpp
run: way_out_run
way_out_run: $(OUT)/clothes_taps_test $(OUT)/shop_taps_test $(OUT)/pc_card_taps_test $(OUT)/dex_taps_test $(OUT)/skip_cover_taps_test $(OUT)/map_close_tap_test
	./$(OUT)/clothes_taps_test
	./$(OUT)/shop_taps_test
	./$(OUT)/pc_card_taps_test
	./$(OUT)/dex_taps_test
	./$(OUT)/skip_cover_taps_test
	./$(OUT)/map_close_tap_test
run: clothes_ends_run
TESTS += $(OUT)/clothes_ends_test
clothes_ends_run: $(OUT)/clothes_ends_test
	./$(OUT)/clothes_ends_test
$(OUT)/clothes_read.inc: ../Sources/Widescreen.cpp
	@mkdir -p $(OUT)
	awk '/^    static constexpr int KiseSlots/ { a = 1 } a { print } a && /^    static constexpr int ShopSlots/ { exit }' $< > $@
	awk '/^    static std::string Utf8\(const u16 \*text, unsigned max\)$$/ { a = 1 } a { print } a && /^    }/ { exit }' $< >> $@
	awk '/^    bool KisekaeScreenText/ { a = 1 } a { print } a && /^    }/ { exit }' $< >> $@
$(OUT)/clothes_ends_test: clothes_ends_test.cpp taps_host.hpp $(OUT)/clothes_read.inc ../Sources/Screens/KisekaeScreen.cpp ../Sources/Screens/ClothesStyled.cpp $(TAPS_SRCS) $(UI_HDRS) $(SETTINGS_HDRS)
	@mkdir -p $(OUT)
	$(CXX) $(CXXFLAGS) -I stubs clothes_ends_test.cpp ../Sources/Screens/ClothesStyled.cpp $(sort $(TAPS_SRCS)) -o $@
TESTS += $(OUT)/clothes_taps_test
$(OUT)/clothes_taps_test: clothes_taps_test.cpp taps_host.hpp ../Sources/Screens/KisekaeScreen.cpp ../Sources/Screens/ClothesStyled.cpp ../Includes/Screens/DrawnTaps.hpp ../Includes/Screens/PromptTaps.hpp ../Includes/Screens/AnswerTap.hpp stubs/3ds.h stubs/CTRPluginFramework.hpp $(TAPS_SRCS) $(UI_HDRS)
	@mkdir -p $(OUT)
	$(CXX) $(CXXFLAGS) -I stubs clothes_taps_test.cpp ../Sources/Screens/ClothesStyled.cpp $(sort $(TAPS_SRCS)) -o $@
TESTS += $(OUT)/shop_taps_test
$(OUT)/shop_taps_test: shop_taps_test.cpp taps_host.hpp ../Sources/Screens/ShopScreen.cpp ../Sources/Screens/ShopStyled.cpp ../Includes/Screens/ShopStyled.hpp ../Includes/Screens/DrawnTaps.hpp stubs/3ds.h stubs/CTRPluginFramework.hpp $(TAPS_SRCS) $(UI_HDRS)
	@mkdir -p $(OUT)
	$(CXX) $(CXXFLAGS) -I stubs shop_taps_test.cpp $(sort ../Sources/Screens/PartyMenu.cpp $(SHOP_LOOK) $(TAPS_SRCS)) -o $@
TESTS += $(OUT)/pc_card_taps_test
$(OUT)/pc_card_taps.inc: cut.py ../Sources/Screens/Boxes.cpp
	@mkdir -p $(OUT)
	$(PYTHON) -I cut.py ../Sources/Screens/Boxes.cpp "^    static bool s_takesTaps = false" "^    // The keys a tap stands for" > $@.tmp
	$(PYTHON) -I cut.py ../Sources/Screens/Boxes.cpp "^    static BoxCard CardNow" "^    static void HandleInput" >> $@.tmp && mv $@.tmp $@
$(OUT)/pc_card_taps_test: pc_card_taps_test.cpp taps_host.hpp $(OUT)/pc_card_taps.inc ../Sources/Screens/FieldChoice.cpp ../Sources/Screens/PcMarking.cpp ../Sources/BoxData.cpp stubs/3ds.h stubs/CTRPluginFramework.hpp $(TAPS_SRCS) $(UI_HDRS)
	@mkdir -p $(OUT)
	$(CXX) $(CXXFLAGS) -I stubs pc_card_taps_test.cpp ../Sources/Screens/PcMarking.cpp $(sort $(BOXES_SRCS) $(LISTTAP_SRCS) $(TAPS_SRCS)) -o $@
TESTS += $(OUT)/pc_release_test
run: pc_release_run
pc_release_run: $(OUT)/pc_release_test
	./$(OUT)/pc_release_test
$(OUT)/pc_release_test: pc_release_test.cpp taps_host.hpp $(OUT)/pc_card_taps.inc ../Sources/InputCapture.cpp ../Sources/Screens/FieldChoice.cpp ../Sources/BoxData.cpp stubs/3ds.h stubs/CTRPluginFramework.hpp $(TAPS_SRCS) $(UI_HDRS)
	@mkdir -p $(OUT)
	$(CXX) $(CXXFLAGS) -I stubs pc_release_test.cpp $(sort ../Sources/InputCapture.cpp ../Sources/Screens/PcMarking.cpp $(BOXES_SRCS) $(LISTTAP_SRCS) $(TAPS_SRCS)) -o $@
TESTS += $(OUT)/dex_taps_test
$(OUT)/dex_list_taps.inc: cut.py ../Sources/Screens/Pokedex.cpp
	@mkdir -p $(OUT)
	$(PYTHON) -I cut.py ../Sources/Screens/Pokedex.cpp "^    static DexTap DrawnHit" "^    void PokedexUpdate" > $(OUT)/dex_hit.inc
	$(PYTHON) -I cut.py ../Sources/Screens/Pokedex.cpp "^        // Taps .phones, Mac; testers" "^        if .show.$$" > $@.tmp && mv $@.tmp $@
$(OUT)/dex_taps_test: dex_taps_test.cpp taps_host.hpp $(OUT)/dex_list_taps.inc ../Sources/Screens/DexSearch.cpp ../Includes/Screens/DrawnTaps.hpp stubs/3ds.h stubs/CTRPluginFramework.hpp $(DSTY_SRCS) $(TAPS_SRCS) $(UI_HDRS)
	@mkdir -p $(OUT)
	$(CXX) $(CXXFLAGS) -I stubs dex_taps_test.cpp $(sort $(DSTY_SRCS) ../Sources/PartyData.cpp $(TAPS_SRCS)) -o $@
TESTS += $(OUT)/skip_cover_taps_test
$(OUT)/skip_cover_taps_test: skip_cover_taps_test.cpp taps_host.hpp ../Sources/Screens/SkipHint.cpp ../Includes/Screens/SkipHint.hpp ../Includes/Screens/DrawnTaps.hpp stubs/3ds.h stubs/CTRPluginFramework.hpp $(TAPS_SRCS) $(UI_HDRS)
	@mkdir -p $(OUT)
	$(CXX) $(CXXFLAGS) -I stubs skip_cover_taps_test.cpp $(sort $(TAPS_SRCS)) -o $@
TESTS += $(OUT)/map_close_tap_test
$(OUT)/map_keep.inc: cut.py ../Sources/Cursor.cpp
	@mkdir -p $(OUT)
	$(PYTHON) -I cut.py ../Sources/Cursor.cpp "^    static volatile u32 s_keepAt" "^    static bool IsTouching" > $@.tmp && mv $@.tmp $@
$(OUT)/map_close_tap_test: map_close_tap_test.cpp taps_host.hpp $(OUT)/map_keep.inc ../Includes/Screens/MapCloseTap.hpp ../Includes/Screens/ListDrag.hpp stubs/3ds.h stubs/CTRPluginFramework.hpp $(TAPS_SRCS) $(UI_HDRS)
	@mkdir -p $(OUT)
	$(CXX) $(CXXFLAGS) -I stubs map_close_tap_test.cpp $(sort $(TAPS_SRCS)) -o $@
# The host's touch block, as main.cpp sends it.
TESTS += $(OUT)/touch_block_test
run: touch_block_run
touch_block_run: $(OUT)/touch_block_test
	./$(OUT)/touch_block_test
$(OUT)/touch_block.inc: cut.py ../Sources/main.cpp
	@mkdir -p $(OUT)
	$(PYTHON) -I cut.py ../Sources/main.cpp "^            // The game's Text Speed .or instant_text" "^        OneScreen::CursorUpdate" > $@.tmp && mv $@.tmp $@
# Who keeps the touch from the game (Cursor.cpp), and the scene read that lets them go (main.cpp); the owners that stay.
$(OUT)/touch_hide.inc: cut.py ../Sources/Cursor.cpp ../Sources/main.cpp ../Sources/LinkCable.cpp ../Sources/Screens/SetupScreen.cpp ../Sources/Screens/StarsMenu.cpp ../Sources/Screens/SkipHint.cpp ../Sources/Screens/PanelHint.cpp
	@mkdir -p $(OUT)
	$(PYTHON) -I cut.py ../Sources/Cursor.cpp "^        // A screen that takes taps itself" "^        s32 seen = n;" > $(OUT)/touch_hide_read.inc
	$(PYTHON) -I cut.py ../Sources/main.cpp "^        static const u32 ScenePollFrames" "^        if .frames % 15 == 0." > $(OUT)/touch_scene.inc
	$(PYTHON) -I cut.py ../Sources/Screens/SetupScreen.cpp "^    static constexpr u32 TouchOwner" "^" | sed 's/TouchOwner/SetupOwner/' > $(OUT)/touch_stays.inc
	$(PYTHON) -I cut.py ../Sources/LinkCable.cpp "^        constexpr u32 TouchOwner" "^" | sed 's/TouchOwner/LinkOwner/' >> $(OUT)/touch_stays.inc
	$(PYTHON) -I cut.py ../Sources/Screens/StarsMenu.cpp "^    static constexpr u32 TouchOwner" "^" | sed 's/TouchOwner/StarsOwner/' >> $(OUT)/touch_stays.inc
	$(PYTHON) -I cut.py ../Sources/Screens/SkipHint.cpp "^        static constexpr u32 TouchOwner" "^" | sed 's/TouchOwner/SkipOwner/' >> $(OUT)/touch_stays.inc
	$(PYTHON) -I cut.py ../Sources/Screens/PanelHint.cpp "^    static const u32 Owner" "^" | sed 's/Owner/HintOwner/' >> $(OUT)/touch_stays.inc
	$(PYTHON) -I cut.py ../Sources/Cursor.cpp "^    // The owners that held the touch at the last scene change" "^    void CursorKeepOut" > $@.tmp && mv $@.tmp $@
$(OUT)/touch_block_test: touch_block_test.cpp $(OUT)/touch_block.inc $(OUT)/touch_hide.inc ../Includes/InputCapture.hpp
	@mkdir -p $(OUT)
	$(CXX) $(CXXFLAGS) touch_block_test.cpp -o $@
TESTS += $(OUT)/panel_hint_test
run: panel_hint_run
panel_hint_run: $(OUT)/panel_hint_test
	./$(OUT)/panel_hint_test
$(OUT)/panel_hint_test: panel_hint_test.cpp taps_host.hpp ../Sources/Screens/PanelHint.cpp ../Includes/Screens/PanelHint.hpp stubs/3ds.h stubs/CTRPluginFramework.hpp $(TAPS_SRCS) $(BSTY_SRCS) $(PCSTY_SRCS) ../Sources/Screens/VideoStyled.cpp $(UI_HDRS)
	@mkdir -p $(OUT)
	$(CXX) $(CXXFLAGS) -I stubs panel_hint_test.cpp ../Sources/Screens/VideoStyled.cpp $(sort $(TAPS_SRCS) $(BSTY_SRCS) $(PCSTY_SRCS)) -o $@

# A double tap in the shop.
TESTS += $(OUT)/shop_double_tap_test
run: shop_double_tap_run
shop_double_tap_run: $(OUT)/shop_double_tap_test
	./$(OUT)/shop_double_tap_test
$(OUT)/shop_double_tap_test: shop_double_tap_test.cpp ../Sources/Screens/ShopScreen.cpp stubs/3ds.h stubs/CTRPluginFramework.hpp $(SHOP_LOOK) $(UI_HDRS)
	@mkdir -p $(OUT)
	$(CXX) $(CXXFLAGS) -I stubs shop_double_tap_test.cpp $(sort $(SHOP_LOOK) $(LISTTAP_SRCS) $(THEME_SRCS) $(UI_SRCS) ../Sources/Screens/PartyMenu.cpp ../Sources/ActionQueue.cpp) -o $@

# The game's scene stack: every reader looks at all of it.
TESTS += $(OUT)/scene_stack_test
run: scene_stack_run
scene_stack_run: $(OUT)/scene_stack_test
	./$(OUT)/scene_stack_test
$(OUT)/keyboard_scan.inc: cut.py ../Sources/Screens/Keyboard.cpp
	@mkdir -p $(OUT)
	$(PYTHON) -I cut.py ../Sources/Screens/Keyboard.cpp "^    // Follows .path. to the keyboard" "^    // --- OSD callback" > $@.tmp && mv $@.tmp $@
$(OUT)/learn_read.inc: cut.py ../Sources/Screens/MoveLearn.cpp
	@mkdir -p $(OUT)
	$(PYTHON) -I cut.py ../Sources/Screens/MoveLearn.cpp "^    static LearnRead ReadLearn" "^    }" > $@.tmp && echo "    }" >> $@.tmp && mv $@.tmp $@
$(OUT)/teach_read.inc: cut.py ../Sources/Party.cpp
	@mkdir -p $(OUT)
	$(PYTHON) -I cut.py ../Sources/Party.cpp "^    TeachScreenState ReadTeachScreen" "^    // The Pok" > $@.tmp && mv $@.tmp $@
$(OUT)/save_report.inc: cut.py ../Sources/QuickSave.cpp
	@mkdir -p $(OUT)
	$(PYTHON) -I cut.py ../Sources/QuickSave.cpp "^    static int Report" "^    bool QuickSaveRunning" > $@.tmp && mv $@.tmp $@
$(OUT)/battle_top.inc: cut.py ../Sources/Battle.cpp
	@mkdir -p $(OUT)
	$(PYTHON) -I cut.py ../Sources/Battle.cpp "^        // The open menu on the scene stack" "^        const u32 vtable = top" > $@.tmp && mv $@.tmp $@
$(OUT)/scene_stack_test: scene_stack_test.cpp $(OUT)/battle_top.inc $(OUT)/keyboard_scan.inc $(OUT)/learn_read.inc $(OUT)/teach_read.inc $(OUT)/save_report.inc ../Includes/SceneStack.hpp ../Includes/KeyboardOpen.hpp
	$(CXX) $(CXXFLAGS) scene_stack_test.cpp -o $@

# The suite's own recipe is on "run: $(TESTS)" alone: a second "run:" with a recipe replaces it (make keeps the last one),
# and most tests then never run, without an error. Every other test runs by a target of its own.
run: makefile_recipes_run
makefile_recipes_run:
	@test -n "$(SUITE_CHECK)" || awk '/^run:/ { r = ($$0 == "run: $$(TESTS)") ? 0 : NR; next } r && NR == r + 1 && /^\t/ { print "Makefile:" r ": a run line with a recipe of its own replaces the suite recipe"; bad = 1 } { r = 0 } END { exit bad }' Makefile
# And whatever the cause: make's own dry run of "run" has to start every program in TESTS (suite_check.py).
run: suite_check_run
suite_check_run:
	@test -n "$(SUITE_CHECK)" || $(MAKE) -n -s --no-print-directory run SUITE_CHECK=1 | $(PYTHON) -I suite_check.py Makefile
