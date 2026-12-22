# Heat recorder

Does this Mac slow down from heat during a show, and do the lights suffer? This records it
beside qlcconsole, on any Apple silicon Mac. It needs Apple's command line tools (for
`python3`) and no password. It changes no setting and no output.

## Record a show

1. Quit qlcconsole if it is open.
2. Double-click **Record a show.command**. With more than one qlcconsole in Applications, it
   asks which: type the number and press Return.
3. Wait about 10 seconds while it times the Mac. qlcconsole then opens. Open your show and
   work as usual.
4. Quit qlcconsole when you are done. The Terminal window shows the result.

You can close the Terminal window at any time. qlcconsole and the recorder carry on, and the
result is saved. If the recorder stops, qlcconsole is not affected.

Each run has its own folder in `qlcconsole-heat` in your home folder, named with the date, the
time and the Mac's name. `verdict.txt` in it is the result.

If macOS won't open the file because it came from the internet, run it from Terminal instead:
type `bash`, a space, drag the file into the window, and press Return.

## What the result says

- **HEAT**: whether macOS reported the Mac too hot, and whether a fixed calculation, timed once
  a minute, took over 10% longer than before the app opened. A run under 10 minutes says little.
- **SPEED**: only shown when that calculation was slow while other programs kept the Mac busy.
  That is not a sign of heat; quit what you don't need.
- **LIGHTS**: how many DMX frames were late, and by how much. There are 50 a second.
- **MEMORY**: the app's memory near the start, at the end, and at its highest.

## Look closer, or compare two runs

In Terminal, from this folder:

    python3 heatrec.py summary RUN-FOLDER
    python3 heatrec.py summary RUN-FOLDER --phase show --from 30 --to 60
    python3 heatrec.py compare RUN-FOLDER-1:show RUN-FOLDER-2:show

`python3 heatrec.py --help` has the rest.

## Files and disk space

| File | What | Size |
|---|---|---|
| `heat.csv` | One row every 10 seconds: heat, power, CPU, memory | under 0.1 MB an hour |
| `late.csv` | Every late frame | small |
| `ticks.csv` | The app's timing reports, one every 10 seconds | under 0.1 MB an hour |
| `app.log` | The app's debug log, which the late frames are read from | kept under about 50 MB |

Late frames only appear in the app's debug log, so the launcher turns that on for the run. With
a large show playing nonstop it wrote 114 to 130 MB an hour. The recorder empties the file as
it reads it. If the recorder stops early nothing empties it: about half a gigabyte over four
hours.

The recorder takes about 1% of one core.
