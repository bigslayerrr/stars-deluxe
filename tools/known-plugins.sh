#!/bin/zsh
# known-plugins.sh [--check] [DIR...]: emulator/known-files.txt, the SHA-1 sums of every plugin and
# menu translation we ever released. The apps carry it: a file on the list that they find in a
# player's folder is ours and is replaced by the newer one; one that isn't may be the player's own
# (StarsPlugin.kt, stars_overlay.cpp InstallCarriedFile).
#
# Reads the release packages (APK, Mac and Windows zips, loose .3gx) below the DIRs, by default the
# dist folders on this Mac, and adds what is new. Nothing is ever taken off the list, so old
# packages may be deleted. Paths with "draft" in them never went out and are skipped, except a release
# folder with a file PUBLIC in it: public versions are made in a folder of that name.
# --check changes nothing and fails when a release is missing from the list.
#
# Where it is called (the Windows workflow has no old packages, so the list is committed):
#   release.sh             after the clean-tree check:  tools/known-plugins.sh --check || die ...
#                          with the lang/ copy:         cp emulator/known-files.txt "$AZ/src/android/app/src/main/assets/plugin/"
#                          at the very end:             tools/known-plugins.sh   (commit it with the next version)
#   package.sh             beside the plugin check: the APK's assets/plugin/known-files.txt must be emulator/'s
#   package-mac.sh         beside the plugin copy:  cp emulator/known-files.txt "$APP/Contents/Resources/"
#   package-windows.ps1    beside the plugin copy:  Copy-Item emulator/known-files.txt "$Out/"   (windows.yml calls it)
#   package.sh             SOURCE_APP += known-files.txt, SOURCE_TOOLS += known-plugins.sh
set -e
R="${STARS_ROOT:-$(cd "$(dirname "$0")/.." && pwd)}"
LIST="${KNOWN_LIST:-$R/emulator/known-files.txt}"
CHECK=0; [ "$1" = --check ] && { CHECK=1; shift; }
[ $# -gt 0 ] || set -- "$R"/dist(N) "$R"/.local/retired-apps(N) "$R"/../stars-launch-draft/*/dist/release-*/PUBLIC(N:h)
exec python3 -I - "$LIST" "$CHECK" "$@" <<'EOF'
import hashlib, os, re, sys, zipfile
path, check, tops = sys.argv[1], sys.argv[2] == "1", sys.argv[3:]
WANT = re.compile(r"(?:^|/)(?:usum-onescreen[^/]*\.3gx|lang/([A-Za-z-]+\.json))$")
VERSION = re.compile(r"\d+\.\d+\.\d+(?:-(?:alpha|beta|test)\.\d+(?:\.\d+)*(?:\.test\d+|-mali\.\d+)?)?")
found, releases = {}, {}                      # (sum, name) -> where; version -> sums of its plugin

def add(data, name, where):
    m = WANT.search(name)
    if m.group(1) == "en.json":               # built into the plugin, never installed
        return
    entry = (hashlib.sha1(data).hexdigest(), "lang/" + m.group(1) if m.group(1) else "usum-onescreen.3gx")
    found.setdefault(entry, where)
    v = VERSION.search(where)
    if v and not m.group(1):
        releases.setdefault(v.group(0), {}).setdefault(entry[0], where)

for top in tops:
    public = os.path.exists(os.path.join(top, "PUBLIC"))
    for folder, _, files in os.walk(top):
        for n in sorted(files):
            p = os.path.join(folder, n)
            if "draft" in p and not public:
                continue
            if n.endswith((".apk", ".zip")):
                with zipfile.ZipFile(p) as z:
                    for i in z.namelist():
                        if WANT.search(i):
                            add(z.read(i), i, p)
            elif WANT.search(p):
                with open(p, "rb") as f:
                    add(f.read(), p, p)

for v, sums in sorted(releases.items()):      # one plugin per release, whatever the package
    if len(sums) > 1:
        print("known-plugins: %s has %d different plugins:\n  %s" % (
            v, len(sums), "\n  ".join(s + "  " + w for s, w in sums.items())), file=sys.stderr)

listed = set()
if os.path.exists(path):
    with open(path) as f:
        listed = {tuple(l.split()) for l in f if l.strip()}
new = set(found) - listed
if check:
    for s, n in sorted(new):
        print("known-plugins: not on the list: %s  %s (%s)" % (s, n, found[s, n]), file=sys.stderr)
    sys.exit(1 if new else 0)
with open(path, "w", newline="\n") as f:
    f.writelines("%s  %s\n" % e for e in sorted(listed | set(found), key=lambda e: (e[1], e[0])))
print("known-plugins: %d releases read, %d files on the list (%d new)" % (len(releases), len(listed | set(found)), len(new)))
EOF
