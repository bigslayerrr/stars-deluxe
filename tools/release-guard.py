#!/usr/bin/env python3
"""A public build's guard: tools/release.sh runs it before it builds anything.

    python3 -I tools/release-guard.py [ROOT]     (ROOT: the repository, by default the one this script is in)

It stops (exit 1) and names every mark that is missing, unless both hold:
  1. The tree is a release tree: the plugin has no build-time feature switches left. No header defines one
     (`#define SD_<NAME>_HAS_<FEATURE>`), no code tests one (`#if SD_<NAME>_HAS_<FEATURE>`) and no Makefile fences
     with one (`# <name>-cut <FEATURE> begin`). A tree with switches builds whatever they say, not the release.
  2. The plugin is compiled with Extra wild Pokemon and Following Pokemon off: plugin/Includes/Settings.hpp has
     `bool wildExtras = false;` and `bool follower = false;`, and the settings file that plugin/Sources/Settings.cpp
     writes on the first start says `wild_extras = off` and `follower = off`. Each of them once, and under no #if
     (which could choose another value when the plugin is compiled).
"""
import os
import re
import sys

SWITCH = re.compile(r"^\s*#\s*(?:if|ifdef|ifndef|elif|define)\b[^\n]*\bSD_[A-Z]+_HAS_[A-Z_]+")
MAKE_SWITCH = re.compile(r"^\s*#\s*[a-z]+-cut\s+[A-Z_]+\s+(?:begin|end)\s*$")
CODE = (".cpp", ".hpp", ".h", ".c", ".inc")
SKIP_DIRS = {"build", "analysis", ".git", "__pycache__"}

HPP = "plugin/Includes/Settings.hpp"
CPP = "plugin/Sources/Settings.cpp"
# (what players call it, the member in Settings.hpp, the key in the settings file)
DEFAULTS = [("Extra wild Pokemon", "wildExtras", "wild_extras"), ("Following Pokemon", "follower", "follower")]


def switches(root):
    """[(path, line number, line)] of the feature switches left in the plugin."""
    found = []
    for dirpath, dirs, names in os.walk(os.path.join(root, "plugin")):
        dirs[:] = sorted(d for d in dirs if d not in SKIP_DIRS)
        for nm in sorted(names):
            if not nm.endswith(CODE) and nm != "Makefile" and not nm.endswith(".mk"):
                continue
            path = os.path.join(dirpath, nm)
            rx = SWITCH if nm.endswith(CODE) else MAKE_SWITCH
            with open(path, encoding="utf-8", errors="replace") as f:
                for n, line in enumerate(f, 1):
                    if rx.search(line):
                        found.append((os.path.relpath(path, root), n, line.strip()))
    return found


def under_if(lines):
    """For each line: whether a preprocessor conditional encloses it."""
    depth, out = 0, []
    for line in lines:
        s = line.strip()
        if re.match(r"#\s*if", s):
            depth += 1
            out.append(True)
            continue
        if re.match(r"#\s*endif", s):
            depth = max(0, depth - 1)
            out.append(True)
            continue
        out.append(depth > 0)
    return out


def values(path, pattern):
    """[(line number, the value, under an #if)] of the lines that match pattern (its group 1 is the value)."""
    with open(path, encoding="utf-8", errors="replace") as f:
        lines = f.read().split("\n")
    inside = under_if(lines)
    rx = re.compile(pattern)
    return [(n, m.group(1), inside[n - 1]) for n, line in enumerate(lines, 1) for m in [rx.search(line)] if m]


def one_value(path, rel, pattern, off, what):
    """None when path sets it once, to off, under no #if; else what is wrong."""
    if not os.path.isfile(path):
        return f"{rel} is missing, so the default of {what} can't be read"
    found = values(path, pattern)
    if not found:
        return f"{rel} sets no default for {what}"
    if len(found) > 1:
        return f"{rel} sets {what} {len(found)} times (lines {', '.join(str(n) for n, _, _ in found)}): which one is compiled?"
    n, value, inside = found[0]
    if inside:
        return f"{rel}:{n}: the default of {what} is under an #if, so the build may choose another one"
    if value != off:
        return f"{rel}:{n}: {what} is {value} by default; a public build needs it off"
    return None


def problems(root):
    wrong = []
    left = switches(root)
    if left:
        where = "; ".join(f"{p}:{n}" for p, n, _ in left[:5]) + (f" and {len(left) - 5} more" if len(left) > 5 else "")
        wrong.append(f"not a release tree: the plugin still has {len(left)} feature switch lines ({where})")
    for name, member, key in DEFAULTS:
        for problem in (one_value(os.path.join(root, HPP), HPP, r"^\s*bool\s+" + member + r"\s*=\s*(\w+)\s*;", "false", name),
                        one_value(os.path.join(root, CPP), CPP + " (the settings file it writes)",
                                  r'^\s*"' + key + r'\s*=\s*(\w+)\\n"', "off", name)):
            if problem:
                wrong.append(problem)
    return wrong


def main(argv):
    root = os.path.abspath(argv[1]) if len(argv) > 1 else os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
    wrong = problems(root)
    for w in wrong:
        print("release-guard: " + w, file=sys.stderr)
    if wrong:
        print(f"release-guard: stopped: {len(wrong)} marks of a public build missing", file=sys.stderr)
        return 1
    print("release-guard: release tree, Extra wild Pokemon and Following Pokemon off by default")
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
