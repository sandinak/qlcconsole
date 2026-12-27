#!/usr/bin/env python3
"""Write ui/test/statecolours/stylesheet-colours-baseline.txt: per file of
ui/src, how many string literals set a colour property to a hex or gray/grey
(what statecolours_test::noNewHexColourInAStylesheet counts). Run it only
to LOWER the baseline after migrating colours to StateColours / the palette;
the test fails when a file goes above it. docs/dev/STATE_COLOURS.md."""
import os
import re
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
LIT = re.compile(r'"((?:[^"\\]|\\.)*)"')
COL = re.compile(r'(color|background|border)[^;"]*:\s*[^;"]*(#[0-9a-fA-F]{3,8}\b|\bgr[ae]y\b)')
SKIP = {"ui/src/statecolours.cpp", "ui/src/statecolours.h"}


def count(path):
    n = 0
    with open(path, encoding="utf-8", errors="replace") as f:
        for line in f:
            if "colour-ok:" in line:
                continue
            n += sum(1 for m in LIT.finditer(line) if COL.search(m.group(1)))
    return n


def main():
    rows = []
    for d, _, files in os.walk(os.path.join(ROOT, "ui", "src")):
        for name in files:
            if not name.endswith((".cpp", ".h")):
                continue
            rel = os.path.relpath(os.path.join(d, name), ROOT).replace(os.sep, "/")
            if rel in SKIP:
                continue
            n = count(os.path.join(d, name))
            if n:
                rows.append((rel, n))
    rows.sort()
    out = os.path.join(ROOT, "ui", "test", "statecolours", "stylesheet-colours-baseline.txt")
    with open(out, "w", encoding="utf-8") as f:
        f.write("# Stylesheet colours still written as hex/gray per file (statecolours_test).\n")
        f.write("# Only ever lower these: tools/statecolours-baseline.py. docs/dev/STATE_COLOURS.md\n")
        for rel, n in rows:
            f.write(f"{rel} {n}\n")
    print(f"{sum(n for _, n in rows)} colours in {len(rows)} files -> {os.path.relpath(out, ROOT)}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
