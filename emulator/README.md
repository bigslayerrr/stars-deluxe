# Emulator fork

Stars Deluxe runs on a lightly patched [Azahar](https://github.com/azahar-emu/azahar)
(GPL). The patches here apply to tag `2126.2`:

```sh
git clone --depth 1 -b 2126.2 --recurse-submodules https://github.com/azahar-emu/azahar.git
cd azahar && git apply ../emulator/stars-deluxe.patch
git -C externals/dynarmic apply ../../../emulator/dynarmic.patch
mkdir -p src/android/app/src/main/assets/plugin       # the app installs the plugin it carries:
cp ../plugin/usum-onescreen.3gx src/android/app/src/main/assets/plugin/   # build it first (plugin/)
cp -R ../emulator/ui src/android/app/src/main/assets/ui   # the UI styles' panels, drawn by name (desktop: Resources/ui or ui/ beside the exe)
mkdir -p src/android/app/src/main/assets/stars-ui      # the battle screens' D art (UI only, no game art):
cp ../plugin/art/ui/battle-d/*.png ../plugin/art/ui/battle-e/*.png ../plugin/art/ui/common-d/*.png ../plugin/art/ui/menu-d/*.png ../plugin/art/ui/menu-e/*.png src/android/app/src/main/assets/stars-ui/
cd src/android && ./gradlew assembleVanillaRelease      # JDK 17-21, NDK 27.3.13750724, CMake 3.25+
```

`stars-deluxe.patch`: own application id (installs beside stock Azahar),
app name, and defaults of Single Screen, 16:9, 4x resolution, emulated CPU clock 200% (the
plugin's 60 fps overworld runs the game's logic twice as often), 3GX plugin loader on,
second-display output off, touch overlay hidden. It also maps the
built-in controller once on first run, since a fresh install has no bindings.
It also fixes a crash in the plugin loader on a soft reset (L+R+Start): while the game
relaunches there is no current process, and `PLG_LDR::OnMemoryChanged` dereferenced it
(found 26 Nov on the Mac). After that fix the plugin still didn't come back after a soft reset:
the relaunch rebuilds the emulated system with the same process id and the old process never
reaches `OnProcessExit`, so the loader believed its plugin was still loaded. `OnProcessRun` now
forgets a plugin still marked loaded (a process runs once) without freeing its memory, which went
with the old system, and loads it again (checked on the Mac 27 Nov: title screen back).

`dynarmic.patch` (the JIT, `externals/dynarmic`, 0BSD): keeps compiled code across a guest
cache flush when its code bytes are unchanged. Each compiled block remembers a hash of the guest
code it came from. On the guest's "invalidate the entire instruction cache" (the plugin's hook
library does this whenever a hook is switched on or off, twice per battle), only blocks whose
bytes changed are dropped; before, all compiled code was thrown away and the whole game was
recompiled during the encounter flash (holds of 50-120 ms on the Thor). Blocks dropped by a
range invalidation (the game unloading and reloading its battle and field modules) are kept
aside and relinked, not recompiled, if the same bytes come back at the same address. arm64
backend only (Android and Apple-silicon Macs); other backends clear as before. In
`stars-deluxe.patch`, `SVC::InvalidateEntireInstructionCache` calls the new
`InvalidateChangedCode` for the running process.

A second part (arm64 only): a compiled block that went is taken off the lists that say which block jumps where, and one
that can't come back is forgotten altogether. Those lists only grew, with every module the game loads over another one
(each menu does), and with them the time to link and unlink a block: in a long session the menus opened slower and
slower. The compiled code itself stays where it is.

In `stars-deluxe.patch`, a save state is written whole or not at all (`savestate_atomic.h`): into a file of its own
beside the old one, flushed to the disk, its size checked, and only then put in the old one's place. Where Android gives
the folder by a picker, a file can't be replaced in one step, so the old one steps aside first; the list and the next
load find it there if the app was closed in between. What a closed app leaves behind goes with the slot's next save or load.

In the same patch, a texture pack whose `pack.json` is broken, or leaves an option out, no longer closes the app at
the start: the option is then what it is without a `pack.json`, and a line in the log says so.

In the same patch, Android writes its default settings only where there is no `config.ini`, or an empty one. A file that
is there but can't be read stays as it is, and the app goes on with the defaults in memory; saving one setting never
writes a file back that only came back empty.

In `stars-deluxe.patch`, the generated vertex shaders declare `gl_Position` invariant on Android
as well as Apple (upstream does it on Apple only). Without it, Mali phones (seen on a Dimensity 8400,
Dec 2026) drew black dithered patches on lit character and Pokémon models in cutscenes and battles:
the game draws those models again in a later pass that keeps only pixels of equal depth, and the
positions came out slightly different between shaders. Vulkan gets it in the `gl_PerVertex` block;
OpenGL ES (non-separable programs, no such block) gets a plain `invariant gl_Position;`.

On Android with OpenGL ES on a Mali GPU, the vertex shader's temporaries and outputs
(`reg_tmp*`, `vs_out_attr*`) are also declared `precise` (`GLSL::g_precise_vs`, set by the OpenGL
driver check). An earlier build had it on every Android GPU, and Adreno drivers (650 and 710, Vulkan and
OpenGL ES, stock and Turnip) closed the app compiling the first shaders, so it is Mali-only. Invariance alone wasn't enough on a Mali-G615 (Poco X6 Pro, OpenGL ES, Dec 2026):
the driver still fused multiply-adds differently between programs and left dark speckles. Accurate
Multiplication hid them but stutters. `precise` only stops that contraction (core in `320 es` and
Vulkan GLSL 450); it doesn't do Accurate Multiplication's extra checks.

`InstallCIA` returns `ErrorInvalid` when the title it just copied can't be read as an NCCH (DSi titles
aside). Upstream only checks for encryption there and reports success, and the desktop game list then
hides the title and its "Installed Titles" row.

Notes: without `git-lfs`, check out `externals/teakra` with the LFS filter disabled
(`git -c filter.lfs.smudge= -c filter.lfs.process= -c filter.lfs.required=false reset --hard`).

## Modified files (GPL notice)

Stars Deluxe contributors changed Azahar `2126.2` between 20 November 2026 and the date of each
release; `git log -- emulator/stars-deluxe.patch` has every change with its date. The patch is
the full list. In short:

- **New files** (GPLv2 or any later version, like Azahar):
  `overlay/` (StarsOverlayView, StarsTitle, StarsTitleMusic, StarsPlugin, StarsLogs, GameFontHd),
  `utils/StarsPaths.kt`, `utils/StarsOnline.kt`, `utils/StarsRooms.kt`, `res/values/stars_styles.xml`,
  the launcher icon drawables and art, `assets/title/`, the Nunito font (SIL OFL, licence beside it),
  and on the desktop `src/citra_qt/stars_overlay.*`, `stars_title.*`, `stars_title_music.*`,
  `multiplayer/stars_rooms.h`.
- **Changed Android files**: `build.gradle.kts`, `AndroidManifest.xml`, `CitraApplication`,
  `NativeLibrary`, `EmulationActivity`, the settings model and presenter, the directory,
  emulation, games, home-settings and setup fragments, `NetPlayDialog`, `NetPlayManager`, `MainActivity`,
  `DirectoryInitialization`, `DocumentsTree`, `EmulationMenuSettings`, `ThemeUtil`, `HomeViewModel`,
  `jni/config.cpp`, `jni/native.cpp`, and layouts, menu, launcher, strings and themes resources.
- **Changed desktop files**: `citra_qt.cpp/.h`, `main.ui`, `aboutdialog.ui`, the configure and
  per-game dialogs, `configuration/config.cpp`, `uisettings.h`, `multiplayer/state.cpp/.h`,
  `user_data_migration.cpp`, both `CMakeLists.txt`.
- **Changed core files**: `common/settings.cpp/.h`, `common/common_paths.h`, and the 3GX
  plugin loader `core/hle/service/plgldr/plgldr.cpp/.h` (the soft-reset fixes above).

## HD overlay

The plugin stays the owner of menu layout, logic and input. While the host draws, each of
the plugin's UI layers records what it draws (rectangles, lines, text as strings, images by
address) into a display-list slot instead of rasterising at 400x240
(`plugin/Includes/UI/Record.hpp`, magic `SDXOVL3`).

- `NativeLibrary.starsOverlayBlock()` (jni/native.cpp) finds the block in the 3GX address
  range `0x07000000..0x07400000`, sets the host flag, and returns the bytes.
- `NativeLibrary.starsReadMemory()` reads image pixels the lists refer to by address.
- `overlay/StarsOverlayView.kt` replays the lists with vector graphics at the display's
  resolution, above the game surface, scaled by height/240 and centred.

Because recording happens in the plugin's `Canvas` and `Layer`, every native screen goes
through it; there is no per-screen code on the host.

## Title screen

From boot until the game's own menu (Continue / New Game) the plugin keeps one full-screen
layer up that holds a single `OpArt` command (art 1, the title). The host then draws the whole
Stars Deluxe title itself at display resolution, over the game's opening and title: a night
sky (gradient, drifting nebulae, twinkling stars, two constellations, a shooting star every
9 s), the logo with a soft float and a shine every 7 s, a pulsing PRESS START, and a small
fan-project line. One press of Start or A gets to the game's menu (the plugin presses Start
again while the game is still on its opening); B from that menu brings the title back.
`overlay/StarsTitle.kt` (Android) and `src/citra_qt/stars_title.cpp` (desktop) draw the same
design. The logo is a bundled image, `assets/title/logo.png` in the APK (in the patch) and
`Resources/title-logo.png` in the Mac app (copy `art/logo/stars-deluxe-logo.png` there after a
build); without it a plain wordmark stands in. `art/logo/cutout.py` lifts the logo off its navy
render background. The intro: the sky fades up, a star is born where the emblem lands, a flash
and the logo lands with a little overshoot, a shockwave and sparkle burst, then 14 slow rays and a
breathing halo behind the emblem, rising star dust, twinkles and a shine on the logo.

## Title theme

While the Stars Deluxe title or its Continue menu is up, the host plays our own title theme
in place of the game's title music. The theme is "Starlight over the Sea", an original piece
(`art/music/`, see its README).

- **Files.** The theme is `assets/title/theme.m4a` in the APK (in the patch) and `Resources/title-theme.m4a` in the Mac app. Copy `art/music/stars-deluxe-title.m4a` there after a build; `tools/package-mac.sh` does it. Without the file the game's own music plays.
- **Decoding.** The theme is decoded once into memory and played by the host: `overlay/StarsTitleMusic.kt` (MediaCodec into an AudioTrack, on a thread of its own) and `src/citra_qt/stars_title_music.cpp` (QAudioDecoder into a QAudioSink).
- **Start.** The music starts on the same tick as the title layer, so the bloom at 0.9375 s meets the logo landing at 950 ms. The first 50 ms are skipped to cover the output's latency.
- **Loop.** After the intro it loops from frame 285000 to 4125000 (5.94 s to 85.94 s at 48 kHz), by sample count, so the loop is exact. A decoder that keeps the AAC encoder delay is detected from where the first sound starts, and the loop points move with it.
- **Menu.** In menu mode the music plays on. If the title's layer blinks off and comes back as the menu, the music carries on. If it was not playing, it fades in from the loop start.
- **Leaving.** When the title goes away (the game loads the save), the music holds for 400 ms, then fades out over 600 ms.
- **Pause.** On Android, pausing the app or the emulation stops the music; it comes back with the title.
- **The game's audio.** It is silent while the music plays and returns as the music fades, through `Settings::stars_game_gain`. That gain is applied in `Settings::Volume()` and never saved, so the user's volume setting is untouched. On Android, `NativeLibrary.starsGameGain()` sets it and answers with the user's volume, which the music follows too.
- **Test hook.** The Mac overlay's test line (`usum-overlay.txt`) shows the state: `music playing pos … gain … loops … game … offset …`.

## Desktop (macOS) build

The same patch carries a desktop version of the overlay for the Qt frontend,
`src/citra_qt/stars_overlay.{h,cpp}`: a port of `StarsOverlayView.kt`, `GameFontHd.kt` and
the block glue in `native.cpp` to `QPainter` (same block format, drawing, motion, page fades
and HD game font). It is a frameless, transparent, click-through tool window kept over the
render window's top screen, polled every 16 ms on the GUI thread; the bottom-screen panel
switches the renderer to a custom layout just as on Android. Nunito is bundled into the app's
Resources. Without the plugin there is no block and the window stays hidden.
The menus' and battle screens' D / E pictures (`plugin/art/ui/battle-d`, `battle-e`, `menu-d`, `menu-e`,
`common-d`) go into one file, `stars-ui.pack` in Resources (beside the exe on Windows), written by
`tools/pack-ui.py` when packaging (`tools/package-mac.sh`, `package-windows.ps1`) and read by
`src/citra_qt/stars_ui_pack.h`: one file opened instead of some 2,600. Without a whole pack the app
takes single files from `stars-ui/` there, as a build of one's own may have them.

Built on an Apple Silicon Mac without Homebrew or admin rights (tools in a local venv,
Qt 6.10.3 and MoltenVK downloaded by Azahar's own CMake):

```sh
python3 -m venv buildtools && buildtools/bin/pip install cmake ninja
export PATH=$PWD/buildtools/bin:$PATH
cmake -S azahar -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DENABLE_TESTS=OFF \
  -DENABLE_ROOM=OFF -DENABLE_QT_TRANSLATION=OFF -DENABLE_WEB_SERVICE=OFF \
  -DENABLE_LIBRETRO=OFF -DCMAKE_OSX_ARCHITECTURES=arm64
ninja -C build azahar      # build/bin/Release/azahar.app
```

Test hook: `usum-overlay.req` on the SD card makes the window save what it draws as
`usum-overlay.png` plus a state line (`tools/psd.py overlay NAME`), since the plugin's own
screenshots show only the emulated screen.

## Desktop (Windows) build (community)

A community port by HXW (Waysel07 on GitHub). The Windows zip attached to each public release is
built by this repository's Windows workflow (Actions); the team has no Windows machine to test it
on. Rebuild from each release's patches.

The overlay code is plain Qt, so Windows needs the same patches plus
`stars-deluxe-windows.patch` (data in `%APPDATA%\Stars Deluxe` instead of Azahar's folder, and
the release version on the title and in the log via `-DSTARS_VERSION`, and Single Window Mode
always on, its menu entry removed: off, the game list stayed beside the game as a second window). On Windows the overlay is
an owned tool window of the main window, so it stays above the game picture and hides with it
when minimised. In full screen the window keeps a one-pixel border (Qt's `setHasBorderInFullScreen`,
through the private `Qt6::GuiPrivate`): a borderless full-screen OpenGL/Vulkan window can be put
into direct flip by Windows, and the overlay over it then disappeared until the game lost focus
(player, beta.3; depends on the GPU driver and monitor setup). Built with Visual Studio 2022 (Desktop C++ workload; its CMake
and Ninja), Qt downloaded by Azahar's own CMake.

`stars-deluxe-21x9.patch` (Windows only, applied after the Windows patch) adds ultrawide: the
picture follows the plugin's `[display] aspect` in `usum-onescreen.ini`. `16:9` and `16:10`
keep their shape. `21:9` (or any value over 2.0) fills the window, and the window's exact shape
is sent to the plugin as `aspect <w/h>`, so 2560x1080, 3440x1440 and 3840x1600 all fill without
bars; in a window that isn't wider than 16:9 the picture is a 16:9 one and the plugin is told so.
What belongs at the picture's edge is moved there by the plugin, as on Android. On a monitor wider
than 16:9 the host sets flag 128, and Options offers Screen Shape. While the game runs, the overlay checks the
ini's modified time (every 15 frames). When it changes, the new aspect is applied at once. The
launcher's 21:9 switch uses this. The log line "picture aspect follows the plugin's aspect" is
also how the launcher tells that a build has it.

Check out with `core.autocrlf=false`, or the patches won't apply:

```bat
git -c core.autocrlf=false clone --depth 1 -b 2126.2 --recurse-submodules https://github.com/azahar-emu/azahar.git .local\azahar-src
cd .local\azahar-src
git apply ..\..\emulator\stars-deluxe.patch
git apply ..\..\emulator\stars-deluxe-windows.patch
git apply ..\..\emulator\stars-deluxe-21x9.patch
git -C externals\dynarmic apply ..\..\..\..\emulator\dynarmic.patch
cd ..
"C:\Program Files\Microsoft Visual Studio\2022\Community\VC\Auxiliary\Build\vcvars64.bat"
cmake -S azahar-src -B azahar-win-build -G Ninja -DCMAKE_BUILD_TYPE=Release -DENABLE_TESTS=OFF ^
  -DENABLE_ROOM=OFF -DENABLE_QT_TRANSLATION=OFF -DENABLE_WEB_SERVICE=OFF -DENABLE_LIBRETRO=OFF ^
  -DSTARS_VERSION=0.1.0-beta.2
ninja -C azahar-win-build citra_meta
```

Then `powershell -File tools\package-windows.ps1 -Version 0.1.0-beta.2` makes
`dist\StarsDeluxe-<version>-windows.zip`: `Stars Deluxe.exe` with Qt, the plugin, Nunito, the title
logo and theme beside it (the overlay looks next to the executable first). It uses
`plugin\usum-onescreen.3gx` if you built it, else `.local\release\usum-onescreen-<version>.3gx`
(the release's prebuilt plugin). The JIT patch's keep-compiled-code path is arm64 only, so on x64
the encounter flash may hitch as it does in stock Azahar.
