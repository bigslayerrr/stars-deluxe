#!/usr/bin/env python3
"""Bundle the battle D and E slices (UI-only art from the design files) for the HD host.

    python3 plugin/tools/ui_slices.py <mockup battle dir> [--check]
    python3 plugin/tools/ui_slices.py --menus <mockup menus dir> <common-slices-d dir> [<slices dir> ...] [--check]

The second form adds the menus' slices (MENU_PREFIXES: menus/slices-d and slices-e, the extra
states' packs beside them, MENU_PACKS, each with slices-common) and
the common parts they use to what is there: PNGs into plugin/art/ui/menu-d/, menu-e/ and common-d/,
rows into the same table. Every other row stays as it is. A <slices dir> has one slices.json for both looks
(as the design files' bag and flower packs have it): its hc_* go to menu-e/, the rest to menu-d/ (BOTH_PREFIXES).

<mockup battle dir> is the hand-off folder with slices-d/ and common-slices-d/ (each with its
slices.json), and slices-e/ when it has one (Honeycomb,
every name hc_*, 20 Dec). It

  1. copies the PNGs the battle screens draw into plugin/art/ui/ (battle-d/ and battle-e/: every battle slice;
     common-d/: the shared parts they use: type pills, category badges, balls, button faces, the
     chip, gauge fills, gender glyphs). These go into the Android app's assets as stars-ui/
     (emulator/README.md) and the host draws them by name (UI/Record.hpp OpSlice);
  2. writes plugin/Includes/UI/SliceTable.inc: each slice's name, shape size, offset (ox, oy) and
     PNG size from slices.json, which the plugin places them by (UI/Slices.hpp).

Standard library only (like tools/png2h.py). --check: change nothing, exit 1 if the table or the
copied art differs from what would be written. The slices carry no game art (mockups README).
"""
import json, os, shutil, struct, sys

HERE = os.path.dirname(os.path.abspath(__file__))
PLUGIN = os.path.dirname(HERE)
ART = os.path.join(PLUGIN, 'art', 'ui')
TABLE = os.path.join(PLUGIN, 'Includes', 'UI', 'SliceTable.inc')

TYPES = ['normal', 'fighting', 'flying', 'poison', 'ground', 'rock', 'bug', 'ghost', 'steel',
         'fire', 'water', 'grass', 'electric', 'psychic', 'ice', 'dragon', 'dark', 'fairy']


def wanted_common(name):
    if name.startswith('typepill_') and name[-3:] in ('_21', '_22') and name[9:-3] in TYPES:
        return True   # 22: Honeycomb's foe plate types
    if name in ('hpfill_flat_green', 'hpfill_flat_yellow', 'hpfill_flat_red'):
        return True   # Honeycomb's party gems' mini bars
    if name in ('cat_phys_28', 'cat_spec_28', 'cat_stat_28', 'chip_44', 'fill_exp',
                'hpfill_green', 'hpfill_yellow', 'hpfill_red', 'gender_male_26', 'gender_female_26'):
        return True
    if name.startswith('ball_') and name.endswith('_30'):
        return True
    if name.startswith('button_') and name.endswith('_31'):
        return True
    return False


# Folders under menus/ with more slices for them, laid out the same way.
MENU_PACKS = ('party-states', 'summary-states')

# The menus drawn so far, by slice name. One line per screen.
MENU_PREFIXES = {
    'slices-d': ('p_', 's_'),                       # Party, Summary
    'slices-e': ('hc_p_', 'hc_s_', 'hc_x_pill_56'), # the same (the title and balls pills are the X menu's)
}

# The same for the folders that hold both looks: the Bag, the PC boxes, the Pokedex, their flowers,
# and the Summary's window onto the 3D model.
BOTH_PREFIXES = ('b_', 'hc_b_', 'c_', 'hc_c_', 'd_', 'hc_d_', 'f_', 'hc_f_', 's_window_', 'hc_s_window_', 's_leftright_32',
                 'bl_', 'hc_bl_')            # the battle's Bag and Pokemon list


def wanted_menu_common(name):
    if name in ('chip_46', 'cat_phys_26', 'cat_spec_26', 'cat_stat_26', 'cat_phys_32', 'cat_spec_32', 'cat_stat_32',
                'fill_base_high', 'fill_base_low', 'button_updown_32', 'ball_ok_26', 'ball_ok_34', 'ball_st_34', 'ball_fnt_34'):
        return True
    if name.startswith('typepill_') and name.endswith('_blank'):
        # The label is always live text: the game's own type name, in the player's language and font.
        return name[-9:-6] in ('_22', '_28', '_30', '_34') and name[9:-9] in TYPES
    if name.startswith('ball_') and name.endswith('_32'):
        return True
    return name.startswith('button_') and name.endswith('_32') and len(name) in (11, 15)   # A..Y, blank


def png_size(path):
    with open(path, 'rb') as f:
        head = f.read(24)
    assert head[:8] == b'\x89PNG\r\n\x1a\n', path
    return struct.unpack('>II', head[16:24])


def add_menus(menus, common, both, check):
    rows, copies = {}, []
    if os.path.exists(TABLE):
        with open(TABLE) as f:
            for line in f:
                if line.startswith('{ "'):
                    name, rest = line[3:].split('"', 1)
                    rows[name] = tuple(int(v) for v in rest.strip(' ,}\n').split(','))
    before = len(rows)
    folders = [(common, 'common-d', wanted_menu_common)]
    for pack in ('',) + MENU_PACKS:
        at = os.path.join(menus, pack)
        folders += [(os.path.join(at, 'slices-d'), 'menu-d', lambda n: n.startswith(MENU_PREFIXES['slices-d'])),
                    (os.path.join(at, 'slices-e'), 'menu-e', lambda n: n.startswith(MENU_PREFIXES['slices-e']))]
        if pack:
            folders.append((os.path.join(at, 'slices-common'), 'common-d', lambda n: n.startswith('mark_')))
    for folder in both:
        folders += [(folder, 'menu-e', lambda n: n.startswith('hc_') and n.startswith(BOTH_PREFIXES)),
                    (folder, 'menu-d', lambda n: not n.startswith('hc_') and n.startswith(BOTH_PREFIXES))]
    for folder, out, pick in folders:
        with open(os.path.join(folder, 'slices.json')) as f:
            entries = json.load(f)
        for e in entries:
            if not pick(e['id']):
                continue
            path = os.path.join(folder, e['file'])
            w, h = png_size(path)
            assert (w, h) == (e['png_w'], e['png_h']), (e['id'], w, h)
            row = (e['shape_w'], e['shape_h'], e['ox'], e['oy'], w, h)
            assert rows.get(e['id'], row) == row, 'another slice has this name: ' + e['id']
            rows[e['id']] = row
            copies.append((path, os.path.join(ART, out, e['id'] + '.png')))
    return write([(n,) + r for n, r in rows.items()], copies, check, '%d of them new; ' % (len(rows) - before))


def main(argv):
    if '--menus' in argv:
        dirs = [a for a in argv[argv.index('--menus') + 1:] if a != '--check']
        return add_menus(dirs[0], dirs[1], dirs[2:], '--check' in argv)
    if len(argv) < 2:
        print(__doc__)
        return 2
    src = argv[1]
    check = '--check' in argv
    rows, copies = [], []
    folders = [('slices-d', 'battle-d', lambda n: True), ('common-slices-d', 'common-d', wanted_common)]
    if os.path.exists(os.path.join(src, 'slices-e', 'slices.json')):
        folders.append(('slices-e', 'battle-e', lambda n: n.startswith('hc_')))
    for folder, out, pick in folders:
        with open(os.path.join(src, folder, 'slices.json')) as f:
            entries = json.load(f)
        for e in sorted(entries, key=lambda e: e['id']):
            name = e['id']
            if not pick(name):
                continue
            path = os.path.join(src, folder, e['file'])
            w, h = png_size(path)
            assert (w, h) == (e['png_w'], e['png_h']), (name, w, h)
            rows.append((name, e['shape_w'], e['shape_h'], e['ox'], e['oy'], w, h))
            copies.append((path, os.path.join(ART, out, name + '.png')))
    return write(rows, copies, check)


def write(rows, copies, check, note=''):
    names = [r[0] for r in rows]
    assert len(names) == len(set(names)), 'duplicate slice names'
    text = ['// Generated by plugin/tools/ui_slices.py from the battle mockups\' slices.json.',
            '// name, shape w h, ox oy (PNG top-left relative to the shape), PNG w h: 1080p pixels.',
            '// %d slices, sorted by name (UI/Slices.cpp looks them up by binary search).' % len(rows)]
    for r in sorted(rows):
        text.append('{ "%s", %d, %d, %d, %d, %d, %d },' % r)
    text = '\n'.join(text) + '\n'
    bad = []
    if check:
        if not os.path.exists(TABLE) or open(TABLE).read() != text:
            bad.append(TABLE)
        for a, b in copies:
            if not os.path.exists(b) or open(a, 'rb').read() != open(b, 'rb').read():
                bad.append(b)
        for b in bad:
            print('differs:', b)
        print('%d slices, %d differ' % (len(rows), len(bad)))
        return 1 if bad else 0
    with open(TABLE, 'w') as f:
        f.write(text)
    for a, b in copies:
        os.makedirs(os.path.dirname(b), exist_ok=True)
        shutil.copyfile(a, b)
    print('%d slices (%s%d PNGs) -> %s and %s' % (len(rows), note, len(copies), os.path.relpath(TABLE, PLUGIN), os.path.relpath(ART, PLUGIN)))
    return 0


if __name__ == '__main__':
    sys.exit(main(sys.argv))
