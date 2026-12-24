#!/usr/bin/env python3
"""The Bag's background leaves with the Summary's round opening cut out of them.

The Summary draws them behind its panels, and through the opening the game's 3D model shows: the leaves
must not lie over it. Reads f_back, f_back_top and hc_f_back_top in plugin/art/ui, writes *_window.png
beside them and their rows into UI/SliceTable.inc. Run it again when one of the three changes. Needs Pillow.
"""
import os, re
from PIL import Image

PLUGIN = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
TABLE = os.path.join(PLUGIN, 'Includes', 'UI', 'SliceTable.inc')
# folder, slice, where MenuParts::Backdrop puts it, the opening (SummaryStyled.cpp Behind)
CUTS = [('menu-d', 'f_back', (0, 440), (388, 328, 192)),
        ('menu-d', 'f_back_top', (90, 0), (388, 328, 192)),
        ('menu-e', 'hc_f_back_top', (90, 0), (358, 329, 118))]

text = open(TABLE).read()
head = [l for l in text.splitlines() if l.startswith('//')]
rows = {re.match(r'\{ "([^"]+)"', l).group(1): l for l in text.splitlines() if l.startswith('{')}
for folder, name, (x, y), (cx, cy, r) in CUTS:
    nums = [int(n) for n in re.findall(r'-?\d+', rows[name].split('",')[1])]
    image = Image.open(os.path.join(PLUGIN, 'art', 'ui', folder, name + '.png')).convert('RGBA')
    px = image.load()
    for v in range(image.height):
        for u in range(image.width):
            d = ((x + nums[2] + u + 0.5 - cx) ** 2 + (y + nums[3] + v + 0.5 - cy) ** 2) ** 0.5
            keep = min(1.0, max(0.0, d - r + 0.5))
            if keep < 1.0:
                p = px[u, v]
                px[u, v] = p[:3] + (round(p[3] * keep),)
    image.save(os.path.join(PLUGIN, 'art', 'ui', folder, name + '_window.png'), optimize=True)
    rows[name + '_window'] = rows[name].replace('"%s"' % name, '"%s_window"' % name)
head = [re.sub(r'\d+ slices', '%d slices' % len(rows), l) for l in head]
with open(TABLE, 'w') as f:
    f.write('\n'.join(head + [rows[n] for n in sorted(rows)]) + '\n')
