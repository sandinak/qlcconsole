#!/usr/bin/env python3
"""The Performance page's charts (tools/site/pages/performance.md).

    python3 tools/site/perfcharts.py [--font Manrope-Regular.ttf Manrope-Bold.ttf]

Writes tools/site/assets/perf-*.png (1400 px wide, white, for the site's
light pages). Every number is a measured one:

- universes: docs/performance.md "Safe operating envelope" and "Limits to
  ±5%" (Pi 5 bisected, normal and real-time priority);
- memory: docs/perf-data/soak_memory.csv, the real show's long runs;
- fixes: the December 2026 overnight checks of the real show
  (Show Tree cue pick on dink, Rig Overview frames with every fixture lit).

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
W, H, DPI = 7.0, 3.4, 200          # 1400 x 680 px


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
    fig.text(0.02, 0.86, sub, fontsize=9.5, color=SOFT, va="top")
    for s in ("top", "right", "left"):
        ax.spines[s].set_visible(False)
    ax.tick_params(length=0)


def bar(ax, y, x, h, color, **kw):
    ax.barh(y, x, height=h, color=color, edgecolor="white", linewidth=1, **kw)


def universes():
    rows = [("Apple M4 Mac", 768, None), ("Intel i7 Linux PC", 256, None),
            ("Raspberry Pi 5", 102, 134)]
    fig, ax = plt.subplots(figsize=(W, H), dpi=DPI)
    frame(ax, "Universes each computer runs smoothly",
          "A test load far heavier than a real show, with every frame on time")
    for i, (name, v, rt) in enumerate(rows):
        y = len(rows) - 1 - i
        if rt:
            bar(ax, y, rt, 0.56, "#cfe1f8")
        bar(ax, y, v, 0.56, BLUE)
        label = f"{v}" if not rt else f"about {v}, {rt} with real-time priority"
        ax.text((rt or v) + 12, y, label, va="center", fontsize=10.5, fontweight="bold")
    ax.set_yticks(range(len(rows)), [r[0] for r in reversed(rows)], fontsize=10.5)
    ax.set_xlim(0, 900)
    ax.xaxis.grid(True, color=GRID, linewidth=0.8)
    ax.set_axisbelow(True)
    ax.set_xlabel("Universes (512 channels each)")
    fig.tight_layout(rect=(0, 0, 1, 0.8))
    fig.savefig(os.path.join(OUT, "perf-universes.png"))


def memory():
    series = {}
    with open(os.path.join(REPO, "docs/perf-data/soak_memory.csv")) as f:
        for r in csv.DictReader(f):
            if r["phase"] == "real":
                series.setdefault(r["host"], []).append((int(r["minutes"]) / 60, float(r["mem_mb"])))
    names = [("m4", "Apple M4 Mac, 12 h", BLUE), ("linux", "Intel i7 Linux PC, 4 h", ORANGE),
             ("pi", "Raspberry Pi 5, 5 h", AQUA)]
    fig, ax = plt.subplots(figsize=(W, H), dpi=DPI)
    frame(ax, "Memory stays level through hours of a real show",
          "A 240-fixture show playing its cues on a loop, sampled every 10 minutes")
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
    fig.tight_layout(rect=(0, 0, 1, 0.8))
    fig.savefig(os.path.join(OUT, "perf-memory.png"))


def fixes():
    rows = [("Pick a cue in the Show Tree", 58, 21), ("Pan the Rig Overview", 177, 49),
            ("Zoom the Rig Overview", 201, 78), ("Turn the Rig Overview", 175, 60)]
    fig, ax = plt.subplots(figsize=(W, H), dpi=DPI)
    frame(ax, "What the checks on a real show fixed",
          "Milliseconds for each action, before and after the December 2026 fixes")
    for i, (name, b, a) in enumerate(rows):
        y = len(rows) - 1 - i
        bar(ax, y + 0.17, b, 0.32, BEFORE)
        bar(ax, y - 0.17, a, 0.32, BLUE)
        ax.text(b + 3, y + 0.17, f"{b} ms before", va="center", fontsize=9, color=SOFT)
        ax.text(a + 3, y - 0.17, f"{a} ms now", va="center", fontsize=9.5, fontweight="bold")
    ax.set_yticks(range(len(rows)), [r[0] for r in reversed(rows)], fontsize=10.5)
    ax.set_xlim(0, 250)
    ax.xaxis.grid(True, color=GRID, linewidth=0.8)
    ax.set_axisbelow(True)
    ax.set_xlabel("Milliseconds (shorter is better)")
    fig.tight_layout(rect=(0, 0, 1, 0.8))
    fig.savefig(os.path.join(OUT, "perf-fixes.png"))


if __name__ == "__main__":
    p = argparse.ArgumentParser()
    p.add_argument("--font", nargs="*", default=[],
                   help="static TTFs to draw with, regular then bold (the site uses Manrope)")
    style(p.parse_args().font)
    universes()
    memory()
    fixes()
