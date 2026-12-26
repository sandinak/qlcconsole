#!/usr/bin/env python3
"""The picture of two waves on an early GO, for the help, Lesson 2.4 and the
site's "When GO comes early" page.

    python3 tools/site/earlygo_chart.py

Draws docs/images/early-go-waves.png and its copy for the course from
tools/site/data/early-go-levels.csv: what the engine sent to 24 step tops
in PixelBoxes_Test (a Breathe on Once going out from the centre, in two cues,
the second GO 1.0 s after the first; levels read every 20 ms, 2026-12-23).
Each row is one light, in the order the wave reaches them. Needs matplotlib.
"""
import csv
import os
import shutil

import matplotlib
matplotlib.use("Agg")
import matplotlib.pyplot as plt
from matplotlib.colors import LinearSegmentedColormap

HERE = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.dirname(os.path.dirname(HERE))
OUT = os.path.join(REPO, "docs/images/early-go-waves.png")
COURSE = os.path.join(REPO, "docs/course/images/lesson-2-4/early-go-waves.png")
INK, SOFT = "#16181c", "#5b6068"
GO, END = 1000, 2700
LIGHT = LinearSegmentedColormap.from_list("light", ["#16181c", "#8a4a12", "#ff9f2e", "#fff1d6"])

level = {}
with open(os.path.join(HERE, "data/early-go-levels.csv")) as f:
    for r in csv.DictReader(f):
        level[r["setting"], int(r["ms"]), r["light"]] = int(r["level_0_255"])
lights = sorted({k[2] for k in level})
times = sorted({k[1] for k in level if k[1] <= END})
# When the first wave peaks on each light (both settings agree before the GO).
lights.sort(key=lambda n: max((t for t in times if t < GO), key=lambda t: level["Start over", t, n]))
top = max(level.values())

plt.rcParams.update({"font.size": 10.5, "text.color": INK, "axes.labelcolor": SOFT,
                     "xtick.color": SOFT, "ytick.color": SOFT})
fig, axes = plt.subplots(2, 1, figsize=(7, 5.6), dpi=200, sharex=True)
fig.subplots_adjust(left=0.13, right=0.97, top=0.88, bottom=0.10, hspace=0.42)
for ax, name, says in ((axes[0], "Finish the wave", "the first wave runs out while the second one starts"),
                       (axes[1], "Start over", "the first wave is cut off at the GO")):
    ax.imshow([[level[name, t, n] / top for t in times] for n in lights], aspect="auto", origin="lower",
              cmap=LIGHT, vmin=0, vmax=1, interpolation="nearest",
              extent=(times[0] / 1000 - .02, times[-1] / 1000, 0, len(lights)))
    ax.text(0, 1.07, name, transform=ax.transAxes, fontsize=12.5, fontweight="bold")
    ax.text(1, 1.07, says, transform=ax.transAxes, color=SOFT, ha="right")
    ax.axvline(GO / 1000, color="white", lw=1.6, ls=(0, (4, 2)))
    ax.text(GO / 1000 + .02, len(lights) - .8, "GO", color="white", fontweight="bold", va="top")
    ax.text(.03, len(lights) - .8, "first wave", color="white", va="top")
    ax.text(2.02, 1.3, "second wave", color="white")
    ax.set_yticks([1.5, len(lights) - 1.5], ["center", "ends"])
    ax.tick_params(length=0)
    for s in ax.spines.values():
        s.set_visible(False)
axes[1].set_xlabel("seconds from the first GO")
fig.text(0.13, 0.965, "The same two cues, called early. Each row is one light; brighter is more light.", color=SOFT, va="center")
fig.savefig(OUT)
shutil.copyfile(OUT, COURSE)
print(OUT)
