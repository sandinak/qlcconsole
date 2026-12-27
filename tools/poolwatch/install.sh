#!/bin/bash
# Installs the pool's watchdog (poolwatch.py) on the Mac that runs the pool, as a
# LaunchAgent that runs every 15 minutes and at login. Run it again to update.
#
#   tools/poolwatch/install.sh            copy, load, and run it once
#   tools/poolwatch/install.sh --remove   unload it (the files stay)
#
# It runs from a copy under $HOME, so switching branches here can't break it; the
# host lists it uses are origin/main's whenever MAIN_REPO has fetched them.
# Settings are in ~/qlcconsole-tools/poolwatch.conf, read on every run:
#   LINK=       where you answer; put in front of each ask on the /you page
#   UC_RESTART= Macs (names, commas) where a Universal Control that leaked 8 GB is
#               force-stopped, at most hourly; macOS starts it again (empty = off)
#   NA_RESTART= newaudio: restart it when macOS has lost too much of its memory and
#               nothing and nobody uses it, at most every 12 h (empty = off)
#   OWN=        Macs that must never sleep (default ender,newaudio,evoms)
#   TRAVEL=     laptops that leave the house; presleep warns, doesn't fail
#   PEERS=      Macs that check a route for this one (default dink,val)
#               These three let another Mac lead the pool; ender and brm2
#               away: put them in ~/qlcconsole-tools/maint.txt as well.
#   WATCHER=    ssh name of the Linux host that runs quiet-watch.sh (empty = none)
set -eu
HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"; SRC="$(cd "$HERE/../.." && pwd)"
TOOLS="$HOME/qlcconsole-tools"; DEST="$TOOLS/poolwatch"
NAME=org.qlcconsole.poolwatch; PLIST="$HOME/Library/LaunchAgents/$NAME.plist"; DOM="gui/$(id -u)"

if [ "${1:-}" = --remove ]; then
    launchctl bootout "$DOM/$NAME" 2>/dev/null || true
    [ ! -e "$PLIST" ] || mv "$PLIST" "$DEST/"
    echo "poolwatch: unloaded"; exit 0
fi
[ "$(uname -s)" = Darwin ] || { echo >&2 "install.sh: for the Mac that runs the pool"; exit 2; }

/usr/bin/python3 "$HERE/poolwatch.py" --self-test > /dev/null || { echo >&2 "install.sh: the self-test failed, nothing installed"; exit 1; }
mkdir -p "$DEST/tools/poolwatch" "$DEST/platforms/macos" "$HOME/gates" "$HOME/Library/LaunchAgents"
cp "$HERE/poolwatch.py" "$HERE/quiet-watch.sh" "$DEST/tools/poolwatch/"
cp "$SRC"/platforms/macos/gate-{lock,ec2,mem}.sh "$SRC"/platforms/macos/gate-{hosts,linux-hosts}.conf "$DEST/platforms/macos/"
git -C "$SRC" rev-parse --short HEAD > "$DEST/installed-from" 2>/dev/null || true
[ -e "$TOOLS/poolwatch.conf" ] || printf '%s\n' \
    "# The gate pool's watchdog (qlcconsole tools/poolwatch/install.sh says what these are)." \
    "LINK=" "UC_RESTART=" "NA_RESTART=" "WATCHER=" > "$TOOLS/poolwatch.conf"
sed -e "s|@HOME@|$HOME|g" -e "s|@MAIN_REPO@|${MAIN_REPO:-$HOME/git/qlcconsole}|g" "$HERE/$NAME.plist" > "$PLIST.new"
plutil -lint -s "$PLIST.new"
mv "$PLIST.new" "$PLIST"
launchctl bootout "$DOM/$NAME" 2>/dev/null || true
for _ in 1 2 3 4 5; do launchctl bootstrap "$DOM" "$PLIST" 2>/dev/null && break; sleep 1; done
launchctl print "$DOM/$NAME" > /dev/null && echo "poolwatch: installed from $(cat "$DEST/installed-from"), runs now and every 15 min; log ~/gates/watchdog.log"
