#!/usr/bin/env python3
"""Add one more set of slices to the table and art/ui, leaving every other row as it is.

    python3 plugin/tools/ui_slices_add.py <folder with slices.json> <folder under art/ui> <name prefix, or a comma list of names>

ui_slices.py --menus takes the menus' folders whole; this is for a pack on its own (the X menu,
the battle additions, the flowers)."""
import json, os, shutil, sys
from ui_slices import ART, TABLE, png_size


def add(argv):
    folder, out, pick = argv
    names = set(pick.split(',')) if ',' in pick else None
    with open(TABLE) as f:
        old = [l for l in f.read().splitlines() if l.startswith('{ "')]
    rows = dict((l.split('"')[1], l) for l in old)
    with open(os.path.join(folder, 'slices.json')) as f:
        entries = json.load(f)
    n = 0
    os.makedirs(os.path.join(ART, out), exist_ok=True)
    for e in entries:
        name = e['id']
        if name not in names if names is not None else not name.startswith(pick):
            continue
        path = os.path.join(folder, e['file'])
        w, h = png_size(path)
        assert (w, h) == (e['png_w'], e['png_h']), (name, w, h)
        rows[name] = '{ "%s", %d, %d, %d, %d, %d, %d },' % (name, e['shape_w'], e['shape_h'], e['ox'], e['oy'], w, h)
        shutil.copyfile(path, os.path.join(ART, out, name + '.png'))
        n += 1
    with open(TABLE) as f:
        head = [l for l in f.read().splitlines() if l.startswith('//')]
    head = [('// %d slices, sorted by name (UI/Slices.cpp looks them up by binary search).' % len(rows)) if 'sorted by name' in l else l for l in head]
    with open(TABLE, 'w') as f:
        f.write('\n'.join(head + [rows[k] for k in sorted(rows)]) + '\n')
    print('%d slices added from %s, %d in the table' % (n, folder, len(rows)))
    return 0


if __name__ == '__main__':
    if len(sys.argv) != 4:
        print(__doc__)
        sys.exit(2)
    sys.exit(add(sys.argv[1:]))
