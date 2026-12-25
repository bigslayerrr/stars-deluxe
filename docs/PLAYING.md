# Playing Pokémon Stars Deluxe

Stars Deluxe is Pokémon Ultra Sun on one 16:9 screen, with the menus redrawn in HD. It is
an unofficial fan project and contains no game files: you need your own copy of the game.

## What you need

- An Android phone or handheld (Android 10 or newer), an Apple-silicon Mac, or a 64-bit
  Windows 10/11 PC (community build by HXW: see below). On a phone the on-screen buttons
  stand in for a controller (see step 6 of the Android install); on a Mac or PC use a controller or the
  keyboard. Built and tested on the AYN Thor and on M-series Macs; other devices may work but
  haven't been tested as much.
- Your own copy of **Pokémon Ultra Sun (USA)**, dumped from your own cartridge or download, and
  its **v1.2 update**, both decrypted. These are not included and must never be shared:
  Stars Deluxe does not provide or link to game files. Ultra Moon and other games don't work:
  the app says "This isn't Pokémon Ultra Sun" (once for each game), and **Start anyway** starts
  it as the plain game, without Stars Deluxe.
  If the app says "This file is encrypted, so Stars Deluxe can't use it" (or, on a phone, "This
  game file is still encrypted"), decrypt it on your own modded 3DS with GodMode9: press A on
  the file, choose "CIA image options" (for a `.3ds` or `.cci` file "NCSD image options"), then
  "Decrypt file". The new copy is in `gm9/out` on the SD card. Or dump it again following the
  dumping guide at 3ds.hacks.guide.
- The Stars Deluxe download for your device, from the project's release page only:
  - Android: `StarsDeluxe-<version>.apk` (the `-android.zip` holds the same app with this guide
    and the source).
  - Mac: `StarsDeluxe-<version>-macos-arm64.zip`.
  - Windows: `StarsDeluxe-<version>-windows.zip`.

  You don't need the loose `usum-onescreen-<version>.3gx`: the apps put the plugin in place
  themselves.

## Recommended specs

- **Android**: Android 10 or newer (64-bit), 6 GB of RAM or more. Best on a Snapdragon with an
  Adreno 730 or newer (Snapdragon 8 Gen 1 and up, the AYN Thor), or a Mali-G710 or newer /
  Immortalis. Older Adreno, older Mali (most budget MediaTek phones) and PowerVR work but more
  slowly: the app starts them at 2x (1x on the weakest) and some on OpenGL ES.
  On a slow phone, also try X menu › Options › Experimental › Following Pokémon: Off (frees the memory and
  time the walking Pokémon takes).
- **Mac**: Apple silicon (M1 or newer), macOS 13.4 or later. Intel Macs aren't supported.
- **Windows** (community build by HXW): 64-bit Windows 10 or 11, a GPU with Vulkan (best) or
  OpenGL 4.3.
- **All**: your own Pokémon Ultra Sun (USA) and its v1.2 update, and about 1 GB free.

## Install on Android

1. Download `StarsDeluxe-<version>.apk` from the release page. Allow your file manager or
   browser to "install unknown apps", install it, then you can switch that permission off again.
   If Google Play Protect warns about an unknown app, tap **More details > Install anyway** (or
   **Install without scanning**). The app isn't on the Play Store, so Play Protect doesn't know it.
2. Open Stars Deluxe: Get started, allow file access, then **Select User Folder**. In the
   picker go to the top of your storage, make a new folder named `StarsDeluxe` and use it.
   (The picker may open inside another app's folder, such as Azahar's `3ds` folder: don't
   use that one, or the two apps would share saves and settings.) Then **Applications**: the
   folder that has your Ultra Sun game file (`.3ds` or `.cci`). If your game is a `.cia` file,
   it won't show there: install it with **Install CIA file** as in step 3. After that the app
   starts it by itself, as it does a game file: no need to tap it.
3. Install the v1.2 update: on the app's home screen, **Options (…) > Install CIA file**, and
   pick your v1.2 update file (about 67 MB; a file of several GB is the game itself). Keep about
   1 GB free and wait. When the install ends, the app shows the result in a window:
   - It worked: the app asks whether to start the game now. After that the game starts by
     itself each time you open the app.
   - The file is encrypted: nothing was installed. Decrypt it first (see "What you need"), then
     install the decrypted copy.
   - The file isn't valid: it is damaged or badly converted. Dump it again.
   - The install was stopped: install it again.

   Until the update is in, the app stays on its home screen. Don't choose **Start anyway**
   before that: without the update the game runs without Stars Deluxe.
4. Nothing else to copy: the app puts the Stars Deluxe plugin in place itself, and updates it
   when you install a newer app. (If you replace the plugin with your own build after that, the
   app leaves yours alone and says so. To go back, delete
   `sdmc/luma/plugins/00040000001B5000/usum-onescreen.3gx` in your user folder and start the app.)
5. Is it working? You'll see the Stars Deluxe night-sky title screen with its own music.
   If the plain game starts instead, Stars Deluxe tells you why on screen (usually the v1.2
   update is missing). Without the update, tapping the game in the list asks first: **Install
   the update**, **Start anyway** or **Back**.
6. On a phone, the on-screen buttons show by themselves when no controller is connected. If
   they don't (some phones report a built-in controller), press **Back** (or swipe back from
   the screen's edge) while playing to open the side menu, then **Overlay Options > Show
   Controller Overlay**. It stays on from then on; the same switch hides them again.
   They also come up by themselves when a controller goes away, and hide again when it is back.
   ZL, ZR and the C-stick (for the Map, the touch cursor and Pokémon Refresh) are there from
   the start; if you played an older version, turn them on in **Overlay Options > Toggle Controls**.

**Updating:** install the new APK over the old one. Don't uninstall first. Your saves are in
the `StarsDeluxe` folder; back them up before every update (see below).

## Install on macOS (Apple silicon)

Needs a Mac with Apple silicon (M1 or newer) and macOS 13.4 (Ventura) or later; Intel Macs
can't run this build.

1. Unzip `StarsDeluxe-<version>-macos-arm64.zip` and move `Stars Deluxe.app` (in the
   unzipped folder) to Applications.
2. The app isn't signed by an Apple developer account, so macOS blocks the first start:
   - Double-click the app once. macOS says it can't check it: click **Done** or **Cancel**
     (not Move to Trash).
   - Open System Settings > Privacy & Security, scroll down and click **Open Anyway** under the
     Stars Deluxe message, then enter your password. The button only appears after that first
     try, and only for about an hour.

   Only needed once. (If macOS says the app "is damaged", run
   `xattr -dr com.apple.quarantine "/Applications/Stars Deluxe.app"` in Terminal.)
3. Install the v1.2 update: **File > Install Game Update...** and pick the update's `.cia`
   (or drag the `.cia` onto the window). Then add your game: if the game list is empty,
   double-click it and pick the folder with your Ultra Sun file. Double-click Ultra Sun to play.
   If the update isn't in yet, the app offers to install it first, then asks whether to start.
   The plugin is put in place automatically, as on Android.
4. The keyboard works right away (the keys are under "Controls"); a controller has to be set up
   once: connect it, open the settings (**Stars Deluxe > Settings...** in the menu bar), go to
   **Controls > Input** and click **Auto Map**. Click OK, press the A (right) button on the
   controller within five seconds, then click OK in the settings.
5. Your data (saves, settings) lives in `~/Library/Application Support/Stars Deluxe`, separate
   from any Azahar you have.

**Updating (Mac):** quit Stars Deluxe, replace `Stars Deluxe.app` in Applications with the new
one, and start it (macOS may ask "Open Anyway" once more). Your saves and settings stay; the new
plugin is put in place on the first start.

If it still won't open after "Open Anyway", check the chip and macOS version in Apple menu >
About This Mac. If those are fine and the app closes on its own, the Console app's Crash Reports
(the newest "azahar" entry) and `azahar_log.txt` from `~/Library/Application Support/Stars
Deluxe/log/` tell us why: attach both to your report.

## Install on Windows (community build)

> **Community build by HXW.** Stars Deluxe for Windows is a community port by HXW (Waysel07 on
> GitHub), not something we set out to make. HXW built the port and has done most of the Windows
> work since: keeping it to one window, the full-screen fix, the HD interface showing in window
> capture (OBS, Discord streams) and 21:9 ultrawide support. It's had less testing than Android
> and Mac, so it isn't perfect: if something looks wrong, post in #bug-reports with "Windows" in
> the title and attach `azahar_log.txt` (see below).

Needs 64-bit Windows 10 or 11 and a GPU with OpenGL 4.3 or Vulkan.

Stars Deluxe for Windows is its own app (Azahar with the mod built in), not a mod for an Azahar
you already have: don't put the zip or its files in Azahar's `mods` or `load` folder.

1. Unzip `StarsDeluxe-<version>-windows.zip` anywhere (for example `C:\Games`) and start
   `Stars Deluxe.exe`. It isn't signed, so SmartScreen may say "Windows protected your PC":
   click **More info > Run anyway**. Only needed once. If **Smart App Control** blocks it
   instead (there is no Run anyway button), Windows won't open unsigned apps while Smart App
   Control is on. The only way round it is to turn Smart App Control off in Windows Security >
   App & browser control: that is your choice to make. We can't sign the app.
2. Install the v1.2 update: **File > Install Game Update...** and pick the update's `.cia`
   (or drag the `.cia` onto the window). Then add your game: if the game list is empty,
   double-click it and pick the folder with your Ultra Sun file. Double-click Ultra Sun to play.
   If the update isn't in yet, the app offers to install it first, then asks whether to start.
   The plugin is put in place automatically.
3. The keyboard works right away (the keys are under "Controls"); a controller has to be set up
   once: connect it, open **Emulation > Configure...**, go to **Controls > Input** and click **Auto Map**. Click OK, press
   the A (right) button on the controller within five seconds, then click OK in the settings.
4. Your data (saves, settings) lives in `%APPDATA%\Stars Deluxe`, separate from any Azahar you
   have. To keep everything beside the exe instead (a portable install), make a folder named
   `user` next to `Stars Deluxe.exe` before the first start.

**Updating (Windows):** close Stars Deluxe, unzip the new version (it comes in its own folder,
named after the version) and start the `Stars Deluxe.exe` in it. Your saves and settings stay in
`%APPDATA%\Stars Deluxe`; the new plugin is put in place on the first start. If it closes on its
own, attach `azahar_log.txt` from `%APPDATA%\Stars Deluxe\log\` to your report.

**Updating a portable install:** if you made a `user` folder beside the exe, move it from the old
version's folder into the new one, next to `Stars Deluxe.exe`, before the first start. Without it
the app starts empty, with no game and no save. Nothing is lost then: close the app, move the
folder over and start it again. The log is in `user\log\`.

## Both legendaries

In Stars Deluxe the postgame Cosmog evolves into **Lunala** (Cosmoem at level 53), so one Ultra
Sun save can hold both Solgaleo and Lunala. Save tools like PKHeX may call that Lunala impossible
for Ultra Sun, and Pokémon Bank / HOME may refuse it; in the game it plays like any other Pokémon.

## Shiny legendaries

The legendaries and Ultra Beasts you battle (Necrozma, Solgaleo, the Tapus...) and gifts like
Type: Null can be shiny in Stars Deluxe: save in front of one and soft-reset to hunt. Press
**Select** for the Stars Deluxe menu, where **Shiny odds** sets the chance per roll (1 in 8192,
4096 as in the original game, 2048, 1365 like the Shiny Charm, 1024 or 512); the Shiny Charm still
adds its extra rolls on top. PKHeX may call a shiny legendary impossible; in the game it's a
normal Pokémon.

## Your save

The game saves inside the app's folder, under
`sdmc/Nintendo 3DS/<zeros>/<zeros>/title/00040000/001b5000/data/00000001/main`.
Keep a copy of `main` somewhere safe, especially before installing an update.

Stars Deluxe also keeps a few copies by itself. Each time the game starts and your save has changed, and about every half
hour when you save in a long session, it puts a copy in `save-copies/Ultra Sun/<date and time>/` inside the app's folder:
the last five, and the last one of each of the last seven days you played. If the game says your save is corrupted, or
something went wrong, close Stars Deluxe, take `main` from the copy you want and put it in the save folder above, replacing
the one there. The `README.txt` in `save-copies` has the steps. These copies are on the same device, so still keep one of
your own somewhere else.

## Bring your own save

Already playing Ultra Sun on a 3DS? You can continue that adventure in Stars Deluxe if you
have a backup of **your own** save made with a save manager such as Checkpoint or JKSM. An
Ultra Sun backup is a single file named `main` (445,440 bytes). Stars Deluxe uses the same
file: nothing to convert. Never download or share other people's saves.

**Before you start**

- Start the game in Stars Deluxe once and save, so the save folder exists.
- Make a copy of the `main` that is already there (your Stars Deluxe progress). Copying your
  3DS save over it replaces it.

**Android (AYN Thor and others)**

1. Close Stars Deluxe.
2. Open the save folder: in the app, open the game's menu and choose **Open Save Data
   Folder**, or browse to
   `StarsDeluxe/sdmc/Nintendo 3DS/<long folder>/<long folder>/title/00040000/001b5000/data/00000001/`
   (the two long folder names are all zeros).
3. Copy your backup's `main` into that folder, replacing the one there.
4. Start the game. The title screen's Continue loads your trainer and team.

**macOS**

1. Quit Stars Deluxe.
2. In the game list, right-click Ultra Sun and choose **Open > Save Data Location** (or use
   File > Open Stars Deluxe Folder > SDMC and go to `Nintendo 3DS/.../title/00040000/001b5000/data/00000001/`).
3. Copy your backup's `main` there, replacing the one there, and start the game.

**Windows**

1. Close Stars Deluxe.
2. In the game list, right-click Ultra Sun and choose **Open > Save Data Location** (or open
   `%APPDATA%\Stars Deluxe\sdmc\Nintendo 3DS\` and go to `.../title/00040000/001b5000/data/00000001/`).
3. Copy your backup's `main` there, replacing the one there, and start the game.

**Taking it back to your 3DS.** The save stays a normal Ultra Sun save: the Stars Deluxe
plugin changes what you see, never the save file. Copy `main` out of the same folder and
restore it with your save manager. Keep your original 3DS backup until you have checked the
game on the console.

**What has been tested** (27 Nov 2026, AYN Thor): a real console Ultra Sun save (US, game
v1.2) copied in as above loaded with its trainer, team and play time; saving in Stars Deluxe
and copying the file back out gave a valid save that loaded again. Saves also move between
the Android and Mac versions. Not tested yet: restoring onto a real 3DS, saves from European
or Japanese cartridges, and saves from game version 1.0. Use an Ultra Sun save: Ultra Moon is
a different game and is not supported.

## Controls

Everything the game does on its bottom (touch) screen is on buttons and the top screen.

**Keyboard (Mac and Windows).** The game's hints show the 3DS buttons. On a keyboard they are:

| 3DS button | Key |
|---|---|
| A / B / X / Y | A / S / Z / X |
| L / R | Q / W |
| ZL / ZR | 1 / 2 |
| START / SELECT | M / N |
| D-pad | T (up), F (left), G (down), H (right) |
| Circle Pad | arrow keys |
| C-stick | I (up), J (left), K (down), L (right) |

So "B Back" is S, "hold Y" is X, and the Stars Deluxe menu (Select) is N. You can change the
keys in the settings, under **Controls > Input**.

| Where | Button | What it does |
|---|---|---|
| Cut-scenes | Y held (about half a second) | Cutscene Skip: skips to the next choice; B stops it (see below) |
| Overworld | X | Menu (a dock on the right; the field stays in view) |
| Overworld | Y | Ride Pager |
| Overworld | R + Y | Quick save (a small "Saved · time" note at the top right) |
| Overworld | ZR | Map (the game's Rotom map, large; walk with it open, B closes) |
| Overworld | Up (Mac: also a click on the game) | Talk to Rotom when "Rotom wants to talk" shows; Left / Right pick its answers |
| Battle | D-pad | Commands on a diamond: up Fight, right Bag, down Run, left Pokémon |
| Battle, moves | D-pad, A | The moves on the same diamond; A uses the one highlighted |
| Battle, moves | L | The move's description |
| Battle, moves | R | Z-Power, Mega Evolution or Ultra Burst (Necrozma with Ultranecrozium Z) on/off (the Z-Move's name shows above it) |
| Bag | L / R | Pocket |
| Party, PC | Y | Move a Pokémon / its details |
| PC | L / R | Previous / next box; held, keeps turning (one box per turn of the game's own animation) |
| Pokémon Refresh | ZL held + C-stick | Pet: the hand rubs the Pokémon |
| Pokémon Refresh | Y | Poké Bean tray open / shut |
| Pokémon Refresh | Left / Right, A | With the tray open: the hand onto a bean, A feeds it |
| Pokémon Refresh | X, then Left / Right, A | Switch Pokémon (A on the one chosen) |
| Pokémon Refresh | B | Shut the tray, or leave |
| Poké Pelago | L / R, START | Previous / next isle; Mohn's menu |
| Poké Pelago | B | Leave Poké Pelago (in Mohn's menus: back, or No) |
| Anywhere | L + R (keyboard: F9; fn + F9 on a MacBook) | Show the game's own bottom screen (cycles off, small, large; off, large on the HD battle pages); in the Poké Finder, Photo Club camera and Mantine Surf only F9, since L/R are the game's there |
| Anywhere | ZL | Touch the bottom screen at the cursor (C-stick moves it) |

The few game screens that have no HD version yet show the bottom screen in a window by
themselves; L + R does it by hand.

**Cutscene Skip.** In a cut-scene, hold Y for about half a second (a ring fills while you
hold). The game then answers each message for you and plays the scene's steps quickly, so
nothing is missed: you get the same items and end up in the same place. It stops by itself
at every choice (yes / no, a list) and when you have to type a name, so those stay yours;
press B to stop it and watch. It does nothing in battles. To change it: X menu > Options > Cutscene Skip
(Hold, Press: one press of Y, or Off), or `cutscene_skip` in the settings file.

**Inkay → Malamar** needs the console upside down while Inkay levels up (Lv. 30+). On Android
turn the device upside down; it uses the real motion sensor. On a computer (Mac or Windows),
hold the right mouse button on the game picture, drag straight up about 160 px (a quarter turn; dragging further
is fine, the tilt stops there) and keep holding while you give Inkay its Rare Candy or win the
battle that levels it. If it does not evolve, try the same with a drag straight down.

## Settings (`usum-onescreen.ini`)

Read when the game starts. The useful ones:

- `party_bar = menu` (default, `[battle]`): the party bar under your Pokémon in battle shows
  only while you choose a command (it also steps aside during attacks); `always` keeps it up,
  `off` never shows it (the Pokémon command still lists your party).
- `battle_size = small` (default, `[battle]`; medium until beta.29): draws the battle display
  (plates, party bar, command and move menus, messages) at 80 %, each part toward its own
  corner. `medium` draws it at full size, `extra_small` at 65 %. `minimal` draws one slim
  bar per Pokémon instead of the plates: name, level, HP (with the numbers on your side), a
  status chip and the shiny star; no types, stat changes or party bar. Also in the game's
  Options (X menu > Options), as "Battle Size" (Medium / Small / Extra Small / Minimal) under
  the game's own settings. A settings file still on the old default (medium) moves to small
  once, the first time beta.29 or later starts; choosing Medium again keeps it.
- `fps60 = field` (default): 60 frames per second while walking in the overworld (battles,
  menus, events and riding a Ride Pager Pokémon stay at 30, as the game made them). It runs the game's logic twice as often,
  so it needs the app's emulated CPU clock at 200% and the resolution at 4x or lower (both the
  app's defaults; 6x and above drop below 60 even on the Thor, and OpenGL is slower than Vulkan
  there); at 100% the Thor managed only 35-39 fps. `fps60 = off` for the game's own 30.
- `edge_blur = on` (default) or `off` (experimental): the game's soft blur along the screen edges;
  at the emulator's higher resolutions it shows as a ghosted border. `off` skips it (new; tell us
  if anything looks wrong with it).
- `fps60_player = smooth` (default) or `steady`: with 60 fps on, your own character's limbs move
  at 60 too; `steady` keeps them at the game's own 30 (the camera and movement stay at 60), if you
  prefer that look.
- `follower = off` (default, `[display]`) or `on`: your party's first Pokémon walks behind you
  in the field (not on a ride or on the water). Off frees its memory; X menu > Options > Experimental > Following Pokémon switches it while
  playing (it goes back into its ball, or comes out).
- `cutscene_skip = hold` (default), `press` or `off`: hold Y in a cut-scene to skip it
  (see "Cutscene Skip" under Controls), one press of Y, or never.
- `instant_text`, `battle_messages`, `battle_bars`: faster text and battles.
- `probe_gate = off`, `black_check = always`, `battle_gate = off` (`[perf]`): only if a menu of ours
  comes up late, stays too long or never shows. The mod then looks at the game's screens every
  frame again, as it did up to 0.2.0, which costs speed on weaker phones. Tell us if one helps.
- `glyphs`: the button icons (3ds, xbox, playstation, nintendo).
- `save_key`, `pc_key`, `map_key`, `panel_key`, `touch_key`: the shortcuts above.

Delete the file to get the defaults back.

## Known limits

- Features that used Nintendo's servers (GTS, Wonder Trade, Battle Spot) are gone. Festival
  Plaza's Link Trade and Link Battle work over the internet through Stars Deluxe Online. Both
  players join it: on Android, tap **Stars Deluxe Online** in the app; on Mac and Windows,
  choose **Multiplayer > Join Stars Deluxe Online**. Then pick **Play with a friend** (you both
  type the same word) or **Play with anyone**. In the game, press X, open Festival Plaza, pick
  Link Trade or Link Battle and choose each other. Both players need the same version of Stars
  Deluxe. What the server sees: README, "Privacy".
- QR Scanner: the Android app has no camera access, so the scanner sees nothing there. On Mac
  and Windows, the emulator's camera settings (System > Camera, Camera Image Source: Still Image)
  can show the scanner a QR code saved as an image file; we haven't tested it ourselves.
- Some rarely used screens are still the game's own, shown in a window: the Pokédex
  search's Shape picker, Poké Pelago's islands (with L / R, START and B on buttons, see Controls), the Photo Album (its menus in the corner,
  the photo in view), Pokémon Refresh and the Rotom map.
- On phones the HD screens take taps: the battle commands, moves, targets, Pokémon list and
  Bag, the X menu, the Ride Pager, the Options and the Stars Deluxe menu (Select), move
  learning, the Party (its list and options), the Bag (tap an item, tap it again to open it;
  the pocket name's halves turn the pocket), the PC boxes, the Pokédex and its search, the
  Poké Mart and the clothing shops, the Trainer Passport, the title menu, "Rotom wants to
  talk", the overworld's message box (as A) and choice lists, and the HD name keyboard. In
  the overworld itself a tap does nothing (use the on-screen buttons, see step 6 of the
  Android install); where the game's own screen is shown (L + R, Poké Pelago), taps work on
  it. The game plays in landscape only.
- The PC's HD screen is the Pokémon view. Its item mode and the Battle Box are the game's own:
  press L + R to show the game's screen, then X switches between the three (Pokémon, items,
  Battle Box); L + R again when you're done.
- The Ride Pager's + (a ride on the D-pad) is set on the game's own screen too: L + R, then tap +.
- Opening the Pokédex takes about 4 seconds; most of it is the game's own opening animation.
- The HD menus are translated into Spanish, French, German, Italian and Brazilian Portuguese
  (by the community; thanks below). They follow your game's language; for Portuguese, set
  `language = pt-BR` in usum-onescreen.ini. Menu texts added since the last translation show
  in English until they're translated, and other game languages get English menus.
- When a Pokémon is sent out, the camera can cut while it is still mid-leap (a large Pokémon for
  one frame) or after a small one has dropped below the close-up. That's the game's own timing.
- Battles were checked wild, SOS, against trainers in singles and doubles, in a Battle Royal
  (whose four small HP bars are the game's own) and in the Battle Tree's Multi battles
  (where you pick targets on the game's own screen, shown in the corner). With two foes, the target cards
  say how well the chosen move hits by type alone (an ability such as Levitate is not
  counted), and only foes can be targeted from the HD cards (the game's own screen,
  L + R, can target your partner).
- Screens that have no HD version show the game's own screen large (the fly map); Pokémon
  Refresh, the Photo Album, the maps and Festival Plaza show it centred.

## Reporting bugs

Report Stars Deluxe bugs on this project's GitHub Issues page (the "Bug report" form), not to
Azahar or to the USUM One Screen plugin: their developers don't support this modified build.
Say which device, the app version, what you did and what you saw; a screenshot helps. Add the
logs: on Android, while the game runs press Back (or swipe in from the screen's edge) to open
the in-game menu and choose **Export logs**. It saves one zip, named `report-<date>-<time>.zip`,
in the `reports` folder inside the folder you picked as your Stars Deluxe user folder (open it
with the phone's Files app; it holds the logs and settings, no saves). If the app closes before
you can reach that menu, send the files themselves: `log/azahar_log.txt` and
`log/azahar_log.old.txt` in your Stars Deluxe user folder (each start moves the last run's log to
`.old`, so grab them right after the crash), plus `sdmc/usum-onescreen.log`. On macOS,
attach `usum-onescreen.log` and `usum-onescreen.ini` from
`~/Library/Application Support/Stars Deluxe/sdmc/` and `azahar_log.txt` from its `log/` folder.
Restarted the game since the bug? `usum-onescreen.prev.log`, next to `usum-onescreen.log`, is the
log of the session before (from beta.10).
Never attach or link game files, saves from someone else's game, or keys.

## Unsupported but reported working

- **Steam Deck / Linux PC with Waydroid** (a tester, Dec 2): starts only with **Settings >
  Graphics > Graphics API: OpenGL ES** (Vulkan closes it at startup). The Android app runs there
  through ARM translation, so expect it to be slower than on a phone or handheld. Buttons: map
  them in Settings > Controls (press each button when asked; a keyboard or the Deck's controls,
  as Waydroid presents them, should work the same way).

## Performance (AYN Thor, 4x resolution)

The overworld runs at 60 fps (59.5-59.7 measured in the regression runs on the Thor); battles
and menus run at the game's own 30 fps. The first wild battle after starting the app can
hitch briefly as it begins (the emulator prepares the battle code once); later encounters
start smoothly. Over seventy 30-minute test runs and a 38.8-hour
session passed without slowdowns building up. On phones with a GPU below the Thor's class
(Adreno under 730, older Mali, PowerVR) the app starts at 2x with no texture filter instead; a
value you set yourself stays. If your device struggles, lower the resolution to 1x or 2x in the app's settings first
(a Switch running Android went from about 15 to 25-30 fps that way); `fps60 = off` in
`usum-onescreen.ini` gives the game's original 30 fps everywhere. Turning off the Pokémon that
follows you (X menu > Options > Experimental > Following Pokémon, or `follower = off`) also helps.

## Thank you, beta testers

Thank you to the beta testers in the Stars Deluxe Discord: your reports, clips and logs are
behind many of the fixes in every release.

- **HXW (Waysel07)**, for creating the Windows version and every Windows fix since.
- **Dowflamingow**, for the French translation of the menus.
- **Duet**, for the Spanish, German, Italian and Brazilian Portuguese menu translations.
