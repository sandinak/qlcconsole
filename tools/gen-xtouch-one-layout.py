#!/usr/bin/env python3
"""Writes the Behringer X-Touch One's drawing, true to scale.

The whole layout file comes from here.  Run from the repo root:
    tools/gen-xtouch-one-layout.py

Positions are millimetres from the board's outside top left corner (x right,
y down), read off Behringer's own straight-down product picture scaled by the
published outside width, 196 mm.  Not yet checked with a rule on a real board.
"""
import json

PATH = "resources/inputprofiles/layouts/Behringer-X-Touch-One.layout.json"
UNIT = 19.0                     # mm in one grid unit (a 9 mm key over 0.45 units: its job is written on it)
WIDE, DEEP = 196.0, 233.0       # the published outside size
KEY = 9.0                       # a small square key
NAME = 6.0                      # the printed name under a key


def rect(cx, cy, w, h):
    """A centre and a size in mm, as grid units."""
    return dict(x=round((cx - w / 2) / UNIT, 4), y=round((cy - h / 2) / UNIT, 4),
                w=round(w / UNIT, 4), h=round(h / UNIT, 4))


controls, printed, sections = [], [], []


def key(ch, face, cx, cy, w=KEY, h=KEY, room=17.6, cap=None, legend=None, name=NAME):
    c = dict(ch=ch, **rect(cx, cy, w, h), kind="button", lamp="led", face=face)
    if legend:
        c["legend"] = legend
    b = rect(cx, cy + h / 2 + 0.6 + name / 2, room, name)
    c["band"] = [b["x"], b["y"], b["w"], b["h"]]
    if cap:
        c["cap"] = cap
    controls.append(c)


COLUMNS = (62.6, 81.0, 99.4, 117.9, 136.3, 154.7, 173.1)

# The left column: the turn knob, the little screen, the motor fader.
FX = 30.2
controls.append(dict(ch=16, also=[160], **rect(FX, 38.0, 25, 25), kind="encoder", shape="round", face="Knob"))
printed.append(dict(kind="panel", face="", **rect(FX, 62.0, 20, 15)))
controls.append(dict(ch=232, **rect(FX, 89.0, 5, 5), kind="button", shape="round", sensor=True, face="Fader touch"))
controls.append(dict(ch=513, **rect(FX, 151.0, 14, 110), kind="fader", touch=232, face="Fader",
                     band=[round((FX - 14) / UNIT, 4), round(74 / UNIT, 4), round(28 / UNIT, 4), round(9 / UNIT, 4)]))
printed.append(dict(kind="meter", face="", **rect(46.8, 128.0, 3.5, 44)))

# The amber display: two digits, then ten.
printed.append(dict(kind="panel", face="", **rect(68.7, 36.7, 19, 11)))
printed.append(dict(kind="panel", face="", **rect(133.1, 36.7, 86, 11)))

# MASTER changes what the board's one strip shows; what it sends is not published.
for x, ch, face in zip(COLUMNS[1:], (181, None, 152, 144, 136, 128),
                       ("BPM", "MASTER", "SELECT", "MUTE", "SOLO", "REC")):
    if ch is None:
        printed.append(dict(kind="key", face=face, local=True, **rect(x, 62.1, KEY, KEY)))
    else:
        key(ch, face, x, 62.1)
for i, x in enumerate(COLUMNS[1:]):
    key(182 + i, "F%d" % (i + 1), x, 85.0)
for i, (x, face) in enumerate(zip(COLUMNS, ("MARKER", "NUDGE", "CYCLE", "DROP", "REPLACE", "CLICK", "SOLO"))):
    key(212 + i, face, x, 108.1)
for x, ch, face, sign in ((67.0, 219, "\u25c0\u25c0", "\u25c0\u25c0"), (92.4, 220, "\u25b6\u25b6", "\u25b6\u25b6"),
                          (117.8, 221, "STOP", "\u25a0"), (143.2, 222, "PLAY", "\u25b6"), (168.5, 223, "REC", "\u25cf")):
    key(ch, face, x, 128.3, 20, 12, room=24, legend=sign)
for y, left, right, what in ((147.3, 174, 175, "BANK"), (162.9, 176, 177, "CH")):
    key(left, "\u25c0 " + what, 68.7, y, 9, 9, cap="left", room=15, name=5.5)
    key(right, what + " \u25b6", 87.2, y, 9, 9, cap="right", room=15, name=5.5)
for ch, face, x, y, cap in ((224, "\u25b2", 77.9, 180.8, "up"), (226, "\u25c0", 63.6, 195.0, "left"),
                            (228, "ZOOM", 77.9, 195.0, None), (227, "\u25b6", 92.4, 195.0, "right"),
                            (225, "\u25bc", 77.9, 209.2, "down")):
    c = dict(ch=ch, **rect(x, y, 10, 9.5), kind="button", lamp="led", face=face)
    if cap:
        c["cap"] = cap
    controls.append(c)
key(229, "SCRUB", 172.9, 146.4, name=3.9)
controls.append(dict(ch=60, **rect(138.0, 185.0, 59, 59), kind="encoder", shape="round", face="Jog"))


def section(label, left, top, right, bottom):
    sections.append(dict(label=label, x=round(left / UNIT, 4), y=round(top / UNIT, 4),
                         w=round((right - left) / UNIT, 4), h=round((bottom - top) / UNIT, 4)))


section("", 13, 18, 52, 212)                    # the knob, screen and fader
section("", 54, 24, 182, 49)                    # the display
section("", 54, 140, 100, 175)                  # FADER BANK and CHANNEL

# The board's one strip stands for any of a Mackie desk's eight, and its master.
folds = [dict(ch=513, others=[513 + 4096 * i for i in range(1, 9)]),
         dict(ch=232, others=list(range(233, 241))),
         dict(ch=16, others=list(range(17, 24)))]
folds += [dict(ch=first, others=list(range(first + 1, first + 8))) for first in (128, 136, 144, 160)]
folds.append(dict(ch=152, others=list(range(153, 160)), lamp="first"))

d = dict(
    format=1,
    profile="Behringer X-Touch One",
    lampLevels={"led": {"live": 127, "engaged": 1, "on": 127, "dims": False, "engagedBlinks": True}},
    name="Behringer X-Touch One",
    short="X-Touch One",
    ratings=dict(order=10, cells={
        "go": [5, "big lit Play/Rew, the next cue on its screen"],
        "stop": [4, "STOP + \u25b6\u25b6 together; STOP alone only releases the cue lists"],
        "gm": [5, "3.9 in (100 mm) motor fader, touch"],
        "groups": [0, "one fader, the Grand Master's"],
        "cues": [4, "the next cue's number and name, F-keys for songs and the sub-cue GO"],
        "timeline": [0, "none"],
        "build": [0, "it stores nothing: a run desk"]}),
    setupNote="The X-Touch One must be in its MC Std mode, which is how it leaves the factory. If its keys do "
              "nothing here, hold its STOP key and press the knob, turn the knob to MC Std, and press the knob until "
              "the screen is back. Its fader is the Grand Master with its motor and touch sensor, whichever "
              "channel the board is on: BANK, CHANNEL, MASTER and SELECT change nothing here. The little screen "
              "shows the next cue, the amber one the cue playing. STOP alone stops the running cue lists; STOP and "
              "\u25b6\u25b6 together stop everything, and one press of PLAY then lets go of the stop and plays the cue on the screen.",
    guardWords={"stop": "STOP + \u25b6\u25b6"},
    stopChord=[221, 220],
    width=WIDE / UNIT,
    height=DEEP / UNIT,
    unitMm=UNIT,
    faderCapMm=[12.5, 24.5],
    gmTouch=232,
    pages=[],
    timecodeDisplay="mcu",
    cueDisplay=dict(kind="mcu", colour="xtouch", redrawKeys=[174, 175, 176, 177, 152]),
    folds=folds,
    wrongMode=dict(channels=[70, 80, 88],
                   say="It is in its MIDI mode, not MC Std, so its keys do nothing here. Hold STOP and press the "
                       "knob, turn the knob to MC Std, and press the knob until the screen is back."),
    published=dict(
        source="Behringer X-TOUCH ONE product page and quick start guide (65 x 196 x 233 mm, H x W x D, 1.5 kg; one "
               "touch-sensitive 100 mm motor fader, 34 lit keys, one push encoder with an LED ring, a jog wheel, one "
               "LCD scribble strip). Positions from Behringer's straight-down product picture scaled by that width "
               "(tools/gen-xtouch-one-layout.py), not yet measured on a unit",
        widthMm=196, heightMm=233, counts=dict(fader=1, encoder=2, key=34, meter=1, panel=3)),
    sections=sections,
    printed=printed,
    controls=controls,
)

out = []
for k, v in d.items():
    if k in ("controls", "sections", "printed", "folds"):
        body = ",\n".join("    " + json.dumps(c, ensure_ascii=False) for c in v)
        out.append('  "%s": [\n%s\n  ]' % (k, body))
    else:
        out.append("  %s: %s" % (json.dumps(k), json.dumps(v, ensure_ascii=False)))
with open(PATH, "w") as f:
    f.write("{\n" + ",\n".join(out) + "\n}\n")
