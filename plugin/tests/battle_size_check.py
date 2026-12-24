#!/usr/bin/env python3
"""The Battle Size preview (SettingsMenuView.cpp, both looks) shows the sizes the battle
really uses (BattleScreen.cpp): Medium, Small, Extra Small. Minimal is another layout, only drawn
smaller than those."""
import os
import re
import sys

src = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'Sources', 'Screens')
battle = open(os.path.join(src, 'BattleScreen.cpp'), encoding='latin-1').read()
view = open(os.path.join(src, 'SettingsMenuView.cpp'), encoding='latin-1').read()
m = re.search(r'SmallBattleScale = ([\d.]+)f, ExtraSmallBattleScale = ([\d.]+)f', battle)
want = [100, round(float(m.group(1)) * 100), round(float(m.group(2)) * 100)]
shown = [[int(n) for n in p.split(',')] for p in re.findall(r'pct\[4\] = \{([^}]*)\}', view)]
bad = [p for p in shown if p[:3] != want or p[3] >= p[2]]
print('battle_size_check: the battle uses %s, the previews show %s: %s' % (want, shown, 'FAILED' if bad or len(shown) != 2 else 'ok'))
sys.exit(1 if bad or len(shown) != 2 else 0)
