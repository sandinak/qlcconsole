#!/bin/bash
# A bench build's identity (docs/dev/BENCH_APP.md), written into its
# Info.plist at install: its own bundle id and name, so macOS keeps it apart
# from /Applications/qlcconsole.app (Finder, the Dock, LaunchServices, its
# Local Network and microphone permissions), and the real app stays the
# default for show files (a bench build's document types rank Alternate).
#
#   bench-plist.sh PLIST BUNDLE_ID BUNDLE_NAME
set -euo pipefail
PLIST="$1"; ID="$2"; NAME="$3"
PB=/usr/libexec/PlistBuddy
[ -f "$PLIST" ] || { echo >&2 "bench-plist.sh: no $PLIST"; exit 1; }
case "$ID" in
  com.bransonmatheson.qlcconsole) echo >&2 "bench-plist.sh: that is the real app's id"; exit 1 ;;
esac
$PB -c "Set :CFBundleIdentifier $ID" "$PLIST"
$PB -c "Set :CFBundleName $NAME" "$PLIST"
$PB -c "Delete :CFBundleDisplayName" "$PLIST" 2>/dev/null || true
$PB -c "Add :CFBundleDisplayName string $NAME" "$PLIST"
i=0
while $PB -c "Print :CFBundleDocumentTypes:$i" "$PLIST" >/dev/null 2>&1; do
  $PB -c "Delete :CFBundleDocumentTypes:$i:LSHandlerRank" "$PLIST" 2>/dev/null || true
  $PB -c "Add :CFBundleDocumentTypes:$i:LSHandlerRank string Alternate" "$PLIST"
  i=$((i + 1))
done
echo "  bench identity: $ID, \"$NAME\""
