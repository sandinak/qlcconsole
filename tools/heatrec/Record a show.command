#!/bin/bash
# Double-click to run qlcconsole with the heat recorder beside it (README.md).
# Optional argument: a show file to open. HEATREC_APP: another copy of the app.
# HEATREC_ARGS: more options for the app.
cd "$(dirname "$0")" || exit 1
rec=$PWD/heatrec.py

finish() { echo; [ -t 0 ] && read -r -p "Press Return to close. " _; exit "$1"; }
app_open() { ps -Axo comm= | grep -qi '/Contents/MacOS/qlcconsole$'; }

echo "qlcconsole with the heat recorder"
echo
if app_open; then
    echo "qlcconsole is already open. Nothing was started."
    echo "Quit it, then double-click this again."
    finish 1
fi

app=$HEATREC_APP
if [ -z "$app" ]; then
    apps=()
    for a in /Applications/qlcconsole*.app "$HOME"/Applications/qlcconsole*.app; do
        [ -d "$a" ] && apps+=("$a")
    done
    if [ ${#apps[@]} -eq 0 ]; then
        echo "There is no qlcconsole in Applications."
        finish 1
    fi
    pick=1
    if [ ${#apps[@]} -gt 1 ]; then
        echo "Which one?"
        for i in "${!apps[@]}"; do
            echo "  $((i + 1))  $(basename "${apps[$i]}" .app), version $(defaults read "${apps[$i]}/Contents/Info" CFBundleShortVersionString 2>/dev/null)"
        done
        read -r -p "Type its number and press Return: " pick
        case "$pick" in ''|*[!0-9]*) pick=0 ;; esac
        if [ "$pick" -lt 1 ] || [ "$pick" -gt ${#apps[@]} ]; then
            echo "That is not one of them. Nothing was started."
            finish 1
        fi
    fi
    app=${apps[$((pick - 1))]}
fi

mac=$(hostname -s | tr -cd 'A-Za-z0-9-')
dir=$HOME/qlcconsole-heat/$(date +%Y-%m-%d-%H%M%S)-$mac
mkdir -p "$dir" || finish 1

echo "Timing this Mac first (about 10 seconds)..."
python3 "$rec" start "$dir" "$app"
for _ in $(seq 60); do
    [ -e "$dir/ready" ] && break
    kill -0 "$(cat "$dir/recorder.pid" 2>/dev/null)" 2>/dev/null || break
    sleep 0.5
done
recording=1
if [ ! -e "$dir/ready" ]; then
    recording=0
    echo "The recorder did not start (see recorder.txt in the folder below). Opening the app without it."
fi

# Through "open": the app belongs to macOS, not to this window or the recorder.
args=()
[ $recording = 1 ] && args+=(-d 0)
[ -n "$1" ] && args+=(-o "$1")
args+=($HEATREC_ARGS)
if app_open; then
    echo "qlcconsole was opened meanwhile. Nothing else was started."
    kill "$(cat "$dir/recorder.pid")" 2>/dev/null
    finish 1
fi
if [ $recording = 1 ]; then
    open --env QLC_TICKLOG=500 --stdout /dev/null --stderr "$dir/app.log" "$app" --args "${args[@]}"
else
    open "$app" --args "${args[@]}"
fi || { echo "The app did not open."; finish 1; }
[ $recording = 1 ] || { echo "Folder: $dir"; finish 1; }

echo
echo "Recording. Open your show and work as usual."
echo "When you quit qlcconsole, the result appears here."
echo "You can close this window: the app and the recorder carry on, and the result"
echo "is saved as verdict.txt in"
echo "  $dir"

pid=$(cat "$dir/recorder.pid")
while kill -0 "$pid" 2>/dev/null; do sleep 1; done
echo
if [ -e "$dir/verdict.txt" ]; then
    cat "$dir/verdict.txt"
else
    echo "The recorder stopped early. The app is not affected. Up to then:"
    python3 "$rec" verdict "$dir"
fi
echo
echo "Everything from this run: $dir"
finish 0
