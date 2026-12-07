# Stars Deluxe Launcher (Windows)

A small launcher for the Windows build. It installs and updates the game, sets up the game
files, and starts straight into the game.

- **Install and update:** downloads the newest `StarsDeluxe-<version>-windows.zip` from this repo's GitHub
  releases (the Windows workflow attaches it to every release tag) into a `game` folder next to the launcher. It updates on start, which can be turned
  off.
  - **Verified downloads:** it only accepts asset URLs under
    `https://github.com/bigslayerrr/stars-deluxe/releases/download/`. The zip has to match its
    line in the release's `SHA256SUMS-windows.txt` (or `SHA256SUMS`). A release with no checksum
    file is not installed.
  - **Saves are safe:**
    - Before every update the save is copied to `Documents\Stars Deluxe Backups`, named
      `main-<date>-before-<version>`.
    - The new build is unpacked into `game.new`. Then `game` becomes `game.old`, `game.new`
      becomes `game`, and the player's `game\user` folder moves across last. It always wins over
      a `user` folder shipped in the zip.
    - If an update stops halfway, the next start puts the old install or its `user` folder back.
    - A leftover `game.new` or `game.old` that holds a save is copied to the backups folder
      before it is deleted.
  - **Other folders are left alone:** a `game` folder next to the launcher that it didn't make
    (no `launcher-install.json`) is never touched. The update stops and asks the player to move it.
- **Guided setup** (the first start, or Settings › Game › Run setup):
  1. Pick the game. The launcher searches Downloads, Desktop, Documents and Games for a
     `.cci`/`.3ds` and checks its header: is it Ultra Sun, and is it decrypted.
  2. Install the v1.2 update. It finds or picks the update `.cia`, checks it is the decrypted
     v1.2 update (`0004000E001B5000`, title version 2080), and installs it with
     `Stars Deluxe.exe -i`. If the update is already installed in the game's storage, it skips
     this step.
  3. Your screen. Reads the monitor's real resolution and suggests resolution
     `clamp(ceil(height / 240), 2, 10)`×, Vulkan, VSync and full screen.
- **Settings:**
  - Display: 21:9, full screen, internal resolution, Vulkan/OpenGL, VSync, and "Use recommended
    settings".
  - Game: game file, v1.2 update status and install, and save backups to
    `Documents\Stars Deluxe Backups`.
  - Launcher: auto-update, open full screen, close the launcher when the game starts.
- **Where settings go:**
  - Graphics settings are written to `qt-config.ini`, along with the matching `\default=false`
    flags. The game rewrites its config when it exits, so changes made while it runs are applied
    after it closes.
  - The launcher's own settings are in `%APPDATA%\Stars Deluxe Launcher\launcher.json`.

It never downloads, decrypts or links to game files. Players bring their own decrypted dump and
update, as `docs/PLAYING.md` says.

**21:9 ultrawide:** a switch on the home screen and in Settings › Display. During setup it is
turned on by itself when the monitor is ultrawide (width/height ≥ 2.2). The switch writes
`[display] aspect = 21:9` or `16:9` to `usum-onescreen.ini`. Builds with
`emulator/stars-deluxe-21x9.patch` follow that file while the game runs, so the picture changes
at once. The launcher finds the patch by the log line it adds to the game exe. Builds without the
patch don't show the switch, and their aspect is left alone.

## Build

You need the .NET 8 SDK. `powershell -File tools\package-launcher.ps1` (from the repo root) makes
`dist\StarsDeluxeLauncher.zip`: a `Stars Deluxe` folder with one self-contained
`Stars Deluxe Launcher.exe` (about 60 MB, needs no .NET on the player's PC). The Windows workflow
runs the same script and attaches the zip to every release, next to the game zip. The name must
not end in `-windows.zip`: the launcher only installs `StarsDeluxe-<version>-windows.zip`.

For a quick local build that needs the .NET 8 Desktop Runtime:

```
dotnet publish -c Release -r win-x64 --self-contained false -p:PublishSingleFile=true -p:DebugType=none -o out
```

The icon is the official Stars Deluxe art (`Assets\icon.png`, the Android app icon). After
changing it, run `powershell -File make-icon.ps1` to rebuild `Assets\app.ico` and the title-bar
emblem. 256 and 48 px use the whole picture; 32 and 16 px use only the star emblem.
