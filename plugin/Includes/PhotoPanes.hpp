#pragma once
// The Trainer Passport's window onto the game's own photo of the player: which of the page's panes move when its
// layout has been worked out. Pure: `Memory` reads and writes the game's panes, the test's are its own.
//   u32 Word(at), float &Number(at), const char *Name(pane), u8 Byte(at)

#include <cmath>
#include <cstring>

#include "SidePanels.hpp"

namespace OneScreen
{
    namespace PhotoPanes
    {
        static constexpr unsigned Parent = 0xC, Width = 0x3C, Height = 0x40, Flags = 0x44, Alpha = 0x46, Anchor = 0x47, GlobalX = 0x54, GlobalY = 0x64;
        static constexpr float Half = 31.f;         // half the photo's side in the layout's units
        static constexpr float Away = 4000.f;       // off every picture

        // The pane and everything above it, up to `root`, is shown.
        template<class Memory>
        bool Shown(Memory &m, uintptr_t pane, uintptr_t root)
        {
            for (int up = 0; up < 16; up++)
            {
                if ((m.Byte(pane + Flags) & 1) == 0 || m.Byte(pane + Alpha) == 0) return false;
                if (pane == root) return true;
                pane = m.Word(pane + Parent);
                if (pane == 0) return false;
            }
            return false;
        }

        struct Found { bool photo = false, waits = false; };

        // Once the whole layout under `root` has its places. `move`: the photo goes to (x, y), and what the game draws over
        // it there goes away. The places are worked out anew each frame, so nothing has to be put back: only `root` has to
        // be marked for it.
        template<class Memory>
        Found Look(Memory &m, uintptr_t root, bool move, float x, float y)
        {
            Found out;
            uintptr_t photo = 0;
            const auto read = [&](uintptr_t at) { return (uintptr_t)m.Word(at); };
            const bool whole = VisitSidePanelPanes(root, read, [&](uintptr_t pane) {
                const char *name = m.Name(pane);
                if (name[0] == 'P' && std::strcmp(name, "PlayerPhoto") == 0) { if (Shown(m, pane, root)) { photo = pane; out.photo = true; } }
                else if (pane != root)
                {
                    // The timer while the photo loads: something shown under Timer_pos. That itself is only its place, and
                    // always there (Thor, 23 Dec: the photo never came up).
                    const uintptr_t up = m.Word(pane + Parent);
                    if (up != 0 && up != root && std::strcmp(m.Name(up), "Timer_pos") == 0 && Shown(m, pane, root)) out.waits = true;
                }
            });
            if (!whole) return Found();
            if (!move) return out;
            // Before the photo in the tree: drawn under it. Another layout of the page: only its texts can lie over it.
            bool after = false, own = false;
            const float dx = photo != 0 ? x - m.Number(photo + GlobalX) : 0.f, dy = photo != 0 ? y - m.Number(photo + GlobalY) : 0.f;
            VisitSidePanelPanes(root, read, [&](uintptr_t pane) {
                if (photo != 0)
                {
                    own = false;
                    uintptr_t up = pane;
                    for (int i = 0; i < 16 && up != 0 && !own; i++) { own = up == photo; if (up == root) break; up = m.Word(up + Parent); }
                    if (own) { m.Number(pane + GlobalX) += dx; m.Number(pane + GlobalY) += dy; after = true; return; }
                    if (!after) return;
                }
                else if (std::strncmp(m.Name(pane), "Text", 4) != 0) return;
                const float w = m.Number(pane + Width) * std::fabs(m.Number(pane + 0x48)), h = m.Number(pane + Height) * std::fabs(m.Number(pane + 0x5C));
                if (!(w > 0.f && h > 0.f) || w >= 390.f) return;        // the whole page's: its fade
                const unsigned at = m.Byte(pane + Anchor), side = at & 3, tall = at >> 2 & 3;
                const float l = m.Number(pane + GlobalX) - (side == 1 ? 0.f : side == 2 ? w : w / 2.f);
                const float t = m.Number(pane + GlobalY) + (tall == 1 ? 0.f : tall == 2 ? h : h / 2.f);
                if (l < x + Half && l + w > x - Half && t > y - Half && t - h < y + Half) m.Number(pane + GlobalX) += Away;
            });
            return out;
        }
    }
}
