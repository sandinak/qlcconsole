# Release process

qlcconsole releases are published to
[GitHub Releases](https://github.com/sandinak/qlcconsole/releases):

- **macOS** — a universal DMG (Apple silicon + Intel, macOS 12+), built,
  Developer ID signed and notarized **locally** by `make beta` /
  `make release` (`platforms/macos/publish.sh`).
- **Windows** — the NSIS installer (`…-win64-setup.exe`; per user, no admin) and the MSI for school IT (`…-win64.msi`, same CI job) built by CI's
  `build-windows` job. Not code-signed.
- **Linux** — the x86_64 AppImage built by CI's `build-linux` job
  (`build-v4`), in a RHEL 9 compatible container so it runs on RHEL, Rocky
  and Alma 9 and later, Fedora, and Ubuntu 22.04 and later.
- **Raspberry Pi (arm64)** — a `.deb` built on the Pi 5 by
  `platforms/linux/make-pi-deb.sh --remote rpi5` (recipe and install check in
  [RASPI.md](RASPI.md)): `make pi`. **Internal**: built and checked with
  every release, never published until the owner says so (2026-12-23);
  `make attach` refuses it. A .deb, since the Pi's apt carries Qt 6.8.2.

The Windows and Linux files are downloaded from the CI run of the release
commit and attached afterwards with `make attach` (step 5 below).

## Two independent version numbers

This repo tracks two separate version numbers on purpose — don't confuse
them:

1. **`VERSION` (repo root)** — the qlcconsole release number, e.g. `0.1.0`.
   Bumped manually, once per release. This is what gets tagged (`v0.1.0`)
   and what shows up in the GitHub Release title and the DMG volume label.
2. **`APPVERSION`** (computed in [`variables.cmake`](../../variables.cmake), shown
   in the About box and `--version`) — `<QLC_BASE_VERSION>+qlcconsole.<N>`,
   e.g. `4.14.4+qlcconsole.2390`, where `N` is the git commit count since
   the original `QLC+_4.14.2` fork point (still counted from there when the
   base moves, so it never goes backwards). This is fully automatic; you
   never edit it directly. `QLC_BASE_VERSION` (4.14.4 since 0.4.0) only
   changes when an upstream intake takes in a newer QLC+ release
   ([UPSTREAM.md](UPSTREAM.md)) — that's a deliberate, separate
   decision from cutting a qlcconsole release, so it's not tied to bumping
   `VERSION`.

In short: `VERSION` answers "what qlcconsole release is this," `APPVERSION`
answers "what's actually in the binary and what QLC+ base is it built on."
A release's notes should mention both.

**`VERSION` is what a show's `MinVersion` is checked against** (board Q419 C,
[HAZARD_WORKFLOW.md](../design/HAZARD_WORKFLOW.md)). A show whose root names
a `MinVersion` above this build's `VERSION` -- or one it can't read -- is
refused, fail-closed; build ids (`APPVERSION`) play no part. Two
consequences:

- **RCs and dev builds before the bump.** A build whose `VERSION` still says
  the last release (0.5.2) refuses a show that a build already bumped (an
  RC at 0.5.3) wrote with `MinVersion="0.5.3"`: "needs qlcconsole 0.5.3 or
  later; this is 0.5.2". That is the safe direction. Bump `VERSION` at the
  start of a cycle when RCs will trade show files with each other.
- **What a build writes.** A show on the newer root writes the release that
  first reads it (0.5.3), but never above the writer's own `VERSION`, so a
  build always opens what it wrote. A `-rc1` suffix is allowed and ignored
  in the comparison.

## make targets

From the repo root (`make help` for the details). The first four stay on
this Mac; **`make beta`, `make release` and `make attach` are public**.

- `make test` — builds the checkout (`build-dev/`, Homebrew Qt) and installs
  `~/Applications/qlcconsole-dev.app`, ad-hoc signed, for running on this Mac.
  Not a release, not distributable, and it runs no unit tests (`make check`).
- `make run SHOW=…` — `make test`, then launch it with `-o SHOW`.
- `make check` — `./check-all.sh`, the unit-test gate. `make quick` / `make strict`
  are its partial runs (one leg with the -Werror set; `strict` adds the
  Release leg); on ender, run them through the pool (`--remote`).
- `make rc HOSTS="dink evoms local"` — a **test build**, not a release:
  `platforms/macos/make-rc.sh` checks the tree is committed and holds
  origin/main as GitHub has it now (`tools/gitsync.sh fetch`; `ALLOW_BEHIND=1`
  overrides), builds the app (`package-local.sh` with `NO_DMG=1`; `ARCH=native`
  for arm64 only), signs it with the Developer ID (`NOTARIZE=0
  sign-notarize.sh`: steps 0-3, no Apple round trip) and installs it as
  `/Applications/qlcconsole.app` on each host (`install-test-app.sh`: ditto zip
  over ssh, codesign verified there, the old one kept as
  `/Applications/qlcconsole-prev.noindex/qlcconsole-<build>.app.prev`, refused while qlcconsole runs there).
  A host is a `gate-hosts.conf` name, an ssh destination, or `local`. Not
  notarized and never published: a copy over ssh carries no quarantine flag,
  so Gatekeeper never looks at it. `make install-test HOSTS=…` installs the
  current `~/qlcconsole.app` again (another Mac, after a reboot).
- `make bench-rc HOSTS=…` — a **bench build** of HEAD installed BESIDE the
  real app, as `/Applications/qlcconsole X-Touch bench.app`, with its own
  settings, user folder, bundle id and name (`-DQLC_BENCH_SUFFIX`;
  [BENCH_APP.md](BENCH_APP.md)). It never touches `qlcconsole.app`.
- `make dmg` — `platforms/macos/make-release.sh`: `package-local.sh` +
  `sign-notarize.sh` on a committed HEAD, then `dist/SHA256SUMS` and a
  Gatekeeper check. It **replaces `~/qlcconsole.app`**, keeping the old one
  as `~/qlcconsole-prev.noindex/qlcconsole-<build>.app.prev`, and leaves `/Applications` alone (open the DMG
  and drag to update that one). No gate, no tag, nothing published. The DMG
  is made without driving Finder (`create-dmg --skip-jenkins`: a plain
  window, no background layout); `DMG_FINDER=1` brings back the laid-out
  window, at the cost of an AppleScript opening the volume on the screen.
  It ends with the pre-release check of the new DMG (below), and fails if
  that fails; `RELEASE_CHECK=0` skips it.
  **Notarization** (`platforms/macos/notarize-lib.sh`, sourced by
  `sign-notarize.sh`) submits without `--wait` and polls `notarytool info`
  itself: `notarytool submit --wait` died with a Bus error twice on
  2026-11-13 and the RC was finished by hand. A crashed submit is retried, a
  failed poll is retried (10 in a row before it gives up), and the
  submission id is printed and kept in `/private/tmp/qlc-notarize/app.submission`:
  after a stop, `NZ_SUBMISSION_APP=<id> make dmg` waits on that submission
  instead of uploading again. **Resubmit:** a submission still "In
  Progress" after `NZ_RESUBMIT_AFTER` seconds (default 1200; 0 = never;
  `NZ_RESUBMITS`, default 1, how many times) is submitted again and both ids
  are polled (2026-11-18: Apple left one DMG 90 min while a resubmission
  passed in 1 min). The first to be Accepted wins; Invalid on either stops
  with its log. `platforms/macos/notarize-lib.sh --self-test` runs it all on a
  fake `notarytool` (not part of the gate: run it after touching the file).
  The `qlc-notary` profile is checked before
  anything is signed or uploaded, and its loss is explained (it has come
  back by itself once the Mac was docked; otherwise `xcrun notarytool
  store-credentials`, which needs Branson's app-specific password).
  **Testing never waits on this**: `make rc`.
  **Why it is fast now:** it builds only what ships (`-DQLC_NO_TESTS=ON`:
  none of the ~245 test programs; the gate and `check-all.sh` still build
  them), through ccache for both slices, in a build dir that lasts between
  runs (`/Volumes/Ext/build/<checkout>-universal` while ender's work drive
  is mounted, else `<repo>/build-universal`; `BUILD_DIR=` overrides). A
  repeat run compiles what the commits since changed and re-links, then
  signs and notarizes. It is still built from the committed HEAD (the
  clean-tree check stands). `NO_CCACHE=1` turns ccache off.
- `make dmg ARCH=native` — the same, arm64 only (no x86_64 slice), for
  installing on our own Apple silicon Macs: about half the compile.
  Signed and notarized, but named
  `qlcconsole-<VERSION>-arm64-native-<date>-<rev>.dmg` (volume "qlcconsole
  <VERSION> (arm64 only)"); the universal pre-release check is skipped, and
  `publish.sh` refuses any DMG not named `-universal-`. Releases, `make beta`
  and `make release` are always universal.
- **ccache on ender** lives on the work drive, `/Volumes/Ext/ccache`
  (`max_size = 100G`), while that drive is mounted, and falls back to the
  internal `~/Library/Caches/ccache` (20 GB) when ender is undocked, so an
  undocked build is colder, never broken. `platforms/macos/ccache-env.sh`
  (sourced by `check-all.sh`, `dev-app.sh`/`make test` and `package-local.sh`)
  picks it: the directory must exist and take a written file; an exported
  `CCACHE_DIR` wins. Other Macs have no such directory and keep their own
  caches (gate hosts included).
- `make release-check` — the pre-release check of the newest `dist/*.dmg`
  (`DMG=…` for another, `HOST=<ssh-host>` to run it on another Mac,
  `WAIVE=id,…`); see [Pre-release checks](#pre-release-checks). `make dmg`
  runs it at the end by itself.
- `make beta` — **public**: a GitHub **pre-release** (the updater's
  Pre-release channel), titled "Show Tree <VERSION> (beta)".
- `make release` — **public**: a full GitHub release (Stable channel: every
  user is offered it), titled "qlcconsole <VERSION>".
- `make attach FILES="…"` — **public**: add files (CI's Windows installer
  and AppImage; it refuses the Pi .deb) to the v<VERSION> release, and their lines to its
  `SHA256SUMS` (re-uploaded). Asks you to type `attach`.

`make beta` and `make release` run `platforms/macos/publish.sh`:

1. Pre-flight, all read-only, and it refuses on any of: uncommitted
   changes to tracked files (`test-workspaces/` aside); HEAD on no origin
   branch (push first); tag `v<VERSION>` already on origin or with a GitHub
   release (unless `REPLACE=1`); no or an empty `## [<VERSION>]` CHANGELOG
   section; no signing identity / notary profile; `~/qlcconsole.app`
   running. A section still dated `Unreleased` is a warning.
2. Shows the plan and the full release notes — a short install header,
   then the CHANGELOG section verbatim — and asks you to type `publish`
   (with `REPLACE=1`, `replace v<VERSION>` first). `DRYRUN=1` stops here.
3. The test gate: `./check-all.sh` on a `git archive` copy of HEAD in
   `$TMPDIR`, deleted afterwards pass or fail (three full builds; the disk
   has filled before). `SKIP_GATE=1` skips it.
4. `make dmg` (or `DMG=dist/….dmg`: an already-built, stapled DMG of HEAD).
5. With `REPLACE=1`, only now deletes the old release and tag. Tags HEAD
   `v<VERSION>` (annotated, message = the title) and pushes the tag.
6. Creates the release as a **draft** (not public), uploads the DMG and
   `SHA256SUMS`, downloads both back from GitHub and checks the DMG against
   `SHA256SUMS`; then makes it public and prints its URL. (`DRAFT=1` stops
   at the draft — for testing the script.)

If it fails after the tag push, it says what exists and how to clean up;
running again with `REPLACE=1` is the usual fix. `TITLE=`, `INTRO=` (the
notes' first line) and `NOTES_FILE=` override the defaults.

It uses only GitHub's REST API (`gh api`). `gh release create` once failed
with "GraphQL: API rate limit already exceeded" while REST had quota.

`./release.sh` still works and runs the same script (`PRERELEASE=1
./release.sh` = `make beta`; `./release.sh attach …` = `make attach`).

The scripts build the checkout they're in, so a worktree releases itself.

## Cutting a release

Prerequisites (one-time, per machine that releases; done on `ender`
2026-10-15 -- a Developer ID certificate made in Xcode → Settings → Accounts →
Manage Certificates, and `xcrun notarytool store-credentials qlc-notary
--apple-id <Apple ID> --team-id B4N7HJ7VZ6` with an app-specific password):
- A **Developer ID Application** certificate in your login keychain.
- A `notarytool` keychain profile named `qlc-notary` (see
  `platforms/macos/sign-notarize.sh` for how it's used;
  `xcrun notarytool store-credentials qlc-notary` to (re)create it).
- `gh` (GitHub CLI), authenticated (`gh auth status`).
- For the **universal** build (Apple silicon + Intel, the default):
  - the official universal Qt, from aqt, at `~/Qt-aqt/6.9.3/macos`
    (`QTDIR` to put it elsewhere):
    `python3 -m venv /tmp/aqt && /tmp/aqt/bin/pip install aqtinstall &&
    /tmp/aqt/bin/aqt install-qt mac desktop 6.9.3 clang_64 -O ~/Qt-aqt -m
    qt3d qtimageformats qtmultimedia qtserialport qtwebsockets qtshadertools`
    -- Homebrew's Qt is this Mac's arch only;
  - the plugins' libraries (libusb, libftdi, fftw, libsndfile with MP3 via
    mpg123 + LAME) built universal into `~/unideps`:
    `platforms/macos/universal-deps.sh` (rerun it after a change there:
    delete `~/unideps` first, or a stale libsndfile without MP3 stays);
    `lame` (`brew install lame`) for the decode check below.

  `UNIVERSAL=0 platforms/macos/package-local.sh` is the old Homebrew build,
  for this Mac's arch only. `bundlefix.py` copies every framework or library
  a bundled plugin links to, including an `@rpath/QtSvg.framework` that
  Homebrew Qt 6.12's svg plugins name but nothing else in the app does
  (it is looked up in the plugin's rpaths and `$QTDIR/lib`), and fails the
  build if any reference still points outside the bundle.
  `platforms/macos/bundlefix-selftest.sh` checks that on a fake tree (needs
  clang; not part of the gate). The universal build has no OLA plugin
  (Homebrew's OLA is single-arch).

Steps:

0. Run `./check-all.sh` — the full test gate: Qt6 Debug, Release (one
   shipped bug only showed at -O2) and warnings-as-errors. Then, on the
   release commit itself (after step 3's commit), `make perf`: the
   performance guard against this Mac's baseline, about 9 minutes on an
   idle machine. `make beta` / `make release` refuse to publish without
   `perf=0` for HEAD in `build-perf/guard-result.txt` (`PERF_WAIVE="reason"`
   publishes anyway; say why in the notes). A regression is a release bug.
   Any quiet pool Mac with its own baseline can answer instead: `make
   perf-remote HOST=newaudio` runs the same guard there on HEAD and brings
   back `build-perf/guard-result-newaudio.txt`, which the release accepts
   (decided 2026-12-20: ender kept the light real-time loads on its
   efficiency cores at any priority and failed 0.6.0, which was faster
   than the baseline's commit side by side). Baselines today: ender
   (`macos-apple-m4-max-10p4e`) and newaudio (`macos-apple-m4-pro-8p4e`),
   both from 166783e67. A Mac with none: `make perf-record` on the commit
   in ender's baseline's `# rev:` line, then commit the file with the reason.
   Then `make perf-history-commit` (merges the nightly's rows into
   `docs/perf-data/history.csv` and commits that file; it never pushes) and
   `python3 -I tools/perf/plot.py trends` for the charts
   ([docs/performance.md](../performance.md#performance-over-time)).
   If the release moves the envelope (a faster engine, or a slowdown taken
   on purpose), rerun the sweeps and update
   [docs/performance.md](../performance.md#keeping-it-fast) as it says.
1. Bump `VERSION` to the new release number. Bring the fixture
   library up to date: `tools/sync-fixtures.py` (upstream definitions,
   see [UPSTREAM.md](UPSTREAM.md) step 5; log it there and credit "N
   definitions from QLC+ upstream" in the CHANGELOG). Refresh the
   translation catalogues: `make translations` (`./translate.sh update`:
   lupdate over every `.ts`, the app's with the engine's strings too;
   qmlui is skipped). It translates nothing: new strings arrive
   unfinished and show in English until a translator fills them in.
   lupdate needs Qt's `lupdate` on `PATH` (Homebrew: `/opt/homebrew/bin`)
   and prints "tr() cannot be called without context" warnings for the
   engine's free functions; they are old and harmless. A reworded source
   string arrives as a new unfinished entry with an `<oldsource>` note and
   an empty translation, and the old entry goes obsolete: never a carried-over
   translation (check: no `<oldsource>` message with a filled, finished
   translation that is new in the diff). Expect every catalogue to change
   by line numbers alone. Commit the `.ts` files on their own.
   The fixture sync and the catalogue refresh do not depend on the version
   bump, so they can be done on a branch ahead of the freeze (once, a few
   days early); the merge at the freeze then carries them.
   Record what this release promises to the effects people make with it:
   `QLC_RECORD_PROMISE=1 ./effectfile_test whatIsReleasedStays` in the
   build's `engine/test/effectfile`, and commit `promise.txt`. From then on
   its new effects, settings and options stay as they are
   ([EFFECTSCRIPT_API.md](EFFECTSCRIPT_API.md#api-versions)).
2. Add a `## [X.Y.Z] - YYYY-MM-DD` section to [CHANGELOG.md](../../CHANGELOG.md)
   summarizing what shipped since the last release (pull the user-facing
   highlights from [DONE.md](../project/DONE.md)), with its Known issues. A section
   written ahead as `## [X.Y.Z] - Unreleased` (an intro, highlights, Known
   issues, then Added / Changed / Fixed / Docs / Developer notes, with the
   Unreleased lines moved under it and no branch names) gets its date now. The section is the
   release notes, verbatim.
3. Commit those two changes, and merge the release branch (e.g.
   `release/0.1.0`) to `main`; release from `main`. Push it, so CI builds
   the Windows installer and the AppImage from that commit.
   Test the release commit on our own Macs while the rest goes on: `make rc
   HOSTS="dink evoms"` (signed, not notarized; the hardware bench runs on it; evoms replaced kronk as the show Mac, 2026-12-15).
   Only the DMG that gets published waits on Apple.
4. `DRYRUN=1 make beta` (or `make release`) to read the plan and notes,
   then `make beta` / `make release` (above). It runs the gate, builds,
   signs and notarizes the universal DMG
   (`qlcconsole-<VERSION>-universal-<date>-<rev>.dmg`), tags `vX.Y.Z`,
   and publishes the release with the DMG and `SHA256SUMS`, verified by
   downloading them back.
5. Attach the Windows installer and the Linux AppImage from CI. Wait for
   the CI run of the release commit to finish (`build-windows` and the
   `build-v4` Linux job green), then:

   ```sh
   RUN=$(gh run list --workflow build.yml --commit "$(git rev-parse HEAD)" \
         --limit 1 --json databaseId -q '.[0].databaseId')
   gh run download "$RUN" -D dist/ci \
      -p 'qlcconsole-*-win64-setup.exe' -p 'build-v4-AppImage'
   cp dist/ci/qlcconsole-*-win64-setup.exe/*.exe dist/qlcconsole-X.Y.Z-win64-setup.exe
   cp dist/ci/build-v4-AppImage/*.AppImage dist/qlcconsole-X.Y.Z-x86_64.AppImage
   make attach FILES="dist/qlcconsole-X.Y.Z-win64-setup.exe dist/qlcconsole-X.Y.Z-x86_64.AppImage"
   ```

   `attach` uploads the files (replacing any of the same name), adds their
   lines to the release's `SHA256SUMS` (re-uploaded), checks GitHub's
   copies against it, and rewrites the notes' "Windows and Linux builds:"
   line to say what is now attached. `DRYRUN=1` shows the new `SHA256SUMS`
   only. The in-app updater refuses any download
   whose checksum is not listed there, so attach CI's files this way, not
   with a bare `gh release upload`.

   CI's names carry the build date and commit (and, for the AppImage, the
   build id rather than the release number); the copies above give users
   plain names. Before attaching, read CI's `release-check-windows` and
   `release-check-linux` results (or run the checks yourself, below): any
   FAIL there is a release bug.
6. Sanity-check the release page, then announce it.
7. `make pi REV=vX.Y.Z` (about 40 min on the Pi 5): builds the Raspberry Pi
   package from the tag and checks it there. Keep the `.deb` from `dist/`
   internal; don't attach it. A failure is a bug to fix in the next
   release, not a reason to hold this one.

`make beta` / `make release` / `make attach` push a tag and publish on
GitHub — real, visible actions, and the in-app updater offers the result
to users. Run them deliberately, not as part of routine iteration.

## Release lines

Decided 2026-12-13, ahead of the February 2027 show and the announced
release later in 2027. There are two lines:

| Branch | Line | Takes | Published as |
|---|---|---|---|
| `main` | production (0.6.x) | fixes for shows in use: nits, bench fixes, stability | `make release` (Stable channel); `make beta` only for an RC of a 0.6.x |
| `next` | the coming release (0.7.0) | new features: X-Touch phase 2, follow spot and floor work, anything that is not a fix | `make beta` (Pre-release channel) |

- **One direction.** main is merged into next after every main train (a
  train of its own: `--strict`, the full gate, `tools/gitsync.sh push-next`).
  next is never merged into main. A fix both lines need lands on main first
  and reaches next with the next merge; never cherry-pick it to both.
- **The guards enforce it.** `push-next` refuses a SHA that lacks any of
  origin/main; `push-main` refuses one holding a commit that is on next and
  not on main. `tools/release-line.sh [REV]` says which line a commit is on
  (its merge base with next is not on main → next); `check-all.sh --quick`,
  the pool and `make rc` use it, so a branch off next is compared against
  origin/next.
- **CI** runs on pushes to both; neither line's runs are cancelled.
- **Cutting next** (after 0.6.0 ships, decided): on the release commit, or
  main's head if fixes landed since, `tools/gitsync.sh push-next --create
  <SHA>` (that SHA's gate line is needed as for any push), then on next a
  commit that sets `VERSION` to `0.7.0` so its betas carry their own
  number; main's `VERSION` moves to `0.6.1` when the first fix lands after
  0.6.0.
- **When next becomes production** (0.7.0 ships): fast-forward main to the
  release commit on next with `tools/gitsync.sh push-main --promote <SHA>`
  (the one way main takes next's commits: the SHA must be on origin/next and
  hold all of main, which the one-way rule guarantees), then move next on
  from it.
- **A production line before a show** freezes to stability work a few weeks
  out: `make perf` on a quiet pool host against the baseline, an overnight
  `tools/soak-mastertimer.sh` on ender with real ArtNet, a multi-hour
  playback of the show file watching memory and late ticks, and the
  pre-release checks below on a clean Mac.

## Process tools

Made after 2026-11-13, when every one of these cost 20-60 minutes. Each has
a `--self-test` that the gate runs (check-all's preflight).

| Tool | What it is for |
|---|---|
| `check-all.sh --strict` | `--quick` plus the Release leg: the touched tests at -O2 as well as with the -Werror set. Before a branch is ready and on a merged train before its full gate |
| `check-all.sh --remote H --quick --shots DIR` | the tests' screenshots (`QLC_SHOT_DIR`) written on the pool host, copied back into DIR whatever the result, removed there (`gate-pool.sh`, `fetch_shots`). `GATE_ENV="NAME …"` forwards such switches as `COURSE_RIG` |
| `make rc HOSTS=…` | a signed, not notarized test build installed on our Macs (above) |
| `platforms/macos/notarize-lib.sh` | notarization's submit + poll (above) |
| `.gitattributes` | `CHANGELOG.md` and `docs/dev/TEST_MAP.md` merge with git's union driver: both sides' added lines kept, no conflict |
| `tools/test-map-ids.py` | branches write TEST_MAP rows as `\| Mnew \|`; `assign` numbers them once on the train (above every id on any branch here); `check` (in the gate) fails a duplicate; `next` for a lone change |
| `tools/merge-check.py` | `resolve FILE…`: a hunk where both sides only added lines gets ours then theirs, real conflicts are left; `check [REV]`: no conflict marker, no C/C++/JS file whose `{}` `()` `[]` stopped balancing (over the last 150 merges on main it flags exactly the two that dropped a brace). `git config core.hooksPath tools/githooks` runs it on every merge commit |
| `tools/gitsync.sh` | `fetch` (refreshes origin/*, port 443 when GitHub's 22 fails, says when origin is a local checkout), `status` (is origin/main here GitHub's?), `push-main SHA` (only with that SHA's `gate=0 … linux=0` pool line, a fresh fetch and a fast-forward; pushes to the remote name so origin/main follows, then checks; refuses a SHA holding next-only commits unless `--promote`), `push-next SHA [--create]` (the same guards, and the SHA must hold all of origin/main) |
| `tools/release-line.sh` | prints `main` or `next` for a commit ([Release lines](#release-lines)); the default `QUICK_BASE` and `make rc`'s "holds its line" check |

Agent briefs start from [AGENT_BRIEF.md](AGENT_BRIEF.md).

## Linux gate hosts

The gate pool's Linux leg (`platforms/macos/gate-linux.sh`) reads
`platforms/macos/gate-linux-hosts.conf` (name, ssh destination; put the
faster host first). Per pass it tries the hosts in order and takes the first
that answers ssh, has `cmake ninja ccache g++` and `qtpaths6`/`qmake6`, and
whose `~/gates/.gatelock` (`gate-lock.sh`: dead or over-2-h holders are
cleared) is free. If none is, the gates queue first come, first served: each
waiting leg holds a ticket `<epoch>-<pid>` in `~/gates/.linux-queue/` on the
Mac that runs the pool, and only the oldest live ticket tries the hosts, so
two waiters no longer race. `GATE_LINUX_HOST=user@ip` bypasses the file.
`platforms/macos/gate-linux.sh --dry-run` (or `gate-pool.sh --status`) prints
the host it would pick, or "would wait", taking nothing. `gate-linux.sh
--self-test` (run by `check-all.sh`) exercises the choice, the lock states and
the queue on fake hosts. The result line keeps `linux_host=NAME` (the name in
the file).

A new host: put the pool Mac's ssh key in its `authorized_keys`, install the
same packages as the first (Debian 13, Qt 6.8.2 dev, GCC 14, ninja,
ccache), add a line to the conf, and check `gate-linux.sh --dry-run`.

When you wait for a gate from a shell loop, never `pgrep -f "check-all.sh"`:
the loop's own command line contains the pattern and matches itself. Write
`pgrep -f "[c]heck-all.sh"`.

## Pre-release checks

One command per platform proves an installer, and what it installs, is
right before anything is published. Each prints TAP (and writes
`release-check.tap` + `release-check.json`) with a summary at the end, and
exits non-zero on any failure. All three pass with no waiver as of 0.3.0
(RC8). A failure is a release bug: fix it. If one must ship anyway, waive
it by id (`--waive id,id` / `-Waive id,id`, or `RELEASE_CHECK_WAIVE=id,id`
for `make dmg` / `make release-check`): it is then reported as
`TODO waived` with its reason, never hidden, and the waiver goes in the
release notes. None of them ever opens a window --
every run of the app is `QT_QPA_PLATFORM=offscreen` + `-platform offscreen`
with its own HOME/settings -- or launches a quarantined app.

**The bundle check** (a gate test can't see a packaged app, so it lives in
the packaging scripts): `platforms/macos/bundle-check.py <App.app>` reads
every Mach-O in the app with `otool -L`, resolves `@executable_path`,
`@loader_path` and `@rpath` the way dyld does, and fails on any library that is
neither inside the bundle nor in `/usr/lib` or `/System`.
`platforms/macos/audio-decode-check.sh <App.app>` then decodes a generated 1 s
WAV and MP3 through the app's own libsndfile. Both run in CI's macOS job
(after `bundlefix.py`), and `bundle-check.py` also in `package-local.sh` (so
`make test`/`make rc`/`make dmg`) and in `make-release.sh` before signing
(the decode check too when `lame` is on the Mac). Windows and Linux have their
own: the Windows job's `ldd` "not found" failure on the deploy folder,
`appimage-bundle.sh`'s "not found" failure; the AppImage leaves libsndfile and
its codecs to the host (MP3 needs the host's libsndfile 1.1 or later with
mpg123), the Pi `.deb` names them through `dpkg-shlibdeps`.

| Platform | Command | Where |
|---|---|---|
| macOS | `platforms/macos/release-check.sh <dmg> [--host <ssh-host>]` (`make release-check`) | here, and a clean Mac with `--host` (e.g. EvoAudio, Intel macOS 13) |
| Windows | `powershell -ExecutionPolicy Bypass -File platforms\windows\release-check.ps1 <setup.exe>` | the Windows VM (under `~/qlcconsole-windows`), and CI's `build-windows` job |
| Linux | `platforms/linux/release-check.sh <AppImage> [--host <ssh-host>]` | CI's `build-v4` job, then the same job on Rocky 9 and 10, Fedora, and Ubuntu 22.04 and 24.04 (below) |

Every installer ships Qt's offscreen platform plugin, so the checks run the
app headless with what it ships. (`--offscreen-plugin` / `-OffscreenDir`
supply one only to check an older installer that lacks it.)

**macOS** (`make dmg` runs it on the DMG it made; `RELEASE_CHECK_HOST=evo`
also runs it on another Mac):
- the DMG: SHA256SUMS line, Developer ID signature and Team, stapled
  ticket, Gatekeeper (`spctl -t open`), its layout;
- the app: `codesign --verify --deep --strict`, Team, timestamp, stapled
  ticket, Gatekeeper, hardened runtime on every Mach-O, entitlements of the
  three executables equal to `qlcconsole.entitlements`;
- every Mach-O (read by a small Perl reader, no Xcode tools needed):
  universal, no absolute library path outside the OS, only `@loader_path` /
  `@executable_path` rpaths, every `@rpath` reference inside the bundle, no
  binary newer than `LSMinimumSystemVersion`;
- Qt plugins (cocoa, offscreen, styles, iconengines, imageformats, tls,
  multimedia; sqldrivers if anything links QtSql), the I/O plugins, the
  audio plugin, FFmpeg's licence (LGPL, not `--enable-gpl`) and its text in
  `Resources/licenses/`;
- Info.plist: bundle id, version = VERSION, build = the binary's, minimum
  macOS, executable, icon, usage strings, every document type with a UTI
  declared for it (`UTExportedTypeDeclarations` for .qlcc,
  `UTImportedTypeDeclarations` for QLC+'s .qxw and .qxf);
- resources: FixturesMap.xml against the files, no definitions loose in
  Fixtures/, no Finder-duplicate files (`* 2.qxf`), and every file in
  Fixtures, RGBScripts, MidiTemplates, ModifiersTemplates, Bundles,
  InputProfiles, EffectScripts, EffectPresets, Gobos, DeviceProfiles,
  HIDProfiles and licenses byte-identical to the repo's (`res.from-repo.*`;
  a manifest of the checkout's `resources/`, sent along with `--host`):
  nothing from the builder's home folder; Sample.qxw, the data folders,
  translations, the help guides compiled into libqlcplusui;
- file types: a copy registered with `lsregister -f`, its claimed types read
  back, the default handler for .qlcc (with `--ls-real`, the default for
  `--host`, the copy is registered outside the temp dirs so it can become
  the handler), then unregistered;
- Gatekeeper on a quarantined copy, with `spctl` only;
- headless: `--version` on each slice this Mac can run and a load of
  Sample.qxw, on a copy (quarantine stripped, re-signed ad hoc) with the
  bundle's own offscreen plugin -- the I/O and audio plugins must load;
- and no crash report, no LaunchServices record of its copies, nothing left
  (the remote temp dir included).

**Windows** (`-SkipTakeover` skips the second install): Authenticode
(unsigned is reported as expected for now), the installer's version, a
silent install (`/S /D=`), the files, every EXE/DLL import resolvable and
x64 (a PE reader, no dumpbin), the offscreen plugin, FFmpeg's configure
line (LGPL, not `--enable-gpl`) and its licence text in `licenses\`, the
Apps & features entry (name, version, publisher,
InstallLocation, UninstallString), the .qlcc/.qxw/.qxf associations (ProgID,
icon, quoted open command), the Start Menu shortcuts' targets, `--version`
and a headless load with QtMultimedia's FFmpeg backend loaded, then
uninstall `/S` and NOTHING left: files, entry, associations, shortcuts,
`HKCU\Software\qlcconsole` and the app's own settings
`HKCU\Software\qlcplus\qlcconsole`; and a second silent install into
another folder must be refused (exit 3) without touching the first. (An
interactive install that finds qlcconsole in another folder asks: install
there instead, or go back.) Every key and Start Menu item it can touch is
exported first and restored after; a qlcconsole already installed on the
machine has its entry hidden for the run and restored.

**Linux**: `--appimage-extract`, every ELF's dependencies with AppRun's
library path (none missing, no Qt from the system, nothing beyond a base
desktop system taken from the machine, RPATH only `$ORIGIN`-relative), the
.desktop file (`desktop-file-validate`, icon, `Exec=qlcconsole %f` with
nothing before the user's arguments, MimeType), the MIME definitions for
.qlcc/.qxw/.qxf, AppStream metainfo, Qt plugins (xcb, offscreen, jpeg, gif,
ico, svg, svgicon, ffmpeg) and I/O plugins, data, FFmpeg's licence and its
text, `--version` both directly and through AppRun, and a headless load of
Sample.qxw through AppRun with the FFmpeg multimedia backend loaded.

What makes the AppImage self-contained is `platforms/linux/appimage-bundle.sh`
(CI runs it after `cmake --install`): the Qt plugins above, then every
library any ELF in the tree needs except the base system of a desktop Linux
(glibc, libstdc++, GL/X11/xcb, fontconfig, freetype, glib, dbus,
ALSA/PulseAudio, libusb, libudev -- the same list the check accepts), then
`$ORIGIN`-relative RUNPATHs. It is built in AlmaLinux 9
(`platforms/linux/el9-build-box.sh`), because a program needs at least the
glibc it was built with: 0.6.1, built on Ubuntu 22.04 (glibc 2.35), does not
start on RHEL 9 (2.34). The check's `elf.glibc` fails anything newer.
libOpenGL and the libxkbcommon pair are bundled, as RHEL 9 desktops can lack
them; the two halves of that pair must come from the same version.

`platforms/linux/distro-check.sh <image> <AppImage> <out dir>` runs the check
in a container of another system with only a desktop's base libraries, then
opens Sample.qxw in a real window there. CI's `build-v4` job does that on
every run. The systems are pinned to a version there; move them to the
newest Fedora, Rocky and Ubuntu when preparing a release. By hand, the real test is a machine with none of the
build's libraries: a clean Ubuntu 22.04 (and 24.04) with only that base
system installed -- no Qt, no FFmpeg, no libftdi/FFTW/libmad. On the Linux
build host these are minbase debootstrap chroots, `/srv/clean-jammy` and
`/srv/clean-noble` (podman is not installed there):

    sudo chroot /srv/clean-jammy bash /tmp/rc/release-check.sh /tmp/rc/<AppImage> \
        --version <VERSION> --rev <rev> --out /tmp/rc/out

after copying the AppImage and `release-check.sh` into `/tmp/rc` inside it
(and bind-mounting /proc, /sys and /dev). The chroots hold the base system
the bundler leaves out and nothing else: GL/EGL/OpenGL, X11 and the core
xcb libraries, xkbcommon, fontconfig, freetype, harfbuzz, glib, dbus,
ALSA, PulseAudio (with libsndfile), libusb, libudev, krb5's GSSAPI, plus
`file`, `binutils` and `procps` for the check. `--version`/`--rev` are
needed there because CI's AppImage name carries the build id, not the
release.

In CI the Windows and Linux checks run after the build and upload their
results (`release-check-windows`, `release-check-linux`). They fail the job
only when the repository variable `RELEASE_CHECK_BLOCKING` is `true`
(Settings > Secrets and variables > Actions > Variables); with it unset a
failure shows as a warning on a green job. All three pass since RC8: set it
to `true`.

## What the in-app updater needs from a release

The updater (`ui/src/updatechecker.cpp`, docs/features/updates.md) reads
`api.github.com/repos/sandinak/qlcconsole/releases`, and it needs these
things from each release:

- **Tag** `vX.Y.Z`, a SemVer version. A tag that is not a version is
  ignored.
- **Pre-release flag** for builds meant only for the Pre-release channel,
  such as Show Tree for students. VERSION stays plain X.Y.Z; a build whose
  own release carries the flag follows the Pre-release channel by itself:
  `make beta` (title "Show Tree X.Y.Z (beta)"; the course install page
  looks for a pre-release whose name starts with "Show Tree").
- **Asset names**, which is how it picks its download:
  - macOS: `qlcconsole-<v>-universal-<date>-<rev>.dmg`
  - Windows: `qlcconsole-<v>-win64-setup.exe`
  - Linux (linked, not installed): `qlcconsole-<v>-x86_64.AppImage`
- **`SHA256SUMS`**, in `sha256sum` format, with one line for every asset
  above. `make beta` / `make release` write it for the DMG, and
  `make attach` adds the rest.
- On macOS, the DMG's app must be signed with the same Developer ID Team
  (B4N7HJ7VZ6) and bundle id as the installed one, and must pass
  Gatekeeper. That is what sign-notarize.sh produces.

The release body is shown as the update's notes, rendered as Markdown.

## Signing: local, not CI

macOS release builds are signed and notarized **on this machine**, not in
GitHub Actions. The Developer ID private key stays in the local keychain and is
never exported as a CI secret. `.github/workflows/build.yml` remains
plain CI (build + test on push/PR) and is unrelated to publishing releases.

## Out of scope for now

- **Other Linux distribution packages** (`platforms/linux/qlcconsole.spec`,
  `debian/`) — inherited from upstream QLC+ and stale (the `.spec` still
  reads a `QLCPLUS_VERSION` env var; `debian/` is upstream's Qt5 packaging
  and 4.14.x changelog; neither is used). The Pi .deb is built by
  `make-pi-deb.sh` (dpkg-deb, no debhelper), not from `debian/`. x86_64
  Linux ships as CI's AppImage only; an .rpm or a Debian-archive source
  package needs its own pass.
- **Windows code signing** — the installer is unsigned, so SmartScreen
  warns on first run. It has been installed and used on a Windows 10 VM
  (2026-10-15/16), not yet on a real Windows 11 machine (docs/project/TODO.md).
- **CI-based release builds** — could move build+sign+notarize into GitHub
  Actions later by exporting the cert as a secret, but that trades local key
  custody for CI convenience; not worth it while releases are infrequent and
  built by one person.

### Linux and the Pi as `--quick` / `--strict` targets

`./check-all.sh --quick --remote linux --rev SHA` (or `--strict`, or `--remote
pi`; any host name of `gate-linux-hosts.conf`) runs the selected tests on that
host: `gate-linux.sh --mode quick|strict`, Ninja and GCC (its `-Werror` is
the tree's own; the Mac Werror leg's clang-only classes don't exist there),
Debug for quick, Debug then Release for strict, the host's `.gatelock`
(waits like a Mac), the same `gate=N host=NAME qt=... rev=...` line plus a
`QUICK: ... -- not the gate` line. The test list is `QLC_TEST_ONLY`, else
what the diff since `QUICK_BASE` selects (`platforms/linux/quick-tests.sh`,
shared with `check-all.sh`). Never for the full gate (that is a Mac plus the
Linux leg). `--remote auto` picks the Linux host for quick/strict only when
every Mac is busy or down; the Pi never. The conf columns `use`
(`gate`/`explicit`), `jobs`, `quick` (build type) and comma-list addresses
are in the file's header. `make pool-status` lists the Macs, the Linux host
and the Pi with load, free disk and lock. Hosts are always probed by the
address in the conf, never a `.local` name.

`qlc-gate-aws` is an EC2 instance and costs money while it runs, so it is up
only when needed (`platforms/macos/gate-ec2.sh`). The conf names its instance
id; its address is looked up each time, and ssh goes through a house host (ender may
be out on a VPN; the instance lets in only the house). While it runs it is picked first; when
it is stopped, a gate starts it only if no other Linux host is free, and takes
whichever is ready first. Starting needs a valid `aws login` on the Mac; when
that has expired the gate says so and uses the other hosts. It stops itself
after 15 minutes without a gate: a systemd timer on the instance, put there
by `gate-ec2.sh install SPEC`, so no login or awake Mac is needed for that.
`make pool-status` shows its state and idle minutes; starts are logged in
`~/gates/aws.log` here, stops in the same file there.

The Pi (`pi`, explicit only): 4 cores, no ccache, and a 29 GB card that runs
nearly full; a run refuses to start with under 2.5 GB free
(`GL_MINFREE_MB`), and builds Release with `-j3` for both quick and strict.
Timings: see the measured line in CHANGELOG.
