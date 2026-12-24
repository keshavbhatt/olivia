#!/usr/bin/env python3
"""Fails when the window's code draws with a colour or a size of its own where ktechpit-style
has a token: hex colours, QColor from numbers, Qt's named colours, raw pixel sizes in calls that
size or place a widget, font sizes set by number, and a focus look drawn from
hasFocus() (it would show after a click). ui_lint.py checks spacing and margins.

    tests/ui_literals.py src/ui
"""
import pathlib
import re
import sys

# look.cpp hands the app's own colour to the design system, which derives every other from it.
# app_mark.cpp draws the gold star, which is the same on every record.
ALLOWED_FILES = {"look.cpp", "dye.cpp", "app_mark.cpp"}
# The one colour the design system has no token for: the dark scrim over a station's picture,
# the same in both themes because the picture under it is.
ALLOWED: set[tuple[str, str]] = set()

CHECKS = [
    (re.compile(r'"#[0-9A-Fa-f]{3,8}"|u"#[0-9A-Fa-f]{3,8}"'), "a hex colour"),
    (re.compile(r"\b0x[0-9A-Fa-f]{6}\b"), "a colour as a number"),
    (re.compile(r"\bQColor\s*[({]\s*\d"), "a colour from numbers"),
    (re.compile(r"\bQColor::fromRgb"), "a colour from numbers"),
    (re.compile(r"\bQt::(white|black|red|green|blue|gray|darkGray|lightGray|yellow|cyan|magenta)\b"),
     "a named colour"),
    (re.compile(r"\b(resize|setFixedSize|setMinimumSize|setMaximumSize|move)\(\s*\d"), "a size in px"),
    (re.compile(r"\bset(Point|Pixel)Size(F)?\(\s*\d"), "a font size by number"),
    (re.compile(r"\bQSize\(\s*\d+\s*,\s*\d"), "a size in px"),
    (re.compile(r"\bsetStyleSheet\("), "a style sheet of its own"),
    # A focus look follows the keyboard only: tk::ui::showsFocusRing(), not hasFocus().
    (re.compile(r"hasFocus\(\)\s*\?|State_HasFocus"), "a focus look shown on a click too"),
]


def main() -> int:
    root = pathlib.Path(sys.argv[1] if len(sys.argv) > 1 else "src/ui")
    faults = []
    files = sorted(p for p in root.rglob("*") if p.suffix in {".cpp", ".h"})
    for path in files:
        rel = path.relative_to(root).as_posix()
        if rel in ALLOWED_FILES:
            continue
        for number, line in enumerate(path.read_text(encoding="utf-8").splitlines(), 1):
            code = line.split("//", 1)[0]
            if (rel, line.strip()) in ALLOWED:
                continue
            for pattern, what in CHECKS:
                if pattern.search(code):
                    faults.append(f"{rel}:{number}: {what}: {line.strip()}")
    for fault in faults:
        print(fault)
    print(f"{len(files)} files checked, {len(faults)} faults")
    return 1 if faults else 0


if __name__ == "__main__":
    sys.exit(main())
