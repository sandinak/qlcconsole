#!/bin/bash
# Does the AppImage run on another Linux? Starts a container of that system
# with only a desktop's base libraries, runs release-check.sh in it, then
# opens Sample.qxw in a real window (Qt's xcb plugin, on an Xvfb out here).
#
#   platforms/linux/distro-check.sh <image> <AppImage> <out dir> [release-check option]...
#   e.g. platforms/linux/distro-check.sh rockylinux/rockylinux:10 qlcconsole-0.7.0-x86_64.AppImage out
#
# What it leaves out on purpose, because some desktops of these systems do
# not have it: libOpenGL (libglvnd-opengl) and libxkbcommon-x11. The AppImage
# brings those. Needs docker, Xvfb and xwininfo. Exit 0 = it runs there.
set -euo pipefail

HERE="$(cd "$(dirname "$0")" && pwd)"
[ $# -ge 3 ] || { sed -n '2,/^set -/p' "$0" | sed '$d; s/^# \{0,1\}//'; exit 2; }
IMAGE="$1"; AI="$(realpath "$2")"; OUT="$(mkdir -p "$3" && cd "$3" && pwd)"; shift 3
BOX="qlc-distro-$$"
XPID=""
cleanup() { docker rm -f "$BOX" > /dev/null 2>&1 || true; [ -z "$XPID" ] || kill "$XPID" 2>/dev/null || true; }
trap cleanup EXIT

exec 3> "$OUT/display"
# (without a build's LD_LIBRARY_PATH, which is for the app)
env -u LD_LIBRARY_PATH Xvfb -displayfd 3 -screen 0 1600x1000x24 -nolisten tcp > "$OUT/xvfb.log" 2>&1 &
XPID=$!
for _ in $(seq 150); do [ -s "$OUT/display" ] && break; sleep 0.2; done
D="$(cat "$OUT/display")"
[ -n "$D" ] || { echo "distro-check: Xvfb did not start" >&2; sed 's/^/distro-check: Xvfb: /' "$OUT/xvfb.log" >&2; exit 2; }

docker run -d --name "$BOX" --network host --ipc host -v /tmp/.X11-unix:/tmp/.X11-unix \
  -v "$HERE/release-check.sh:/rc/release-check.sh:ro" -v "$AI:/rc/$(basename "$AI"):ro" -v "$OUT:/out" \
  "$IMAGE" sleep infinity > /dev/null
docker exec -i "$BOX" bash -euo pipefail -s > "$OUT/install.log" 2>&1 <<'IN' || { tail -20 "$OUT/install.log"; echo "distro-check: installing the base libraries failed" >&2; exit 2; }
if command -v dnf > /dev/null; then
  dnf -y install --setopt=install_weak_deps=False \
    mesa-libGL mesa-libEGL libglvnd-glx libglvnd-egl mesa-dri-drivers libX11 libX11-xcb libxcb libXext libXrender \
    libXrandr libXfixes libXi libXcursor libSM libICE libxkbcommon fontconfig freetype \
    harfbuzz dejavu-sans-fonts glib2 dbus-libs alsa-lib pulseaudio-libs libsndfile \
    libusb1 systemd-libs krb5-libs libdrm mesa-libgbm glibc-langpack-en \
    file binutils procps-ng perl findutils diffutils hostname desktop-file-utils
else
  export DEBIAN_FRONTEND=noninteractive
  apt-get update
  snd=libasound2; apt-cache show libasound2t64 > /dev/null 2>&1 && snd=libasound2t64
  apt-get install -y --no-install-recommends \
    libgl1 libegl1 libglx0 libgl1-mesa-dri libx11-6 libx11-xcb1 libxcb1 libxcb-glx0 \
    libxcb-randr0 libxcb-render0 libxcb-shape0 libxcb-shm0 libxcb-sync1 libxcb-xfixes0 \
    libxcb-xkb1 libxext6 libxrender1 libxrandr2 libxfixes3 libxi6 libxcursor1 libsm6 libice6 \
    libxkbcommon0 libfontconfig1 libfreetype6 libharfbuzz0b fonts-dejavu-core libglib2.0-0 \
    libdbus-1-3 $snd libpulse0 libsndfile1 libusb-1.0-0 libudev1 libgssapi-krb5-2 libdrm2 \
    libgbm1 file binutils procps perl hostname desktop-file-utils
fi
IN

rc=0
docker exec "$BOX" bash "/rc/release-check.sh" "/rc/$(basename "$AI")" --out /out "$@" || rc=1

# A real window: headless runs never load Qt's xcb plugin.
docker exec -d -e DISPLAY=":$D" -e LC_ALL=C.UTF-8 -e HOME=/tmp/home "$BOX" bash -c '
  # (a downloaded CI artifact has lost its executable bit)
  mkdir -p /tmp/home /tmp/app && cd /tmp/app && cp "/rc/'"$(basename "$AI")"'" q && chmod +x q && ./q --appimage-extract > /dev/null &&
  S="$(find /tmp/app/squashfs-root -name Sample.qxw | head -1)" &&
  { QT_QPA_PLATFORM=xcb ./squashfs-root/AppRun -o "$S" > /out/window.log 2>&1; echo "exit $?" >> /out/window.log; }'
seen=""
for _ in $(seq 60); do
  # A child of the root window that is really mapped, with our class.
  ! grep -qs '^exit ' "$OUT/window.log" || break
  if env -u LD_LIBRARY_PATH xwininfo -display ":$D" -root -tree 2>/dev/null | grep -qi '"qlcconsole'; then seen=1; break; fi
  sleep 1
done
[ -z "$seen" ] || sleep 10
command -v import > /dev/null && env -u LD_LIBRARY_PATH import -display ":$D" -window root "$OUT/window.png" || true
if [ -n "$seen" ] && ! grep -q '^exit ' "$OUT/window.log"; then
  echo "ok - window: opened on $IMAGE and still running"
else
  echo "not ok - window: did not open, or closed, on $IMAGE:"; tail -15 "$OUT/window.log" 2>/dev/null || true
  rc=1
fi
exit $rc
