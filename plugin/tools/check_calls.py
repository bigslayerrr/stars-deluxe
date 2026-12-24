#!/usr/bin/env python3
"""Calls in main.cpp and Panel.cpp whose header isn't included. The host tests never build these two files.

    python3 tools/check_calls.py [--includes DIR] [FILE.cpp ...]      (from plugin/; default: Sources/main.cpp Sources/Panel.cpp)

Looked at: every call written with its namespace (OneScreen::Name(, Screens::Name(, UI::Record::Name(), and inside namespace
OneScreen every plain Name( too. A name has to be declared in a header that the file includes, directly or through other headers
(followed under Includes), or further up in the file itself. A plain name that no header of ours declares may come from the
framework or the system, so that one is left alone.

Not a compiler: it knows names and namespaces, not arguments. `// check_calls: ok` on the line silences it.
Prints one line for each missing name and exits 1 if there are any.
"""
import argparse
import os
import re
import sys

OK = "check_calls: ok"
TYPES = set("void bool char short int long float double signed unsigned auto".split())
KEYWORDS = set("""if for while switch return sizeof catch alignof alignas decltype static_cast reinterpret_cast const_cast dynamic_cast
new delete throw else do case and or not noexcept defined static_assert typeid co_return co_await co_yield operator __attribute__ asm
constexpr explicit requires void bool char short int long float double signed unsigned auto""".split())
TOKEN = re.compile(r'[A-Za-z_]\w*|::|->|&&|\|\||\d[\w.\']*|[^\s\w]')


def strip(text):
    """Without comments, strings and preprocessor lines, every line where it was."""
    def blank(m):
        s = m.group(0)
        lines = "\n" * s.count("\n")
        if s[0] == "/":
            return lines or " "
        if s[0] == "'":
            return "0"
        return '""' + lines
    text = re.sub(r'R"([^()\\\s]{0,16})\(.*?\)\1"|//(?:\\\n|[^\n])*|/\*.*?\*/|"(?:\\.|[^"\\\n])*"|(?<![0-9A-Fa-f])\'(?:\\.|[^\'\\\n])+\'',
                  blank, text, flags=re.S)
    return re.sub(r'^[ \t]*#(?:\\\n|[^\n])*', lambda m: "\n" * m.group(0).count("\n"), text, flags=re.M)


def read(path):
    with open(path, encoding="latin-1") as f:
        return f.read()


class Scan:
    """One file's tokens: what it declares (scope, name) with its place, and what it calls."""

    def __init__(self, text):
        self.declared = {}      # "OneScreen::UI::Name" -> the first token that declares it
        self.calls = []         # (token, line, chain, scope, using)
        self.aliases = []       # (scope, name, target)
        self.macros = set(re.findall(r'^[ \t]*#[ \t]*define[ \t]+(\w+)', text, flags=re.M))
        self.tokens(strip(text))

    def tokens(self, text):
        toks, lines, line, last = [], [], 1, 0
        for m in TOKEN.finditer(text):
            line += text.count("\n", last, m.start())
            last = m.start()
            toks.append(m.group(0))
            lines.append(line)
        # scopes: (kind, name), kind n: namespace, t: class / struct / enum, b: a body or an initialiser
        stack, using, head = [], [[]], []       # head: the statement so far
        i, n = 0, len(toks)

        def path(names=None):
            return [x for k, x in stack if k in "nt" and x]

        def add(name):
            self.declared.setdefault("::".join(path() + [name]), i)

        while i < n:
            t = toks[i]
            inside = any(k == "b" for k, _ in stack)
            if t == "{":
                kind, name = "b", ""
                words = [w for w in head if re.match(r'[A-Za-z_]', w)]
                if "namespace" in head and "(" not in head and "=" not in head:
                    at = head.index("namespace")
                    kind, name = "n", "".join(head[at + 1:])
                elif "(" not in head and "=" not in head and not inside:
                    for key in ("enum", "struct", "class", "union"):
                        if key in head:
                            rest = head[head.index(key) + 1:]
                            if ":" in rest:
                                rest = rest[:rest.index(":")]
                            rest = [w for w in rest if re.match(r'[A-Za-z_]', w) and w not in ("class", "struct", "final")]
                            kind, name = "t", rest[-1] if rest else ""
                            break
                    if words[:1] == ["extern"] and kind == "b":
                        kind = "n"      # extern "C" {
                if kind == "n" and "::" in name:
                    for part in name.split("::")[:-1]:
                        stack.append(("n", part))
                        using.append([])
                    # closed together: remember how many
                    stack.append(("n", name.split("::")[-1]))
                    using.append([])
                    self.__dict__.setdefault("_joined", {})[len(stack)] = name.count("::")
                else:
                    stack.append((kind, name))
                    using.append([])
                head = []
                i += 1
                continue
            if t == "}":
                if stack:
                    extra = self.__dict__.get("_joined", {}).pop(len(stack), 0)
                    for _ in range(extra + 1):
                        stack.pop()
                        using.pop()
                head = []
                i += 1
                continue
            if t == ";":
                if head[:2] == ["using", "namespace"]:
                    using[-1].append("".join(head[2:]))
                elif head[:1] == ["namespace"] and "=" in head:
                    self.aliases.append(("::".join(path()), head[1], "".join(head[3:])))
                elif head[:1] == ["using"] and "=" not in head and head[-1:]:
                    add(head[-1])
                    self.aliases.append(("::".join(path()), head[-1], "".join(head[1:])))
                head = []
                i += 1
                continue
            if t in ("public", "private", "protected") and i + 1 < n and toks[i + 1] == ":":
                head = []
                i += 2
                continue
            if re.match(r'[A-Za-z_]', t):
                before = toks[i - 1] if i else ""
                after = toks[i + 1] if i + 1 < n else ""
                if before in ("struct", "class", "enum", "union"):
                    add(t)
                elif after in ("(", "{", "=", ";", ",", "[", ")") or (head[:1] == ["typedef"] and after == ";"):
                    # a declaration has a type before the name, a call has not
                    typed = (re.match(r'[A-Za-z_]', before) and (before in TYPES or before not in KEYWORDS)) or before in ("*", "&", ">", "&&")
                    if before in ("*", "&", "&&") and i > 1:
                        typed = bool(re.match(r'[A-Za-z_>*&]', toks[i - 2])) and (toks[i - 2] in TYPES or toks[i - 2] not in KEYWORDS) and (len(head) <= 4 or not inside)
                    if after == "(" and before == "::":
                        chain = [t]
                        j = i - 1
                        while j > 0 and toks[j] == "::" and re.match(r'[A-Za-z_]', toks[j - 1]):
                            chain.insert(0, toks[j - 1])
                            j -= 2
                        glob = toks[j] == "::"
                        definition = not inside and "=" not in head and "(" not in head     # void Class::Method(...)
                        if not glob and not definition:
                            self.calls.append((i, lines[i], chain, path(), sum(using, [])))
                    elif after == "(" and before not in (".", "->") and t not in KEYWORDS and not typed and t not in ("defined",):
                        self.calls.append((i, lines[i], [t], path(), sum(using, [])))
                        if not inside and "=" not in head and "(" not in head:
                            add(t)      # a constructor
                    elif typed and before != "::" and before not in (".", "->"):
                        add(t)
            head.append(t)
            i += 1


def closure(path, includes):
    """The headers a file includes, and theirs."""
    seen, todo = [], [(path, read(path))]
    known = set()
    while todo:
        at, text = todo.pop()
        for name in re.findall(r'^[ \t]*#[ \t]*include[ \t]*"([^"]+)"', text, flags=re.M):
            for folder in (os.path.dirname(at), includes):
                full = os.path.normpath(os.path.join(folder, name))
                if os.path.isfile(full):
                    if full not in known:
                        known.add(full)
                        seen.append(full)
                        todo.append((full, read(full)))
                    break
    return seen


def places(chain, scope, using, aliases):
    """The full names a call may mean, the nearest first."""
    out = []
    scopes = [scope[:k] for k in range(len(scope), -1, -1)]
    for base in scopes:
        out.append("::".join(base + chain))
        for u in using:
            out.append("::".join(base + u.split("::") + chain))
    for where, name, target in aliases:
        if len(chain) > 1 and chain[0] == name:
            for base in scopes + [where.split("::") if where else []]:
                out.append("::".join(base + target.split("::") + chain[1:]))
    return [o.strip(":") for o in out]


def check(path, includes, headers):
    """[(line, name, what is wrong)]"""
    text = read(path)
    source, own = text.split("\n"), Scan(text)
    mine = closure(path, includes)
    declared, macros, aliases = set(), set(own.macros), list(own.aliases)
    for h in mine:
        scan = headers.get(h) or Scan(read(h))
        declared |= scan.declared.keys()
        macros |= scan.macros
        aliases += scan.aliases
    out, told = [], set()
    full_names = {full for scan in headers.values() for full in scan.declared if "::" in full and not full.startswith("CTRPluginFramework::")}
    ours = {full.split("::")[0] for full in full_names}
    inner = {part for full in full_names for part in full.split("::")[:-1]}
    named = {name for _, name, target in aliases if target.split("::")[0] in ours | inner}
    for at, line, chain, scope, using in own.calls:
        name = "::".join(chain)
        if chain[-1] in macros or OK in source[line - 1] or (line, name) in told:
            continue
        options = places(chain, scope, using, aliases)
        if any(o in declared or own.declared.get(o, at + 1) <= at for o in options):
            continue
        plain = len(chain) == 1
        if plain and "OneScreen" not in scope and "OneScreen" not in using:
            continue
        if not plain and chain[0] not in ours and chain[0] not in inner and chain[0] not in named:
            continue        # std::, svc..., the framework's
        found = sorted(os.path.relpath(h, os.path.dirname(includes)) for h, scan in headers.items() if any(o in scan.declared for o in options))
        if found:
            wrong = "declared in " + " and ".join(found[:2]) + ", not included"
        elif plain:
            continue
        elif own.declared.keys() & set(options):
            wrong = "declared further down in this file"
        elif chain[0] not in ours | named and not any(o.split("::")[0] in ours and "::".join(o.split("::")[:-1]) in
                                              {"::".join(f.split("::")[:-1]) for s in headers.values() for f in s.declared} for o in options):
            continue        # a class of the framework's with one of our names
        else:
            wrong = "declared nowhere"
        told.add((line, name))
        out.append((line, name, wrong))
    return out


def main():
    root = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("files", nargs="*")
    ap.add_argument("--includes", default=os.path.join(root, "Includes"))
    args = ap.parse_args()
    includes = os.path.normpath(args.includes)
    files = args.files or [os.path.join(root, "Sources", f) for f in ("main.cpp", "Panel.cpp")]
    headers = {}
    for folder, _, names in os.walk(includes):
        for name in names:
            if name.endswith((".hpp", ".h")):
                full = os.path.normpath(os.path.join(folder, name))
                headers[full] = Scan(read(full))
    missing = 0
    for path in files:
        for line, name, wrong in check(os.path.normpath(path), includes, headers):
            missing += 1
            print("%s:%d %s: %s" % (os.path.basename(path), line, name, wrong))
    if not missing:
        print("check_calls: every call in %s has its header" % ", ".join(os.path.basename(f) for f in files))
    return 1 if missing else 0


if __name__ == "__main__":
    sys.exit(main())
