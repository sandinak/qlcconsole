# How the gate pool fails

What has stopped the gate pool, or could, and what notices it now. The watchdog is
`tools/poolwatch/poolwatch.py`: a LaunchAgent on the Mac that runs the pool (ender),
every 15 minutes. `make presleep` prints the same checks as a green / red list, for
the evening. Install or update the watchdog with `make poolwatch-install`.

A problem is an ask after two bad checks in a row and goes away after two good ones.
Asks are bullets that start with "Pool:" on the /you page. The watchdog sends no
messages or notifications.

## The list

"Happened" is what we have seen; the rest is what the survey of 2026-12-19 showed could.

| What goes wrong | Happened | What notices it | What happens then |
|---|---|---|---|
| The Mac that runs the pool sleeps; every run it manages stops | 2026-12-18, 22:42 to 08:30 | `sleep`; after the fact, the gap between two checks; `quiet-watch.sh` on buildhost | its caffeinate service is started again; else an ask |
| A build Mac sleeps during a gate, or is on battery | brm2, 2026-12-18 | `sleep`, `battery` | ask |
| A VPN takes the pool's addresses, or one subnet is cut off | yes, the day before | `vpn`, `cut-off` (another pool Mac can reach the host, this one can't) | ask |
| A host is down, or its address changed | brm, 2026-12-18: `hostwatch.py` had an old address and called it offline | `hostwatch.py`; use names, not addresses, in `gate-hosts.conf` | on the /you page in the daytime |
| The AWS sign-in expires, so the on-demand Linux host can't start | yes | `aws` | ask: `aws login` |
| The AWS host keeps running with nothing to do | no; it stops itself after 15 minutes | `aws-idle`, after 30 | stopped, under its gate lock |
| The GitHub sign-in ends | no | `github` | ask |
| macOS runs a Mac out of memory | ender and dink, 2026-12; two lock-ups in November | `memory`, up to six hours ahead, and at two thirds of the line however slowly it grows | the pool skips the Mac; ask for a restart (days ahead, from two thirds) |
| A disk fills up | the build host, 2026-12-19, down to 4.6 GB; the Pi's card runs nearly full | `disk`: under 15 GB on a Mac, 8 GB on Linux (3 while a gate runs) | ask |
| A gate hangs | no record | `stalled`: no new log line for 30 minutes | event line for Claude |
| A host has faulty memory, so compilers crash or results are wrong | graff, 2026-12-18 | nothing; `memtester` by hand after a compiler crash that does not repeat | out of the gates until the RAM is replaced |
| A dead gate keeps a host locked | yes | `dead` | cleared by `gate-lock.sh`'s own rule |
| Runs vanish with the Claude session that started them | 2026-12-18 | `lost`, from three at once; `make presleep` names such runs beforehand | ask |
| Runs wait and nothing takes them | 2026-12-18, 88 minutes | `queue`, after an hour | ask |
| A Mac slows itself down with heat | val, often | `hot` | event line for Claude |
| A monitor finds something and nobody reads it | `poolaudit.py`, 2026-12-18 | `monitors`, `audit` | ask, or event line |
| The watchdog itself stops | | its heartbeat, `~/gates/watchdog.heartbeat`, read by the /you page | ask after 40 minutes |
| A restart leaves a Mac at its login window (FileVault), so no agent runs | not seen; ender, dink, val, brm, brm2 and evoms have FileVault on | the host doesn't answer | sign in there |

## The two memory leaks (2026-12-19)

Neither is in our code, and neither was old test programs left running: the process
lists held only current runs.

**Universal Control**, macOS's shared mouse and keyboard, on the Macs that use it.

| Mac | Universal Control | Swap used |
|---|---|---|
| dink | 23 GB, after climbing 80 to 100 MB a minute for half an hour on the 18th | 34 GB on 32 GB of RAM |
| brm | 26 GB after 14 hours | 16 GB on 24 GB |
| brm2 | 11 GB after 11 days | 10 GB on 48 GB |
| ender, evoms, newaudio | under 15 MB | |

`killall UniversalControl` is ignored, and macOS refuses `launchctl kickstart -k`.
`killall -9 UniversalControl` worked: it came back by itself within 5 seconds at 6 MB,
and brm's swap went from 15.9 to 2.4 GB. On brm2 swap stayed at 10 GB, though free
memory went from 43% to 64%. What starts the leak is not known, and
it comes back: about 3 h 40 min after a fresh start it held 5.4 GB on brm2, 3.2 on dink
and 2.2 on brm (0.6 to 1.5 GB an hour). So the
watchdog force-stops it at 8 GB on the Macs that `UC_RESTART=` in `poolwatch.conf`
names (his OK for dink, brm and brm2, 2026-12-19; empty turns it off), at most once an
hour each. It asks only when that fails or Universal Control doesn't come back.

**Found on 2026-12-24: our test programs were apps.** Of the memory below that belongs to
no process, this is the part gates cause. 195 test programs were built as `.app` bundles,
in three legs, in a folder that is new for every gate. macOS adds each app it finds
(Spotlight) or runs to its app database (Launch Services) and saves the whole database
again, about 265 MB on brm; WindowServer keeps the replaced copies until a restart. Two
full gates in a row on brm, the same 350 tests a leg:

| | Memory lost | Apps added | Database saves |
|---|---|---|---|
| test programs as .app bundles | 1.5 GB | 2,190 | 249 |
| as plain programs | 0.2 GB | 64 | 13 |

So `qlc_guard_test_programs()` in the top `CMakeLists.txt` builds every test program
plain, whatever its own `add_executable()` says. Keep it that way; a test that truly needs
a bundle should be the only one. Memory already lost comes back only with a restart. val
also loses about 3.5 GB a day with no gate running: that has another cause, not found yet.

**Memory that belongs to no process**, on ender. From the restart on December 12 to the
19th it grew 34.3 GB in 57 hours with gates (0.6 GB an hour) and 0.2 GB in the other
108. That ties it to gates, but the step that causes it is not proven. Only a restart
gives it back. Swap began at about 20 GB lost, and the pool's swap limit (half the RAM)
came at 32 to 36 GB.

Until 2026-12-24 the figure also counted memory that programs had already freed
("reusable" pages, `sysctl vm.page_reusable_count`). macOS takes those back when it
needs them, so they are no loss, and they are now left out. brm2 had seemed to lose
8.9 GB within 41 minutes of a restart, and all of it was this; of val's 74.6 GB after
five days, 5.7 was. The older figures above include it.
On a Mac that swaps it also came out too low, because swapped pages were added at their
compressed size. Now the kernel's own count is used (`vm.compressor.pages_compressed`):
dink's 16.4 GB became 24.5.

So `platforms/macos/gate-mem.sh` measures both leaks on every Mac, and the pool skips a
Mac where together they pass **75% of RAM** (`GATE_POOL_LEAK_PCT`): 27 GB on ender. It
is measured again for each run, so a restarted Mac is back by itself. When no host can
be used and this Mac is over the limit too, a waiting run waits up to
`GATE_POOL_PATIENCE` and then fails with that reason.

newaudio can clear it without anybody there: its disk isn't locked with FileVault and it
logs in by itself. With `NA_RESTART=newaudio` in `poolwatch.conf` (empty, the default, is
off) the watchdog restarts it when it is over that limit, at most once in 12 hours. It
takes newaudio's gate lock first, and lets it be while a gate holds it, a run waits for
it, it is in `maint.txt`, qlcconsole is open on it, or someone used it in the last 30
minutes. A job there that is no gate, such as recording a video, keeps the restart away
with a marker: `mkdir -p ~/qlcconsole-tools && date -v+2H +%s > ~/qlcconsole-tools/busy.video`
(any name after `busy.`; the time it will be done, in seconds or as `2026-12-28 14:30`).
Write it a minute before starting and delete it afterwards; it stops counting by itself
at that time, and one that can't be read after 12 hours. It never restarts another Mac, whatever the setting says. After that it checks
that newaudio started again, has its Qt and got the memory back, and leaves a note on
/you. Not back at the first check after 20 minutes (checks are 15 minutes apart), or back
and not well: an ask.

## Moving the watchdog to another Mac

On the new lead Mac: give it `local` in `gate-hosts.conf` (and the old one its ssh
address, or take it out), run `make poolwatch-install`, and set `OWN=`, `TRAVEL=`,
`PEERS=`, `WATCHER=`, `UC_RESTART=` and `NA_RESTART=` in its `poolwatch.conf`. A Mac that travels goes
in `~/qlcconsole-tools/maint.txt` there: out of the pool and never an ask. On the old
Mac run `tools/poolwatch/install.sh --remove`, so only one watchdog writes the build
host's beat. The /you page and the older monitors (hostwatch, poolaudit) live on the
lead Mac too; without them it asks about the monitors.

## What it doesn't cover

- The watchdog can't speak while its own Mac sleeps. `quiet-watch.sh` on buildhost
  records it: cron there every 5 minutes (`~/poolwatch`, installed 2026-12-19), and
  `WATCHER=` in `poolwatch.conf` here. It tells nobody at the time; the next check after
  the Mac is back reads it.
- A restart that stops at the FileVault login looks like any host that is down.
- macOS may keep the LaunchAgent from reading the external disk, where the results of
  finished runs are. Then runs count as lost only when this Mac was away meanwhile.
- The gate's number of build jobs does not depend on free memory.
