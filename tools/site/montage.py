#!/usr/bin/env python3
#
# The front page's videos, from the app's own pictures and clips, a
# caption beneath each, crossfading into the next:
# - the hero: a short silent loop of the best moments (HERO);
# - the workflow: the whole story on one stage, start to finish, watched
#   on purpose with its controls (WORKFLOW).
#
#   python3 tools/site/montage.py   # writes tools/site/assets/hero-montage-N.* and workflow-N.*
#
# Stills and clips recorded from the app (tools/site-reel.sh) take turns.
# Needs Pillow and ffmpeg.

import os, shutil, subprocess, sys
from PIL import Image, ImageDraw, ImageFont

HERE = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.normpath(os.path.join(HERE, "..", ".."))
# load.py finds an uploaded file by its name, so a new cut needs a new
# name: bump CUT and change home.html to match.
CUT = 7
ASSETS = os.path.join(HERE, "assets")
W, H, FPS = 1280, 800, 30
HOLD, FADE = 3.4, 0.6          # seconds a scene is alone, seconds of crossfade
STAGE = (22, 24, 28)
AMBER = (255, 159, 46)

# Clips recorded from the app by tools/site-reel.sh (1280x800, silent, no
# captions); QC_REEL names their folder.
REEL = os.environ.get("QC_REEL", os.path.join(HERE, "reel"))

# Stills: (picture, caption, where the close-up starts: (x, y), 0..1).
# Clips:  ("clip:NAME", caption, seconds to skip at its start[, seconds to keep]);
#         NAME-1280.mp4 in REEL.
WORKFLOW = [
    # One story on one stage: laid out, looks and cues built on it, lit, GO.
    ("clip:inventory", "Add your fixtures to the Inventory", 0.0),
    ("clip:studio", "Place them on the stage in the Lighting Studio", 0.0),
    ("clip:look", "Build a look on that rig", 0.0),
    ("clip:tree", "Write the show cue by cue", 0.0),
    ("clip:rig", "See that stage lit in 3D in the Rig Overview", 0.1),
    ("clip:go", "Run it: press GO", 0.0),
    ("clip:focus", "Focus from the stage with a game controller", 0.0),
    ("clip:followspot", "Follow a performer with a follow spot", 0.0),
]
POSTER = "clip:rig"     # the scene each poster is taken from

# The hero: the moments that say it at a glance, a few seconds each.
HERO = [
    ("clip:studio", "Design the stage in the Lighting Studio", 4.0, 4.0),
    ("clip:rig", "See it lit in 3D in the Rig Overview", 0.1, 4.5),
    ("clip:go", "Run the show: press GO", 0.0, 4.5),
    ("clip:followspot", "Follow a performer with a follow spot", 1.0, 5.0),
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


def clip_frames(name, skip, keep, tmp):
    """A clip's frames at the montage's rate, fitted whole above the caption
    strip: a list of JPEG paths."""
    d = os.path.join(tmp, name)
    os.makedirs(d, exist_ok=True)
    span = ["-t", str(keep)] if keep else []
    subprocess.run(["ffmpeg", "-loglevel", "error", "-y", "-ss", str(skip), *span,
                    "-i", os.path.join(REEL, name + "-1280.mp4"),
                    "-vf", f"fps={FPS},scale={W}:{H - BAR}:force_original_aspect_ratio=decrease,"
                           f"pad={W}:{H - BAR}:(ow-iw)/2:(oh-ih)/2:color=0x16181c",
                    "-q:v", "2", os.path.join(d, "%04d.jpg")], check=True)
    return [os.path.join(d, f) for f in sorted(os.listdir(d))]


def main():
    render(HERO, os.path.join(ASSETS, f"hero-montage-{CUT}"))
    render(WORKFLOW, os.path.join(ASSETS, f"workflow-{CUT}"))


def render(SCENES, OUT):
    tmp = OUT + "-work"
    os.makedirs(tmp, exist_ok=True)
    scenes = []          # (life in seconds, frame(local, cap) function)
    for src, cap, how, *keep in SCENES:
        if src.startswith("clip:"):
            files = clip_frames(src[5:], how, keep[0] if keep else None, tmp)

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
    # The poster (what shows before it plays, and all a reduced-motion
    # visitor sees): the lit stage, POSTER's scene at its middle.
    pi = next(i for i, s in enumerate(SCENES) if s[0] == POSTER)
    scenes[pi][1](scenes[pi][0] / 2).save(OUT + "-poster.jpg", quality=85)
    src = ["-framerate", str(FPS), "-i", os.path.join(frames_dir, "%05d.jpg")]
    subprocess.run(["ffmpeg", "-y", "-loglevel", "error", *src, "-c:v", "libx264", "-pix_fmt", "yuv420p",
                    "-crf", "28", "-preset", "slow", "-movflags", "+faststart", "-an", OUT + ".mp4"], check=True)
    shutil.rmtree(tmp)
    for ext in (".mp4", "-poster.jpg"):
        print(OUT + ext, os.path.getsize(OUT + ext) // 1024, "KB")


if __name__ == "__main__":
    sys.exit(main())
