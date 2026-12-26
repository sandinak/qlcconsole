#!/usr/bin/env python3
"""Places the Behringer X-Touch's controls true to scale.

Only x/y/w/h, the name bands, sections and printed parts are written; channels,
faces, lamps, jobs and everything else in the layout file are kept.  Run from
the repo root:
    tools/gen-xtouch-layout.py

Millimetres, from the centre of strip 1's SELECT key (x right, y down).  Taken
off a straight-down photo of the owner's board, scaled by what they measured on
it (2026-12-19 and 2026-12-23): F1 to F8, MIDI to USER, SHIFT to UNDO and
MARKER to SOLO 110 mm each, TRACK to INST 80 mm, SELECT 1 to SELECT 7 183 mm, a
small key 9 mm.  The photo and those agree within 0.4 mm (TRACK to INST: 2 mm).
"""
import json

PATH = "resources/inputprofiles/layouts/Behringer-X-Touch.layout.json"
UNIT = 20.0                     # mm in one grid unit
LEFT, TOP = 47.1, 129.5         # SELECT 1 from the board's outside edges
WIDE, DEEP = 452.0, 301.0       # the published outside size
PITCH = 30.5                    # one channel strip
FADER = (34.0, 134.0)           # the cap's 100 mm of travel (its centre, end to end)
FADER_W, SCREW_Y = 14.0, 24.5
MAIN_X = 238.6


def rect(x, y, w, h):
    """A corner and a size in mm, as grid units."""
    return dict(x=round((x + LEFT) / UNIT, 5), y=round((y + TOP) / UNIT, 5),
                w=round(w / UNIT, 5), h=round(h / UNIT, 5))


def around(cx, cy, w, h):
    return rect(cx - w / 2, cy - h / 2, w, h)


def band(cx, top, w, bottom):
    r = rect(cx - w / 2, top, w, bottom - top)
    return [r["x"], r["y"], r["w"], r["h"]]


with open(PATH) as f:
    d = json.load(f)
by = {c["ch"]: c for c in d["controls"]}
done = set()


def key(ch, cx, cy, w=9.0, h=9.0, name=None, room=18.0, cap=None):
    """A key; its name is printed under it, in the gap from `name` [0] to [1]."""
    c = by[ch]
    c.update(around(cx, cy, w, h))
    c.pop("band", None)
    if name:
        c["band"] = band(cx, name[0], room, name[1])
    if cap:
        c["cap"] = cap
    done.add(ch)


def fader(ch, touch, cx):
    c = by[ch]
    c.update(rect(cx - FADER_W / 2, FADER[0], FADER_W, FADER[1] - FADER[0]))
    c["band"] = band(cx, 11.5, 27.5, 21.0)
    by[touch].update(around(cx, SCREW_Y, 5, 5))
    done.update((ch, touch))


printed, sections = [], []
for i in range(8):
    x = PITCH * i
    by[16 + i].update(around(x - 5.5, -87.5, 25, 25))
    done.add(16 + i)
    key(128 + i, x, -41.4, 10, 7.5, (-37.4, -32.2), 22)
    key(136 + i, x, -27.5, 10, 9, (-22.8, -18.4), 22)
    key(144 + i, x, -13.7, 10, 9, (-9.0, -4.7), 22)
    key(152 + i, x, 0.0, 11, 9, (4.7, 10.7), 24)
    fader(513 + 4096 * i, 232 + i, x - 5.7)
    printed.append(dict(kind="panel", face="", **around(x - 5.3, -62.4, 20, 15)))
    printed.append(dict(kind="meter", face="", segments=8, **rect(x - 15.6, -45.5, 3.5, 50)))
    sections.append(dict(label=str(i + 1), **rect(x - 20.0, -107, 29.9, 264)))

# Right of the strips, top to bottom.
for i, ch in enumerate((168, 170, 172, 169, 171, 173)):     # TRACK PAN EQ SEND PLUG-IN INST
    key(ch, 238.9 + 16.0 * i, -91.0, name=(-86.2, -77.0), room=15.6)
key(180, 238.9, -62.8, name=(-58.0, -50.5), room=15.6)      # NAME/VALUE
key(181, 374.0, -62.8, name=(-58.0, -50.5), room=15.6)      # SMPTE/BEATS
printed.append(dict(kind="panel", face="", **rect(249, -68, 16, 11)))
printed.append(dict(kind="panel", face="", **rect(279, -68, 84, 11)))
key(179, 238.6, -39.0, 11, 9, (-34.2, -22.0), 22)           # GLOBAL VIEW
for i in range(8):
    key(190 + i, 264.0 + 110 / 7 * i, -39.0, name=(-34.2, -21.0), room=15.5)            # MIDI to USER
    key(182 + i, 264.0 + 110 / 7 * i, -14.6, 9, 7.2, name=(-10.7, 1.5), room=15.5)      # F1 to F8
key(178, MAIN_X, 0.3, 10, 9, (5.0, 10.7), 24)               # FLIP
fader(33281, 240, MAIN_X)
for y, name, row in ((7.0, (11.7, 17.4), (198, 199, 202, 203, 204, 208, 209)),      # SHIFT to UNDO
                     (22.2, (26.9, 33.4), (200, 201, 205, 206, 207, 210, 211)),     # CONTROL to ENTER
                     (44.9, (49.6, 58.8), (212, 213, 214, 215, 216, 217, 218))):    # MARKER to SOLO
    for i, ch in enumerate(row):
        key(ch, 263.8 + 110 / 6 * i, y, name=name, room=18.0)
for i in range(5):
    key(219 + i, 269.0 + 25.15 * i, 65.4, 21, 12)           # REW FF STOP PLAY REC
for y, left, right in ((84.7, 174, 175), (100.6, 176, 177)):                        # FADER BANK, CHANNEL
    key(left, 269.2, y, 10, 9.5, (y + 5.0, y + 10.6), 18, "left")
    key(right, 287.8, y, 10, 9.5, (y + 5.0, y + 10.6), 18, "right")
for ch, x, y, cap in ((224, 278.6, 118.0, "up"), (226, 264.2, 132.7, "left"), (228, 278.6, 132.7, None),
                      (227, 293.0, 132.7, "right"), (225, 278.6, 147.4, "down")):
    key(ch, x, y, 10, 9.5, (y + 4.9, y + 9.8), 14.2, cap)
by[60].update(around(344.5, 124.5, 58, 58))
done.add(60)
key(229, 373.4, 84.0, name=(88.7, 94.8), room=18.0)         # SCRUB

sections += [dict(label="Encoder assign", **rect(224, -102, 109, 27)),
             dict(label="Display", **rect(224, -73, 158.5, 23.5)),
             dict(label="Global view", **rect(224, -47.5, 158.5, 28)),
             dict(label="Main", **rect(224, -16, 29.2, 173)),
             dict(label="Transport", **rect(255, 36.2, 128, 37)),
             dict(label="Fader bank", **rect(255, 77, 47, 35))]

missing = set(by) - done
assert not missing, missing
d["width"], d["height"], d["unitMm"] = WIDE / UNIT, DEEP / UNIT, UNIT
d["faderCapMm"] = [14, 24]
d["printed"], d["sections"] = printed, sections
d["published"]["source"] = ("Behringer X-TOUCH specifications (retailer data sheets: 100 x 452 x 301 mm, H x W x D, "
                            "4.3 kg; 9 touch-sensitive 100 mm motor faders, 8 rotary encoders with LED rings, 8 LCD "
                            "scribble strips). Positions from a straight-down photo of the unit scaled by distances "
                            "measured on it 2026-12-19 and 2026-12-23 (tools/gen-xtouch-layout.py)")
d["published"]["counts"]["meter"] = 8

out = []
for k, v in d.items():
    if k in ("controls", "sections", "printed"):
        body = ",\n".join("    " + json.dumps(c, ensure_ascii=False) for c in v)
        out.append('  "%s": [\n%s\n  ]' % (k, body))
    else:
        out.append("  %s: %s" % (json.dumps(k), json.dumps(v, ensure_ascii=False)))
with open(PATH, "w") as f:
    f.write("{\n" + ",\n".join(out) + "\n}\n")
