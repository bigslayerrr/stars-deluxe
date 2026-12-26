#!/bin/zsh
# package-mac.sh [VERSION]: a self-contained macOS app of Stars Deluxe in dist/ (git-ignored).
# The self-built azahar.app (emulator/README.md, "Desktop (macOS) build") links Qt and MoltenVK
# by @rpath from the build tree, so it only runs on the machine that built it. This copies it,
# bundles Qt (macdeployqt) and MoltenVK into Contents/Frameworks, names it Stars Deluxe with its
# own bundle id, adds the HD font, the title logo and the title theme, ad-hoc signs it, and zips it.
# Unsigned by a Developer ID: on first launch macOS asks; see docs/PLAYING.md.
set -e
R="$(cd "$(dirname "$0")/.." && pwd)"; cd "$R"
V="${1:-0.1.0-beta.1}"
B=.local/azahar-mac-build
SRC="$B/bin/Release/azahar.app"
OUT="dist/StarsDeluxe-$V-macOS"
APP="$OUT/Stars Deluxe.app"
die() { echo "package-mac: $*" >&2; exit 1; }
[ -d "$SRC" ] || die "no $SRC (build it first)"

rm -rf "$OUT" "dist/StarsDeluxe-$V-macOS.zip"; mkdir -p "$OUT"
ditto "$SRC" "$APP"
cp art/logo/stars-deluxe-logo.png "$APP/Contents/Resources/title-logo.png"
cp art/music/stars-deluxe-title.m4a "$APP/Contents/Resources/title-theme.m4a"
cp .local/azahar-src/src/android/app/src/main/assets/fonts/Nunito.ttf "$APP/Contents/Resources/Nunito.ttf"
# The UI styles' pre-rendered panels (OP_ASSET), as the Android app carries them in assets/ui.
rm -rf "$APP/Contents/Resources/ui" && cp -R .local/azahar-src/src/android/app/src/main/assets/ui "$APP/Contents/Resources/ui"
# The battle screens' and menus' D / E slices (OP_SLICE; the host sets flag 32 and draws them from here), in one file,
# stars-ui.pack (tools/pack-ui.py), not ~2,600. No stars-ui/ folder (the build's own copy goes): the app reads the pack
# first and single files only without a (whole) pack. It stops if one is missing.
STARS_UI=(plugin/art/ui/battle-d plugin/art/ui/battle-e plugin/art/ui/menu-d plugin/art/ui/menu-e plugin/art/ui/common-d)
rm -rf "$APP/Contents/Resources/stars-ui" "$APP/Contents/Resources/stars-ui.pack"
python3 -I tools/pack-ui.py "$APP/Contents/Resources/stars-ui.pack" "${STARS_UI[@]}" || die "tools/pack-ui.py failed (stars-ui.pack)"
python3 -I tools/pack-ui.py --check "$APP/Contents/Resources/stars-ui.pack" "${STARS_UI[@]}" --table plugin/Includes/UI/SliceTable.inc \
  || die "stars-ui.pack lacks pictures"
# The plugin, built now from this commit: the app installs it into its SD folder at start
# (stars_overlay.cpp InstallBundledPlugin), so players copy nothing.
tools/build-plugin.sh > .local/package-mac-plugin.log 2>&1 || die "plugin build failed (.local/package-mac-plugin.log)"
cp plugin/usum-onescreen.3gx "$APP/Contents/Resources/usum-onescreen.3gx"
# The menu translations (plugin/lang/*.json but en.json: English is built into the plugin), which
# the app installs into the plugin folder's lang/ (InstallBundledLang).
mkdir -p "$APP/Contents/Resources/lang"
cp emulator/known-files.txt "$APP/Contents/Resources/"   # every plugin and translation we released (InstallCarriedFile)
for f in plugin/lang/*.json; do [ "$(basename "$f")" = en.json ] || cp "$f" "$APP/Contents/Resources/lang/"; done

P="$APP/Contents/Info.plist"
# The app icon: the star logo picture (art/social/pfp-1200.png, the X profile picture),
# not Azahar's.
ICONSET="$OUT/stars-deluxe.iconset"; mkdir -p "$ICONSET"
for sz in 16 32 128 256 512; do
  sips -z $sz $sz art/social/pfp-1200.png --out "$ICONSET/icon_${sz}x${sz}.png" >/dev/null
  sips -z $((sz * 2)) $((sz * 2)) art/social/pfp-1200.png --out "$ICONSET/icon_${sz}x${sz}@2x.png" >/dev/null
done
iconutil -c icns "$ICONSET" -o "$APP/Contents/Resources/stars-deluxe.icns" || die "iconutil failed"
rm -rf "$ICONSET"
/usr/libexec/PlistBuddy -c "Set :CFBundleIconFile stars-deluxe.icns" "$P"
/usr/libexec/PlistBuddy -c "Set :CFBundleIdentifier io.github.starsdeluxe.mac" "$P"
/usr/libexec/PlistBuddy -c "Set :CFBundleName Stars Deluxe" "$P"
/usr/libexec/PlistBuddy -c "Add :CFBundleDisplayName string Stars Deluxe" "$P" 2>/dev/null \
  || /usr/libexec/PlistBuddy -c "Set :CFBundleDisplayName Stars Deluxe" "$P"
/usr/libexec/PlistBuddy -c "Set :CFBundleShortVersionString $V" "$P" 2>/dev/null || true

"$B/externals/qt/6.10.3/macos/bin/macdeployqt" "$APP" -verbose=0 || die "macdeployqt failed"
# The title theme is decoded and played through Qt Multimedia: its backend plugin must be in.
ls "$APP/Contents/PlugIns/multimedia/"*.dylib >/dev/null 2>&1 || die "no Qt Multimedia plugin bundled (title theme)"
mkdir -p "$APP/Contents/Frameworks"
cp "$B/externals/MoltenVK/MoltenVK/dynamic/dylib/macOS/libMoltenVK.dylib" "$APP/Contents/Frameworks/"
# Ad-hoc signature, inside out (libraries, plug-ins, frameworks, then the app), each tried up to 5
# times: `codesign --deep` on the whole app now and then fails with "internal error in Code
# Signing subsystem" on a Qt framework (1 Dec, alpha.4; a retry fails on another one).
signit() { for t in 1 2 3 4 5; do codesign --force -s - "$1" 2>/dev/null && return 0; sleep 1; done; return 1; }
for f in "$APP"/Contents/Frameworks/*.dylib "$APP"/Contents/PlugIns/*/*.dylib "$APP"/Contents/Frameworks/*.framework; do
  [ -e "$f" ] || continue
  signit "$f" || die "ad-hoc signing failed: $f"
done
signit "$APP" || die "ad-hoc signing failed"
codesign --verify --deep --strict "$APP" || die "the signed app doesn't verify"

# Nothing outside the bundle may be linked any more.
missing=$(otool -L "$APP/Contents/MacOS/azahar" | awk 'NR>1{print $1}' | grep -v -E '^(/usr/lib|/System|@rpath|@executable_path|@loader_path)' || true)
[ -z "$missing" ] || die "still links outside the app: $missing"
! LC_ALL=C grep -a -r -q "$HOME/" "$APP" || die "the app was built with absolute paths: rebuild it with the current stars-deluxe.patch"

cp LICENSE "$OUT/LICENSE-StarsDeluxe.txt"
# The player guide (install steps, incl. "Open Anyway" on first launch).
cp docs/PLAYING.md "$OUT/PLAYING.md"
# README.md as the Windows zip has it (credits, licence, privacy), its links pointed at where things are in this zip,
# and what isn't in it (docs/ARCHITECTURE.md, docs/PROTOTYPE.md) on GitHub, not a link to nothing.
sed -e 's#docs/PLAYING.md#PLAYING.md#g' -e 's#`plugin/THIRD-PARTY.md`#`licenses/THIRD-PARTY.md`#' -e 's#(`LICENSE`;#(`LICENSE-StarsDeluxe.txt`;#' \
    -e 's#](docs/#](https://github.com/bigslayerrr/stars-deluxe/blob/main/docs/#g' README.md > "$OUT/README.md"
mkdir -p "$OUT/licenses"
cp licenses/* "$OUT/licenses/" || die "licenses/ missing"
cp plugin/THIRD-PARTY.md "$OUT/licenses/THIRD-PARTY.md"
# No AppleDouble ._ files (extended attributes) in the zip.
xattr -cr "$OUT/licenses" "$OUT/PLAYING.md" "$OUT/README.md" "$OUT/LICENSE-StarsDeluxe.txt" 2>/dev/null
(cd dist && COPYFILE_DISABLE=1 ditto -c -k --norsrc --noextattr --keepParent "StarsDeluxe-$V-macOS" "StarsDeluxe-$V-macOS.zip")
echo "package-mac: dist/StarsDeluxe-$V-macOS.zip ($(du -h "dist/StarsDeluxe-$V-macOS.zip" | cut -f1))"
