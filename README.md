# Pokémon Stars Deluxe

[![Total downloads](https://img.shields.io/github/downloads/bigslayerrr/stars-deluxe/total?style=for-the-badge&label=downloads&color=8a63d2)](https://github.com/bigslayerrr/stars-deluxe/releases)

**Pokémon Ultra Sun, rebuilt for one big HD screen.** Stars Deluxe is a free, unofficial fan
project for **Android, Windows, Mac, iPhone and iPad**. It keeps the story you know and gives it
new menus, new battles, smoother walking and online play.

## What's in it

- **One HD screen:** everything from the two 3DS screens in one 16:9 picture.
- **Two new looks:** Alola Edge and Hau'oli Honeycomb, for battles, Party, Boxes, Bag, Pokédex
  and nearly every other screen. The old menus are still there as Classic.
- **60 FPS** while you walk around, with a switch to turn it off.
- **Online trades and battles** with other Stars Deluxe players.
- **Following Pokémon** (experimental): the first Pokémon in your party walks behind you.
- **More to catch:** Ultra Moon's exclusives, over 100 Extra Wild Pokémon if you turn them on,
  and shiny odds you choose yourself.
- **No trade needed to evolve:** the Link Cable does it.
- **Cutscene Skip**, touch controls, and copies of your save made by the app itself.
- **Six languages:** English, Spanish, Portuguese, French, German and Italian.

## Get it

| You play on | What to get |
|---|---|
| **Android** | the `.apk` from the [newest release](https://github.com/bigslayerrr/stars-deluxe/releases/latest) |
| **Windows** | the `-windows.zip` from the [newest release](https://github.com/bigslayerrr/stars-deluxe/releases/latest) |
| **Mac** (Apple silicon) | the `-macos-arm64.zip` from the [newest release](https://github.com/bigslayerrr/stars-deluxe/releases/latest) |
| **iPhone / iPad** | Stars Emulator on [TestFlight](https://testflight.apple.com/join/pHxbyXPD) |

**You need your own copy of Pokémon Ultra Sun** and its v1.2 update, copied from your own 3DS or
2DS and decrypted. USA and European copies are known to work. No game files are included, and we
can't share any.

Install steps, controls and settings are in [docs/PLAYING.md](docs/PLAYING.md). Questions, bugs or
just want to say hi? Join us on [Discord](https://discord.gg/puBtBNBNwX).

## Who makes it

Stars Deluxe is made by a small team of fans, with a lot of help from the community. **HXW**
(Waysel07 on GitHub) brought it to Windows, **goldn** built the iPhone and iPad app, and
**Dowflamingow** translated the menus into French. Windows and iPhone/iPad are community builds.

For developers: [docs/ARCHITECTURE.md](docs/ARCHITECTURE.md) and
[docs/PROTOTYPE.md](docs/PROTOTYPE.md) explain how it works, and `tools/` has the test scripts.

## First start

- **Download** from the release page: the `.apk` for Android, `-macos-arm64.zip` for a Mac,
  `-windows.zip` for Windows. You don't need the loose `.3gx`: the apps install the plugin.
- **Android:** if Google Play Protect warns about an unknown app, tap More details > Install
  anyway.
- **Mac:** double-click the app once and close the warning (not Move to Trash). Then System
  Settings > Privacy & Security > Open Anyway (it only shows up after that first try).
- **Windows:** SmartScreen: More info > Run anyway. If Smart App Control blocks it, there is no
  Run anyway: see PLAYING.md.
- **Install the v1.2 update** in the app; it tells you in a window if the file is encrypted
  (decrypt it first) or not valid.
- **Keyboard** (Mac, Windows): A/B/X/Y = A/S/Z/X, L/R = Q/W, ZL/ZR = 1/2, START = M,
  SELECT = N, D-pad = T/F/G/H (up/left/down/right), Circle Pad = arrow keys, C-stick = I/J/K/L.
  F9 shows the game's bottom screen (fn + F9 on a MacBook).
- **Cutscene Skip:** hold Y (on a keyboard: X) in a cut-scene. It stops at every choice; B
  stops it.

Everything else (controls, settings, your save) is in [docs/PLAYING.md](docs/PLAYING.md).

Found a bug? Use this repository's Issues (the bug report form), not Azahar's or the
upstream plugin's trackers: they don't support this modified build.

## Thank you, beta testers

A huge thank-you to the beta testers in the Stars Deluxe Discord. You played the tester builds,
found the bugs, sent clips, screenshots and logs, and told us what felt off. Many of the fixes and
much of the polish in every release started with one of your reports. Stars Deluxe is better
because of you.

Menu translations: French by Dowflamingow; Spanish, German, Italian and Brazilian Portuguese
by Duet.

Code contributions: goldn (battle fixes, the Z-Move text and the panel flash),
Dowflamingow (the desktop text fallback), and HXW (the Windows port).

goldn: the iPhone / iPad app, a community build.

## Licence

The plugin and the tools are under the GNU GPL v3 (`LICENSE`; the plugin builds on USUM One
Screen by tylergraydev, see `plugin/THIRD-PARTY.md` for CTRPluginFramework, libctru and other
parts). The emulator changes in `emulator/stars-deluxe.patch` apply to Azahar. Most of its
files are GPL v2 or later and some GPL v3 or later, so the app as a whole is under the GPL v3;
files added by the patch are GPL v2 or later. Nunito is under the SIL Open Font Licence.

## Privacy

No telemetry, no analytics, no update checks: the apps make no network connections on
their own (Azahar's update check is compiled out of the macOS app and switched off in the
Android app). The one exception is Stars Deluxe Online: only while you are in one of its rooms (for Festival
Plaza's Link Trade and Link Battle) does the app connect to our room server. The server sees
your nickname, your internet address, the room's word, a hash of the emulated console's ID and
that console's made-up network address, and it passes the game's link data between the players.
The other players in the room see your nickname. The room's word stays in the server's memory
and is never written down. To find faults and stop abuse, the server keeps a log: who joined,
left, was refused or lost the connection, in an open or a friends' room, with nicknames,
shortened internet addresses and times. The log is deleted after 14 days. If a player is
banned, the server also keeps that console's hash or that internet address in its list of bans.
Leave the room and the connection ends. (An older room, which this version doesn't use, still
runs for earlier versions of the iPhone / iPad package. Its log holds nicknames, full internet
addresses and times, also for 14 days.)

## Disclaimer

Stars Deluxe is an unofficial, non-commercial fan project. It is not affiliated with or endorsed by
Nintendo, The Pokémon Company, Creatures Inc., GAME FREAK inc. or the Azahar project. Pokémon and
Pokémon Ultra Sun are trademarks of their owners. No game code, data or assets are included; you
must use your own legally obtained copy.
