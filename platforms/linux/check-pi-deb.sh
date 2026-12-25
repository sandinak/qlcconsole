#!/bin/bash
# Checks the Raspberry Pi .deb that make-pi-deb.sh built. The package is
# internal (docs/dev/RASPI.md): built and checked with each release, never
# published.
#
#   platforms/linux/check-pi-deb.sh <file.deb> [--host <ssh-host>] [--version X.Y.Z]
#
#   --host     run it on the Pi (copies this script and the .deb to a temp dir
#              there and removes it after)
#   --version  the release it must be (default: the repo's VERSION)
#
# Reads the package's fields and contents, and, on a machine of the package's
# own architecture, unpacks it into a temp dir and runs the app offscreen
# (--version, with HOME and the XDG dirs in the temp dir). It installs
# nothing and needs no root. Exit 0 = passed, 1 = a check failed,
# 2 = could not run.
set -u

die() { echo "check-pi-deb: $*" >&2; exit 2; }

DEB="" HOST="" WANT=""
while [ $# -gt 0 ]; do
  case "$1" in
    --host) HOST="${2:?}"; shift 2 ;;
    --version) WANT="${2:?}"; shift 2 ;;
    -*) die "unknown option $1" ;;
    *) [ -z "$DEB" ] || die "one .deb only"; DEB="$1"; shift ;;
  esac
done
[ -f "$DEB" ] || die "usage: $0 <file.deb> [--host <ssh-host>] [--version X.Y.Z]"
VFILE="$(dirname "$0")/../../VERSION"
[ -n "$WANT" ] || { [ -f "$VFILE" ] && WANT="$(head -1 "$VFILE" | tr -d '\r\n')"; }
[ -n "$WANT" ] || die "no VERSION file here: pass --version"

if [ -n "$HOST" ]; then
  R="$(ssh "$HOST" 'mktemp -d /tmp/qlc-picheck.XXXXXX')" || die "cannot reach $HOST"
  case "$R" in /tmp/qlc-picheck.*) ;; *) die "odd temp dir on $HOST: '$R'" ;; esac
  trap 'ssh "$HOST" "rm -rf $R"' EXIT
  scp -q "$0" "$DEB" "$HOST:$R/" || die "copy to $HOST failed"
  ssh "$HOST" "bash '$R/$(basename "$0")' '$R/$(basename "$DEB")' --version '$WANT'"
  exit $?
fi

command -v dpkg-deb >/dev/null || die "no dpkg-deb here: use --host"
W="$(mktemp -d)"; trap 'rm -rf "$W"' EXIT
FAILS=0
ok()  { echo "ok   $*"; }
bad() { echo "FAIL $*"; FAILS=$((FAILS + 1)); }

mkdir "$W/root"
dpkg-deb -x "$DEB" "$W/root" || die "cannot unpack $DEB"

ver="$(dpkg-deb -f "$DEB" Version)"
arch="$(dpkg-deb -f "$DEB" Architecture)"
case "$ver" in "$WANT+git"*) ok "version $ver" ;; *) bad "version is '$ver', not $WANT" ;; esac
[ "$arch" = arm64 ] && ok "architecture arm64" || bad "architecture is '$arch', not arm64"
case "$(dpkg-deb -f "$DEB" Depends)" in
  *libqt6widgets6*) ok "depends on the system's Qt" ;;
  *) bad "Depends does not name Qt" ;;
esac

LIB="usr/lib/aarch64-linux-gnu"
missing=""
for f in usr/bin/qlcconsole usr/bin/qlcconsole-fixtureeditor \
         usr/share/applications/qlcconsole.desktop \
         usr/share/mime/packages/qlcconsole.xml \
         usr/share/pixmaps/qlcconsole.png \
         etc/udev/rules.d/z65-dmxusb.rules etc/udev/rules.d/z65-anyma-udmx.rules \
         etc/udev/rules.d/z65-fx5-hid.rules etc/udev/rules.d/z65-peperoni.rules; do
  [ -s "$W/root/$f" ] || missing="$missing $f"
done
for p in artnet dmxusb e131 enttecwing hidplugin loopback midiplugin os2l osc peperoni spi udmx wled; do
  [ -s "$W/root/$LIB/qt6/plugins/qlcconsole/lib$p.so" ] || missing="$missing lib$p.so"
done
[ -z "$missing" ] && ok "program, plugins, USB rules, menu entry and icon" || bad "missing:$missing"

n="$(find "$W/root/usr/share/qlcconsole/fixtures" -name '*.qxf' 2>/dev/null | wc -l)"
[ "$n" -gt 1000 ] && ok "$n fixture definitions" || bad "only $n fixture definitions"

if [ "$(dpkg --print-architecture)" = "$arch" ]; then
  mkdir "$W/home"
  out="$(env HOME="$W/home" XDG_CONFIG_HOME="$W/home" XDG_DATA_HOME="$W/home" \
             XDG_CACHE_HOME="$W/home" QT_QPA_PLATFORM=offscreen \
             LD_LIBRARY_PATH="$W/root/$LIB" \
             timeout 60 "$W/root/usr/bin/qlcconsole" --version 2>&1)"
  rc=$?
  case "$rc:$out" in
    0:*"$WANT"*) ok "runs: $(echo "$out" | grep -F "$WANT" | head -1)" ;;
    *) bad "--version (exit $rc): $(echo "$out" | tail -3)" ;;
  esac
else
  echo "skip the app was not run: this machine is $(dpkg --print-architecture) (use --host)"
fi

echo "check-pi-deb: $FAILS failed ($(basename "$DEB"))"
[ "$FAILS" = 0 ]
