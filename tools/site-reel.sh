#!/bin/bash
#
# Records the website's video clips from the real app, offscreen, on
# test-workspaces/help-demo.qxw (ui/src/sitereel.cpp has the clips), then
# encodes each one and a looping montage of them all for the home page hero.
# Nothing is drawn on the screen and no setting of yours is touched.
#
#   tools/site-reel.sh [build-dir] [out-dir] [clips]
#
#   clips   comma-separated clip names (inventory,studio,connections,look,tree,rig,rigcalm,rigsong,go,focus,followspot); all if empty
#
# Writes into out-dir (default site-reel/):
#   <clip>.mp4 / <clip>.webm     1920x1200 (16:10), each clip alone
#   <clip>-1280.mp4              1280x800, for tools/site/montage.py
#   montage.mp4 / montage.webm   1280x800, the clips in a row, cross-faded,
#                                silent, made to loop (the hero's <video>)
#   montage-poster.jpg           its first frame, for <video poster>
# The frames are kept in out-dir/frames/<clip>/ for a re-encode.
#
# Needs ffmpeg with libx264 and libvpx-vp9. ENCODE_ONLY=1 skips recording.
# REEL_SCALE (default 1.5) is the UI scale: 1.5 gives 1920x1200 frames.
# The clips play at show time, not wall time (the engine is stepped a frame
# at a time), so a slow machine records the same smooth 25 fps, only slower.
# On Linux from a build tree the app looks for its fixtures in
# /usr/share/qlcconsole: link it to resources/ there, or every fixture loads
# as a generic dimmer and nothing moves.

set -e
cd "$(dirname "$0")/.."

BUILD=${1:-build}
OUT=${2:-site-reel}
ONLY=$3
APP=$BUILD/main/qlcconsole
FRAMES=$OUT/frames
ORDER=(inventory studio connections look tree rig rigcalm rigsong go focus followspot)
FADE=0.6

mkdir -p "$FRAMES"
FRAMES=$(cd "$FRAMES" && pwd)

if [ -z "$ENCODE_ONLY" ]; then
    [ -x "$APP" ] || { echo "No app at $APP -- build first."; exit 1; }
    WORK=$(mktemp -d)
    trap 'rm -rf "$WORK"' EXIT
    cp test-workspaces/help-demo.qxw "$WORK/help-demo.qxw"
    # Only the Loopback and Art-Net plugins: no MIDI ports of this machine in
    # the pictures. The connections clip sends to 127.0.0.1 alone, and keeps
    # this machine's network interfaces out of them.
    mkdir "$WORK/plugins"
    LOOP=$(ls "$BUILD"/plugins/libloopback.* "$BUILD"/plugins/loopback/libloopback.* 2>/dev/null | head -1)
    [ -n "$LOOP" ] || { echo "No Loopback plugin in $BUILD/plugins -- build it first."; exit 1; }
    cp "$LOOP" "$WORK/plugins/"
    ART=$(ls "$BUILD"/plugins/libartnet.* "$BUILD"/plugins/artnet/libartnet.* "$BUILD"/plugins/artnet/src/libartnet.* 2>/dev/null | head -1)
    [ -n "$ART" ] || { echo "No Art-Net plugin in $BUILD/plugins -- build it first."; exit 1; }
    cp "$ART" "$WORK/plugins/"

    QT_QPA_PLATFORM=offscreen QT_SCALE_FACTOR=${REEL_SCALE:-1.5} QLC_IOPLUGIN_DIR="$WORK/plugins" \
    QLC_SITE_REEL="$FRAMES" QLC_SITE_REEL_ONLY="$ONLY" \
        "$APP" -o "$WORK/help-demo.qxw" -platform offscreen 2>&1 | grep '^\[REEL\]'
    [ "${PIPESTATUS[0]}" = 0 ] || { echo "Recording failed."; exit 1; }
fi

# Each clip alone, at full size. The frames carry their own times
# (frames.txt); fps=25 turns them into 25 frames a second, as recorded.
encode() {   # clip
    local list=$FRAMES/$1/frames.txt
    [ -f "$list" ] || return 0
    ffmpeg -loglevel error -y -f concat -safe 0 -i "$list" \
        -vf "fps=25,scale=1920:1200:flags=lanczos,format=yuv420p" \
        -c:v libx264 -preset slow -crf 20 -movflags +faststart -an "$OUT/$1.mp4"
    ffmpeg -loglevel error -y -i "$OUT/$1.mp4" \
        -c:v libvpx-vp9 -crf 33 -b:v 0 -row-mt 1 -an "$OUT/$1.webm"
    ffmpeg -loglevel error -y -i "$OUT/$1.mp4" -vf "scale=1280:800:flags=lanczos" \
        -c:v libx264 -preset slow -crf 20 -pix_fmt yuv420p -movflags +faststart -an "$OUT/$1-1280.mp4"
    echo "$OUT/$1.mp4 $OUT/$1.webm $OUT/$1-1280.mp4"
}

CLIPS=()
for c in "${ORDER[@]}"; do
    [ -f "$FRAMES/$c/frames.txt" ] || continue
    encode "$c"
    CLIPS+=("$c")
done

# A montage of these clips alone (the site's own, tools/site/montage.py,
# mixes them with stills): the clips in a row at 1280x800, each fading into the next,
# the last back into the first so the loop has no seam.
if [ ${#CLIPS[@]} -ge 2 ]; then
    inputs=() ; filters="" ; prev="[v0]"
    for i in "${!CLIPS[@]}"; do
        inputs+=(-i "$OUT/${CLIPS[$i]}.mp4")
        filters+="[$i:v]scale=1280:800:flags=lanczos,fps=25,settb=AVTB,format=yuv420p[v$i];"
    done
    # The first clip again, so the end fades into the start.
    n=${#CLIPS[@]}
    inputs+=(-i "$OUT/${CLIPS[0]}.mp4")
    filters+="[$n:v]scale=1280:800:flags=lanczos,fps=25,settb=AVTB,format=yuv420p,trim=0:$FADE,setpts=PTS-STARTPTS[v$n];"
    offset=0
    for i in $(seq 1 $n); do
        prevlen=$(ffprobe -v error -show_entries format=duration -of csv=p=0 "$OUT/${CLIPS[$((i - 1))]}.mp4")
        offset=$(python3 -c "print(round($offset + $prevlen - $FADE, 3))")
        filters+="${prev}[v$i]xfade=transition=fade:duration=$FADE:offset=$offset[x$i];"
        prev="[x$i]"
    done
    # Drop the first FADE seconds: they are in the last fade already.
    filters+="${prev}trim=start=$FADE,setpts=PTS-STARTPTS[out]"
    ffmpeg -loglevel error -y "${inputs[@]}" -filter_complex "$filters" -map "[out]" \
        -c:v libx264 -preset slow -crf 24 -movflags +faststart -an "$OUT/montage.mp4"
    ffmpeg -loglevel error -y -i "$OUT/montage.mp4" \
        -c:v libvpx-vp9 -crf 36 -b:v 0 -row-mt 1 -an "$OUT/montage.webm"
    ffmpeg -loglevel error -y -ss 0.2 -i "$OUT/montage.mp4" -frames:v 1 -q:v 3 "$OUT/montage-poster.jpg"
    echo "$OUT/montage.mp4 $OUT/montage.webm $OUT/montage-poster.jpg"
fi
