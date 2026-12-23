#!/usr/bin/env python3
"""The chart at the top of the help's "What wins" page.

    python3 tools/site/whatwins_chart.py

Draws docs/images/what-wins.png: the steps of docs/features/what-wins.md,
highest first, under the four that come after all of them. Keep the two the same; ui/test/precedence checks the order against the engine. Needs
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
    ("Over it all", "#f3d3d3", ("Lock Out Hazards, Hazard kill, or not armed", "STOP ALL ends it", "Blackout hides it",
                               "Grand Master turns it down")),
    ("Your hand", "#ffd9a0", ("1  Simple Desk (not in Operate)", "2  Park", "3  Quick Focus, Refine", "4  Flash, Locate",
                              "5  Highlight", "6  Edit Live, a layer ridden on the board")),
    ("Over the cue", "#cfe3ff", ("7  Flash button with Override priority", "8  Override hit", "9  Effect",
                                        "10  Cue clicked in Design, Override track, moved monitoring slider")),
    ("The show", "#d5efd3", ("11  Cues, hits, scenes, plain buttons and sliders",)),
    ("Underneath", "#e6e7ea", ("12  Background track on the timeline", "13  Hold at end, Move in Black")),
)
ROW, GAP, LEFT, WIDTH = 0.36, 0.14, 1.75, 5.05

rows = sum(len(b[2]) for b in BANDS)
height = rows * ROW + (len(BANDS) - 1) * GAP + 0.85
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

y -= 0.02
ax.text(0.2, y, "Flames, cannons and lasers of class 3R and up stay off until their spotter lets them.",
        fontsize=9, color=SOFT, va="center")
fig.savefig(OUT)
print(OUT)
