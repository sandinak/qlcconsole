# A bench build beside the real app

A bench build is a second qlcconsole on the same Mac that shares nothing with
the installed one: the owner keeps designing in `/Applications/qlcconsole.app`
while a test build of a branch sits beside it as
`/Applications/qlcconsole X-Touch bench.app`.

## What is its own

| | Normal build | Bench build (`-DQLC_BENCH_SUFFIX=xtbench -DQLC_BENCH_NAME="X-Touch bench"`) |
|---|---|---|
| QSettings application name | `qlcconsole` | `qlcconsole-xtbench` |
| macOS preferences | `~/Library/Preferences/org.qlcplus.qlcconsole.plist` | `~/Library/Preferences/org.qlcplus.qlcconsole-xtbench.plist` |
| User folder (macOS) | `~/Library/Application Support/qlcconsole` | `~/Library/Application Support/qlcconsole-xtbench` |
| User folder (Linux / Windows) | `~/.qlcconsole` / `%USERPROFILE%\qlcconsole` | `~/.qlcconsole-xtbench` / `%USERPROFILE%\qlcconsole-xtbench` |
| Bundle id | `com.bransonmatheson.qlcconsole` | `com.bransonmatheson.qlcconsole.xtbench` |
| App name | `qlcconsole.app` | `qlcconsole X-Touch bench.app` |
| Title bar | `qlcconsole - show.qlcc` | `qlcconsole (X-Touch bench) - show.qlcc` |

So recent files, board mappings and controller jobs, connections, the
X-Touch's auto-patch, the Board Log path, window layouts, user fixtures and
input profiles, autosave and crash recovery are all the bench app's own. A
setting the bench app changes never reaches the real app, and the other way
round.

Why the settings name and not the bundle id or HOME: QSettings names the
macOS preferences file from the organisation domain and the application name,
never the bundle id (the dev app, `com.bransonmatheson.qlcconsole.dev`, shares
the real app's settings), and CFPreferences ignores `$HOME`. The user folder
follows `$HOME`, but the settings would not.

Also, in a bench build:
- the bundle id differs, so LaunchServices keeps the real app the default for
  `.qlcc` / `.qxw` files (the bench app's document types rank Alternate), and
  macOS asks for Local Network and microphone access for it separately;
- it never checks for or installs updates (a release in its place would be the
  real app again, with the real app's settings);
- it takes nothing in from QLC+ 4 (no settings offer, no merge of QLC+'s user
  folder): it starts empty.

The bench app starts with no input profiles or fixtures of the user's own.
Copy what a bench session needs into its folder, for example the X-Touch's
profile: `~/Library/Application Support/qlcconsole-xtbench/InputProfiles/`.

**One app at a time with the X-Touch plugged in.** CoreMIDI lets both apps
open the board, and both would then drive its displays, lamps and motors.
Quit one before opening the other.

## Building and installing it

    make bench-rc HOSTS="newaudio"                # BENCH=xtbench NAME="X-Touch bench" by default
    make bench-rc HOSTS="local" ARCH=native

`make bench-rc` is `make rc` with `BENCH_SUFFIX`/`BENCH_NAME`:
`package-local.sh` builds HEAD in a detached worktree of its own beside the
build dir (CMake writes `engine/src/qlcconfig.h` into the source tree, so a
bench configure in the checkout would leave its names there for the next
normal build of it), into `~/qlcconsole X-Touch bench.app`; `sign-notarize.sh`
(NOTARIZE=0) signs it with the Developer ID; `install-bench-app.sh` copies it
to `/Applications` on each host.

`install-bench-app.sh` refuses an app named `qlcconsole.app`, an app with the
real bundle id, and one whose binaries do not carry its own settings name. It
only ever replaces an older copy of the same bench app (kept in
`<name>-prev.noindex/`, named by build, where Spotlight doesn't offer it), and fails if `/Applications/qlcconsole.app` changed (inode or
time) during the install. `install-bench-app.sh --selftest` checks all of that
against a scratch folder.

A bench build is never published: `make dmg`, `make beta` and `make release`
build without the option.
