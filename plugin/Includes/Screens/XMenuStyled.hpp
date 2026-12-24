#pragma once

// The X menu in Alola Edge and Hauoli Honeycomb (the design files' BUILD-SPEC.md,
// 21 Dec), for hosts that draw UI slices. Pure C++ like XMenuGrid.cpp, which hands over to it
// through XMenuStyleOps; every other look and host keeps the dock.

#include "Screens/XMenuGrid.hpp"

namespace OneScreen
{
    // Installs the two looks into XMenuGrid.cpp (once, at start).
    void XMenuInstallStyles(void);
    // ui_style is Edge or Honeycomb and the host draws slices.
    bool XMenuStyledOn(void);
    // The view's motion is still running: draw every frame until false.
    bool XMenuStyledMoving(const XMenuView &view);

    // One entry's label: the lines and size the spec's rules give, shrunk to the plate if needed.
    struct XMenuLabel { std::string line[2]; int lines = 1; float size = 30.f; };
    XMenuLabel XMenuStyledLabel(int index, bool honey);
}
