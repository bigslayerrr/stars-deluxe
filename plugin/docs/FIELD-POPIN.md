# Field pop-in in the wide view

Player report: "the pop in is kinda crazy". People and objects appear late at the edges of the
widened field view.

## What the plugin does to the field camera

The code.bin perspective hook (`Widescreen.cpp`, `FieldPerspectiveHook` at `0x3631CC`) rewrites
only the arguments of the matrix being built: the aspect (`[display] aspect`, 16:9 by default)
and, with `[display] field_fov`, the vertical angle. The field camera object itself (vtable
`0x64E308`, fovy `+0xAC`, aspect `+0xB0`; see [WIDESCREEN.md](WIDESCREEN.md) "Camera findings")
keeps the 3DS's 5:3 and its own angle. Anything the game decides from those fields, rather than
from the matrix, still sees the narrow view. If the game's "is it on screen" test is one of them
(not checked: the culling code is not identified), things in the side strips the 3DS never showed
are not drawn until they cross into the 5:3 view: a pop a fixed distance in from each edge, at
any depth, also while standing still and turning.

The strip each side, in the 400-px picture, is `200 * (1 - stock / drawn)` of the horizontal
half-angle tangents: 12.5 px at 16:9, 57 px at 21:9, wider with `field_fov` above 1 (`npc`
prints the live value).

A second, independent cause would be the game's own spawn distance for field people: the move
model manager has a fixed table of 35 models (`Controller.cpp`), so people are created and
removed as you walk. That shows as a pop at a distance, not at the sides. `npc watch on` tells
the two apart: frustum pops add no log lines; spawns log a line with their distance.

## Settings (`[field]`, both off by default)

| Key | Values | What it does |
|---|---|---|
| `npc_radius` | `off`, `on` (1.10), `1.0`..`1.25` (hard cap) | Between builds, the field camera's aspect field holds the drawn width times this value, so a test that reads the camera sees the wide view plus a margin. The hook gives the builder the game's own 5:3 back every time, so the picture is unchanged. Gated like `field_fov` (walking or standing; no menu, script, map or Festival Plaza); otherwise, and when off, the game's own value is written back at the camera's next build. |
| `npc_fade` | `off`, `on` (60), `1`..`100` | A soft dark fade over that side strip only (at most 60 px each side, alpha at most 160), strongest at the edge, through the top-screen filter pass. Not with `filter = vignette` (which already darkens the edges). Any FieldRo scene except Festival Plaza. |

Neither allocates from the game's heaps. The camera is found from the hook's own `out` pointer
(the nearest object at or below it with the camera's vtable and both fields equal to the
builder's arguments); if none is found, `npc_radius` does nothing and says so once in the log.

## Commands

- `npc` / `npc status`: settings, camera found, writes / restores, the strip width, the
  spawn log summary.
- `npc watch on|off`: log field people appearing and going (every 8th frame, at most 60 lines).
- `npc reset`, `npc radius off|on|1.0..1.25`, `npc fade off|on|1..100` (session only).

## Device results (Thor, 19 Dec)

Tested on the AYN Thor in Malie, Konikoni, Hau'oli and Route 1 at 16:9, and in
Konikoni, Hau'oli and Route 1 at 21:9 with `field_fov` 1.2. Walking in short steps, at each stop
the screen was captured with the radius off and at 1.25 (54 stops as off, on, off, on; 26 earlier
ones as off, on, off) and compared; anything shown only with the radius on, steady across the
pairs, would be a cull the radius fixes.

- **No side-strip culling seen.** People standing or walking in the side strips were drawn with
  `npc_radius` off, at 16:9 and at 21:9 + `field_fov` 1.2, in all four places. The off/on
  comparison found nothing in any of the 80 stops (the only differences were people walking). The game does not seem to cull field people
  from the camera's 5:3 field, so `npc_radius` changes nothing on screen (and costs nothing).
- **Camera lookup:** the builder's `out` is a stack temporary (0FFFF628), so the scan below it
  never finds the camera. Added a fallback: the field cameras sit early in the linear heap
  (30006DC0.., stride 0x128 on the volcano save; 30008DE8 in Malie, 300081F4 in Hau'oli), so the
  lowest object in 30000000..30020000 with the camera vtable and the builder's fovy and aspect is
  taken. Poking +0xB0 of the first one moves the picture; the other two do not.
- **`npc watch`:** the manager's 35 pointers never change; each slot is a fixed object (stride
  0x4D8). A slot in use is linked into the active list at +0x0C (0 when free), so the watcher now
  counts a slot as "in" only while that link is set. Hau'oli: people are created 13 to 184 m
  from the player (none closer than 13 m) as you walk.
- **Perf:** radius 1.25 + fade on + watch on vs all off: 509 vs 511 frames in 8.5 s.
- **Not reproduced:** a pop inside the view. The player's report needs a place and a clip.

## Not done here

A per-person fade (the model's colour path turned field models black for the follower,
`Follower.cpp`), and a wider spawn radius or keep-alive (the spawn code is not identified). The
rules for those are in `FieldNpcRules.hpp` (`AdmitActor`, `LoadFits`, `Keep`) with the heap guard
pro13 / pro25 use (`largest >= need + 32 KB`), host-tested in `tests/field_npc_test.cpp`.
