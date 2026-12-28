#!/bin/bash
# The Linux AppImage is built inside a RHEL 9 compatible container
# (AlmaLinux 9), so that it starts on RHEL, Rocky and Alma 9 as well as on
# anything newer: a program needs at least the glibc it was linked against,
# and RHEL 9's (2.34) is the oldest of the desktops we support. Built on
# Ubuntu 22.04 (2.35) 0.6.1 did not start there.
#
#   platforms/linux/el9-build-box.sh start [mount]...   start it, install what the build needs
#   platforms/linux/el9-build-box.sh run <command>...   run a command in it, in this directory
#   platforms/linux/el9-build-box.sh stop               remove it
#
# This directory and each [mount] (Qt's, the ccache's) appear in it under the
# same path. Commands run as you, not as root, so what they write is yours.
# The environment variables in PASS go in with every command. Needs docker.
set -euo pipefail

IMAGE="${EL9_IMAGE:-almalinux:9.9}"
BOX="${EL9_BOX:-qlc-el9}"
PASS="QTDIR QMAKE CC CXX CCACHE_DIR INSTALL_ROOT QLC_TEST_JOBS QLC_SLOW_BUILD QTEST_FUNCTION_TIMEOUT"

case "${1:-}" in
  start)
    shift
    mounts=(-v "$PWD:$PWD")
    for m in "$@"; do mkdir -p "$m"; mounts+=(-v "$m:$m"); done
    docker run -d --name "$BOX" "${mounts[@]}" "$IMAGE" sleep infinity > /dev/null
    # CRB has libsndfile-devel; EPEL libftdi, ccache and patchelf. The last
    # lines are what Qt itself, and the bundler, need to find.
    docker exec -i "$BOX" bash -euo pipefail -s "$(id -u)" "$(id -g)" "$(id -un)" "$HOME" <<'IN'
dnf -y -q install dnf-plugins-core epel-release
dnf config-manager --set-enabled crb
dnf -y -q module enable nodejs:20
dnf -y -q install \
  gcc-c++ cmake make git pkgconf-pkg-config ccache gdb file which findutils diffutils \
  binutils chrpath patchelf perl python3 python3-lxml nodejs procps-ng hostname \
  libxml2 shared-mime-info desktop-file-utils glibc-langpack-en \
  alsa-lib-devel libusb1-devel libftdi-devel systemd-devel libsndfile-devel fftw-devel \
  mesa-libGL-devel mesa-libEGL-devel libglvnd-opengl \
  libxkbcommon-devel libxkbcommon-x11 vulkan-headers libX11-xcb libSM libICE \
  xcb-util-cursor xcb-util-image xcb-util-keysyms xcb-util-renderutil xcb-util-wm \
  fontconfig freetype dejavu-sans-fonts dejavu-sans-mono-fonts \
  dbus-libs glib2 krb5-libs pulseaudio-libs libXrandr libXfixes libXext libdrm libva libvdpau
groupadd -o -g "$2" "$3" 2>/dev/null || true
useradd -o -M -u "$1" -g "$2" -d "$4" "$3"
mkdir -p "$4"; chown "$1:$2" "$4"
rpm -q glibc gcc
IN
    ;;
  run)
    shift
    env=(-e LC_ALL=C.UTF-8 -e "HOME=$HOME" -e "USER=$(id -un)")
    for v in $PASS; do [ -z "${!v:-}" ] || env+=(-e "$v=${!v}"); done
    exec docker exec -u "$(id -un)" -w "$PWD" "${env[@]}" "$BOX" "$@"
    ;;
  stop) docker rm -f "$BOX" > /dev/null ;;
  *) sed -n '2,/^set -/p' "$0" | sed '$d; s/^# \{0,1\}//'; exit 2 ;;
esac
