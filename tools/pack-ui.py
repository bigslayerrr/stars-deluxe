#!/usr/bin/env python3
"""The stars-ui pictures of the Windows and Mac apps in one file, stars-ui.pack (Python 3 standard library only).

    python3 -I tools/pack-ui.py OUT.pack DIR [DIR ...]   every *.png directly in the DIRs, by its file name
    python3 -I tools/pack-ui.py --check PACK DIR [DIR ...] [--table SliceTable.inc]
        fails unless the pack holds every *.png of the DIRs, byte for byte, and nothing else (and, with --table, a
        picture for every row of the plugin's slice table): the packaging scripts run it on what they ship
    python3 -I tools/pack-ui.py --list PACK               the names, sizes and checksums in a pack (and checks it)

On some PCs opening a file costs far more than reading it: the app's read-ahead of ~1,600 pictures per look could take
minutes. One file is opened once. The app (stars_overlay.cpp, stars_ui_pack.h) reads the pack first and the single
files of stars-ui/ where the pack is missing, damaged, or lacks one.

The format (stars_ui_pack.h has the same), all numbers little-endian:
  header  b"SDUIPACK" | u32 version (1) | u32 count | u32 index bytes | u32 CRC-32 of the index |
          u32 the whole file's size                                                              (28 bytes)
  index   count entries, names in strictly rising byte order:
          u16 name length | name (UTF-8) | u32 offset (from the file's start) | u32 size | u32 CRC-32 of the bytes
  data    the files' bytes as they are, in the index's order
The same pictures give the same file, byte for byte. A name in two DIRs is an error (the packages' copies would have
kept only one of them). The pack is built when packaging (tools/package-windows.ps1, tools/package-mac.sh), never
committed.
"""
import os
import re
import struct
import sys
import zlib

MAGIC = b"SDUIPACK"
VERSION = 1
HEADER = struct.Struct("<8sIIIII")
NAME_MOST = 1024


def collect(dirs):
    """{name: path} of every *.png directly in dirs; SystemExit on a name twice or a name the app can't look up."""
    found = {}
    for d in dirs:
        if not os.path.isdir(d):
            raise SystemExit("pack-ui: no folder %s" % d)
        for name in sorted(os.listdir(d)):
            path = os.path.join(d, name)
            if not name.endswith(".png") or not os.path.isfile(path):
                continue
            if name in found:
                raise SystemExit("pack-ui: %s is in two folders: %s and %s" % (name, found[name], path))
            raw = name.encode("utf-8")
            if not raw or len(raw) > NAME_MOST or any(c in name for c in "\0/\\"):
                raise SystemExit("pack-ui: a name the app can't look up: %r" % name)
            found[name] = path
    return found


def build(files):
    """The pack's bytes from {name: bytes}."""
    names = sorted(files, key=lambda n: n.encode("utf-8"))
    raws = [n.encode("utf-8") for n in names]
    if len(set(raws)) != len(raws):
        raise SystemExit("pack-ui: a name twice")
    index_bytes = sum(2 + len(r) + 12 for r in raws)
    offset = HEADER.size + index_bytes
    index = bytearray()
    for name, raw in zip(names, raws):
        data = files[name]
        index += struct.pack("<H", len(raw)) + raw + struct.pack("<III", offset, len(data), zlib.crc32(data) & 0xFFFFFFFF)
        offset += len(data)
    if offset > 0xFFFFFFFF:
        raise SystemExit("pack-ui: more than 4 GB")
    out = bytearray(HEADER.pack(MAGIC, VERSION, len(names), len(index), zlib.crc32(bytes(index)) & 0xFFFFFFFF, offset))
    out += index
    for name in names:
        out += files[name]
    return bytes(out)


def read(pack):
    """[(name, offset, size, crc)] of a pack's bytes, every check of the app's reader made; SystemExit if damaged."""
    try:
        return read_entries(pack)
    except (struct.error, UnicodeDecodeError):
        raise SystemExit("pack-ui: index damaged")


def read_entries(pack):
    if len(pack) < HEADER.size:
        raise SystemExit("pack-ui: shorter than its header")
    magic, version, count, index_bytes, index_crc, whole = HEADER.unpack_from(pack)
    if magic != MAGIC or version != VERSION:
        raise SystemExit("pack-ui: not a version %d stars-ui pack" % VERSION)
    if whole != len(pack):
        raise SystemExit("pack-ui: %d bytes, written as %d" % (len(pack), whole))
    start = HEADER.size + index_bytes
    if start > len(pack) or zlib.crc32(pack[HEADER.size:start]) & 0xFFFFFFFF != index_crc:
        raise SystemExit("pack-ui: index damaged or cut off")
    at, entries, last = HEADER.size, [], None
    for _ in range(count):
        (n,) = struct.unpack_from("<H", pack, at)
        raw = pack[at + 2:at + 2 + n]
        offset, size, crc = struct.unpack_from("<III", pack, at + 2 + n)
        at += 2 + n + 12
        if at > start or not raw or (last is not None and raw <= last):
            raise SystemExit("pack-ui: index damaged")
        if offset < start or offset + size > len(pack):
            raise SystemExit("pack-ui: %s past the end" % raw.decode("utf-8", "replace"))
        if zlib.crc32(pack[offset:offset + size]) & 0xFFFFFFFF != crc:
            raise SystemExit("pack-ui: %s damaged (checksum)" % raw.decode("utf-8", "replace"))
        entries.append((raw.decode("utf-8"), offset, size, crc))
        last = raw
    if at != start:
        raise SystemExit("pack-ui: index damaged")
    return entries


def check(pack_path, dirs, table=None):
    """SystemExit unless the pack at pack_path holds exactly the DIRs' pictures, byte for byte (and the table's)."""
    with open(pack_path, "rb") as f:
        pack = f.read()
    entries = read(pack)
    want = collect(dirs)
    have = {name: (offset, size) for name, offset, size, _ in entries}
    missing = sorted(set(want) - set(have))
    extra = sorted(set(have) - set(want))
    if missing:
        raise SystemExit("pack-ui: %s lacks %d pictures: %s" % (pack_path, len(missing), " ".join(missing[:20])))
    if extra:
        raise SystemExit("pack-ui: %s has %d pictures not in the folders: %s" % (pack_path, len(extra), " ".join(extra[:20])))
    for name, path in sorted(want.items()):
        offset, size = have[name]
        with open(path, "rb") as f:
            if f.read() != pack[offset:offset + size]:
                raise SystemExit("pack-ui: %s: %s differs from %s" % (pack_path, name, path))
    if table is not None:
        with open(table, encoding="utf-8") as f:
            rows = re.findall(r'(?m)^\{ "([^"]+)",', f.read())
        if not rows:
            raise SystemExit("pack-ui: no rows in %s" % table)
        lacking = sorted(r + ".png" for r in rows if r + ".png" not in have)
        if lacking:
            raise SystemExit("pack-ui: %s lacks %d pictures of %s: %s" % (pack_path, len(lacking), table, " ".join(lacking[:20])))
    print("pack-ui: %s holds all %d pictures%s" % (pack_path, len(entries), " and every row of %s" % table if table else ""))


def main(argv):
    if len(argv) >= 3 and argv[0] == "--check":
        table = None
        if "--table" in argv:
            i = argv.index("--table")
            if i + 1 >= len(argv):
                raise SystemExit("pack-ui: --table needs a file")
            table = argv[i + 1]
            argv = argv[:i] + argv[i + 2:]
        check(argv[1], argv[2:], table)
        return 0
    if len(argv) == 2 and argv[0] == "--list":
        with open(argv[1], "rb") as f:
            entries = read(f.read())
        for name, offset, size, crc in entries:
            print("%08x %9d %s" % (crc, size, name))
        print("pack-ui: %d pictures, %.1f MB" % (len(entries), sum(e[2] for e in entries) / 1048576.0))
        return 0
    if len(argv) < 2 or argv[0].startswith("-"):
        print(__doc__.strip().split("\n\n")[1], file=sys.stderr)
        return 2
    out, dirs = argv[0], argv[1:]
    files = {}
    for name, path in collect(dirs).items():
        with open(path, "rb") as f:
            files[name] = f.read()
    if not files:
        raise SystemExit("pack-ui: no pictures in %s" % " ".join(dirs))
    pack = build(files)
    tmp = out + ".tmp"
    with open(tmp, "wb") as f:
        f.write(pack)
    os.replace(tmp, out)
    print("pack-ui: %s: %d pictures, %.1f MB" % (out, len(files), len(pack) / 1048576.0))
    check(out, dirs)   # read back from the disk: every picture in it, byte for byte
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
