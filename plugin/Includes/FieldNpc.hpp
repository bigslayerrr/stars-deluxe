#pragma once

// NPC and object pop-in in the widened field view. The rules are in
// FieldNpcRules.hpp; this is the glue (Sources/FieldNpc.cpp).
//
// [field] npc_radius: the code.bin perspective hook widens only the matrix it builds. The field
// camera's own fovy / aspect (camera vtable 0x64E308, +0xAC / +0xB0, docs/WIDESCREEN.md) stay at
// the 3DS's 5:3, so anything the game decides from them (what counts as on screen) still uses
// the narrow view. With npc_radius on, the camera's aspect field holds the drawn width (times
// the setting) between builds, and the hook puts the game's own 5:3 back for every build, so the
// picture itself does not change.
// [field] npc_fade: a soft dark fade over the columns that are drawn but outside the game's own
// view, through the top-screen filter pass (Settings.hpp SetEdgeFade).
// "npc watch on": logs field people appearing and going (move-model slots), with their distance.

#include <cstdint>
#include <string>

namespace OneScreen
{
    // Game thread, from the code.bin perspective hook (Widescreen.cpp FieldPerspectiveHook),
    // before the hook's own rewrite: the aspect the hook should use (the game's own 5:3 when the
    // camera's field holds ours). Lock-free; reads and stores a few words.
    float FieldNpcIncomingAspect(uint32_t out, float fovy, float aspect);
    // After the original builder ran: the incoming (stock) fovy / aspect and what was drawn.
    // Writes the published camera's aspect field when npc_radius asks for it.
    void FieldNpcAfterBuild(uint32_t out, float stockFovy, float stockAspect, float drawnFovy, float drawnAspect);

    // Plugin thread, once per frame. Reads nothing while npc_radius, npc_fade and the watch are off.
    std::string FieldNpcFrame(uint32_t sceneManager);

    // The "npc" command: "npc" / "npc status", "npc watch on|off", "npc reset",
    // "npc radius off|on|1.0..1.25", "npc fade off|on|1..100" (session only; not saved).
    std::string FieldNpcCommand(const std::string &args);
}
