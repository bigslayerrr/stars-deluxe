#!/usr/bin/env python3
"""tools/check_calls.py on a small made-up plugin."""
import os
import subprocess
import sys
import tempfile

TOOL = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "tools", "check_calls.py")
HEADERS = {
    "Good.hpp": '#pragma once\n#include "Deep/Inner.hpp"\nnamespace OneScreen\n{\n    void Good(int n);\n    struct Box { Box(int); void Method(void); };\n}\n',
    "Deep/Inner.hpp": "namespace OneScreen { namespace Screens { bool *Inner(void); } }\n",
    "Rest.hpp": "namespace OneScreen\n{\n    // bool Commented(void);\n    bool MenuRestFrame(void);\n    namespace Screens { void Draw(int); }\n    namespace UI::Record { void Init(void); }\n}\n",
}
START = '#include "Good.hpp"\n#include <cstdio>\n'
# (what, the .cpp after its includes, the lines expected: number, name, a part of the reason)
CASES = [
    ("a good call", "void F() { OneScreen::Good(1); }", []),
    ("through another header", "void F() { OneScreen::Screens::Inner(); }", []),
    ("header missing", "void F()\n{\n    if (OneScreen::MenuRestFrame()) return;\n}", [(5, "OneScreen::MenuRestFrame", "declared in Includes/Rest.hpp, not included")]),
    ("declared nowhere", "void F() { OneScreen::Nothing(); }", [(3, "OneScreen::Nothing", "declared nowhere")]),
    ("only in a comment", "void F() { OneScreen::Commented(); }", [(3, "OneScreen::Commented", "declared nowhere")]),
    ("Screens:: inside OneScreen", "namespace OneScreen\n{\n    void F() { Screens::Inner(); Screens::Draw(1); }\n}", [(5, "Screens::Draw", "Rest.hpp")]),
    ("plain, inside OneScreen", "namespace OneScreen\n{\n    void F() { Good(1); MenuRestFrame(); }\n}", [(5, "MenuRestFrame", "Rest.hpp")]),
    ("plain, the system's", "namespace OneScreen { void F() { svcSleepThread(1); std::printf(\"\"); } }", []),
    ("plain, outside OneScreen", "void F() { MenuRestFrame(); }", []),
    ("using namespace", "using namespace OneScreen;\nvoid F() { Good(1); MenuRestFrame(); }", [(4, "MenuRestFrame", "Rest.hpp")]),
    ("namespace alias", "namespace R = OneScreen::UI::Record;\nvoid F() { R::Init(); }", [(4, "R::Init", "Rest.hpp")]),
    ("a member is no call of ours", "void F(OneScreen::Box &b, OneScreen::Box *p) { b.MenuRestFrame(); p->MenuRestFrame(); OneScreen::Box(1); }", []),
    ("in text and comments", 'void F() { std::printf("OneScreen::MenuRestFrame()"); } // OneScreen::MenuRestFrame()\n/* OneScreen::MenuRestFrame() */', []),
    ("silenced", "void F() { OneScreen::MenuRestFrame(); }     // check_calls: ok", []),
    ("its own function", "namespace OneScreen\n{\n    static bool Own(int) { return true; }\n    void F() { Own(1); }\n}\nvoid G() { OneScreen::Own(1); }", []),
    ("its own, declared too late", "void G() { OneScreen::Own(1); }\nnamespace OneScreen { bool Own(int) { return true; } }", [(3, "OneScreen::Own", "further down")]),
    ("the wrong namespace", "void F() { OneScreen::Inner(); }", [(3, "OneScreen::Inner", "declared nowhere")]),
    ("split over lines", "void F()\n{\n    return OneScreen::\n        MenuRestFrame ();\n}", [(6, "OneScreen::MenuRestFrame", "Rest.hpp")]),
    ("in a macro's place, after return and !", "bool F() { return !OneScreen::MenuRestFrame() && OneScreen::MenuRestFrame(); }", [(3, "OneScreen::MenuRestFrame", "Rest.hpp")]),
]


def main():
    failed = 0
    with tempfile.TemporaryDirectory() as root:
        for name, text in HEADERS.items():
            path = os.path.join(root, "Includes", name)
            os.makedirs(os.path.dirname(path), exist_ok=True)
            with open(path, "w") as f:
                f.write(text)
        source = os.path.join(root, "main.cpp")
        for what, text, expected in CASES:
            with open(source, "w") as f:
                f.write(START + text + "\n")
            run = subprocess.run([sys.executable, "-I", TOOL, "--includes", os.path.join(root, "Includes"), source], capture_output=True, text=True)
            lines = run.stdout.splitlines() if expected else []
            good = run.returncode == (1 if expected else 0) and not run.stderr and len(lines) == len(expected)
            good = good and all(l.startswith("main.cpp:%d %s: " % (n, name)) and why in l for l, (n, name, why) in zip(lines, expected))
            if not good:
                failed += 1
                print("FAIL %s:\n%s%s" % (what, run.stdout, run.stderr))
    print("check_calls_test: %d cases, %d failed" % (len(CASES), failed))
    return failed != 0


if __name__ == "__main__":
    sys.exit(main())
