#!/usr/bin/env python3
#
# The front page's hero montage: a silent loop of the app's own pictures,
# each pulling back from a close-up to the whole picture (never cropped at
# the end), a caption beneath, crossfading into the next.
#
#   python3 tools/site/montage.py            # writes tools/site/assets/hero-montage-N.mp4 and -N-poster.jpg
#
# Stills and clips recorded from the app (tools/site-reel.sh) take turns.
# Needs Pillow and ffmpeg.

import os, shutil, subprocess, sys
from PIL import Image, ImageDraw, ImageFont

HERE = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.normpath(os.path.join(HERE, "..", ".."))
# load.py finds an uploaded file by its name, so a new cut needs a new
# name: bump CUT and change home.html to match.
CUT = 4
OUT = os.path.join(HERE, "assets", f"hero-montage-{CUT}")
W, H, FPS = 1280, 800, 30
HOLD, FADE = 3.4, 0.6          # seconds a scene is alone, seconds of crossfade
STAGE = (22, 24, 28)
AMBER = (255, 159, 46)

# Clips recorded from the app by tools/site-reel.sh (1280x800, silent, no
# captions); QC_REEL names their folder.
REEL = os.environ.get("QC_REEL", os.path.join(HERE, "reel"))

# Stills: (picture, caption, where the close-up starts: (x, y), 0..1).
# Clips:  ("clip:NAME", caption, seconds to skip at its start); NAME-1280.mp4 in REEL.
SCENES = [
    ("docs/course/images/lesson-1-1/rig-chorus.png", "The rig, lit by the show", (0.5, 0.55)),
    ("clip:rig", "See the whole rig move in 3D", 0.1),
    ("tools/site/news/images/v0.6.0-lighting-studio-rig.png", "Plot it in 3D, aim at the stage", (0.5, 0.45)),
    ("clip:look", "Build a look, watch it on the rig", 0.0),
    ("clip:tree", "Write the show cue by cue", 0.0),
    ("clip:go", "Run it: press GO", 0.0),
    ("clip:focus", "Focus with a game controller", 0.0),
    ("docs/images/board-icon-p1-m.png", "Plug in a board and it sets itself up", (0.5, 0.5)),
]

FONT = next((f for f in ("/usr/share/fonts/opentype/inter/Inter-Bold.otf",
                         "/System/Library/Fonts/Supplemental/Arial Bold.ttf",
                         "/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf") if os.path.exists(f)), None)
font = ImageFont.truetype(FONT, 30) if FONT else ImageFont.load_default()


BAR = 84                       # the caption strip under the picture


def base(path):
    """The whole picture, fitted inside the picture area (above the caption
    strip) on the stage colour: nothing of it is ever cut off."""
    im = Image.open(os.path.join(REPO, path)).convert("RGB")
    aw, ah = W, H - BAR
    s = min(aw / im.width, ah / im.height)
    im = im.resize((round(im.width * s), round(im.height * s)), Image.LANCZOS)
    canvas = Image.new("RGB", (aw, ah), STAGE)
    canvas.paste(im, ((aw - im.width) // 2, (ah - im.height) // 2))
    return canvas


def caption(frame, text):
    d = ImageDraw.Draw(frame)
    x0, y0, x1, y1 = d.textbbox((0, 0), text, font=font)
    ty = H - BAR + (BAR - (y1 - y0)) // 2 - y0
    d.rectangle((40, H - BAR + 22, 45, H - 22), fill=AMBER)
    d.text((62 - x0, ty), text, font=font, fill=(241, 239, 233))


def scene_frame(b, aim, t):
    """t in 0..1 over the scene's whole life: a slow pull back from a
    close-up near aim to the whole picture, which the scene ends on."""
    z = 1.0 + 0.12 * (1 - t) ** 1.5
    cw, ch = b.width / z, b.height / z
    cx = b.width / 2 + (aim[0] - 0.5) * (b.width - cw)
    cy = b.height / 2 + (aim[1] - 0.5) * (b.height - ch)
    pic = b.resize((W, H - BAR), Image.BILINEAR, box=(cx - cw / 2, cy - ch / 2, cx + cw / 2, cy + ch / 2))
    frame = Image.new("RGB", (W, H), STAGE)
    frame.paste(pic, (0, 0))
    return frame


def clip_frames(name, skip, tmp):
    """A clip's frames at the montage's rate, fitted whole above the caption
    strip: a list of JPEG paths."""
    d = os.path.join(tmp, name)
    os.makedirs(d, exist_ok=True)
    subprocess.run(["ffmpeg", "-loglevel", "error", "-y", "-ss", str(skip), "-i", os.path.join(REEL, name + "-1280.mp4"),
                    "-vf", f"fps={FPS},scale={W}:{H - BAR}:force_original_aspect_ratio=decrease,"
                           f"pad={W}:{H - BAR}:(ow-iw)/2:(oh-ih)/2:color=0x16181c",
                    "-q:v", "2", os.path.join(d, "%04d.jpg")], check=True)
    return [os.path.join(d, f) for f in sorted(os.listdir(d))]


def main():
    tmp = OUT + "-work"
    os.makedirs(tmp, exist_ok=True)
    scenes = []          # (life in seconds, frame(local, cap) function)
    for src, cap, how in SCENES:
        if src.startswith("clip:"):
            files = clip_frames(src[5:], how, tmp)

            def frame(local, with_cap=True, files=files, cap=cap):
                f = Image.new("RGB", (W, H), STAGE)
                f.paste(Image.open(files[min(len(files) - 1, int(local * FPS))]), (0, 0))
                if with_cap:
                    caption(f, cap)
                return f
            scenes.append((len(files) / FPS, frame))
        else:
            b = base(src)

            def frame(local, with_cap=True, b=b, aim=how, cap=cap, life=HOLD + 2 * FADE):
                f = scene_frame(b, aim, local / life)
                if with_cap:
                    caption(f, cap)
                return f
            scenes.append((HOLD + 2 * FADE, frame))

    frames_dir = os.path.join(tmp, "out")
    os.makedirs(frames_dir, exist_ok=True)
    k = 0

    def put(im):
        nonlocal k
        im.save(os.path.join(frames_dir, f"{k:05d}.jpg"), quality=90)
        k += 1

    n_fade = round(FADE * FPS)
    for i, (life, fr) in enumerate(scenes):
        for j in range(round((life - 2 * FADE) * FPS)):     # alone
            put(fr(FADE + j / FPS))
        nlife, nfr = scenes[(i + 1) % len(scenes)]          # the last fades into the first: a seamless loop
        for j in range(n_fade):
            a = (j + 1) / (n_fade + 1)
            f = Image.blend(fr(life - FADE + j / FPS, False), nfr(j / FPS, False), a)
            caption(f, SCENES[i if a < 0.5 else (i + 1) % len(scenes)][1])   # one caption at a time
            put(f)
    scenes[0][1](scenes[0][0]).save(OUT + "-poster.jpg", quality=85)   # the whole first picture
    src = ["-framerate", str(FPS), "-i", os.path.join(frames_dir, "%05d.jpg")]
    subprocess.run(["ffmpeg", "-y", "-loglevel", "error", *src, "-c:v", "libx264", "-pix_fmt", "yuv420p",
                    "-crf", "28", "-preset", "slow", "-movflags", "+faststart", "-an", OUT + ".mp4"], check=True)
    shutil.rmtree(tmp)
    for ext in (".mp4", "-poster.jpg"):
        print(OUT + ext, os.path.getsize(OUT + ext) // 1024, "KB")


if __name__ == "__main__":
    sys.exit(main())
