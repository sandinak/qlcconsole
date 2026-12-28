#!/usr/bin/env python3
"""The Stage networks page's drawings (tools/site/pages/stage-networks.md).

    python3 tools/site/netdiagrams.py [--svg DIR]

Writes tools/site/assets/stage-*.png (1520 px wide, dark, like the first
rig's wiring). A line's look says what it carries, never its colour alone:
DMX is thick amber, dashed where it goes by radio, network cable is blue,
USB is thin grey, Wi-Fi is dashed green, and each is named beside it. The smallest words are 23 of
the picture's 760 units, so they still read on a phone. --svg also keeps
the SVGs. Needs rsvg-convert, or node with Playwright's Chromium.
"""
import argparse
import os
import shutil
import subprocess
import tempfile
from html import escape

HERE = os.path.dirname(os.path.abspath(__file__))
OUT = os.path.join(HERE, "assets")
W = 760
BG, BOX, EDGE, INK, SOFT = "#16181c", "#262a31", "#5a606b", "#f1efe9", "#c3c6cc"
DMX, NET, USB, WIFI = "#ff9f2e", "#6fb1ff", "#b4b7bd", "#5fd39a"
KIND = {"dmx": (DMX, 6, ""), "radio": (DMX, 4, "10 8"), "net": (NET, 4, ""), "usb": (USB, 4, ""),
        "wifi": (WIFI, 4, "10 8")}
RED, BLUE = "#ff5a4f", "#4d8dff"     # two of a wireless DMX unit's seven colours


class Drawing:
    def __init__(self, h):
        self.h, self.lines, self.top = h, [], []

    def box(self, x, y, w, h, title, sub="", edge=EDGE, dash=""):
        """A thing: its name, and under it its address or its place."""
        self.top.append(f'<rect x="{x}" y="{y}" width="{w}" height="{h}" rx="10" fill="{BOX}" stroke="{edge}" '
                        f'stroke-width="2"{f" stroke-dasharray={chr(34)}{dash}{chr(34)}" if dash else ""}/>')
        rows = [(t, 25, 700, INK) for t in title.split("\n")]
        rows += [(t, 23, 400, SOFT) for t in sub.split("\n") if t]
        y0 = y + h / 2 - (len(rows) - 1) * 15 + 8.5
        for n, (t, size, weight, col) in enumerate(rows):
            self.text(x + w / 2, y0 + n * 30, t, size, weight, col)

    def text(self, x, y, t, size=23, weight=400, col=SOFT, anchor="middle"):
        self.top.append(f'<text x="{x}" y="{y}" font-size="{size}" font-weight="{weight}" fill="{col}" '
                        f'text-anchor="{anchor}">{escape(t)}</text>')

    def line(self, kind, *pts):
        col, width, dash = KIND[kind]
        self.lines.append(f'<polyline points="{" ".join(f"{x},{y}" for x, y in pts)}" fill="none" stroke="{col}" '
                          f'stroke-width="{width}" stroke-linejoin="round"{f" stroke-dasharray={chr(34)}{dash}{chr(34)}" if dash else ""}/>')

    def end(self, x, y):
        """A terminator: the plug on the last light of a line."""
        self.top.append(f'<rect x="{x}" y="{y - 17}" width="34" height="34" rx="6" fill="{DMX}"/>')
        self.text(x + 17, y + 9, "T", 25, 700, "#1b1206")

    def svg(self):
        return (f'<svg xmlns="http://www.w3.org/2000/svg" width="{W}" height="{self.h}" viewBox="0 0 {W} {self.h}" '
                f'font-family="Inter, Manrope, sans-serif"><rect width="{W}" height="{self.h}" fill="{BG}"/>'
                + "".join(self.lines) + "".join(self.top) + "</svg>")


def small():
    d = Drawing(480)
    d.box(20, 24, 180, 80, "Computer")
    d.box(330, 24, 220, 80, "USB DMX\ninterface")
    d.line("usb", (200, 64), (330, 64))
    d.text(265, 50, "USB")
    d.line("dmx", (440, 104), (440, 156), (95, 156), (95, 200))
    d.text(465, 163, "DMX cable", anchor="start")
    d.box(20, 200, 150, 200, "Splitter", "add it to\ngrow")
    for y, place in ((246, "Front"), (354, "Back")):
        d.line("dmx", (170, y), (690, y))
        for n in range(3):
            d.box(225 + n * 155, y - 36, 120, 72, f"{place} {n + 1}")
        d.end(680, y)
    d.text(W / 2, 452, "T: a terminator, on the last light of every line")
    return d


def fan(d, n, x, y):
    """The nth of three cables from the switch on top (x 400-620) to a box at x, y."""
    sx, bend = 470 + n * 40, (142, 174, 142)[n]
    d.line("net", (sx, 114), (sx, bend), (x, bend), (x, y))


def medium():
    d = Drawing(560)
    d.box(20, 24, 220, 90, "Computer", "172.18.2.10")
    d.box(400, 24, 220, 90, "Switch", "by the console")
    d.line("net", (240, 69), (400, 69))
    d.text(320, 55, "network")
    for n, (place, ip) in enumerate((("Front truss", "21"), ("Stage left", "22"), ("Stage right", "23"))):
        x = 20 + n * 250
        fan(d, n, x + 110, 206)
        d.box(x, 206, 220, 116, "Node", f"{place}\n172.18.2.{ip}")
        for m in range(2):
            cx = x + 52 + m * 116
            d.line("dmx", (cx, 322), (cx, 400))
            d.box(cx - 50, 392, 100, 72, "Lights")
    d.text(W / 2, 522, "Blue: network cable.  Amber: a DMX line from each port")
    return d


def large():
    d = Drawing(626)
    d.box(20, 24, 220, 90, "Computer", "172.18.2.10")
    d.box(400, 24, 220, 90, "Main switch", "by the console")
    d.line("net", (240, 69), (400, 69))
    places = (("Truss", (("4-port node", "21"), ("4-port node", "22"))),
              ("Stage left", (("4-port node", "31"), ("Pixel tubes", "32"))),
              ("Stage right", (("4-port node", "41"), ("Pixel tubes", "42"))))
    for n, (place, gear) in enumerate(places):
        x = 20 + n * 250
        fan(d, n, x + 110, 206)
        d.box(x, 206, 220, 90, "Switch", place, NET)
        for m, (what, ip) in enumerate(gear):
            y = 330 + m * 120
            # a cable each: two on one line would read as a chain
            d.line("net", (x + 20 - m * 12, 296), (x + 20 - m * 12, y + 45), (x + 38, y + 45))
            d.box(x + 38, y, 182, 90, what, f"172.18.2.{ip}")
    d.text(W / 2, 594, "Every place's switch runs straight back to the main one")
    return d


def wireless():
    d = Drawing(626)
    d.text(250, 40, "Your show", 25, 700, INK)
    d.text(640, 40, "Another group", 25, 700, INK)
    d.top.append(f'<line x1="520" y1="24" x2="520" y2="520" stroke="{EDGE}" stroke-width="2" stroke-dasharray="6 6"/>')

    def unit(x, y, w, what, name, col):
        """A transmitter or a receiver, wearing its colour: a lamp and the word."""
        d.box(x, y, w, 90, what, " ", col)
        cx = x + w / 2
        d.top.append(f'<circle cx="{cx - 34}" cy="{y + 60}" r="10" fill="{col}"/>')
        d.text(cx - 16, y + 68, name, anchor="start")

    d.box(20, 60, 190, 90, "Interface\nor node")
    d.line("dmx", (210, 105), (290, 105))
    unit(290, 60, 190, "Transmitter", "red", RED)
    d.line("radio", (385, 150), (385, 250))
    d.line("radio", (385, 200), (115, 200), (115, 250))
    for x, where in ((20, "Lights on\na rolling set"), (290, "Lights no\ncable reaches")):
        unit(x, 250, 190, "Receiver", "red", RED)
        d.line("dmx", (x + 95, 340), (x + 95, 420))
        d.box(x, 420, 190, 90, where)
    unit(550, 60, 180, "Transmitter", "blue", BLUE)
    d.line("radio", (640, 150), (640, 250))
    unit(550, 250, 180, "Receiver", "blue", BLUE)
    d.line("dmx", (640, 340), (640, 420))
    d.box(550, 420, 180, 90, "Their lights")
    d.text(W / 2, 560, "Solid amber: DMX cable.  Dashed amber: DMX by radio")
    d.text(W / 2, 596, "One colour for each group")
    return d


def wifi():
    d = Drawing(700)
    d.box(255, 24, 250, 90, "Computer", "two networks")
    # the rig, on cable
    d.line("net", (255, 69), (130, 69), (130, 170))
    d.text(190, 55, "cable")
    d.box(20, 170, 340, 90, "Rig switch", "172.18.2.x", NET)
    d.line("net", (95, 260), (95, 320))
    d.box(20, 320, 150, 90, "Nodes", "the lights")
    d.line("net", (275, 260), (275, 320))
    d.box(190, 320, 170, 90, "Rig Wi-Fi", "yours alone", WIFI)
    d.line("wifi", (275, 410), (275, 470))
    d.box(190, 470, 170, 90, "Tablet and\nWLED props")
    # the crew, on their own
    d.line("net", (505, 69), (630, 69), (630, 170))
    d.text(570, 55, "cable")
    d.box(400, 170, 340, 90, "Crew Wi-Fi", "10.20.0.x", WIFI)
    d.line("wifi", (482, 260), (482, 320))
    d.box(400, 320, 160, 90, "Spotters'\nphones")
    d.line("wifi", (660, 260), (660, 320))
    d.box(580, 320, 160, 90, "Crew's\nphones")
    # the house, left alone
    d.box(400, 470, 340, 90, "House Wi-Fi", "audience: keep off it", EDGE, "6 6")
    d.text(W / 2, 622, "Blue: network cable.  Dashed green: Wi-Fi.")
    d.text(W / 2, 658, "DMX is only on the cable")
    return d


def render(svg, png):
    if shutil.which("rsvg-convert"):
        subprocess.run(["rsvg-convert", "-w", str(W * 2), svg, "-o", png], check=True)
        return
    js = ("const {chromium}=require('playwright');(async()=>{const b=await chromium.launch();"
          "const s=require('fs').readFileSync(process.argv[1],'utf8');const h=+s.match(/height=\"(\\d+)\"/)[1];"
          f"const p=await b.newPage({{viewport:{{width:{W},height:h}},deviceScaleFactor:2}});"
          "await p.setContent('<style>body{margin:0}svg{display:block}</style>'+s);await p.screenshot({path:process.argv[2]});await b.close()})()")
    subprocess.run(["node", "-e", js, svg, png], check=True)


if __name__ == "__main__":
    ap = argparse.ArgumentParser()
    ap.add_argument("--svg", help="keep the SVGs in this folder")
    keep = ap.parse_args().svg or tempfile.mkdtemp()
    os.makedirs(keep, exist_ok=True)
    for name, draw in (("small", small), ("medium", medium), ("large", large),
                       ("wireless", wireless), ("wifi", wifi)):
        path = os.path.join(keep, f"stage-{name}.svg")
        with open(path, "w", encoding="utf-8") as f:
            f.write(draw().svg())
        render(path, os.path.join(OUT, f"stage-{name}.png"))
        print(f"tools/site/assets/stage-{name}.png")
