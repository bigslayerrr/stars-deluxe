#!/bin/zsh
# release.sh VERSION: builds and packages a Stars Deluxe release on this Mac and makes a GitHub
# *draft* pre-release with the files. Nothing is published: check the draft, then press
# Publish on GitHub by hand. No GitHub Actions minutes are used.
#
#   ANDROID_KEYSTORE_FILE=... ANDROID_KEYSTORE_PASS=... ANDROID_KEY_ALIAS=... tools/release.sh 0.1.0-beta.1
#   LOCAL=1 tools/release.sh 0.1.0-alpha.1      release-signed files in dist/release-VERSION only: no
#                                               tag, no GitHub draft (a closed test shared by hand)
#   DRY_RUN=1 tools/release.sh 0.1.0-beta.1     everything except the GitHub draft (a debug-signed
#                                               APK is accepted, for checking the script itself)
#   STARSMOD=1 ...                              also the iOS package (community build by goldn):
#                                               StarsDeluxe-VERSION.starsmod (+ .json) in
#                                               dist/release-VERSION, built locally only. It is
#                                               not attached to the GitHub draft.
#
# Steps: plugin build -> plugin into the APK's assets -> APK (release-signed) -> macOS app ->
# package.sh (APK zip, sources, licences, game-data check) -> package-mac.sh -> the release
# files named by version -> SHA256SUMS -> signer check -> draft release with the changelog's
# section as notes.
set -e
R="$(cd "$(dirname "$0")/.." && pwd)"; cd "$R"
V="$1"
die() { echo "release: $*" >&2; exit 1; }
[ -n "$V" ] || die "usage: tools/release.sh VERSION (e.g. 0.1.0-beta.1)"
[[ "$V" =~ '^[0-9]+\.[0-9]+\.[0-9]+(-[0-9A-Za-z.]+)?$' ]] || die "VERSION must be SemVer, e.g. 0.1.0-beta.1"
# A public build is made only from a release tree whose plugin has Extra wild Pokemon and Following Pokemon off by
# default: tools/release-guard.py names each mark that is missing.
python3 -I tools/release-guard.py || die "not a public build's tree (see above)"
CL=CHANGELOG.md
grep -q "^## \[$V\]" "$CL" || die "$CL has no '## [$V]' section"
# Untracked notes under docs/ aren't packaged: only tracked docs are checked.
[ -z "$(git status --porcelain -- plugin emulator docs tools licenses CHANGELOG.md README.md ':!docs')$(git status --porcelain -uno -- docs)" ] || die "uncommitted changes: commit first"
# The builds and packages need a few GB; with the disk full the Mac app's signing fails with a
# misleading "internal error in Code Signing subsystem" (1 Dec, alpha.4).
FREE_KB=$(df -k . | awk 'NR==2 {print $4}')
[ "${FREE_KB:-0}" -ge 4000000 ] || die "only $((FREE_KB / 1024)) MB free on this disk; free at least 4 GB first (e.g. old test shots in .local/shots)"
if [ "$DRY_RUN" != 1 ]; then
  # Defaults from tools/make-release-key.sh: the key in ~/StarsDeluxe-keys, its password in the
  # Keychain (read here, never written to a file or the terminal).
  [ -n "$ANDROID_KEYSTORE_FILE" ] || export ANDROID_KEYSTORE_FILE="$HOME/StarsDeluxe-keys/stars-deluxe-release.jks"
  [ -n "$ANDROID_KEY_ALIAS" ] || export ANDROID_KEY_ALIAS=starsdeluxe
  [ -n "$ANDROID_KEYSTORE_PASS" ] || ANDROID_KEYSTORE_PASS="$(security find-generic-password -a "$USER" -s stars-deluxe-release-key -w 2>/dev/null)" && export ANDROID_KEYSTORE_PASS
  [ -n "$ANDROID_KEYSTORE_FILE" ] && [ -f "$ANDROID_KEYSTORE_FILE" ] || die "ANDROID_KEYSTORE_FILE is not set to the release keystore"
  [ -n "$ANDROID_KEYSTORE_PASS" ] && [ -n "$ANDROID_KEY_ALIAS" ] || die "ANDROID_KEYSTORE_PASS and ANDROID_KEY_ALIAS must be set"
  if [ "$LOCAL" != 1 ]; then
    command -v gh >/dev/null || die "gh (GitHub CLI) not found"
    git rev-parse -q --verify "refs/tags/v$V" >/dev/null && die "tag v$V already exists"
  fi
fi
export STARS_VERSION="$V"     # the app's versionName (build.gradle.kts)

AZ=.local/azahar-src
APK="$AZ/src/android/app/build/outputs/apk/vanilla/release/app-vanilla-release.apk"
# The apps are built from .local/azahar-src as it stands, which every worktree shares: it must hold
# exactly this branch's emulator patch (index lines aside, their hash length varies).
az_norm() { grep -v '^index '; }
git -C "$AZ" diff --binary --ignore-submodules HEAD -- . ':!src/android/app/src/main/assets/plugin' \
    ':!src/android/app/src/main/assets/lang' | az_norm > .local/release-az-check.patch
az_norm < emulator/stars-deluxe.patch | cmp -s - .local/release-az-check.patch \
  || die "$AZ doesn't hold this branch's emulator/stars-deluxe.patch (another branch's emulator?): switch it first"
export ANDROID_HOME="${ANDROID_HOME:-$HOME/Library/Android/sdk}"
export JAVA_HOME="${JAVA_HOME:-$(ls -d $R/.local/jdk/*/Contents/Home 2>/dev/null | head -1)}"
CMAKE=.local/buildtools/lib/python3.9/site-packages/cmake/data/bin/cmake

[ ! -x tools/known-plugins.sh ] || tools/known-plugins.sh --check || die "a released plugin is not in emulator/known-files.txt: run tools/known-plugins.sh and commit it"
python3 -I tools/lang-extract.py --check || die "plugin/lang/en.json is out of date: run tools/lang-extract.py and commit it"
echo "release: plugin"
tools/build-plugin.sh > .local/release-plugin.log 2>&1 || die "plugin build failed (.local/release-plugin.log)"
# The devkitARM VM (2 GB) isn't needed for the APK and Mac app: stop it before the NDK link (8 GB
# Mac). package.sh starts it again for its own plugin build, and it's stopped again at the end.
stop_vm() { (export PATH="$R/.local/lima/bin:$PATH" LIMA_HOME="$R/.local/lima/home"; limactl stop dkp >/dev/null 2>&1 || true); }
stop_vm
cp plugin/usum-onescreen.3gx "$AZ/src/android/app/src/main/assets/plugin/usum-onescreen.3gx"
cp emulator/known-files.txt "$AZ/src/android/app/src/main/assets/plugin/known-files.txt"   # every plugin we released (StarsPlugin.kt)
# The menu translations (but en.json: English is built in), installed by StarsPlugin.kt.
rm -rf "$AZ/src/android/app/src/main/assets/lang"; mkdir -p "$AZ/src/android/app/src/main/assets/lang"
for f in plugin/lang/*.json; do [ "$(basename "$f")" = en.json ] || cp "$f" "$AZ/src/android/app/src/main/assets/lang/"; done
# The UI styles' pre-rendered panels (OpAsset, plugin UI/Design.hpp), drawn by the host by name.
rm -rf "$AZ/src/android/app/src/main/assets/ui"; cp -R emulator/ui "$AZ/src/android/app/src/main/assets/ui"
# The battle screens' D and E slices (OpSlice, plugin UI/Slices.hpp; UI art only), drawn by the host from
# assets/stars-ui/<name>.png (emulator/README.md). Only used with ui_style d/e.
rm -rf "$AZ/src/android/app/src/main/assets/stars-ui"; mkdir -p "$AZ/src/android/app/src/main/assets/stars-ui"
cp plugin/art/ui/battle-d/*.png plugin/art/ui/battle-e/*.png plugin/art/ui/menu-d/*.png plugin/art/ui/menu-e/*.png plugin/art/ui/common-d/*.png "$AZ/src/android/app/src/main/assets/stars-ui/"

echo "release: Android app"
# Kotlin inlines BuildConfig.VERSION_NAME at compile time and its incremental build can keep an
# old copy (beta.30's log said "Stars Deluxe 0.1.0-beta.1"): drop the compiled Kotlin first.
rm -rf "$AZ/src/android/app/build/tmp/kotlin-classes/vanillaRelease" "$AZ/src/android/app/build/kotlin/compileVanillaReleaseKotlin"
(cd "$AZ/src/android" && ./gradlew assembleVanillaRelease > "$R/.local/release-apk.log" 2>&1) || die "APK build failed (.local/release-apk.log)"
# The code's resource ids must all exist in the APK (beta.30's re-upload closed on open: 19 Dec).
python3 -I tools/check-apk-resources.py "$APK" || die "the APK's code and resources don't match: rebuild it clean"

echo "release: macOS app"
PATH="$R/.local/buildtools/bin:$PATH" $CMAKE --build .local/azahar-mac-build --target azahar -j8 > .local/release-mac.log 2>&1 \
  || die "macOS build failed (.local/release-mac.log)"

echo "release: packages"
if [ "$DRY_RUN" = 1 ]; then ALLOW_DEBUG_SIGNED=1 tools/package.sh "$V"; else tools/package.sh "$V"; fi
tools/package-mac.sh "$V"
stop_vm

# The files people download, named as in docs/BETA-CHECKLIST.md.
REL="dist/release-$V"; rm -rf "$REL"; mkdir -p "$REL"
cp "dist/StarsDeluxe-$V.zip" "$REL/StarsDeluxe-$V-android.zip"
cp "dist/StarsDeluxe-$V/StarsDeluxe-$V.apk" "$REL/StarsDeluxe-$V.apk"
cp "dist/StarsDeluxe-$V-macOS.zip" "$REL/StarsDeluxe-$V-macos-arm64.zip"
cp plugin/usum-onescreen.3gx "$REL/usum-onescreen-$V.3gx"
# The package for the iPhone / iPad app: its script is kept outside this repository.
[ "$STARSMOD" = 1 ] && tools/package-starsmod.sh "$V" plugin/usum-onescreen.3gx "$REL"
(cd "$REL" && shasum -a 256 * > SHA256SUMS)

# Release signer: the certificate everyone's update must match.
SIGNER=$(ls -d "$ANDROID_HOME"/build-tools/*/apksigner 2>/dev/null | tail -1)
[ -n "$SIGNER" ] || die "apksigner not found under $ANDROID_HOME/build-tools"
CERT=$("$SIGNER" verify --print-certs "$REL/StarsDeluxe-$V.apk" | grep -m1 "SHA-256 digest" | awk '{print $NF}')
[ -n "$CERT" ] || die "the APK doesn't verify"
echo "release: APK certificate SHA-256 $CERT"

# Notes: the changelog's section for this version.
awk -v v="$V" '$0 ~ "^## \\[" v "\\]" {on=1; next} on && /^## \[/ {exit} on && !/^\[.*\]: http/ {print}' "$CL" > "$REL/NOTES.md"
printf '\nAPK signing certificate SHA-256: `%s`\nChecksums: SHA256SUMS.\n' "$CERT" >> "$REL/NOTES.md"
# Recommended specs (in every release's notes).
printf '\n' >> "$REL/NOTES.md"
sed -n '/^## Recommended specs$/,/^## /p' docs/PLAYING.md | sed '$d' | sed 's/^## Recommended specs$/### Recommended specs/' >> "$REL/NOTES.md"
sed -n '/^## Disclaimer$/,/^## /p' README.md | sed '/^## [^D]/d' | sed 's/^## Disclaimer$/### Disclaimer/' >> "$REL/NOTES.md"

if [ "$DRY_RUN" = 1 ] || [ "$LOCAL" = 1 ]; then
  echo "release: done, files in $REL (no tag, no GitHub draft)"; ls -l "$REL"; exit 0
fi
git tag -a "v$V" -m "Stars Deluxe $V"
git push origin "v$V"
# A version with a suffix (-test.N, -beta.N) is a pre-release; a plain one like 0.2.0 is a normal release.
PRE=(); [[ "$V" == *-* ]] && PRE=(--prerelease)
gh release create "v$V" --draft "${PRE[@]}" --title "Stars Deluxe $V" --notes-file "$REL/NOTES.md" \
  "$REL/StarsDeluxe-$V.apk" "$REL/StarsDeluxe-$V-android.zip" "$REL/StarsDeluxe-$V-macos-arm64.zip" \
  "$REL/usum-onescreen-$V.3gx" "$REL/SHA256SUMS"
echo "release: draft v$V created. Check it on GitHub, then publish it by hand."
