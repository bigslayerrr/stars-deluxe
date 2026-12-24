# Stars Deluxe FAQ and troubleshooting

Stars Deluxe is a free, unofficial fan project: a modified 3DS emulator, based on Azahar, that
plays your own copy of Pokémon Ultra Sun on one 16:9 screen with the menus redrawn in HD. It
runs on Android, Apple-silicon Macs, Windows (community build by HXW) and iPhone / iPad
(community build by goldn3). These are the questions players ask most in the Discord help
channels, with short answers. The full setup steps are in [PLAYING.md](PLAYING.md); when this
page and PLAYING.md disagree, PLAYING.md is right.

## 1. Getting the files

**Does Stars Deluxe come with the game?**
No. Stars Deluxe contains no game files and never provides or links to them. You need your own
**Pokémon Ultra Sun (USA)** and its **v1.2 update**, both dumped and decrypted from your own 3DS.
We can only help with files you dumped yourself.

**How do I get my game and the v1.2 update?**
Dump them from your own modded 3DS with GodMode9, following the dumping guide at
3ds.hacks.guide. A cartridge and a digital (eShop) copy both work, as long as it's yours. For the
update: if Ultra Sun on your 3DS is already at v1.2, just dump the installed update; if it isn't,
update the game on your 3DS first, then dump it. Copy both files to your phone or computer (an SD
card reader works; on Android you don't need a computer at all).

**I don't have a 3DS. Can I still play?**
No, sorry. Stars Deluxe only works with a copy dumped from your own 3DS, and we can't help get the
game any other way.

**Which files do I end up with?**
- The **game**: a `.3ds` or `.cci` file from a cartridge, or a `.cia` from a digital copy. It's big,
  about 3.6-4 GB.
- The **v1.2 update**: always a `.cia`, about 67 MB, usually with "Update" and "v1.2" in its name.

Both have to be decrypted.

**My update file says v2.2.0. Is that the right one?**
Yes. Some tools show Ultra Sun's v1.2 update as version 2.2.0. That is the file you need.

**It says "CIA is encrypted" or "Encrypted applications are not supported".**
That file is still encrypted. Decrypt it on your own modded 3DS with GodMode9: press A on the
file, then "Decrypt file (SD output)"; the copy goes to `/gm9/out`. Or dump it again following
the dumping guide at 3ds.hacks.guide. Why: Azahar's
[game loading changes](https://azahar-emu.org/blog/game-loading-changes/) post.

**Do I need Azahar or another emulator too?**
No. Stars Deluxe is its own app with the emulator built in. Download the version for your device
from the project's release page only:

- Android: `StarsDeluxe-<version>.apk` (the APK is all you need)
- Mac: `StarsDeluxe-<version>-macos-arm64.zip`
- Windows: `StarsDeluxe-<version>-windows.zip`
- iPhone / iPad: `StarsDeluxe-0.1.0-beta.26-ios.ipa` (only on beta.26; later releases come through the
  app's **Check for update**), or `StarsDeluxe-<version>.starsmod` for the TestFlight app

The `SHA256SUMS` file on the release page is a list of checksums to check your download; you
don't need it to play.

## 2. Installing the v1.2 update

**How do I install the v1.2 update?**
- **Android:** finish the first-time setup, then on the app's home screen **Options (…) > Install
  CIA file** and pick your v1.2 update. Keep about 1 GB free and wait for the success message.
  Once the update is in, Stars Deluxe starts Ultra Sun by itself.
- **Mac and Windows:** **File > Install Game Update...** and pick the update's `.cia` (or drag the
  `.cia` onto the window). Then add your game and start it.

See [Install on Android](PLAYING.md#install-on-android),
[macOS](PLAYING.md#install-on-macos-apple-silicon) and
[Windows](PLAYING.md#install-on-windows-community-build).

**I can't find Install CIA file.**
You're probably still in the first-time setup. Pick your **Applications** folder, tap **Next**
and finish the setup; the option is in **Options (…)** on the app's home screen.

**I tapped install and nothing seems to happen.**
On Android the install progress shows as a notification. If you see none, Stars Deluxe isn't
allowed to send notifications: turn them on in Android's Settings > Apps > Stars Deluxe >
Notifications. The install keeps going either way, so stay on that screen and wait for the success
message. If it was interrupted, just install it again.

**Can I just copy the update into a folder?**
No. Copying the `.cia` somewhere doesn't install it. It has to go through **Install CIA file**
(Android) or **File > Install Game Update...** (Mac and Windows).

**My game is a .cia too. What do I do with it?**
A `.cia` game has to be installed as well: install the game first, the same way as the update,
then install the v1.2 update. The game needs much more free space than the update. A `.3ds` or
`.cci` game is never installed: it just goes in your games folder.

**Windows: I installed the update but Stars Deluxe still doesn't see it.**
Make sure you installed it inside Stars Deluxe, not in a regular Azahar: the two keep separate
data folders. If you made a `user` folder next to `Stars Deluxe.exe` (a portable install), that is
where Stars Deluxe keeps its data.

**How do I know it worked?**
You'll see the Stars Deluxe night-sky title screen with its own music. If the plain game starts
instead, the update isn't in (see section 4).

## 3. The game doesn't show up

**I installed the update but there's no game in the list.**
The v1.2 update on its own never shows up as a game. The list shows the game file itself:

- On Android, put your game file (`.3ds`, `.cci` or `.cxi`) directly in the folder you picked as
  **Applications**, not inside a zip or a subfolder. Then tap **Select Applications Folder** and
  pick that folder again so the list is read again.
- If your game is a `.cia`, it has to be installed first (see section 2).
- The file must be decrypted: an encrypted game doesn't show or start.

**Android says "Can't use this folder".**
Android doesn't let apps use the very top of your storage. Open your folder (for example
`StarsDeluxe` for the user folder, or the folder with your game for **Applications**) and choose
it from inside.

**Which folder do I pick as the user folder?**
Make a new folder named `StarsDeluxe` at the top of your storage and use that one. Don't use
Azahar's `3ds` folder, or the two apps would share saves and settings.

**Mac / Windows: how do I add my game?**
Add it to the game list. On Windows, double-click the empty game list to add the folder that holds
your game, or open the file with **File > Load File...**. A `.cia` game is installed instead (see
section 2) and then shows in the list.

**It stays on the night-sky logo or "Starting...".**
The game is loading: give it a minute or two. On Windows, "Not Responding" can also just mean it is
still busy loading.

**The game starts but stays on a black screen.**
The most common causes, in order:

1. The v1.2 update isn't in, or the file you installed wasn't the Ultra Sun v1.2 update (see
   section 4).
2. The game or the update is still encrypted (see section 1).
3. Windows: **New 3DS mode** is off (see section 9).
4. The dump is incomplete or damaged: dump it again from your own 3DS.

If none of those is it, send a log (section 11).

## 4. "Couldn't confirm the v1.2 update"

**On Android I got "Couldn't confirm the v1.2 update". What does it mean?**
The app didn't find the Ultra Sun v1.2 update where the emulator installs it, so Ultra Sun may run
as v1.0 (a black screen at start). It shows this when the app opens, or right after you install a
file that wasn't the update. Most often that file was the game itself. The update is its own
`.cia` of about 67 MB, usually named with "Update" and "v1.2". A file of several GB is the game:
put that one in your games folder instead, it doesn't need installing. Then install the update
with **Install CIA file**, and Stars Deluxe starts by itself. If you're sure the update is in,
**Start anyway** starts the game (it shows when your game is in the list).

**I installed a 67 MB file and still get it.**
Check that it is the **Ultra Sun** update. The Ultra Moon update is the same size but won't work
with Ultra Sun. You can check in your Stars Deluxe user folder, under
`sdmc/Nintendo 3DS/<zeros>/<zeros>/title/0004000e/`:

- a folder named `001b5000` is the Ultra Sun update (right);
- `001b5100` is the Ultra Moon update (won't work).

Inside `001b5000/content`, the `.app` file of the Ultra Sun v1.2 update is exactly 70,115,328
bytes.

**And "The v1.2 update can't be read"?**
The update installed, but its contents are still encrypted, or aren't in a form the emulator can
open, so the game would run as v1.0. Install a working copy of the update with **Install CIA
file** (it replaces this one). The best one is dumped from your own 3DS. When your game is in the
list, the message also offers **Start anyway**, for when you're sure the update is fine.

**The game shows "Stars Deluxe is not active."**
The full message is "Stars Deluxe is not active. It needs the Pokemon Ultra Sun v1.2 update.
Install the update in the app, then start the game again." The plain game keeps running meanwhile.
Install your v1.2 update (section 2), even if the game list already shows ver. 1.2, then start the
game again.

**Mac / Windows: how can I check that the update is really in?**
Start the game once, then open `usum-onescreen.log` in the `sdmc` folder of your Stars Deluxe
data folder (Windows: `%APPDATA%\Stars Deluxe\sdmc\`). Its first line says **v2080** when the
update worked and **v0** when it didn't. If it still says v0, check the update folder and size as
above. If they look right, close the app, delete the `title\0004000e\001b5000` folder and install a
fresh copy of the update dumped from your own 3DS.

## 5. Region: USA only

**Which version of the game do I need?**
**Pokémon Ultra Sun (USA)** with its v1.2 update. Copies from other regions, such as the European
version, don't switch Stars Deluxe on.

**Does it work with Ultra Moon, Sun or Moon?**
No. Only Pokémon Ultra Sun works. With another game the app plays it as a plain game, with the
original two-screen layout and no HD menus. If you have both games, dump Ultra Sun.

**Can I use a ROM hack of Ultra Sun?**
No. Stars Deluxe is built for the unmodified Ultra Sun with its v1.2 update; a hack would likely
break the menus or not switch Stars Deluxe on at all.

**Can I play in another language?**
You can pick the game's language when you start a new game, and the game's own text (names,
dialogue, descriptions) follows it. The HD menus are translated into Spanish, French, German,
Italian and Brazilian Portuguese and follow the game's language too; a few of the newest texts
still show in English. The game has no Portuguese, so for Portuguese menus set `language = pt-BR`
in `usum-onescreen.ini`. If you play the game in Japanese, Korean or Chinese, the HD menus are in
English.

## 6. Controls and controllers

**How do I use the AYN Thor's second screen?**
Stars Deluxe is made to play on one screen: everything from the 3DS bottom screen is redrawn on the
main display, so the Thor's small screen isn't used. If you need the game's own bottom screen,
press **L + R** to show it on the main screen (it cycles off, small, large).

**My on-screen buttons don't show.**
They show by themselves on a phone with no controller. With a gamepad (a handheld such as the AYN
Thor, or a connected controller) they stay hidden. To turn them on yourself, press **Back** (or
swipe in from the screen's edge) while playing to open the side menu, then **Overlay Options >
Show Controller Overlay**. The same switch hides them again.

**A button is cut off at the edge of the screen, or the buttons are in the way.**
In the same side menu, **Overlay Options** lets you move, resize and fade the on-screen buttons;
**Reset Overlay** puts them back where they started. **On-screen controls over menus**, also in the
overlay options, decides whether the buttons stay on top of the HD menus (on by default).

**The built-in buttons of my handheld (AYN Thor, Retroid and others) don't work.**
Map them in **Settings > Gamepad** (press each button when asked). Also check that your Stars
Deluxe user folder is its own `StarsDeluxe` folder, not Azahar's `3ds` folder: if the two apps
share a folder, they share settings, controls included.

**Can I use a controller on Mac or Windows?**
Yes, Xbox controllers and others work. Set yours up in **Controls > Input** of the settings: on
Windows **Emulation > Configure...**, on Mac **Stars Deluxe > Settings...** (Cmd+,).
You can also play with the keyboard.

**What does each button do?**
The full table is in [Controls](PLAYING.md#controls). The ones players ask about most:

- **X**: the menu. **R + Y** in the overworld: quick save.
- **L + R** (Mac keyboard: **F9**): show the game's own bottom screen.
- **ZL**: touch the bottom screen at the cursor; the C-stick moves it.
- Pokémon Refresh: hold **ZL** and move the C-stick to pet or brush; **Y** opens the Poké Bean
  tray; **B** leaves.

**Can I tap the screen on my phone?**
On most HD screens, yes: battle commands and moves, the X menu, the Party and the Summary's
buttons, the Bag, the PC boxes, the Pokédex lists, shops and more. The full list is in
[Known limits](PLAYING.md#known-limits). Elsewhere, use the on-screen buttons. The game plays in
landscape only.

## 7. Performance: resolution, Vulkan vs OpenGL, profiles

**How fast should it run?**
The overworld runs at 60 fps; battles and menus run at the game's own 30 fps, as in the original
game. The 60 fps overworld needs about twice the power of the original, which is why a mid-range
phone can feel slow.

**It lags. What helps most?**
Try these in order, then restart the game:

1. Lower the resolution: **Settings > Graphics > Internal Resolution** to 1x or 2x (Mac and Windows:
   **Graphics > Enhancements** in the settings).
2. Turn the texture filter off (Anime4K too).
3. Set `fps60 = off` in `usum-onescreen.ini` for the game's original 30 fps everywhere. The file is
   in the `sdmc` folder of your Stars Deluxe user folder (Android:
   `StarsDeluxe/sdmc/usum-onescreen.ini`; Windows: `%APPDATA%\Stars Deluxe\sdmc\`). With
   `fps60 = off`, the emulated CPU clock can go down to 100%.

The 60 fps overworld (`fps60 = field`) needs the emulated CPU clock at 200% and a resolution of 4x
or lower. See [Settings](PLAYING.md#settings-usum-onescreenini) and
[Performance](PLAYING.md#performance-ayn-thor-4x-resolution).

**Vulkan or OpenGL?**
Use whichever runs better on your device.

- **Android:** **Settings > Graphics > Graphics API**. Vulkan usually suits Snapdragon (Adreno)
  phones and handhelds. On Mali phones (many MediaTek chips) try both and keep the faster one. If
  the app closes **while the game is running** on Vulkan, it switches to OpenGL ES by itself and
  says so (Android 11 and newer); closing it yourself early no longer does that. You can switch
  back in the same setting.
- **Windows:** **Emulation > Configure... > Graphics**. Vulkan is usually fastest. On older graphics
  chips OpenGL can be the one that works; if a start on Vulkan closes the app, the next start uses
  OpenGL and says so.

**Why did the app pick low settings on my phone?**
Stars Deluxe picks its starting graphics settings by device. Phones with a GPU below the AYN Thor's
class (older Adreno, older Mali, PowerVR) start at 2x (1x on the weakest) with no texture filter,
some on OpenGL ES, and lighter phones start on the game's own 30 fps overworld. A value you set
yourself stays. See [Recommended specs](PLAYING.md#recommended-specs).

**The 3D world looks blocky, not HD.**
The HD part is the menus and the battle screens. The 3D world follows the emulator's resolution:
raise **Internal Resolution** (try 2x or 3x) and turn on a texture filter if your device keeps up.

**Faces and clothes have black patches or blocks.**
Turn on **Settings > Graphics > Accurate Multiplication** (Mac and Windows: **Graphics > Advanced >
Accurate multiplication** in the settings) and restart the game. It can make the game a little
slower on some phones.

**It stutters the first time I go somewhere new.**
The emulator is building shaders the first time it sees an effect. It gets smoother as you play,
and the same places and battles are faster the second time. The first wild battle after starting
the app can also hitch briefly.

**The music plays slowly.**
That means the game is running a bit under full speed: the emulator slows the sound down instead of
letting it crackle. Lower the resolution or set `fps60 = off`.

**There's a soft blur or haze in the overworld.**
That's the game's own depth-of-field blur, not a bug; it just shows more at high resolutions. If
you see a ghosted border along the screen edges, `edge_blur = off` in `usum-onescreen.ini` skips
the game's edge blur (experimental).

## 8. Saves: moving them between devices

**Where is my save?**
It's one file named `main`, in the app's folder under
`sdmc/Nintendo 3DS/<zeros>/<zeros>/title/00040000/001b5000/data/00000001/`. To open the folder:

- **Android:** touch and hold the game and choose **Open Save Data Folder**.
- **Mac and Windows:** in the game list, right-click Ultra Sun and choose **Open > Save Data
  Location**.

**How do I move my save to another device?**
1. On the new device, start the game once and save, so the save folder exists.
2. Close Stars Deluxe on both devices.
3. Make a copy of the `main` that's already on the new device, then copy your `main` over it.
4. Start the game and choose Continue.

Saves move between the Android and Mac versions, and the save folder is the same on Windows. Full
steps: [Bring your own save](PLAYING.md#bring-your-own-save).

**Can I continue my 3DS save?**
Yes, with a backup of your own Ultra Sun save made with a save manager such as Checkpoint or JKSM.
It's the same single `main` file (445,440 bytes), nothing to convert. It has to be an Ultra Sun
save: Ultra Moon is a different game.

**Can I take my save back to my 3DS?**
The save stays a normal Ultra Sun save: Stars Deluxe changes what you see, never the save file.
Copy `main` out of the same folder and restore it with your save manager. Restoring onto a real
3DS hasn't been tested, so keep your original 3DS backup until you've checked the game on the
console.

**Do save states move too?**
Move your in-game save (`main`), not save states. A save state is tied to the Stars Deluxe build
that made it, so a newer build may not load it.

**Will updating Stars Deluxe delete my save?**
No. Your saves live in your user folder, not in the app: install the new APK over the old one
(don't uninstall first), replace the Mac app, or unzip the new Windows version over the old folder.
Still, back up `main` before every update.

**Can I use someone else's save?**
No. Never download or share other people's saves.

## 9. Mac, Windows and iPhone / iPad

**Which Macs work?**
A Mac with Apple silicon (M1 or newer) and macOS 13.4 (Ventura) or later. Intel Macs aren't
supported.

**Mac: it won't open.**
The app isn't signed by an Apple developer account, so the first start is blocked: open System
Settings > Privacy & Security and click "Open Anyway" under the Stars Deluxe message (it appears
after you've tried to open the app once). macOS asks once more after you replace the app with a new
version. If macOS says the app "is damaged", run
`xattr -dr com.apple.quarantine "/Applications/Stars Deluxe.app"` in Terminal. If it still closes on
its own, see [Install on macOS](PLAYING.md#install-on-macos-apple-silicon) for the crash report
and log to attach.

**Is there a Windows version?**
Yes: a community build by HXW (Waysel07 on GitHub). It needs 64-bit Windows 10 or 11 and a GPU
with Vulkan or OpenGL 4.3. It's its own app (Azahar with the mod built in), so don't put the zip or
its files in Azahar's `mods` or `load` folder. Unzip it anywhere (for example `C:\Games`) and start
`Stars Deluxe.exe`. It has had less testing than Android and Mac. Steps:
[Install on Windows](PLAYING.md#install-on-windows-community-build).

**Windows says "Windows protected your PC", or my antivirus blocks it.**
The build isn't signed. For SmartScreen, click **More info > Run anyway** (only needed once). For
an antivirus warning, check your download against the release page's `SHA256SUMS` and add an
exception for the Stars Deluxe folder.

**Windows: the game closes or falls back to the plain game after a few seconds.**
Turn on **New 3DS mode**: **Emulation > Configure... > System** (Stars Deluxe also asks you to if
it's off). Ultra Sun can also have its own setting: right-click it in the game list >
**Properties** > **System**. Stars Deluxe needs the New 3DS's extra memory.

**Windows: how do I play full screen?**
Press **F11**; F11 or Esc leaves it.

**Windows: where are my files?**
In `%APPDATA%\Stars Deluxe` (paste that into File Explorer's address bar), separate from any Azahar
you have. A `user` folder next to `Stars Deluxe.exe`, made before the first start, keeps
everything beside the exe instead.

**Does it run on Linux or the Steam Deck?**
Not officially. Players have reported the Windows build working through Proton, and the Android
app in Waydroid with **Graphics API: OpenGL ES**, slower than on a phone. See
[Unsupported but reported working](PLAYING.md#unsupported-but-reported-working).

**Can I play on iPhone or iPad?**
Yes, with the community app by goldn3. It needs iOS 16 or newer. There are two ways to install it:

- **TestFlight, no computer needed:** install the Stars Emulator app through TestFlight, then import
  the release's `StarsDeluxe-<version>.starsmod` into it.
- **Sideload:** install `StarsDeluxe-0.1.0-beta.26-ios.ipa` (the Stars Deluxe app) from the beta.26
  release page with your own sideloading tool. The mod is built in, and later releases come through
  the app's **Check for update**.

The TestFlight link and the full step-by-step guide are in #ios-installation-guide on the Discord.

**How do I bring my save to iPhone or iPad?**
Open the game once, then quit it. Touch and hold the game and choose **Import Save**, or
**Import from Browser** to send the save from a computer on the same Wi-Fi.

**Does the iPhone / iPad build need JIT?**
It runs far better with JIT on. On iOS 27 the app can turn it on itself: pair once with the code it
shows, and turn on LocalDevVPN; the first time, it downloads Apple's developer disk image (about
20 MB). On older iOS, use StikDebug.

## 10. Mystery Gift: servers are offline

**Can I use Mystery Gift?**
Not over the Internet: Nintendo shut down the 3DS online servers in April 2024, so Mystery Gift
via Internet can't connect and there's nothing to claim. See
[Known limits](PLAYING.md#known-limits).

**Can you share event Pokémon or gifts?**
No. Stars Deluxe doesn't include or share any game files, and that includes gifts.

**Can I use the QR Scanner?**
Not on Android: the app has no camera support. On Mac and Windows it should work, but it's
untested: save the QR code as an image, then in the settings' **System > Camera** set **Camera Image
Source** to **Still Image** and pick the file. The QR Scanner button stays in the X menu.

## 11. How to send a log

**Where do I report a bug?**
On this project's GitHub Issues page (the "Bug report" form), or in #bug-reports on the Discord
(for Windows, put "Windows" in the title). Not to Azahar: its developers don't support this
modified build. Say which device, the app version, what you did and what you saw; a screenshot or
a short clip helps.

**Android: how do I get the logs?**
While the game runs, press **Back** (or swipe in from the screen's edge) to open the in-game menu
and choose **Export logs**. It saves one zip, `report-<date>-<time>.zip`, in the `reports` folder
inside your Stars Deluxe user folder (open it with the phone's Files app). It holds the logs and
settings, no saves. Post that zip.

**Android: the app closes before I can reach that menu.**
Send the files themselves from your Stars Deluxe user folder: `log/azahar_log.txt`,
`log/azahar_log.old.txt` and `sdmc/usum-onescreen.log`. Each start moves the last run's log to
`.old`, so grab them right after the crash. If the app closed while starting,
`log/azahar_log.crash.txt` is the one that has the crash.

**Mac: which files?**
`usum-onescreen.log` and `usum-onescreen.ini` from
`~/Library/Application Support/Stars Deluxe/sdmc/`, and `azahar_log.txt` from its `log/` folder. If
the app closes on its own, also the newest "azahar" entry in the Console app's Crash Reports.

**Windows: which files?**
`%APPDATA%\Stars Deluxe\log\azahar_log.txt` and `%APPDATA%\Stars Deluxe\sdmc\usum-onescreen.log`
(in the `sdmc` folder, not next to the `.3gx`). Paste `%APPDATA%\Stars Deluxe` into File Explorer's
address bar to get there.

**I restarted the game since the bug happened.**
Logs are rewritten on every start, so copy them before restarting when you can.
`usum-onescreen.prev.log`, next to `usum-onescreen.log`, is the log of the session before.

**What should I never attach?**
Game files, saves from someone else's game, or keys.
