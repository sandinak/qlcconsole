#!/usr/bin/env python3
"""Places the PMJ Blackout X1's controls true to scale.

Only x/y/w/h, the name bands, sections and sizes are written; channels, faces,
lamps, jobs and everything else in the layout file are kept.  Run from the
repo root:
    tools/gen-pmj-layout.py

The input profile, and the shows saved with it, call it PMJ Black 1.  Millimetres from
the control plate's back left corner (x right, y towards you), read off the
maker's front picture (pmjcontroller.es, 2026-12-25).  Its perspective is
fitted to the keys standing on the 19.05 mm Cherry MX pitch (measured on the
board 2026-11-29): every block of keys then lands within about 1 mm.  The four
knobs stand up from the plate, so how far back they sit is good to 3 mm only.
The plate comes out 263 x 251 mm.  The maker's 279 x 302 mm is the whole case,
with its sides and its sloped front.
"""
import json

PATH = "resources/inputprofiles/layouts/PMJ-Black-1.layout.json"
UNIT = 19.05                    # mm in one grid unit: the key pitch
WIDE, DEEP = 262.8, 250.8       # the control plate
CASE = (279, 302)               # what the maker publishes
CAP = 18.5                      # a keycap
STRIP_X = 76.8                  # strip 1; the others a key pitch apart
FADER = (125.7, 185.7)          # the cap's 60 mm of travel (its centre, end to end)
FADER_CAP = (11, 20)


def rect(cx, cy, w, h):
    """Centred, in mm, as grid units."""
    return dict(x=round((cx - w / 2) / UNIT, 5), y=round((cy - h / 2) / UNIT, 5),
                w=round(w / UNIT, 5), h=round(h / UNIT, 5))


def edges(left, top, right, bottom):
    return rect((left + right) / 2, (top + bottom) / 2, right - left, bottom - top)


with open(PATH) as f:
    d = json.load(f)
by = {c["ch"]: c for c in d["controls"]}
done = set()


def put(ch, cx, cy, w=CAP, h=CAP):
    by[ch].update(rect(cx, cy, w, h))
    done.add(ch)


def fader(ch, cx, room):
    put(ch, cx, sum(FADER) / 2, FADER_CAP[0], FADER[1] - FADER[0])
    b = rect(cx, 112.8, room, 5.4)      # its name: between the Load keys and the cap at the top
    by[ch]["band"] = [b["x"], b["y"], b["w"], b["h"]]


for i in range(10):
    x = STRIP_X + UNIT * i
    put(32934 + i, x, 81.4)             # its number
    put(32921 + i, x, 100.4)            # Load
    put(32908 + i, x, 210.4)            # Up
    put(32897 + i, x, 229.4)            # Down
    fader(32769 + i, x, CAP)
for i in range(4):
    put(32779 + i, 92.9 + 46.6 * i, 52, 36, 36)
grid = ((32947, 32948, 32949), (32944, 32945, 32946), (32931, 32932, 32933), (32918, 32919, 32920))
for row, chans in enumerate(grid):
    for col, ch in enumerate(chans):
        put(ch, 14.4 + UNIT * col, (43.3, 62.35, 81.4, 100.4)[row])
put(32907, 34.2, 210.4)                 # Back
put(32896, 34.2, 229.4)                 # Go
fader(32768, 33.8, 30)                  # Master

missing = set(by) - done
assert not missing, missing
d["width"], d["height"] = round(WIDE / UNIT, 5), round(DEEP / UNIT, 5)
d["unitMm"], d["faderCapMm"] = UNIT, list(FADER_CAP)
# The openings the keys stand in.
d["sections"] = [dict(label="", **r) for r in (edges(4.4, 33.3, 62.6, 110), edges(66.8, 71.4, 258.2, 110),
                                               edges(66.8, 200.4, 258.2, 239.4), edges(24.2, 200.4, 44.2, 239.4))]
d["published"].update(
    source=("PMJ Blackout X1 product page, pmjcontroller.es/producto/blackout-x1 (case size, 11 faders, 4 encoders, 54 keys). "
            "Positions from the maker's front picture at the measured 19.05 mm key pitch (tools/gen-pmj-layout.py)"),
    widthMm=CASE[0], heightMm=CASE[1], drawnMm=[WIDE, DEEP])

out = []
for k, v in d.items():
    if k in ("controls", "sections"):
        body = ",\n".join("    " + json.dumps(c, ensure_ascii=False) for c in v)
        out.append('  "%s": [\n%s\n  ]' % (k, body))
    elif k == "ratings":
        cells = ",\n".join("    %s: %s" % (json.dumps(n), json.dumps(c, ensure_ascii=False)) for n, c in v["cells"].items())
        out.append('  "ratings": {"order": %d, "cells": {\n%s\n  }}' % (v["order"], cells))
    else:
        out.append("  %s: %s" % (json.dumps(k), json.dumps(v, ensure_ascii=False)))
with open(PATH, "w") as f:
    f.write("{\n" + ",\n".join(out) + "\n}\n")
