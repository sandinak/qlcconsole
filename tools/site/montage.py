#!/usr/bin/env python3
#
# The front page's hero montage: a silent loop of the app's own pictures,
# each drifting slowly with a caption, crossfading into the next.
#
#   python3 tools/site/montage.py            # writes tools/site/assets/hero-montage-N.mp4 and -N-poster.jpg
#
# A stand-in until real recordings of the app replace it: swap a scene's
# picture for a clip's frames and keep the rest. Needs Pillow and ffmpeg.

import os, subprocess, sys
from PIL import Image, ImageDraw, ImageFont

HERE = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.normpath(os.path.join(HERE, "..", ".."))
# load.py finds an uploaded file by its name, so a new cut needs a new
# name: bump CUT and change home.html to match.
CUT = 1
OUT = os.path.join(HERE, "assets", f"hero-montage-{CUT}")
W, H, FPS = 1280, 800, 30
HOLD, FADE = 3.4, 0.6          # seconds a scene is alone, seconds of crossfade
STAGE = (22, 24, 28)
AMBER = (255, 159, 46)

# (picture, caption, where the drift heads: (x, y) of the picture, 0..1)
SCENES = [
    ("docs/course/images/lesson-1-1/rig-chorus.png", "The rig, lit by the show", (0.5, 0.55)),
    ("tools/site/news/images/v0.6.0-lighting-studio-rig.png", "Plot it in 3D, aim at the stage", (0.5, 0.45)),
    ("docs/images/build-tab-layout.png", "Build looks from palettes", (0.35, 0.3)),
    ("docs/course/images/lesson-1-1/showtree-tab.png", "Write the show as cues", (0.3, 0.3)),
    ("docs/course/images/lesson-1-5/run-standby.png", "Standby. GO.", (0.5, 0.75)),
    ("docs/images/focus-mode-controller-map.png", "Focus from the stage with a game controller", (0.5, 0.5)),
    ("docs/images/board-icon-p1-m.png", "Plug in a board and it sets itself up", (0.5, 0.5)),
]

FONT = next((f for f in ("/usr/share/fonts/opentype/inter/Inter-Bold.otf",
                         "/System/Library/Fonts/Supplemental/Arial Bold.ttf",
                         "/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf") if os.path.exists(f)), None)
font = ImageFont.truetype(FONT, 34) if FONT else ImageFont.load_default()


def base(path):
    """The picture fitted on a stage-coloured frame a little larger than the
    video, so the drift has room."""
    im = Image.open(os.path.join(REPO, path)).convert("RGB")
    bw, bh = int(W * 1.12), int(H * 1.12)
    s = max(bw / im.width, bh / im.height)
    if im.width / im.height > 1.9:            # a wide strip: fit it, on the stage colour
        s = min(bw / im.width, bh / im.height)
    im = im.resize((round(im.width * s), round(im.height * s)), Image.LANCZOS)
    canvas = Image.new("RGB", (max(bw, im.width), max(bh, im.height)), STAGE)
    canvas.paste(im, ((canvas.width - im.width) // 2, (canvas.height - im.height) // 2))
    return canvas


def caption(frame, text):
    d = ImageDraw.Draw(frame, "RGBA")
    x0, y0, x1, y1 = d.textbbox((0, 0), text, font=font)
    pad, bx, by = 18, 40, H - 40 - (y1 - y0) - 36
    d.rounded_rectangle((bx, by, bx + (x1 - x0) + 2 * pad + 14, by + (y1 - y0) + 36), 12, fill=(22, 24, 28, 215))
    d.rectangle((bx + pad, by + 18, bx + pad + 5, by + 18 + (y1 - y0) + 2), fill=AMBER)
    d.text((bx + pad + 16 - x0, by + 18 - y0), text, font=font, fill=(241, 239, 233))


def scene_frame(b, aim, t):
    """t in 0..1 over the scene's whole life: a slow push in toward aim."""
    z = 1.0 + 0.10 * t
    cw, ch = b.width / z, b.height / z
    cx = b.width / 2 + (aim[0] - 0.5) * (b.width - cw)
    cy = b.height / 2 + (aim[1] - 0.5) * (b.height - ch)
    cw, ch = max(cw, W), max(ch, H)
    box = (cx - cw / 2, cy - ch / 2, cx + cw / 2, cy + ch / 2)
    return b.resize((W, H), Image.BILINEAR, box=box)


def main():
    bases = [base(p) for p, _, _ in SCENES]
    life = HOLD + 2 * FADE
    n_hold, n_fade = round(HOLD * FPS), round(FADE * FPS)
    frames_dir = OUT + "-frames"
    os.makedirs(frames_dir, exist_ok=True)
    k = 0

    def put(im):
        nonlocal k
        im.save(os.path.join(frames_dir, f"{k:05d}.jpg"), quality=90)
        k += 1

    def at(i, local):  # scene i at `local` seconds into its life
        f = scene_frame(bases[i], SCENES[i][2], local / life)
        caption(f, SCENES[i][1])
        return f

    n = len(SCENES)
    for i in range(n):
        for j in range(n_hold):
            put(at(i, FADE + j / FPS))
        nxt = (i + 1) % n                      # the last fades into the first: a seamless loop
        for j in range(n_fade):
            a = (j + 1) / (n_fade + 1)
            put(Image.blend(at(i, FADE + HOLD + j / FPS), at(nxt, j / FPS), a))
    # Loop start: scene 0's first frames were not shown before its hold, so
    # the fade from the last scene lands exactly where scene 0 begins.
    at(0, FADE).save(OUT + "-poster.jpg", quality=85)
    src = ["-framerate", str(FPS), "-i", os.path.join(frames_dir, "%05d.jpg")]
    subprocess.run(["ffmpeg", "-y", "-loglevel", "error", *src, "-c:v", "libx264", "-pix_fmt", "yuv420p",
                    "-crf", "28", "-preset", "slow", "-movflags", "+faststart", "-an", OUT + ".mp4"], check=True)
    for f in os.listdir(frames_dir):
        os.remove(os.path.join(frames_dir, f))
    os.rmdir(frames_dir)
    for ext in (".mp4", "-poster.jpg"):
        print(OUT + ext, os.path.getsize(OUT + ext) // 1024, "KB")


if __name__ == "__main__":
    sys.exit(main())
