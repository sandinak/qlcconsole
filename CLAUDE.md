# CLAUDE.md

Guidance for working in this repo. This is a **fork of QLC+** (Q Light
Controller Plus), forked at 4.14.2 and **based on QLC+ 4.14.4** since 0.3.1
(upstream fixes are taken in each release and logged in
[docs/dev/UPSTREAM.md](docs/dev/UPSTREAM.md)) — the Qt6 **widgets** desktop UI, not the QML UI. The fork adds
a *programmer-mode* workflow and a dedicated **Build** tab (was Programming) for building
scenes/"looks".

## Branching

`main` is the trunk (GitHub default branch) and the **production** line
(0.6.x: fixes for the show). **`next`** is the coming release (0.7.0: new
features such as X-Touch phase 2), cut from main after 0.6.0 ships. Cut a fix
from `main`, a feature from `next`; main is merged into next after every main
train and **next is never merged into main** (`gitsync.sh` refuses both
wrong ways; docs/dev/RELEASE.md "Release lines"). Merge a branch back with a
local merge commit (`git merge --no-ff`) and push directly — no PRs. Only
commit/merge when the user asks; don't merge speculative or in-progress work.

## Build & run

CMake, out-of-tree in `build/` (Unix Makefiles, Debug). **Qt6 only, 6.8 or
later** (CMake stops with a clear message on anything older). Qt5 support was
dropped in 2026-10; the tag **`qt5-last`** is the last `main` that also built on
Qt5. Homebrew's `qt@5` may still be installed here: pass
`-DCMAKE_PREFIX_PATH=/opt/homebrew/opt/qt6/lib/cmake` if CMake ever picks the
wrong one up.

Before a release — and after any non-trivial change — run `./check-all.sh`.
It builds and runs the full gate as **Qt6, Qt6-Release and Qt6-Werror** in
separate build dirs. The Release leg is not redundant: one shipped bug
(undefined narrowing in `VCXYPadFixture::writeDMX`) only misbehaved under
`-O2` and was invisible to every default-build check.

The gate builds the three legs together (one shared `-j` of performance
cores, fewer when free memory holds fewer compilers at ~1.5 GB each, `GATE_JOBS` to change it; ccache when installed), then runs the
three legs' tests at the same time, splitting the cores between them: each
leg runs (cores − 2) ÷ legs test programs at once, rounded up
(`platforms/linux/unittest.sh`; `QLC_TEST_JOBS` sets the per-leg count), then
runs the wall-clock-sensitive tests listed in
`platforms/linux/unittest-serial.txt` alone at the end. Its last block starts
with `gate=N` (also in `build-gate-logs/summary.txt`, next to each leg's full
log); a skipped leg (no Qt at `QT6_PREFIX` / `brew --prefix qt6`) fails it
unless `ALLOW_SKIP=1`. A test that fails only under load is an isolation bug
to fix; add it to the serial list only if it measures wall-clock time.

**Builds run on the pool, not ender.** Iterate by committing (a WIP is fine)
and running `./check-all.sh --quick --remote auto --rev <SHA>`: the pool
picks the least-loaded Mac (dink, brm, newaudio, ender) and copies the SHA
there. One test dir: `QLC_TEST_ONLY="ui/test/workbench" ./check-all.sh
--quick --remote auto --rev <SHA>`. On ender itself only a tiny incremental
single-target build (`cmake --build build --target X -j2`) runs; a
PreToolUse hook (`~/.claude/hooks/distribute-builds.sh`, decided 2026-11-10)
blocks whole-tree builds, `-j` above 2, `make quick`/`make check` and
`check-all.sh` without `--remote` there, for every session and agent, while a
pool host answers. Undocked (no pool host reachable), ender builds locally.

`--quick` builds one leg -- the Werror leg's configuration (Debug plus the
`-Werror=` set CI fails on), so a new unused variable fails in minutes, not
in the full gate -- and runs only the tests your change touches since
`origin/main` (`QUICK_BASE` to change): the test's own dir, tests that
`#include` a changed header, a plugin's test; everything if CMake files or
the runner changed. **`--strict`** is `--quick` plus the Release leg with the
same tests at -O2 (a use-after-free that Debug's memory hid crashed only
there, 2026-11-13): run it before calling a branch ready and on every merged
train before its full gate. Neither is the gate. **`--shots DIR`** (with
`--remote`) gives the tests `QLC_SHOT_DIR` on the pool host and copies the
PNGs back into DIR -- the one sanctioned way to get UX-review shots; never
hard-code a path in a test or scp from `~/gates`. `GATE_ENV="COURSE_RIG ..."`
forwards such variables.
An agent brief starts from [docs/dev/AGENT_BRIEF.md](docs/dev/AGENT_BRIEF.md),
which says all this in its first lines, not as a later correction.

**Gate cadence** (adopted 2026-11-07: velocity per change, diligence per
release):

| When | What |
|---|---|
| each change / branch | `--quick` to iterate; `--strict` once before it is ready (both on the pool) |
| merging to main | branches go into a train (below); `--strict` on the merged train (catches merge-only breaks and -O2/-Werror ones), then **one full gate** on the train's SHA (`gate=0` + `linux=0`), then `tools/gitsync.sh push-main <SHA>`. A failure's test names the branch; if it doesn't, gate the suspects in parallel |
| a lone hotfix | its own full gate |
| every push to main | CI: macOS, Linux, coverage, Windows; a red Windows run blocks the next merge |
| a release | the full matrix: Windows box, Pi, a spread of Qt versions, clean-machine DMG, `make perf` once, notarize (docs/dev/RELEASE.md) |

Train at least daily, so quick-only branches don't sit unmerged.

**Merging a train** (decided 2026-11-13 after a day of hand-resolved
conflicts): `tools/gitsync.sh fetch` first (never trust a clone's
`origin/main`: a push to a URL leaves it stale). `CHANGELOG.md` and
`docs/dev/TEST_MAP.md` merge with git's union driver (`.gitattributes`), so
their lists no longer conflict; a branch's new TEST_MAP rows say `| Mnew |`
and the train runs `tools/test-map-ids.py assign` once and commits it (the
gate's `check` fails a duplicate id). Any other conflict: `tools/merge-check.py
resolve FILE...` takes both sides of a "both added here" hunk and leaves real
ones to you -- never strip markers with sed. `tools/merge-check.py check`
(the `tools/githooks` pre-commit hook runs it: `git config core.hooksPath
tools/githooks`) refuses conflict markers and a C/C++ file whose braces
stopped balancing. Push with `tools/gitsync.sh push-main <SHA>`: it refuses
without that SHA's `gate=0 … linux=0` pool line, on a stale or non-fast-forward
main, or an empty SHA, goes over port 443 when 22 fails, and fetches after.

Tests never touch the real screen: every test.sh and every test program
(`engine/test/common/testguard.cpp`, linked into each by the top-level
CMakeLists) force `QT_QPA_PLATFORM=offscreen`, and on macOS a crashing test
exits with no "quit unexpectedly" dialog; `platforms/linux/check-test-guard.sh`
fails the gate on a test without the guard. `platforms/linux/check-private-public.sh` fails it on a test whose `#define private public` sits in front of a standard/Qt header or a project header that first pulls in a standard one (libstdc++ rejects that; it broke Windows CI): include `engine/test/common/stdprelude.h` above the define, or use a `friend`. Opt out only on purpose:
`QLC_TEST_REAL_SCREEN=1` (+ `QT_QPA_PLATFORM=cocoa`); `QLC_TEST_CRASH_REPORTS=1`
keeps crash reports. Tests never draw on the GPU either (`RhiRaster::available()`
is false in a test program): on macOS 27 each new peak of concurrent Metal
test processes grew WindowServer for good, gate after gate (2026-11-28).
`QLC_TEST_GPU=1` (+ the test's own `QLC_RIG_GPU=1`) runs the GPU checks on
purpose, as CI's GPU step does.

**The gate pool** runs the full gate of a *committed* SHA on whichever Mac is
idle: `./check-all.sh --remote auto [--rev SHA]` (= `make pool`;
`platforms/macos/gate-pool.sh`, hosts in `platforms/macos/gate-hosts.conf`:
ender local, newaudio, dink, val). `auto` skips hosts that are unreachable,
lack their Qt, already run a gate, or are LOW MEMORY (swap over half the RAM,
`GATE_POOL_SWAP_PCT`; on macOS 27 swap a build pushes out is never given back,
so only a reboot clears it -- ender locked up twice that way, 2026-11-30), and weighs load over perf cores by the
host's typical gate time; nothing free → it WAITS and, every poll (30 s), looks at all hosts again and takes the first that frees ("moved from X to Y"); waiting runs queue in `~/gates-queue/`: a freed host goes to the oldest run that can use it (its hosts are in `~/gates-queue.hosts/`), dead ones ignored. Hosts flagged `nice` in the conf (dink, val, brm, brm2: someone's own Macs) run the whole gate at `nice -n 20`. `--remote NAME` picks one and waits for it;
`make pool-status` shows what auto sees, Linux and Pi too. One gate per host: it takes the
host's `~/gates/.gatelock` first (`platforms/macos/gate-lock.sh`) and
*waits* ("waiting for val: gate <sha> running since 11:51") while another
gate's lock, live `*.running` marker or an agent's `.vallock` holds it; a
holder whose gate is dead or over 2 h old is cleared. It `git archive`s the SHA to
`~/gates/<sha>-<time>` there (never the host's own checkout), runs detached
(survives ssh drops), streams progress, removes the copy, and keeps
`~/gates/<id>.log` + `.summary.txt` (+ `.logs/` on failure). Every gate's
result line names where and with what it ran — **`gate=N host=NAME qt=6.x.y
rev=SHA linux=0 linux_qt=6.8.2`** — so read the host and Qt, not just `gate=0`;
then push that exact SHA: `git push origin <sha>:main`. Host notes: memory
`remote-gate-hosts`.

**Linux and the Pi for `--quick`/`--strict`**: `--remote linux` (or `pi`)
runs the selected tests there (Ninja, GCC, Debug; strict adds Release), with
that host's lock and the same result line; `--remote auto` overflows to the
Linux host when every Mac is busy, never to the Pi (slow, by name only).
`--status` lists them. dink is the bench Mac: by name only, never auto.
docs/dev/RELEASE.md "Linux and the Pi".

**The Linux leg** (`platforms/macos/gate-linux.sh`, started by the pool beside
the Mac's gate, so it is off the critical path): the same SHA is `git
archive`d to `~/gates/lx-<sha>…` on a Linux build host (listed in
`platforms/macos/gate-linux-hosts.conf`, `GATE_LINUX_HOST=user@ip` overrides
with one; first reachable host with the toolchain and a free lock, else the
gates wait in FIFO order for whichever frees first: GCC 14, Qt 6.8.2 — what
CI's Linux job uses; memory `linux-build-host`), configured and built as CI does (Ninja, Release,
ccache, Linux's own `-Werror`), and `unittest.sh` runs offscreen with the same
"every program ran" count. It takes that host's `~/gates/.gatelock` like any
gate (one at a time; waits) and its result is the `linux=N linux_qt=` part of
the line: **`gate=0` needs it green**. Host unreachable → `linux=99`, gate=1,
unless `ALLOW_SKIP=1` (`linux=skipped`, said in the summary). `--quick`,
`--leg` and `GATE_LINUX=off` don't run it (not gates). It exists because a
missing `<climits>` and a `QPointer` of a forward-declared type passed the Mac
gate and broke Linux CI. A killed pool call leaves the Linux leg's own
`~/gates/lx-….summary.txt` on that host.

**Orphan cleanup**: every pool run (its host probe and each lock attempt,
`gl_reap` in `gate-lock.sh`) kills a `*_test` process of the user whose
executable is under `~/gates/<id>/`, whose gate `<id>` is dead (its `.pid` not
running) and that is over 1 h old (`GL_REAP_AGE`); nothing else, never the app
or a running gate's tests. Each kill is a line in that host's
`~/gates/cleanup.log`. Both are covered by `gate-lock.sh --self-test`.

CI (`.github/workflows/build.yml`) runs macOS + Linux + Linux-coverage on every
push. It had never executed before 2026-08-25; if runs stop appearing, check
Settings → Actions → General rather than assuming the workflow is wrong.

There is a second machine, **`ender`** (SSH, 14-core Mac, Qt6 only, repo at
`~/git/qlcconsole`), on the `172.18.2.0/24` show VLAN via `vlan0`. It's the
only place DMX output can be verified on real network hardware — see
docs/project/DONE.md 2026-08-25 for the soak/throughput harnesses. Note `cmake` isn't on the
non-interactive `PATH` there; prefix with `export PATH=/opt/homebrew/bin:$PATH`.

```sh
# Reconfigure only when CMakeLists/sources are added or removed:
cmake -S . -B build

# Build + test: on the pool (see "Builds run on the pool" above).
./check-all.sh --quick --remote auto --rev "$(git rev-parse HEAD)"
# Before calling it ready (Werror + Release, the touched tests in both):
./check-all.sh --strict --remote auto --rev "$(git rev-parse HEAD)"
# UX shots back from the pool:
QLC_TEST_ONLY="ui/test/foo" ./check-all.sh --quick --shots shots/after --remote auto --rev <SHA>

# A local incremental build is only for a single target on a Mac that is
# not a shared agent host (on ender the hook allows -j2 at most):
cmake --build build --target qlcconsole -j2

# Run. ALWAYS pass -o to open a workspace; positional args are ignored and
# can overwrite the .qxw with an empty file (see memory: qlcplus-cli).
build/main/qlcconsole -o test-workspaces/surfacetesting.qxw
```

`make` shortcuts from the repo root (`make help` lists them):

- **`make test`** — incremental build in `build-dev/` (RelWithDebInfo,
  Homebrew Qt) installed as `~/Applications/qlcconsole-dev.app`: ad-hoc
  signed, its own bundle id (`…qlcconsole.dev`, "qlcconsole (dev)"), opens
  from Finder/Spotlight or `…/Contents/MacOS/qlcconsole -o show.qlcc`. It runs
  **no unit tests** (that's `make check` = `./check-all.sh`). `make run
  SHOW=path` builds and launches with `-o`. Settings are shared with the
  release app (QSettings `org.qlcplus.qlcconsole`).
- **`make rc HOSTS="dink kronk local"`** — a **test** build for our own
  Macs: HEAD (committed, holding a freshly fetched origin/main) built,
  Developer ID signed, **not notarized**, installed as
  `/Applications/qlcconsole.app` on each host over ssh (old one →
  `qlcconsole-prev.noindex/`, which Spotlight skips;
  refuses while it runs there). Testing never waits on Apple: a copy over
  ssh has no quarantine flag. `make install-test HOSTS=…` re-installs the
  current `~/qlcconsole.app`. Publishes nothing.
- **`make dmg`** — `platforms/macos/make-release.sh`: the signed,
  notarized, stapled universal DMG of a committed HEAD into `dist/` (+
  `dist/SHA256SUMS`); replaces `~/qlcconsole.app` (old one →
  `~/qlcconsole-prev.noindex/`). Publishes nothing. No tests, ccache, kept build dir;
  `make dmg ARCH=native` = arm64-only DMG for our own Macs, never a release.
  Notarization submits and then polls (`platforms/macos/notarize-lib.sh`;
  notarytool's own `--wait` crashed twice): a crash or blip is ridden out, a
  stopped run resumes with `NZ_SUBMISSION_APP=<id>`, and a keychain profile
  that has gone stops it before anything is uploaded, with the fix. A DMG is
  for publishing; to test, `make rc`.
- **`make beta` / `make release` / `make attach` are PUBLIC**
  (`platforms/macos/publish.sh`): gate + `make dmg` + push tag `v<VERSION>` +
  a GitHub pre-release ("Show Tree X (beta)") or full release, DMG +
  SHA256SUMS verified by download; `attach` adds CI's files. Never run them
  unasked; `DRYRUN=1` is safe, `DRAFT=1` leaves a non-public draft. REST
  only (`gh api`), not `gh release` (GraphQL limits). See docs/dev/RELEASE.md.

- App binary: `build/main/qlcconsole` (arm64 Mach-O; renamed from `qlcplus` in
  the qlcconsole rebrand — launcher/fixtureeditor binaries are
  `qlcconsole-launcher` / `qlcconsole-fixtureeditor`).
- Test workspace: `test-workspaces/surfacetesting.qxw` — reuse it across
  iterations; don't rebuild fixtures/scenes/chasers from scratch (see memory:
  test-workspace). Other dev/test `.qxw` files live alongside it in
  `test-workspaces/`; `resources/samples/Sample.qxw` is a separate, real
  bundled app resource and stays where it is.
- `qmlui` is OFF; ignore `qmlui/` for this work.

## Architecture (where things live)

QLC+ splits into an **engine** (no UI) and a Qt widgets **ui** layer.

- `engine/src/` — Doc, Fixture, FixtureGroup, Scene, Chaser, Collection, EFX,
  function model + DMX. Pure logic; serializes to/from `.qxw` XML.
- `ui/src/` — Qt widgets: Fixture Manager, Function Manager, the Build
  tab, consoles, editors.
- `main/`, `launcher/`, `fixtureeditor/`, `plugins/`, `webaccess/` — entry
  points and peripheral apps; rarely touched for this work.

### Fork hotspots

- **`engine/src/programmercontroller.{h,cpp}`** — all programmer-mode logic
  (palettes, group scenes, Save workflow). `Doc` has *thin forwarders* only;
  put new programmer/palette/group logic HERE, not in Doc (memory:
  programmer-controller).
- **`ui/src/programmingmanager.{h,cpp}`** — the **Build** top-level tab (it
  was "Programming"; the class kept its name): the navigator by section
  (Palettes | Effects | Scenes, groups & fixtures under each) and the
  toolbar. Build ▸ Scenes is `ui/src/programmingoutline.{h,cpp}` in
  Navigator mode (docs/design/WORKFLOW_DESIGN.md §3.3).
- **`ui/src/workbench.{h,cpp}`, `ui/src/workbenchstack.{h,cpp}`** — the
  Workbench: a self-contained widget (header, layer rows = the outline in
  Stack mode, + Scene / + EFX / + RGB Matrix, editor pane with the Look
  Editor / channel console / stock editors, live preview, ↩) over a
  `WorkbenchStack` back end (`FunctionStack`: scenes, collections, chasers;
  `TreeCueStack` in `ui/src/treecuestack.*`: a Show Tree cue, every edit a
  tree step -- not `CueStack`, which is the engine's Simple Desk class).
  Collection edits are `PaletteOps::functionStep` steps on the shared
  history. The Show Tree docks Build's Workbench in place of its page
  (`ui/src/showtreeworkbench.cpp`, `ProgrammingManager::lendWorkbench()`).
- **`ui/src/fixturemanager.{h,cpp}`** — Fixture Manager: fixture-group folders,
  empty-group creation, the head-layout grid editor (drag fixtures onto cells,
  add a group as a block, move a sub-group as a unit).
- **`engine/src/fixturegroup.{h,cpp}`** — `FixtureGroup` model: `path` (folders),
  head layout, sub-group tagging (+XML).

### Conventions

- **Every measurement follows Settings ▸ Appearance ▸ Units. No exceptions.** Any length a
  person reads or types (heights, distances, sizes, offsets, throws, trims,
  in any dialog, field, label, tooltip, menu text, report, CSV, web page or
  voice line) is shown and parsed through `MeasurementUnits` in
  `MeasurementUnits::preferredLength()`: fields are `LengthSpinBox` /
  `MeasurementEdit`, text is `MeasurementUnits::formatLength()`. Never a bare
  `QInputDialog::getDouble`, never a hard-coded "m", "mm", "metres" or "ft" in
  a string, never `MonitorProperties::gridUnits()` to pick the display unit
  (that is the grid's spacing only). Storage stays millimetres. The product
  default is feet and inches. `units_test` in the gate enforces this.
- **Set the intent, not the channel** (decided 2026-12-27, UX-87). A cue,
  layer or effect asks what a person wants to see (a colour, a level, a
  strobe, an aim); the app picks each light's channels, its own strobe where
  it has one, by level where it hasn't. Never add a row or a palette type for
  a channel; a value an old show set on one keeps its row so it can be
  cleared.
- Scene/collection names follow `SS-PP.II-Description`; when duplicating, learn
  the pattern from siblings — don't hard-code (memory: show-naming-convention).
- Match surrounding QLC+ style (it's stock Qt6/C++; existing files set the bar
  for naming, comment density, license header).
- Engine code touched by live preview must be thread-safe: `Scene::write`
  fader-map build is guarded with `m_valueListMutex` (race vs `resetRuntime`).

## Direction

[docs/project/STRATEGY.md](docs/project/STRATEGY.md) (adopted 2026-10-28)
says what qlcconsole is, the roadmap as adopted (0.3.1 polish and the
classroom, 0.4 run the show, 0.5 the show explains itself; all shipped) and
the guardrails every change follows. The live roadmap, by release line
(0.6.x on main, 0.7 on next, later), is "The roadmap at a glance" at the top
of docs/project/TODO.md:

- A feature attaches to an existing model (Show Tree, Build/Workbench,
  venues, focus calls, Show Status, controller schemes); a new top-level
  model, tab or playback path needs an explicit yes.
- It ships with help, a course note where it applies, tests in the gate and
  a CHANGELOG line; a candidate gets an ROI line before it's built.
- The menu-item count stays flat or falls; upstream intake is logged in
  [docs/dev/UPSTREAM.md](docs/dev/UPSTREAM.md); the full gate holds to its
  time budget (about 15 min; a new test over 10 s needs a reason).
- **Not built:** Ableton Link, NDI/pixel mapping, an audio engine, OSCQuery,
  multi-user editing, QLC+ 5 parity work, relative/multiply layers.
- Never call QLC+ 4.x abandoned: it is in maintenance upstream.

## Performance

Keeping the engine as fast as it is, or faster, is part of every change
([docs/performance.md](docs/performance.md#keeping-it-fast)). The full
guard, `make perf` (~9 min, Release engine in `build-perf/` vs this
machine's baseline in `docs/perf-data/`; `perf=1` is a regression), runs
**once per release**, on a quiet machine, as a step of cutting it
(docs/dev/RELEASE.md) — not per change (decided 2026-10-30: per-change runs
on a busy machine were noise). A regression it finds is bisected across
that release's merges and fixed before the release. Per change, the gate's
`hotpath_test` still runs; a change that should make a hot path faster may
show its own numbers, but none are required.
Every guard run also adds rows to `docs/perf-data/history.csv` (kind perf / record /
nightly; `make perf-history-commit` commits it, never pushes) and
`plot.py trends` charts it: [Performance over time](docs/performance.md#performance-over-time).
A measurable slowdown is a bug. A baseline is rebased only on purpose
(`make perf-record`), with the reason in the commit.

## TODO / status

Project tracking lives in `docs/project/`: `TODO.md` (the roadmap at a
glance on top, then open work grouped by release line), `DONE.md` (the detailed log), `STRATEGY.md`.
Update TODO.md as features land (commits often say "TODO: … done"). Design
notes are in `docs/design/`, developer docs (RELEASE, TEST_MAP,
TEST_MATRIX, UPSTREAM) in `docs/dev/`, fork-only dev scripts in `tools/`.

## Memory

Persistent notes live under
`~/.claude/projects/-Users-branson-git-qlcconsole/memory/` (indexed by `MEMORY.md`).
Check there for workflow conventions before re-deriving them.
