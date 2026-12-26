#!/usr/bin/env python3
"""Places the iCON P1-M's controls true to scale.

Only x/y/w/h, the name bands, sections and printed parts are written; channels,
faces, lamps, jobs and everything else in the layout file are kept.  Run from
the repo root:
    tools/gen-p1m-layout.py

Millimetres from the board's back left corner (x right, y towards you).  Taken
off a straight-down photo of the owner's board (2026-12-24); its perspective is
fitted to the outside size iCON publishes (405 x 204 mm) and to the strips being
evenly spaced, and every strip then lands within 0.25 mm.  Checked against what
the owner measured on it the same day: SEL 1 to SEL 6 180 mm (the photo said
181.4: everything is drawn at that scale, SCALE), REW to REC 80 mm (81.5), the
touch screen 70 mm (69), a strip key 10 mm, a DAW key 9.8 mm, the keys right of
the strips 12.99 mm, PLAY and REC 17.35 mm.
"""
import json

PATH = "resources/inputprofiles/layouts/iCON-P1-M.layout.json"
UNIT = 22.5                     # mm in one grid unit
WIDE, DEEP = 405.0, 204.0       # the published outside size
SCALE = 180 / 181.4             # the photo's positions to the measured ones, about the board's middle
PITCH = 36.28                   # one channel strip
KEYS_X, FADER_X = 31.6, 14.0    # strip 1's keys and its fader
FADER = (61.4, 161.4)           # the cap's 100 mm of travel (its centre, end to end)
FADER_W = 12.0
RIGHT = [306.3 + 16.56 * i for i in range(6)]       # the two rows of six keys


def rect(x, y, w, h):
    """A corner and a size in mm, as grid units."""
    return dict(x=round(x / UNIT, 5), y=round(y / UNIT, 5), w=round(w / UNIT, 5), h=round(h / UNIT, 5))


def around(cx, cy, w, h):
    """Centred on a place in the photo; the size is the real one."""
    cx, cy = WIDE / 2 + (cx - WIDE / 2) * SCALE, DEEP / 2 + (cy - DEEP / 2) * SCALE
    return rect(cx - w / 2, cy - h / 2, w, h)


def band(cx, top, w, bottom):
    r = around(cx, (top + bottom) / 2, w, bottom - top)
    return [r["x"], r["y"], r["w"], r["h"]]


with open(PATH) as f:
    d = json.load(f)
by = {c["ch"]: c for c in d["controls"]}
colours = {p["face"]: p["colour"] for p in d["printed"] if p["kind"] == "layer"}
done = set()


def key(ch, cx, cy, w, h, name=None, room=0.0, shape=None):
    """A key; its name is written under it, in the gap from `name` [0] to [1].
    A gap over the key is only used when the name doesn't fit on the key."""
    c = by[ch]
    c.update(around(cx, cy, w, h))
    c.pop("band", None)
    if name:
        c["band"] = band(cx, name[0], room, name[1])
    if shape:
        c["shape"] = shape
    done.add(ch)


printed, sections = [], []


def part(kind, face, cx, cy, w, h, local=False, shape=None, colour=None, room=0.0):
    """Something printed or built in, that sends nothing the app uses."""
    p = dict(kind=kind, face=face, **around(cx, cy, w, h))
    if room:        # its name is written under it
        p["band"] = band(cx, cy + h / 2, room, cy + h / 2 + 4.6)
    if shape:
        p["shape"] = shape
    if colour:
        p["colour"] = colour
    if local:
        p["local"] = True
    printed.append(p)


for i in range(8):
    x, fx = KEYS_X + PITCH * i, FADER_X + PITCH * i
    key(16 + i, 20.4 + PITCH * i, 22.5, 15, 15)
    for base, y in ((128, 103.9), (136, 117.9), (144, 131.9), (152, 146.0)):    # REC SOLO MUTE SEL
        key(base + i, x, y, 10, 10, (y + 5.05, y + 8.8), 22.8, "round" if base == 152 else None)
    fader = by[513 + 4096 * i]
    fader.update(around(fx, sum(FADER) / 2, FADER_W, FADER[1] - FADER[0]))
    fader["band"] = band(fx, 36.5, 27.4, 46.5)
    by[232 + i].update(around(fx, 50, 5, 5))
    done.update((513 + 4096 * i, 232 + i))
    part("meter", "", x + 0.4, 56.5, 6.4, 38.6)

# Right of the strips, top to bottom.
for i in range(3):
    part("key", "DAW %d" % (i + 1), 338.8 + 18.3 * i, 21.3, 9.8, 9.8, True, "round", room=18)
for i, face in enumerate(("Blue", "Green", "Orange", "U1", "U2")):              # Function Layer
    part("layer", face, 300.5, 29.3 + 14.6 * i, 9.8, 9.8, True, "round", colours[face], 13)
screen = ((190, 191, 192, 193), (182, 183, 184, 185), (186, 187, 188, 189), (None, 199, 200, 201))
for row, chans in enumerate(screen):
    for col, ch in enumerate(chans):
        x, y = 322.6 + 17.95 * col, 42.6 + 18.65 * row
        if ch is None:
            part("panel", "Green 13", x, y, 15.2, 16.4)
        else:
            key(ch, x, y, 15.2, 16.4)
for x, ch in zip(RIGHT, (176, 177, 174, 175, 178)):         # channel, bank, FLIP
    key(ch, x, 122.4, 12.99, 10.3)
part("key", "Lock", RIGHT[5], 122.4, 12.99, 10.3, True)
for x, face in zip(RIGHT, ("Off", "Read", "Trim", "Write", None, "Touch")):
    if face:
        part("key", face, x, 136.5, 12.99, 10.3)
key(206, RIGHT[4], 136.5, 12.99, 10.3)                         # LATCH
for ch, x, w, room in ((219, 304.8, 10.6, 13.3), (220, 318.4, 10.6, 13.3), (214, 332.0, 10.6, 13.3),
                       (221, 347.0, 12.99, 16), (222, 366.4, 17.35, 0), (223, 387.0, 17.35, 0)):
    key(ch, x, 150.7, w, 10.3, (141.75, 145.45) if room else None, room)        # REW FF LOOP STOP PLAY REC
part("key", "Master", 287.5, 172.6, 10, 10, True, room=22)
for face, x, y in (("Shuf", 300.0, 163.3), ("◀▶", 313.0, 166.8), ("Navi", 323.7, 164.2), ("▲▼", 303.6, 173.8),
                   ("Focus", 371.5, 164.3), ("◀▶", 382.7, 166.7), ("▲▼", 391.9, 173.7)):       # Move, Zoom
    part("key", face, x, y, 8.8, 8.8, False, "round", room=13 if face in ("Navi", "Focus") else 0)
key(60, 347.5, 174.5, 30, 30)

sections += [dict(label="Screen", **rect(311, 32.5, 77.5, 77)),
             dict(label="Transport", **rect(296.5, 113.5, 102.5, 44.3))]

missing = set(by) - done
assert not missing, missing
d["width"], d["height"], d["unitMm"] = WIDE / UNIT, round(DEEP / UNIT, 5), UNIT
d["faderCapMm"] = [13, 25]
d["printed"], d["sections"] = printed, sections
d["published"]["source"] = ("iCON Pro Audio P1-M manual P1M-PD3A102, p. 9 (top panel layout); product page. Positions "
                            "from a straight-down photo of the unit scaled by distances measured on it, 2026-12-24 (tools/gen-p1m-layout.py)")
d["published"]["counts"]["key"] = 61        # Move and Zoom are two keys each, not four

out = []
for k, v in d.items():
    if k in ("controls", "sections", "printed"):
        body = ",\n".join("    " + json.dumps(c, ensure_ascii=False) for c in v)
        out.append('  "%s": [\n%s\n  ]' % (k, body))
    else:
        out.append("  %s: %s" % (json.dumps(k), json.dumps(v, ensure_ascii=False)))
with open(PATH, "w") as f:
    f.write("{\n" + ",\n".join(out) + "\n}\n")
