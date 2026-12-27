#!/usr/bin/env python3
"""Writes the KORG nanoKONTROL2's layout, true to scale.

Run from the repo root:
    tools/gen-nanokontrol2-layout.py

Read off KORG's own straight-down product photo, in its pixels (1300 x 1000,
the board from X0, Y0 to X1, Y1), and scaled by the outside size KORG
publishes (325 x 83 mm).  The photo's shape is within 1% of the published
one, so allow 2 mm over S 1 to S 8 (193.5 mm here).  To correct it with a
rule, set S1_TO_S8 to the measured distance: every place across follows it,
and the strips' pitchMm in layouts/keys.json is S1_TO_S8 / 7.
"""
import json

PATH = "resources/inputprofiles/layouts/KORG-nanoKONTROL2.layout.json"
UNIT = 18.0                     # mm in one grid unit
WIDE, DEEP = 325.0, 83.0        # the published outside size
X0, X1, Y0, Y1 = 78, 1217, 370, 658
S1_TO_S8 = None                 # mm, measured with a rule; None: the photo's

COLUMN = 96.86                  # one channel to the next, photo pixels
KEY_X, SLIDER_X, KNOB_X = 432.5, 478.5, 480.0
S_Y, M_Y, R_Y = 497.5, 550.0, 603.0
TRANSPORT_X = [141.0, 196.0, 251.0, 306.0, 360.5]

ACROSS = WIDE / (X1 - X0) if S1_TO_S8 is None else S1_TO_S8 / 7 / COLUMN
ALONG = DEEP / (Y1 - Y0)
MID = (X0 + X1) / 2


def rect(px, py, w, h):
    """Centred on a place in the photo; the size is in mm."""
    x, y = WIDE / 2 + (px - MID) * ACROSS, (py - Y0) * ALONG
    return [round(v / UNIT, 5) for v in (x - w / 2, y - h / 2, w, h)]


controls = []


def add(ch, kind, face, place, **more):
    x, y, w, h = place
    controls.append(dict(ch=ch, x=x, y=y, w=w, h=h, kind=kind, face=face, **more))


for i in range(8):
    dx, n = COLUMN * i, i + 1
    add(16 + i, "knob", "Knob %d" % n, rect(KNOB_X + dx, 421, 14, 14), shape="round")
    add(i, "fader", "Slider %d" % n, rect(SLIDER_X + dx, (S_Y + R_Y) / 2, 8.4, (R_Y - S_Y) * ALONG),
        legend=str(n), band=rect(SLIDER_X + dx, 465, 22, 7))
    for base, name, y in ((32, "S", S_Y), (48, "M", M_Y), (64, "R", R_Y)):
        add(base + i, "button", "%s %d" % (name, n), rect(KEY_X + dx, y, 8.8, 8.8), legend=name,
            band=rect(KEY_X + dx, y + 26.3, 14, 4.4))
for ch, face, legend, x, y in ((58, "TRACK ◀", "◀", 0, 505), (59, "TRACK ▶", "▶", 1, 505), (46, "CYCLE", None, 0, 549),
                               (60, "MARKER SET", "SET", 2, 549), (61, "MARKER ◀", "◀", 3, 549),
                               (62, "MARKER ▶", "▶", 4, 549)):
    add(ch, "button", face, rect(TRANSPORT_X[x], y, 10.8, 5.2), **({"legend": legend} if legend else {}))
for ch, face, legend, x in ((43, "REW", "◀◀", 0), (44, "FF", "▶▶", 1), (42, "STOP", "■", 2), (41, "PLAY", "▶", 3),
                            (45, "REC", "●", 4)):
    add(ch, "button", face, rect(TRANSPORT_X[x], R_Y, 10.8, 10.8), legend=legend)

d = {
    "format": 1,
    "profile": "KORG nanoKONTROL2",
    "name": "KORG nanoKONTROL2",
    "short": "nanoKONTROL2",
    "ratings": {"order": 12, "cells": {
        "go": [3, "small Play/Rew"],
        "stop": [1, "none of its own: learn one in All Surfaces, its Stop key sits next to Play"],
        "gm": [3, "slider 8, short throw"],
        "groups": [3, "8 sliders, short throw"],
        "cues": [2, "small S, M and R keys"],
        "timeline": [1, "transport keys, no scrub"],
        "build": [3, "8 knobs, no ring lights"]}},
    "width": round(WIDE / UNIT, 5),
    "height": round(DEEP / UNIT, 5),
    "pages": [],
    "published": {
        "source": "KORG's nanoKONTROL2 page and parameter guide: 325 x 83 mm, 8 sliders, 8 knobs, 24 channel keys, "
                  "11 transport keys. Positions from KORG's straight-down product photo at that size "
                  "(tools/gen-nanokontrol2-layout.py), not measured on a board",
        "widthMm": WIDE, "heightMm": DEEP, "counts": {"fader": 8, "encoder": 8, "key": 35}},
    "sections": [],
    "controls": controls,
    "unitMm": UNIT,
    "faderCapMm": [8.4, 22],
}
out = []
for k, v in d.items():
    if k == "controls":
        out.append('  "controls": [\n%s\n  ]' % ",\n".join("    " + json.dumps(c, ensure_ascii=False) for c in v))
    else:
        out.append("  %s: %s" % (json.dumps(k), json.dumps(v, ensure_ascii=False)))
with open(PATH, "w", encoding="utf-8") as f:
    f.write("{\n" + ",\n".join(out) + "\n}\n")
print("S 1 to S 8 %.1f mm, %.2f a channel; transport %.2f a key" % (7 * COLUMN * ACROSS, COLUMN * ACROSS, 54.9 * ACROSS))
