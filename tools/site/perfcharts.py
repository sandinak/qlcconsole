#!/usr/bin/env python3
"""The Performance page's charts (tools/site/pages/performance.md).

    python3 tools/site/perfcharts.py [--font Manrope-Regular.ttf Manrope-Bold.ttf]

Writes tools/site/assets/perf-*-N.png (1400 px wide, white, for the
site's light pages). load.py finds an uploaded picture by its name, so a
changed chart needs a new N (VERSION below) and the page's links with it. Every number is a measured one:

- universes: docs/performance.md "Safe operating envelope" (engine only,
  no output; M4 and the i7 container, October 2026) and "Limits to ±5%"
  (Pi 5 bisected, normal and real-time priority, November 2026); the Mac
  re-measured on ender (M4 Max, 0.6 main 4e4e1c807, 2026-12-19: 900
  smooth in 3 of 3; 960 only 4 of 6 on 62a564ad0; raw in
  /Volumes/Ext/git/perfnight on ender);
- memory: docs/perf-data/soak_memory.csv, the real show's long runs;
- fixes: the December 2026 overnight checks of the real show (Show Tree
  pick, undo and rename on dink). Only fixes that are on main go here.

Re-run it when those numbers move. Needs matplotlib.
"""
import argparse
import csv
import os

import matplotlib
matplotlib.use("Agg")
import matplotlib.pyplot as plt
from matplotlib import font_manager

HERE = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.dirname(os.path.dirname(HERE))
OUT = os.path.join(HERE, "assets")

INK, SOFT, GRID = "#16181c", "#5b6068", "#e6e6e3"
BLUE, ORANGE, AQUA, BEFORE = "#257de0", "#f47230", "#00b894", "#c4c7cc"
W, H, DPI = 7.0, 3.6, 200          # 1400 x 720 px
VERSION = 6


def style(fonts):
    for f in fonts:
        font_manager.fontManager.addfont(f)
    if fonts:
        plt.rcParams["font.family"] = font_manager.FontProperties(fname=fonts[0]).get_name()
    plt.rcParams.update({"font.size": 10, "text.color": INK, "axes.labelcolor": SOFT,
                         "xtick.color": SOFT, "ytick.color": INK, "axes.edgecolor": GRID})


def frame(ax, title, sub):
    # Title and line under it flush with the picture's left edge, not the plot's.
    fig = ax.figure
    fig.text(0.02, 0.95, title, fontsize=14, fontweight="bold", va="top")
    fig.text(0.02, 0.875, sub, fontsize=9.5, color=SOFT, va="top", linespacing=1.4)
    for s in ("top", "right", "left"):
        ax.spines[s].set_visible(False)
    ax.tick_params(length=0)


def bar(ax, y, x, h, color, **kw):
    ax.barh(y, x, height=h, color=color, edgecolor="white", linewidth=1, **kw)


def universes():
    rows = [("Apple M4 Max Mac", 900, None), ("Intel i7 Linux (container)", 256, None),
            ("Raspberry Pi 5", 102, 134)]
    fig, ax = plt.subplots(figsize=(W, H), dpi=DPI)
    frame(ax, "Universes the engine computes smoothly",
          "Engine only, no DMX output, a test load far heavier than a show; 99% of frames within 30 ms.\nMac: December 2026, version 0.6. Linux and Pi 5: October to November 2026, versions 0.3 and 0.4")
    for i, (name, v, rt) in enumerate(rows):
        y = len(rows) - 1 - i
        if rt:
            bar(ax, y, rt, 0.56, "#cfe1f8")
        bar(ax, y, v, 0.56, BLUE)
        label = f"{v}" if not rt else f"about {v}, {rt} with real-time priority"
        ax.text((rt or v) + 12, y, label, va="center", fontsize=10.5, fontweight="bold")
    ax.set_yticks(range(len(rows)), [r[0] for r in reversed(rows)], fontsize=10.5)
    ax.set_xlim(0, 1100)
    ax.xaxis.grid(True, color=GRID, linewidth=0.8)
    ax.set_axisbelow(True)
    ax.set_xlabel("Universes (512 channels each)")
    fig.tight_layout(rect=(0, 0, 1, 0.75))
    fig.savefig(os.path.join(OUT, f"perf-universes-{VERSION}.png"))


def memory():
    series = {}
    with open(os.path.join(REPO, "docs/perf-data/soak_memory.csv")) as f:
        for r in csv.DictReader(f):
            if r["phase"] == "real":
                series.setdefault(r["host"], []).append((int(r["minutes"]) / 60, float(r["mem_mb"])))
    names = [("m4", "Apple M4 Mac, 12 h", BLUE), ("linux", "Intel i7 Linux, 4 h", ORANGE),
             ("pi", "Raspberry Pi 5, 5 h", AQUA)]
    fig, ax = plt.subplots(figsize=(W, H), dpi=DPI)
    frame(ax, "Memory through hours of a real show",
          "A 240-fixture show looping its cues. Level on the Mac and Linux; the Pi 5 rose 3.6 MB an hour.\nMeasured October 2026, version 0.3.0")
    for key, label, color in names:
        xs, ys = zip(*series[key])
        ax.plot(xs, ys, color=color, linewidth=2, solid_capstyle="round")
        ax.text(xs[-1] + 0.15, ys[-1], label, va="center", fontsize=10, color=INK)
    ax.set_xlim(0, 15.5)
    ax.set_ylim(0, 250)
    ax.set_xticks(range(0, 13, 2))
    ax.yaxis.grid(True, color=GRID, linewidth=0.8)
    ax.set_axisbelow(True)
    ax.set_xlabel("Hours")
    ax.set_ylabel("MB")
    ax.tick_params(axis="y", colors=SOFT)
    fig.tight_layout(rect=(0, 0, 1, 0.75))
    fig.savefig(os.path.join(OUT, f"perf-memory-{VERSION}.png"))


def fixes():
    rows = [("Pick a cue in the Show Tree", 58, 21), ("Undo or redo in the Show Tree", 88, 61),
            ("Rename a cue", 75, 55)]
    fig, ax = plt.subplots(figsize=(W, H), dpi=DPI)
    frame(ax, "Fixed for 0.6.0, found by checks on a real show",
          "Milliseconds for each action, before and after.\nMeasured December 2026 on an M4 Mac")
    for i, (name, b, a) in enumerate(rows):
        y = len(rows) - 1 - i
        bar(ax, y + 0.17, b, 0.32, BEFORE)
        bar(ax, y - 0.17, a, 0.32, BLUE)
        ax.text(b + 1.5, y + 0.17, f"{b} ms before", va="center", fontsize=9, color=SOFT)
        ax.text(a + 1.5, y - 0.17, f"{a} ms now", va="center", fontsize=9.5, fontweight="bold")
    ax.set_yticks(range(len(rows)), [r[0] for r in reversed(rows)], fontsize=10.5)
    ax.set_xlim(0, 110)
    ax.xaxis.grid(True, color=GRID, linewidth=0.8)
    ax.set_axisbelow(True)
    ax.set_xlabel("Milliseconds (shorter is better)")
    fig.tight_layout(rect=(0, 0, 1, 0.75))
    fig.savefig(os.path.join(OUT, f"perf-fixes-{VERSION}.png"))


if __name__ == "__main__":
    p = argparse.ArgumentParser()
    p.add_argument("--font", nargs="*", default=[],
                   help="static TTFs to draw with, regular then bold (the site uses Manrope)")
    style(p.parse_args().font)
    universes()
    memory()
    fixes()
