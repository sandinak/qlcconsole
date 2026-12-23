#!/usr/bin/env python3
"""The chart at the top of the help's "What wins" page.

    python3 tools/site/whatwins_chart.py

Draws docs/images/what-wins.png: the steps of docs/features/what-wins.md,
highest first, and what the winner goes through on its way out. Keep the two
the same; ui/test/precedence checks the order against the engine. Needs
matplotlib.
"""
import os

import matplotlib
matplotlib.use("Agg")
import matplotlib.pyplot as plt
from matplotlib.patches import FancyBboxPatch

REPO = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
OUT = os.path.join(REPO, "docs/images/what-wins.png")
INK, SOFT, PAPER = "#16181c", "#5b6068", "#ffffff"

# Heading, colour, the steps under it (as numbered on the page).
BANDS = (
    ("Your hand", "#ffd9a0", ("1  Simple Desk", "2  Park", "3  Quick Focus, Refine", "4  Flash, Locate",
                              "5  Highlight", "6  Edit Live, a layer ridden on the board")),
    ("Over the cue", "#cfe3ff", ("7  Flash button with Override priority", "8  Override hit", "9  Effect",
                                        "10  Cue clicked in Design, Override track, moved monitoring slider")),
    ("The show", "#d5efd3", ("11  Cues, hits, scenes, plain buttons and sliders",)),
    ("Underneath", "#e6e7ea", ("12  Background track on the timeline", "13  Hold at end, Move in Black")),
)
ROW, GAP, LEFT, WIDTH = 0.36, 0.14, 1.75, 5.05

rows = sum(len(b[2]) for b in BANDS)
height = rows * ROW + (len(BANDS) - 1) * GAP + 2.0
fig = plt.figure(figsize=(7, height), dpi=200, facecolor=PAPER)
ax = fig.add_axes((0, 0, 1, 1))
ax.set_xlim(0, 7)
ax.set_ylim(0, height)
ax.axis("off")


def box(x, y, w, h, colour):
    ax.add_patch(FancyBboxPatch((x, y), w, h, boxstyle="round,pad=0,rounding_size=0.06", fc=colour, ec="none"))


y = height - 0.30
ax.text(0.2, y, "Two things ask for one light: the higher one wins", fontsize=12.5, fontweight="bold", color=INK,
        va="center")
y -= 0.28
for name, colour, steps in BANDS:
    top = y
    for step in steps:
        y -= ROW
        box(LEFT, y + 0.03, WIDTH, ROW - 0.06, colour)
        ax.text(LEFT + 0.14, y + ROW / 2, step, fontsize=10, color=INK, va="center")
    ax.text(LEFT - 0.15, (top + y) / 2, name, fontsize=10, color=SOFT, ha="right", va="center")
    y -= GAP

y -= 0.16
ax.text(0.2, y, "Then the winner goes through", fontsize=10, color=SOFT, va="center")
y -= 0.62
names = ("Group master", "Grand Master", "Blackout", "the rig")
w = 1.42
for i, name in enumerate(names):
    x = 0.2 + i * (w + 0.306)
    box(x, y, w, 0.40, INK if name == "the rig" else "#f3d3d3")
    ax.text(x + w / 2, y + 0.20, name, fontsize=10, color=PAPER if name == "the rig" else INK, ha="center", va="center")
    if i:
        ax.annotate("", (x - 0.03, y + 0.20), (x - 0.28, y + 0.20), arrowprops={"arrowstyle": "-|>", "color": SOFT})
y -= 0.25
ax.text(0.2, y, "Flames, cannons and lasers of class 3R and up stay off until their spotter lets them.",
        fontsize=9, color=SOFT, va="center")
fig.savefig(OUT)
print(OUT)
